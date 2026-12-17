// AtomicsVoxelEngine native — GPU prop physics with OpenGL 4.5 compute shaders.
// Same model as the web build (2 cm or 4 cm particle clouds, DEM contacts, counting-sort hash grid,
// GPU sleeping), but natively: transforms never leave the GPU for rendering. A compute pass builds one
// indirect draw per prop type (glDrawElementsIndirect); positions come back to the CPU only for picking,
// through a persistently mapped buffer guarded by a fence (never waited on).
#pragma once
#include "glload.h"
#include "bodies.h"
#include <string>
#include <cstdio>

constexpr int GP_MAX_BODIES = 32768, GP_MAX_KIN = 65536, GP_HASH = 1 << 21, GP_SCAN = 256, GP_NBLOCKS = GP_HASH / GP_SCAN;

static const char* GP_COMMON = R"GLSL(
layout(std430, binding = 0) buffer Bod { vec4 bod[]; };          // pos(w=type*16+tint), quat, vel(w=rest), ang(w=asleep)
layout(std430, binding = 1) readonly buffer Typ { vec4 typ[]; };  // per type: (count,mass,radius,_), invI rows, particles
layout(std430, binding = 2) buffer PPos { vec4 pPos[]; };
layout(std430, binding = 3) buffer PVel { vec4 pVel[]; };
layout(std430, binding = 4) buffer PF { vec4 pF[]; };
layout(std430, binding = 5) buffer GCount { uint gCount[]; };
layout(std430, binding = 6) buffer CellStart { uint cellStart[]; };
#if KERNEL != 7
layout(std430, binding = 7) buffer BlockSums { uint blockSums[]; };
layout(std430, binding = 8) buffer PRank { uint pRank[]; };
#endif
#if KERNEL != 10
layout(std430, binding = 9) buffer SPos { vec4 sPos[]; };
layout(std430, binding = 10) buffer SVel { vec4 sVel[]; };
#endif
layout(std430, binding = 11) buffer SIdx { uint sIdx[]; };
layout(std430, binding = 12) readonly buffer SBits { uint sBits[]; };
#if KERNEL != 7
layout(std430, binding = 13) readonly buffer Kin { vec4 kin[]; };
#endif
layout(std430, binding = 14) buffer Wake { uint wake[]; };
#if KERNEL != 7
layout(std430, binding = 15) buffer Cmd { uint cmd[]; };          // 5 uints per type (indirect draw)
#else
layout(std430, binding = 17) readonly buffer HGrid { float hg[]; };   // coarse terrain heights (world map)
layout(std430, binding = 18) readonly buffer SeaB { float gB[]; };    // sea: ground height per slot
layout(std430, binding = 19) readonly buffer SeaH { float gH[]; };    // sea: water depth per slot
#endif
uniform vec4 Fd;     // fine static box origin (world m), w > 0.5: world map, the height grid holds outside the box
uniform vec4 Fe;     // height grid origin x, z, cell size, cells per side
uniform vec4 Psea;   // sea window origin (cells), sea level, mode: 0 none, 1 simulated, 2 still plane
uniform vec4 PseaC;  // sea cell size, cells per side
#if KERNEL == 10
layout(std430, binding = 16) buffer List { uint list[]; };
#endif
uniform vec4 Pa, PholdT, PcamV, Pphys, Pimp, Pblast;   // a: dt, nBodies, nKin, held
const uint KOFF = 0x40000000u;
const int SX = 416, SY = 160, SZ = 416;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
uint hashCell(ivec3 c) { return ((uint(c.x) * 73856093u) ^ (uint(c.y) * 19349663u) ^ (uint(c.z) * 83492791u)) & HMASK; }
#if KERNEL == 7
bool solidCell(ivec3 c) {   // c: 2 cm cell relative to the fine box
  if (c.x >= 0 && c.y >= 0 && c.z >= 0 && c.x < SX && c.y < SY && c.z < SZ) { uint i = uint(c.x + SX * (c.y + SY * c.z)); return ((sBits[i >> 5u] >> (i & 31u)) & 1u) == 1u; }
  if (Fd.w < 0.5) return true;
  vec3 w = Fd.xyz + (vec3(c) + 0.5) * 0.02;
  int n = int(Fe.w); vec2 g = (w.xz - Fe.xy) / Fe.z; ivec2 gi = ivec2(floor(g));
  if (gi.x < 0 || gi.y < 0 || gi.x >= n - 1 || gi.y >= n - 1) return false;
  vec2 f = g - vec2(gi); int k = gi.x + n * gi.y;
  return w.y < mix(mix(hg[k], hg[k + 1], f.x), mix(hg[k + n], hg[k + n + 1], f.x), f.y);
}
// sea surface height over a world point; d: water depth there
bool seaAt(vec2 xz, out float top, out float d) {
  if (Psea.w < 0.5) return false;
  int n = int(PseaC.y); ivec2 c = ivec2(floor(xz / PseaC.x)), l = c - ivec2(Psea.xy);
  if (l.x < 0 || l.y < 0 || l.x >= n || l.y >= n) return false;
  ivec2 m = ((c % n) + n) % n; int s = m.x + n * m.y;
  d = Psea.w < 1.5 ? gH[s] : Psea.z - gB[s]; top = gB[s] + d;
  return d > 0.004;
}
#endif
uint typeOf(uint b) { return uint(bod[b * 4u].w) / 16u; }
uint nDyn() { return uint(Pa.y) * STRIDE; }
uint nKin() { return uint(Pa.z); }
vec3 contactF(vec3 n, float pen, vec3 vr, float meff) {
  float K = Pphys.x, C = Pphys.y, MU = Pphys.z;
  float vn = dot(vr, n); float fn = max(meff * (K * pen - C * vn), 0.0);
  vec3 vt = vr - vn * n; float vtl = length(vt); vec3 ft = vec3(0.0);
  if (vtl > 1e-6) ft = -vt / vtl * min(MU * fn, meff * C * vtl);
  return fn * n + ft;
}
)GLSL";

static const char* GP_KERNELS[] = {
// 0 updParticles
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint i = gl_GlobalInvocationID.x, b = i / STRIDE, k = i % STRIDE;
  if (b >= uint(Pa.y)) return;
  uint ty = typeOf(b); vec4 ti = typ[ty * TS];
  if (k >= uint(ti.x)) { pPos[i] = vec4(0, 0, 0, -1); return; }
  vec3 r = qrot(bod[b * 4u + 1u], typ[ty * TS + 4u + k].xyz); vec4 ang = bod[b * 4u + 3u];
  pPos[i] = vec4(bod[b * 4u].xyz + r, ti.y / ti.x);
  pVel[i] = vec4(bod[b * 4u + 2u].xyz + cross(ang.xyz, r), ang.w);
})GLSL",
// 1 clearGrid
R"GLSL(layout(local_size_x = 64) in; void main() { uint i = gl_GlobalInvocationID.x; if (i <= HMASK) gCount[i] = 0u; })GLSL",
// 2 countCells
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= nDyn() + nKin()) return;
  vec4 p = i < nDyn() ? pPos[i] : vec4(kin[(i - nDyn()) * 2u].xyz, 0.0); if (p.w < 0.0) return;
  pRank[i] = atomicAdd(gCount[hashCell(ivec3(floor(p.xyz / CELL)))], 1u);
})GLSL",
// 3 scanA
R"GLSL(layout(local_size_x = 256) in; shared uint sh[256]; void main() {
  uint g = gl_GlobalInvocationID.x, l = gl_LocalInvocationID.x; uint v = gCount[g];
  sh[l] = v; barrier();
  for (uint o = 1u; o < 256u; o *= 2u) { uint t = l >= o ? sh[l - o] : 0u; barrier(); sh[l] += t; barrier(); }
  cellStart[g] = sh[l] - v; if (l == 255u) blockSums[gl_WorkGroupID.x] = sh[l];
})GLSL",
// 4 scanB
R"GLSL(layout(local_size_x = 256) in; shared uint sh[256]; void main() {
  uint l = gl_LocalInvocationID.x, per = NBLOCKS / 256u, b0 = l * per; uint s = 0u;
  for (uint k = 0u; k < per; k++) s += blockSums[b0 + k];
  sh[l] = s; barrier();
  for (uint o = 1u; o < 256u; o *= 2u) { uint t = l >= o ? sh[l - o] : 0u; barrier(); sh[l] += t; barrier(); }
  uint base = sh[l] - s; for (uint k = 0u; k < per; k++) { uint x = blockSums[b0 + k]; blockSums[b0 + k] = base; base += x; }
})GLSL",
// 5 scanC
R"GLSL(layout(local_size_x = 256) in; void main() { cellStart[gl_GlobalInvocationID.x] += blockSums[gl_WorkGroupID.x]; })GLSL",
// 6 scatter
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint i = gl_GlobalInvocationID.x, nd = nDyn(); if (i >= nd + nKin()) return;
  vec4 p, v; uint idx;
  if (i < nd) { p = pPos[i]; if (p.w < 0.0) return; v = pVel[i]; idx = i; }
  else { uint j = i - nd; p = vec4(kin[j * 2u].xyz, 0.0); v = vec4(kin[j * 2u + 1u].xyz, 2.0); idx = KOFF + j; }
  uint e = cellStart[hashCell(ivec3(floor(p.xyz / CELL)))] + pRank[i];
  sPos[e] = p; sVel[e] = v; sIdx[e] = idx;
})GLSL",
// 7 forces
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= nDyn()) return;
  vec4 pp = pPos[i]; if (pp.w < 0.0) return;
  vec4 pvv = pVel[i]; uint b = i / STRIDE;
  if (pvv.w > 0.5) {   // asleep: a wave reaching the prop wakes it, a prop lying on the sea floor stays asleep
    float st, sd; if (i % STRIDE == 0u && seaAt(pp.xz, st, sd) && abs(st - pp.y) < 0.06) wake[b] = 1u;
    pF[i] = vec4(0); return;
  }
   float ma = pp.w; vec3 p = pp.xyz, v = pvv.xyz, F = vec3(0.0);
  ivec3 base = ivec3(floor(p / CELL - 0.5)); uint seen[8]; uint ns = 0u;
  for (uint c = 0u; c < 8u; c++) {
    uint h = hashCell(base + ivec3(int(c & 1u), int((c >> 1u) & 1u), int((c >> 2u) & 1u)));
    bool dup = false; for (uint s = 0u; s < ns; s++) if (seen[s] == h) dup = true;
    if (dup) continue; seen[ns++] = h;
    uint st = cellStart[h], en = st + gCount[h];
    for (uint e = st; e < en; e++) {
      uint j = sIdx[e];
      if (j < KOFF && j / STRIDE == b) continue;
      vec4 qp = sPos[e]; vec3 d = p - qp.xyz; float d2 = dot(d, d);
      if (d2 >= 4.0 * RAD * RAD || d2 < 1e-14) continue;
      vec4 qv = sVel[e]; float dist = sqrt(d2);
      float rsum = qv.w > 1.5 ? RAD + KINR : 2.0 * RAD; if (dist >= rsum) continue;
      float meff = ma;
      if (qv.w < 0.5) meff = ma * qp.w / (ma + qp.w);
      else if (qv.w < 1.5 && (length(v - qv.xyz) > 0.25 || rsum - dist > 0.004)) wake[j / STRIDE] = 1u;
      F += contactF(d / dist, rsum - dist, v - qv.xyz, meff);
    }
  }
  vec3 pw = p; p -= Fd.xyz;   // static cells are relative to the fine box
  ivec3 lo = ivec3(floor((p - RAD) / 0.02)), hi = ivec3(floor((p + RAD) / 0.02));
  float best = 0.0; vec3 bn = vec3(0.0);
  for (int cz = lo.z; cz <= hi.z; cz++) for (int cy = lo.y; cy <= hi.y; cy++) for (int cx = lo.x; cx <= hi.x; cx++) {
    ivec3 cc = ivec3(cx, cy, cz); if (!solidCell(cc)) continue;
    vec3 mn = vec3(cc) * 0.02, mx = mn + 0.02, d = p - clamp(p, mn, mx); float dl = length(d);
    if (dl > 1e-6) { float pen = RAD - dl; if (pen > best) { best = pen; bn = d / dl; } }
    else {
      float bd = 1e9; vec3 dir = vec3(0, 1, 0);
      float fd[6] = float[6](mx.x - p.x, p.x - mn.x, mx.y - p.y, p.y - mn.y, mx.z - p.z, p.z - mn.z);
      ivec3 off[6] = ivec3[6](ivec3(1,0,0), ivec3(-1,0,0), ivec3(0,1,0), ivec3(0,-1,0), ivec3(0,0,1), ivec3(0,0,-1));
      for (int f = 0; f < 6; f++) if (!solidCell(cc + off[f]) && fd[f] < bd) { bd = fd[f]; dir = vec3(off[f]); }
      float pen = RAD + min(bd, 0.02); if (pen > best) { best = pen; bn = dir; }
    }
  }
  if (best > 0.0) F += contactF(bn, best, v, ma);
  // sea: Archimedes lift on the submerged part of this particle's share of the volume, plus linear and quadratic drag
  float sub = 0.0, st, sd;
  if (seaAt(pw.xz, st, sd)) {
    sub = clamp((st - pw.y + RAD) / (2.0 * RAD), 0.0, 1.0);
    if (sub > 0.0) { vec4 ti = typ[typeOf(b) * TS]; float vp = ti.w / ti.x, sc = 4.0 * RAD * RAD / 4e-4;
      F += vec3(0.0, 1000.0 * 9.81 * vp * sub, 0.0);
      F -= v * min((6.0 * 0.05 * sc + 0.5 * 1000.0 * 4.0 * RAD * RAD * length(v)) * sub, 0.5 * ma / Pa.x); }
  }
  pF[i] = vec4(F, sub);
})GLSL",
// 8 integrate
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint b = gl_GlobalInvocationID.x; if (b >= uint(Pa.y)) return;
  bool isHeld = int(b) == int(Pa.w) && PholdT.w > 0.5;
  vec4 ang = bod[b * 4u + 3u], vel = bod[b * 4u + 2u];
  if (ang.w > 0.5) { if (wake[b] == 0u && !isHeld && PcamV.w < 0.5) return; ang.w = 0.0; vel.w = 0.0; }
  wake[b] = 0u;
  uint ty = typeOf(b); vec4 ti = typ[ty * TS]; uint cnt = uint(ti.x); float m = ti.y; vec3 pos = bod[b * 4u].xyz;
  vec3 F = vec3(0.0), T = vec3(0.0);
  float wet = 0.0;
  for (uint k = 0u; k < cnt; k++) { vec3 f = pF[b * STRIDE + k].xyz; wet += pF[b * STRIDE + k].w; F += f; T += cross(pPos[b * STRIDE + k].xyz - pos, f); }
  float dt = Pa.x;
  vec3 v = vel.xyz + (F / m + vec3(0.0, Pphys.w, 0.0)) * dt;
  vec4 q = bod[b * 4u + 1u]; vec3 tl = qrot(vec4(-q.xyz, q.w), T);
  vec3 al = vec3(dot(typ[ty * TS + 1u].xyz, tl), dot(typ[ty * TS + 2u].xyz, tl), dot(typ[ty * TS + 3u].xyz, tl));
  vec3 w = ang.xyz + qrot(q, al) * dt;
  if (isHeld) { vec3 dv = (PholdT.xyz - pos) * 12.0 + PcamV.xyz - v; float l = length(dv), mx = 80.0 * dt; v += l > mx ? dv * (mx / l) : dv; w *= 0.97; }
  v *= 1.0 - 0.05 * dt; w *= 1.0 - 0.8 * dt;
  float vl = length(v); if (vl > 15.0) v *= 15.0 / vl; float wl = length(w); if (wl > 50.0) w *= 50.0 / wl;
  vec3 np = pos + v * dt; float h = 0.5 * dt;
  vec4 nq = normalize(q + h * vec4(w.x * q.w + w.y * q.z - w.z * q.y, w.y * q.w + w.z * q.x - w.x * q.z, w.z * q.w + w.x * q.y - w.y * q.x, -w.x * q.x - w.y * q.y - w.z * q.z));
  if (Fd.w > 0.5) {   // world map: past the height grid there is no ground to stand on, so the prop waits there
    vec2 g = (np.xz - Fe.xy) / Fe.z; if (g.x < 2.0 || g.y < 2.0 || g.x > Fe.w - 3.0 || g.y > Fe.w - 3.0) { wake[b] = 0u; return; }
  } else if (np.y < -1.0 || np.y > 3.5 || np.x < -0.5 || np.x > 8.8 || np.z < -0.5 || np.z > 8.8) { np = vec3(4.16, 2.4, 4.16); v = vec3(0); w = vec3(0); }
  float rest = vel.w, asleep = 0.0;
  if (!isHeld && dot(v, v) < 0.0025 && dot(w, w) < 0.04) rest += dt; else rest = 0.0;
  if (wet > 0.0 && wet < float(cnt) * 0.98) rest = 0.0;   // afloat: the swell keeps it moving
  if (rest > 0.4) { asleep = 1.0; v = vec3(0); w = vec3(0); }
  bod[b * 4u] = vec4(np, bod[b * 4u].w); bod[b * 4u + 1u] = nq; bod[b * 4u + 2u] = vec4(v, rest); bod[b * 4u + 3u] = vec4(w, asleep);
})GLSL",
// 9 impulse
R"GLSL(layout(local_size_x = 1) in; void main() {
  int b = int(Pimp.w); if (b < 0 || uint(b) >= uint(Pa.y)) return; uint k = uint(b) * 4u;
  bod[k + 2u] = vec4(bod[k + 2u].xyz + Pimp.xyz, 0.0); bod[k + 3u].w = 0.0;
})GLSL",
// 10 buildDraw: per body -> per type instance list + indirect instanceCount
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint b = gl_GlobalInvocationID.x; if (b >= uint(Pa.y)) return;
  uint t = typeOf(b); uint slot = atomicAdd(cmd[t * 5u + 1u], 1u);
  list[t * uint(MAXB) + slot] = b;
})GLSL",
// 11 blast: impulse * cross-section / (4 pi r^2) as a radial velocity kick, plus tumble
R"GLSL(layout(local_size_x = 64) in; void main() {
  uint b = gl_GlobalInvocationID.x; if (b >= uint(Pa.y)) return;
  vec3 d = bod[b * 4u].xyz - Pblast.xyz; float r = max(length(d), 0.1); if (r > 4.0) return;
  vec4 ti = typ[typeOf(b) * TS]; float dv = min(Pblast.w * ti.z * ti.z / (4.0 * r * r) / ti.y, 14.0); if (dv < 0.05) return;
  vec3 n = d / max(length(d), 1e-4);
  bod[b * 4u + 2u] = vec4(bod[b * 4u + 2u].xyz + n * dv, 0.0);
  bod[b * 4u + 3u] = vec4(bod[b * 4u + 3u].xyz + cross(n, vec3(0.31, 0.95, 0.12)) * dv * 4.0, 0.0);
})GLSL",
};
enum { K_UPD, K_CLEAR, K_COUNT, K_SCANA, K_SCANB, K_SCANC, K_SCATTER, K_FORCES, K_INTEGRATE, K_IMPULSE, K_DRAW, K_BLAST, K_N };

struct PropType { std::shared_ptr<BodyShape> body; int count = 0; double radius = 0; GLuint vao = 0, vbo = 0, ibo = 0; int indexCount = 0; };

struct GPUProps {
  std::vector<PropType>* types;
  int n = 0, nKin = 0, STRIDE = 0, TS = 0;
  double ps;
  int substeps; double omega = 120, zeta = 0.45, mu = 0.6, budgetMs = 6;
  int held = -1; V3 holdT, camV; bool wakeAll = true;
  bool pendingImp = false; double imp[4] = {};
  GLuint prog[K_N] = {}; GLint loc[K_N][10];
  // world map: static bits and height grid of the water field, and the sea surface (set every frame by the owner)
  bool worldMap = false; float org[4] = {}, hgo[4] = { 0, 0, 1, 2 }, sea[4] = {}, seaC[4] = { 1, 1, 0, 0 }; GLuint extBits = 0, hgBuf = 0, seaB = 0, seaH = 0; double blastU[4] = {}; bool pendingBlast = false;
  GLuint buf[17] = {};
  GLuint readBuf = 0; void* readPtr = nullptr; GLsync readFence = nullptr; int readN = 0;
  std::vector<float> latest; int latestN = 0;
  GLuint tq[2] = {}; int tqi = 0; bool tqPending[2] = {}; int tqSubs[2] = {};
  double subMs = 0, passMs = 0; int lastSubs = 0; long long dropped = 0;
  std::string error;

  GPUProps(std::vector<PropType>* t, double particleSize) : types(t), ps(particleSize) { substeps = ps > 0.03 ? 2 : 4; }
  ~GPUProps() { if (readFence) glDeleteSync(readFence); glDeleteBuffers(17, buf); if (readBuf) glDeleteBuffers(1, &readBuf); }

  static std::vector<float> coarsen(const BodyShape& b) {
    std::map<std::array<int, 3>, int> m; const auto& P = b.particles; double c[3] = { b.com.x, b.com.y, b.com.z };
    for (size_t i = 0; i < P.size(); i += 3) { std::array<int, 3> g; for (int a = 0; a < 3; a++) g[a] = (int)std::floor(std::lround((P[i + a] + c[a]) / 0.02 - 0.5) / 2.0); m[g]++; }
    std::vector<float> out; for (auto& [g, k] : m) if (k >= 3) for (int a = 0; a < 3; a++) out.push_back(float((2 * g[a] + 1) * 0.02 - c[a]));
    return out;
  }

  bool init(const VoxelGrid& grid) {
    std::vector<std::vector<float>> sets;
    for (auto& t : *types) sets.push_back(ps > 0.03 ? coarsen(*t.body) : t.body->particles);
    for (auto& s : sets) STRIDE = std::max(STRIDE, (int)s.size() / 3);
    TS = 4 + STRIDE;
    char defs[512];
    snprintf(defs, sizeof defs, "#version 450\n#define STRIDE %du\n#define TS %du\n#define RAD %f\n#define CELL %f\n#define HMASK %uu\n#define NBLOCKS %du\n#define MAXB %d\n#define KINR %f\n",
      STRIDE, TS, ps / 2, std::max(ps * 2, ps + 2 * PR), (unsigned)(GP_HASH - 1), GP_NBLOCKS, GP_MAX_BODIES, PR);
    for (int k = 0; k < K_N; k++) {
      std::string src = std::string(defs) + "#define KERNEL " + std::to_string(k) + '\n' + GP_COMMON + GP_KERNELS[k];
      GLuint sh = glCreateShader(GL_COMPUTE_SHADER); const char* s = src.c_str(); glShaderSource(sh, 1, &s, nullptr); glCompileShader(sh);
      GLint ok; glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
      if (!ok) { char log[4096]; glGetShaderInfoLog(sh, 4096, nullptr, log); error = std::string("kernel ") + std::to_string(k) + ": " + log; return false; }
      GLuint p = glCreateProgram(); glAttachShader(p, sh); glLinkProgram(p); glDeleteShader(sh);
      glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { char log[4096]; glGetProgramInfoLog(p, 4096, nullptr, log); error = std::string("link ") + std::to_string(k) + ": " + log; return false; }
      prog[k] = p; const char* names[10] = { "Pa", "PholdT", "PcamV", "Pphys", "Pimp", "Pblast", "Fd", "Fe", "Psea", "PseaC" };
      for (int u = 0; u < 10; u++) loc[k][u] = glGetUniformLocation(p, names[u]);
    }
    size_t PN = (size_t)GP_MAX_BODIES * STRIDE, PT = PN + GP_MAX_KIN;
    size_t sizes[17] = { (size_t)GP_MAX_BODIES * 64, (size_t)types->size() * TS * 16, PN * 16, PN * 16, PN * 16, (size_t)GP_HASH * 4, (size_t)GP_HASH * 4, (size_t)GP_NBLOCKS * 4,
      PT * 4, PT * 16, PT * 16, PT * 4, (size_t)((416 * 160 * 416 + 31) / 32) * 4, (size_t)GP_MAX_KIN * 32, (size_t)GP_MAX_BODIES * 4, (size_t)types->size() * 20, (size_t)types->size() * GP_MAX_BODIES * 4 };
    glGenBuffers(17, buf);
    for (int i = 0; i < 17; i++) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[i]); glBufferData(GL_SHADER_STORAGE_BUFFER, sizes[i], nullptr, GL_DYNAMIC_COPY); }
    std::vector<uint32_t> z(GP_MAX_BODIES, 0); glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[14]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, z.size() * 4, z.data());
    std::vector<float> tt((size_t)types->size() * TS * 4, 0.f);
    for (size_t ti = 0; ti < types->size(); ti++) {
      auto& P = sets[ti]; int cnt = (int)P.size() / 3; double rad = 0;
      for (int k = 0; k < cnt; k++) { for (int a = 0; a < 3; a++) tt[(ti * TS + 4 + k) * 4 + a] = P[k * 3 + a]; rad = std::max(rad, std::sqrt(P[k * 3] * P[k * 3] + P[k * 3 + 1] * P[k * 3 + 1] + P[k * 3 + 2] * P[k * 3 + 2]) + ps / 2); }
      auto& T = (*types)[ti]; T.count = cnt; T.radius = rad; M3 I = T.body->invIl; double massK = 1;
      if (worldMap) {   // the world has water: wood block, brick, plastic ball, hollow can. The room keeps the original masses.
        static const double DENS[4] = { 600, 1800, 250, 450 }; massK = DENS[ti % 4] * T.body->volume / T.body->mass; for (int a = 0; a < 9; a++) I[a] = I[a] / massK;
      }
      float info[16] = { (float)cnt, float(T.body->mass * massK), (float)rad, (float)T.body->volume, (float)I[0], (float)I[1], (float)I[2], 0, (float)I[3], (float)I[4], (float)I[5], 0, (float)I[6], (float)I[7], (float)I[8], 0 };
      memcpy(&tt[ti * TS * 4], info, sizeof info);
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[1]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, tt.size() * 4, tt.data());
    glGenBuffers(1, &readBuf); glBindBuffer(GL_COPY_WRITE_BUFFER_, readBuf);
    glBufferStorage(GL_COPY_WRITE_BUFFER_, (size_t)GP_MAX_BODIES * 64, nullptr, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT | GL_CLIENT_STORAGE_BIT);
    readPtr = glMapBufferRange(GL_COPY_WRITE_BUFFER_, 0, (size_t)GP_MAX_BODIES * 64, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
    latest.assign((size_t)GP_MAX_BODIES * 8, 0.f);
    glGenQueries(2, tq);
    if (!worldMap) uploadStatic(grid);
    return true;
  }
  static constexpr GLenum GL_COPY_WRITE_BUFFER_ = 0x8F37, GL_COPY_READ_BUFFER_ = 0x8F36;

  void uploadStatic(const VoxelGrid& g) {
    if (worldMap) { wakeAll = true; return; }   // the water field owns the world map's static cells
    std::vector<uint32_t> bits((416 * 160 * 416 + 31) / 32, 0);
    for (int cz = 0; cz < g.ncz; cz++) for (int cy = 0; cy < g.ncy; cy++) for (int cx = 0; cx < g.ncx; cx++) {
      uint8_t s = g.chunkState(cx, cy, cz); if (s == EMPTY) continue;
      for (int z = 0; z < 16; z++) for (int y = 0; y < 16; y++) {
        uint32_t row = s == SOLID ? 0xFFFF : g.ch[g.ci(cx, cy, cz)]->occ2[y | (z << 4)]; if (!row) continue;
        size_t base = 416 * ((size_t)(cy * 16 + y) + 160 * (size_t)(cz * 16 + z)) + cx * 16;
        for (int x = 0; x < 16; x++) if ((row >> x) & 1) { size_t i = base + x; bits[i >> 5] |= 1u << (i & 31); }
      }
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[12]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, bits.size() * 4, bits.data());
    wakeAll = true;
  }
  void setKinematic(World& w) {
    static std::vector<float> k((size_t)GP_MAX_KIN * 8);
    int cnt = 0;
    for (auto& up : w.bodies) {
      RigidBody* b = up.get(); const float* W = w.worldParticles(b);
      for (size_t i = 0; i < b->wpos.size() && cnt < GP_MAX_KIN; i += 3, cnt++) {
        V3 r = v3(W[i], W[i + 1], W[i + 2]) - b->pos, vv = b->v + cross(b->w, r); float* o = &k[(size_t)cnt * 8];
        o[0] = W[i]; o[1] = W[i + 1]; o[2] = W[i + 2]; o[4] = (float)vv.x; o[5] = (float)vv.y; o[6] = (float)vv.z;
      }
    }
    nKin = cnt;
    if (cnt) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[13]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (size_t)cnt * 32, k.data()); }
    wakeAll = true;
  }
  int spawn(int count, V3 mn, V3 mx) {
    count = std::min(count, GP_MAX_BODIES - n); if (count <= 0) return 0;
    static int cursor = 0; double sp = 0.14;
    int nx = std::max(1, (int)((mx.x - mn.x) / sp)), nz = std::max(1, (int)((mx.z - mn.z) / sp)), ny = std::max(1, (int)((mx.y - mn.y) / sp) + 1);
    std::vector<float> d((size_t)count * 16, 0.f);
    auto rnd = [] { return (float)rand() / RAND_MAX; };
    for (int i = 0; i < count; i++) {
      int L = ++cursor, ix = L % nx, iz = (L / nx) % nz, iy = (L / (nx * nz)) % ny;
      int t = rand() % (int)types->size();
      double a = rnd() * 6.2831853; V3 ax = v3(rnd() - 0.5, rnd() - 0.5, rnd() - 0.5); double l = len(ax); if (l < 1e-6) { ax = { 0, 1, 0 }; l = 1; } double s = std::sin(a / 2);
      float v[8] = { float(mn.x + (ix + 0.5) * sp + (rnd() - 0.5) * 0.02), float(mx.y - iy * sp), float(mn.z + (iz + 0.5) * sp + (rnd() - 0.5) * 0.02), float(t * 16 + rand() % 16),
        float(ax.x / l * s), float(ax.y / l * s), float(ax.z / l * s), float(std::cos(a / 2)) };
      memcpy(&d[(size_t)i * 16], v, sizeof v);
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[0]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, (size_t)n * 64, d.size() * 4, d.data());
    n += count; return count;
  }
  void clear() { n = 0; held = -1; latestN = 0; }
  void explode(V3 c, double impulse) { pendingBlast = true; blastU[0] = c.x; blastU[1] = c.y; blastU[2] = c.z; blastU[3] = impulse; }
  void throwProp(int idx, V3 i) { pendingImp = true; imp[0] = i.x; imp[1] = i.y; imp[2] = i.z; imp[3] = idx; }

  void bindAll() {
    for (int i = 0; i < 17; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, i == 12 && extBits ? extBits : buf[i]);
    GLuint e[3] = { hgBuf ? hgBuf : buf[12], seaB ? seaB : buf[12], seaH ? seaH : buf[12] };
    for (int i = 0; i < 3; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 17 + i, e[i]);
  }
  void setU(int k) {
    double K = omega * omega, C = 2 * zeta * omega, dt = 1.0 / 120 / substeps;
    glUniform4f(loc[k][0], (float)dt, (float)n, (float)nKin, (float)held);
    glUniform4f(loc[k][1], (float)holdT.x, (float)holdT.y, (float)holdT.z, held >= 0 ? 1.f : 0.f);
    glUniform4f(loc[k][2], (float)camV.x, (float)camV.y, (float)camV.z, wakeAll ? 1.f : 0.f);
    glUniform4f(loc[k][3], (float)K, (float)C, (float)mu, -9.81f);
    glUniform4f(loc[k][4], (float)imp[0], (float)imp[1], (float)imp[2], pendingImp ? (float)imp[3] : -1.f);
    glUniform4fv(loc[k][6], 1, org); glUniform4fv(loc[k][7], 1, hgo); glUniform4fv(loc[k][8], 1, sea); glUniform4fv(loc[k][9], 1, seaC);
    glUniform4f(loc[k][5], (float)blastU[0], (float)blastU[1], (float)blastU[2], (float)blastU[3]);
  }
  void dispatch(int k, unsigned groups) { glUseProgram(prog[k]); setU(k); glDispatchCompute(groups, 1, 1); glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); }

  // run up to `steps` 120 Hz steps within the GPU time budget; then rebuild the indirect draw lists
  void step(int steps) {
    // timer results from earlier frames (non-blocking)
    for (int q = 0; q < 2; q++) if (tqPending[q]) {
      GLint av = 0; glGetQueryObjectiv(tq[q], GL_QUERY_RESULT_AVAILABLE, &av);
      if (av) { GLuint64 ns; glGetQueryObjectui64v(tq[q], GL_QUERY_RESULT, &ns); tqPending[q] = false; passMs = ns / 1e6; if (tqSubs[q] > 0) { double per = passMs / tqSubs[q]; subMs = subMs > 0 ? subMs * 0.7 + per * 0.3 : per; } }
    }
    int subs = steps * substeps;
    if (subMs > 0) subs = std::min(subs, std::max(1, (int)(budgetMs / subMs)));
    dropped += steps * substeps - subs; if (!n) subs = 0; lastSubs = subs;
    bindAll();
    bool timing = !tqPending[tqi] && subs > 0;
    if (timing) glBeginQuery(GL_TIME_ELAPSED, tq[tqi]);
    if (pendingImp) { dispatch(K_IMPULSE, 1); pendingImp = false; }
    if (pendingBlast && n) { dispatch(K_BLAST, (n + 63) / 64); pendingBlast = false; wakeAll = true; }
    unsigned nd = (unsigned)n * STRIDE, nt = nd + nKin;
    for (int s = 0; s < subs; s++) {
      dispatch(K_UPD, (nd + 63) / 64); dispatch(K_CLEAR, GP_HASH / 64); dispatch(K_COUNT, (nt + 63) / 64);
      dispatch(K_SCANA, GP_NBLOCKS); dispatch(K_SCANB, 1); dispatch(K_SCANC, GP_NBLOCKS);
      dispatch(K_SCATTER, (nt + 63) / 64); dispatch(K_FORCES, (nd + 63) / 64); dispatch(K_INTEGRATE, (n + 63) / 64);
    }
    if (timing) { glEndQuery(GL_TIME_ELAPSED); tqPending[tqi] = true; tqSubs[tqi] = subs; tqi ^= 1; }
    if (subs) wakeAll = false;
    // indirect draw commands
    std::vector<uint32_t> c(types->size() * 5);
    for (size_t t = 0; t < types->size(); t++) { c[t * 5] = (*types)[t].indexCount; c[t * 5 + 1] = 0; c[t * 5 + 2] = 0; c[t * 5 + 3] = 0; c[t * 5 + 4] = 0; }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[15]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, c.size() * 4, c.data());
    if (n) dispatch(K_DRAW, (n + 63) / 64);
    glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
    // picking readback: copy when the previous copy has landed (fence polled, never waited)
    if (readFence) {
      GLenum r = glClientWaitSync(readFence, 0, 0);
      if (r == GL_ALREADY_SIGNALED || r == GL_CONDITION_SATISFIED) {
        const float* src = (const float*)readPtr; int m = readN;
        for (int i = 0; i < m; i++) { memcpy(&latest[(size_t)i * 4], src + (size_t)i * 16, 16); memcpy(&latest[(size_t)m * 4 + (size_t)i * 4], src + (size_t)i * 16 + 4, 16); }
        latestN = std::min(m, n); glDeleteSync(readFence); readFence = nullptr;
      }
    }
    if (!readFence && n) {
      glBindBuffer(GL_COPY_READ_BUFFER_, buf[0]); glBindBuffer(GL_COPY_WRITE_BUFFER_, readBuf);
      glCopyBufferSubData(GL_COPY_READ_BUFFER_, GL_COPY_WRITE_BUFFER_, 0, 0, (size_t)n * 64);
      readN = n; readFence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
  }
  // sleep count (blocking readback; benchmark only)
  int asleepCount() {
    if (!n) return 0; std::vector<float> d((size_t)n * 16);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[0]); glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, d.size() * 4, d.data());
    int a = 0; for (int i = 0; i < n; i++) if (d[(size_t)i * 16 + 15] > 0.5f) a++; return a;
  }
};
