// AtomicsVoxelEngine native — sparse chunked voxel grid.
//  EMPTY: nothing allocated | SOLID: 1 material byte | MIXED: 32^3 bitmask (1024 x u32, word = y + 32z, bit = x)
//  + palette + RLE material stream. 2 cm solver bitmask (16^3 bits) kept per MIXED chunk.
//  Two modes:
//   * fixed (room, island): chunk (cx,cy,cz) in [0,nc) maps 1:1 to a slot, outside reads as outsideSolid.
//   * streaming (procedural world): a toroidal window. World chunk column (cx,cz) lives in slot column
//     (cx mod ncx, cz mod ncz) and is valid only while the column tag matches. Non-resident chunks read EMPTY,
//     except below y = 0 (SOLID). Lookups stay O(1): one modulo and one tag compare.
//  Reads are thread-safe (decoded-material cache is thread_local); edits must happen on one thread.
#pragma once
#include <vector>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <climits>
#include <intrin.h>
#include <functional>

enum : uint8_t { EMPTY = 0, SOLID = 1, MIXED = 2 };
constexpr int CS = 32, CS3 = CS * CS * CS;

struct Chunk {
  std::vector<uint32_t> occ;     // 1024 words
  std::vector<uint8_t> pal;
  std::vector<uint16_t> runLen;
  std::vector<uint8_t> runPal;
  std::vector<uint16_t> occ2;    // 256 words (16 bits each)
  uint32_t version = 0;
};

struct RayHit { double t; int x, y, z, nx, ny, nz; };

inline int floorDiv(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }
inline int posMod(int a, int b) { int m = a % b; return m < 0 ? m + b : m; }

// encode a decoded chunk (occ already set) into palette + RLE; reports uniform results through state/solid
inline void encodeChunk(Chunk& k, const uint8_t* mat, uint8_t& state, uint8_t& solidMat) {
  int16_t palMap[256]; std::fill(palMap, palMap + 256, -1);
  std::vector<uint8_t> pal; std::vector<uint16_t> lens; std::vector<uint8_t> pals;
  int cur = -1, len = 0, count = 0;
  for (int w = 0; w < 1024; w++) {
    uint32_t bits = k.occ[w]; int base = w << 5;
    while (bits) {
      unsigned long b; _BitScanForward(&b, bits); bits &= bits - 1;
      uint8_t m = mat[base + b] ? mat[base + b] : 1;
      int p = palMap[m]; if (p < 0) { p = (int)pal.size(); palMap[m] = (int16_t)p; pal.push_back(m); }
      if (p == cur && len < 65535) len++; else { if (len) { lens.push_back((uint16_t)len); pals.push_back((uint8_t)cur); } cur = p; len = 1; }
      count++;
    }
  }
  if (len) { lens.push_back((uint16_t)len); pals.push_back((uint8_t)cur); }
  if (count == 0) { state = EMPTY; solidMat = 0; return; }
  if (count == CS3 && pal.size() == 1) { state = SOLID; solidMat = pal[0]; return; }
  state = MIXED; k.pal = std::move(pal); k.runLen = std::move(lens); k.runPal = std::move(pals); k.version++;
  k.occ2.assign(256, 0);
  for (int z = 0; z < 16; z++) for (int y = 0; y < 16; y++) {
    int b = 2 * y + 64 * z; uint32_t w = k.occ[b] | k.occ[b + 1] | k.occ[b + 32] | k.occ[b + 33]; w |= w >> 1;
    uint16_t r = 0; for (int q = 0; q < 16; q++) if ((w >> (2 * q)) & 1) r |= 1 << q;
    k.occ2[y | (z << 4)] = r;
  }
}

// a chunk built off-grid (world generation); committed into a slot on the main thread
struct ChunkBuild { uint8_t state = EMPTY, solidMat = 0; std::unique_ptr<Chunk> chunk; };

struct VoxelGrid {
  int ncx, ncy, ncz, nx, ny, nz, nchunks;
  bool outsideSolid, streaming = false;
  std::vector<uint8_t> state, solidMat;
  std::vector<std::unique_ptr<Chunk>> ch;
  std::vector<int> colX, colZ;           // streaming: world chunk column held by each slot column
  std::unordered_map<int, std::vector<uint8_t>> editMats;
  int editing = 0;
  std::unordered_set<int> dirty;
  uint32_t gridId;
  std::function<void()> beforeWrite;   // called before the first write of an edit: lets background readers finish first

  VoxelGrid(int cx, int cy, int cz, bool outside, bool stream = false) : ncx(cx), ncy(cy), ncz(cz), nx(cx * CS), ny(cy * CS), nz(cz * CS), nchunks(cx * cy * cz), outsideSolid(outside), streaming(stream) {
    state.assign(nchunks, EMPTY); solidMat.assign(nchunks, 0); ch.resize(nchunks);
    if (streaming) { colX.assign(ncx * ncz, INT_MIN); colZ.assign(ncx * ncz, INT_MIN); }
    static uint32_t ids = 1; gridId = ids++;
  }
  int ci(int sx, int sy, int sz) const { return sx + ncx * (sy + ncy * sz); }
  // world chunk -> slot index, or -1 when not resident
  int slotOf(int cx, int cy, int cz) const {
    if (cy < 0 || cy >= ncy) return -1;
    if (!streaming) { if (cx < 0 || cz < 0 || cx >= ncx || cz >= ncz) return -1; return ci(cx, cy, cz); }
    int sx = posMod(cx, ncx), sz = posMod(cz, ncz), col = sx + ncx * sz;
    if (colX[col] != cx || colZ[col] != cz) return -1;
    return ci(sx, cy, sz);
  }
  bool columnResident(int cx, int cz) const { if (!streaming) return cx >= 0 && cz >= 0 && cx < ncx && cz < ncz; int col = posMod(cx, ncx) + ncx * posMod(cz, ncz); return colX[col] == cx && colZ[col] == cz; }
  uint8_t outsideState(int cy) const { if (streaming) return cy < 0 ? SOLID : EMPTY; return outsideSolid ? SOLID : EMPTY; }
  uint8_t chunkState(int cx, int cy, int cz) const { int c = slotOf(cx, cy, cz); return c < 0 ? outsideState(cy) : state[c]; }
  // world chunk coords of a slot (streaming); fixed grids: the slot coords themselves
  void slotChunk(int c, int& cx, int& cy, int& cz) const {
    int sx = c % ncx, sy = (c / ncx) % ncy, sz = c / (ncx * ncy); cy = sy;
    if (!streaming) { cx = sx; cz = sz; return; }
    int col = sx + ncx * sz; cx = colX[col]; cz = colZ[col];
  }
  int isOcc(int x, int y, int z) const {
    int c = slotOf(x >> 5, y >> 5, z >> 5);
    if (c < 0) return outsideState(y >> 5) == SOLID ? 1 : 0;
    uint8_t s = state[c]; if (s == EMPTY) return 0; if (s == SOLID) return 1;
    return (ch[c]->occ[(y & 31) | ((z & 31) << 5)] >> (x & 31)) & 1;
  }
  int isOcc2(int ix, int iy, int iz) const {
    int c = slotOf(ix >> 4, iy >> 4, iz >> 4);
    if (c < 0) return outsideState(iy >> 4) == SOLID ? 1 : 0;
    uint8_t s = state[c]; if (s == EMPTY) return 0; if (s == SOLID) return 1;
    return (ch[c]->occ2[(iy & 15) | ((iz & 15) << 4)] >> (ix & 15)) & 1;
  }
  // occupancy of cells x0 .. x0+n-1 (n <= 16) of one row as bits
  uint32_t occ2Row(int x0, int n, int iy, int iz) const {
    auto part = [&](int cx) -> uint32_t {
      int c = slotOf(cx, iy >> 4, iz >> 4); uint8_t s = c < 0 ? (uint8_t)outsideState(iy >> 4) : state[c];
      return s == EMPTY ? 0u : s == SOLID ? 0xFFFFu : (uint32_t)ch[c]->occ2[(iy & 15) | ((iz & 15) << 4)];
    };
    int cx = x0 >> 4, sh = x0 & 15; uint32_t v = part(cx) >> sh; if (sh + n > 16) v |= part(cx + 1) << (16 - sh);
    return v & ((1u << n) - 1u);
  }
  bool anyOcc2Box(int x0, int y0, int z0, int x1, int y1, int z1) const {
    for (int cz = z0 >> 4; cz <= z1 >> 4; cz++) for (int cy = y0 >> 4; cy <= y1 >> 4; cy++) for (int cx = x0 >> 4; cx <= x1 >> 4; cx++) {
      int c = slotOf(cx, cy, cz); uint8_t s = c < 0 ? outsideState(cy) : state[c];
      if (s == EMPTY) continue; if (s == SOLID) return true;
      const auto& o2 = ch[c]->occ2;
      int lx0 = std::max(x0 - cx * 16, 0), lx1 = std::min(x1 - cx * 16, 15), ly0 = std::max(y0 - cy * 16, 0), ly1 = std::min(y1 - cy * 16, 15), lz0 = std::max(z0 - cz * 16, 0), lz1 = std::min(z1 - cz * 16, 15);
      uint32_t mask = ((0xFFFFu >> (15 - lx1)) & (0xFFFFu << lx0)) & 0xFFFF;
      for (int z = lz0; z <= lz1; z++) for (int y = ly0; y <= ly1; y++) if (o2[y | (z << 4)] & mask) return true;
    }
    return false;
  }
  bool anyNonEmptyBox(int x0, int y0, int z0, int x1, int y1, int z1) const {
    for (int cz = z0 >> 5; cz <= z1 >> 5; cz++) for (int cy = y0 >> 5; cy <= y1 >> 5; cy++) for (int cx = x0 >> 5; cx <= x1 >> 5; cx++)
      if (chunkState(cx, cy, cz) != EMPTY) return true;
    return false;
  }

  // ---- materials
  void decode(int c, uint8_t* out) const {
    const Chunk& k = *ch[c]; size_t run = 0; int left = k.runLen.empty() ? 0 : k.runLen[0];
    for (int w = 0; w < 1024; w++) {
      uint32_t bits = k.occ[w]; int base = w << 5;
      while (bits) {
        unsigned long b; _BitScanForward(&b, bits); bits &= bits - 1;
        while (left == 0) { run++; left = k.runLen[run]; }
        out[base + b] = k.pal[k.runPal[run]]; left--;
      }
    }
  }
  const uint8_t* mats(int c) const {
    auto it = editMats.find(c); if (it != editMats.end()) return it->second.data();
    struct Entry { uint64_t key; const Chunk* ptr; uint32_t ver; std::vector<uint8_t> d; };
    thread_local std::vector<Entry> cache; thread_local size_t rr = 0;
    uint64_t key = (uint64_t(gridId) << 32) | uint32_t(c);
    const Chunk* ptr = ch[c].get();
    for (auto& e : cache) if (e.key == key && e.ptr == ptr && e.ver == ptr->version) return e.d.data();
    Entry* e;
    if (cache.size() < 48) { cache.push_back({}); e = &cache.back(); } else e = &cache[rr++ % 48];
    e->key = key; e->ptr = ptr; e->ver = ptr->version; e->d.assign(CS3, 0); decode(c, e->d.data());
    return e->d.data();
  }
  uint8_t getMat(int x, int y, int z) const {
    int c = slotOf(x >> 5, y >> 5, z >> 5);
    if (c < 0) return outsideState(y >> 5) == SOLID ? 1 : 0;
    uint8_t s = state[c]; if (s == EMPTY) return 0; if (s == SOLID) return solidMat[c];
    int w = (y & 31) | ((z & 31) << 5);
    if (!((ch[c]->occ[w] >> (x & 31)) & 1)) return 0;
    return mats(c)[(w << 5) | (x & 31)];
  }
  void setUniform(int c, uint8_t m) { state[c] = m ? SOLID : EMPTY; solidMat[c] = m; ch[c].reset(); editMats.erase(c); }
  void encode(int c, const std::vector<uint8_t>& mat) {
    uint8_t st, sm; encodeChunk(*ch[c], mat.data(), st, sm);
    if (st == MIXED) state[c] = MIXED; else setUniform(c, sm);
  }
  void beginEdit() { if (editing == 0 && beforeWrite) beforeWrite(); editing++; }
  void endEdit() {
    if (--editing > 0) return;
    for (auto& [c, d] : editMats) encode(c, d);
    editMats.clear();
  }
  std::vector<uint8_t>& em(int c) {
    auto it = editMats.find(c); if (it != editMats.end()) return it->second;
    std::vector<uint8_t> d(CS3, 0); uint8_t s = state[c];
    if (s != MIXED || !ch[c]) ch[c] = std::make_unique<Chunk>();
    if (s == EMPTY) ch[c]->occ.assign(1024, 0);
    else if (s == SOLID) { ch[c]->occ.assign(1024, 0xFFFFFFFFu); std::fill(d.begin(), d.end(), solidMat[c]); }
    else decode(c, d.data());
    state[c] = MIXED; ch[c]->version++;
    return editMats[c] = std::move(d);
  }
  bool setVoxel(int x, int y, int z, uint8_t m) {
    int c = slotOf(x >> 5, y >> 5, z >> 5); if (c < 0) return false;
    beginEdit();
    auto& d = em(c); int w = (y & 31) | ((z & 31) << 5); uint32_t bit = 1u << (x & 31);
    d[(w << 5) | (x & 31)] = m;
    if (m) ch[c]->occ[w] |= bit; else ch[c]->occ[w] &= ~bit;
    markDirtyBox(x, y, z, x + 1, y + 1, z + 1);
    endEdit();
    return true;
  }
  // fixed grids only (room / island builders)
  template <class F> void fillBoxFn(int x0, int y0, int z0, int x1, int y1, int z1, F fn, int uniform = -1) {
    x0 = std::max(0, x0); y0 = std::max(0, y0); z0 = std::max(0, z0); x1 = std::min(nx, x1); y1 = std::min(ny, y1); z1 = std::min(nz, z1);
    if (x0 >= x1 || y0 >= y1 || z0 >= z1) return;
    beginEdit();
    for (int cz = z0 >> 5; cz <= (z1 - 1) >> 5; cz++) for (int cy = y0 >> 5; cy <= (y1 - 1) >> 5; cy++) for (int cx = x0 >> 5; cx <= (x1 - 1) >> 5; cx++) {
      int c = ci(cx, cy, cz), bx = cx * CS, by = cy * CS, bz = cz * CS;
      int ix0 = std::max(x0, bx), ix1 = std::min(x1, bx + CS), iy0 = std::max(y0, by), iy1 = std::min(y1, by + CS), iz0 = std::max(z0, bz), iz1 = std::min(z1, bz + CS);
      if (uniform >= 0 && ix0 == bx && iy0 == by && iz0 == bz && ix1 == bx + CS && iy1 == by + CS && iz1 == bz + CS) { setUniform(c, (uint8_t)uniform); continue; }
      auto& d = em(c); auto& occ = ch[c]->occ;
      for (int z = iz0; z < iz1; z++) for (int y = iy0; y < iy1; y++) {
        int w = (y & 31) | ((z & 31) << 5);
        for (int x = ix0; x < ix1; x++) {
          uint8_t mm = fn(x, y, z); d[(w << 5) | (x & 31)] = mm;
          if (mm) occ[w] |= 1u << (x & 31); else occ[w] &= ~(1u << (x & 31));
        }
      }
    }
    markDirtyBox(x0, y0, z0, x1, y1, z1);
    endEdit();
  }
  void fillBox(int x0, int y0, int z0, int x1, int y1, int z1, uint8_t m) { fillBoxFn(x0, y0, z0, x1, y1, z1, [m](int, int, int) { return m; }, m); }
  void loadDense(const uint8_t* dense, int dx, int dy, int dz) {
    beginEdit();
    for (int z = 0; z < dz; z++) for (int y = 0; y < dy; y++) for (int x = 0; x < dx; x++) {
      uint8_t m = dense[x + dx * (y + dy * z)]; if (!m) continue;
      int c = (x >> 5) + ncx * ((y >> 5) + ncy * (z >> 5));
      auto& d = em(c); int w = (y & 31) | ((z & 31) << 5);
      d[(w << 5) | (x & 31)] = m; ch[c]->occ[w] |= 1u << (x & 31);
    }
    endEdit();
  }
  void markDirtyBox(int x0, int y0, int z0, int x1, int y1, int z1) {
    for (int cz = (z0 - 3) >> 5; cz <= (z1 + 2) >> 5; cz++) for (int cy = (y0 - 3) >> 5; cy <= (y1 + 2) >> 5; cy++) for (int cx = (x0 - 3) >> 5; cx <= (x1 + 2) >> 5; cx++) {
      int c = slotOf(cx, cy, cz); if (c >= 0) dirty.insert(c);
    }
  }

  // ---- streaming: replace whatever a slot column holds with world column (cx, cz)
  // returns the slot indices that were evicted (their meshes must be destroyed)
  void commitColumn(int cx, int cz, std::vector<ChunkBuild>& col, std::vector<int>& evicted) {
    if (beforeWrite) beforeWrite();
    int sx = posMod(cx, ncx), sz = posMod(cz, ncz), cc = sx + ncx * sz;
    for (int cy = 0; cy < ncy; cy++) {
      int c = ci(sx, cy, sz);
      if (colX[cc] != INT_MIN) evicted.push_back(c);
      editMats.erase(c);
      ChunkBuild& b = col[cy];
      state[c] = b.state; solidMat[c] = b.solidMat; ch[c] = std::move(b.chunk);
    }
    colX[cc] = cx; colZ[cc] = cz;
  }

  struct Mem { int empty = 0, solid = 0, mixed = 0; size_t bytes = 0, rle = 0; };
  Mem memoryStats() const {
    Mem m; m.bytes = nchunks * 2;
    for (int c = 0; c < nchunks; c++) {
      if (state[c] == EMPTY) m.empty++; else if (state[c] == SOLID) m.solid++;
      else { m.mixed++; size_t b = ch[c]->pal.size() + ch[c]->runLen.size() * 2 + ch[c]->runPal.size(); m.rle += b; m.bytes += 4096 + 512 + b; }
    }
    return m;
  }

  // ---- two-level DDA (chunks, then voxels inside MIXED chunks). origin/dir in voxel units, dir normalized
  bool raycast(double ox, double oy, double oz, double dx, double dy, double dz, double maxT, RayHit& hit) const {
    double o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz };
    double t0 = 0, t1 = maxT;
    if (!streaming) {
      int N[3] = { nx, ny, nz };
      for (int a = 0; a < 3; a++) {
        if (std::fabs(d[a]) < 1e-12) { if (o[a] < 0 || o[a] >= N[a]) return false; }
        else { double ta = -o[a] / d[a], tb = (N[a] - o[a]) / d[a]; if (ta > tb) std::swap(ta, tb); t0 = std::max(t0, ta); t1 = std::min(t1, tb); }
      }
    } else {
      if (std::fabs(d[1]) < 1e-12) { if (o[1] < 0 || o[1] >= ny) return false; }
      else { double ta = -o[1] / d[1], tb = (ny - o[1]) / d[1]; if (ta > tb) std::swap(ta, tb); t0 = std::max(t0, ta); t1 = std::min(t1, tb); }
    }
    if (t0 > t1) return false;
    int step[3] = { 0, 0, 0 }, c[3]; double tMax[3], tDel[3], te = t0 + 1e-5;
    for (int a = 0; a < 3; a++) {
      c[a] = (int)std::floor((o[a] + d[a] * te) / CS);
      if (!streaming || a == 1) { int N = a == 0 ? ncx : a == 1 ? ncy : ncz; c[a] = std::min(N - 1, std::max(0, c[a])); }
      if (d[a] > 0) { step[a] = 1; tMax[a] = ((c[a] + 1.0) * CS - o[a]) / d[a]; tDel[a] = CS / d[a]; }
      else if (d[a] < 0) { step[a] = -1; tMax[a] = (c[a] * (double)CS - o[a]) / d[a]; tDel[a] = -CS / d[a]; }
      else { tMax[a] = 1e30; tDel[a] = 1e30; }
    }
    double tEnter = t0; int axis = -1;
    for (int guard = 0; guard < 8192; guard++) {
      int cidx = slotOf(c[0], c[1], c[2]); uint8_t s = cidx < 0 ? EMPTY : state[cidx];
      double tExit = std::min({ tMax[0], tMax[1], tMax[2] });
      if (s == SOLID) {
        int v[3]; for (int a = 0; a < 3; a++) v[a] = std::min(c[a] * CS + CS - 1, std::max(c[a] * CS, (int)std::floor(o[a] + d[a] * (tEnter + 1e-5))));
        mk(hit, tEnter, v, axis, step); return true;
      }
      if (s == MIXED && ddaChunk(cidx, c, o, d, tEnter, std::min(tExit, t1), axis, step, hit)) return true;
      if (tExit > t1) return false;
      int a = tMax[0] < tMax[1] ? (tMax[0] < tMax[2] ? 0 : 2) : (tMax[1] < tMax[2] ? 1 : 2);
      c[a] += step[a];
      if (a == 1 && (c[1] < 0 || c[1] >= ncy)) return false;
      if (!streaming && (c[a] < 0 || c[a] >= (a == 0 ? ncx : ncz))) return false;
      tEnter = tMax[a]; tMax[a] += tDel[a]; axis = a;
    }
    return false;
  }
  bool ddaChunk(int cidx, const int* c, const double* o, const double* d, double tEnter, double tEnd, int axis, const int* step, RayHit& hit) const {
    const auto& occ = ch[cidx]->occ; int b[3] = { c[0] * CS, c[1] * CS, c[2] * CS }, v[3]; double tMax[3], tDel[3], te = tEnter + 1e-5;
    for (int a = 0; a < 3; a++) {
      v[a] = std::min(b[a] + CS - 1, std::max(b[a], (int)std::floor(o[a] + d[a] * te)));
      if (d[a] > 0) { tMax[a] = (v[a] + 1 - o[a]) / d[a]; tDel[a] = 1 / d[a]; }
      else if (d[a] < 0) { tMax[a] = (v[a] - o[a]) / d[a]; tDel[a] = -1 / d[a]; }
      else { tMax[a] = 1e30; tDel[a] = 1e30; }
    }
    double t = tEnter;
    for (;;) {
      if ((occ[(v[1] & 31) | ((v[2] & 31) << 5)] >> (v[0] & 31)) & 1) { mk(hit, t, v, axis, step); return true; }
      int a = tMax[0] < tMax[1] ? (tMax[0] < tMax[2] ? 0 : 2) : (tMax[1] < tMax[2] ? 1 : 2);
      if (tMax[a] > tEnd) return false;
      t = tMax[a]; v[a] += step[a]; if (v[a] < b[a] || v[a] >= b[a] + CS) return false;
      tMax[a] += tDel[a]; axis = a;
    }
  }
  static void mk(RayHit& h, double t, const int* v, int axis, const int* step) {
    h.t = t; h.x = v[0]; h.y = v[1]; h.z = v[2]; h.nx = h.ny = h.nz = 0;
    if (axis == 0) h.nx = -step[0]; else if (axis == 1) h.ny = -step[1]; else if (axis == 2) h.nz = -step[2];
  }
};
