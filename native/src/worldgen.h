// AtomicsVoxelEngine native — procedural, seeded, streamed terrain.
// Everything is a pure function of (seed, world position), so columns can be generated in any order, on any
// thread, and always agree at their borders. Heights are in metres; voxels are VS metres.
#pragma once
#include "voxelgrid.h"
#include "groundedit.h"
#include "scale.h"
#include <cstdint>
#include <cmath>
#include <vector>
#include <algorithm>

namespace wg {

enum : uint8_t { M_SAND = 23, M_WETSAND = 24, M_GRASS = 25, M_SOIL = 26, M_STONE = 27, M_GRAVEL = 34,
  M_GRASS_LUSH = 35, M_GRASS_DRY = 36, M_GRASS_DARK = 37, M_DIRT = 38, M_ROCK = 39, M_ROCK_DARK = 40, M_SNOW = 41,
  M_SEABED = 42, M_FOREST_FLOOR = 43, M_GRASS_FLOWER = 54 };

inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
inline uint32_t hash3(int a, int b, uint32_t seed) { return hash32((uint32_t)a * 0x9E3779B1u ^ hash32((uint32_t)b * 0x85EBCA77u ^ seed)); }
inline double rnd01(uint32_t h) { return (h >> 8) * (1.0 / 16777216.0); }

// 2D simplex noise (Gustavson), gradients picked by a seeded hash -> [-1, 1]
inline double simplex(double x, double y, uint32_t seed) {
  const double F2 = 0.36602540378, G2 = 0.21132486540;
  double s = (x + y) * F2; int i = (int)std::floor(x + s), j = (int)std::floor(y + s);
  double t = (i + j) * G2, x0 = x - (i - t), y0 = y - (j - t);
  int i1 = x0 > y0 ? 1 : 0, j1 = 1 - i1;
  double x1 = x0 - i1 + G2, y1 = y0 - j1 + G2, x2 = x0 - 1 + 2 * G2, y2 = y0 - 1 + 2 * G2;
  static const double GX[8] = { 1, -1, 1, -1, 0.7071, -0.7071, 0.7071, -0.7071 }, GY[8] = { 0.7071, 0.7071, -0.7071, -0.7071, 1, 1, -1, -1 };
  auto corner = [&](double dx, double dy, int a, int b) {
    double tt = 0.5 - dx * dx - dy * dy; if (tt <= 0) return 0.0;
    uint32_t g = hash3(a, b, seed) & 7; tt *= tt; return tt * tt * (GX[g] * dx + GY[g] * dy);
  };
  return 70.0 * (corner(x0, y0, i, j) + corner(x1, y1, i + i1, j + j1) + corner(x2, y2, i + 1, j + 1));
}
inline double fbm(double x, double y, int oct, uint32_t seed, double lac = 2.03, double gain = 0.5) {
  double a = 1, s = 0, n = 0;
  for (int o = 0; o < oct; o++) { s += a * simplex(x, y, seed + o * 1013u); n += a; a *= gain; x *= lac; y *= lac; x += 17.3; y -= 9.1; }
  return s / n;
}
inline double smooth(double a, double b, double x) { double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

struct Params {
  uint32_t seed = 1;
  double heightM = 96;      // world height (vertical extent of the grid)
  double seaY = 30;         // sea level (m)
  double amp = 1;           // terrain amplitude scale (worlds with little height get gentler terrain)
  double trees = 0.08;      // tree / bush density multiplier (0 = none, 1 = normal, 2 = forest)
  void derive() { amp = std::clamp(heightM / 96.0, 0.15, 1.0); seaY = 30 * amp + 0.5; }
};

// terrain height (m) and a few fields the surface materials need
struct Sample { double h, cont, mount, moist, temp; };
inline Sample sample(const Params& P, double x, double z) {
  uint32_t s = P.seed;
  double wx = x + 45 * fbm(x / 340.0, z / 340.0, 3, s + 11), wz = z + 45 * fbm(x / 340.0 + 31.7, z / 340.0 - 12.2, 3, s + 23);
  double cont = fbm(wx / 1150.0, wz / 1150.0, 5, s + 101) * 0.85 + 0.17;           // > 0 land
  double A = P.amp;
  Sample o{}; o.cont = cont;
  double h;
  if (cont < 0) h = P.seaY + std::max(cont, -0.6) * 32 * A - 0.4;                   // sea floor
  else {
    double land = smooth(0.0, 0.10, cont);                                         // beach ramp
    h = P.seaY - 0.4 + land * 1.6 * A + std::pow(std::max(0.0, cont - 0.05), 1.15) * 22 * A;
    h += fbm(wx / 150.0, wz / 150.0, 4, s + 202) * 5.5 * A * smooth(0.02, 0.2, cont);
    h += fbm(wx / 38.0, wz / 38.0, 2, s + 303) * 0.7 * A * land;
    double mreg = smooth(0.15, 0.55, fbm(x / 950.0, z / 950.0, 3, s + 404) + cont * 0.6);
    double ridge = 1 - std::fabs(fbm(wx / 230.0, wz / 230.0, 5, s + 505));
    o.mount = mreg;
    h += mreg * std::pow(ridge, 2.6) * 46 * A * smooth(0.05, 0.3, cont);
  }
  o.h = h;
  o.moist = fbm(x / 520.0 + 77, z / 520.0 - 31, 3, s + 606);
  o.temp = fbm(x / 800.0 - 13, z / 800.0 + 59, 2, s + 707) - (h - P.seaY) / (60 * A);
  return o;
}
inline double baseAt(const Params& P, double x, double z) { return sample(P, x, z).h; }   // as generated
inline double heightAt(const Params& P, double x, double z) { return sample(P, x, z).h + groundedit::edits().at(x, z); }   // with what the player dug or piled

// small-scale colour patches so grass and rock do not read as one flat colour
inline double patch(const Params& P, double x, double z, double scale, uint32_t k) { return simplex(x / scale, z / scale, P.seed + k); }

// surface material for a voxel `d` voxels below the column top
inline uint8_t surfaceMat(const Params& P, const Sample& s, double slope, int d, double x, double z, int ix, int iz, int iy) {
  double above = s.h - P.seaY;
  double depthM = d * VS;
  uint32_t jit = hash3(ix * 7 + iy, iz * 13 - iy, P.seed + 999);
  if (above < 0.35 * P.amp + 0.2 && s.cont < 0.12) {                                  // beach and sea floor
    if (above < -0.25) return depthM < 0.3 ? (patch(P, x, z, 3.0, 5) > 0.3 ? M_GRAVEL : M_SEABED) : M_SAND;
    return depthM < 0.08 && above < 0.15 ? M_WETSAND : M_SAND;
  }
  bool rocky = slope > 1.05 || (s.mount > 0.35 && above > 22 * P.amp && slope > 0.55);
  if (rocky) return depthM > 0.6 ? M_ROCK : (patch(P, x, z, 4.0, 7) + (jit & 3) * 0.08 > 0.25) ? M_ROCK_DARK : M_ROCK;
  if (s.temp < -0.55 && above > 18 * P.amp) return depthM < 0.5 ? M_SNOW : M_ROCK;
  if (depthM > 0.12 + 0.5 * (1 - std::min(slope, 1.0))) return depthM > 1.6 ? M_STONE : (s.moist > 0.15 ? M_FOREST_FLOOR : M_DIRT);
  // grass shades by moisture, with noise patches and a little per-voxel jitter
  double m = s.moist + patch(P, x, z, 6.0, 9) * 0.30 + (((jit >> 4) & 15) - 7.5) * 0.035;   // jitter dithers shade borders
  if (m > 0.32) return M_GRASS_DARK;
  if (m < -0.30) return M_GRASS_DRY;
  if (patch(P, x, z, 1.7, 13) > 0.62 && (jit & 15) < 6) return M_GRASS_FLOWER;
  return (jit & 7) < 2 ? M_GRASS : M_GRASS_LUSH;
}

// Generate one chunk column (cx, cz) into `out` (ncy chunk builds). Pure function of the parameters.
inline void generateColumn(const Params& P, int ncy, int cx, int cz, std::vector<ChunkBuild>& out) {
  out.clear(); out.resize(ncy);
  const int B = CS + 2;                     // heights with a 1-voxel border for slopes
  thread_local std::vector<Sample> S, Cg; thread_local std::vector<int> H; thread_local std::vector<double> slope;
  thread_local std::vector<uint8_t> mat; thread_local std::vector<int> H0;
  S.resize(B * B); H.resize(B * B); H0.resize(B * B); slope.resize(CS * CS); mat.resize(CS3);
  int bx = cx * CS, bz = cz * CS;
  // the noise is sampled on a globally aligned coarse grid (~16 cm) and interpolated per voxel
  const int st = std::clamp((int)std::lround(0.16 / VS), 1, 16);
  int gx0 = floorDiv(bx - 1, st), gz0 = floorDiv(bz - 1, st), gx1 = floorDiv(bx + CS, st) + 1, gz1 = floorDiv(bz + CS, st) + 1;
  int GW = gx1 - gx0 + 1, GH = gz1 - gz0 + 1;
  Cg.resize((size_t)GW * GH);
  for (int k = 0; k < GH; k++) for (int i = 0; i < GW; i++) Cg[(size_t)k * GW + i] = sample(P, (gx0 + i) * st * VS, (gz0 + k) * st * VS);
  for (int k = 0; k < B; k++) for (int i = 0; i < B; i++) {
    int vx = bx + i - 1, vz = bz + k - 1;
    double fx = (vx + 0.5) / st - gx0, fz = (vz + 0.5) / st - gz0;
    int ix = std::min(GW - 2, std::max(0, (int)std::floor(fx))), iz = std::min(GH - 2, std::max(0, (int)std::floor(fz)));
    double u = fx - ix, w = fz - iz;
    const Sample &a = Cg[(size_t)iz * GW + ix], &b = Cg[(size_t)iz * GW + ix + 1], &c = Cg[(size_t)(iz + 1) * GW + ix], &d = Cg[(size_t)(iz + 1) * GW + ix + 1];
    auto L = [&](double Sample::*f) { return (a.*f * (1 - u) + b.*f * u) * (1 - w) + (c.*f * (1 - u) + d.*f * u) * w; };
    Sample& o = S[k * B + i]; o.h = L(&Sample::h); o.cont = L(&Sample::cont); o.mount = L(&Sample::mount); o.moist = L(&Sample::moist); o.temp = L(&Sample::temp);
    H0[k * B + i] = (int)std::floor(o.h / VS); H[k * B + i] = std::clamp((int)std::floor((o.h + groundedit::edits().at((vx + 0.5) * VS, (vz + 0.5) * VS)) / VS), 1, ncy * CS - 3);
  }
  int minTop = INT_MAX, maxTop = INT_MIN;
  for (int k = 0; k < CS; k++) for (int i = 0; i < CS; i++) {
    int c = (k + 1) * B + (i + 1);
    double gx = (S[c + 1].h - S[c - 1].h) / (2 * VS), gz = (S[c + B].h - S[c - B].h) / (2 * VS);
    slope[k * CS + i] = std::sqrt(gx * gx + gz * gz);
    minTop = std::min(minTop, std::min(H[c], H0[c])); maxTop = std::max(maxTop, H[c]);
  }
  // below this voxel y every column is plain stone (surface layers reach at most 2 m down)
  int stoneBelow = minTop - (int)std::ceil(2.0 / VS) - 1;
  for (int cy = 0; cy < ncy; cy++) {
    int y0 = cy * CS, y1 = y0 + CS;
    ChunkBuild& b = out[cy];
    if (y0 > maxTop) { b.state = EMPTY; continue; }
    if (y1 <= stoneBelow) { b.state = SOLID; b.solidMat = M_STONE; continue; }
    auto k = std::make_unique<Chunk>(); k->occ.assign(1024, 0);
    std::fill(mat.begin(), mat.end(), 0);
    for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
      int c = (lz + 1) * B + (lx + 1), top = H[c];
      int yEnd = std::min(y1 - 1, top);
      if (yEnd < y0) continue;
      double x = (bx + lx + 0.5) * VS, z = (bz + lz + 0.5) * VS;
      for (int y = y0; y <= yEnd; y++) {
        int ly = y - y0, d = H0[c] - y; if (d < 0) d = (int)(0.5 / VS);   // piled up: what lies half a metre down, no turf on it
        uint8_t m = y < stoneBelow ? M_STONE : surfaceMat(P, S[c], slope[lz * CS + lx], d, x, z, bx + lx, bz + lz, y);
        mat[(ly << 5 | lz << 10) | lx] = m;
        k->occ[ly | (lz << 5)] |= 1u << lx;
      }
    }
    encodeChunk(*k, mat.data(), b.state, b.solidMat);
    if (b.state == MIXED) b.chunk = std::move(k);
  }
}

}  // namespace wg
