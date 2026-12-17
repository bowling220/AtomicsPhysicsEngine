// AtomicsVoxelEngine native — furniture/prop definitions, dual-resolution voxelization, OBJ/STL import.
#pragma once
#include "physics.h"
#include "materials.h"
#include <fstream>
#include <sstream>
#include <functional>

struct Prim {
  enum T { BOX, CYL, SPH, CONE, VOX } t; double a[6] = {}; double r = 0, ri = 0, r0 = 0, r1 = 0, th = 0; uint8_t m = 1;
  const std::vector<uint8_t>* vox = nullptr; int vn[3] = {}; double vs = 1; bool vmat = false;   // VOX: voxel size in cm; vmat: voxel values are materials
};
inline Prim BOXp(double x0, double y0, double z0, double x1, double y1, double z1, uint8_t m) { Prim p{ Prim::BOX }; double v[6] = { x0, y0, z0, x1, y1, z1 }; memcpy(p.a, v, sizeof v); p.m = m; return p; }
inline Prim CYLp(double cx, double cz, double r, double y0, double y1, uint8_t m, double ri = 0) { Prim p{ Prim::CYL }; p.a[0] = cx; p.a[1] = y0; p.a[2] = cz; p.a[4] = y1; p.r = r; p.ri = ri; p.m = m; return p; }
inline Prim SPHp(double cx, double cy, double cz, double r, uint8_t m) { Prim p{ Prim::SPH }; p.a[0] = cx; p.a[1] = cy; p.a[2] = cz; p.r = r; p.m = m; return p; }
inline Prim CONEp(double cx, double cz, double y0, double y1, double r0, double r1, double th, uint8_t m) { Prim p{ Prim::CONE }; p.a[0] = cx; p.a[1] = y0; p.a[2] = cz; p.a[4] = y1; p.r0 = r0; p.r1 = r1; p.th = th; p.m = m; return p; }

inline void primBounds(const Prim& p, double* b) {
  switch (p.t) {
  case Prim::BOX: memcpy(b, p.a, sizeof p.a); break;
  case Prim::CYL: b[0] = p.a[0] - p.r; b[1] = p.a[1]; b[2] = p.a[2] - p.r; b[3] = p.a[0] + p.r; b[4] = p.a[4]; b[5] = p.a[2] + p.r; break;
  case Prim::SPH: for (int k = 0; k < 3; k++) { b[k] = p.a[k] - p.r; b[k + 3] = p.a[k] + p.r; } break;
  case Prim::CONE: { double r = std::max(p.r0, p.r1); b[0] = p.a[0] - r; b[1] = p.a[1]; b[2] = p.a[2] - r; b[3] = p.a[0] + r; b[4] = p.a[4]; b[5] = p.a[2] + r; break; }
  case Prim::VOX: b[0] = b[1] = b[2] = 0; b[3] = p.vn[0] * p.vs; b[4] = p.vn[1] * p.vs; b[5] = p.vn[2] * p.vs; break;
  }
}
inline bool primInside(const Prim& p, double x, double y, double z) {
  switch (p.t) {
  case Prim::BOX: return x >= p.a[0] && x < p.a[3] && y >= p.a[1] && y < p.a[4] && z >= p.a[2] && z < p.a[5];
  case Prim::CYL: { if (y < p.a[1] || y >= p.a[4]) return false; double d = std::hypot(x - p.a[0], z - p.a[2]); return d < p.r && d >= p.ri; }
  case Prim::SPH: return std::sqrt((x - p.a[0]) * (x - p.a[0]) + (y - p.a[1]) * (y - p.a[1]) + (z - p.a[2]) * (z - p.a[2])) < p.r;
  case Prim::CONE: { if (y < p.a[1] || y >= p.a[4]) return false; double t = (y - p.a[1]) / (p.a[4] - p.a[1]), rr = p.r0 + (p.r1 - p.r0) * t, d = std::hypot(x - p.a[0], z - p.a[2]); return d < rr && d >= rr - p.th; }
  case Prim::VOX: { int X = (int)std::floor(x / p.vs), Y = (int)std::floor(y / p.vs), Z = (int)std::floor(z / p.vs); return X >= 0 && Y >= 0 && Z >= 0 && X < p.vn[0] && Y < p.vn[1] && Z < p.vn[2] && (*p.vox)[X + p.vn[0] * (Y + p.vn[1] * Z)]; }
  }
  return false;
}

inline uint8_t primMat(const Prim& p, double x, double y, double z) {
  if (p.t != Prim::VOX || !p.vmat) return p.m;
  int X = (int)std::floor(x / p.vs), Y = (int)std::floor(y / p.vs), Z = (int)std::floor(z / p.vs); return (*p.vox)[X + p.vn[0] * (Y + p.vn[1] * Z)];
}
// cellMin: 1 cm voxels (of 8) a 2 cm physics cell needs to count as solid; 1 keeps thin/hollow props (cups, plates, cutlery) intact
struct Def { std::string name; std::vector<Prim> prims; int cellMin = 3; };
namespace defs {
inline Def table() { return { "table", { BOXp(0, 72, 0, 120, 76, 80, 6), BOXp(4, 0, 4, 10, 72, 10, 6), BOXp(110, 0, 4, 116, 72, 10, 6), BOXp(4, 0, 70, 10, 72, 76, 6), BOXp(110, 0, 70, 116, 72, 76, 6),
  BOXp(10, 64, 6, 110, 72, 8, 6), BOXp(10, 64, 72, 110, 72, 74, 6), BOXp(6, 64, 10, 8, 72, 70, 6), BOXp(112, 64, 10, 114, 72, 70, 6) } }; }
inline Def chair() { return { "chair", { BOXp(0, 44, 0, 44, 48, 44, 19), BOXp(2, 0, 2, 6, 44, 6, 19), BOXp(38, 0, 2, 42, 44, 6, 19), BOXp(2, 0, 38, 6, 44, 42, 19), BOXp(38, 0, 38, 42, 44, 42, 19),
  BOXp(2, 48, 38, 6, 94, 42, 19), BOXp(38, 48, 38, 42, 94, 42, 19), BOXp(6, 62, 38, 38, 68, 42, 19), BOXp(6, 82, 38, 38, 92, 42, 19), BOXp(4, 48, 4, 40, 52, 36, 10) } }; }
inline Def bookshelf() { return { "bookshelf", { BOXp(0, 0, 0, 2, 180, 30, 7), BOXp(78, 0, 0, 80, 180, 30, 7), BOXp(2, 0, 0, 78, 180, 2, 7), BOXp(2, 0, 2, 78, 4, 30, 7), BOXp(2, 44, 2, 78, 46, 30, 7),
  BOXp(2, 84, 2, 78, 86, 30, 7), BOXp(2, 124, 2, 78, 126, 30, 7), BOXp(2, 164, 2, 78, 166, 30, 7), BOXp(2, 178, 2, 78, 180, 30, 7) } }; }
inline Def book(uint8_t m) { return { "book", { BOXp(0, 0, 0, 4, 26, 18, m) } }; }
inline Def box(int s) { double h = s / 2.0; return { "box " + std::to_string(s) + "cm", { BOXp(0, 0, 0, s, s, s, 8), BOXp(h - 3, s - 2, 0, h + 3, s, s, 20), BOXp(h - 3, 0, 0, h + 3, s, 2, 20), BOXp(h - 3, 0, s - 2, h + 3, s, s, 20) } }; }
inline Def lamp() { return { "floor lamp", { CYLp(18, 18, 14, 0, 4, 9), CYLp(18, 18, 2, 4, 136, 9), CONEp(18, 18, 128, 158, 18, 11, 2, 15), SPHp(18, 140, 18, 4, 14) } }; }
inline Def mug() { return { "mug", { CYLp(6, 6, 6, 0, 12, 14, 4), CYLp(6, 6, 6, 0, 2, 14), BOXp(11, 3, 5, 15, 9, 7, 14), BOXp(13, 3, 5, 15, 9, 7, 14) } }; }
inline Def can() { return { "can", { CYLp(4, 4, 4, 0, 12, 9) } }; }
inline Def ball() { return { "ball", { SPHp(11, 11, 11, 11, 16) } }; }
inline Def die(uint8_t m) { return { "block", { BOXp(0, 0, 0, 8, 8, 8, m) } }; }
inline Def pblock() { return { "prop block", { BOXp(0, 0, 0, 8, 8, 8, 14) } }; }
inline Def pbrick() { return { "prop brick", { BOXp(0, 0, 0, 12, 6, 6, 14) } }; }
inline Def pball() { return { "prop ball", { SPHp(5, 5, 5, 5, 14) } }; }
inline Def pcan() { return { "prop can", { CYLp(3, 3, 3, 0, 10, 14) } }; }
}

inline std::shared_ptr<BodyShape> buildBody(const Def& def) {
  const auto& M = MATS();
  double mn[3] = { 1e9, 1e9, 1e9 }, mx[3] = { -1e9, -1e9, -1e9 }, b[6];
  for (auto& p : def.prims) { primBounds(p, b); for (int a = 0; a < 3; a++) { mn[a] = std::min(mn[a], b[a]); mx[a] = std::max(mx[a], b[a + 3]); } }
  // prim coordinates are centimetres; the body grid samples them at the world voxel size VS
  const double vcm = VS * 100;
  int o[3], n[3];   // o: grid origin in cm (whole multiple of 2 voxels), n: size in voxels (even)
  for (int a = 0; a < 3; a++) {
    o[a] = (int)std::lround(std::floor(mn[a] / (2 * vcm)) * 2 * vcm - 2 * vcm);
    n[a] = (int)std::ceil((mx[a] - o[a]) / (2 * vcm)) * 2 + 2;
  }
  int nx = n[0], ny = n[1], nz = n[2];
  std::vector<uint8_t> dense((size_t)nx * ny * nz, 0);
  for (auto& p : def.prims) {
    primBounds(p, b);
    int x0 = std::max(0, (int)std::floor((b[0] - o[0]) / vcm)), x1 = std::min(nx, (int)std::ceil((b[3] - o[0]) / vcm)), y0 = std::max(0, (int)std::floor((b[1] - o[1]) / vcm)), y1 = std::min(ny, (int)std::ceil((b[4] - o[1]) / vcm)), z0 = std::max(0, (int)std::floor((b[2] - o[2]) / vcm)), z1 = std::min(nz, (int)std::ceil((b[5] - o[2]) / vcm));
    for (int z = z0; z < z1; z++) for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
      if (primInside(p, o[0] + (x + 0.5) * vcm, o[1] + (y + 0.5) * vcm, o[2] + (z + 0.5) * vcm)) dense[x + (size_t)nx * (y + (size_t)ny * z)] = primMat(p, o[0] + (x + 0.5) * vcm, o[1] + (y + 0.5) * vcm, o[2] + (z + 0.5) * vcm);
  }
  auto S = std::make_shared<BodyShape>();
  S->name = def.name; memcpy(S->origin, o, sizeof o); memcpy(S->dims, n, sizeof n);
  S->grid = std::make_unique<VoxelGrid>((nx + 31) / 32, (ny + 31) / 32, (nz + 31) / 32, false);
  S->grid->loadDense(dense.data(), nx, ny, nz);
  int n2x = nx / 2, n2y = ny / 2, n2z = nz / 2; size_t N2 = (size_t)n2x * n2y * n2z;
  std::vector<uint8_t> cell(N2), cmat(N2);
  for (int z = 0; z < n2z; z++) for (int y = 0; y < n2y; y++) for (int x = 0; x < n2x; x++) {
    int cnt = 0; uint8_t m = 0;
    for (int s = 0; s < 8; s++) { uint8_t v = dense[(2 * x + (s & 1)) + (size_t)nx * ((2 * y + ((s >> 1) & 1)) + (size_t)ny * (2 * z + ((s >> 2) & 1)))]; if (v) { cnt++; m = v; } }
    if (cnt >= def.cellMin) { size_t i = x + (size_t)n2x * (y + (size_t)n2y * z); cell[i] = 1; cmat[i] = m; }
  }
  // mass, centre of mass and inertia from the render voxels (exact volume, also for thin shells)
  double Mass = 0; V3 c; std::vector<double> matMass(M.size(), 0); const double vv = VS * VS * VS; size_t nvox = 0;
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
    uint8_t mt = dense[x + (size_t)nx * (y + (size_t)ny * z)]; if (!mt) continue;
    nvox++; double m = M[mt].density * vv; Mass += m; matMass[mt] += m; c = c + v3((x + 0.5) * VS, (y + 0.5) * VS, (z + 0.5) * VS) * m;
  }
  if (Mass <= 0) Mass = 1e-3;
  S->volume = nvox * vv; S->com = c * (1 / Mass); S->mass = Mass; S->invMass = 1 / Mass;
  M3 I; for (int k = 0; k < 9; k++) I[k] = 0;
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
    uint8_t mt = dense[x + (size_t)nx * (y + (size_t)ny * z)]; if (!mt) continue;
    double m = M[mt].density * vv; V3 r = v3((x + 0.5) * VS, (y + 0.5) * VS, (z + 0.5) * VS) - S->com;
    double r2 = dot(r, r), own = m * VS * VS / 6;
    I[0] += m * (r2 - r.x * r.x) + own; I[4] += m * (r2 - r.y * r.y) + own; I[8] += m * (r2 - r.z * r.z) + own;
    I[1] -= m * r.x * r.y; I[2] -= m * r.x * r.z; I[5] -= m * r.y * r.z;
  }
  I[3] = I[1]; I[6] = I[2]; I[7] = I[5];
  if (I[0] <= 0) { I[0] = I[4] = I[8] = 1e-6; }
  S->Il = I; S->invIl = m3inv(I);
  // layers
  std::vector<int8_t> layer(N2, -1);
  auto idx = [&](int x, int y, int z) -> long { return (x < 0 || y < 0 || z < 0 || x >= n2x || y >= n2y || z >= n2z) ? -1 : (long)(x + (size_t)n2x * (y + (size_t)n2y * z)); };
  static const int NB[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
  for (int z = 0; z < n2z; z++) for (int y = 0; y < n2y; y++) for (int x = 0; x < n2x; x++) {
    long i = idx(x, y, z); if (!cell[i]) continue;
    for (auto& d : NB) { long j = idx(x + d[0], y + d[1], z + d[2]); if (j < 0 || !cell[j]) { layer[i] = 0; break; } }
  }
  for (int L = 1; L <= 2; L++) for (int z = 0; z < n2z; z++) for (int y = 0; y < n2y; y++) for (int x = 0; x < n2x; x++) {
    long i = idx(x, y, z); if (!cell[i] || layer[i] >= 0) continue;
    for (auto& d : NB) { long j = idx(x + d[0], y + d[1], z + d[2]); if (j >= 0 && layer[j] == L - 1) { layer[i] = (int8_t)L; break; } }
  }
  auto countL = [&](int ml) { int k = 0; for (size_t i = 0; i < N2; i++) if (cell[i] && layer[i] >= 0 && layer[i] <= ml) k++; return k; };
  int maxL = 2, pc = countL(2), stride = 1; S->particleMode = "shell+2";
  if (pc > 10000) { maxL = 0; pc = countL(0); S->particleMode = "shell only"; }
  if (pc > 10000) { stride = (pc + 9999) / 10000; S->particleMode = "shell, 1/" + std::to_string(stride) + " subsampled"; }
  int k = 0; S->lmin = { 1e9, 1e9, 1e9 }; S->lmax = { -1e9, -1e9, -1e9 };
  for (int z = 0; z < n2z; z++) for (int y = 0; y < n2y; y++) for (int x = 0; x < n2x; x++) {
    size_t i = x + (size_t)n2x * (y + (size_t)n2y * z);
    if (!cell[i] || layer[i] < 0 || layer[i] > maxL) continue;
    if ((k++ % stride) != 0) continue;
    V3 p = v3((x + 0.5) * PS, (y + 0.5) * PS, (z + 0.5) * PS) - S->com;
    S->particles.push_back((float)p.x); S->particles.push_back((float)p.y); S->particles.push_back((float)p.z);
    S->lmin = { std::min(S->lmin.x, p.x - PR), std::min(S->lmin.y, p.y - PR), std::min(S->lmin.z, p.z - PR) };
    S->lmax = { std::max(S->lmax.x, p.x + PR), std::max(S->lmax.y, p.y + PR), std::max(S->lmax.z, p.z + PR) };
  }
  if (S->particles.empty()) {   // smaller than one particle at this voxel size: one particle at the COM
    S->particles = { 0.f, 0.f, 0.f }; S->lmin = { -PR, -PR, -PR }; S->lmax = { PR, PR, PR }; S->particleMode = "single";
  }
  // SDF (chamfer)
  int pad = 2, sx = n2x + 2 * pad, sy = n2y + 2 * pad, sz = n2z + 2 * pad; size_t SN = (size_t)sx * sy * sz;
  std::vector<float> dOut(SN, 1e6f), dIn(SN, 1e6f); std::vector<uint8_t> solid(SN, 0);
  for (int z = 0; z < n2z; z++) for (int y = 0; y < n2y; y++) for (int x = 0; x < n2x; x++) if (cell[x + (size_t)n2x * (y + (size_t)n2y * z)]) solid[(x + pad) + (size_t)sx * ((y + pad) + (size_t)sy * (z + pad))] = 1;
  for (size_t i = 0; i < SN; i++) { if (solid[i]) dOut[i] = 0; else dIn[i] = 0; }
  struct Off { int dx, dy, dz; float w; }; std::vector<Off> offs;
  for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
    if (dz < 0 || (dz == 0 && dy < 0) || (dz == 0 && dy == 0 && dx < 0)) offs.push_back({ dx, dy, dz, (float)std::sqrt(dx * dx + dy * dy + dz * dz) });
  auto chamfer = [&](std::vector<float>& D) {
    for (int pass = 0; pass < 2; pass++) {
      int sg = pass ? -1 : 1;
      for (int zz = 0; zz < sz; zz++) for (int yy = 0; yy < sy; yy++) for (int xx = 0; xx < sx; xx++) {
        int x = pass ? sx - 1 - xx : xx, y = pass ? sy - 1 - yy : yy, z = pass ? sz - 1 - zz : zz;
        size_t i = x + (size_t)sx * (y + (size_t)sy * z); float v = D[i];
        for (auto& f : offs) {
          int X = x + f.dx * sg, Y = y + f.dy * sg, Z = z + f.dz * sg;
          if (X < 0 || Y < 0 || Z < 0 || X >= sx || Y >= sy || Z >= sz) continue;
          float cc = D[X + (size_t)sx * (Y + (size_t)sy * Z)] + f.w; if (cc < v) v = cc;
        }
        D[i] = v;
      }
    }
  };
  chamfer(dOut); chamfer(dIn);
  S->sdf.resize(SN);
  for (size_t i = 0; i < SN; i++) S->sdf[i] = solid[i] ? -(dIn[i] - 0.5f) * (float)PS : (dOut[i] - 0.5f) * (float)PS;
  S->sd[0] = sx; S->sd[1] = sy; S->sd[2] = sz; S->pad = pad;
  size_t dm = 1; for (size_t m = 1; m < M.size(); m++) if (matMass[m] > matMass[dm]) dm = m;
  S->friction = M[dm].friction; S->restitution = M[dm].restitution;
  int sc = 0; for (auto v : cell) sc += v; S->massCells = sc;
  return S;
}

// ---- model import
struct TriMesh { std::vector<float> pos; std::vector<uint32_t> idx; };
inline bool loadModel(const std::wstring& path, TriMesh& m, std::string& err) {
  std::ifstream f(path, std::ios::binary); if (!f) { err = "cannot open file"; return false; }
  std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::wstring low = path; for (auto& ch : low) ch = (wchar_t)towlower(ch);
  if (low.size() > 4 && low.substr(low.size() - 4) == L".stl") {
    if (data.size() >= 84) {
      uint32_t n; memcpy(&n, data.data() + 80, 4);
      if (data.size() == 84 + (size_t)n * 50 && n) {
        for (uint32_t i = 0; i < n; i++) for (int k = 0; k < 9; k++) { float v; memcpy(&v, data.data() + 84 + i * 50 + 12 + k * 4, 4); m.pos.push_back(v); }
        for (uint32_t i = 0; i < n * 3; i++) m.idx.push_back(i);
        return true;
      }
    }
    std::istringstream ss(data); std::string tok;
    while (ss >> tok) if (tok == "vertex") { float x, y, z; ss >> x >> y >> z; m.pos.push_back(x); m.pos.push_back(y); m.pos.push_back(z); m.idx.push_back((uint32_t)m.idx.size()); }
    if (m.idx.empty()) { err = "no triangles in STL"; return false; }
    return true;
  }
  std::istringstream ss(data); std::string line;
  while (std::getline(ss, line)) {
    if (line.size() > 2 && line[0] == 'v' && line[1] == ' ') { std::istringstream l(line.substr(2)); float x, y, z; l >> x >> y >> z; m.pos.push_back(x); m.pos.push_back(y); m.pos.push_back(z); }
    else if (line.size() > 2 && line[0] == 'f' && line[1] == ' ') {
      std::istringstream l(line.substr(2)); std::string t; std::vector<long> f; long nv = (long)m.pos.size() / 3;
      while (l >> t) { long i = std::stol(t.substr(0, t.find('/'))); f.push_back(i < 0 ? nv + i : i - 1); }
      for (size_t k = 1; k + 1 < f.size(); k++) { m.idx.push_back((uint32_t)f[0]); m.idx.push_back((uint32_t)f[k]); m.idx.push_back((uint32_t)f[k + 1]); }
    }
  }
  if (m.idx.empty()) { err = "no faces in OBJ"; return false; }
  return true;
}
// solid voxelization: surface sampling at <= 0.4 voxel, flood fill outside, rest = solid
inline void voxelizeMesh(const TriMesh& m, double sizeCm, std::vector<uint8_t>& v, int* n, int& solid) {
  double mn[3] = { 1e30, 1e30, 1e30 }, mx[3] = { -1e30, -1e30, -1e30 };
  for (size_t i = 0; i < m.pos.size(); i += 3) for (int a = 0; a < 3; a++) { mn[a] = std::min(mn[a], (double)m.pos[i + a]); mx[a] = std::max(mx[a], (double)m.pos[i + a]); }
  double ext = std::max({ mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2], 1e-9 }), s = std::min(sizeCm, 180.0) / ext; int pad = 1;
  for (int a = 0; a < 3; a++) n[a] = (int)std::ceil((mx[a] - mn[a]) * s) + 2 * pad + 1;
  v.assign((size_t)n[0] * n[1] * n[2], 0);
  auto put = [&](double x, double y, double z) { int X = (int)std::floor(x), Y = (int)std::floor(y), Z = (int)std::floor(z); if (X >= 0 && Y >= 0 && Z >= 0 && X < n[0] && Y < n[1] && Z < n[2]) v[X + (size_t)n[0] * (Y + (size_t)n[1] * Z)] = 1; };
  auto q = [&](uint32_t i) { return v3((m.pos[i * 3] - mn[0]) * s + pad, (m.pos[i * 3 + 1] - mn[1]) * s + pad, (m.pos[i * 3 + 2] - mn[2]) * s + pad); };
  for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    V3 A = q(m.idx[t]), B = q(m.idx[t + 1]), C = q(m.idx[t + 2]);
    double L = std::max({ len(B - A), len(C - A), len(C - B) }); int k = std::max(1, (int)std::ceil(L / 0.4));
    for (int i = 0; i <= k; i++) for (int j = 0; j <= k - i; j++) { double u = (double)i / k, w = (double)j / k, r = 1 - u - w; V3 P = A * r + B * u + C * w; put(P.x, P.y, P.z); }
  }
  std::vector<size_t> st;
  auto seed = [&](int x, int y, int z) { size_t i = x + (size_t)n[0] * (y + (size_t)n[1] * z); if (!v[i]) { v[i] = 2; st.push_back(i); } };
  for (int z = 0; z < n[2]; z++) for (int y = 0; y < n[1]; y++) { seed(0, y, z); seed(n[0] - 1, y, z); }
  for (int z = 0; z < n[2]; z++) for (int x = 0; x < n[0]; x++) { seed(x, 0, z); seed(x, n[1] - 1, z); }
  for (int y = 0; y < n[1]; y++) for (int x = 0; x < n[0]; x++) { seed(x, y, 0); seed(x, y, n[2] - 1); }
  while (!st.empty()) {
    size_t i = st.back(); st.pop_back(); int x = int(i % n[0]), y = int((i / n[0]) % n[1]), z = int(i / ((size_t)n[0] * n[1]));
    if (x > 0) seed(x - 1, y, z); if (x < n[0] - 1) seed(x + 1, y, z); if (y > 0) seed(x, y - 1, z); if (y < n[1] - 1) seed(x, y + 1, z); if (z > 0) seed(x, y, z - 1); if (z < n[2] - 1) seed(x, y, z + 1);
  }
  solid = 0; for (auto& c : v) { c = c == 2 ? 0 : 1; solid += c; }
}
