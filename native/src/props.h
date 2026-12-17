// AtomicsVoxelEngine native — the room's prop catalogue: one atlas file (assets/props/props.atri, modelled in
// Blender by tools/props_blender.py) holds every prop's triangles; a "PIDX" trailer gives each prop's range.
// A prop renders from its triangles (smooth shaded, not voxelly) and simulates as a normal particle body:
// the triangles are solid-voxelized with per-triangle materials at the world voxel size and fed to buildBody.
#pragma once
#include "features.h"
#include "bodies.h"
#include "surfacenets.h"
#include <unordered_map>

namespace props {
using ft::Atri; using ft::loadAtri;
enum { EXPLOSIVE = 1, THIN = 2 };
struct Entry { std::string name, cat; uint32_t first = 0, count = 0; int flags = 0; };
struct Catalogue { Atri a; std::vector<Entry> e; std::vector<std::string> cats; std::vector<uint8_t> triMat; bool ok = false; };
inline Catalogue& cat() { static Catalogue c; return c; }

inline bool load(const std::wstring& path) {
  Catalogue& C = cat(); C = Catalogue();
  if (!loadAtri(path, C.a)) return false;
  std::ifstream f(path.c_str(), std::ios::binary); std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  size_t o = d.rfind("PIDX"); if (o == std::string::npos) return false; o += 4;
  auto u8 = [&]() { return (uint8_t)d[o++]; }; auto u16 = [&]() { uint16_t v; memcpy(&v, d.data() + o, 2); o += 2; return v; }; auto u32 = [&]() { uint32_t v; memcpy(&v, d.data() + o, 4); o += 4; return v; };
  int n = u16();
  for (int i = 0; i < n; i++) {
    Entry e; int l = u8(); e.name.assign(d, o, l); o += l; l = u8(); e.cat.assign(d, o, l); o += l; e.first = u32(); e.count = u32(); e.flags = u8();
    if (std::find(C.cats.begin(), C.cats.end(), e.cat) == C.cats.end()) C.cats.push_back(e.cat);
    C.e.push_back(e);
  }
  C.triMat.resize(C.a.mi.size()); for (size_t t = 0; t < C.a.mi.size(); t++) C.triMat[t] = C.a.mats[C.a.mi[t]].id;
  C.ok = !C.e.empty(); return C.ok;
}
// add (or replace) a catalogue entry from triangles built by the modeller; the old triangles of a replaced entry stay
// in the arrays unused until the next full load. Returns the entry index.
inline int addTris(const std::string& name, const std::string& catName, int flags, const std::vector<float>& pos, const std::vector<uint8_t>& mat) {
  Catalogue& C = cat();
  uint32_t first = (uint32_t)C.a.mi.size(), n = (uint32_t)mat.size();
  C.a.pos.insert(C.a.pos.end(), pos.begin(), pos.end()); C.a.uv.resize(C.a.uv.size() + (size_t)n * 6, 0.f);
  for (uint8_t id : mat) {
    int mi = -1; for (size_t k = 0; k < C.a.mats.size(); k++) if (C.a.mats[k].id == id && C.a.mats[k].mask.empty()) { mi = (int)k; break; }
    if (mi < 0) { Atri::Mat M; M.id = id; C.a.mats.push_back(M); mi = (int)C.a.mats.size() - 1; }
    C.a.mi.push_back((uint8_t)mi); C.triMat.push_back(id);
  }
  int idx = -1; for (size_t i = 0; i < C.e.size(); i++) if (C.e[i].name == name) idx = (int)i;
  if (idx < 0) { C.e.push_back(Entry()); idx = (int)C.e.size() - 1; }
  Entry& e = C.e[idx]; e.name = name; e.cat = catName; e.first = first; e.count = n; e.flags = flags;
  if (std::find(C.cats.begin(), C.cats.end(), catName) == C.cats.end()) C.cats.push_back(catName);
  C.ok = true; return idx;
}
inline int find(const std::string& name) { auto& C = cat(); for (size_t i = 0; i < C.e.size(); i++) if (C.e[i].name == name) return (int)i; return -1; }

// solid voxelization with materials: surface voxels take their triangle's material, the inside is flood-filled
// from the outside and painted with the material of the nearest surface voxel along -x
struct VoxProp { std::vector<uint8_t> v; int n[3]; double mn[3]; int pad = 2; };
inline void voxelize(const Entry& E, double vs, VoxProp& out) {
  auto& C = cat(); const float* P = C.a.pos.data() + (size_t)E.first * 9;
  for (int a = 0; a < 3; a++) out.mn[a] = 1e30; double mx[3] = { -1e30, -1e30, -1e30 };
  for (size_t i = 0; i < (size_t)E.count * 3; i++) for (int a = 0; a < 3; a++) { out.mn[a] = std::min(out.mn[a], (double)P[i * 3 + a]); mx[a] = std::max(mx[a], (double)P[i * 3 + a]); }
  int pad = out.pad; for (int a = 0; a < 3; a++) out.n[a] = (int)std::ceil((mx[a] - out.mn[a]) / vs) + 2 * pad + 1;
  int nx = out.n[0], ny = out.n[1], nz = out.n[2]; out.v.assign((size_t)nx * ny * nz, 0);
  auto& v = out.v; auto id = [&](int x, int y, int z) { return x + (size_t)nx * (y + (size_t)ny * z); };
  for (uint32_t t = 0; t < E.count; t++) {
    const float* T = P + (size_t)t * 9; uint8_t m = C.triMat[E.first + t];
    V3 A = v3((T[0] - out.mn[0]) / vs + pad, (T[1] - out.mn[1]) / vs + pad, (T[2] - out.mn[2]) / vs + pad), B = v3((T[3] - out.mn[0]) / vs + pad, (T[4] - out.mn[1]) / vs + pad, (T[5] - out.mn[2]) / vs + pad),
       Cc = v3((T[6] - out.mn[0]) / vs + pad, (T[7] - out.mn[1]) / vs + pad, (T[8] - out.mn[2]) / vs + pad);
    double L = std::max({ len(B - A), len(Cc - A), len(Cc - B) }); int k = std::max(1, (int)std::ceil(L / 0.4));
    for (int i = 0; i <= k; i++) for (int j = 0; j <= k - i; j++) {
      double u = (double)i / k, w = (double)j / k; V3 Q = A * (1 - u - w) + B * u + Cc * w;
      int X = (int)Q.x, Y = (int)Q.y, Z = (int)Q.z; if (X >= 0 && Y >= 0 && Z >= 0 && X < nx && Y < ny && Z < nz) v[id(X, Y, Z)] = m;
    }
  }
  std::vector<uint8_t> out_(v.size(), 0); std::vector<size_t> st;
  auto seed = [&](size_t i) { if (!v[i] && !out_[i]) { out_[i] = 1; st.push_back(i); } };
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) { seed(id(0, y, z)); seed(id(nx - 1, y, z)); }
  for (int z = 0; z < nz; z++) for (int x = 0; x < nx; x++) { seed(id(x, 0, z)); seed(id(x, ny - 1, z)); }
  for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) { seed(id(x, y, 0)); seed(id(x, y, nz - 1)); }
  while (!st.empty()) {
    size_t i = st.back(); st.pop_back(); int x = int(i % nx), y = int((i / nx) % ny), z = int(i / ((size_t)nx * ny));
    if (x > 0) seed(i - 1); if (x < nx - 1) seed(i + 1); if (y > 0) seed(i - nx); if (y < ny - 1) seed(i + nx); if (z > 0) seed(i - (size_t)nx * ny); if (z < nz - 1) seed(i + (size_t)nx * ny);
  }
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) { uint8_t last = 1; for (int x = 0; x < nx; x++) { size_t i = id(x, y, z); if (v[i]) last = v[i]; else if (!out_[i]) v[i] = last; } }
}

// render mesh: welded, smooth normals within a 40 degree crease, quantized to the surface-nets vertex format
inline std::vector<MeshData> renderMesh(const Entry& E, const V3& toVoxFrame, double unit) {
  auto& C = cat(); const float* P = C.a.pos.data() + (size_t)E.first * 9; size_t nt = E.count;
  std::vector<V3> fn(nt); std::vector<V3> pos(nt * 3);
  for (size_t t = 0; t < nt; t++) {
    for (int k = 0; k < 3; k++) pos[t * 3 + k] = v3(P[t * 9 + k * 3], P[t * 9 + k * 3 + 1], P[t * 9 + k * 3 + 2]);
    fn[t] = cross(pos[t * 3 + 1] - pos[t * 3], pos[t * 3 + 2] - pos[t * 3]);   // area weighted
  }
  auto key = [](V3 p) { int64_t x = std::llround(p.x * 1e5), y = std::llround(p.y * 1e5), z = std::llround(p.z * 1e5); return (uint64_t)(x * 73856093) ^ (uint64_t)(y * 19349663) ^ (uint64_t)(z * 83492791); };
  std::unordered_map<uint64_t, std::vector<uint32_t>> at; at.reserve(nt * 2);
  for (size_t c = 0; c < nt * 3; c++) at[key(pos[c])].push_back((uint32_t)c);
  std::vector<MeshData> out(1); std::unordered_map<uint64_t, std::vector<std::pair<int32_t, uint16_t>>> vmap;
  const double crease = std::cos(40 * 3.14159265 / 180);
  for (size_t t = 0; t < nt; t++) {
    if (out.back().nv > 65000) { out.emplace_back(); vmap.clear(); }
    MeshData& md = out.back(); V3 f = fn[t]; double fl = len(f); if (fl < 1e-14) continue; f = f * (1 / fl);
    uint8_t mat = C.triMat[E.first + t];
    for (int k = 0; k < 3; k++) {
      V3 n; for (uint32_t c : at[key(pos[t * 3 + k])]) { V3 g = fn[c / 3]; double gl = len(g); if (gl > 1e-14 && dot(g, f) > crease * gl) n = n + g; }
      double nl = len(n); n = nl > 1e-14 ? n * (1 / nl) : f;
      V3 lp = (pos[t * 3 + k] + toVoxFrame) * (1 / unit);
      uint16_t q[4] = { (uint16_t)std::clamp(std::lround((lp.x + 1) * 1024), 0L, 65535L), (uint16_t)std::clamp(std::lround((lp.y + 1) * 1024), 0L, 65535L), (uint16_t)std::clamp(std::lround((lp.z + 1) * 1024), 0L, 65535L), mat };
      int32_t pn = (std::lround(n.x * 511) & 1023) | ((std::lround(n.y * 511) & 1023) << 10) | ((std::lround(n.z * 511) & 1023) << 20);
      uint64_t vk = (uint64_t)q[0] | ((uint64_t)q[1] << 16) | ((uint64_t)q[2] << 32) | ((uint64_t)mat << 48);
      auto& L = vmap[vk]; int found = -1;
      for (auto& pr : L) if (pr.first == pn) { found = pr.second; break; }
      if (found < 0) {
        md.v.resize((md.nv + 1) * 12); memcpy(md.v.data() + md.nv * 12, q, 8); memcpy(md.v.data() + md.nv * 12 + 8, &pn, 4);
        found = md.nv++; L.push_back({ pn, (uint16_t)found });
      }
      md.idx.push_back((uint16_t)found);
    }
  }
  return out;
}

// the physics body of prop i at the current voxel size, plus its render meshes (not uploaded)
inline std::shared_ptr<BodyShape> build(int i, std::vector<MeshData>& meshes) {
  auto& C = cat(); const Entry& E = C.e[i];
  VoxProp vp; voxelize(E, VS, vp);
  Def d; d.name = E.name; if (E.flags & THIN) d.cellMin = 1;
  Prim p{ Prim::VOX }; p.vox = &vp.v; memcpy(p.vn, vp.n, sizeof vp.n); p.vs = VS * 100; p.vmat = true; d.prims.push_back(p);
  auto S = buildBody(d);
  S->triMesh = true; S->flags = E.flags; S->propIndex = i;
  // mesh metres -> voxel frame metres: (m - mn)/VS + pad voxels, minus the body grid origin (cm)
  V3 toVF = v3(-vp.mn[0] + vp.pad * VS - S->origin[0] * 0.01, -vp.mn[1] + vp.pad * VS - S->origin[1] * 0.01, -vp.mn[2] + vp.pad * VS - S->origin[2] * 0.01);
  S->meshLocal = toVF - S->com;
  double ext = std::max({ S->dims[0], S->dims[1], S->dims[2] }) * VS;
  S->meshS = std::max(1.0, ext / (60 * VS));
  meshes = renderMesh(E, toVF, VS * S->meshS);
  V3 h = v3(S->dims[0], S->dims[1], S->dims[2]) * (0.5 * VS); S->meshC = h - S->com; S->meshR = len(h) * 1.05;
  return S;
}
}
