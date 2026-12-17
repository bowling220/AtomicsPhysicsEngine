// AtomicsVoxelEngine native — Surface Nets over binary occupancy (same algorithm as the web build).
// Positions come from a [1,2,1] blurred field (keeps 1-voxel features). Normals come from a wider
// [1,4,6,4,1] field so gentle slopes shade smoothly instead of showing every voxel terrace; where the
// wide field is flat (thin features) the narrow gradient is used. Vertex colour: the solid corner closest
// to the surface, so the top layer (grass) wins over what lies beneath (dirt).
// Thread-safe: all scratch is thread_local, so chunks mesh in parallel.
// Vertex (12 B): u16 x,y,z ((p+1)*1024, chunk-relative), u16 material, i32 normal 10:10:10:2.
#pragma once
#include "voxelgrid.h"
#include <array>
#include <algorithm>

struct MeshData { std::vector<uint8_t> v; std::vector<uint16_t> idx; int nv = 0; };

namespace sn {
constexpr int AP = 3, P = CS + 2 * AP, P2 = P * P, F = CS + 2, F2 = F * F, VM = CS + 1, VM2 = VM * VM;

inline int fillPadded(const VoxelGrid& g, int cx, int cy, int cz, float* occ) {
  std::fill(occ, occ + P * P * P, 0.f);
  int cnt = 0;
  for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
    uint8_t s = g.chunkState(cx + dx, cy + dy, cz + dz); if (s == EMPTY) continue;
    int x0 = std::max(0, dx * CS + AP), x1 = std::min(P, dx * CS + CS + AP), y0 = std::max(0, dy * CS + AP), y1 = std::min(P, dy * CS + CS + AP), z0 = std::max(0, dz * CS + AP), z1 = std::min(P, dz * CS + CS + AP);
    if (s == SOLID) {
      for (int z = z0; z < z1; z++) for (int y = y0; y < y1; y++) { float* r = occ + (z * P + y) * P; for (int x = x0; x < x1; x++) r[x] = 1; }
      cnt += (x1 - x0) * (y1 - y0) * (z1 - z0); continue;
    }
    const auto& words = g.ch[g.slotOf(cx + dx, cy + dy, cz + dz)]->occ;
    for (int z = z0; z < z1; z++) for (int y = y0; y < y1; y++) {
      uint32_t w = words[((y - AP - dy * CS) & 31) | (((z - AP - dz * CS) & 31) << 5)]; if (!w) continue;
      float* r = occ + (z * P + y) * P;
      for (int x = x0; x < x1; x++) { int b = (w >> ((x - AP - dx * CS) & 31)) & 1; r[x] = (float)b; cnt += b; }
    }
  }
  return cnt;
}
// LOD: the padded cube samples stride^3 voxel blocks (solid if any voxel is), starting at voxel (bx,by,bz)
inline int fillPaddedLod(const VoxelGrid& g, int bx, int by, int bz, int s, float* occ) {
  int cnt = 0;
  for (int z = 0; z < P; z++) for (int y = 0; y < P; y++) for (int x = 0; x < P; x++) {
    int vx = bx + (x - AP) * s, vy = by + (y - AP) * s, vz = bz + (z - AP) * s;
    int o = 0;
    uint8_t st = g.chunkState(vx >> 5, vy >> 5, vz >> 5);        // blocks never straddle chunks (s divides 32)
    if (st == SOLID) o = 1;
    else if (st == MIXED) { for (int k = 0; k < s && !o; k++) for (int j = 0; j < s && !o; j++) for (int i = 0; i < s && !o; i++) o = g.isOcc(vx + i, vy + j, vz + k); }
    occ[(z * P + y) * P + x] = (float)o; cnt += o;
  }
  return cnt;
}
inline uint8_t lodMat(const VoxelGrid& g, int vx, int vy, int vz, int s) {
  for (int j = s - 1; j >= 0; j--) for (int k = 0; k < s; k++) for (int i = 0; i < s; i++) { uint8_t m = g.getMat(vx + i, vy + j, vz + k); if (m) return m; }
  return 0;
}
// separable [1,2,1]/4 blur over the padded cube (border rows are left as garbage and never read)
inline void blur3(const float* in, float* out, float* ta, float* tb) {
  for (int z = 0; z < P; z++) for (int y = 0; y < P; y++) { int r = (z * P + y) * P; for (int x = 1; x < P - 1; x++) ta[r + x] = (in[r + x - 1] + 2 * in[r + x] + in[r + x + 1]) * 0.25f; }
  for (int z = 0; z < P; z++) for (int y = 1; y < P - 1; y++) { int r = (z * P + y) * P; for (int x = 1; x < P - 1; x++) tb[r + x] = (ta[r + x - P] + 2 * ta[r + x] + ta[r + x + P]) * 0.25f; }
  for (int z = 1; z < P - 1; z++) for (int y = 1; y < P - 1; y++) { int r = (z * P + y) * P; for (int x = 1; x < P - 1; x++) out[r + x] = (tb[r + x - P2] + 2 * tb[r + x] + tb[r + x + P2]) * 0.25f; }
}

// stride 1: chunk (cx,cy,cz). stride s > 1: a LOD cell covering s^3 chunks starting at chunk (cx,cy,cz), 32^3 samples
inline float cubeness = 0;
// voxel boxes [x0,y0,z0,x1,y1,z1) whose voxels of material hideMat are solid for physics but not meshed (window glass)
inline std::vector<std::array<int, 6>> hideBoxes; inline uint8_t hideMat = 63;   // 0 smooth surface nets .. 1 blocky cubes
inline bool meshChunk(const VoxelGrid& g, int cx, int cy, int cz, MeshData& out, int stride = 1) {
  thread_local std::vector<float> occ(P * P * P), ta(P * P * P), tb(P * P * P), nb(P * P * P), wb(P * P * P), fld(F * F * F), fwd(F * F * F);
  thread_local std::vector<int> vmap(VM * VM * VM);
  out.v.clear(); out.idx.clear(); out.nv = 0;
  int bx = cx * CS, by = cy * CS, bz = cz * CS;
  int cnt = stride == 1 ? fillPadded(g, cx, cy, cz, occ.data()) : fillPaddedLod(g, bx, by, bz, stride, occ.data());
  if (stride == 1) for (auto& hb : hideBoxes) {
    int x0 = std::max(hb[0], bx - AP), y0 = std::max(hb[1], by - AP), z0 = std::max(hb[2], bz - AP);
    int x1 = std::min(hb[3], bx - AP + P), y1 = std::min(hb[4], by - AP + P), z1 = std::min(hb[5], bz - AP + P);
    for (int z = z0; z < z1; z++) for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
      if (g.getMat(x, y, z) == hideMat) { float& o = occ[((z - bz + AP) * P + (y - by + AP)) * P + (x - bx + AP)]; if (o > 0) { o = 0; cnt--; } }
  }
  if (cnt == 0 || cnt == P * P * P) return false;
  blur3(occ.data(), nb.data(), ta.data(), tb.data());   // narrow: positions
  blur3(nb.data(), wb.data(), ta.data(), tb.data());    // wide: normals
  // field index f <-> voxel f-1 <-> padded index f-1+AP
  for (int z = 0; z < F; z++) for (int y = 0; y < F; y++) {
    int pr = ((z - 1 + AP) * P + (y - 1 + AP)) * P + (AP - 1), fr = (z * F + y) * F;
    for (int x = 0; x < F; x++) { fld[fr + x] = nb[pr + x] - 0.5f; fwd[fr + x] = wb[pr + x] - 0.5f; }
  }
  static const int E[24] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 2, 1, 3, 4, 6, 5, 7, 0, 4, 1, 5, 2, 6, 3, 7 };
  int nv = 0; float cv[8], cw[8];
  for (int k = -1; k < CS; k++) for (int j = -1; j < CS; j++) for (int i = -1; i < CS; i++) {
    int vi = (i + 1) + VM * ((j + 1) + VM * (k + 1)), fi = (i + 1) + F * ((j + 1) + F * (k + 1));
    cv[0] = fld[fi]; cv[1] = fld[fi + 1]; cv[2] = fld[fi + F]; cv[3] = fld[fi + F + 1];
    cv[4] = fld[fi + F2]; cv[5] = fld[fi + F2 + 1]; cv[6] = fld[fi + F2 + F]; cv[7] = fld[fi + F2 + F + 1];
    int mask = 0; for (int c = 0; c < 8; c++) if (cv[c] > 0) mask |= 1 << c;
    if (mask == 0 || mask == 255) { vmap[vi] = -1; continue; }
    cw[0] = fwd[fi]; cw[1] = fwd[fi + 1]; cw[2] = fwd[fi + F]; cw[3] = fwd[fi + F + 1];
    cw[4] = fwd[fi + F2]; cw[5] = fwd[fi + F2 + 1]; cw[6] = fwd[fi + F2 + F]; cw[7] = fwd[fi + F2 + F + 1];
    float sx = 0, sy = 0, sz = 0; int ne = 0;
    for (int e = 0; e < 24; e += 2) {
      int a = E[e], b = E[e + 1]; float fa = cv[a], fb = cv[b];
      if ((fa > 0) == (fb > 0)) continue;
      float t = fa / (fa - fb); int ax = a & 1, ay = (a >> 1) & 1, az = (a >> 2) & 1;
      sx += ax + ((b & 1) - ax) * t; sy += ay + (((b >> 1) & 1) - ay) * t; sz += az + (((b >> 2) & 1) - az) * t; ne++;
    }
    float u = sx / ne, v = sy / ne, w = sz / ne;
    auto grad = [&](const float* q, float& gx, float& gy, float& gz) {
      gx = (1 - v) * (1 - w) * (q[1] - q[0]) + v * (1 - w) * (q[3] - q[2]) + (1 - v) * w * (q[5] - q[4]) + v * w * (q[7] - q[6]);
      gy = (1 - u) * (1 - w) * (q[2] - q[0]) + u * (1 - w) * (q[3] - q[1]) + (1 - u) * w * (q[6] - q[4]) + u * w * (q[7] - q[5]);
      gz = (1 - u) * (1 - v) * (q[4] - q[0]) + u * (1 - v) * (q[5] - q[1]) + (1 - u) * v * (q[6] - q[2]) + u * v * (q[7] - q[3]);
    };
    float gx, gy, gz, hx, hy, hz; grad(cw, gx, gy, gz); grad(cv, hx, hy, hz);
    float wl = std::sqrt(gx * gx + gy * gy + gz * gz), nl = std::sqrt(hx * hx + hy * hy + hz * hz);
    // wide normal when it is well defined and agrees with the local surface, narrow otherwise
    bool wide = wl > 0.08f && nl > 1e-8f && (gx * hx + gy * hy + gz * hz) > 0.3f * wl * nl;
    if (!wide) { gx = hx; gy = hy; gz = hz; wl = nl; }
    else {
      // slide the vertex onto the wide field's iso-surface (one Newton step, clamped to the cube): removes the
      // 1-voxel terracing of gentle slopes while thin features (where the wide field is weak) keep the narrow position
      float fw = ((cw[0] * (1 - u) + cw[1] * u) * (1 - v) + (cw[2] * (1 - u) + cw[3] * u) * v) * (1 - w) + ((cw[4] * (1 - u) + cw[5] * u) * (1 - v) + (cw[6] * (1 - u) + cw[7] * u) * v) * w;
      if (std::fabs(fw) < 0.2f) {
        float k = -fw / (wl * wl);
        u = std::clamp(u + gx * k, 0.02f, 0.98f); v = std::clamp(v + gy * k, 0.02f, 0.98f); w = std::clamp(w + gz * k, 0.02f, 0.98f);
      }
    }
    float nx = 0, ny = 1, nz = 0;
    if (wl > 1e-8f) { nx = -gx / wl; ny = -gy / wl; nz = -gz / wl; }
    if (cubeness > 0) {   // blocky look: vertex toward the cell centre, normal toward the dominant axis
      float c = cubeness; u += (0.5f - u) * c; v += (0.5f - v) * c; w += (0.5f - w) * c;
      float ax = std::fabs(nx), ay = std::fabs(ny), az = std::fabs(nz), m = std::max(ax, std::max(ay, az)); float sx = 0, sy = 0, sz = 0;
      if (ax == m) sx = nx < 0 ? -1.f : 1.f; else if (ay == m) sy = ny < 0 ? -1.f : 1.f; else sz = nz < 0 ? -1.f : 1.f;
      nx += (sx - nx) * c; ny += (sy - ny) * c; nz += (sz - nz) * c; float l = std::sqrt(nx * nx + ny * ny + nz * nz); if (l > 1e-8f) { nx /= l; ny /= l; nz /= l; }
    }
    // colour: the solid corner nearest the surface (smallest positive field)
    int mat = 0; float best = 1e9f;
    for (int c = 0; c < 8; c++) {
      int ox = i + (c & 1), oy = j + ((c >> 1) & 1), oz = k + ((c >> 2) & 1);
      if (occ[(ox + AP) + P * ((oy + AP) + P * (oz + AP))] > 0 && cv[c] < best) { best = cv[c]; mat = c + 1; }
    }
    if (mat && stride > 1) { int c = mat - 1; mat = lodMat(g, bx + (i + (c & 1)) * stride, by + (j + ((c >> 1) & 1)) * stride, bz + (k + ((c >> 2) & 1)) * stride, stride); if (!mat) mat = 1; }
    else if (mat) { int c = mat - 1; mat = g.getMat(bx + i + (c & 1), by + j + ((c >> 1) & 1), bz + k + ((c >> 2) & 1)); }
    else { for (int dz = -1; dz <= 2 && !mat; dz++) for (int dy = -1; dy <= 2 && !mat; dy++) for (int dx = -1; dx <= 2 && !mat; dx++) mat = g.getMat(bx + i + dx, by + j + dy, bz + k + dz); if (!mat) mat = 1; }
    out.v.resize((nv + 1) * 12);
    uint16_t* p16 = (uint16_t*)(out.v.data() + nv * 12);
    p16[0] = (uint16_t)std::lround((i + u + 1.5f) * 1024); p16[1] = (uint16_t)std::lround((j + v + 1.5f) * 1024); p16[2] = (uint16_t)std::lround((k + w + 1.5f) * 1024); p16[3] = (uint16_t)mat;
    int32_t pn = (std::lround(nx * 511) & 1023) | ((std::lround(ny * 511) & 1023) << 10) | ((std::lround(nz * 511) & 1023) << 20);
    memcpy(out.v.data() + nv * 12 + 8, &pn, 4);
    vmap[vi] = nv++;
  }
  if (!nv) return false;
  for (int axis = 0; axis < 3; axis++) {
    int ua = (axis + 1) % 3, va = (axis + 2) % 3; int eF = axis == 0 ? 1 : axis == 1 ? F : F2;
    int dU = ua == 0 ? 1 : ua == 1 ? VM : VM2, dV = va == 0 ? 1 : va == 1 ? VM : VM2;
    int p[3];
    for (p[2] = 0; p[2] < CS; p[2]++) for (p[1] = 0; p[1] < CS; p[1]++) for (p[0] = 0; p[0] < CS; p[0]++) {
      int fi = (p[0] + 1) + F * ((p[1] + 1) + F * (p[2] + 1)); float f0 = fld[fi], f1 = fld[fi + eF];
      if ((f0 > 0) == (f1 > 0)) continue;
      int c11 = (p[0] + 1) + VM * ((p[1] + 1) + VM * (p[2] + 1));
      int v00 = vmap[c11 - dU - dV], v10 = vmap[c11 - dV], v11 = vmap[c11], v01 = vmap[c11 - dU];
      if (v00 < 0 || v10 < 0 || v11 < 0 || v01 < 0) continue;
      if (f0 > 0) { uint16_t q[6] = { (uint16_t)v00, (uint16_t)v10, (uint16_t)v11, (uint16_t)v00, (uint16_t)v11, (uint16_t)v01 }; out.idx.insert(out.idx.end(), q, q + 6); }
      else { uint16_t q[6] = { (uint16_t)v00, (uint16_t)v11, (uint16_t)v10, (uint16_t)v00, (uint16_t)v01, (uint16_t)v11 }; out.idx.insert(out.idx.end(), q, q + 6); }
    }
  }
  out.nv = nv;
  return !out.idx.empty();
}
}  // namespace sn
