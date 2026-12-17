// AtomicsVoxelEngine native — "voxel water" on the GPU: the mass-conserving cellular automaton of water.h in compute.
//
// A cell holds 0..255 (255 = full), four cells per uint along x. Every pass updates the one cell buffer in place:
//   * fall:   one thread owns four whole columns and walks them bottom-up, so a block of water drops as one piece
//             (up to 4 cells per step, ~4.8 m/s). The same walk lifts water out of cells a body occupies.
//   * spread: four pairwise exchanges (x even, x odd, z even, z odd). Each pair of neighbours has one owner that takes
//             from one cell exactly what it gives to the other: no water is made or lost, whatever the thread order.
// Only bricks (16^3 cells) that changed in the last step, and their neighbours, are dispatched (indirect), so settled
// water costs nothing. After the steps of a frame the changed columns get a new surface height (drawn straight from
// the GPU buffer) and cells of falling water emit their visible faces for an indirect draw.
// The CPU reads surface heights one or two frames late for buoyancy; bodies send their occupied cells back.
#pragma once
#include "glload.h"
#include "physics.h"
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>

constexpr int VW_MAXBLK = 65536, VW_MAXFACE = 1 << 20;

static const char* VW_COMMON = R"GLSL(#version 450
layout(std430, binding = 0) buffer Cells { uint m[]; };
layout(std430, binding = 1) readonly buffer Solid { uint sol[]; };   // one bit per cell
layout(std430, binding = 2) buffer Block { uint blk[]; };            // one bit per cell: occupied by a body
layout(std430, binding = 3) buffer Chg { uint chg[]; };              // per brick: last step it changed
layout(std430, binding = 4) buffer Lists { uint lst[]; };            // active bricks, then active brick columns
layout(std430, binding = 5) buffer Args { uint args[]; };            // dispatch(bricks) 0..2, dispatch(columns) 4..6
layout(std430, binding = 6) buffer Raw { uint raw[]; };              // per column: surface (1/256 cell) | bottom << 16 | needs fill << 24 | has water << 25
layout(std430, binding = 7) buffer Surf { uint surf[]; };            // per column: surface | bottom << 16, 0xFFFF = dry
layout(std430, binding = 8) buffer Sums { uint sums[]; };            // per brick column: water, wet cells
layout(std430, binding = 9) buffer Faces { uint face[]; };           // falling water: cell * 8 + face
layout(std430, binding = 10) buffer Cmd { uint cmd[]; };
layout(std430, binding = 11) readonly buffer BCells { uint bc[]; };  // cells occupied by bodies: the old list, then the new one
uniform ivec4 uN;      // cells x, y, z; step number
uniform ivec4 uP;      // pass parameters
#define NXW (uN.x >> 2)
#define BX ((uN.x + 15) >> 4)
#define BY ((uN.y + 15) >> 4)
#define BZ ((uN.z + 15) >> 4)
uint wi(int wx, int y, int z) { return uint(wx + NXW * (z + uN.z * y)); }
uint nib(uint bits, uint w) { return (bits >> ((w & 7u) * 4u)) & 15u; }
ivec4 unp(uint w) { return ivec4(w & 255u, (w >> 8) & 255u, (w >> 16) & 255u, w >> 24); }
uint pck(ivec4 a) { return uint(a.x) | uint(a.y) << 8 | uint(a.z) << 16 | uint(a.w) << 24; }
ivec4 lanes(uint n) { return ivec4(n & 1u, (n >> 1) & 1u, (n >> 2) & 1u, n >> 3); }
uint solN(uint w) { return nib(sol[w >> 3], w); }
uint shutN(uint w) { return nib(sol[w >> 3] | blk[w >> 3], w); }      // solid or occupied: water may not enter
void mark(int wx, int y, int z) { chg[(wx >> 2) + BX * ((z >> 4) + BZ * (y >> 4))] = uint(uN.w); }
)GLSL";

static const char* VW_KERNELS[] = {
// 0 list: bricks to run = changed since step uP.x, or next to one that did
R"GLSL(layout(local_size_x = 64) in; 
void main() {
  int b = int(gl_GlobalInvocationID.x), bxz = BX * BZ;
  if (b < bxz * BY) {
    int x = b % BX, z = (b / BX) % BZ, y = b / bxz; uint s = uint(uP.x);
    bool on = chg[b] >= s || (x > 0 && chg[b - 1] >= s) || (x < BX - 1 && chg[b + 1] >= s) || (z > 0 && chg[b - BX] >= s) || (z < BZ - 1 && chg[b + BX] >= s)
      || (y > 0 && chg[b - bxz] >= s) || (y < BY - 1 && chg[b + bxz] >= s);
    if (on) lst[atomicAdd(args[0], 1u)] = uint(b);
  }
  if (b < bxz) {
    int x = b % BX, z = b / BX; uint s = uint(uP.x); bool on = false;
    for (int y = 0; y < BY && !on; y++) { int k = b + y * bxz; on = chg[k] >= s || (x > 0 && chg[k - 1] >= s) || (x < BX - 1 && chg[k + 1] >= s) || (z > 0 && chg[k - BX] >= s) || (z < BZ - 1 && chg[k + BX] >= s); }
    if (on) lst[bxz * BY + int(atomicAdd(args[4], 1u))] = uint(b);
  }
})GLSL",
// 1 fall: whole columns, bottom-up, four at a time; v1..v4 are the four cells below the current one
R"GLSL(layout(local_size_x = 4, local_size_y = 16) in;
void main() {
  int col = int(lst[BX * BZ * BY + int(gl_WorkGroupID.x)]); int wx = (col % BX) * 4 + int(gl_LocalInvocationID.x), z = (col / BX) * 16 + int(gl_LocalInvocationID.y);
  if (wx >= NXW || z >= uN.z) return;
  ivec4 v[4], o[4]; uint r[4]; for (int k = 0; k < 4; k++) { v[k] = ivec4(0); o[k] = ivec4(0); r[k] = 0u; }
  ivec4 carry = ivec4(0), back = ivec4(0), backY = ivec4(0);
  for (int y = 0; y < uN.y + 4; y++) {
    ivec4 a = ivec4(0), op = ivec4(0); uint w0 = 0u;
    if (y < uN.y) {
      uint i = wi(wx, y, z); w0 = m[i]; a = unp(w0); uint sn = solN(i); op = 1 - lanes(shutN(i)); ivec4 sd = lanes(sn), bd = (1 - op) * (1 - sd);
      carry += a * bd; a -= a * bd;                                       // a body is here: its water moves up to the next free cell
      ivec4 t = min(carry, 255 - a) * op; a += t; carry -= t;
      ivec4 hit = sd * ivec4(greaterThan(carry, ivec4(0)));               // a ceiling: what is left goes back below it
      back += carry * hit; backY = backY * (1 - hit) + y * hit; carry -= carry * hit;
      ivec4 m1 = o[0], m2 = m1 * o[1] * ivec4(equal(v[0] + v[1], ivec4(0))), m3 = m2 * o[2] * ivec4(equal(v[2], ivec4(0))), m4 = m3 * o[3] * ivec4(equal(v[3], ivec4(0)));
      ivec4 s1 = m1 - m2, s2 = m2 - m3, s3 = m3 - m4;
      ivec4 mv = min(a, 255 - (v[0] * s1 + v[1] * s2 + v[2] * s3 + v[3] * m4)) * m1;
      a -= mv; v[0] += mv * s1; v[1] += mv * s2; v[2] += mv * s3; v[3] += mv * m4;
    }
    int yo = y - 4; if (yo >= 0) { uint nw = pck(v[3]); if (nw != r[3]) { m[wi(wx, yo, z)] = nw; mark(wx, yo, z); } }
    v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = a; o[3] = o[2]; o[2] = o[1]; o[1] = o[0]; o[0] = op; r[3] = r[2]; r[2] = r[1]; r[1] = r[0]; r[0] = w0;
  }
  back += carry; backY = backY * ivec4(equal(carry, ivec4(0))) + uN.y * ivec4(greaterThan(carry, ivec4(0)));
  if (back != ivec4(0)) for (int l = 0; l < 4; l++) for (int y = backY[l] - 1; y >= 0 && back[l] > 0; y--) {
    uint i = wi(wx, y, z); if (((solN(i) >> l) & 1u) == 1u) break;
    int a = int((m[i] >> (8 * l)) & 255u), t = min(back[l], 255 - a); if (t > 0) { m[i] += uint(t) << (8 * l); back[l] -= t; mark(wx, y, z); }
  }
})GLSL",
// 2 spread: pairwise exchange with the neighbour in x or z. uP.x: 0 x even, 1 x odd, 2 z even, 3 z odd
R"GLSL(layout(local_size_x = 4, local_size_y = 16, local_size_z = 16) in;
ivec4 falls(int wx, int y, int z) {   // 1 where the cell below could take water: such a cell drains, so it fills faster
  if (y == 0) return ivec4(0); uint i = wi(wx, y - 1, z); return (1 - lanes(shutN(i))) * ivec4(lessThan(unp(m[i]), ivec4(255)));
}
ivec4 flow(ivec4 a, ivec4 b, ivec4 oa, ivec4 ob, ivec4 fa, ivec4 fb) {   // water from a to b (negative: b to a)
  ivec4 d = a - b, p = abs(d), up = ivec4(greaterThan(d, ivec4(0))), dst = up * ob + (1 - up) * oa, dr = up * fb + (1 - up) * fa;
  // standing water levels down to 1 unit per cell; a thin film stops at 5 so a puddle keeps an edge
  ivec4 film = ivec4(lessThan(max(a, b), ivec4(24)));
  ivec4 q = dr * (p / 2) + (1 - dr) * ((1 - film) * ((p + 1) / 3) + film * (p / 3) * ivec4(greaterThanEqual(p, ivec4(5))));
  return sign(d) * q * dst;
}
void main() {
  int b = int(lst[gl_WorkGroupID.x]); ivec3 L = ivec3(gl_LocalInvocationID); int wx = (b % BX) * 4 + L.x, z = ((b / BX) % BZ) * 16 + L.y, y = (b / (BX * BZ)) * 16 + L.z;
  if (wx >= NXW || z >= uN.z || y >= uN.y) return;
  uint i = wi(wx, y, z); int ph = uP.x;
  if (ph >= 2) {
    if ((z & 1) != ph - 2 || z + 1 >= uN.z) return;
    uint j = wi(wx, y, z + 1), wa = m[i], wb = m[j]; if (wa == wb) return;
    ivec4 A = unp(wa), B = unp(wb), f = flow(A, B, 1 - lanes(shutN(i)), 1 - lanes(shutN(j)), falls(wx, y, z), falls(wx, y, z + 1));
    if (f != ivec4(0)) { m[i] = pck(A - f); m[j] = pck(B + f); mark(wx, y, z); mark(wx, y, z + 1); }
    return;
  }
  uint wa = m[i]; ivec4 A = unp(wa), oa = 1 - lanes(shutN(i));
  if (ph == 0) {
    if (A.x == A.y && A.z == A.w) return;
    ivec4 fl = falls(wx, y, z), f = flow(ivec4(A.x, A.z, 0, 0), ivec4(A.y, A.w, 0, 0), ivec4(oa.x, oa.z, 0, 0), ivec4(oa.y, oa.w, 0, 0), ivec4(fl.x, fl.z, 0, 0), ivec4(fl.y, fl.w, 0, 0));
    if (f.xy != ivec2(0)) { m[i] = pck(A + ivec4(-f.x, f.x, -f.y, f.y)); mark(wx, y, z); }
    return;
  }
  // x odd: cells 1-2 of this word, and cell 3 with cell 0 of the next word. Other threads change the other bytes of both
  // words at the same time, so the change is added atomically; every byte stays within 0..255, so no carry crosses.
  bool nx = wx + 1 < NXW; uint j = i + 1u; ivec4 B = nx ? unp(m[j]) : ivec4(0), ob = nx ? 1 - lanes(shutN(j)) : ivec4(0);
  if (A.y == A.z && (!nx || A.w == B.x)) return;
  ivec4 fl = falls(wx, y, z), fn = nx ? falls(wx + 1, y, z) : ivec4(0);
  ivec4 f = flow(ivec4(A.y, A.w, 0, 0), ivec4(A.z, B.x, 0, 0), ivec4(oa.y, oa.w, 0, 0), ivec4(oa.z, ob.x, 0, 0), ivec4(fl.y, fl.w, 0, 0), ivec4(fl.z, fn.x, 0, 0)); if (!nx) f.y = 0;
  if (f.xy != ivec2(0)) { atomicAdd(m[i], (uint(f.x) << 16) - (uint(f.x) << 8) - (uint(f.y) << 24)); mark(wx, y, z); }
  if (f.y != 0) { atomicAdd(m[j], uint(f.y)); mark(wx + 1, y, z); }
})GLSL",
// 3 surface: per column the top of the highest water that rests on something, scanning down; and the column's total
R"GLSL(layout(local_size_x = 4, local_size_y = 16) in; shared uint sumW, sumC;
void main() {
  int col = int(lst[BX * BZ * BY + int(gl_WorkGroupID.x)]); int wx = (col % BX) * 4 + int(gl_LocalInvocationID.x), z = (col / BX) * 16 + int(gl_LocalInvocationID.y);
  if (gl_LocalInvocationIndex == 0u) { sumW = 0u; sumC = 0u; } barrier();
  if (wx < NXW && z < uN.z) {
    int run[4] = int[4](-1, -1, -1, -1), top[4] = int[4](-1, -1, -1, -1), bot[4] = int[4](0, 0, 0, 0); bool fill[4] = bool[4](false, false, false, false), under[4] = fill, done[4] = fill, rf[4] = fill; uint sw = 0u, sc = 0u;
    for (int y = uN.y - 1; y >= -1; y--) {
      uint i = y >= 0 ? wi(wx, y, z) : 0u, w = y >= 0 ? m[i] : 0u, sn = y >= 0 ? solN(i) : 15u, bn = y >= 0 ? shutN(i) & ~sn : 0u;
      for (int l = 0; l < 4; l++) {
        int a = int((w >> (8 * l)) & 255u); if (a > 0) { sw += uint(a); sc++; }
        if (done[l]) continue;
        if (((sn >> l) & 1u) == 1u) { if (run[l] >= 0 || under[l]) { done[l] = true; top[l] = run[l]; bot[l] = y + 1; rf[l] = run[l] < 0 || fill[l]; } under[l] = false; }
        else if (((bn >> l) & 1u) == 1u) under[l] = true;
        else if (a > 0) { if (run[l] < 0) { run[l] = y * 256 + (a * 256 + 127) / 255; fill[l] = under[l]; } under[l] = false; }
        else { run[l] = -1; fill[l] = false; under[l] = false; }
      }
    }
    for (int l = 0; l < 4; l++) raw[wx * 4 + l + uN.x * z] = (top[l] >= 0 ? uint(top[l]) | 1u << 25 : 0xFFFFu) | uint(bot[l]) << 16 | (rf[l] ? 1u << 24 : 0u);
    atomicAdd(sumW, sw); atomicAdd(sumC, sc);
  }
  barrier(); if (gl_LocalInvocationIndex == 0u) { sums[col * 2] = sumW; sums[col * 2 + 1] = sumC; }
})GLSL",
// 4 fill: a column a body stands in has no surface of its own: it takes the mean of the open water around the body
R"GLSL(layout(local_size_x = 16, local_size_y = 16) in;
void main() {
  int col = int(lst[BX * BZ * BY + int(gl_WorkGroupID.x)]); ivec2 c = ivec2(col % BX, col / BX) * 16 + ivec2(gl_LocalInvocationID.xy); if (c.x >= uN.x || c.y >= uN.z) return;
  uint r = raw[c.x + uN.x * c.y]; uint bot = (r >> 16) & 255u, top = r & 0xFFFFu;
  if ((r & (1u << 24)) != 0u) {
    const ivec2 D[4] = ivec2[4](ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1)); uint s = 0u, n = 0u;
    for (int d = 0; d < 4; d++) for (int k = 1; k <= 24; k++) { ivec2 q = c + D[d] * k; if (q.x < 0 || q.y < 0 || q.x >= uN.x || q.y >= uN.z) break;
      uint t = raw[q.x + uN.x * q.y]; if ((t & (1u << 24)) != 0u) continue; if ((t & (1u << 25)) != 0u && (t & 0xFFFFu) > bot * 256u) { s += t & 0xFFFFu; n++; } break; }
    if (n > 0u) top = s / n;
  }
  surf[c.x + uN.x * c.y] = top | bot << 16;
})GLSL",
// 5 faces of falling water (cells above the resting surface)
R"GLSL(layout(local_size_x = 4, local_size_y = 16) in;
int cellAt(int x, int y, int z) { return int((m[wi(x >> 2, y, z)] >> (8 * (x & 3))) & 255u); }
bool solidAt(int x, int y, int z) { uint i = wi(x >> 2, y, z); return ((solN(i) >> (x & 3)) & 1u) == 1u; }
void put(uint c, uint f) { uint k = atomicAdd(cmd[1], 1u); if (k < MAXFACE) face[k] = c * 8u + f; }
void side(int x, int y, int z, uint c, uint f) { if (x < 0 || z < 0 || x >= uN.x || z >= uN.z || solidAt(x, y, z) || cellAt(x, y, z) > 0) return; put(c, f); }
void main() {
  int col = int(lst[BX * BZ * BY + int(gl_WorkGroupID.x)]); int wx = (col % BX) * 4 + int(gl_LocalInvocationID.x), z = (col / BX) * 16 + int(gl_LocalInvocationID.y);
  if (wx >= NXW || z >= uN.z) return;
  int top[4]; for (int l = 0; l < 4; l++) { uint s = raw[wx * 4 + l + uN.x * z]; top[l] = (s & (1u << 25)) != 0u ? int((s & 0xFFFFu) + 255u) / 256 : 0; }
  for (int y = min(min(top[0], top[1]), min(top[2], top[3])); y < uN.y; y++) {
    uint w = m[wi(wx, y, z)]; if (w == 0u) continue;
    for (int l = 0; l < 4; l++) {
      if (y < top[l] || ((w >> (8 * l)) & 255u) == 0u) continue;
      int x = wx * 4 + l; uint c = uint(x + uN.x * (z + uN.z * y));
      if (y + 1 >= uN.y || (!solidAt(x, y + 1, z) && cellAt(x, y + 1, z) == 0)) put(c, 0u);
      if (y > 0 && !solidAt(x, y - 1, z) && cellAt(x, y - 1, z) < 255) put(c, 1u);
      side(x - 1, y, z, c, 2u); side(x + 1, y, z, c, 3u); side(x, y, z - 1, c, 4u); side(x, y, z + 1, c, 5u);
    }
  }
})GLSL",
// 6 edit a box of cells: uP.w 0 fill, 1 empty a sphere, 2 drop water from cells that became solid
R"GLSL(layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in; uniform ivec4 uHi; uniform vec4 uSph;
void main() {
  ivec3 g = ivec3(gl_GlobalInvocationID); int wx = (uP.x >> 2) + g.x, y = uP.y + g.y, z = uP.z + g.z; if (wx * 4 > uHi.x || y > uHi.y || z > uHi.z || wx >= NXW) return;
  uint i = wi(wx, y, z), w = m[i], sn = solN(i), o = w;
  for (int l = 0; l < 4; l++) { int x = wx * 4 + l; uint mask = 255u << (8 * l); if (x < uP.x || x > uHi.x) continue;
    if (((sn >> l) & 1u) == 1u) w &= ~mask; else if (uP.w == 0) w |= mask; else if (uP.w == 1 && distance(vec3(x, y, z) + 0.5, uSph.xyz) <= uSph.w) w &= ~mask; }
  if (w != o) m[i] = w; mark(wx, y, z);
})GLSL",
// 7 body cells: free the old list, occupy the new one (uP: start, count, occupy)
R"GLSL(layout(local_size_x = 64) in;
void main() {
  uint k = gl_GlobalInvocationID.x; if (k >= uint(uP.y)) return; uint c = bc[uint(uP.x) + k], b = 1u << (c & 31u);
  if (uP.z == 1) atomicOr(blk[c >> 5], b); else atomicAnd(blk[c >> 5], ~b);
  int x = int(c) % uN.x, r = int(c) / uN.x; mark(x >> 2, r / uN.z, r % uN.z);
})GLSL",
};
enum { VK_LIST, VK_FALL, VK_SPREAD, VK_SURF, VK_FILL, VK_FACES, VK_EDIT, VK_BLOCK, VK_N };

struct GpuVoxelWater {
  int NX = 0, NY = 0, NZ = 0; size_t N = 0; int ox = 0, oy = 0, oz = 0; V3 O;   // window origin in cells and metres
  GLuint prog[VK_N] = {}; GLint lN[VK_N] = {}, lP[VK_N] = {}; GLuint buf[12] = {}, readBuf = 0; std::string error; bool ok = false;
  std::vector<uint32_t> solidBits, top, sums, blkOld, blkNew; char* readPtr = nullptr; GLsync fence = nullptr; size_t readSize = 0;
  bool warm = false, haveTop = false, live = false, surfDirty = false; int quiet = 0; uint32_t step = 2, firstStep = 2; long long total = 0; size_t wetCells = 0;
  bool trace = false; std::string traceLog;   // tests: forces on every wet body
  double rho = 1000, dragLin = 4, dragQuad = 0.5;
  GLuint tq[4][2] = {}; bool tqUsed[4] = {}; int tqf = 0; double gpuMs = 0; int stepsLast = 0;

  bool compile() {
    if (ok) return true;
    for (int k = 0; k < VK_N; k++) {
      std::string src = std::string(VW_COMMON) + "#define MAXFACE " + std::to_string(VW_MAXFACE) + "u\n" + VW_KERNELS[k]; const char* s = src.c_str(); char log[4096]; GLint r;
      GLuint sh = glCreateShader(GL_COMPUTE_SHADER); glShaderSource(sh, 1, &s, nullptr); glCompileShader(sh); glGetShaderiv(sh, GL_COMPILE_STATUS, &r);
      if (!r) { glGetShaderInfoLog(sh, 4096, nullptr, log); error = "voxel water kernel " + std::to_string(k) + ": " + log; return false; }
      GLuint p = glCreateProgram(); glAttachShader(p, sh); glLinkProgram(p); glDeleteShader(sh); glGetProgramiv(p, GL_LINK_STATUS, &r);
      if (!r) { glGetProgramInfoLog(p, 4096, nullptr, log); error = "voxel water link " + std::to_string(k) + ": " + log; return false; }
      prog[k] = p; lN[k] = glGetUniformLocation(p, "uN"); lP[k] = glGetUniformLocation(p, "uP");
    }
    for (auto& t : tq) glGenQueries(2, t);
    return ok = true;
  }
  int bx() const { return (NX + 15) / 16; } int by() const { return (NY + 15) / 16; } int bz() const { return (NZ + 15) / 16; }
  void release() {
    if (fence) glDeleteSync(fence); fence = nullptr; if (buf[0]) glDeleteBuffers(12, buf); if (readBuf) glDeleteBuffers(1, &readBuf);
    memset(buf, 0, sizeof buf); readBuf = 0; readPtr = nullptr; NX = NY = NZ = 0; N = 0; live = haveTop = false; total = 0; wetCells = 0; blkOld.clear();
  }
  bool init(const VoxelGrid& g) { return initWindow(g, g.nx / 2, g.ny / 2, g.nz / 2, 0, 0, 0); }
  // a box of cells at cell offset (x0, y0, z0): the room uses the whole grid, the streamed world a window round the player
  bool initWindow(const VoxelGrid& g, int nx, int ny, int nz, int x0, int y0, int z0) {
    if (!compile()) { OutputDebugStringA(error.c_str()); return false; }
    ox = x0; oy = y0; oz = z0; O = v3(ox * PS, oy * PS, oz * PS);
    if (nx != NX || ny != NY || nz != NZ) {
      release(); NX = nx; NY = ny; NZ = nz; N = (size_t)NX * NY * NZ; size_t bricks = (size_t)bx() * by() * bz(), cols = (size_t)bx() * bz(), C = (size_t)NX * NZ;
      size_t sz[12] = { N, N / 8, N / 8, bricks * 4, (bricks + cols) * 4, 32, C * 4, C * 4, cols * 8, (size_t)VW_MAXFACE * 4, 16, (size_t)VW_MAXBLK * 8 };
      glGenBuffers(12, buf); for (int i = 0; i < 12; i++) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[i]); glBufferData(GL_SHADER_STORAGE_BUFFER, sz[i], nullptr, GL_DYNAMIC_COPY); }
      readSize = C * 4 + cols * 8; glGenBuffers(1, &readBuf); glBindBuffer(0x8F37, readBuf);
      glBufferStorage(0x8F37, readSize, nullptr, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT | GL_CLIENT_STORAGE_BIT);
      readPtr = (char*)glMapBufferRange(0x8F37, 0, readSize, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
      top.assign(C, 0xFFFF); sums.assign(cols * 2, 0);
    }
    solidBits.assign(N / 32, 0);
    for (int y = 0; y < NY; y++) for (int z = 0; z < NZ; z++) for (int x = 0; x < NX; x += 16) { size_t k = x + (size_t)NX * (z + (size_t)NZ * y); solidBits[k >> 5] |= g.occ2Row(x + ox, 16, y + oy, z + oz) << (k & 31); }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[1]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, solidBits.size() * 4, solidBits.data());
    zero(buf[2]); clear();
    if (!warm) {   // drivers finish compiling a shader on its first dispatch: do that now, at load, with a cup of water
      warm = true; uint32_t one = NX * (NZ / 2) + NX / 2, pair[1] = { one }; live = true; editBox(NX / 2, NY / 2, NZ / 2, NX / 2 + 4, NY / 2 + 4, NZ / 2 + 4, 0);
      glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[11]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 4, pair); use(VK_BLOCK, 0, 1, 1); glDispatchCompute(1, 1, 1); barrier();
      run(2); glFinish(); clear();
    }
    return true;
  }
  static void zero(GLuint b, uint32_t v = 0) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, b); glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &v); }
  void clear() {
    if (!N) return;
    zero(buf[0]); zero(buf[2]); zero(buf[3]); zero(buf[6], 0xFFFF); zero(buf[7], 0xFFFF); zero(buf[8]); uint32_t c[4] = { 6, 0, 0, 0 }; glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[10]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 16, c);
    if (fence) { glDeleteSync(fence); fence = nullptr; }
    std::fill(top.begin(), top.end(), 0xFFFF); std::fill(sums.begin(), sums.end(), 0); blkOld.clear(); live = haveTop = false; total = 0; wetCells = 0; step = firstStep = 2;
  }
  void bindAll() { for (int i = 0; i < 12; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, buf[i]); }
  void use(int k, int a = 0, int b = 0, int c = 0, int d = 0) { int n[4] = { NX, NY, NZ, (int)step }, p[4] = { a, b, c, d }; glUseProgram(prog[k]); glUniform4iv(lN[k], 1, n); glUniform4iv(lP[k], 1, p); }
  void barrier() { glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT); }

  bool contains(V3 p) const { V3 l = p - O; return l.x >= 0 && l.y >= 0 && l.z >= 0 && l.x < NX * PS && l.y < NY * PS && l.z < NZ * PS; }
  void editBox(int x0, int y0, int z0, int x1, int y1, int z1, int mode, const float* sph = nullptr) {   // inclusive cells
    x0 = std::max(x0, 0); y0 = std::max(y0, 0); z0 = std::max(z0, 0); x1 = std::min(x1, NX - 1); y1 = std::min(y1, NY - 1); z1 = std::min(z1, NZ - 1); if (x0 > x1 || y0 > y1 || z0 > z1) return;
    bindAll(); use(VK_EDIT, x0, y0, z0, mode); int hi[4] = { x1, y1, z1, 0 }; glUniform4iv(glGetUniformLocation(prog[VK_EDIT], "uHi"), 1, hi); if (sph) glUniform4fv(glGetUniformLocation(prog[VK_EDIT], "uSph"), 1, sph);
    glDispatchCompute(((x1 >> 2) - (x0 >> 2)) / 4 + 1, (y1 - y0) / 4 + 1, (z1 - z0) / 4 + 1); barrier();
  }
  // pour a box of water (world metres), full cells; returns the cells that are not solid
  int add(V3 lo, V3 hi) {
    if (!N) return 0; lo = lo - O; hi = hi - O; int a[3] = { std::max(0, (int)(lo.x / PS)), std::max(0, (int)(lo.y / PS)), std::max(0, (int)(lo.z / PS)) }, b[3] = { std::min(NX, (int)(hi.x / PS)) - 1, std::min(NY, (int)(hi.y / PS)) - 1, std::min(NZ, (int)(hi.z / PS)) - 1 };
    int n = 0; for (int y = a[1]; y <= b[1]; y++) for (int z = a[2]; z <= b[2]; z++) for (int x = a[0]; x <= b[0]; x++) { size_t k = x + (size_t)NX * (z + (size_t)NZ * y); n += !((solidBits[k >> 5] >> (k & 31)) & 1); }
    if (n) { editBox(a[0], a[1], a[2], b[0], b[1], b[2], 0); live = true; quiet = 0; total += 255ll * n; wetCells += n; }
    return n;
  }
  void removeSphere(V3 c, double r) {
    if (!live) return; c = (c - O) * (1 / PS); double q = r / PS; float s[4] = { (float)c.x, (float)c.y, (float)c.z, (float)q };
    editBox((int)std::floor(c.x - q), (int)std::floor(c.y - q), (int)std::floor(c.z - q), (int)std::ceil(c.x + q), (int)std::ceil(c.y + q), (int)std::ceil(c.z + q), 1, s);
  }
  // the static world changed inside a box of cells: new solid bits, water leaves filled cells and runs into dug ones
  void refreshBox(const VoxelGrid& g, int x0, int y0, int z0, int x1, int y1, int z1) {
    x0 = std::max(x0, 0); y0 = std::max(y0, 0); z0 = std::max(z0, 0); x1 = std::min(x1, NX - 1); y1 = std::min(y1, NY - 1); z1 = std::min(z1, NZ - 1); if (!N || x0 > x1 || y0 > y1 || z0 > z1) return;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[1]);
    for (int y = y0; y <= y1; y++) {
      for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) { size_t k = x + (size_t)NX * (z + (size_t)NZ * y); uint32_t b = 1u << (k & 31); if (g.isOcc2(x + ox, y + oy, z + oz)) solidBits[k >> 5] |= b; else solidBits[k >> 5] &= ~b; }
      size_t a = (size_t)NX * (z0 + (size_t)NZ * y) / 32, e = (size_t)NX * (z1 + 1 + (size_t)NZ * y) / 32; glBufferSubData(GL_SHADER_STORAGE_BUFFER, a * 4, (e - a) * 4, &solidBits[a]);
    }
    if (live) editBox(x0 - 1, y0 - 1, z0 - 1, x1 + 1, y1 + 1, z1 + 1, 2);
  }
  double litres() const { return total / 255.0 * PS * PS * PS * 1000; }
  size_t cells() const { return wetCells; }

  // surface heights that arrived since last frame
  void poll() {
    if (!fence) return; GLenum r = glClientWaitSync(fence, 0, 0); if (r != GL_ALREADY_SIGNALED && r != GL_CONDITION_SATISFIED) return;
    glDeleteSync(fence); fence = nullptr; memcpy(top.data(), readPtr, top.size() * 4); memcpy(sums.data(), readPtr + top.size() * 4, sums.size() * 4); haveTop = true;
    long long t = 0; size_t c = 0; for (size_t i = 0; i < sums.size(); i += 2) { t += sums[i]; c += sums[i + 1]; }
    if (++quiet > 3) { total = t; wetCells = c; if (!c) live = false; }   // the first copies after a pour may predate it
  }
  // bodies: occupy their cells (the water there moves out), buoyancy and drag per particle on the read-back surface
  void couple(World& w, double dt) {
    poll(); if (!live || !haveTop) return;
    blkNew.clear(); const int BXn = bx(), BZn = bz();
    for (auto& up : w.bodies) {
      RigidBody* b = up.get(); const double* a = b->aabb; bool wet = false;
      int x0 = std::max(0, (int)std::floor((a[0] - O.x) / PS / 16 - 0.1)), x1 = std::min(BXn - 1, (int)std::floor((a[3] - O.x) / PS / 16 + 0.1)), z0 = std::max(0, (int)std::floor((a[2] - O.z) / PS / 16 - 0.1)), z1 = std::min(BZn - 1, (int)std::floor((a[5] - O.z) / PS / 16 + 0.1));
      for (int z = z0; z <= z1 && !wet; z++) for (int x = x0; x <= x1; x++) if (sums[(size_t)(z * BXn + x) * 2 + 1]) { wet = true; break; }
      if (!wet) continue;
      const float* W = w.worldParticles(b); size_t np = b->wpos.size() / 3; if (!np) continue;
      WaterForces wf(b, np); double sub = 0;
      for (size_t q = 0; q < np; q++) {
        int x = (int)std::floor((W[q * 3] - O.x) / PS), y = (int)std::floor((W[q * 3 + 1] - O.y) / PS), z = (int)std::floor((W[q * 3 + 2] - O.z) / PS);
        if (x < 0 || y < 0 || z < 0 || x >= NX || y >= NY || z >= NZ) continue;
        size_t k = x + (size_t)NX * (z + (size_t)NZ * y); if (!((solidBits[k >> 5] >> (k & 31)) & 1) && blkNew.size() < (size_t)VW_MAXBLK) blkNew.push_back((uint32_t)k);
        uint32_t s = top[x + (size_t)NX * z]; if ((s & 0xFFFF) == 0xFFFF) continue;
        double h = (s & 0xFFFF) / 256.0 * PS, py = W[q * 3 + 1] - O.y; if (py + PR < ((s >> 16) & 255) * PS) continue;   // the water is on a shelf above this particle
        double f = std::clamp((h - (py - PR)) / (2 * PR), 0.0, 1.0); if (f <= 0) continue;
        sub += f; V3 p = v3(W[q * 3], W[q * 3 + 1], W[q * 3 + 2]), r = p - b->pos, vel = b->v + cross(b->w, r);
        wf.add(r, vel, f, rho, dragLin, dragQuad);
      }
      if (sub <= 0) continue;
      if (wf.staysAsleep(b)) continue; if (b->sleeping) w.wake(b);
      if (trace) { char tb[300]; double c8[4] = { 0, 0, 0, 0 }; for (size_t q = 0; q < np; q++) { int x = (int)std::floor((W[q * 3] - O.x) / PS), z = (int)std::floor((W[q * 3 + 2] - O.z) / PS); if (x < 0 || z < 0 || x >= NX || z >= NZ) continue; uint32_t s = top[x + (size_t)NX * z]; if ((s & 0xFFFF) == 0xFFFF) c8[0]++; else { c8[1]++; c8[2] += (s & 0xFFFF) / 256.0 * PS; c8[3] = std::max(c8[3], ((s >> 16) & 255) * PS); } }
        snprintf(tb, sizeof tb, "  trace %-18s np %zu sub %.1f lift+drag %.1f N weight %.1f N | particles dry %.0f wet %.0f, mean top %.3f, max bottom %.2f, vy %.3f\n", b->s->name.c_str(), np, sub, wf.F.y, b->s->mass * 9.81, c8[0], c8[1], c8[1] > 0 ? c8[2] / c8[1] : 0.0, c8[3], b->v.y); traceLog += tb; }
      wf.apply(b, dt, w.dt);
    }
    if (blkNew != blkOld) {
      bindAll(); glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[11]);
      if (!blkOld.empty()) glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, blkOld.size() * 4, blkOld.data());
      if (!blkNew.empty()) glBufferSubData(GL_SHADER_STORAGE_BUFFER, (size_t)VW_MAXBLK * 4, blkNew.size() * 4, blkNew.data());
      if (!blkOld.empty()) { use(VK_BLOCK, 0, (int)blkOld.size(), 0); glDispatchCompute(((GLuint)blkOld.size() + 63) / 64, 1, 1); barrier(); }
      if (!blkNew.empty()) { use(VK_BLOCK, VW_MAXBLK, (int)blkNew.size(), 1); glDispatchCompute(((GLuint)blkNew.size() + 63) / 64, 1, 1); barrier(); }
      blkOld.swap(blkNew);
    }
  }
  void list(uint32_t since) {
    uint32_t a[8] = { 0, 1, 1, 0, 0, 1, 1, 0 }; glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[5]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 32, a);
    use(VK_LIST, (int)since); glDispatchCompute((bx() * by() * bz() + 63) / 64, 1, 1); barrier(); glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, buf[5]);
  }
  // n automaton steps, then the surface, the faces of falling water and the read-back
  void run(int n) {
    stepsLast = 0; if (!live || n <= 0) return; stepsLast = n;
    tqf++; { int f = tqf % 4; if (tqUsed[f]) { GLint av = 0; glGetQueryObjectiv(tq[f][1], GL_QUERY_RESULT_AVAILABLE, &av); if (av) { GLuint64 a = 0, b = 0; glGetQueryObjectui64v(tq[f][0], GL_QUERY_RESULT, &a); glGetQueryObjectui64v(tq[f][1], GL_QUERY_RESULT, &b); gpuMs = gpuMs * 0.8 + (b - a) / 1e6 * 0.2; } tqUsed[f] = false; } glQueryCounter(tq[f][0], GL_TIMESTAMP); }
    bindAll(); uint32_t from = step;
    for (int s = 0; s < n; s++) {
      step++; list(step - 1);
      use(VK_FALL); glDispatchComputeIndirect(16); barrier();
      static const int ORD[2][4] = { { 0, 1, 2, 3 }, { 3, 2, 1, 0 } };   // alternate, so no direction is favoured
      for (int p = 0; p < 4; p++) { use(VK_SPREAD, ORD[step & 1][p]); glDispatchComputeIndirect(0); barrier(); }
    }
    list(from);
    use(VK_SURF); glDispatchComputeIndirect(16); barrier(); use(VK_FILL); glDispatchComputeIndirect(16); barrier();
    uint32_t c[4] = { 6, 0, 0, 0 }; glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[10]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 16, c);
    use(VK_FACES); glDispatchComputeIndirect(16); glMemoryBarrier(GL_ALL_BARRIER_BITS);
    if (!fence) {
      glBindBuffer(0x8F37, readBuf); glBindBuffer(0x8F36, buf[7]); glCopyBufferSubData(0x8F36, 0x8F37, 0, 0, top.size() * 4);
      glBindBuffer(0x8F36, buf[8]); glCopyBufferSubData(0x8F36, 0x8F37, 0, top.size() * 4, sums.size() * 4); fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
    glQueryCounter(tq[tqf % 4][1], GL_TIMESTAMP); tqUsed[tqf % 4] = true;
  }
  // exact totals straight from the cells (blocking; tests only)
  long long countNow(size_t* wet = nullptr) const { std::vector<uint32_t> v(N / 4); glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[0]); glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, N, v.data()); long long t = 0; size_t c = 0;
    for (uint32_t x : v) for (int l = 0; l < 4; l++) { int a = (x >> (8 * l)) & 255; t += a; c += a > 0; } if (wet) *wet = c; return t; }
};
