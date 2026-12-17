// AtomicsVoxelEngine native — GPU grass for the streamed world.
//
// Ground truth is the voxel grid: when a chunk column is generated (or edited), the top voxel of each of its 32 x 32
// columns is packed into a 16-bit "surface" value, (top y + 1) << 4 | grass kind, and written into an R16UI texture laid
// out like the grid's slots (texel = world voxel x, z modulo the window). Blades never disagree with the terrain,
// including dug holes, raised mounds, paths and village plots.
//
// Each frame the CPU walks the chunk-column tiles (1.28 m) inside the grass radius and keeps a tile only if
//   * it is inside the view frustum, and
//   * it is not behind the horizon: a per-frame horizon map (azimuth bins x distance rings, the highest elevation
//     angle of the terrain nearer than each ring, built from each column's LOWEST top so it never over-occludes).
// Visible tiles go to an SSBO with a blade count from a smooth distance falloff; one instanced draw per LOD band
// (near: curved 4-segment blades, far: one triangle). In the vertex shader each blade re-tests the frustum and the
// horizon map, so hidden blades are collapsed before rasterisation. Blades past the edge fade by height, so the
// field ends in a soft circle rather than a line. Wind and the player push are in the vertex shader too.
#pragma once
#include <chrono>
#include "glload.h"
#include "voxelgrid.h"
#include "worldgen.h"
#include <vector>
#include <cmath>
#include <algorithm>

namespace grass {

// voxel material -> grass kind (0 = no grass)
inline uint16_t kindOf(uint8_t m) {
  switch (m) {
    case wg::M_GRASS: return 1; case wg::M_GRASS_LUSH: return 2; case wg::M_GRASS_DRY: return 3;
    case wg::M_GRASS_DARK: return 4; case wg::M_GRASS_FLOWER: return 5; case wg::M_FOREST_FLOOR: return 6;
    default: return 0;
  }
}

// Surface of a freshly generated column (ncy chunk builds, bottom first). out[x + 32 z]; also the column's lowest
// top (any material, for the horizon) and highest grass top. Pure: runs on the background threads.
struct ColSurf { uint16_t s[1024]; int16_t topMin = -1, grassMax = -1; };
inline void surfaceOfBuilds(const std::vector<ChunkBuild>& col, ColSurf& o) {
  int left = 1024; int16_t top[1024]; uint8_t mat[1024];
  for (int i = 0; i < 1024; i++) top[i] = -1;
  std::vector<uint8_t> dec;
  for (int cy = (int)col.size() - 1; cy >= 0 && left > 0; cy--) {
    const ChunkBuild& b = col[cy];
    if (b.state == EMPTY) continue;
    if (b.state == SOLID || !b.chunk) {
      for (int i = 0; i < 1024; i++) if (top[i] < 0) { top[i] = (int16_t)(cy * CS + CS - 1); mat[i] = b.solidMat; left--; }
      continue;
    }
    const Chunk& k = *b.chunk; bool decoded = false;
    for (int z = 0; z < 32; z++) for (int x = 0; x < 32; x++) {
      int i = x + 32 * z; if (top[i] >= 0) continue;
      for (int y = 31; y >= 0; y--) {
        if (!((k.occ[y + 32 * z] >> x) & 1)) continue;
        if (!decoded) {   // materials of this chunk, decoded once (same walk as VoxelGrid::decode)
          dec.assign(CS3, 0); size_t run = 0; int rl = k.runLen.empty() ? 0 : k.runLen[0];
          for (int w = 0; w < 1024; w++) { uint32_t bits = k.occ[w]; int base = w << 5;
            while (bits) { unsigned long bb; _BitScanForward(&bb, bits); bits &= bits - 1; while (rl == 0) { run++; rl = k.runLen[run]; } dec[base + bb] = k.pal[k.runPal[run]]; rl--; } }
          decoded = true;
        }
        top[i] = (int16_t)(cy * CS + y); mat[i] = dec[((y + 32 * z) << 5) | x]; left--; break;
      }
    }
  }
  o.topMin = INT16_MAX; o.grassMax = -1;
  for (int i = 0; i < 1024; i++) {
    uint16_t kd = top[i] >= 0 ? kindOf(mat[i]) : 0;
    o.s[i] = top[i] >= 0 ? (uint16_t)(((top[i] + 1) << 4) | kd) : 0;
    o.topMin = std::min<int16_t>(o.topMin, top[i] < 0 ? 0 : top[i]);
    if (kd) o.grassMax = std::max<int16_t>(o.grassMax, top[i]);
  }
}
// The same from a resident grid column (after an edit). Frame thread.
inline void surfaceOfGrid(const VoxelGrid& g, int cx, int cz, ColSurf& o) {
  o.topMin = INT16_MAX; o.grassMax = -1;
  for (int z = 0; z < 32; z++) for (int x = 0; x < 32; x++) {
    int X = cx * CS + x, Z = cz * CS + z, top = -1;
    for (int cy = g.ncy - 1; cy >= 0 && top < 0; cy--) {
      uint8_t st = g.chunkState(cx, cy, cz); if (st == EMPTY) continue;
      for (int y = cy * CS + CS - 1; y >= cy * CS; y--) if (g.isOcc(X, y, Z)) { top = y; break; }
    }
    uint16_t kd = top >= 0 ? kindOf(g.getMat(X, top, Z)) : 0;
    o.s[x + 32 * z] = top >= 0 ? (uint16_t)(((top + 1) << 4) | kd) : 0;
    o.topMin = std::min<int16_t>(o.topMin, (int16_t)std::max(top, 0));
    if (kd) o.grassMax = std::max<int16_t>(o.grassMax, (int16_t)top);
  }
}

static const char* VS_SRC = R"(#version 450
layout(std430, binding = 21) readonly buffer Tiles { ivec4 tl[]; };   // world chunk column x, z, first blade, blade count
uniform int uNT, uTexW, uSegs; uniform usampler2D uSurf; uniform sampler2D uHor;
uniform float uVS, uTime, uR, uWide, uHorRing, uEyeY; uniform vec3 uOrigin, uPlayer; uniform mat4 uView, uProj;
uniform vec4 uPl[6];
out vec3 vN; out vec3 vCol; out float vT;
uint hsh(uint x){ x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
float r01(uint h){ return float(h >> 8) * (1.0/16777216.0); }
void kill(){ gl_Position = vec4(2.0, 2.0, 2.0, 1.0); vN = vCol = vec3(0.0); vT = 0.0; }
void main(){
  int inst = gl_InstanceID, lo = 0, hi = uNT - 1;
  while (lo < hi) { int mid = (lo + hi + 1) >> 1; if (tl[mid].z <= inst) lo = mid; else hi = mid - 1; }
  ivec4 t = tl[lo]; int i = inst - t.z;
  uint h = hsh(uint(t.x) * 73856093u ^ hsh(uint(t.y) * 19349663u ^ uint(i) * 83492791u));
  float tileM = 32.0 * uVS;
  vec2 wxz = (vec2(t.xy) + vec2(r01(h), r01(hsh(h + 1u)))) * tileM;
  ivec2 vox = ivec2(floor(wxz / uVS)); ivec2 tc = (vox + ivec2(uTexW * 8192)) % uTexW;   // GLSL % is undefined for negative operands: shift positive first
  uint s = texelFetch(uSurf, tc, 0).r; uint kind = s & 15u;
  if (kind == 0u) { kill(); return; }
  uint h2 = hsh(h ^ 0x9e3779b9u), h3 = hsh(h2);
  if (kind == 6u && (h2 & 3u) != 0u) { kill(); return; }       // forest floor: sparse
  float gy = float(s >> 4u) * uVS - 0.35 * uVS;
  vec3 base = vec3(wxz.x, gy, wxz.y) - uOrigin;
  float d = length(base.xz);
  // soft circular edge + height variety (meadow patches are taller)
  float edge = 1.0 - smoothstep(uR * 0.55, uR, d);
  float patchH = 0.75 + 0.5 * sin(wxz.x * 0.21 + 1.3) * sin(wxz.y * 0.17 - 0.4);
  float H = mix(0.16, 0.46, r01(h2)) * patchH * edge * (kind == 3u ? 0.8 : kind == 4u ? 1.15 : 1.0);
  if (H < 0.03) { kill(); return; }
  // per-blade frustum test on a bounding sphere of the blade
  vec3 bc = base + vec3(0.0, H * 0.5, 0.0);
  for (int p = 0; p < 6; p++) if (dot(uPl[p].xyz, bc) + uPl[p].w < -H) { kill(); return; }
  // per-blade horizon test: tip elevation against the horizon of the ring in front of the blade
  if (uHorRing > 0.0) {
    float az = atan(base.z, base.x) * (0.5 / 3.14159265) + 0.5;
    float ring = d / uHorRing - 1.0;
    if (ring >= 0.0) { float hz = textureLod(uHor, vec2(az, (floor(ring) + 0.5) / 32.0), 0.0).r; if ((base.y + H) / max(d, 1e-3) < hz) { kill(); return; } }
  }
  // blade frame: random facing, lean, wind, player push
  float yaw = r01(h3) * 6.2831853; vec2 fw = vec2(cos(yaw), sin(yaw)); vec2 side = vec2(-fw.y, fw.x);
  float W = mix(0.010, 0.020, r01(hsh(h3))) * uWide;
  float lean = mix(0.05, 0.35, r01(hsh(h3 + 7u)));
  vec2 wdir = normalize(vec2(0.8, 0.45));
  float gust = sin(dot(wxz, wdir) * 0.35 - uTime * 1.6) * 0.5 + 0.5;
  float wind = (0.25 + 0.75 * gust) * (0.6 + 0.4 * sin(uTime * 3.1 + r01(h) * 6.28 + wxz.x * 1.7));
  vec2 toP = wxz - uPlayer.xz; float pd = length(toP);
  float push = (abs(uPlayer.y - gy) < 2.2) ? clamp(1.0 - pd / 0.65, 0.0, 1.0) : 0.0;
  vec2 pushDir = pd > 1e-4 ? toP / pd : fw;
  int segs = uSegs, vid = gl_VertexID; float sideK, lev;
  if (vid < segs * 6) { int q = vid / 6, c = vid % 6; const vec2 cq[6] = vec2[6](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));
    sideK = cq[c].x; lev = float(q) + cq[c].y; }
  else { int c = vid - segs * 6; sideK = c == 0 ? 0.0 : c == 1 ? 1.0 : 0.5; lev = c == 2 ? float(segs + 1) : float(segs); }
  float tt = lev / float(segs + 1);
  float w = W * (1.0 - tt * (lev >= float(segs + 1) ? 1.0 : 0.82));
  vec2 bend = fw * lean * tt * tt + wdir * wind * 0.32 * tt * tt + pushDir * push * 0.85 * tt;
  float up = H * tt * (1.0 - 0.45 * push);
  vec3 p = base + vec3(side.x * (sideK - 0.5) * 2.0 * w, 0.0, side.y * (sideK - 0.5) * 2.0 * w) + vec3(bend.x * H, up * (1.0 - 0.25 * dot(bend, bend)), bend.y * H);
  vec3 nrm = normalize(vec3(fw.x, 0.0, fw.y) * 0.6 + vec3(0.0, 1.0, 0.0) * 0.8 - vec3(bend.x, 0.0, bend.y) * 0.3);
  vN = mat3(uView) * nrm;
  vec3 baseC = kind == 3u ? vec3(0.33, 0.36, 0.13) : kind == 4u ? vec3(0.13, 0.25, 0.07) : kind == 2u ? vec3(0.17, 0.33, 0.08) : kind == 6u ? vec3(0.16, 0.22, 0.08) : vec3(0.19, 0.31, 0.09);
  float v = 0.82 + 0.36 * r01(hsh(h + 99u));
  vec3 tip = baseC * vec3(1.45, 1.35, 1.05) + vec3(0.03, 0.03, 0.0);
  vCol = mix(baseC * 0.75, tip * 1.1, tt) * v * 1.12;
  if (kind == 5u && lev >= float(segs + 1) && (h2 & 7u) == 0u) vCol = (h3 & 1u) == 0u ? vec3(0.95, 0.9, 0.85) : vec3(0.95, 0.75, 0.15);   // flower heads
  vT = tt;
  gl_Position = uProj * uView * vec4(p, 1.0);
})";
static const char* FS_SRC = R"(#version 450
in vec3 vN; in vec3 vCol; in float vT; layout(location=0) out vec4 oAlb; layout(location=1) out vec4 oNrm;
void main(){ vec3 n = normalize(vN); if (!gl_FrontFacing) n = -n; oAlb = vec4(vCol, 1.0); oNrm = vec4(n * 0.5 + 0.5, 1.0); })";

struct System {
  GLuint prog = 0, vao = 0, tex = 0, ssbo[2] = { 0, 0 }, horTex = 0;
  int texW = 0, ncx = 0;
  std::vector<int16_t> topMin, grassMax;      // per slot column
  std::vector<int> colX, colZ;                // world chunk column held by each slot column
  std::vector<uint16_t> mirror;               // CPU copy of the surface texture (checks)
  bool on = true, horizonOn = true, ok = false;
  double radius = 55, nearBand = 9, density = 560;   // m, m, blades per m^2 at the camera
  // stats (debug HUD)
  int tilesConsidered = 0, tilesFrustum = 0, tilesHorizon = 0, tilesDrawn = 0; long long bladesDrawn = 0;
  double msHorizon = 0, msHorUpload = 0, msTiles = 0, msUpload = 0;   // CPU time of select() parts (profiling)
  static double clk() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  static constexpr int AZ = 256, RINGS = 32;
  std::vector<float> hor;                     // RINGS x AZ, elevation angle (radians)
  struct Band { std::vector<int32_t> t; int blades = 0; } band[2];
  std::string err;

  bool init(std::string& e) {
    prog = compileProgram(VS_SRC, FS_SRC, e); if (!prog) return false;
    glGenBuffers(2, ssbo); glGenVertexArrays(1, &vao);   // core profile: a draw needs a VAO even with no attributes
    glGenTextures(1, &horTex); glBindTexture(GL_TEXTURE_2D, horTex);
    glTexImage2D(GL_TEXTURE_2D, 0, 0x822E /*R32F*/, AZ, RINGS, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    ok = true; return true;
  }
  void reset(const VoxelGrid& g) {   // a new streamed world: texture sized to the slot window
    ncx = g.ncx; texW = g.ncx * CS;
    if (tex) glDeleteTextures(1, &tex);
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, 0x8234 /*R16UI*/, texW, g.ncz * CS, 0, 0x8D94 /*RED_INTEGER*/, GL_UNSIGNED_SHORT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    std::vector<uint16_t> zero((size_t)texW * g.ncz * CS, 0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texW, g.ncz * CS, 0x8D94, GL_UNSIGNED_SHORT, zero.data());
    mirror.assign((size_t)texW * g.ncz * CS, 0);
    topMin.assign((size_t)g.ncx * g.ncz, 0); grassMax.assign((size_t)g.ncx * g.ncz, -1);
    colX.assign((size_t)g.ncx * g.ncz, INT_MIN); colZ.assign((size_t)g.ncx * g.ncz, INT_MIN);
  }
  static int pm(int a, int n) { int r = a % n; return r < 0 ? r + n : r; }
  void setColumn(int cx, int cz, const ColSurf& c, int ncz) {
    if (!tex) return;
    int sx = pm(cx, ncx), sz = pm(cz, ncz), sc = sx + ncx * sz;
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) mirror[(size_t)(sz * CS + z) * texW + sx * CS + x] = c.s[x + CS * z];
    topMin[sc] = c.topMin; grassMax[sc] = c.grassMax; colX[sc] = cx; colZ[sc] = cz;
    glBindTexture(GL_TEXTURE_2D, tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexSubImage2D(GL_TEXTURE_2D, 0, sx * CS, sz * CS, CS, CS, 0x8D94, GL_UNSIGNED_SHORT, c.s);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  }
  bool held(int cx, int cz, int ncz, int& sc) const { int sx = pm(cx, ncx), sz = pm(cz, ncz); sc = sx + ncx * sz; return colX[sc] == cx && colZ[sc] == cz; }

  // CPU tile selection: frustum + horizon, LOD counts, into two bands. eye in world metres; planes camera-relative.
  void select(double ex, double ey, double ez, const float (*planes)[4], int ncz, double VSm) {
    tilesConsidered = tilesFrustum = tilesHorizon = tilesDrawn = 0; bladesDrawn = 0;
    band[0].t.clear(); band[1].t.clear(); band[0].blades = band[1].blades = 0;
    if (!on || !tex) return;
    double tm = CS * VSm; int R = (int)std::ceil(radius / tm) + 1;
    int ecx = (int)std::floor(ex / tm), ecz = (int)std::floor(ez / tm);
    // horizon map: for each azimuth bin, march rings outward keeping the highest elevation so far (lowest column tops)
    double t0 = clk();
    double ringM = radius / RINGS;
    hor.assign((size_t)AZ * RINGS, -1e6f);
    if (horizonOn) {
      for (int a = 0; a < AZ; a++) {
        double ang = ((a + 0.5) / AZ - 0.5) * 6.283185307, dx = std::cos(ang), dz = std::sin(ang);
        float best = -1e6f;
        for (int r = 0; r < RINGS; r++) {
          // highest elevation over the samples inside ring r, then the ring keeps the running max
          for (int k = 0; k < 3; k++) {
            double dist = (r + (k + 0.5) / 3.0) * ringM; if (dist < 1.5) continue;
            int cx = (int)std::floor((ex + dx * dist) / tm), cz = (int)std::floor((ez + dz * dist) / tm), sc;
            if (!held(cx, cz, ncz, sc)) continue;
            float e = float(((topMin[sc] + 1) * VSm - ey) / dist);   // slope, not angle: same order, no atan2
            best = std::max(best, e);
          }
          hor[(size_t)r * AZ + a] = best;
        }
      }
    }
    double t1 = clk(); msHorizon = t1 - t0;
    glBindTexture(GL_TEXTURE_2D, horTex); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, AZ, RINGS, GL_RED, GL_FLOAT, hor.data());
    double t2 = clk(); msHorUpload = t2 - t1;
    for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
      int cx = ecx + dx, cz = ecz + dz, sc;
      double x0 = cx * tm - ex, z0 = cz * tm - ez, x1 = x0 + tm, z1 = z0 + tm;
      double nx = std::clamp(0.0, x0, x1), nz = std::clamp(0.0, z0, z1), dn = std::hypot(nx, nz);
      if (dn > radius) continue;
      if (!held(cx, cz, ncz, sc) || grassMax[sc] < 0) continue;
      tilesConsidered++;
      double y0 = (topMin[sc] + 1) * VSm - ey - 0.1, y1 = (grassMax[sc] + 1) * VSm - ey + 0.6;
      bool in = true;
      for (int p = 0; p < 6 && in; p++) {   // AABB vs plane: test the positive vertex
        const float* P = planes[p];
        double px = P[0] >= 0 ? x1 : x0, py = P[1] >= 0 ? y1 : y0, pz = P[2] >= 0 ? z1 : z0;
        if (P[0] * px + P[1] * py + P[2] * pz + P[3] < 0) in = false;
      }
      if (!in) { tilesFrustum++; continue; }
      if (horizonOn && dn > 2 * ringM) {
        // hidden if, at every azimuth the tile spans, the horizon in front of it is above the tile's top
        double cxm = (x0 + x1) * 0.5, czm = (z0 + z1) * 0.5, half = std::atan2(tm * 0.75, std::max(dn, 0.1));
        double a0 = std::atan2(czm, cxm);
        int ring = std::min(RINGS - 1, (int)(dn / ringM) - 1);
        float topE = float(y1 / std::max(dn, 0.1));
        bool hidden = true;
        for (int s = -2; s <= 2 && hidden; s++) {
          double a = a0 + half * s / 2.0; int ai = (int)std::floor((a / 6.283185307 + 0.5) * AZ); ai = pm(ai, AZ);
          if (hor[(size_t)ring * AZ + ai] <= topE) hidden = false;
        }
        if (hidden) { tilesHorizon++; continue; }
      }
      // smooth LOD falloff: full density near, fading with distance; far blades are wider to keep coverage
      double f = std::clamp(1.0 - (dn - 4.0) / (radius - 4.0), 0.0, 1.0); f = 0.06 + 0.94 * f * f;
      int n = (int)(density * tm * tm * f); if (n <= 0) continue;
      Band& b = band[dn < nearBand ? 0 : 1];
      b.t.push_back(cx); b.t.push_back(cz); b.t.push_back(b.blades); b.t.push_back(n); b.blades += n;
      tilesDrawn++; bladesDrawn += n;
    }
    double t3 = clk(); msTiles = t3 - t2;
    for (int k = 0; k < 2; k++) if (!band[k].t.empty()) {
      glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo[k]); glBufferData(GL_SHADER_STORAGE_BUFFER, band[k].t.size() * 4, band[k].t.data(), GL_STREAM_DRAW);
    }
    msUpload = clk() - t3;
  }
  // inside the G-buffer pass (target and viewport already bound)
  void draw(const float* view, const float* proj, const float* origin, const float (*planes)[4], double VSm, double time, double px, double py, double pz) {
    if (!on || !tex) return;
    glUseProgram(prog); glDisable(GL_CULL_FACE); glBindVertexArray(vao);
    glUniformMatrix4fv(glGetUniformLocation(prog, "uView"), 1, GL_FALSE, view); glUniformMatrix4fv(glGetUniformLocation(prog, "uProj"), 1, GL_FALSE, proj);
    glUniform3fv(glGetUniformLocation(prog, "uOrigin"), 1, origin); { float pp[3] = { (float)px, (float)py, (float)pz }; glUniform3fv(glGetUniformLocation(prog, "uPlayer"), 1, pp); }
    glUniform1f(glGetUniformLocation(prog, "uVS"), (float)VSm); glUniform1f(glGetUniformLocation(prog, "uTime"), (float)time); glUniform1f(glGetUniformLocation(prog, "uR"), (float)radius);
    glUniform1f(glGetUniformLocation(prog, "uHorRing"), horizonOn ? (float)(radius / RINGS) : 0.0f);
    glUniform1i(glGetUniformLocation(prog, "uTexW"), texW);
    glUniform4fv(glGetUniformLocation(prog, "uPl"), 6, &planes[0][0]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex); glUniform1i(glGetUniformLocation(prog, "uSurf"), 0);
    glActiveTexture(GL_TEXTURE0 + 1); glBindTexture(GL_TEXTURE_2D, horTex); glUniform1i(glGetUniformLocation(prog, "uHor"), 1);
    GLint lNT = glGetUniformLocation(prog, "uNT"), lSeg = glGetUniformLocation(prog, "uSegs"), lW = glGetUniformLocation(prog, "uWide");
    for (int k = 0; k < 2; k++) {
      if (band[k].t.empty()) continue;
      glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 21, ssbo[k]);
      int segs = k == 0 ? 4 : 0;
      glUniform1i(lNT, (int)band[k].t.size() / 4); glUniform1i(lSeg, segs); glUniform1f(lW, k == 0 ? 1.0f : 2.2f);
      glDrawArraysInstanced(GL_TRIANGLES, 0, segs * 6 + 3, band[k].blades);
    }
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_CULL_FACE);
  }
};

} // namespace grass
