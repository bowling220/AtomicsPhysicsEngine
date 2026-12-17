// AtomicsVoxelEngine native — the world's sea and lakes as GPU compute water.
//
// The shallow-water equations (depth h, momentum hu, hw) on a 512 x 512 grid of 25 cm cells (128 m) that follows the
// player: second order in space and time (MUSCL-Hancock, HLL solver), one direction per pass, as in Day at the Beach.
// Momentum is carried, so a swell from the open sea steepens over the rising sea floor, breaks, runs up the beach and
// drains back. Everything runs in compute shaders; the CPU only feeds the ground heights of cells that enter the window
// (on a background thread) and reads depths and flow back one frame late, for buoyancy and for currents that push bodies.
//
//   * Toroidal storage: world cell (gx, gz) lives in slot (gx mod 512, gz mod 512), so moving the window touches no
//     data except the cells that newly enter it. Each slot remembers which world cell it holds; a slot that holds a
//     stale cell starts again as the undisturbed swell.
//   * The window's border is the open sea: near it the water is drawn towards the swell, which brings waves in and soaks
//     up what is reflected. The swell always travels towards the land nearest you. Small lakes stay calm.
//   * Bodies stand in the water: each frame every body near the sea is a sphere, and the part of a column it fills counts
//     as ground. The flow goes round it, and a body dropped in lifts the water: bow wave, wake and splash ring.
//   * Bodies float: Archimedes per particle on the read-back surface, plus drag against the moving water.
//   * Wet sand: each cell remembers that it was under water, and dries slowly. The terrain shader reads it.
//   * Foam, spray and the sound of the surf all come from the same quantity: how hard the flow is squeezed (a bore).
//   * Drawn as a displaced grid inside the window and as a flat ring with the same shading out to the horizon.
#pragma once
#include "glload.h"
#include "renderer.h"
#include "physics.h"
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <functional>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace sea {

constexpr int N = 512;              // cells per side
constexpr double CELL = 0.25;       // m
constexpr int MOVE = 32;            // the window recentres in 8 m steps
constexpr int MAXB = 64;            // displacing bodies per frame
constexpr double DT = 1.0 / 120;    // sim step (s)
constexpr int SPRAY = 12288;        // flying drops
constexpr int WAVES = 8;            // swell components: four from the old direction, four from the new one

#define SEA_STR2(x) #x
#define SEA_STR(x) SEA_STR2(x)
// slots, hashes and the swell: used by the compute shaders, the sea's own drawing and the terrain (wet sand, caustics)
static const char* SEA_GRID = R"GLSL(
#define NN 512
#define CELL 0.25
int slotAt(ivec2 w, ivec2 ij) { ij = clamp(ij, ivec2(0), ivec2(NN - 1)); return ((w.x + ij.x) & 511) + NN * ((w.y + ij.y) & 511); }
uvec3 pcg(uvec3 v) { v = v * 1664525u + 1013904223u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; v ^= v >> 16u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; return v; }
vec3 hash3(ivec2 c, int seed) { return vec3(pcg(uvec3(c, seed)) >> 8u) / 16777216.0; }
float vnoise(vec2 p) { ivec2 i = ivec2(floor(p)); vec2 f = p - vec2(i); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash3(i, 0).x, hash3(i + ivec2(1, 0), 0).x, f.x), mix(hash3(i + ivec2(0, 1), 0).x, hash3(i + ivec2(1, 1), 0).x, f.x), f.y); }
// small wind ripples the grid cannot hold: g = slope, H = second derivatives (xx, zz, xz) for the caustics; px: pixel size (m)
void ripples(vec2 p, float t, float px, float strength, out vec2 g, out vec3 H) {
  g = vec2(0.0); H = vec3(0.0);
  for (int i = 0; i < 9; i++) {
    float f = float(i), l = 0.95 * pow(0.74, f), k = 6.2831853 / l, fade = clamp(l / (px * 4.0) - 0.5, 0.0, 1.0); if (fade <= 0.0) break;
    float a = 0.35 + sin(f * 2.4 + 1.0) * 1.15; vec2 d = vec2(cos(a), sin(a));
    float ph = dot(d, p) * k - sqrt(9.81 * k + 7e-5 * k * k * k) * t + f * 1.9 + 2.1 * sin(dot(p, vec2(-d.y, d.x)) * k * 0.31 + f), s = 0.030 * strength * fade;
    g += s * cos(ph) * d; H -= s * k * sin(ph) * vec3(d.x * d.x, d.y * d.y, d.x * d.y);
  }
}
)GLSL";
static const char* CS_COMMON = R"GLSL(
layout(local_size_x = 16, local_size_y = 16) in;
layout(std430, binding = 0) readonly buffer Gnd { float gB[]; };   // ground height (world m)
layout(std430, binding = 1) buffer Dep { float gH[]; };            // depth as everyone else sees it: water plus the bodies standing in it (m)
layout(std430, binding = 2) buffer Wat { vec4 gU[]; };             // newest water: depth h, momentum hu, hw, wetness of the sand 0..1
layout(std430, binding = 3) buffer Own { ivec2 gOwn[]; };          // world cell held by the slot
layout(std430, binding = 4) buffer Dsp { float gD[]; };            // how much of the column bodies fill (m); then, NN * NN on, how fast that grows (m/s)
layout(std430, binding = 7) buffer Foam { vec4 gFm[]; };           // two copies, old and new, each: (foam 0..1, first drift x, z, -) then (second drift x, z, -, -)
layout(std430, binding = 8) buffer Nxt { vec4 gV[]; };             // the water the solver writes
layout(std430, binding = 9) buffer Vel { uint gW[]; };             // flow velocity for the CPU, two halves
uniform vec4 uWin;    // window min cell x, z (world cells), sea level (m), time (s)
uniform vec4 uWv[8];  // swell: wave vector x, z (rad/m), phase at the window's corner, amplitude (m)
uniform float uDt;
#define CC (NN * NN)
const float G = 9.81;
int slotOf(ivec2 ij) { return slotAt(ivec2(uWin.xy), ij); }
// Depths move between cells in whole steps of 2^-20 m. Such sums have no rounding error, so no water is lost or made.
float whole(float x) { return round(x * 1048576.0) / 1048576.0; }
// the swell at a window cell over ground `bed` (relative to sea level): height and flow. It fades out over shallow ground
float swell(ivec2 ij, float bed, out vec2 vel) {
  vec2 p = (vec2(ij) + 0.5) * CELL; float e = 0.0, d = max(-bed, 0.3); vel = vec2(0.0);
  for (int i = 0; i < 8; i++) { float a = uWv[i].w * sin(dot(uWv[i].xy, p) + uWv[i].z); e += a; vel += a * normalize(uWv[i].xy); }
  float k = smoothstep(0.6, 3.0, d); vel *= k * sqrt(G / d); return e * k;
}
int rim(ivec2 ij) { return min(min(ij.x, ij.y), min(NN - 1 - ij.x, NN - 1 - ij.y)); }   // cells to the border
vec2 flow(ivec2 ij) { vec4 q = gU[slotOf(ij)]; return q.x > 3e-3 ? clamp(q.yz / q.x, vec2(-8.0), vec2(8.0)) : vec2(0.0); }
float squeeze(ivec2 ij) { return (flow(ij - ivec2(1, 0)).x - flow(ij + ivec2(1, 0)).x + flow(ij - ivec2(0, 1)).y - flow(ij + ivec2(0, 1)).y) / (2.0 * CELL); }   // converging flow (1/s): a breaking front
)GLSL";

// 0: slots that hold a cell from outside the window become the undisturbed swell
static const char* CS_RESET = R"GLSL(
void main() { ivec2 ij = ivec2(gl_GlobalInvocationID.xy); int s = slotOf(ij); ivec2 w = ivec2(uWin.xy) + ij;
  if (gOwn[s] != w) { float bed = gB[s] - uWin.z; vec2 v; float e = swell(ij, bed, v), h = whole(max(0.0, e - bed)); if (bed >= 0.0) h = 0.0;
    gOwn[s] = w; gU[s] = vec4(h, h * v, h > 0.0 ? 1.0 : 0.65 * smoothstep(0.35, 0.05, bed)); gH[s] = h; gD[s] = gD[s + CC] = 0.0; gW[s] = 0u;
    for (int k = 0; k < 4; k++) gFm[s + k * CC] = vec4(0.0); }
})GLSL";

// 1: one pass of the solver along x or z. d/dt (h, hu, hw) + d/dx (hu, hu^2 + g h^2 / 2, hu w) = (0, -g h db/dx, 0)
// Both cells beside a face compute the identical flux, so water is conserved; still water over any ground stays exactly
// still (hydrostatic reconstruction, Audusse et al. 2004). Nothing may cross more than one cell in a pass: 30 m/s.
static const char* CS_WATER = R"GLSL(
uniform ivec2 uDir; uniform int uLast;   // direction of this pass; 1: second pass of the step
float fastest(float h) { return clamp(27.0 - sqrt(G * h), 0.0, 10.0); }
struct Cell { float h, u, w, b; };       // depth, velocity along the pass, velocity across it, ground relative to sea level
Cell load(ivec2 c) {
  bool wall = c.x < 0 || c.y < 0 || c.x >= NN || c.y >= NN;   // the border is a mirror; over deep water the swell overrides it
  if (wall) { if (c.x < 0) c.x = -1 - c.x; if (c.y < 0) c.y = -1 - c.y; if (c.x >= NN) c.x = 2 * NN - 1 - c.x; if (c.y >= NN) c.y = 2 * NN - 1 - c.y; }
  int s = slotOf(c); vec4 q = gU[s]; float h = q.x, inv = h > 1e-4 ? 2.0 * h / (h * h + max(h * h, 4e-6)) : 0.0, top = fastest(h);
  vec2 v = clamp(q.yz * inv, vec2(-top), vec2(top)); if (uDir.x == 0) v = v.yx; if (wall) v.x = -v.x;
  return Cell(h, v.x, v.y, gB[s] - uWin.z + gD[s]);
}
float lim(float a, float b) { return a * b <= 0.0 ? 0.0 : sign(a) * min(1.5 * min(abs(a), abs(b)), 0.5 * abs(a + b)); }
void faces(Cell a, Cell c, Cell b, float r, out Cell lo, out Cell hi) {   // the state of c at its two faces, half a step ahead
  float dh = 0.0, de = 0.0, du = 0.0, dw = 0.0;
  if (min(a.h, min(c.h, b.h)) > 4e-3) { dh = lim(c.h - a.h, b.h - c.h); de = lim(c.h + c.b - a.h - a.b, b.h + b.b - c.h - c.b); du = lim(c.u - a.u, b.u - c.u); dw = lim(c.w - a.w, b.w - c.w); }
  float ht = -0.5 * r * (c.u * dh + c.h * du), u = c.u - 0.5 * r * (c.u * du + G * de), w = c.w - 0.5 * r * c.u * dw, e = c.h + c.b + ht, h = c.h + ht;
  lo.h = max(0.0, h - 0.5 * dh); lo.b = e - 0.5 * de - lo.h; lo.u = u - 0.5 * du; lo.w = w - 0.5 * dw;
  hi.h = max(0.0, h + 0.5 * dh); hi.b = e + 0.5 * de - hi.h; hi.u = u + 0.5 * du; hi.w = w + 0.5 * dw;
}
vec3 flux(Cell L, Cell R, out float pL, out float pR) {   // HLL; pL, pR: the pressure each side keeps because of the step in the ground
  float bs = max(L.b, R.b), hl = max(0.0, L.h + L.b - bs), hr = max(0.0, R.h + R.b - bs);
  pL = 0.5 * G * (L.h * L.h - hl * hl); pR = 0.5 * G * (R.h * R.h - hr * hr); if (hl < 1e-5 && hr < 1e-5) return vec3(0.0);
  float cl = sqrt(G * hl), cr = sqrt(G * hr), sl = min(L.u - cl, R.u - cr), sr = max(L.u + cl, R.u + cr);
  if (hl < 1e-5) sl = R.u - 2.0 * cr; if (hr < 1e-5) sr = L.u + 2.0 * cl;   // a front running onto dry ground
  vec2 ql = vec2(hl, hl * L.u), qr = vec2(hr, hr * R.u), fl = vec2(ql.y, ql.y * L.u + 0.5 * G * hl * hl), fr = vec2(qr.y, qr.y * R.u + 0.5 * G * hr * hr);
  vec2 f = sl >= 0.0 ? fl : sr <= 0.0 ? fr : (sr * fl - sl * fr + sl * sr * (qr - ql)) / (sr - sl);
  return vec3(f, f.x * (f.x > 0.0 ? L.w : R.w));
}
void main() {
  ivec2 c = ivec2(gl_GlobalInvocationID.xy), d = uDir; float r = uDt / CELL; int s = slotOf(c); vec4 old = gU[s];
  Cell m2 = load(c - 2 * d), m1 = load(c - d), o = load(c), p1 = load(c + d), p2 = load(c + 2 * d); vec3 q = old.xyz;
  if (max(max(m2.h, m1.h), max(o.h, max(p1.h, p2.h))) > 0.0) {
    Cell al, ah, ol, oh, bl, bh; faces(m2, m1, o, r, al, ah); faces(m1, o, p1, r, ol, oh); faces(o, p1, p2, r, bl, bh);
    float a0, a1, b0, b1; vec3 fa = flux(ah, ol, a0, a1), fb = flux(oh, bl, b0, b1);
    if (d.x == 0) q.yz = q.zy;
    q.x -= whole(r * fb.x) - whole(r * fa.x); q.yz -= r * (fb.yz - fa.yz); q.y += r * (a1 - b0 + G * 0.5 * (ol.h + oh.h) * (ol.b - oh.b));
    q.x = max(q.x, 0.0); if (q.x < 1e-5) q.yz = vec2(0.0); else { float m = q.x * fastest(q.x); q.yz = clamp(q.yz, vec2(-m), vec2(m)); }
    if (d.x == 0) q.yz = q.zy;
  }
  float wet = old.w;
  if (uLast == 1) {                      // friction, soaking into sand above the sea, the open sea, the wet sand
    float h = q.x, sp = length(q.yz) / max(h, 1e-4); q.yz /= 1.0 + uDt * G * 0.0004 * sp / pow(max(h, 3e-3), 4.0 / 3.0);
    if (o.b > 0.02 && h > 0.0) { float left = h - whole(min(h, uDt * (0.004 * (1.0 - wet) + 0.0003 + 0.02 * smoothstep(0.025, 0.004, h)))); q.yz *= left / max(h, 1e-6); q.x = left; }
    int e = rim(c);
    if (e < 28 && o.b < -0.6) { vec2 v; float y = swell(c, o.b, v), H = max(0.0, y - o.b), k = 1.0 - float(e) / 28.0; k = e < 2 ? 1.0 : 1.0 - exp(-k * k * 7.0 * uDt); q = mix(q, vec3(H, H * v), k); q.x = whole(q.x); }
    wet = q.x > 0.0015 ? min(1.0, wet + uDt * 2.5) : max(0.65 * smoothstep(0.35, 0.05, o.b), wet - uDt * (wet > 0.7 ? 0.04 : 0.010));
    gH[s] = q.x > 0.0 ? q.x + gD[s] : 0.0; gW[s] = packHalf2x16(q.x > 3e-3 ? q.yz / q.x : vec2(0.0));
  }
  gV[s] = vec4(q, wet);
})GLSL";

// 2: bodies (spheres, window-local metres) fill the columns they stand in. At most 4 m/s of change, so nothing jumps
static const char* CS_DISP = R"GLSL(
uniform vec4 uBody[64]; uniform float uBodyK[64]; uniform int uNB;   // sphere (window-local m), volume fill of the sphere
void main() { ivec2 ij = ivec2(gl_GlobalInvocationID.xy); int s = slotOf(ij); float B = gB[s], old = gD[s], h = gU[s].x, D = 0.0;
  if (old == 0.0 && h <= 0.0) { gD[s + CC] = 0.0; return; }
  float ref = B + h + old; vec2 c = (vec2(ij) + 0.5) * CELL;
  for (int k = 0; k < uNB; k++) { vec4 b = uBody[k]; vec2 d = c - b.xz; float r2 = b.w * b.w - dot(d, d);
    if (r2 > 0.0) { float sh = sqrt(r2); D += uBodyK[k] * max(0.0, min(b.y + sh, ref) - max(b.y - sh, B)); } }
  D = rim(ij) < 2 ? 0.0 : min(D, 0.9 * (h + old)); D = whole(old + clamp(D - old, -4.0 * uDt, 4.0 * uDt));
  gD[s] = D; gD[s + CC] = uDt > 0.0 ? (D - old) / uDt : 0.0; gH[s] = h > 0.0 ? h + D : 0.0;
})GLSL";

// 3: particle water (fluid.h) that fell into the sea this frame: counted per slot there, becomes depth here
static const char* CS_RECV = R"GLSL(
layout(std430, binding = 5) buffer Rcv { int gR[]; };
uniform float uPartVol;   // m^3 of one particle
void main() { int s = slotOf(ivec2(gl_GlobalInvocationID.xy)); if (gR[s] == 0) return;
  gU[s].x += whole(float(gR[s]) * uPartVol / (CELL * CELL)); gR[s] = 0;
})GLSL";

// 4: foam, once a frame: made where the flow is squeezed and where shallow water runs, carried along, popping with time.
// The bubble pattern rides the water: each cell remembers how far its water has drifted. Shear would smear one long drift
// into streaks, so there are two, each starting over every 1.7 s, half a period apart (age: how settled each one is).
static const char* CS_FOAM = R"GLSL(
uniform int uPar; uniform vec2 uAge, uAgeOld;   // which copy holds the old state; phases of the two drifts now and last frame
struct Fm { float a; vec4 d; };
Fm old(ivec2 ij) { int s = slotOf(ij) + uPar * 2 * CC; vec4 q = gFm[s]; return Fm(q.x, vec4(q.yz, gFm[s + CC].xy)); }
Fm mixF(Fm a, Fm b, float t) { return Fm(mix(a.a, b.a, t), mix(a.d, b.d, t)); }
void main() { ivec2 ij = ivec2(gl_GlobalInvocationID.xy); int s = slotOf(ij); float h = gU[s].x; Fm r; const ivec2 X = ivec2(1, 0), Z = ivec2(0, 1);
  if (h < 0.003) {   // dry: continue the neighbours, so the sheet keeps its foam and its bubbles where it runs up
    const ivec2 D[4] = ivec2[](X, -X, Z, -Z); Fm a = Fm(0.0, vec4(0.0)); float n = 0.0;
    for (int k = 0; k < 4; k++) if (gU[slotOf(ij + D[k])].x >= 0.003) { Fm b = old(ij + D[k]); a.a += b.a; a.d += b.d; n += 1.0; }
    if (n > 0.0) r = Fm(a.a / n, a.d / n); else { r = old(ij); r.a *= 0.97; }
  } else {
    vec2 u = flow(ij), q = vec2(ij) - u * uDt / CELL; ivec2 b = ivec2(floor(q)); vec2 t = q - vec2(b);
    r = mixF(mixF(old(b), old(b + X), t.x), mixF(old(b + Z), old(b + X + Z), t.x), t.y);
    float thin = smoothstep(0.35, 0.04, h), make = 6.0 * smoothstep(0.5, 2.2, squeeze(ij)) + thin * (0.02 + 0.35 * smoothstep(0.5, 1.8, length(u))) + 2.0 * smoothstep(0.3, 2.0, abs(gD[s + CC]));
    r.a += (1.0 - r.a) * (1.0 - exp(-make * uDt)); r.a *= exp(-uDt / mix(3.0, 5.0, thin)); r.d += u.xyxy * uDt;
  }
  if (uAge.x < uAgeOld.x) r.d.xy = vec2(0.0); if (uAge.y < uAgeOld.y) r.d.zw = vec2(0.0);
  if (rim(ij) < 3) r = Fm(0.0, vec4(0.0));
  int o = s + (1 - uPar) * 2 * CC; gFm[o] = vec4(r.a, r.d.xy, 0.0); gFm[o + CC] = vec4(r.d.zw, 0.0, 0.0);
})GLSL";

// 5: spray. Every drop that is not in the air looks at a few random cells near you; where the sea breaks or a body hits
// it, it starts flying. Drops are only for the eye: they carry no water.
static const char* CS_SPRAY = R"GLSL(
layout(std430, binding = 5) buffer Spr { vec4 gP[]; };   // position (anchor-relative m) and seconds left; velocity and size
uniform vec3 uAnc; uniform vec2 uCam; uniform int uSeed;  // window corner relative to the anchor; camera in the window (m)
void main() {
  int i = int(gl_GlobalInvocationID.x + 16u * gl_GlobalInvocationID.y); if (i >= gP.length() / 2) return; vec4 p = gP[2 * i], v = gP[2 * i + 1];
  if (p.w > 0.0) {
    v.y -= G * uDt; v.xyz *= 1.0 - min(0.9, 0.5 * uDt); p.xyz += v.xyz * uDt; p.w -= uDt; ivec2 c = ivec2(floor((p.xz - uAnc.xz) / CELL));
    if (any(lessThan(c, ivec2(0))) || any(greaterThanEqual(c, ivec2(NN)))) p.w = 0.0; else { int s = slotOf(c); if (v.y < 0.0 && p.y < gB[s] + gH[s] - uAnc.y) p.w = 0.0; }
  } else for (int k = 0; k < 4; k++) {
    vec3 h = hash3(ivec2(i, k), uSeed), j = hash3(ivec2(i, k + 50), uSeed); float a = h.x * 6.2831853, r = 32.0 * h.y; vec2 l = uCam + r * vec2(cos(a), sin(a)); ivec2 c = ivec2(floor(l / CELL)); if (rim(c) < 4) continue;
    int s = slotOf(c); vec4 q = gU[s]; if (q.x < 0.02) continue; vec2 u = flow(c); float sq = squeeze(c), hit = abs(gD[s + CC]), f = smoothstep(0.9, 3.2, sq) * smoothstep(0.8, 2.5, length(u)), b = smoothstep(0.6, 2.5, hit);
    if (h.z > (f * 5.0 + b * 40.0) * uDt * (0.25 + r / 16.0)) continue;
    float up = b > 0.1 ? 1.0 + min(hit, 4.0) * (0.3 + 0.7 * j.y) : 0.4 + 2.2 * j.y * j.y * min(1.0, length(u) / 3.0); a = j.x * 6.2831853;
    p = vec4(l.x + uAnc.x, gB[s] + gH[s] - uAnc.y + 0.02, l.y + uAnc.z, 0.4 + 1.1 * j.z); v = vec4(u.x * 1.05 + cos(a) * 0.45, up, u.y * 1.05 + sin(a) * 0.45, 0.02 + 0.05 * j.z * j.z); break;
  }
  gP[2 * i] = p; gP[2 * i + 1] = v;
})GLSL";

// 6: what the sea sounds like from where you stand: breaking, fizz and run-up, louder when nearer, split left and right
static const char* CS_EAR = R"GLSL(
layout(std430, binding = 6) buffer Ear { uint gE[]; };
uniform int uPar; uniform vec2 uCam, uRight; shared float part[6][256];
void main() {
  uint l = gl_LocalInvocationIndex; ivec2 c = ivec2(gl_GlobalInvocationID.xy) * 2; vec4 q = gU[slotOf(c)]; float v[6] = float[](0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
  if (q.x > 0.003 && rim(c) > 3) {
    vec2 u = flow(c), p = (vec2(c) + 0.5) * CELL - uCam; float d2 = dot(p, p) + 4.0, pan = 0.5 + 0.45 * dot(p / sqrt(d2), uRight), sp = length(u);
    float crash = smoothstep(0.5, 3.0, squeeze(c)) * sp * q.x * 60.0 / (1.0 + d2 * 0.012), fizz = gFm[slotOf(c) + uPar * 2 * CC].x * 8.0 / (1.0 + d2 * 0.10), hiss = smoothstep(0.12, 0.015, q.x) * smoothstep(0.1, 1.0, sp) * 10.0 / (1.0 + d2 * 0.08);
    v = float[](crash * (1.0 - pan), crash * pan, fizz * (1.0 - pan), fizz * pan, hiss * (1.0 - pan), hiss * pan);
  }
  for (int i = 0; i < 6; i++) part[i][l] = v[i]; barrier();
  if (l == 0u) for (int i = 0; i < 6; i++) { float s = 0.0; for (int k = 0; k < 256; k++) s += part[i][k]; atomicAdd(gE[i], uint(s * 16.0)); }
})GLSL";

// ---- drawing: a grid over the window, displaced by ground + depth; dry vertices take a wet neighbour's level.
// With uFar the same shading covers a flat ring from the window's border out to the horizon.
static const char* VS_SRC = R"GLSL(
layout(std430, binding = 0) readonly buffer Gnd { float gB[]; };
layout(std430, binding = 1) readonly buffer Dep { float gH[]; };
layout(std430, binding = 6) readonly buffer Blk { ivec4 bl[]; };   // visible blocks: x, z, step, steps of the -x +x -z +z neighbours (bytes)
uniform int uBase, uStep; uniform float uFar, uFarR;
uniform vec4 uWin; uniform vec3 uOrgRel; uniform mat4 uView, uProj;
out vec3 vP; out vec3 vN; out float vDepth; out float vEase;
int slotOf(ivec2 ij) { return slotAt(ivec2(uWin.xy), ij); }
float lev(ivec2 ij, out float d) { int s = slotOf(ij); d = gH[s]; return gB[s] + d; }
const ivec2 COR[6] = ivec2[](ivec2(0, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 1));
const ivec2 NB[8] = ivec2[](ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1), ivec2(1, 1), ivec2(-1, 1), ivec2(1, -1), ivec2(-1, -1));
float ease(ivec2 ij, float d) { float e = float(min(min(ij.x, ij.y), min(NN - 1 - ij.x, NN - 1 - ij.y))); return d > 0.3 ? smoothstep(0.0, 40.0, e) : 1.0; }   // the last 10 m settle to sea level: no seam with the flat sea outside
float surf(ivec2 ij, out float d) {
  ij = clamp(ij, ivec2(0), ivec2(NN - 1)); float y = lev(ij, d);
  if (d < 0.004) {   // dry: the shoreline is where the wet neighbours' level cuts the ground
    float best = -1e9, dn; for (int k = 0; k < 8; k++) { float yn = lev(ij + NB[k], dn); if (dn >= 0.004) best = max(best, yn); }
    if (best < -1e8) for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) if (max(abs(a), abs(b)) == 2) { float yn = lev(ij + ivec2(a, b), dn); if (dn >= 0.004) best = max(best, yn); }   // a second ring, so the sheet's front never reaches the skirt
    if (best > -1e8) { y = clamp(best, y - d - 0.3, y - d + 0.04); d = 0.004; } else { y = y - d - 0.3; d = 0.0; }
  }
  return mix(uWin.z, y, ease(ij, d));
}
void main() {
  if (uFar > 0.5) {   // four quads round the window
    float W = float(NN - 1) * CELL, I = 0.6; vec4 R[4] = vec4[](vec4(-uFarR, -uFarR, W + uFarR, I), vec4(-uFarR, W - I, W + uFarR, W + uFarR), vec4(-uFarR, I, I, W - I), vec4(W - I, I, W + uFarR, W - I));   // reaching a little under the moving part: no gaps between the two
    vec4 r = R[gl_VertexID / 6]; vec2 c = vec2(COR[gl_VertexID % 6]), p = mix(r.xy, r.zw, c); vP = vec3(p.x, uWin.z, p.y) + uOrgRel; vN = vec3(0, 1, 0); vDepth = 100.0; vEase = 0.0; gl_Position = uProj * uView * vec4(vP, 1.0); return;
  }
  ivec4 k = bl[uBase + gl_InstanceID]; int n = 32 / uStep, q = gl_VertexID / 6; ivec2 c = ivec2(q % n, q / n) + COR[gl_VertexID % 6];
  ivec2 ij = min(k.xy * 32 + c * uStep, ivec2(NN - 1)); float d, y;
  // on an edge shared with a coarser block, sit on that block's straight edge: no cracks
  int sx = c.x == 0 ? k.w & 255 : c.x == n ? (k.w >> 8) & 255 : 0, sz = c.y == 0 ? (k.w >> 16) & 255 : c.y == n ? (k.w >> 24) & 255 : 0;
  int rz = sx > uStep ? ij.y % sx : 0, rx = sz > uStep ? ij.x % sz : 0;
  if (rz > 0) { float d2, y2; y = surf(ij - ivec2(0, rz), d); y2 = surf(ij + ivec2(0, sx - rz), d2); float t = float(rz) / float(sx); y = mix(y, y2, t); d = mix(d, d2, t); }
  else if (rx > 0) { float d2, y2; y = surf(ij - ivec2(rx, 0), d); y2 = surf(ij + ivec2(sz - rx, 0), d2); float t = float(rx) / float(sz); y = mix(y, y2, t); d = mix(d, d2, t); }
  else y = surf(ij, d);
  // slope of the water; a dry neighbour says nothing about it. Coarse blocks look further, so they do not flicker
  float d0, e0 = lev(ij, d0), L[4]; for (int i = 0; i < 4; i++) { float dn, yn = lev(ij + NB[i] * uStep, dn); L[i] = dn >= 0.004 ? yn : d0 >= 0.004 ? e0 : y; }
  vN = normalize(vec3(L[1] - L[0], 2.0 * CELL * float(uStep), L[3] - L[2]));
  vP = vec3(float(ij.x) * CELL, y, float(ij.y) * CELL) + uOrgRel; vDepth = d; vEase = ease(ij, d);
  gl_Position = uProj * uView * vec4(vP, 1.0);
})GLSL";

// light in the water and the display curve, for everything drawn through or under water
static const char* FS_LIGHT = R"GLSL(
uniform mat4 uView, uProj; uniform vec2 uSize; uniform vec3 uSunDir, uSunCol, uSkyHor, uSkyZen, uOrigin; uniform float uTime, uFogK, uUnder, uEyeDepth;
uniform sampler2D uRefr;
const vec3 ABSORB = vec3(0.46, 0.105, 0.075);   // per metre: water swallows red first
const vec3 AMB = vec3(0.30, 0.37, 0.48);
vec3 tonemap(vec3 c) { return c*(2.51*c+0.03)/(c*(2.43*c+0.59)+0.14); }
vec3 untone(vec3 y) { y = clamp(y, 0.0, 0.97); vec3 a = 2.51 - 2.43*y, b = 0.03 - 0.59*y, c = -0.14*y; return max(vec3(0.0), (-b + sqrt(max(b*b - 4.0*a*c, 0.0))) / (2.0*a)); }   // back from a finished picture to light
vec3 display(vec3 c) { return pow(clamp(tonemap(max(c, 0.0)), 0.0, 1.0), vec3(1.0/2.2)); }
vec3 scene(vec2 uv) { return untone(pow(texture(uRefr, uv).rgb, vec3(2.2))); }
vec3 skyDir(vec3 D) { float h = clamp(D.y, 0.0, 1.0); return mix(uSkyHor, uSkyZen, pow(h, 0.55)); }
vec3 scatter() { return vec3(0.010, 0.078, 0.102) * (uSunCol * max(uSunDir.y, 0.05) * 0.8 + AMB * 0.8); }   // what clear deep water sends back
vec3 fogUnder(vec3 col, vec3 D, float dist) {   // the water between the eye and what it sees
  float up = 0.55 + 0.55 * clamp(D.y * 0.8 + 0.3, 0.0, 1.0) + 0.5 * pow(max(dot(D, normalize(uSunDir * vec3(0.7, 1.0, 0.7))), 0.0), 6.0);
  return col * exp(-(ABSORB + 0.05) * dist) + scatter() * 1.7 * up * exp(-ABSORB * 0.7 * uEyeDepth) * (1.0 - exp(-(ABSORB * 0.5 + 0.11) * dist));
}
)GLSL";
static const char* FS_SRC = R"GLSL(
in vec3 vP; in vec3 vN; in float vDepth; in float vEase; out vec4 oCol;
layout(std430, binding = 7) readonly buffer Foam { vec4 gFm[]; };
uniform vec4 uWin, uWv[8]; uniform vec3 uOrgRel; uniform int uPar; uniform vec2 uAge; uniform float uFar;   // uPar: newest copy of the foam
vec4 fm2; vec4 foamCell(ivec2 ij, out vec4 b) { int s = slotAt(ivec2(uWin.xy), ij) + uPar * 2 * NN * NN; b = gFm[s + NN * NN]; return gFm[s]; }
vec4 foamAt(vec2 l) { vec2 g = l / CELL - 0.5; ivec2 b = ivec2(floor(g)); vec2 t = g - vec2(b); vec4 p, q, r, s, a = foamCell(b, p), c = foamCell(b + ivec2(1, 0), q), d = foamCell(b + ivec2(0, 1), r), e = foamCell(b + ivec2(1, 1), s);
  fm2 = mix(mix(p, q, t.x), mix(r, s, t.x), t.y); return mix(mix(a, c, t.x), mix(d, e, t.x), t.y); }
vec2 swellSlope(vec2 l, float px) { vec2 g = vec2(0.0); for (int i = 0; i < 8; i++) { float k = length(uWv[i].xy); g += uWv[i].w * uWv[i].xy * cos(dot(uWv[i].xy, l) + uWv[i].z) * clamp(2.0 - px * k, 0.0, 1.0); } return g; }
// one layer of bubbles: at most one half sphere per cell. n: slope of the surface, sh: shadow they throw, m: covered by a bubble.
// age: bubbles grow in and pop at their own moment while the drift they live in is young or old
void bubbles(vec2 q, float age, float ang, float cell, float share, float rLo, float rHi, float px, vec2 sun, inout vec2 n, inout float sh, inout float m) {
  float k = clamp(2.0 - 3.2 * px / (cell * rHi * 2.0), 0.0, 1.0); if (k <= 0.0) return;   // smaller than a pixel: leave it out
  float ca = cos(ang), sa = sin(ang); mat2 R = mat2(ca, sa, -sa, ca); vec2 g = R * q / cell; ivec2 i = ivec2(floor(g)); vec3 h = hash3(i, int(ang * 977.0)), h2 = hash3(i, int(ang * 1471.0)); if (h2.x > share) return;
  float live = smoothstep(0.0, 0.12, age - 0.35 * h2.y); if (live <= 0.0) return;
  float r = mix(rLo, rHi, h.z * h.z) * live; vec2 d = (g - vec2(i) - mix(vec2(r), vec2(1.0 - r), h.xy)) / r; float l = dot(d, d);
  if (l < 1.0) { n = mix(n, transpose(R) * d * 1.5, k); m = max(m, k); }
  else { vec2 e = d + R * sun * 0.75; sh = max(sh, k * 0.5 * smoothstep(1.15, 0.6, length(e))); }
}
void main(){
  if (uFar < 0.5 && vDepth < 0.001) discard;
  vec3 P = vP, Dr = normalize(P), V = -Dr, S = uSunDir; float dist = length(P); vec2 p = P.xz + uOrigin.xz, l = P.xz - uOrgRel.xz, ax = dFdx(P.xz), ay = dFdy(P.xz);
  float px = max(length(ax), length(ay)), pr = max(sqrt(abs(ax.x * ay.y - ax.y * ay.x)), 0.35 * px);
  vec2 uv = gl_FragCoord.xy / uSize; float dWater = dist, dz = texture(uDepth, uv).r, dScene = dz >= 1.0 ? 1e4 : length(viewPos(uv));
  vec2 sl = -vN.xz / max(vN.y, 0.2); if (vEase < 1.0) sl = mix(swellSlope(l, px), sl, vEase);
  vec2 rg; vec3 H2; ripples(p, uTime, pr, smoothstep(0.02, 0.25, vDepth) * (0.7 + 0.5 * vnoise(p * 0.05 + uTime * 0.05)), rg, H2);
  if (uUnder > 0.5) {   // the surface from below: the whole sky squeezed into a disc overhead, a mirror outside it
    vec3 N = normalize(vec3(sl.x + rg.x * 0.6, -1.0, sl.y + rg.y * 0.6)), T = refract(Dr, N, 1.333); float F = 1.0, c; if (dot(T, T) > 0.0) { c = max(dot(-T, N), 0.0); F = 0.02 + 0.98 * pow(1.0 - c, 5.0); }
    vec3 col = scatter() * 1.4; if (F < 1.0) col = mix(skyDir(vec3(T.x, abs(T.y), T.z)) + uSunCol * smoothstep(0.995, 0.9995, dot(T, S)) * 6.0, col, F);
    float foam = uFar < 0.5 ? smoothstep(0.2, 0.8, foamAt(l).x) : 0.0; col = mix(col, vec3(0.35) * (uSunCol * 0.4 + AMB), foam * 0.7);
    oCol = vec4(display(fogUnder(col, Dr, dist)), 1.0); return;
  }
  vec3 fm = vec3(0.0); vec2 q = p, q2 = p + 37.0, age = 1.0 - abs(2.0 * uAge - 1.0); if (uFar < 0.5) { fm = foamAt(l).xyz * vec3(clamp((1.0 - uFar) * vEase, 0.0, 1.0), 1.0, 1.0); q = p - fm.yz; q2 = p + 37.0 - fm2.xy; }
  // the sheet's front: from the true height of the surface over what lies under this pixel. It ends a little before the
  // water gets to zero, at a wavy line; s is the distance in from that line (m), out the direction across it
  float near = uFar > 0.5 ? 0.0 : smoothstep(45.0, 25.0, dist), low = max(-Dr.y, 0.0);
  float E = (dScene - dWater) * low - 0.004 - 0.014 * vnoise(p * 1.7 + 11.0) - 0.004 * vnoise(p * 9.0), ex = dFdx(E), ey = dFdy(E), det = ax.x * ay.y - ax.y * ay.x;
  vec2 Gr = abs(det) > 1e-12 ? vec2(ex * ay.y - ey * ax.y, ey * ax.x - ex * ay.x) / det : vec2(0.0, 1.0); float gl = length(Gr), s = E / clamp(gl, 0.02, 1.5); vec2 outw = gl > 1e-5 ? -Gr / gl : vec2(0.0);
  float lipW = max(0.035, 2.5 * px), lip = near * clamp(1.0 - s / lipW, 0.0, 1.0);
  sl = sl * mix(1.0, 0.6, smoothstep(60.0, 300.0, dist)) + rg; vec3 N = normalize(vec3(-sl.x + outw.x * lip * lip, 1.0, -sl.y + outw.y * lip * lip)); float nv = dot(N, V); if (nv < 0.02) { N = normalize(N + V * (0.04 - nv)); nv = max(dot(N, V), 0.01); }
  float rough = clamp(pr * 0.9, 0.0, 0.35), F = 0.02 + 0.98 * pow(1.0 - nv, 5.0) / (1.0 + 5.0 * rough);
  // refraction: bend the view ray, go down to the ground along it, and take the finished picture from where that point shows
  vec3 T = refract(Dr, N, 1.0 / 1.333); float h = max(min((dScene - dWater) * max(-Dr.y, 0.02), 12.0), 0.0), t = h / max(-T.y, 0.2); vec4 cp = uProj * uView * vec4(P + T * t, 1.0); vec2 uv2 = cp.xy / cp.w * 0.5 + 0.5;
  vec3 vw = (uView * vec4(P, 1.0)).xyz; float dz2 = any(lessThan(uv2, vec2(0.0))) || any(greaterThan(uv2, vec2(1.0))) ? 0.0 : texture(uDepth, uv2).r;
  if (dz2 <= gl_FragCoord.z) uv2 = uv; float path = texture(uDepth, uv2).r >= 1.0 ? 60.0 : min(length(viewPos(uv2) - vw), 60.0); path = min(path, t * 2.0 + 0.05);
  float silt = uFar > 0.5 ? 0.0 : smoothstep(0.15, 0.7, fm.x) * smoothstep(1.0, 0.1, vDepth);   // sand stirred up in the surf
  vec3 under = scene(uv2) * exp(-ABSORB * path - silt * path * 1.5) + (scatter() + vec3(0.10, 0.08, 0.05) * silt * 1.2) * (1.0 - exp(-(0.45 + silt * 2.0) * path));
  under += vec3(0.02, 0.20, 0.18) * uSunCol * 0.22 * pow(max(dot(Dr, normalize(vec3(S.x, 0.15, S.z))), 0.0), 3.0) * smoothstep(0.10, 0.45, P.y - uOrgRel.y - uWin.z) * smoothstep(0.10, 0.4, length(sl));   // light through thin crests
  vec3 R = reflect(Dr, N); R.y = abs(R.y); float gloss = mix(900.0, 40.0, sqrt(rough / 0.35)); vec3 Hv = normalize(S + V);
  vec3 col = mix(under, skyDir(R) + uSunCol * pow(max(dot(N, Hv), 0.0), gloss) * gloss * 0.03, F);
  // foam: torn into patches by noise, with a gritty bubble edge; solid towards the front and where a wave has just broken
  float w1 = age.x / (age.x + age.y), tiny = mix(vnoise(q2 * 9.0), vnoise(q * 9.0), w1), tear = mix(vnoise(q2 * 1.3) * 0.45 + vnoise(q2 * 3.3 + 5.0) * 0.3, vnoise(q * 1.3) * 0.45 + vnoise(q * 3.3 + 5.0) * 0.3, w1) + tiny * 0.25;
  float front = near * exp(-max(s, 0.0) / 0.30) * smoothstep(0.02, 0.20, fm.x), grit = (vnoise(q * 110.0) - 0.5) * clamp(2.0 - px * 250.0, 0.0, 1.0);
  float foam = smoothstep(-0.13, 0.20, fm.x * 1.05 + 0.5 * front - tear + grit * 0.30) * mix(0.45, 1.0, smoothstep(0.1, 0.8, fm.x + front));
  if (foam > 0.01) {
    vec2 bn = vec2(0.0), sunH = S.xz / max(length(S.xz), 0.2); float sh = 0.0, bm = 0.0;
    bubbles(q, age.x, 0.3, 0.009, 1.00, 0.25, 0.48, px, sunH, bn, sh, bm); bubbles(q2, age.y, 0.9, 0.014, 0.80, 0.18, 0.42, px, sunH, bn, sh, bm); bubbles(q, age.x, 1.4, 0.030, 0.70, 0.14, 0.34, px, sunH, bn, sh, bm);
    bubbles(q2, age.y, 2.0, 0.070, 0.60, 0.09, 0.21, px, sunH, bn, sh, bm); bubbles(q, age.x, 2.7, 0.150, 0.60, 0.06, 0.13, px, sunH, bn, sh, bm);
    vec3 Nf = normalize(vec3(vN.x, vN.y, vN.z) + vec3(bn.x, 0.0, bn.y) + vec3(outw.x, 0.0, outw.y) * lip * lip * 2.2);
    float gap = 1.0 - 0.28 * (1.0 - bm) * clamp(2.0 - px * 300.0, 0.0, 1.0), lump = 0.80 + 0.40 * (vnoise(p * 2.3 + 3.0) * 0.6 + tiny * 0.4);
    vec3 fc = vec3(0.62, 0.63, 0.64) * gap * lump * (uSunCol * max((dot(Nf, S) + 0.35) / 1.35, 0.0) * (1.0 - sh) + AMB * (0.45 + 0.55 * Nf.y) * (1.0 - 0.4 * sh)); fc += uSunCol * pow(max(dot(Nf, Hv), 0.0), 60.0) * 0.12 * bm;
    col = mix(col, fc, foam * 0.94);
  }
  col = mix(col, uSkyHor * 0.92, 1.0 - exp(-pow(length(P.xz) * uFogK, 2.0))); col = display(col);
  // near: the sheet is solid right up to its front, and throws a thin shadow on the sand before it; far: it fades out
  float inside = smoothstep(-px, px, s), shade = 0.5 * exp(min(s, 0.0) / 0.018) * step(0.0, E + 0.02) * smoothstep(0.6, 0.3, gl), film = uFar > 0.5 ? smoothstep(0.0, 0.1, h) : smoothstep(0.003, 0.03, vDepth) * smoothstep(0.0, 0.02, h);
  oCol = vec4(mix(col, mix(vec3(0.03, 0.025, 0.02), col, inside), near), mix(film, mix(shade, 1.0, inside) * smoothstep(0.001, 0.004, vDepth), near));
})GLSL";
// the whole picture seen from under water
static const char* FOG_FS = R"GLSL(
in vec2 vUv; out vec4 oCol; uniform mat3 uInvViewRot;
void main() { float d = texture(uDepth, vUv).r; vec3 v = viewPos(vUv), D = normalize(uInvViewRot * v); oCol = vec4(display(fogUnder(d >= 1.0 ? vec3(0.0) : scene(vUv), D, d >= 1.0 ? 200.0 : length(v))), 1.0); })GLSL";
static const char* FULL_VS = "#version 450\nout vec2 vUv; void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2)); vUv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); }";
// spray: one square per drop, turned to the camera and drawn out along its path; a handful of droplets in a little mist
static const char* SPRAY_VS = R"GLSL(
layout(std430, binding = 5) readonly buffer Spr { vec4 gP[]; };
uniform mat4 uView, uProj; uniform vec3 uAncRel; out vec2 vQ; flat out int vI; out vec3 vP; flat out float vR;
void main() { int i = gl_InstanceID, k = gl_VertexID; vec4 p = gP[2 * i], v = gP[2 * i + 1]; vQ = vec2(0.0); vI = i; vR = 1.0; vP = vec3(0.0); gl_Position = vec4(0, 0, 2, 1); if (p.w <= 0.0) return;
  vec3 c = p.xyz + uAncRel, f = normalize(c), along = v.xyz - f * dot(v.xyz, f); float l = length(along); along = l > 1e-3 ? along / l : vec3(0, 1, 0); vec3 side = cross(f, along); float r = v.w * min(1.0, p.w * 5.0);
  vQ = vec2(k == 1 || k == 2 || k == 4 ? 1.0 : -1.0, k == 2 || k == 4 || k == 5 ? 1.0 : -1.0); vP = c + side * vQ.x * r + along * vQ.y * (r + 0.008 * l); vR = r; gl_Position = uProj * uView * vec4(vP, 1.0); })GLSL";
static const char* SPRAY_FS = R"GLSL(
in vec2 vQ; flat in int vI; in vec3 vP; flat in float vR; out vec4 oCol;
void main() { float px = max(length(dFdx(vP)), length(dFdy(vP))), n = 3.5; vec2 g = (vQ + 1.0) * n; ivec2 c = ivec2(floor(g)); vec3 h = hash3(c + ivec2(vI * 7, vI), 12);
  float r = 0.07 + 0.22 * h.z * h.z * h.z, edge = max(px / vR * n, 0.03); vec2 d = fract(g) - mix(vec2(r), vec2(1.0 - r), h.xy); float l = length(d), q = dot(vQ, vQ), drop = (1.0 - smoothstep(r - edge, r + edge, l)) * step(q, 1.0) * min(1.0, (r / edge) * (r / edge));
  float a = max(drop * 0.75, exp(-3.0 * q) * 0.16 * step(q, 1.0)); if (a < 0.01) discard; vec3 col = vec3(0.62) * (uSunCol * 0.75 + AMB); if (uUnder > 0.5) discard; oCol = vec4(display(col), a); })GLSL";

struct System {
  bool ok = false, on = true;          // on: simulated; off: the static sea plane (I key)
  std::string err;
  enum { RESET, WATER, DISP, RECV, FOAM, SPRAY_, EAR, KERNELS };
  GLuint prog[KERNELS] = {}, draw = 0, fogP = 0, sprayP = 0, readBuf = 0, vao = 0; GLsync fence = nullptr;
  // ground, depth, water (two, swapped), owner, body fill, received particles, foam, flow for the CPU, spray, sound sums
  enum { GND, DEP, WAT0, WAT1, OWN, DSP, RCV, FOAMB, VEL, SPR, EARB, BUFS }; GLuint buf[BUFS] = {}; int cur = 0;
  double recvVol = 0;   // > 0: particle water arrived this frame, m^3 per particle
  int foamNew = 0; double ageNow[2] = { 0, 0.5 };   // which copy of the foam is newest; phases of the two drifts
  std::function<double(double, double)> ground;   // world ground height (m), thread-safe
  double seaY = 0;
  // window (world cells) the GPU uses now, and the one being prepared
  long long wx = 0, wz = 0; bool have = false;
  std::vector<float> cpuB;                   // ground per slot for the current window
  std::thread builder; std::atomic<bool> building{ false }, built{ false }; long long bx = 0, bz = 0; std::vector<float> nextB;
  // read-back (one frame late) for buoyancy, currents and sound
  char* readPtr = nullptr; std::vector<float> depth; std::vector<uint32_t> vel; float levels[6] = {}; long long rx = 0, rz = 0; bool haveDepth = false, copyPending = false;
  double acc = 0, time = 0, waveScale = 1;   // waveScale: height of the swell, 1 = about half a metre from trough to crest at sea
  double rho = 1000, dragLin = 4, dragQuad = 0.5;
  int stepsLast = 0, bodiesLast = 0, floatingLast = 0; bool under = false; double eyeDepth = 0;
  float splash = 0;                          // the hardest hit on the water since the owner last looked (0..1)
  GLuint tq[4][2] = {}; bool tqUsed[4] = {}; int tqFrame = 0; double gpuMs = 0;   // GPU time of the sim passes (read 3 frames late)
  void tqRead() { int f = tqFrame % 4; if (!tqUsed[f]) return; GLint av = 0; glGetQueryObjectiv(tq[f][1], 0x8867, &av);
    if (av) { GLuint64 a = 0, b = 0; glGetQueryObjectui64v(tq[f][0], 0x8866, &a); glGetQueryObjectui64v(tq[f][1], 0x8866, &b); gpuMs = gpuMs * 0.9 + (b - a) / 1e6 * 0.1; } tqUsed[f] = false; }
  std::vector<float> bodyU, bodyK;           // MAXB x vec4 spheres and MAXB fill factors for the displacement pass

  static int wrap(long long a) { long long r = a % N; return (int)(r < 0 ? r + N : r); }
  bool init(std::string& e) {
    const char* K[KERNELS] = { CS_RESET, CS_WATER, CS_DISP, CS_RECV, CS_FOAM, CS_SPRAY, CS_EAR };
    for (int k = 0; k < KERNELS; k++) {
      std::string src = std::string("#version 450\n") + SEA_GRID + CS_COMMON + K[k];
      GLuint sh = glCreateShader(GL_COMPUTE_SHADER); const char* sp = src.c_str(); glShaderSource(sh, 1, &sp, nullptr); glCompileShader(sh);
      GLint okk; glGetShaderiv(sh, GL_COMPILE_STATUS, &okk);
      if (!okk) { char log[4096]; glGetShaderInfoLog(sh, 4096, nullptr, log); e = "sea kernel " + std::to_string(k) + ": " + log; return false; }
      GLuint p = glCreateProgram(); glAttachShader(p, sh); glLinkProgram(p); glDeleteShader(sh);
      glGetProgramiv(p, GL_LINK_STATUS, &okk); if (!okk) { char log[4096]; glGetProgramInfoLog(p, 4096, nullptr, log); e = log; return false; }
      prog[k] = p;
    }
    const std::string V = std::string("#version 450\n") + SEA_GRID, F = std::string("#version 450\n" AVE_COMMON) + SEA_GRID + FS_LIGHT;
    auto make = [&](const std::string& v, const std::string& f, const char* n) { GLuint p = compileProgram(v.c_str(), f.c_str(), e); if (!p) e = std::string(n) + ": " + e; return p; };
    if (!(draw = make(V + VS_SRC, F + FS_SRC, "sea draw")) || !(fogP = make(FULL_VS, F + FOG_FS, "under water")) || !(sprayP = make(V + SPRAY_VS, F + SPRAY_FS, "spray"))) return false;
    size_t NC = (size_t)N * N, sizes[BUFS] = { NC * 4, NC * 4, NC * 16, NC * 16, NC * 8, NC * 8, NC * 4, NC * 64, NC * 4, (size_t)SPRAY * 32, 64 };
    glGenBuffers(BUFS, buf); std::vector<char> z(NC * 64, 0);
    for (int i = 0; i < BUFS; i++) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[i]); glBufferData(GL_SHADER_STORAGE_BUFFER, sizes[i], z.data(), GL_DYNAMIC_COPY); }
    glGenBuffers(1, &readBuf); glBindBuffer(0x8F37 /*COPY_WRITE*/, readBuf);
    glBufferStorage(0x8F37, NC * 8 + 64, nullptr, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
    readPtr = (char*)glMapBufferRange(0x8F37, 0, NC * 8 + 64, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
    glGenVertexArrays(1, &vao); for (auto& t : tq) glGenQueries(2, t);
    cpuB.assign(NC, 0); depth.assign(NC, 0); vel.assign(NC, 0); bodyU.assign(MAXB * 4, 0); bodyK.assign(MAXB, 0);
    ok = true; return true;
  }
  ~System() { if (builder.joinable()) builder.join(); }

  // ground for window (x0, z0), keeping slots already filled for the old window; on several threads
  void fillGround(long long x0, long long z0, std::vector<float>& out, bool keepOld, long long ox, long long oz) const {
    auto work = [&](int r0, int r1) {
      for (int sz = r0; sz < r1; sz++) for (int sx = 0; sx < N; sx++) {
        long long gx = x0 + wrap(sx - x0), gz = z0 + wrap(sz - z0);   // the window cell that maps to this slot
        if (keepOld && gx >= ox && gx < ox + N && gz >= oz && gz < oz + N) continue;
        out[(size_t)sz * N + sx] = (float)ground((gx + 0.5) * CELL, (gz + 0.5) * CELL);
      }
    };
    unsigned nt = std::max(2u, std::min(6u, std::thread::hardware_concurrency() - 1)); std::vector<std::thread> th;
    for (unsigned t = 0; t < nt; t++) th.emplace_back(work, (int)(N * t / nt), (int)(N * (t + 1) / nt));
    for (auto& t : th) t.join();
  }
  // drawing in 8 m blocks: detail falls off with distance, blocks out of view or on high ground are skipped
  static constexpr int BL = 32, NB = N / BL; float blkLo[NB * NB] = {}, blkHi[NB * NB] = {}; GLuint blkBuf = 0; int blocksDrawn = 0, trisDrawn = 0; bool lod = true;
  void blockRange(long long x0, long long z0, const std::vector<float>& B) {
    for (int bz = 0; bz < NB; bz++) for (int bx = 0; bx < NB; bx++) { float lo = 1e9f, hi = -1e9f;
      for (int z = bz * BL; z <= std::min(N - 1, bz * BL + BL); z += 2) { const float* row = &B[(size_t)wrap(z0 + z) * N]; for (int x = bx * BL; x <= std::min(N - 1, bx * BL + BL); x += 2) { float g = row[wrap(x0 + x)]; lo = std::min(lo, g); hi = std::max(hi, g); } }
      blkLo[bz * NB + bx] = lo; blkHi[bz * NB + bx] = hi; }
  }
  void upload(long long x0, long long z0, const std::vector<float>& B) {
    blockRange(x0, z0, B);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[GND]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, B.size() * 4, B.data());
    wx = x0; wz = z0; if (&B != &cpuB) cpuB = B; have = true; chooseSwell();
  }
  // the ground changed inside a box (digging): read it again there. The water keeps its depth, so it falls into a hole
  void groundChanged(double x0, double z0, double x1, double z1) {
    if (!ok || !have) return; if (builder.joinable()) { builder.join(); built = false; building = false; }   // a window prepared from the old ground is no use
    long long a = std::max(wx, (long long)std::floor(x0 / CELL)), b = std::min(wx + N - 1, (long long)std::floor(x1 / CELL)), c = std::max(wz, (long long)std::floor(z0 / CELL)), d = std::min(wz + N - 1, (long long)std::floor(z1 / CELL));
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[GND]);
    for (long long z = c; z <= d; z++) for (long long x = a; x <= b; x++) { size_t s = (size_t)wrap(z) * N + wrap(x); float g = (float)ground((x + 0.5) * CELL, (z + 0.5) * CELL); if (g != cpuB[s]) { cpuB[s] = g; glBufferSubData(GL_SHADER_STORAGE_BUFFER, s * 4, 4, &g); } }
    blockRange(wx, wz, cpuB);
  }
  static long long target(double v) { long long c = (long long)std::floor(v / CELL) - N / 2; return (long long)std::floor((double)c / MOVE) * MOVE; }

  // ---- the swell: waves from the open sea towards the nearest land. Two sets, so a change of direction fades over
  struct Set { double dir = 0.4, amp = 0; } wave[2]; double fade = 1; int live = 0; double ampWant = 0, ampNow = 0;   // wave[live] is fading in
  void chooseSwell() {
    double lx = 0, lz = 0, sx = 0, sz = 0, nl = 0, ns = 0, all = 0;
    for (int z = 0; z < N; z += 8) for (int x = 0; x < N; x += 8) { double g = cpuB[(size_t)wrap(wz + z) * N + wrap(wx + x)] - seaY; all++; if (g > 0.1) { lx += x; lz += z; nl++; } else if (g < -1.0) { sx += x; sz += z; ns++; } }
    double f = ns / all; ampWant = std::clamp((f - 0.05) / 0.22, 0.0, 1.0); ampWant = ampWant * ampWant * (3 - 2 * ampWant);   // a pond has no swell
    if (nl < 0.01 * all || ns < 0.01 * all) return;
    double a = std::atan2(lz / nl - sz / ns, lx / nl - sx / ns), d = std::remainder(a - wave[live].dir, 6.283185307);
    if (std::fabs(d) > 0.35) { live ^= 1; wave[live].dir = a; fade = 0; }
  }
  float wv[WAVES * 4] = {};
  void swellNow(double dt) {
    fade = std::min(1.0, fade + dt / 8); ampNow += (ampWant - ampNow) * std::min(1.0, dt / 3);
    static const double T[4] = { 7.6, 5.9, 4.5, 3.3 }, A[4] = { 0.15, 0.115, 0.07, 0.035 }, O[4] = { 0.0, 0.20, -0.30, 0.50 }, PH[4] = { 0, 1.7, 4.1, 2.2 };
    const double c = std::sqrt(9.81 * 6.0);   // shallow-water speed where the water is 6 m deep
    for (int i = 0; i < WAVES; i++) { int k = i & 3, set = i >> 2; double w = 6.283185307 / T[k], kk = w / c, a = wave[set].dir + O[k], kx = kk * std::cos(a), kz = kk * std::sin(a), f = set == live ? fade : 1 - fade;
      wv[i * 4] = (float)kx; wv[i * 4 + 1] = (float)kz; wv[i * 4 + 2] = (float)std::fmod(kx * (wx * CELL) + kz * (wz * CELL) - w * time + PH[k], 6.283185307); wv[i * 4 + 3] = (float)(A[k] * waveScale * ampNow * f); }
  }

  double ancX = 0, ancZ = 0;   // the spray's origin: a fixed point of the world, so drops stay put when the window moves
  // a new world: ground rebuilt now, every slot reset to the undisturbed swell
  void reset(double ex, double ez) {
    if (!ok || !ground) return;
    if (builder.joinable()) builder.join(); building = false; built = false;
    long long x0 = target(ex), z0 = target(ez);
    std::vector<float> B((size_t)N * N); fillGround(x0, z0, B, false, 0, 0); upload(x0, z0, B);
    if (fade < 1) fade = 1; ampNow = ampWant; ancX = x0 * CELL; ancZ = z0 * CELL; swellNow(0);
    std::vector<int> own((size_t)N * N * 2, 0x7fffffff);   // no slot holds a valid cell: all reset on the first step
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[OWN]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, own.size() * 4, own.data());
    { std::vector<float> z(SPRAY * 8, 0.f); glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[SPR]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, z.size() * 4, z.data()); }
    haveDepth = false; copyPending = false; if (fence) { glDeleteSync(fence); fence = nullptr; } acc = 0; under = false; for (float& l : levels) l = 0;
  }
  static GLint U(GLuint p, const char* n) { return glGetUniformLocation(p, n); }
  void setU(GLuint p, double dt) { glUseProgram(p); glUniform4f(U(p, "uWin"), (float)wx, (float)wz, (float)seaY, (float)time); glUniform4fv(U(p, "uWv"), WAVES, wv); glUniform1f(U(p, "uDt"), (float)dt); }
  void go(int gx = N / 16, int gy = N / 16) { glDispatchCompute(gx, gy, 1); glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); }
  void bindAll() { const int at[BUFS] = { 0, 1, 2, 8, 3, 4, 5, 7, 9, -1, -1 }; for (int i = 0; i < BUFS; i++) if (at[i] >= 0) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, at[i], buf[i]); bindWater(); }
  void bindWater() { glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, buf[WAT0 + cur]); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 8, buf[WAT0 + (cur ^ 1)]); }
  uint64_t stepNo = 0;
  void step() {
    time += DT; swellNow(DT); setU(prog[WATER], DT); GLint d = U(prog[WATER], "uDir"), l = U(prog[WATER], "uLast");
    for (int k = 0; k < 2; k++) { int x = (k ^ (int)(stepNo & 1)) == 0; glUniform2i(d, x, !x); glUniform1i(l, k); go(); cur ^= 1; bindWater(); }   // the order swaps every step, so neither direction is favoured
    stepNo++;
  }

  // per frame, before rendering. ex/ey/ez: camera, rgt: its right vector on the ground (world m)
  void update(double ex, double ey, double ez, double rgtX, double rgtZ, double dt, World* w) {
    stepsLast = 0; under = false; if (!ok || !have) return;
    // window: switch once the background ground build is in; start a new one when the camera has moved far enough
    if (built) { builder.join(); built = false; building = false; upload(bx, bz, nextB); }
    long long tx = target(ex), tz = target(ez);
    if (!building && (tx != wx || tz != wz)) {
      building = true; bx = tx; bz = tz; nextB = cpuB; long long ox = wx, oz = wz;
      builder = std::thread([this, ox, oz] { fillGround(bx, bz, nextB, true, ox, oz); built = true; });
    }
    if (!on) { haveDepth = false; for (float& l : levels) l = 0; return; }
    const size_t NC = (size_t)N * N;
    // read-back that finished last frame: depths and flow for the bodies, sums for the sound
    if (copyPending && fence) {
      GLenum r = glClientWaitSync(fence, 0, 0);
      if (r == 0x911A /*ALREADY_SIGNALED*/ || r == 0x911C /*CONDITION_SATISFIED*/) {
        memcpy(depth.data(), readPtr, NC * 4); memcpy(vel.data(), readPtr + NC * 4, NC * 4); const uint32_t* s = (const uint32_t*)(readPtr + NC * 8); for (int i = 0; i < 6; i++) levels[i] = s[i] / 16.f / 256.f;
        haveDepth = rx == wx && rz == wz; copyPending = false; glDeleteSync(fence); fence = nullptr; }
    }
    { double top, d; if (surfaceAt(ex, ez, top, d) && d > 0.05) { under = ey < top; eyeDepth = std::max(0.0, top - ey); } }
    tqFrame++; tqRead(); glQueryCounter(tq[tqFrame % 4][0], 0x8E28);
    bindAll(); swellNow(0); setU(prog[RESET], 0); go();
    if (recvVol > 0) { setU(prog[RECV], 0); glUniform1f(U(prog[RECV], "uPartVol"), (float)recvVol); go(); recvVol = 0; }
    // bodies stand in the water (window-local metres)
    int nb = 0;
    if (w) for (auto& up : w->bodies) {
      RigidBody* b = up.get(); if (nb >= MAXB) break;
      double r = b->s->triMesh ? b->s->meshR : len(v3(b->s->dims[0], b->s->dims[1], b->s->dims[2])) * VS * 0.5;
      r *= 0.8;   // the bounding sphere overstates a box's volume
      double lx = b->pos.x - wx * CELL, lz = b->pos.z - wz * CELL;
      if (lx < r || lz < r || lx > N * CELL - r || lz > N * CELL - r || b->pos.y - r > seaY + 1.5) continue;
      float* q = &bodyU[nb * 4]; q[0] = (float)lx; q[1] = (float)b->pos.y; q[2] = (float)lz; q[3] = (float)r;
      bodyK[nb] = (float)std::clamp(b->s->volume / (4.18879 * r * r * r), 0.03, 1.0); nb++;   // a thin lamp displaces its own volume, not its sphere's
    }
    bodiesLast = nb; const double fdt = std::min(dt, 0.05);
    if (fdt > 0) { GLuint p = prog[DISP]; setU(p, fdt); glUniform4fv(U(p, "uBody"), MAXB, bodyU.data()); glUniform1fv(U(p, "uBodyK"), MAXB, bodyK.data()); glUniform1i(U(p, "uNB"), nb); go(); }
    // fixed steps. When the GPU cannot keep up, the sea slows down instead of the frame rate collapsing
    acc = std::min(acc + dt, 4 * DT);
    while (acc >= DT) { step(); acc -= DT; stepsLast++; }
    if (fdt > 0) {
      float a0[2] = { (float)ageNow[0], (float)ageNow[1] }; for (double& a : ageNow) a = std::fmod(a + fdt / 1.7, 1.0);
      { GLuint p = prog[FOAM]; setU(p, fdt); glUniform1i(U(p, "uPar"), foamNew); glUniform2f(U(p, "uAge"), (float)ageNow[0], (float)ageNow[1]); glUniform2f(U(p, "uAgeOld"), a0[0], a0[1]); go(); foamNew ^= 1; }
      { GLuint p = prog[SPRAY_]; setU(p, fdt); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, buf[SPR]); glUniform3f(U(p, "uAnc"), float(wx * CELL - ancX), (float)seaY, float(wz * CELL - ancZ)); glUniform2f(U(p, "uCam"), float(ex - wx * CELL), float(ez - wz * CELL)); glUniform1i(U(p, "uSeed"), (int)(stepNo & 0xffffff) + 7); go(1, SPRAY / 256); }
    }
    // depths, flow and sound sums to the CPU (async)
    if (!copyPending) {
      { GLuint p = prog[EAR], zero[6] = {}; glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[EARB]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof zero, zero); setU(p, fdt); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, buf[EARB]);
        glUniform1i(U(p, "uPar"), foamNew); glUniform2f(U(p, "uCam"), float(ex - wx * CELL), float(ez - wz * CELL)); glUniform2f(U(p, "uRight"), (float)rgtX, (float)rgtZ); go(N / 32, N / 32); }
      glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT); glBindBuffer(0x8F37, readBuf);
      auto copy = [&](GLuint b, size_t at, size_t n) { glBindBuffer(0x8F36 /*COPY_READ*/, b); glCopyBufferSubData(0x8F36, 0x8F37, 0, at, n); };
      copy(buf[DEP], 0, NC * 4); copy(buf[VEL], NC * 4, NC * 4); copy(buf[EARB], NC * 8, 64);
      fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); rx = wx; rz = wz; copyPending = true;
    }
    glQueryCounter(tq[tqFrame % 4][1], 0x8E28); tqUsed[tqFrame % 4] = true;
  }

  // what another compute pass needs to read the sea surface on the GPU (slot order as slotAt)
  void sampler(float win[4], float cell[4], GLuint& b, GLuint& h) const {
    win[0] = (float)wx; win[1] = (float)wz; win[2] = (float)seaY; win[3] = !ok || !have ? 0.f : on ? 1.f : 2.f;
    cell[0] = (float)CELL; cell[1] = (float)N; b = buf[GND]; h = buf[DEP];
  }
  // surface at a world point from the CPU copy: false outside the window or on dry ground. flow: the water's velocity
  bool surfaceAt(double x, double z, double& top, double& d, V3* flow = nullptr) const {
    long long gx = (long long)std::floor(x / CELL), gz = (long long)std::floor(z / CELL);
    if (!have || gx < wx || gz < wz || gx >= wx + N || gz >= wz + N) return false;
    size_t s = (size_t)wrap(gz) * N + wrap(gx);
    if (on) { if (!haveDepth) return false; d = depth[s]; } else d = std::max(0.0, seaY - cpuB[s]);
    if (d < 0.004) return false;
    if (flow) *flow = on ? v3(half(vel[s] & 0xffff), 0, half(vel[s] >> 16)) : v3(0, 0, 0);
    top = cpuB[s] + d; return true;
  }
  static double half(uint32_t h) { int e = (h >> 10) & 31, m = h & 1023; double v = e == 0 ? m / 16777216.0 : std::ldexp(1024.0 + m, e - 25); return h & 0x8000 ? -v : v; }
  // buoyancy and drag on the CPU bodies (as water.h): per particle, the submerged part of its sphere, against the moving water
  std::unordered_map<int, bool> wasWet;
  void couple(World& w, double dt) {
    floatingLast = 0; if (!ok || !have) return;
    for (auto& up : w.bodies) {
      RigidBody* b = up.get();
      double r = b->s->triMesh ? b->s->meshR : len(v3(b->s->dims[0], b->s->dims[1], b->s->dims[2])) * VS * 0.5;
      double top0, d0; if (b->pos.y - r > seaY + 1.5) { if (b->pos.y - r > seaY + 2) wasWet[b->id] = false; continue; }
      V3 cur = v3(0, 0, 0);
      if (!surfaceAt(b->pos.x, b->pos.z, top0, d0, &cur) && !surfaceAt(b->pos.x + r, b->pos.z, top0, d0, &cur) && !surfaceAt(b->pos.x - r, b->pos.z, top0, d0, &cur)) continue;
      const float* W = w.worldParticles(b); size_t np = b->wpos.size() / 3; if (!np) continue;
      WaterForces wf(b, np); double sub = 0;
      for (size_t q = 0; q < np; q++) {
        double top, d; if (!surfaceAt(W[q * 3], W[q * 3 + 2], top, d)) continue;
        double f = std::clamp((top - (W[q * 3 + 1] - PR)) / (2 * PR), 0.0, 1.0); if (f <= 0) continue;
        sub += f;
        V3 p = v3(W[q * 3], W[q * 3 + 1], W[q * 3 + 2]), rr = p - b->pos, vl = b->v + cross(b->w, rr) - cur;
        wf.add(rr, vl, f, rho, dragLin, dragQuad);
      }
      bool& wet = wasWet[b->id]; if (sub > 0 && !wet && b->v.y < -0.8) splash = std::max(splash, (float)std::min(1.0, -b->v.y * 0.12 + r * 0.5)); wet = sub > 0;
      if (sub <= 0) continue;
      floatingLast++;
      if (len(cur) < 0.15 && wf.staysAsleep(b)) continue; if (b->sleeping) w.wake(b);
      wf.apply(b, dt, w.dt);
    }
  }

  // for shaders that draw the ground: wet sand and the light that the waves focus on it. Buffers at bindings 10 to 12
  void groundUniforms(GLuint p, double ex, double ey, double ez, const float* sun) {
    bool act = ok && have; glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 10, buf[DEP]); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 11, buf[WAT0 + cur]); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 12, buf[GND]);
    glUniform4f(U(p, "uSea"), (float)wx, (float)wz, float(seaY - ey), act && on ? 1.f : act ? 0.5f : 0.f); glUniform2f(U(p, "uInWin"), float(ex - wx * CELL), float(ez - wz * CELL)); glUniform3fv(U(p, "uSun"), 1, sun); glUniform1f(U(p, "uSeaT"), (float)std::fmod(time, 3600.0));
    double fx = std::floor(ex / CELL), fz = std::floor(ez / CELL); glUniform2i(U(p, "uEyeC"), (int)fx, (int)fz); glUniform2f(U(p, "uEyeF"), float(ex - fx * CELL), float(ez - fz * CELL));
  }

  // camera-relative rectangle of the window; false when not simulated
  bool planeRect(double ex, double ez, float r[4]) const {
    if (!ok || !have || !on) return false;
    r[0] = float(wx * CELL - ex); r[1] = float(wz * CELL - ez); r[2] = float((wx + N - 1) * CELL - ex); r[3] = float((wz + N - 1) * CELL - ez); return true;
  }
  // inside the renderer's water stage: target bound, depth test on, no depth write. refrTex: the finished picture without water
  void render(const Renderer::Frame& f, double ex, double ey, double ez, GLuint depthTex, GLuint refrTex, int w, int h, double farR) {
    if (!ok || !have || !on) return; bindAll();
    auto common = [&](GLuint p) {
      glUseProgram(p); glUniformMatrix4fv(U(p, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(U(p, "uProj"), 1, GL_FALSE, f.proj.m); glUniformMatrix4fv(U(p, "uInvProj"), 1, GL_FALSE, f.invProj.m); glUniformMatrix3fv(U(p, "uInvViewRot"), 1, GL_FALSE, f.invViewRot);
      glUniform2f(U(p, "uSize"), (float)w, (float)h); glUniform3fv(U(p, "uSunDir"), 1, f.sun); glUniform3fv(U(p, "uSunCol"), 1, f.sunCol); glUniform3fv(U(p, "uSkyHor"), 1, f.skyHor); glUniform3fv(U(p, "uSkyZen"), 1, f.skyZen);
      float o[3] = { (float)std::fmod(ex, 4096.0), 0, (float)std::fmod(ez, 4096.0) }; glUniform3fv(U(p, "uOrigin"), 1, o);
      glUniform1f(U(p, "uTime"), (float)std::fmod(time, 3600.0)); glUniform1f(U(p, "uFogK"), f.fogK); glUniform1f(U(p, "uUnder"), under ? 1.f : 0.f); glUniform1f(U(p, "uEyeDepth"), (float)eyeDepth);
      glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, depthTex); glUniform1i(U(p, "uDepth"), 0); glActiveTexture(GL_TEXTURE0 + 6); glBindTexture(GL_TEXTURE_2D, refrTex); glUniform1i(U(p, "uRefr"), 6); glActiveTexture(GL_TEXTURE0);
    };
    glBindVertexArray(vao); glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE);
    if (under) { common(fogP); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDrawArrays(GL_TRIANGLES, 0, 3); }
    common(draw); GLuint p = draw;
    glUniform4f(U(p, "uWin"), (float)wx, (float)wz, (float)seaY, (float)time); glUniform4fv(U(p, "uWv"), WAVES, wv); { float o[3] = { float(wx * CELL - ex), float(-ey), float(wz * CELL - ez) }; glUniform3fv(U(p, "uOrgRel"), 1, o); }
    glUniform1i(U(p, "uPar"), foamNew); glUniform2f(U(p, "uAge"), (float)ageNow[0], (float)ageNow[1]);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniform1f(U(p, "uFar"), 1.f); glUniform1f(U(p, "uFarR"), (float)farR); glDrawArrays(GL_TRIANGLES, 0, 24); glUniform1f(U(p, "uFar"), 0.f);
    int step[NB * NB]; std::vector<int> list[3];
    for (int bz = 0; bz < NB; bz++) for (int bx = 0; bx < NB; bx++) {
      double x0 = (wx + bx * BL) * CELL - ex, z0 = (wz + bz * BL) * CELL - ez, s = BL * CELL;
      double dx = std::max(0.0, std::max(x0, -x0 - s)), dz = std::max(0.0, std::max(z0, -z0 - s)), dist = std::sqrt(dx * dx + dz * dz + (ey - seaY) * (ey - seaY));
      int st = !lod || dist < 28 ? 1 : dist < 56 ? 2 : 4;
      if (blkHi[bz * NB + bx] > seaY - 1.2) st = std::min(st, dist < 48 ? 1 : 2);   // the surf and the shoreline keep their shape
      step[bz * NB + bx] = st;
    }
    blocksDrawn = trisDrawn = 0;
    for (int bz = 0; bz < NB; bz++) for (int bx = 0; bx < NB; bx++) {
      int k = bz * NB + bx; if (blkLo[k] > seaY + 1.8) continue;   // no water up there
      float c[3] = { float((wx + (bx + 0.5) * BL) * CELL - ex), float(seaY - ey), float((wz + (bz + 0.5) * BL) * CELL - ez) };
      if (!Renderer::visible(f.planes, c, 6.8f)) continue;
      auto nb = [&](int x, int z) { return x < 0 || z < 0 || x >= NB || z >= NB ? 1 : step[z * NB + x]; };
      auto& L = list[step[k] == 1 ? 0 : step[k] == 2 ? 1 : 2];
      L.insert(L.end(), { bx, bz, step[k], nb(bx - 1, bz) | nb(bx + 1, bz) << 8 | nb(bx, bz - 1) << 16 | nb(bx, bz + 1) << 24 });
    }
    std::vector<int> all; for (auto& L : list) all.insert(all.end(), L.begin(), L.end());
    if (!blkBuf) glGenBuffers(1, &blkBuf);
    if (!all.empty()) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, blkBuf); glBufferData(GL_SHADER_STORAGE_BUFFER, all.size() * 4, all.data(), GL_STREAM_DRAW); }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, blkBuf);
    for (int i = 0, base = 0; i < 3; i++) { int cnt = (int)list[i].size() / 4, st = 1 << i, n = BL / st; if (!cnt) continue;
      glUniform1i(U(p, "uBase"), base); glUniform1i(U(p, "uStep"), st); glDrawArraysInstanced(GL_TRIANGLES, 0, n * n * 6, cnt); base += cnt; blocksDrawn += cnt; trisDrawn += cnt * n * n * 2; }
    if (!under) { common(sprayP); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, buf[SPR]); glUniform3f(U(sprayP, "uAncRel"), float(ancX - ex), float(seaY - ey), float(ancZ - ez)); glDrawArraysInstanced(GL_TRIANGLES, 0, 6, SPRAY); }
    glDisable(GL_BLEND); glDepthMask(GL_TRUE);
  }
  // test: water in the window (m^3), fastest flow (m/s), cells that are not a number. Waits for the GPU
  struct Sums { double water = 0, fastest = 0; int bad = 0; };
  Sums measure() { std::vector<float> u((size_t)N * N * 4); glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[WAT0 + cur]); glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, u.size() * 4, u.data()); Sums s;
    for (size_t i = 0; i < u.size(); i += 4) { if (!std::isfinite(u[i]) || !std::isfinite(u[i + 1]) || !std::isfinite(u[i + 2])) { s.bad++; continue; } s.water += u[i] * CELL * CELL; if (u[i] > 0.02) s.fastest = std::max(s.fastest, std::hypot((double)u[i + 1], (double)u[i + 2]) / u[i]); } return s; }
};

} // namespace sea
