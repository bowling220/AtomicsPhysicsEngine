// AtomicsVoxelEngine native — "real water": a GPU particle fluid, Position Based Fluids (Macklin & Mueller 2013)
// in OpenGL 4.5 compute shaders, modelled on gpuprops.h (counting-sort hash grid, three-pass prefix scan).
//   * 2 cm particles (8 g of water each), kernel radius h = 4 cm, density constraint clamped at C >= 0
//     (incompressible, no artificial tension), XSPH viscosity.
//   * collides with the room's static 2 cm bit field (same layout as gpuprops: 416 x 160 x 416).
//   * two-way coupling with the CPU rigid bodies (World): the particles of bodies near the fluid are uploaded as
//     boundary particles (Akinci-style, same 2 cm spacing). Every position correction a boundary particle causes is
//     the momentum it gives the fluid; the opposite impulse is accumulated per boundary particle (fixed-point
//     atomics), read back one frame later through a fenced persistent buffer and applied to the bodies as
//     impulses at the particles -> buoyancy (from pressure), drag and splashes come out of the same constraint.
#pragma once
#include "glload.h"
#include "physics.h"
#include <string>
#include <cstdio>

constexpr int FL_MAX = 262144, FL_MAXB = 65536, FL_HASH = 1 << 19, FL_NBLOCKS = FL_HASH / 256;

static const char* FL_COMMON = R"GLSL(
layout(std430, binding = 0) buffer Pos { vec4 pos[]; };
layout(std430, binding = 1) buffer Vel { vec4 vel[]; };
#ifndef ABSORB
layout(std430, binding = 2) buffer Pred { vec4 pred[]; };
layout(std430, binding = 3) buffer Lam { float lam[]; };
layout(std430, binding = 4) buffer GCount { uint gCount[]; };
layout(std430, binding = 5) buffer CellStart { uint cellStart[]; };
layout(std430, binding = 6) buffer BlockSums { uint blockSums[]; };
layout(std430, binding = 7) buffer Rank { uint rank_[]; };
layout(std430, binding = 8) buffer SIdx { uint sIdx[]; };
layout(std430, binding = 9) readonly buffer Bnd { vec4 bnd[]; };     // per boundary particle: pos, vel
layout(std430, binding = 10) buffer BImp { ivec4 bimp[]; };           // impulse on boundary particles, 1e-6 N s
layout(std430, binding = 11) readonly buffer SBits { uint sBits[]; };
layout(std430, binding = 15) readonly buffer HGrid { float hg[]; };   // coarse terrain heights (world map)
#else
layout(std430, binding = 17) readonly buffer SeaB { float gB[]; };   // sea ground height, depth, particles received (per slot)
layout(std430, binding = 18) readonly buffer SeaH { float gH[]; };
layout(std430, binding = 19) buffer SeaDep { int gDep[]; };
uniform vec4 Psea, PseaC;   // sea window origin (cells), sea level, mode 1 simulated / 2 still; cell size, cells per side
#endif
layout(std430, binding = 12) buffer Dp { vec4 dp[]; };
layout(std430, binding = 13) buffer Vel2 { vec4 vel2[]; };
layout(std430, binding = 14) buffer BBox { int bbox[]; };   // min xyz, live count, max xyz, 1 when the live count is valid
uniform vec4 Fd;   // fine static box origin xyz (world m), w > 0.5: outside the box use the coarse height grid
uniform vec4 Fe;   // coarse grid origin x, z, cell size, cells per side
uniform vec4 Fa;   // dt, n, nb, eps
uniform vec4 Fb;   // blast centre xyz, blast strength (N s)
uniform vec4 Fc;   // gravity, xsph c, boundary xsph c, max speed
const uint BFLAG = 0x80000000u;
const int SX = 416, SY = 160, SZ = 416;
const float PI = 3.14159265;
uint hashCell(ivec3 c) { return ((uint(c.x) * 73856093u) ^ (uint(c.y) * 19349663u) ^ (uint(c.z) * 83492791u)) & HMASK; }
#ifndef ABSORB
// c: 2 cm cell relative to the fine box origin (Fd.xyz)
bool solidCell(ivec3 c) {
  if (c.x >= 0 && c.y >= 0 && c.z >= 0 && c.x < SX && c.y < SY && c.z < SZ) { uint i = uint(c.x + SX * (c.y + SY * c.z)); return ((sBits[i >> 5u] >> (i & 31u)) & 1u) == 1u; }
  if (Fd.w < 0.5) return true;                       // room: the box is the whole map
  vec3 w = Fd.xyz + (vec3(c) + 0.5) * 0.02;
  int n = int(Fe.w); vec2 g = (w.xz - Fe.xy) / Fe.z; ivec2 gi = ivec2(floor(g));
  if (gi.x < 0 || gi.y < 0 || gi.x >= n - 1 || gi.y >= n - 1) return false;
  vec2 f = g - vec2(gi); int k = gi.x + n * gi.y;
  float h = mix(mix(hg[k], hg[k + 1], f.x), mix(hg[k + n], hg[k + n + 1], f.x), f.y);
  return w.y < h;
}
float W(float r2) { float x = H * H - r2; return x > 0.0 ? POLY6 * x * x * x : 0.0; }
vec3 gradW(vec3 d, float r) { if (r <= 1e-6 || r >= H) return vec3(0.0); float x = H - r; return SPIKY * x * x / r * d; }
vec3 collide(vec3 pw) {
  vec3 p = pw - Fd.xyz;                              // fine-box local
  for (int it = 0; it < 2; it++) {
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
    if (best <= 0.0) break;
    p += bn * best;
  }
  return p + Fd.xyz;
}
vec3 nbPos(uint j) { return (j & BFLAG) != 0u ? bnd[(j & ~BFLAG) * 2u].xyz : pred[j].xyz; }
#define FOR_NEIGHBOURS(P) ivec3 base_ = ivec3(floor(P / H - 0.5)); uint seen_[8]; uint ns_ = 0u; \
  for (uint c_ = 0u; c_ < 8u; c_++) { uint h_ = hashCell(base_ + ivec3(int(c_ & 1u), int((c_ >> 1u) & 1u), int((c_ >> 2u) & 1u))); \
    bool dup_ = false; for (uint s_ = 0u; s_ < ns_; s_++) if (seen_[s_] == h_) dup_ = true; if (dup_) continue; seen_[ns_++] = h_; \
    uint en_ = cellStart[h_] + gCount[h_]; for (uint e_ = cellStart[h_]; e_ < en_; e_++) { uint j = sIdx[e_];
#define END_NEIGHBOURS } }
#endif
)GLSL";

static const char* FL_KERNELS[] = {
// 0 predict (+ bbox of the fluid)
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y)) return;
  if (pos[i].w < -0.5) { pred[i] = vec4(0, 0, 0, -1); return; }   // given to the sea
  vec3 v = vel[i].xyz + vec3(0.0, Fc.x, 0.0) * Fa.x;
  float s = length(v); if (s > Fc.w) v *= Fc.w / s;
  vec3 p = collide(pos[i].xyz + v * Fa.x);
  pred[i] = vec4(p, 0.0); vel[i] = vec4(v, 0.0);
  ivec3 q = ivec3(p * 1000.0);
  atomicMin(bbox[0], q.x); atomicMin(bbox[1], q.y); atomicMin(bbox[2], q.z); atomicMax(bbox[4], q.x); atomicMax(bbox[5], q.y); atomicMax(bbox[6], q.z);
})GLSL",
// 1 clear grid
R"GLSL(layout(local_size_x = 256) in; void main() { uint i = gl_GlobalInvocationID.x; if (i <= HMASK) gCount[i] = 0u; })GLSL",
// 2 count
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x, n = uint(Fa.y); if (i >= n + uint(Fa.z)) return;
  if (i < n && pred[i].w < -0.5) return;
  vec3 p = i < n ? pred[i].xyz : bnd[(i - n) * 2u].xyz;
  rank_[i] = atomicAdd(gCount[hashCell(ivec3(floor(p / H)))], 1u);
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
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x, n = uint(Fa.y); if (i >= n + uint(Fa.z)) return;
  if (i < n && pred[i].w < -0.5) return;
  vec3 p = i < n ? pred[i].xyz : bnd[(i - n) * 2u].xyz;
  sIdx[cellStart[hashCell(ivec3(floor(p / H)))] + rank_[i]] = i < n ? i : ((i - n) | BFLAG);
})GLSL",
// 7 lambda
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y) || pred[i].w < -0.5) return;
  vec3 p = pred[i].xyz; float rho = 0.0, sum2 = 0.0; vec3 gi = vec3(0.0);
  FOR_NEIGHBOURS(p)
    vec3 d = p - nbPos(j); float r2 = dot(d, d); if (r2 >= H * H) continue;
    rho += MASS * W(r2);
    if (j != i) { vec3 g = MASS / RHO0 * gradW(d, sqrt(r2)); gi += g; if ((j & BFLAG) == 0u) sum2 += dot(g, g); }
  END_NEIGHBOURS
  float C = max(rho / RHO0 - 1.0, 0.0);
  lam[i] = -C / (sum2 + dot(gi, gi) + Fa.w);
})GLSL",
// 8 delta (+ boundary reaction impulses)
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y) || pred[i].w < -0.5) return;
  vec3 p = pred[i].xyz; float li = lam[i]; vec3 D = vec3(0.0);
  FOR_NEIGHBOURS(p)
    if (j == i) continue;
    vec3 d = p - nbPos(j); float r = length(d); if (r >= H) continue;
    if ((j & BFLAG) != 0u) {
      vec3 c = (li * 2.0) * MASS / RHO0 * gradW(d, r); D += c;
      ivec3 J = ivec3(-c * (MASS / Fa.x) * 1e6);
      uint b = j & ~BFLAG; atomicAdd(bimp[b].x, J.x); atomicAdd(bimp[b].y, J.y); atomicAdd(bimp[b].z, J.z);
    } else D += (li + lam[j]) * MASS / RHO0 * gradW(d, r);
  END_NEIGHBOURS
  float dl = length(D); if (dl > 0.01) D *= 0.01 / dl;
  dp[i] = vec4(D, 0.0);
})GLSL",
// 9 apply
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y) || pred[i].w < -0.5) return;
  pred[i] = vec4(collide(pred[i].xyz + dp[i].xyz), 0.0);
})GLSL",
// 10 velocity from positions
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y) || pred[i].w < -0.5) return;
  vec3 v = (pred[i].xyz - pos[i].xyz) / Fa.x; float s = length(v); if (s > Fc.w) v *= Fc.w / s;
  vel[i] = vec4(v, 0.0); pos[i] = vec4(pred[i].xyz, 0.0);
})GLSL",
// 11 XSPH viscosity (fluid-fluid and fluid-boundary: drag on the bodies)
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y) || pos[i].w < -0.5) return;
  vec3 p = pos[i].xyz, v = vel[i].xyz, dv = vec3(0.0);
  FOR_NEIGHBOURS(p)
    if (j == i) continue;
    if ((j & BFLAG) != 0u) {
      uint b = j & ~BFLAG; vec3 d = p - bnd[b * 2u].xyz; float r2 = dot(d, d); if (r2 >= H * H) continue;
      vec3 c = Fc.z * (bnd[b * 2u + 1u].xyz - v) * (MASS / RHO0) * W(r2); dv += c;
      ivec3 J = ivec3(-c * MASS * 1e6); atomicAdd(bimp[b].x, J.x); atomicAdd(bimp[b].y, J.y); atomicAdd(bimp[b].z, J.z);
    } else { vec3 d = p - pos[j].xyz; float r2 = dot(d, d); if (r2 >= H * H) continue; dv += Fc.y * (vel[j].xyz - v) * (MASS / RHO0) * W(r2); }
  END_NEIGHBOURS
  vel2[i] = vec4(v + dv, 0.0);
})GLSL",
// 12 copy velocities back
R"GLSL(layout(local_size_x = 128) in; void main() { uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y)) return; vel[i] = vel2[i]; })GLSL",
// 13 zero boundary impulses + reset bbox
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i < uint(Fa.z)) bimp[i] = ivec4(0);
  if (i == 0u) { bbox[0] = bbox[1] = bbox[2] = 1 << 30; bbox[4] = bbox[5] = bbox[6] = -(1 << 30); bbox[3] = bbox[7] = 0; }
})GLSL",
// 14 blast: radial velocity kick, impulse * cross-section / (4 pi r^2) / particle mass
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y)) return;
  vec3 d = pos[i].xyz - Fb.xyz; float r = max(length(d), 0.08);
  float dv = min(Fb.w * (2.0 * RAD) * (2.0 * RAD) / (4.0 * PI * r * r) / MASS, 12.0);
  if (dv > 0.05) vel[i].xyz += normalize(d + vec3(0.0, 1e-4, 0.0)) * dv;
})GLSL",
// 15 absorb: particles under the sea surface become sea water, the others are packed to the front (into dp / vel2)
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y)) return;
  if (i == 0u) bbox[7] = 1;
  vec4 p = pos[i]; if (p.w < -0.5) return;
  int n = int(PseaC.y); ivec2 c = ivec2(floor(p.xz / PseaC.x)), l = c - ivec2(Psea.xy);
  if (l.x >= 0 && l.y >= 0 && l.x < n && l.y < n) {
    ivec2 m = ((c % n) + n) % n; int s = m.x + n * m.y; float d = Psea.w < 1.5 ? gH[s] : Psea.z - gB[s];
    if (d > 0.03 && p.y < gB[s] + d + RAD) { if (Psea.w < 1.5) atomicAdd(gDep[s], 1); return; }
  }
  int k = atomicAdd(bbox[3], 1); dp[k] = p; vel2[k] = vel[i];
})GLSL",
// 16 copy the packed particles back; the freed tail is marked dead
R"GLSL(layout(local_size_x = 128) in; void main() {
  uint i = gl_GlobalInvocationID.x; if (i >= uint(Fa.y)) return;
  if (i < uint(bbox[3])) { pos[i] = dp[i]; vel[i] = vel2[i]; } else pos[i] = vec4(0.0, -1e6, 0.0, -1.0);
})GLSL",
};
enum { FK_PRED, FK_CLEAR, FK_COUNT, FK_SCANA, FK_SCANB, FK_SCANC, FK_SCATTER, FK_LAMBDA, FK_DELTA, FK_APPLY, FK_VEL, FK_XSPH, FK_COPY, FK_ZERO, FK_BLAST, FK_ABSORB, FK_PACK, FK_N };

struct GPUFluid {
  double d = 0.02, h = 0.04, rho0 = 1000, mass = 0;
  int n = 0, nb = 0, iterations = 3, substeps = 4; double xsph = 0.02, xsphB = 0.4, maxSpeed = 7, eps = 300, budgetMs = 6;
  GLuint prog[FK_N] = {}; GLint uA[FK_N], uB[FK_N], uC[FK_N], uD[FK_N], uE[FK_N];
  float org[4] = { 0, 0, 0, 0 }, hgo[4] = { 0, 0, 1, 2 }; GLuint hgBuf = 0;   // fine box origin (+ use coarse grid), coarse grid params
  GLuint buf[15] = {};
  float sea[4] = {}, seaC[4] = { 1, 1, 0, 0 }; GLuint seaB = 0, seaH = 0, seaDep = 0; bool spawned = false, atSea = false;   // sea to pour into (owner sets it every frame)
  GLuint readBuf = 0; char* readPtr = nullptr; GLsync fence = nullptr;
  struct Range { RigidBody* b; int start, count; };
  std::vector<Range> ranges, inflight; int inflightN = 0;
  float bboxLo[3] = { 1, 1, 1 }, bboxHi[3] = { -1, -1, -1 };
  bool pendingBlast = false; float blast[4] = {};
  GLuint tq = 0; bool tqPending = false; double gpuMs = 0, subCredit = 0; int lastSubs = 0;
  std::string error;

  ~GPUFluid() { if (fence) glDeleteSync(fence); glDeleteBuffers(15, buf); if (hgBuf) glDeleteBuffers(1, &hgBuf); if (readBuf) glDeleteBuffers(1, &readBuf); }

  bool init(const GLuint staticBits) {
    mass = 1000 * d * d * d;
    double poly6 = 315.0 / (64 * 3.14159265 * std::pow(h, 9)), spiky = -45.0 / (3.14159265 * std::pow(h, 6));
    // rest density = what a particle sees in a resting 2 cm lattice (so the lattice is exactly at rest)
    double s = 0; for (int z = -2; z <= 2; z++) for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { double r2 = (x * x + y * y + z * z) * d * d; if (r2 < h * h) s += poly6 * std::pow(h * h - r2, 3); }
    rho0 = mass * s;
    char defs[512];
    snprintf(defs, sizeof defs, "#version 450\n#define H %.6f\n#define RAD %.6f\n#define MASS %.8f\n#define RHO0 %.4f\n#define POLY6 %.6e\n#define SPIKY %.6e\n#define HMASK %uu\n#define NBLOCKS %du\n",
      h, d * 0.5, mass, rho0, poly6, spiky, (unsigned)(FL_HASH - 1), FL_NBLOCKS);
    for (int k = 0; k < FK_N; k++) {
      std::string src = std::string(defs) + (k >= FK_ABSORB ? "#define ABSORB\n" : "") + FL_COMMON + FL_KERNELS[k];
      GLuint sh = glCreateShader(GL_COMPUTE_SHADER); const char* sp = src.c_str(); glShaderSource(sh, 1, &sp, nullptr); glCompileShader(sh);
      GLint ok; glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
      if (!ok) { char log[4096]; glGetShaderInfoLog(sh, 4096, nullptr, log); error = "fluid kernel " + std::to_string(k) + ": " + log; return false; }
      GLuint p = glCreateProgram(); glAttachShader(p, sh); glLinkProgram(p); glDeleteShader(sh);
      glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { char log[4096]; glGetProgramInfoLog(p, 4096, nullptr, log); error = log; return false; }
      prog[k] = p; uA[k] = glGetUniformLocation(p, "Fa"); uB[k] = glGetUniformLocation(p, "Fb"); uC[k] = glGetUniformLocation(p, "Fc"); uD[k] = glGetUniformLocation(p, "Fd"); uE[k] = glGetUniformLocation(p, "Fe");
    }
    size_t PT = (size_t)FL_MAX + FL_MAXB;
    size_t sizes[15] = { (size_t)FL_MAX * 16, (size_t)FL_MAX * 16, (size_t)FL_MAX * 16, (size_t)FL_MAX * 4, (size_t)FL_HASH * 4, (size_t)FL_HASH * 4, (size_t)FL_NBLOCKS * 4,
      PT * 4, PT * 4, (size_t)FL_MAXB * 32, (size_t)FL_MAXB * 16, 16, (size_t)FL_MAX * 16, (size_t)FL_MAX * 16, 32 };
    glGenBuffers(15, buf);
    for (int i = 0; i < 15; i++) { if (i == 11) continue; glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[i]); glBufferData(GL_SHADER_STORAGE_BUFFER, sizes[i], nullptr, GL_DYNAMIC_COPY); }
    glDeleteBuffers(1, &buf[11]); buf[11] = staticBits;   // shared with GPU props (not owned)
    glGenBuffers(1, &readBuf); glBindBuffer(0x8F37, readBuf);
    size_t rb = 32 + (size_t)FL_MAXB * 16;
    glBufferStorage(0x8F37, rb, nullptr, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT | GL_CLIENT_STORAGE_BIT);
    readPtr = (char*)glMapBufferRange(0x8F37, 0, rb, GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
    glGenQueries(1, &tq);
    glGenBuffers(1, &hgBuf); glBindBuffer(GL_SHADER_STORAGE_BUFFER, hgBuf); { float z4[4] = {}; glBufferData(GL_SHADER_STORAGE_BUFFER, 16, z4, GL_DYNAMIC_DRAW); }
    return true;
  }
  void release() { buf[11] = 0; }
  // world map: coarse terrain heights (n x n, row-major x + n z) outside the fine box
  void setHeightGrid(const std::vector<float>& h, double x0, double z0, double cell, int nn) {
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, hgBuf); glBufferData(GL_SHADER_STORAGE_BUFFER, h.size() * 4, h.data(), GL_DYNAMIC_DRAW);
    hgo[0] = (float)x0; hgo[1] = (float)z0; hgo[2] = (float)cell; hgo[3] = (float)nn; org[3] = 1;
  }   // the static field belongs to GPUProps

  // a block of particles on a 2 cm lattice (world metres), with a little jitter so it does not stay a crystal
  int spawn(V3 lo, V3 hi, V3 v0 = {}) {
    std::vector<float> P, Vv;
    for (double y = lo.y + d / 2; y < hi.y; y += d) for (double z = lo.z + d / 2; z < hi.z; z += d) for (double x = lo.x + d / 2; x < hi.x; x += d) {
      if (n + (int)P.size() / 4 >= FL_MAX) break;
      float j = (float)((rand() / (double)RAND_MAX - 0.5) * d * 0.1);
      P.insert(P.end(), { (float)x + j, (float)y, (float)z - j, 0.f }); Vv.insert(Vv.end(), { (float)v0.x, (float)v0.y, (float)v0.z, 0.f });
    }
    int k = (int)P.size() / 4; if (!k) return 0;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[0]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, (size_t)n * 16, P.size() * 4, P.data());
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[1]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, (size_t)n * 16, Vv.size() * 4, Vv.data());
    for (int a = 0; a < 3; a++) { bboxLo[a] = std::min(bboxLo[a] > bboxHi[a] ? 1e9f : bboxLo[a], (float)(&lo.x)[a]); bboxHi[a] = std::max(bboxHi[a] < -0.5f ? -1e9f : bboxHi[a], (float)(&hi.x)[a]); }
    n += k; spawned = true; return k;
  }
  void clear() { n = 0; spawned = true; bboxLo[0] = bboxLo[1] = bboxLo[2] = 1; bboxHi[0] = bboxHi[1] = bboxHi[2] = -1; }
  void explode(V3 c, double impulse) { pendingBlast = true; blast[0] = (float)c.x; blast[1] = (float)c.y; blast[2] = (float)c.z; blast[3] = (float)impulse; }

  void setU(int k, double dt) {
    glUniform4f(uA[k], (float)dt, (float)n, (float)nb, (float)eps);
    glUniform4f(uB[k], blast[0], blast[1], blast[2], blast[3]);
    glUniform4f(uC[k], -9.81f, (float)xsph, (float)xsphB, (float)maxSpeed);
    glUniform4f(uD[k], org[0], org[1], org[2], org[3]); glUniform4f(uE[k], hgo[0], hgo[1], hgo[2], hgo[3]);
  }
  void dispatch(int k, unsigned threads, double dt, unsigned local = 128) { glUseProgram(prog[k]); setU(k, dt); glDispatchCompute((threads + local - 1) / local, 1, 1); glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); }

  // 1) read back last frame's boundary impulses and apply them; 2) upload this frame's boundary particles
  void couple(World& w) {
    if (fence) {
      GLenum r = glClientWaitSync(fence, 0, 0);
      if (r == GL_ALREADY_SIGNALED || r == GL_CONDITION_SATISFIED) {
        const int* bb = (const int*)readPtr;
        if (bb[7] == 1 && !spawned) n = std::min(n, bb[3]);   // particles the sea took; a spawn since the copy makes the count stale
        spawned = false;
        if (n && bb[0] <= bb[4]) for (int a = 0; a < 3; a++) { bboxLo[a] = bb[a] * 1e-3f; bboxHi[a] = bb[4 + a] * 1e-3f; }
        const int* J = (const int*)(readPtr + 32);
        std::unordered_set<RigidBody*> alive; for (auto& up : w.bodies) alive.insert(up.get());
        for (auto& rg : inflight) {
          RigidBody* b = rg.b; if (!alive.count(b)) continue;
          const float* Wp = w.worldParticles(b); V3 P, L; bool any = false;
          for (int q = 0; q < rg.count; q++) {
            const int* j = J + (size_t)(rg.start + q) * 4; if (!j[0] && !j[1] && !j[2]) continue;
            V3 imp = v3(j[0], j[1], j[2]) * 1e-6; size_t pi = (size_t)q * 3; if (pi + 2 >= b->wpos.size()) break;
            V3 r = v3(Wp[pi], Wp[pi + 1], Wp[pi + 2]) - b->pos; P = P + imp; L = L + cross(r, imp); any = true;
          }
          if (!any) continue;
          V3 dv = P * b->s->invMass, dw = mul(b->invIw, L);
          double dl = len(dv); if (dl > 3) { dv = dv * (3 / dl); dw = dw * (3 / dl); }
          if (b->sleeping) { if (dl < 0.02) continue; w.wake(b); }
          b->v = b->v + dv; b->w = b->w + dw;
        }
        glDeleteSync(fence); fence = nullptr;
      }
    }
    // boundary particles of bodies overlapping the fluid's bounding box (+ 5 cm)
    ranges.clear(); nb = 0;
    if (!n) return;
    static std::vector<float> B((size_t)FL_MAXB * 8);
    const double m = 0.05;
    for (auto& up : w.bodies) {
      RigidBody* b = up.get(); const double* a = b->aabb;
      if (a[3] < bboxLo[0] - m || a[0] > bboxHi[0] + m || a[4] < bboxLo[1] - m || a[1] > bboxHi[1] + m || a[5] < bboxLo[2] - m || a[2] > bboxHi[2] + m) continue;
      const float* Wp = w.worldParticles(b); int np = (int)b->wpos.size() / 3;
      if (nb + np > FL_MAXB) break;
      for (int q = 0; q < np; q++) {
        V3 r = v3(Wp[q * 3], Wp[q * 3 + 1], Wp[q * 3 + 2]) - b->pos, vv = b->v + cross(b->w, r); float* o = &B[(size_t)(nb + q) * 8];
        o[0] = Wp[q * 3]; o[1] = Wp[q * 3 + 1]; o[2] = Wp[q * 3 + 2]; o[3] = 0; o[4] = (float)vv.x; o[5] = (float)vv.y; o[6] = (float)vv.z; o[7] = 0;
      }
      ranges.push_back({ b, nb, np }); nb += np;
    }
    if (nb) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[9]); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (size_t)nb * 32, B.data()); }
  }

  void step(int steps) {
    lastSubs = 0;
    if (tqPending) { GLint av = 0; glGetQueryObjectiv(tq, GL_QUERY_RESULT_AVAILABLE, &av); if (av) { GLuint64 ns; glGetQueryObjectui64v(tq, GL_QUERY_RESULT, &ns); gpuMs = ns / 1e6; tqPending = false; } }
    if (!n) return;
    for (int i = 0; i < 15; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, buf[i]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 15, hgBuf);
    double dt = 1.0 / 120 / substeps;
    // substeps this frame: whatever fits budgetMs at the measured cost per substep. Fractions carry over as credit, so a
    // flood too big for one substep per frame runs one every few frames (slow motion) instead of stalling the GPU.
    int subs = steps * substeps;
    if (gpuMs > 0) {
      double per = gpuMs / std::max(1, prevSubs);
      if (per > 0) { subCredit = std::min(subCredit + budgetMs / per, (double)std::max(1, subs)); subs = std::min(subs, (int)subCredit); subCredit -= subs; }
    }
    bool timing = !tqPending && subs > 0; if (timing) glBeginQuery(GL_TIME_ELAPSED, tq);
    dispatch(FK_ZERO, std::max(nb, 1), dt);
    if (pendingBlast) { dispatch(FK_BLAST, n, dt); pendingBlast = false; }
    unsigned nt = (unsigned)(n + nb);
    for (int s = 0; s < subs; s++) {
      dispatch(FK_PRED, n, dt); dispatch(FK_CLEAR, FL_HASH, dt, 256); dispatch(FK_COUNT, nt, dt);
      dispatch(FK_SCANA, FL_HASH, dt, 256); dispatch(FK_SCANB, 256, dt, 256); dispatch(FK_SCANC, FL_HASH, dt, 256);
      dispatch(FK_SCATTER, nt, dt);
      for (int it = 0; it < iterations; it++) { dispatch(FK_LAMBDA, n, dt); dispatch(FK_DELTA, n, dt); dispatch(FK_APPLY, n, dt); }
      dispatch(FK_VEL, n, dt); dispatch(FK_XSPH, n, dt); dispatch(FK_COPY, n, dt);
    }
    atSea = sea[3] > 0.5f && seaDep && bboxLo[1] < sea[2] + 1.5f;
    if (atSea) {
      GLuint e[3] = { seaB, seaH, seaDep }; for (int i = 0; i < 3; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 17 + i, e[i]);
      glUseProgram(prog[FK_ABSORB]); glUniform4fv(glGetUniformLocation(prog[FK_ABSORB], "Psea"), 1, sea); glUniform4fv(glGetUniformLocation(prog[FK_ABSORB], "PseaC"), 1, seaC);
      dispatch(FK_ABSORB, n, dt); dispatch(FK_PACK, n, dt);
    }
    if (timing) { glEndQuery(GL_TIME_ELAPSED); tqPending = true; prevSubs = std::max(1, subs); }
    lastSubs = subs;
    if (!fence) {   // bbox + boundary impulses -> persistent buffer (read next frame)
      glMemoryBarrier(0xFFFFFFFF);
      glBindBuffer(0x8F36, buf[14]); glBindBuffer(0x8F37, readBuf); glCopyBufferSubData(0x8F36, 0x8F37, 0, 0, 32);
      if (nb) { glBindBuffer(0x8F36, buf[10]); glCopyBufferSubData(0x8F36, 0x8F37, 0, 32, (size_t)nb * 16); }
      inflight = ranges; fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
  }
  int prevSubs = 1;
};
