// AtomicsVoxelEngine native — "voxel water": a mass-conserving cellular automaton on the 2 cm physics cells.
// Each cell holds 0..255 (255 = full). Per step, bottom layer first: water falls into the cell below as far as it
// has room, then spreads to lower horizontal neighbours (flow = difference / 5, the stable 4-neighbour average).
// Rigid bodies displace water (cells under their particles are blocked; water inside them is pushed up/out) and
// feel Archimedes buoyancy plus linear + quadratic drag per submerged particle, applied at the particle (torque).
#pragma once
#include "physics.h"
#include <random>
#include <chrono>
#include "jobs.h"

struct VoxelWater {
  int NX = 0, NY = 0, NZ = 0; size_t N = 0;
  int ox = 0, oy = 0, oz = 0; V3 O;                   // window origin in 2 cm-cell units (streamed world) and metres
  std::vector<uint8_t> m, inList, solid, blocked, idle;      // solid: static room cells; blocked: body cells this step
  std::vector<std::vector<uint32_t>> layer;            // water cells per y layer (process bottom-up)
  std::vector<uint32_t> blockedList, blockedNext;
  std::vector<uint8_t> wetBlk; int BX = 0, BY = 0, BZ = 0, blkTick = 0; static constexpr int BS = 16;
  uint64_t steps = 0; long long total = 0; bool dirty = true, wakeAll = false;
  std::vector<uint8_t> layerDirty;                    // a layer whose cells changed since the last mesh build
  std::vector<std::vector<float>> layerMesh;          // surface mesh per layer, rebuilt only when it or a neighbour changed
  int curY = -1; size_t curLi = 0, curW = 0; long curMoved = 0;   // a step in progress (stepBudget resumes here)
  // ---- top surface as a heightfield (one value per x,z column), drawn on the GPU: no CPU mesh for the surface at all
  std::vector<float> surfH;              // metres above the window floor; -1 = dry column
  std::vector<int16_t> topY, colHint;    // last top water cell per column, and the highest cell touched since
  std::vector<uint8_t> colMark; std::vector<uint32_t> colList; bool allCols = true;
  uint64_t surfVer = 0; int surfZ0 = 0, surfZ1 = -1;   // rows changed by the last updateSurface (for a partial upload)
  void markCol(uint32_t k) { uint32_t c = k % (uint32_t)(NX * NZ); int16_t y = (int16_t)(k / (uint32_t)(NX * NZ)); if (y > colHint[c]) colHint[c] = y; if (!colMark[c]) { colMark[c] = 1; colList.push_back(c); } }
  double rho = 1000, dragLin = 6, dragQuad = 0.5;     // drag: N per particle per (m/s), and 0.5 rho Cd A
  int i(int x, int y, int z) const { return x + NX * (z + NZ * y); }   // y-major: a layer is contiguous

  void init(const VoxelGrid& g) { initWindow(g, g.nx / 2, g.ny / 2, g.nz / 2, 0, 0, 0); }
  // a box of cells at cell offset (x0, y0, z0): the room uses the whole grid, the streamed world a window round the player
  void initWindow(const VoxelGrid& g, int nx, int ny, int nz, int x0, int y0, int z0) {
    ox = x0; oy = y0; oz = z0; O = v3(ox * PS, oy * PS, oz * PS);
    NX = nx; NY = ny; NZ = nz; N = (size_t)NX * NY * NZ; blockedList.clear();
    m.assign(N, 0); inList.assign(N, 0); idle.assign(N, 0); blocked.assign(N, 0); layer.assign(NY, {}); total = 0; dirty = true;
    layerDirty.assign(NY, 1); layerMesh.assign(NY, {}); curY = -1; passTodo.clear(); passAt = 0; layerNeed.assign(NY, 1);
    surfH.assign((size_t)NX * NZ, -1.f); topY.assign((size_t)NX * NZ, -1); colHint.assign((size_t)NX * NZ, -1); colMark.assign((size_t)NX * NZ, 0); colList.clear(); allCols = true;
    BX = (NX + BS - 1) / BS; BY = (NY + BS - 1) / BS; BZ = (NZ + BS - 1) / BS; wetBlk.assign((size_t)BX * BY * BZ, 0); blkTick = 0;
    refreshStatic(g);
  }
  void refreshStatic(const VoxelGrid& g) {
    solid.assign(N, 0); std::fill(layerDirty.begin(), layerDirty.end(), 1); allCols = true;
    for (int y = 0; y < NY; y++) for (int z = 0; z < NZ; z++) for (int x = 0; x < NX; x++) if (g.isOcc2(x + ox, y + oy, z + oz)) { size_t k = i(x, y, z); solid[k] = 1; total -= m[k]; m[k] = 0; }
  }
  void clear() { std::fill(m.begin(), m.end(), 0); std::fill(inList.begin(), inList.end(), 0); std::fill(idle.begin(), idle.end(), 0); for (auto& L : layer) L.clear(); total = 0; dirty = true; curY = -1; std::fill(layerDirty.begin(), layerDirty.end(), 1); allCols = true; }
  void touch(uint32_t k) { int ly = (int)(k / (NX * NZ)), rr = (int)(k % (NX * NZ)); layerDirty[ly] = 1; markCol(k); wetBlk[((size_t)(ly / BS) * BZ + (rr / NX) / BS) * BX + (rr % NX) / BS] = 1; idle[k] = 0; if (!inList[k]) { inList[k] = 1; layer[k / (NX * NZ)].push_back(k); } }
  void wake(uint32_t k) {   // a cell changed: it and the cells whose flow depends on it must be re-evaluated
    const uint32_t L = (uint32_t)(NX * NZ); int rem = k % L, x = rem % NX, z = rem / NX; idle[k] = 0;
    if (x > 0) idle[k - 1] = 0; if (x < NX - 1) idle[k + 1] = 0; if (z > 0) idle[k - NX] = 0; if (z < NZ - 1) idle[k + NX] = 0;
    if (k + L < N) idle[k + L] = 0;
  }
  bool open(int x, int y, int z) const { if (x < 0 || y < 0 || z < 0 || x >= NX || y >= NY || z >= NZ) return false; size_t k = i(x, y, z); return !solid[k] && !blocked[k]; }

  // pour a box of water (world metres), full cells
  bool contains(V3 p) const { V3 l = p - O; return l.x >= 0 && l.y >= 0 && l.z >= 0 && l.x < NX * PS && l.y < NY * PS && l.z < NZ * PS; }
  int add(V3 lo, V3 hi) {
    int n = 0; lo = lo - O; hi = hi - O;
    for (int y = std::max(0, (int)(lo.y / PS)); y < std::min(NY, (int)(hi.y / PS)); y++)
      for (int z = std::max(0, (int)(lo.z / PS)); z < std::min(NZ, (int)(hi.z / PS)); z++)
        for (int x = std::max(0, (int)(lo.x / PS)); x < std::min(NX, (int)(hi.x / PS)); x++) {
          uint32_t k = i(x, y, z); if (solid[k]) continue; total += 255 - m[k]; m[k] = 255; touch(k); n++;
        }
    dirty = true; return n;
  }
  void removeSphere(V3 c, double r) {
    c = c - O;
    int r2 = (int)std::ceil(r / PS); int cx = (int)(c.x / PS), cy = (int)(c.y / PS), cz = (int)(c.z / PS);
    for (int y = cy - r2; y <= cy + r2; y++) for (int z = cz - r2; z <= cz + r2; z++) for (int x = cx - r2; x <= cx + r2; x++) {
      if (x < 0 || y < 0 || z < 0 || x >= NX || y >= NY || z >= NZ) continue;
      V3 p = v3((x + 0.5) * PS, (y + 0.5) * PS, (z + 0.5) * PS); if (len(p - c) > r) continue;
      size_t k = i(x, y, z); total -= m[k]; m[k] = 0; dirty = true; layerDirty[y] = 1; markCol((uint32_t)k);
    }
    wakeAll = true;
  }
  double litres() const { return total / 255.0 * PS * PS * PS * 1000; }
  size_t cells() const { size_t s = 0; for (auto& L : layer) s += L.size(); return s; }

  // ---- bodies: block their cells, push their water out, buoyancy + drag
  void couple(World& w, double dt) {
    for (uint32_t k : blockedList) blocked[k] = 2;   // carried over: only wakes the water if it is released below
    blockedNext.clear();
    // wetBlk (coarse 32 cm wet map) is set by touch() as water arrives; a block that dried stays marked, which only costs a check
    if (!total) { for (uint32_t k : blockedList) { blocked[k] = 0; wake(k); } blockedList.clear(); return; }
    for (auto& up : w.bodies) {
      RigidBody* b = up.get();
      { double r = len(v3(b->s->dims[0], b->s->dims[1], b->s->dims[2])) * VS + PS * 2; bool wet = false;
        int x0 = std::max(0, (int)((b->pos.x - O.x - r) / PS) / BS), x1 = std::min(BX - 1, (int)((b->pos.x - O.x + r) / PS) / BS), y0 = std::max(0, (int)((b->pos.y - O.y - r) / PS) / BS), y1 = std::min(BY - 1, (int)((b->pos.y - O.y + r) / PS) / BS), z0 = std::max(0, (int)((b->pos.z - O.z - r) / PS) / BS), z1 = std::min(BZ - 1, (int)((b->pos.z - O.z + r) / PS) / BS);
        for (int bz = z0; bz <= z1 && !wet; bz++) for (int by = y0; by <= y1 && !wet; by++) for (int bx = x0; bx <= x1; bx++) { for (int d = -1; d <= 1; d++) { int Y = by + d; if (Y >= 0 && Y < BY && wetBlk[((size_t)Y * BZ + bz) * BX + bx]) wet = true; } if (wet) break; }
        if (!wet) continue; }
      const float* W = w.worldParticles(b); size_t np = b->wpos.size() / 3; if (!np) continue;
      double vp = b->s->volume / np; V3 F, Tq; double sub = 0;
      for (size_t q = 0; q < np; q++) {
        int x = (int)std::floor((W[q * 3] - O.x) / PS), y = (int)std::floor((W[q * 3 + 1] - O.y) / PS), z = (int)std::floor((W[q * 3 + 2] - O.z) / PS);
        if (x < 0 || y < 0 || z < 0 || x >= NX || y >= NY || z >= NZ) continue;
        uint32_t k = i(x, y, z);
        if (!solid[k]) { if (blocked[k] == 0) { blocked[k] = 1; blockedNext.push_back(k); wake(k); } else if (blocked[k] == 2) { blocked[k] = 1; blockedNext.push_back(k); } }
        double f = m[k] / 255.0;
        if (f <= 0) {   // partially filled cell below: the particle dips into the surface of the water underneath
          if (y > 0 && m[k - NX * NZ] > 0) { double h = (y - 1 + m[k - NX * NZ] / 255.0) * PS, py = W[q * 3 + 1] - O.y - PR; f = std::clamp((h - py) / PS, 0.0, 1.0) * 0.5; }
          if (f <= 0) continue;
        } else if (k + NX * NZ < N && m[k + NX * NZ] == 0) {   // top cell: submerged depth of the particle sphere
          double h = (y + f) * PS, py = W[q * 3 + 1] - O.y - PR; f = std::clamp((h - py) / (2 * PR), 0.0, 1.0);
        }
        sub += f;
        V3 p = v3(W[q * 3], W[q * 3 + 1], W[q * 3 + 2]), r = p - b->pos, vel = b->v + cross(b->w, r);
        V3 fq = v3(0, rho * 9.81 * vp * f, 0) - vel * (dragLin * f) - vel * (dragQuad * rho * PS * PS * len(vel) * f);
        F = F + fq; Tq = Tq + cross(r, fq);
      }
      if (sub <= 0) continue;
      if (b->sleeping) { if (F.y < 0.25 * b->s->mass * 9.81 && sub < np * 0.05) continue; w.wake(b); }
      V3 dv = F * (dt * b->s->invMass); double dl = len(dv); if (dl > 2) dv = dv * (2 / dl);
      b->v = b->v + dv; b->w = b->w + mul(b->invIw, Tq * dt);
    }
    for (uint32_t k : blockedList) if (blocked[k] == 2) { blocked[k] = 0; wake(k); }
    blockedList.swap(blockedNext);
    // water inside a body's cells is pushed up (or sideways)
    for (uint32_t k : blockedList) {
      if (!m[k]) continue;
      int y = k / (NX * NZ), rem = k % (NX * NZ), z = rem / NX, x = rem % NX; int amt = m[k];
      static const int D[5][3] = { {0,1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1} };
      for (auto& d : D) {
        if (!amt) break; int X = x + d[0], Y = y + d[1], Z = z + d[2];
        for (int s = 0; s < 6 && amt; s++, X += d[0], Y += d[1], Z += d[2]) {
          if (X < 0 || Y < 0 || Z < 0 || X >= NX || Y >= NY || Z >= NZ) break; uint32_t j = i(X, Y, Z); if (solid[j]) break; if (blocked[j]) continue;
          int mv = std::min(amt, 255 - m[j]); if (mv > 0) { m[j] += mv; amt -= mv; touch(j); wake(j); }
        }
      }
      if (amt != m[k]) dirty = true;
      layerDirty[y] = 1; markCol(k); total -= amt; m[k] = 0;   // what found no room is lost (rare: fully enclosed)
    }
  }

  // one full CA step; stepBudget runs the same step in slices so a flooded map never stalls a frame
  void step() { while (!stepBudget(1e9)) {} }
  // returns true when the step in progress finished; otherwise it stops after ~budgetMs and resumes next call
  bool stepBudget(double budgetMs) {
    auto t0 = std::chrono::steady_clock::now();
    if (curY < 0) {
      steps++; curY = 0; curLi = 0; curW = 0; curMoved = 0;
      if (wakeAll) { wakeAll = false; for (auto& L : layer) for (uint32_t k : L) idle[k] = 0; }
    }
    bool flip = steps & 1;
    for (; curY < NY; curY++) {
      int y = curY; auto& L = layer[y];
      for (; curLi < L.size(); curLi++) {
        if ((curLi & 2047) == 2047 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > budgetMs) return false;
        uint32_t k = L[curLi]; int a = m[k];
        if (!a || solid[k]) { inList[k] = 0; idle[k] = 0; continue; }
        if (idle[k]) { L[curW++] = k; continue; }
        int a0 = a;
        int rem = k % (NX * NZ), z = rem / NX, x = rem % NX;
        if (y > 0 && open(x, y - 1, z)) {
          // free fall: through up to 4 empty cells in one step (~4.8 m/s), so poured water lands instead of hanging
          uint32_t j = k - NX * NZ; int d = 1;
          while (d < 4 && y - d > 0 && m[j] == 0 && open(x, y - d - 1, z) && m[j - NX * NZ] == 0) { j -= NX * NZ; d++; }
          int mv = std::min(a, 255 - m[j]); if (mv > 0) { m[j] += mv; a -= mv; touch(j); wake(j); curMoved += mv; }
        }
        if (a > 0) {
          static const int H[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
          for (int h = 0; h < 4; h++) {
            int hh = flip ? 3 - h : h, X = x + H[hh][0], Z = z + H[hh][1]; if (!open(X, y, Z)) continue;
            uint32_t j = i(X, y, Z); int diff = a - m[j];
            // a cell that can still fall drains faster (keeps streams thin)
            int fl = (y > 0 && open(X, y - 1, Z) && m[j - NX * NZ] < 255) ? diff / 2 : diff / 5;
            if (fl > 0) { m[j] += fl; a -= fl; touch(j); wake(j); curMoved += fl; }
          }
        }
        m[k] = (uint8_t)a; if (a != a0) { layerDirty[y] = 1; markCol(k); }
        if (!a) { inList[k] = 0; wake(k); continue; }
        if (a == a0) idle[k] = 1; else wake(k);
        L[curW++] = k;
      }
      L.resize(curW); curLi = 0; curW = 0;
    }
    if (curMoved) dirty = true;
    curY = -1; return true;
  }

  // refresh the heightfield for the columns that changed. Each search starts at the old top (or the highest cell
  // touched since) and walks a cell or two, so a flood costs about one probe per changed column.
  bool updateSurface() {
    const size_t L = (size_t)NX * NZ; surfZ0 = NZ; surfZ1 = -1;
    bool full = allCols;
    if (allCols) {   // only columns that hold water can have a surface: start from the water lists, not all N cells
      allCols = false; colList.clear(); std::fill(colMark.begin(), colMark.end(), 0); std::fill(colHint.begin(), colHint.end(), (int16_t)-1);
      std::fill(surfH.begin(), surfH.end(), -1.f); std::fill(topY.begin(), topY.end(), (int16_t)-1);
      for (auto& Ly : layer) for (uint32_t k : Ly) if (m[k]) markCol(k);
    }
    if (full) { surfZ0 = 0; surfZ1 = NZ - 1; }
    if (colList.empty()) { if (full) surfVer++; return full; }
    for (uint32_t c : colList) {
      colMark[c] = 0;
      int old = topY[c], y = old, hint = colHint[c]; colHint[c] = -1;
      auto W = [&](int yy) { return m[c + (size_t)yy * L] != 0; };
      if (y >= 0 && W(y)) { while (y + 1 < NY && W(y + 1)) y++; }          // the resting body rose (or something landed on it)
      else if (y >= 0) { while (y >= 0 && !W(y)) y--; }                    // it drained
      if (y < 0 && hint >= 0) {
        // no body yet: scan down from the highest touched cell for water that rests on solid ground (falling water does not count)
        int top = -1; y = -1;
        for (int yy = std::min(hint, NY - 1); yy >= 0; yy--) {
          size_t k = c + (size_t)yy * L;
          if (m[k]) { if (top < 0) top = yy; if (yy == 0) { y = top; break; } }
          else { if (top >= 0 && solid[k]) { y = top; break; } top = -1; }
        }
      }
      topY[c] = (int16_t)y;
      if (y != old) { int a = std::max(0, std::min(y, old)), b = std::min(NY - 1, std::max(y, old) + 1); for (int q = a; q <= b; q++) layerDirty[q] = 1; }   // cells moved between mesh and heightfield
      float h = y >= 0 ? float((y + m[c + (size_t)y * L] / 255.0) * PS) : -1.f;
      if (h != surfH[c]) { surfH[c] = h; int z = (int)(c / NX); surfZ0 = std::min(surfZ0, z); surfZ1 = std::max(surfZ1, z); }
    }
    colList.clear();
    if (full) { surfZ0 = 0; surfZ1 = NZ - 1; }
    if (surfZ1 < surfZ0) return false;
    surfVer++; return true;
  }

  // ---- surface mesh (world metres, pos3 + normal3), corner heights averaged for a smooth surface
  std::vector<float> mesh; uint64_t meshVer = 0;
  float hgt(int x, int y, int z) const {   // water surface height of a cell in this layer (bottom when empty)
    size_t k = i(x, y, z); return float((y + m[k] / 255.0) * PS);
  }
  // rebuilds the layers that changed (and their neighbours, whose faces depend on them) on every thread, then
  // concatenates. Flat runs of surface along x become one quad: a settled flood is a few thousand quads, not 170k.
  bool anyLayerDirty() const { for (uint8_t d : layerDirty) if (d) return true; return false; }
  std::vector<uint8_t> layerNeed;   // layers whose mesh is stale (a layer's faces depend on the layers above and below)
  // rebuilds stale layers on every thread until budgetMs is spent; the rest wait for the next call. Returns true when
  // the mesh is fully current. Flat runs of surface along x become one quad, so a settled flood is a few thousand quads.
  std::vector<int> passTodo; size_t passAt = 0;   // a mesh pass in progress: published only when every layer in it is done
  bool buildMesh(double budgetMs = 1e9) {
    auto t0 = std::chrono::steady_clock::now();
    if ((int)layerNeed.size() != NY) layerNeed.assign(NY, 1);
    if (passAt >= passTodo.size()) {   // start a new pass from everything that went stale since the last one
      for (int y = 0; y < NY; y++) if (layerDirty[y]) { layerDirty[y] = 0; layerNeed[y] = 1; if (y > 0) layerNeed[y - 1] = 1; if (y + 1 < NY) layerNeed[y + 1] = 1; }
      passTodo.clear(); passAt = 0; for (int y = 0; y < NY; y++) if (layerNeed[y]) { passTodo.push_back(y); layerNeed[y] = 0; }
      if (passTodo.empty()) { dirty = false; return true; }
    }
    int nt = jobs().nthreads;
    while (passAt < passTodo.size()) {
      size_t e = std::min(passTodo.size(), passAt + (size_t)nt);
      jobs().parallel_for((int)(e - passAt), [&](int t, int) { int y = passTodo[passAt + t]; buildLayer(y, layerMesh[y]); });
      passAt = e;
      if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > budgetMs) break;
    }
    if (passAt < passTodo.size()) return false;
    size_t tot = 0; for (auto& L : layerMesh) tot += L.size();
    mesh.clear(); mesh.reserve(tot); for (auto& L : layerMesh) mesh.insert(mesh.end(), L.begin(), L.end()); meshVer++;
    dirty = false; return true;
  }
  void buildLayer(int y, std::vector<float>& out) {
    out.clear();
    auto quad = [&](V3 a, V3 b, V3 c, V3 d, V3 n) {
      V3 v[6] = { a, b, c, a, c, d };
      for (auto& p : v) { out.push_back((float)(p.x + O.x)); out.push_back((float)(p.y + O.y)); out.push_back((float)(p.z + O.z)); out.push_back((float)n.x); out.push_back((float)n.y); out.push_back((float)n.z); }
    };
    struct Flat { int x, z; float h; };
    std::vector<Flat> flats;
    for (uint32_t k : layer[y]) {
      if (!m[k]) continue;
      int rem = k % (NX * NZ), z = rem / NX, x = rem % NX;
      if (!topY.empty() && y <= topY[rem]) continue;   // resting water: drawn by the GPU heightfield
      if (m[k] == 255 && y + 1 < NY && (solid[k + NX * NZ] || m[k + NX * NZ]) && x > 0 && z > 0 && x < NX - 1 && z < NZ - 1 && (solid[k - 1] || m[k - 1]) && (solid[k + 1] || m[k + 1]) && (solid[k - NX] || m[k - NX]) && (solid[k + NX] || m[k + NX]) && (y == 0 || solid[k - NX * NZ] || m[k - NX * NZ] == 255)) continue;   // buried cell: no visible faces
      bool topOpen = y + 1 >= NY || (!solid[k + NX * NZ] && m[k + NX * NZ] == 0);
      auto cornerH = [&](int cx, int cz) {   // corner (cx, cz) of the grid lines
        float s = 0; int c = 0;
        for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) {
          int X = cx + dx, Z = cz + dz; if (X < 0 || Z < 0 || X >= NX || Z >= NZ) continue; size_t j = i(X, y, Z);
          if (solid[j]) continue;
          if (m[j] && y + 1 < NY && m[j + NX * NZ]) { s += float((y + 1) * PS); c++; continue; }   // full column continues up
          s += hgt(X, y, Z); c++;
        }
        return c ? s / c : hgt(x, y, z);
      };
      double x0 = x * PS, x1 = x0 + PS, z0 = z * PS, z1 = z0 + PS, yb = y * PS;
      float h00 = cornerH(x, z), h10 = cornerH(x + 1, z), h11 = cornerH(x + 1, z + 1), h01 = cornerH(x, z + 1);
      if (topOpen) {
        const float eps = 0.0004f;   // 0.4 mm: below anything visible on a 2 cm cell
        float hmax = std::max(std::max(h00, h10), std::max(h11, h01)), hmin = std::min(std::min(h00, h10), std::min(h11, h01));
        if (hmax - hmin < eps) flats.push_back({ x, z, (h00 + h10 + h11 + h01) * 0.25f });
        else {
          V3 a = v3(x0, h00, z0), b = v3(x0, h01, z1), c = v3(x1, h11, z1), d = v3(x1, h10, z0);
          V3 n = cross(b - a, d - a) + cross(d - c, b - c); double nl = len(n); n = nl > 1e-12 ? n * (1 / nl) : v3(0, 1, 0);
          quad(a, b, c, d, n);
        }
      }
      if (y > 0 && open(x, y - 1, z) && m[k - NX * NZ] < 255) quad(v3(x0, yb, z0), v3(x1, yb, z0), v3(x1, yb, z1), v3(x0, yb, z1), v3(0, -1, 0));
      auto side = [&](int X, int Z, V3 a, V3 b, float ha, float hb, V3 n) {
        if (X < 0 || Z < 0 || X >= NX || Z >= NZ) return; size_t j = i(X, y, Z); if (solid[j] || m[j]) return;
        if (!topOpen) { ha = hb = float(yb + PS); }
        quad(v3(a.x, yb, a.z), v3(b.x, yb, b.z), v3(b.x, hb, b.z), v3(a.x, ha, a.z), n);
      };
      side(x - 1, z, v3(x0, 0, z0), v3(x0, 0, z1), h00, h01, v3(-1, 0, 0));
      side(x + 1, z, v3(x1, 0, z1), v3(x1, 0, z0), h11, h10, v3(1, 0, 0));
      side(x, z - 1, v3(x1, 0, z0), v3(x0, 0, z0), h10, h00, v3(0, 0, -1));
      side(x, z + 1, v3(x0, 0, z1), v3(x1, 0, z1), h01, h11, v3(0, 0, 1));
    }
    // flat top faces: sort into rows and merge neighbours of (nearly) equal height into one quad per run
    std::sort(flats.begin(), flats.end(), [](const Flat& a, const Flat& b) { return a.z != b.z ? a.z < b.z : a.x < b.x; });
    for (size_t r = 0; r < flats.size();) {
      size_t e = r + 1; float h = flats[r].h;
      while (e < flats.size() && flats[e].z == flats[r].z && flats[e].x == flats[e - 1].x + 1 && std::fabs(flats[e].h - h) < 0.0004f) e++;
      double x0 = flats[r].x * PS, x1 = (flats[e - 1].x + 1) * PS, z0 = flats[r].z * PS, z1 = z0 + PS;
      quad(v3(x0, h, z0), v3(x0, h, z1), v3(x1, h, z1), v3(x1, h, z0), v3(0, 1, 0));
      r = e;
    }
  }
};
