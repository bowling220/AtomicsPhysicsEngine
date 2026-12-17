// AtomicsVoxelEngine native — world features: prefab library (trees, buildings, boat), seeded placement
// (forests by biome, villages with flattened plots and paths, a boat moored off coastal villages) and
// per-column stamping. Every placement is a pure function of (seed, position), so streamed columns agree.
#pragma once
#include "worldgen.h"
#include "materials.h"
#include "jobs.h"
#include <fstream>
#include <string>
#include <map>
#include <unordered_map>
#include <memory>
#include <array>

namespace ft {
using namespace wg;

enum : uint8_t { M_THATCH = 28, M_THATCH_LIGHT = 44, M_THATCH_DARK = 45, M_THATCH_RIDGE = 46, M_GRAVEL_ = 34, M_FOREST = 43 };

// ------------------------------------------------------------------ prefab library
struct Atri {
  struct Mat { uint8_t id; int mw = 0, mh = 0; std::vector<uint8_t> mask; };
  std::vector<Mat> mats; std::vector<float> pos, uv; std::vector<uint8_t> mi;
};
inline uint8_t matByName(const std::string& n) { auto& M = MATS(); for (size_t i = 1; i < M.size(); i++) if (M[i].name == n) return (uint8_t)i; return 27; }
inline bool loadAtri(const std::wstring& path, Atri& a) {
  std::ifstream f(path.c_str(), std::ios::binary); if (!f) return false;
  std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (d.size() < 10 || d.compare(0, 4, "ATR1")) return false;
  size_t o = 4; auto u16 = [&]() { uint16_t v; memcpy(&v, d.data() + o, 2); o += 2; return v; }; auto u32 = [&]() { uint32_t v; memcpy(&v, d.data() + o, 4); o += 4; return v; };
  int nm = u16();
  for (int i = 0; i < nm; i++) {
    Atri::Mat m; int ln = (uint8_t)d[o++]; std::string name(d, o, ln); o += ln; m.id = matByName(name);
    m.mw = u16(); m.mh = u16(); m.mask.assign(d.data() + o, d.data() + o + (size_t)m.mw * m.mh); o += (size_t)m.mw * m.mh;
    a.mats.push_back(std::move(m));
  }
  uint32_t nt = u32();
  a.pos.resize((size_t)nt * 9); memcpy(a.pos.data(), d.data() + o, a.pos.size() * 4); o += a.pos.size() * 4;
  a.uv.resize((size_t)nt * 6); memcpy(a.uv.data(), d.data() + o, a.uv.size() * 4); o += a.uv.size() * 4;
  a.mi.assign(d.data() + o, d.data() + o + nt);
  return true;
}

struct Prefab {
  std::string name;
  std::unique_ptr<VoxelGrid> g;      // voxels at the world voxel size
  int nx = 0, ny = 0, nz = 0, ox = 0, oz = 0;   // grid size; voxel index of the local x/z origin (footprint centre)
  double sx = 0, sy = 0, sz = 0;     // size in metres
  std::vector<int16_t> lo, hi;       // per (x, z) column: occupied y range (lo > hi = empty), for fast stamping
  bool ok = false;
};

// thatch: straw bundles as streaks running down the roof, darker eaves, a ridge cap, a hanging fringe (dense buffer)
inline void dressThatch(std::vector<uint8_t>& D, const Prefab& P, uint32_t seed) {
  auto id = [&](int x, int y, int z) { return (size_t)x + P.nx * ((size_t)y + (size_t)P.ny * z); };
  auto at = [&](int x, int y, int z) -> uint8_t { return (x < 0 || y < 0 || z < 0 || x >= P.nx || y >= P.ny || z >= P.nz) ? 0 : D[id(x, y, z)]; };
  bool alongX = P.sx >= P.sz;   // roofs slope across the short side; the ridge runs along the long side
  int topY = 0;
  for (int y = P.ny - 1; y >= 0 && !topY; y--) for (int z = 0; z < P.nz && !topY; z++) for (int x = 0; x < P.nx; x++) if (at(x, y, z) == M_THATCH) { topY = y; break; }
  std::vector<std::array<int, 3>> fringe;
  for (int z = 0; z < P.nz; z++) for (int x = 0; x < P.nx; x++) {
    int along = alongX ? x : z;
    double stripe = std::floor(along * VS / 0.07);                // ~7 cm straw bundles
    double bundle = rnd01(hash3((int)stripe, 17, seed)) + simplex(along * VS * 0.9, 3.7, seed) * 0.35;
    int lowest = -1;
    for (int y = 0; y < P.ny; y++) {
      if (D[id(x, y, z)] != M_THATCH) continue;
      if (lowest < 0) lowest = y;
      bool airAbove = !at(x, y + 1, z), airBelow = !at(x, y - 1, z);
      double v = bundle + rnd01(hash3(x * 31 + y, z * 17 - y, seed + 5)) * 0.25 + (y - lowest) * VS * 0.08;
      uint8_t m = v > 0.95 ? M_THATCH_LIGHT : v < 0.35 ? M_THATCH_DARK : M_THATCH;
      if (y >= topY - std::max(1, (int)std::lround(0.06 / VS)) && airAbove) m = M_THATCH_RIDGE;
      if (airBelow && y == lowest) {
        m = M_THATCH_DARK;
        int hang = (int)(rnd01(hash3(x, z, seed + 9)) * 3.0 * std::max(1.0, 0.04 / VS));
        for (int k = 1; k <= hang; k++) fringe.push_back({ x, y - k, z });
      }
      D[id(x, y, z)] = m;
    }
  }
  for (auto& f : fringe) if (f[1] >= 0 && !D[id(f[0], f[1], f[2])]) D[id(f[0], f[1], f[2])] = M_THATCH_DARK;
}

inline void voxelizePrefab(const Atri& a, double scale, Prefab& P, uint32_t seed, bool thatch, bool fillSolid = false) {
  const bool thick = thatch || fillSolid;   // buildings and trunks: 2-voxel-thick surfaces
  double mn[3] = { 1e30, 1e30, 1e30 }, mx[3] = { -1e30, -1e30, -1e30 };
  for (size_t i = 0; i < a.pos.size(); i += 3) for (int k = 0; k < 3; k++) { mn[k] = std::min(mn[k], (double)a.pos[i + k] * scale); mx[k] = std::max(mx[k], (double)a.pos[i + k] * scale); }
  P.sx = mx[0] - mn[0]; P.sy = mx[1] - mn[1]; P.sz = mx[2] - mn[2];
  P.ox = (int)std::ceil(-mn[0] / VS) + 1; P.oz = (int)std::ceil(-mn[2] / VS) + 1;
  P.nx = (int)std::ceil(mx[0] / VS) + P.ox + 2; P.nz = (int)std::ceil(mx[2] / VS) + P.oz + 2; P.ny = (int)std::ceil(mx[1] / VS) + 2;
  size_t N = (size_t)P.nx * P.ny * P.nz;
  if (N > (size_t)1 << 30) return;   // too fine for this prefab (> 1 G voxels): skip it
  std::vector<uint8_t> D(N, 0);
  auto id = [&](int x, int y, int z) { return (size_t)x + P.nx * ((size_t)y + (size_t)P.ny * z); };
  size_t nt = a.mi.size();
  // foliage is gathered on a ~22 cm grid and filled as canopy blobs: voxelizing leaf cards one by one gives
  // clouds of tiny clumps (huge meshes, reads as noise); blobs read as tree crowns and mesh compactly
  const int c = std::max(1, (int)std::lround(0.22 / VS)), cnx = P.nx / c + 1, cny = P.ny / c + 1, cnz = P.nz / c + 1;
  std::vector<uint16_t> leafCount((size_t)cnx * cny * cnz, 0); std::vector<uint8_t> leafMat((size_t)cnx * cny * cnz, 0);
  for (size_t t = 0; t < nt; t++) {
    const float* p = &a.pos[t * 9]; const float* uv = &a.uv[t * 6]; const Atri::Mat& M = a.mats[a.mi[t]];
    double A[3], B[3], C[3];
    for (int k = 0; k < 3; k++) { A[k] = p[k] * scale / VS; B[k] = p[3 + k] * scale / VS; C[k] = p[6 + k] * scale / VS; }
    A[0] += P.ox; B[0] += P.ox; C[0] += P.ox; A[2] += P.oz; B[2] += P.oz; C[2] += P.oz;
    double L = std::max({ std::hypot(B[0] - A[0], B[1] - A[1], B[2] - A[2]), std::hypot(C[0] - A[0], C[1] - A[1], C[2] - A[2]), std::hypot(C[0] - B[0], C[1] - B[1], C[2] - B[2]) });
    int n = std::max(1, (int)std::ceil(L / 0.45));
    bool leaf = M.mw || (M.id >= 49 && M.id <= 52);
    for (int i = 0; i <= n; i++) for (int j = 0; j <= n - i; j++) {
      double u = (double)i / n, w = (double)j / n, r = 1 - u - w;
      if (M.mw) {   // alpha-masked leaf cards: keep only the opaque texels
        double tu = uv[0] * r + uv[2] * u + uv[4] * w, tv = uv[1] * r + uv[3] * u + uv[5] * w;
        int mx2 = (int)std::floor((tu - std::floor(tu)) * M.mw), my2 = (int)std::floor((tv - std::floor(tv)) * M.mh);
        if (!M.mask[(size_t)std::clamp(my2, 0, M.mh - 1) * M.mw + std::clamp(mx2, 0, M.mw - 1)]) continue;
      }
      int X = (int)std::floor(A[0] * r + B[0] * u + C[0] * w), Y = (int)std::floor(A[1] * r + B[1] * u + C[1] * w), Z = (int)std::floor(A[2] * r + B[2] * u + C[2] * w);
      if (X < 0 || Y < 0 || Z < 0 || X >= P.nx || Y >= P.ny || Z >= P.nz) continue;
      if (leaf) { size_t ci = (size_t)(X / c) + cnx * ((size_t)(Y / c) + (size_t)cny * (Z / c)); if (leafCount[ci] < 65535) leafCount[ci]++; leafMat[ci] = M.id; }
      else if (!thick) D[id(X, Y, Z)] = M.id;
      else {   // buildings: thin wall panels and cloth become 2 voxels thick, or the mesher's smoothing erases them
        for (int q = 0; q < 8; q++) { int x2 = X + (q & 1), y2 = Y + ((q >> 1) & 1), z2 = Z + ((q >> 2) & 1); if (x2 < P.nx && y2 < P.ny && z2 < P.nz) D[id(x2, y2, z2)] = M.id; }
      }
    }
  }
  if (fillSolid) {
    // closed models (trunks, rocks): flood the outside, everything not reached is solid (nearest surface material on the row)
    std::vector<uint8_t> out(N, 0); std::vector<size_t> st;
    auto seedv = [&](int x, int y, int z) { size_t i = id(x, y, z); if (!out[i] && !D[i]) { out[i] = 1; st.push_back(i); } };
    for (int z = 0; z < P.nz; z++) for (int y = 0; y < P.ny; y++) { seedv(0, y, z); seedv(P.nx - 1, y, z); }
    for (int z = 0; z < P.nz; z++) for (int x = 0; x < P.nx; x++) { seedv(x, 0, z); seedv(x, P.ny - 1, z); }
    for (int y = 0; y < P.ny; y++) for (int x = 0; x < P.nx; x++) { seedv(x, y, 0); seedv(x, y, P.nz - 1); }
    while (!st.empty()) {
      size_t i = st.back(); st.pop_back(); int x = int(i % P.nx), y = int((i / P.nx) % P.ny), z = int(i / ((size_t)P.nx * P.ny));
      if (x > 0) seedv(x - 1, y, z); if (x < P.nx - 1) seedv(x + 1, y, z); if (y > 0) seedv(x, y - 1, z); if (y < P.ny - 1) seedv(x, y + 1, z); if (z > 0) seedv(x, y, z - 1); if (z < P.nz - 1) seedv(x, y, z + 1);
    }
    for (int z = 0; z < P.nz; z++) for (int y = 0; y < P.ny; y++) {
      uint8_t last = 0;
      for (int x = 0; x < P.nx; x++) { size_t i = id(x, y, z); if (D[i]) last = D[i]; else if (!out[i] && last) D[i] = last; }
    }
  }
  {   // canopy: union of rounded balls, one per dense foliage cell (radius 0.75-1.05 cells), so crowns are lumpy but coherent
    const int need = std::max(3, (int)(1.2 * c * c));
    auto cidx = [&](int i, int j, int k) { return (size_t)i + cnx * ((size_t)j + (size_t)cny * k); };
    for (int k = 0; k < cnz; k++) for (int j = 0; j < cny; j++) for (int i = 0; i < cnx; i++) {
      if (leafCount[cidx(i, j, k)] < need) continue;
      uint8_t m = leafMat[cidx(i, j, k)];
      double r = c * (0.75 + 0.30 * rnd01(hash3(i * 7 + j, k, seed + 11))), r2 = r * r;
      double cxv = (i + 0.5) * c, cyv = (j + 0.5) * c, czv = (k + 0.5) * c;
      int x0 = std::max(0, (int)(cxv - r)), x1 = std::min(P.nx - 1, (int)(cxv + r)), y0 = std::max(0, (int)(cyv - r)), y1 = std::min(P.ny - 1, (int)(cyv + r)), z0 = std::max(0, (int)(czv - r)), z1 = std::min(P.nz - 1, (int)(czv + r));
      for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        double dx = x + 0.5 - cxv, dy = y + 0.5 - cyv, dz = z + 0.5 - czv;
        size_t q = id(x, y, z);
        if (dx * dx + dy * dy + dz * dz > r2 || D[q]) continue;
        uint8_t mm = m; uint32_t hh = hash3(x / 2, z / 2 + y / 2 * 131, seed + 3);   // 2-voxel speckle of a second shade
        if (m == 49 && (hh & 7) == 0) mm = 50; else if (m == 50 && (hh & 7) == 0) mm = 49;
        D[q] = mm;
      }
    }
  }
  if (thatch) dressThatch(D, P, seed);
  P.lo.assign((size_t)P.nx * P.nz, INT16_MAX); P.hi.assign((size_t)P.nx * P.nz, -1);
  for (int z = 0; z < P.nz; z++) for (int y = 0; y < P.ny; y++) for (int x = 0; x < P.nx; x++) if (D[id(x, y, z)]) {
    size_t i = (size_t)z * P.nx + x; if (P.lo[i] == INT16_MAX) P.lo[i] = (int16_t)y; P.hi[i] = (int16_t)y;
  }
  P.g = std::make_unique<VoxelGrid>((P.nx + 31) / 32, (P.ny + 31) / 32, (P.nz + 31) / 32, false);
  P.g->loadDense(D.data(), P.nx, P.ny, P.nz); P.g->dirty.clear();
  P.ok = true;
}

enum Kind { K_TREE, K_BUSH, K_ROCK, K_HOUSE };
struct LibEntry { std::string name; Kind kind; double scale; Prefab pf; };
struct Library {
  std::vector<LibEntry> e; double vs = 0; uint32_t seed = 0; bool loaded = false;
  std::vector<int> trees, bushes, rocks; int longhouse = -1, barn = -1, stall = -1, well = -1, boat = -1;
  int find(const std::string& n) const { for (size_t i = 0; i < e.size(); i++) if (e[i].name == n && e[i].pf.ok) return (int)i; return -1; }
};
inline Library& lib() { static Library L; return L; }

// voxelize every prefab at the current VS on all threads
inline void buildLibrary(const std::wstring& dir, uint32_t seed) {
  Library& L = lib(); if (L.loaded && L.vs == VS) return;   // prefabs depend only on the voxel size: reuse them
  L = Library(); L.vs = VS; L.seed = seed = 20261208u;
  struct Src { const char* name; Kind k; double scale; };
  std::vector<Src> list = { { "longhouse", K_HOUSE, 1.0 }, { "barn", K_HOUSE, 1.0 }, { "stall", K_HOUSE, 1.0 }, { "well", K_HOUSE, 1.0 }, { "boat", K_HOUSE, 1.0 } };
  const char* sp[] = { "dogwood", "hawthorn", "hemlock", "holly", "linden", "pine", "redbud", "redmaple", "riverbirch", "silverbell", "yellowwood" };
  static std::vector<std::string> names; names.clear();
  for (auto s : sp) for (const char* v : { "a", "b" }) names.push_back(std::string("tree_") + s + "_" + v);
  for (auto& n : names) list.push_back({ n.c_str(), K_TREE, 1.75 });
  for (const char* n : { "bush_a", "bush_b", "bush_c" }) list.push_back({ n, K_BUSH, 1.3 });
  for (const char* n : { "rock_large", "rock_medium", "rock_round" }) list.push_back({ n, K_ROCK, 1.6 });
  L.e.resize(list.size());
  jobs().parallel_for((int)list.size(), [&](int i, int) {
    LibEntry& E = L.e[i]; E.name = list[i].name; E.kind = list[i].k; E.scale = list[i].scale;
    Atri a; std::string n = E.name;
    if (!loadAtri(dir + L"\\" + std::wstring(n.begin(), n.end()) + L".atri", a)) return;
    voxelizePrefab(a, E.scale, E.pf, seed + i * 977u, E.kind == K_HOUSE, E.kind == K_TREE || E.kind == K_ROCK);
  });
  for (size_t i = 0; i < L.e.size(); i++) {
    if (!L.e[i].pf.ok) continue;
    if (L.e[i].kind == K_TREE) L.trees.push_back((int)i); else if (L.e[i].kind == K_BUSH) L.bushes.push_back((int)i); else if (L.e[i].kind == K_ROCK) L.rocks.push_back((int)i);
  }
  L.longhouse = L.find("longhouse"); L.barn = L.find("barn"); L.stall = L.find("stall"); L.well = L.find("well"); L.boat = L.find("boat");
  L.loaded = true;
}

// ------------------------------------------------------------------ villages
constexpr bool kVillages = false;
constexpr double VCELL = 230.0;      // one village candidate per cell
struct Plot { int pre; double x, z, rad, level; int rot; };
struct Path { double x0, z0, x1, z1; };
struct Village { bool ok = false; double cx = 0, cz = 0, level = 0; std::vector<Plot> plots; std::vector<Path> paths; bool hasBoat = false; Plot boat{}; };

inline const Village& villageAt(const Params& P, int ci, int cj) {
  struct Key { int i, j; uint32_t seed; double vs; };
  thread_local std::unordered_map<uint64_t, Village> cache;
  thread_local uint32_t cSeed = 0; thread_local double cVS = 0;
  if (cSeed != P.seed || cVS != VS) { cache.clear(); cSeed = P.seed; cVS = VS; }
  uint64_t key = ((uint64_t)(uint32_t)ci << 32) | (uint32_t)cj;
  auto it = cache.find(key); if (it != cache.end()) return it->second;
  Village& V = cache[key];
  if (!kVillages) return V;   // villages are off: no houses, paths, plots, plaza or boat; untouched terrain
  Library& L = lib(); if (!L.loaded || L.longhouse < 0) return V;
  uint32_t h = hash3(ci, cj, P.seed + 4242);
  if (rnd01(h) > 0.62) return V;
  V.cx = (ci + 0.2 + 0.6 * rnd01(hash32(h + 1))) * VCELL; V.cz = (cj + 0.2 + 0.6 * rnd01(hash32(h + 2))) * VCELL;
  double h0 = sample(P, V.cx, V.cz).h;
  if (h0 < P.seaY + 1.4 * P.amp + 0.4 || h0 > P.seaY + 14 * P.amp) return V;
  double rough = 0; for (int k = 0; k < 8; k++) { double a = k * 0.785; rough = std::max(rough, std::fabs(sample(P, V.cx + std::cos(a) * 18, V.cz + std::sin(a) * 18).h - h0)); }
  if (rough > 3.5 * P.amp + 0.5) return V;
  V.ok = true; V.level = std::round(h0 / VS) * VS;
  // plaza with a well, then houses on a ring facing the plaza, two stalls by the well
  auto addPlot = [&](int pre, double x, double z, int rot) {
    const Prefab& pf = L.e[pre].pf; double rad = 0.5 * std::max(pf.sx, pf.sz) + 0.9;
    double lv = std::round(sample(P, x, z).h / VS) * VS;
    lv = std::clamp(lv, V.level - 2.5 * P.amp, V.level + 2.5 * P.amp);
    if (lv < P.seaY + 0.6) return false;
    for (auto& q : V.plots) if (std::hypot(q.x - x, q.z - z) < q.rad + rad + 1.0) return false;
    V.plots.push_back({ pre, x, z, rad, lv, rot }); return true;
  };
  if (L.well >= 0) addPlot(L.well, V.cx, V.cz, 0);
  int n = 3 + (int)(rnd01(hash32(h + 3)) * 5);
  double a0 = rnd01(hash32(h + 4)) * 6.283;
  for (int k = 0; k < n; k++) {
    double a = a0 + k * 6.283 / n + (rnd01(hash32(h + 10 + k)) - 0.5) * 0.4, r = 15 + rnd01(hash32(h + 20 + k)) * 9;
    int pre = (k == 1 && L.barn >= 0) ? L.barn : L.longhouse;
    double x = V.cx + std::cos(a) * r, z = V.cz + std::sin(a) * r;
    // long side faces the plaza: rotate so the local z axis points at the centre (multiples of 90 degrees)
    double face = std::atan2(V.cx - x, V.cz - z); int rot = ((int)std::lround(face / 1.5707963) % 4 + 4) % 4;
    if (addPlot(pre, x, z, rot)) V.paths.push_back({ V.cx, V.cz, x, z });
  }
  if (L.stall >= 0) { addPlot(L.stall, V.cx + 4.2, V.cz + 1.0, 1); addPlot(L.stall, V.cx - 4.0, V.cz - 1.5, 3); }
  // boat: march out from the centre to the first water deep enough, moor it parallel to the shore
  if (L.boat >= 0) for (int k = 0; k < 24 && !V.hasBoat; k++) {
    double a = k * 6.283 / 24 + rnd01(hash32(h + 99)) * 0.26;
    for (double r = 20; r < 140; r += 2) {
      double x = V.cx + std::cos(a) * r, z = V.cz + std::sin(a) * r;
      if (sample(P, x, z).h < P.seaY - 1.4) {
        x += std::cos(a) * 6; z += std::sin(a) * 6;
        int rot = ((int)std::lround((a + 1.5707963) / 1.5707963) % 4 + 4) % 4;
        V.boat = { L.boat, x, z, 0, P.seaY - 1.25, rot }; V.hasBoat = true;
        V.paths.push_back({ V.cx, V.cz, V.cx + std::cos(a) * (r - 2), V.cz + std::sin(a) * (r - 2) });
        break;
      }
    }
  }
  return V;
}
inline double segDist(double px, double pz, const Path& p) {
  double dx = p.x1 - p.x0, dz = p.z1 - p.z0, l2 = dx * dx + dz * dz, t = l2 > 0 ? ((px - p.x0) * dx + (pz - p.z0) * dz) / l2 : 0;
  t = std::clamp(t, 0.0, 1.0); return std::hypot(p.x0 + dx * t - px, p.z0 + dz * t - pz);
}

inline bool nearestVillage(const Params& P, double x, double z, Village& out) {
  int ci = (int)std::floor(x / VCELL), cj = (int)std::floor(z / VCELL); double best = 1e30;
  for (int r = 0; r <= 4; r++) for (int j = cj - r; j <= cj + r; j++) for (int i = ci - r; i <= ci + r; i++) {
    const Village& V = villageAt(P, i, j); if (!V.ok) continue; double d = std::hypot(V.cx - x, V.cz - z); if (d < best) { best = d; out = V; }
  }
  return best < 1e30;
}
// terrain sample with villages applied: flattened plots, a flat plaza, gravel paths
struct SampleV : Sample { uint8_t surf = 0; };   // surf: 1 = gravel path / plaza
inline SampleV sampleV(const Params& P, double x, double z) {
  SampleV s; static_cast<Sample&>(s) = sample(P, x, z);
  int ci = (int)std::floor(x / VCELL), cj = (int)std::floor(z / VCELL);
  for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
    const Village& V = villageAt(P, ci + di, cj + dj); if (!V.ok) continue;
    double dv = std::hypot(x - V.cx, z - V.cz); if (dv > 60) continue;
    // plaza
    if (dv < 13) { double t = smooth(8, 13, dv); s.h = V.level * (1 - t) + s.h * t; if (dv < 7.5) s.surf = 1; }
    for (auto& p : V.plots) {
      double d = std::hypot(x - p.x, z - p.z), ramp = 4.0;
      if (d < p.rad + ramp) { double t = smooth(p.rad, p.rad + ramp, d); s.h = p.level * (1 - t) + s.h * t; }
    }
    for (auto& pa : V.paths) if (segDist(x, z, pa) < 0.9 && s.h > P.seaY + 0.2) s.surf = 1;
  }
  return s;
}
inline double heightAt(const Params& P, double x, double z) { return sampleV(P, x, z).h + groundedit::edits().at(x, z); }

// ------------------------------------------------------------------ instances overlapping a column
struct Inst { int pre; int rot; int cx, cz, y0; };   // centre voxel (x, z), base voxel y, rotation (x90 deg)
inline void instBounds(const Prefab& pf, const Inst& I, int& x0, int& z0, int& x1, int& z1) {
  // local x range [-ox, nx-ox), z range [-oz, nz-oz); rotate the box
  int lx0 = -pf.ox, lx1 = pf.nx - pf.ox - 1, lz0 = -pf.oz, lz1 = pf.nz - pf.oz - 1;
  int ax[4] = { lx0, lx1, lx0, lx1 }, az[4] = { lz0, lz0, lz1, lz1 };
  x0 = z0 = INT_MAX; x1 = z1 = INT_MIN;
  for (int k = 0; k < 4; k++) {
    int wx, wz; switch (I.rot) { case 0: wx = ax[k]; wz = az[k]; break; case 1: wx = -az[k]; wz = ax[k]; break; case 2: wx = -ax[k]; wz = -az[k]; break; default: wx = az[k]; wz = -ax[k]; }
    x0 = std::min(x0, I.cx + wx); x1 = std::max(x1, I.cx + wx); z0 = std::min(z0, I.cz + wz); z1 = std::max(z1, I.cz + wz);
  }
}
constexpr double TCELL = 3.2;   // tree candidate cell (m)
static const char* const MIXED_SPECIES[6] = { "dogwood", "hawthorn", "holly", "silverbell", "yellowwood", "linden" };
inline void gatherInstances(const Params& P, int cx, int cz, std::vector<Inst>& out) {
  out.clear(); Library& L = lib(); if (!L.loaded) return;
  double x0 = cx * CS * VS, z0 = cz * CS * VS, x1 = x0 + CS * VS, z1 = z0 + CS * VS, R = 6.5;
  // villages first (their footprint also clears trees)
  std::vector<const Village*> vs;
  for (int j = (int)std::floor((z0 - 80) / VCELL); j <= (int)std::floor((z1 + 80) / VCELL); j++)
    for (int i = (int)std::floor((x0 - 80) / VCELL); i <= (int)std::floor((x1 + 80) / VCELL); i++) { const Village& V = villageAt(P, i, j); if (V.ok) vs.push_back(&V); }
  auto inVillage = [&](double x, double z) { for (auto* V : vs) if (std::hypot(x - V->cx, z - V->cz) < 34) return true; return false; };
  // trees, bushes, rocks: one candidate per cell, density by biome
  for (int j = (int)std::floor((z0 - R) / TCELL); j <= (int)std::floor((z1 + R) / TCELL); j++)
    for (int i = (int)std::floor((x0 - R) / TCELL); i <= (int)std::floor((x1 + R) / TCELL); i++) {
      uint32_t h = hash3(i, j, P.seed + 777);
      double x = (i + 0.15 + 0.7 * rnd01(h)) * TCELL, z = (j + 0.15 + 0.7 * rnd01(hash32(h + 1))) * TCELL;
      Sample s = sample(P, x, z);
      double above = s.h - P.seaY; if (above < 0.8 * P.amp + 0.3) continue;
      double forest = smooth(-0.05, 0.35, s.moist + simplex(x / 90.0, z / 90.0, P.seed + 31) * 0.25);
      double pTree = (0.015 + 0.21 * forest) * P.trees, pBush = (0.035 + 0.07 * forest) * std::min(1.0, P.trees * 2), pRock = 0.012 + 0.06 * s.mount;
      if (s.temp < -0.5 && above > 16 * P.amp) pTree *= 0.2;
      if (s.mount > 0.4 && above > 24 * P.amp) pTree *= 0.3;
      double r = rnd01(hash32(h + 2));
      int pre = -1;
      if (r < pTree && !L.trees.empty()) {
        // species by climate: needles cold / high, birch & linden moist, maples & redbud warm, rest mixed
        double t = s.temp, m = s.moist; int k = (int)(rnd01(hash32(h + 3)) * 2);
        const char* spn = t < -0.25 ? (rnd01(hash32(h + 4)) < 0.6 ? "pine" : "hemlock") : m > 0.2 ? (rnd01(hash32(h + 4)) < 0.5 ? "riverbirch" : "linden")
          : t > 0.25 ? (rnd01(hash32(h + 4)) < 0.4 ? "redmaple" : rnd01(hash32(h + 4)) < 0.7 ? "redbud" : "yellowwood")
          : MIXED_SPECIES[(int)(rnd01(hash32(h + 5)) * 6)];
        pre = L.find(std::string("tree_") + spn + (k ? "_b" : "_a"));
      } else if (r < pTree + pBush && !L.bushes.empty()) pre = L.bushes[(int)(rnd01(hash32(h + 6)) * L.bushes.size())];
      else if (r < pTree + pBush + pRock && !L.rocks.empty()) pre = L.rocks[(int)(rnd01(hash32(h + 7)) * L.rocks.size())];
      if (pre < 0 || inVillage(x, z)) continue;
      double g = sampleV(P, x, z).h; if (sampleV(P, x, z).surf) continue;
      Inst I{ pre, (int)(hash32(h + 8) & 3), (int)std::floor(x / VS), (int)std::floor(z / VS), (int)std::floor((g - (L.e[pre].kind == K_ROCK ? 0.15 : 0.25)) / VS) };
      int bx0, bz0, bx1, bz1; instBounds(L.e[pre].pf, I, bx0, bz0, bx1, bz1);
      if (bx1 < cx * CS || bx0 >= (cx + 1) * CS || bz1 < cz * CS || bz0 >= (cz + 1) * CS) continue;
      out.push_back(I);
    }
  for (auto* V : vs) {
    auto push = [&](const Plot& p, double sink) {
      Inst I{ p.pre, p.rot, (int)std::floor(p.x / VS), (int)std::floor(p.z / VS), (int)std::floor((p.level - sink) / VS) };
      int bx0, bz0, bx1, bz1; instBounds(L.e[p.pre].pf, I, bx0, bz0, bx1, bz1);
      if (bx1 < cx * CS || bx0 >= (cx + 1) * CS || bz1 < cz * CS || bz0 >= (cz + 1) * CS) return;
      out.push_back(I);
    };
    for (auto& p : V->plots) push(p, 0.06);
    if (V->hasBoat) push(V->boat, 0.0);
  }
}

// ------------------------------------------------------------------ column generation (terrain + features)
inline void generateColumn(const Params& P, int ncy, int cx, int cz, std::vector<ChunkBuild>& out) {
  out.clear(); out.resize(ncy);
  const int B = CS + 2;
  thread_local std::vector<SampleV> S, Cg; thread_local std::vector<int> H; thread_local std::vector<double> slope;
  thread_local std::vector<std::vector<uint8_t>> buf; thread_local std::vector<Inst> inst;
  S.resize(B * B); H.resize(B * B); slope.resize(CS * CS);
  int bx = cx * CS, bz = cz * CS;
  const int st = std::clamp((int)std::lround(0.16 / VS), 1, 16);
  int gx0 = floorDiv(bx - 1, st), gz0 = floorDiv(bz - 1, st), gx1 = floorDiv(bx + CS, st) + 1, gz1 = floorDiv(bz + CS, st) + 1;
  int GW = gx1 - gx0 + 1, GH = gz1 - gz0 + 1;
  Cg.resize((size_t)GW * GH);
  for (int k = 0; k < GH; k++) for (int i = 0; i < GW; i++) Cg[(size_t)k * GW + i] = sampleV(P, (gx0 + i) * st * VS, (gz0 + k) * st * VS);
  for (int k = 0; k < B; k++) for (int i = 0; i < B; i++) {
    int vx = bx + i - 1, vz = bz + k - 1;
    double fx = (vx + 0.5) / st - gx0, fz = (vz + 0.5) / st - gz0;
    int ix = std::min(GW - 2, std::max(0, (int)std::floor(fx))), iz = std::min(GH - 2, std::max(0, (int)std::floor(fz)));
    double u = fx - ix, w = fz - iz;
    const SampleV &a = Cg[(size_t)iz * GW + ix], &b = Cg[(size_t)iz * GW + ix + 1], &c = Cg[(size_t)(iz + 1) * GW + ix], &d = Cg[(size_t)(iz + 1) * GW + ix + 1];
    auto L = [&](double Sample::*f) { return (a.*f * (1 - u) + b.*f * u) * (1 - w) + (c.*f * (1 - u) + d.*f * u) * w; };
    SampleV& o = S[k * B + i]; o.h = L(&Sample::h); o.cont = L(&Sample::cont); o.mount = L(&Sample::mount); o.moist = L(&Sample::moist); o.temp = L(&Sample::temp);
    o.surf = (u < 0.5 ? (w < 0.5 ? a.surf : c.surf) : (w < 0.5 ? b.surf : d.surf));
    H[k * B + i] = (int)std::floor(o.h / VS);
  }
  int minTop = INT_MAX, maxTop = INT_MIN;
  for (int k = 0; k < CS; k++) for (int i = 0; i < CS; i++) {
    int c = (k + 1) * B + (i + 1);
    double gx = (S[c + 1].h - S[c - 1].h) / (2 * VS), gz = (S[c + B].h - S[c - B].h) / (2 * VS);
    slope[k * CS + i] = std::sqrt(gx * gx + gz * gz);
    minTop = std::min(minTop, H[c]); maxTop = std::max(maxTop, H[c]);
  }
  int stoneBelow = minTop - (int)std::ceil(2.0 / VS) - 1;
  // features touching this column, and the vertical range they need
  gatherInstances(P, cx, cz, inst);
  Library& Lb = lib();
  int featTop = INT_MIN, featBot = INT_MAX;
  for (auto& I : inst) { featTop = std::max(featTop, I.y0 + Lb.e[I.pre].pf.ny); featBot = std::min(featBot, I.y0); }
  buf.resize(ncy);
  std::vector<char> used(ncy, 0);
  for (int cy = 0; cy < ncy; cy++) {
    int y0 = cy * CS, y1 = y0 + CS;
    bool terrain = y0 <= maxTop && y1 > stoneBelow, feat = !inst.empty() && y0 < featTop && y1 > featBot && y1 > stoneBelow;
    if (y1 <= stoneBelow) { out[cy].state = SOLID; out[cy].solidMat = M_STONE; continue; }
    if (!terrain && !feat) { out[cy].state = EMPTY; continue; }
    used[cy] = 1; buf[cy].assign(CS3, 0);
  }
  // terrain
  for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
    int c = (lz + 1) * B + (lx + 1), top = H[c];
    double x = (bx + lx + 0.5) * VS, z = (bz + lz + 0.5) * VS;
    for (int cy = std::max(0, stoneBelow / CS); cy < ncy && cy * CS <= top; cy++) {
      if (!used[cy]) continue;
      int y0 = cy * CS, yEnd = std::min(y0 + CS - 1, top);
      uint8_t* M = buf[cy].data();
      for (int y = y0; y <= yEnd; y++) {
        int d = top - y;
        uint8_t m = y < stoneBelow ? M_STONE : (S[c].surf && d < std::max(1, (int)std::lround(0.08 / VS))) ? M_GRAVEL_ : surfaceMat(P, S[c], slope[lz * CS + lx], d, x, z, bx + lx, bz + lz, y);
        M[((y - y0) << 5 | lz << 10) | lx] = m;
      }
    }
  }
  // features (prefab voxels, rotated by multiples of 90 degrees)
  for (auto& I : inst) {
    const Prefab& pf = Lb.e[I.pre].pf; int x0, z0, x1, z1; instBounds(pf, I, x0, z0, x1, z1);
    x0 = std::max(x0, bx); z0 = std::max(z0, bz); x1 = std::min(x1, bx + CS - 1); z1 = std::min(z1, bz + CS - 1);
    for (int wz = z0; wz <= z1; wz++) for (int wx = x0; wx <= x1; wx++) {
      int dx = wx - I.cx, dz = wz - I.cz, lx, lz;
      switch (I.rot) { case 0: lx = dx; lz = dz; break; case 1: lx = dz; lz = -dx; break; case 2: lx = -dx; lz = -dz; break; default: lx = -dz; lz = dx; }
      int px = lx + pf.ox, pz = lz + pf.oz; if (px < 0 || pz < 0 || px >= pf.nx || pz >= pf.nz) continue;
      size_t col = (size_t)pz * pf.nx + px;
      for (int py = pf.lo[col]; py <= pf.hi[col]; py++) {
        if (!pf.g->isOcc(px, py, pz)) continue;
        int wy = I.y0 + py, cy = wy >> 5; if (cy < 0 || cy >= ncy || !used[cy]) continue;
        buf[cy][((wy & 31) << 5 | (wz - bz) << 10) | (wx - bx)] = pf.g->getMat(px, py, pz);
      }
    }
  }
  for (int cy = 0; cy < ncy; cy++) {
    if (!used[cy]) continue;
    auto k = std::make_unique<Chunk>(); k->occ.assign(1024, 0);
    const uint8_t* M = buf[cy].data();
    for (int i = 0; i < CS3; i++) if (M[i]) k->occ[i >> 5] |= 1u << (i & 31);
    encodeChunk(*k, M, out[cy].state, out[cy].solidMat);
    if (out[cy].state == MIXED) out[cy].chunk = std::move(k);
  }
}

}  // namespace ft
