// The planet for the processor: where you are on it in double precision, the same ground formulas as shaders/planetground.glsl (change
// both), the window of simulated ground that follows you, and the ground you changed, which is kept in a file.
#pragma once


namespace planet {
struct D3 { double x = 0, y = 0, z = 0; D3 operator+(D3 b) const { return { x + b.x, y + b.y, z + b.z }; } D3 operator-(D3 b) const { return { x - b.x, y - b.y, z - b.z }; } D3 operator*(double t) const { return { x * t, y * t, z * t }; } };
inline double dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 cross(D3 a, D3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline D3 unit(D3 a) { return a * (1 / std::sqrt(dot(a, a))); }
inline double step(double a, double b, double x) { double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

// Two bodies share these formulas: the planet (body 0) and its moon (body 1). R and FREQ belong to the one you are at; toBody() changes it
constexpr double RPLANET = 120000, RMOON = 31700, MOONUP = 2200, MOONWAY = RMOON / 0.015, MOONG = 1.62 / 9.81;   // MOONUP: moonAt in planetground.glsl. MOONWAY: metres between the two middles. MOONG: pull of the moon against the planet's
inline double R = RPLANET; inline int body = 0;
// worn: the land worn by water and weather, with rock formations (2026-12-18). Off only to compare with the land before it (Beach::old bit 64)
inline bool worn = true;
 constexpr int OCT = 24, CELLS = 768; constexpr double DX = 0.05, PI = 3.14159265358979323846;
// how often each octave of noise repeats in one radius. 0-6 hills, 7-10 bumps of 40 to 1.2 m, 11-14 materials, 15-20 clouds, 21 rivers, 22 coves, 23 mountain ridges
constexpr double FPLANET[OCT] = { 3, 6, 12, 24, 118, 257, 598, 3000, 10000, 25000, 100000, 720, 144, 42857, 16667, 14, 80, 161, 327, 660, 1330, 150, 330, 52 };
// the same for the moon (MF in planetground.glsl): 0-3 hills, 4-6 and 15-22 craters, 7-14 as many metres apart as on the planet
constexpr double FMOON[OCT] = { 3.52, 9.06, 24.4, 63.4, 1.585, 3.96, 9.9, 792.5, 2641.7, 6604, 26417, 191, 38, 11321, 4403, 24.77, 62.2, 154.6, 386.6, 960.6, 2438, 6096, 15095, 13.8 };
inline const double* FREQ = FPLANET;
constexpr uint32_t SEED[OCT] = { 0x5f3759dfu, 0xfd6ed398u, 0x9ba64d51u, 0x39ddc70au, 0xff049b4eu, 0x27c57884u, 0x417d0da2u, 0x5f3759d1u, 0x5f3759d2u, 0x5f3759d3u, 0x5f3759d4u, 0x5f3759e4u, 0x5f3671f4u, 0x318de8c0u, 0x741c15a2u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x2f1b3c77u, 0x66d1a9e3u, 0x39c5e1b7u };
inline uint32_t hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
inline double noise(int k, D3 n, D3* slope = nullptr) {
  const D3 v = n * FREQ[k]; const int x = (int)std::floor(v.x), y = (int)std::floor(v.y), z = (int)std::floor(v.z); const double u[3] = { v.x - x, v.y - y, v.z - z }; double w[3], r = 0;
  for (int i = 0; i < 3; i++) w[i] = u[i] * u[i] * u[i] * (u[i] * (6 * u[i] - 15) + 10);
  double dw[3], gx = 0, gy = 0, gz = 0; for (int i = 0; i < 3; i++) dw[i] = 30 * u[i] * u[i] * (u[i] - 1) * (u[i] - 1);
  for (int c = 0; c < 8; c++) {
    const int a = c & 1, b = c >> 1 & 1, d = c >> 2; const uint32_t h = hash(SEED[k] ^ hash(uint32_t(x + a) + 0x9e3779b9u) ^ hash(uint32_t(y + b) + 0x85ebca6bu) ^ hash(uint32_t(z + d) + 0xc2b2ae35u)); const double v = h * (2.0 / 4294967295.0) - 1, A = a ? w[0] : 1 - w[0], B = b ? w[1] : 1 - w[1], D = d ? w[2] : 1 - w[2];
    r += v * A * B * D; gx += v * (a ? dw[0] : -dw[0]) * B * D; gy += v * A * (b ? dw[1] : -dw[1]) * D; gz += v * A * B * (d ? dw[2] : -dw[2]);
  }
  if (slope) *slope = D3{ gx, gy, gz } * FREQ[k];
  return r;
}
// gullies: stripes that run down the slope, on the lattice of octave k (gully in shaders/planetground.glsl, the same sums)
inline double gully(int k, D3 n, D3 across, D3* slope) {
  const D3 v = n * FREQ[k]; const int x = (int)std::floor(v.x), y = (int)std::floor(v.y), z = (int)std::floor(v.z); const double u[3] = { v.x - x, v.y - y, v.z - z }; double w[3];
  for (int i = 0; i < 3; i++) w[i] = u[i] * u[i] * u[i] * (u[i] * (6 * u[i] - 15) + 10);
  const uint32_t s = SEED[k] ^ 0x6a09e667u; double r = 0; D3 dv; constexpr double TAU = 6.283185307179586;
  for (int c = 0; c < 8; c++) {
    const int a = c & 1, b = c >> 1 & 1, d = c >> 2; const uint32_t h = hash(s ^ hash(uint32_t(x + a) + 0x9e3779b9u) ^ hash(uint32_t(y + b) + 0x85ebca6bu) ^ hash(uint32_t(z + d) + 0xc2b2ae35u));
    const D3 q{ u[0] - a - (h & 1023) / 1023.0, u[1] - b - (h >> 10 & 1023) / 1023.0, u[2] - d - (h >> 20 & 1023) / 1023.0 }; const double wt = (a ? w[0] : 1 - w[0]) * (b ? w[1] : 1 - w[1]) * (d ? w[2] : 1 - w[2]), ph = TAU * dot(q, across);
    r += wt * std::cos(ph); dv = dv - across * (wt * std::sin(ph) * TAU * FREQ[k]);
  }
  if (slope) *slope = dv; return r;
}
// A waterfall: where a stream runs over a bluff into a river. n: the lip, f: the way the water falls, r: to its right, top: height of the
// bluff, run: metres from the lip to the middle of the river. At most one on each local map, found by findFall(). `falls` are the ones near you
struct Fall { D3 n, f, r; double top = 0, run = 0; bool is = false; }; inline std::vector<Fall> falls;
inline double smin(double a, double b, double k) { const double h = std::clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return b + (a - b) * h - k * h * (1 - h); }
// the ground round a waterfall (fallShape in planetground.glsl). u: metres down the stream from the lip, v: across, b1, b2: two octaves of bumps
inline double fallShape(double y, double u, double v, double b1, double b2, double top, double run) {
  const double uu = u - 0.016 * v * v + 1.3 * b1 + 0.45 * b2, side = 1 - step(15, 40, std::hypot(std::min(u, 0.0) * 0.8, v)), t = std::clamp(uu / 2.6, 0.0, 1.0);
  const double w = v + 0.9 * std::sin(std::min(u, 0.0) * 0.28), ground = std::max(y, top + 0.5 * b1 + 0.02 * std::max(-u, 0.0)), up = y + (ground - y) * side - 0.50 * step(2.1, 0.8, std::fabs(w)) * step(-22, -15, u) * side;
  const double a = std::hypot(u - std::clamp(u, 2.5, run), v), low = smin(y, -1.6 + 0.09 * std::max(0.0, a - 2.2) * std::max(0.0, a - 2.2), 0.6), prof = 1 - 0.56 * step(0, 0.34, t) - 0.44 * step(0.62, 1, t); return low + (up - low) * prof;
}
inline bool fallLocal(const Fall& q, D3 n, double& u, double& v) { const D3 d = n - q.n; if (dot(d, d) > (46 / R) * (46 / R)) return false; u = dot(d, q.f) * R; v = dot(d, q.r) * R; return true; }
inline double riverGate(D3 n) { return step(0.27, 0.41, 0.7 * noise(2, n) + 0.4 * noise(3, n)); }   // rivers run in some regions only
// the moon's ground (moonAt and craters in planetground.glsl)
inline double craters(int k, D3 n) {
  const D3 v = n * FREQ[k]; const double b[3] = { std::floor(v.x - 0.5), std::floor(v.y - 0.5), std::floor(v.z - 0.5) }, u[3] = { v.x - b[0], v.y - b[1], v.z - b[2] }; double r = 0; const int i[3] = { (int)b[0], (int)b[1], (int)b[2] };
  for (int c = 0; c < 8; c++) {
    const int o[3] = { c & 1, c >> 1 & 1, c >> 2 }; const uint32_t h = hash(SEED[k] ^ hash(uint32_t(i[0] + o[0]) + 0x9e3779b9u) ^ hash(uint32_t(i[1] + o[1]) + 0x85ebca6bu) ^ hash(uint32_t(i[2] + o[2]) + 0xc2b2ae35u)), g = hash(h + 0x9e3779b9u); if ((g & 255) > 150) continue;
    const double d[3] = { u[0] - o[0] - (h & 1023) / 1023.0, u[1] - o[1] - (h >> 10 & 1023) / 1023.0, u[2] - o[2] - (h >> 20 & 1023) / 1023.0 }, t = (g >> 8 & 1023) / 1023.0, age = 0.25 + 0.75 * (g >> 18 & 1023) / 1023.0, rr = 0.09 + 0.22 * t * t, s = (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / (rr * rr); if (s >= 2.56) continue;
    const double rad = rr * R / FREQ[k], big = step(400, 3000, rad), D = 0.28 + (0.13 - 0.28) * big, w = (2.56 - s) / 1.56; r += rad * age * (s < 1 ? (D + 0.06) * s - D + 0.07 * big * std::exp(-28 * s) : 0.06 * w * w);
  }
  return r;
}
inline double moonHeight(D3 n, bool broad) {
  static constexpr int C[11] = { 4, 5, 6, 15, 16, 17, 18, 19, 20, 21, 22 }; const double a = noise(0, n), b = noise(1, n), n2 = noise(2, n), n3 = noise(3, n), m = step(-0.06, 0.34, 0.50 * a + 0.50 * b + 0.34 * n2 + 0.17 * n3); double y = 260 * a + 130 * b + (55 * n2 + 18 * n3) * (1 - 0.7 * m) - 260 * m;
  for (int c = 0; c < (broad ? 7 : 11); c++) y += craters(C[c], n) * (c < 3 ? 1 - 0.75 * m : c < 5 ? 1 - 0.4 * m : 1); if (!broad) { const double A[4] = { 0.30, 0.09, 0.045, 0.012 }; for (int k = 0; k < 4; k++) y += A[k] * noise(7 + k, n); } return y + MOONUP;
}
// height of the untouched ground over the sea (m). broad: without the small bumps. bare: without waterfalls
inline double height(D3 n, bool broad = false, bool bare = false) {
  if (body) return moonHeight(n, broad);
  // g: slope of raw, og: of y, per radius, as o.g in earthAt; only the gullies use them
  constexpr double A[7] = { 170.667, 85.333, 42.667, 21.333, 28, 10, 3 }; double raw = 0, o[7]; D3 go[7], g; for (int k = 0; k < 7; k++) { raw += A[k] * (o[k] = noise(k, n, &go[k])); g = g + go[k] * A[k]; } double high = 0;
  { D3 gc; const double c = noise(22, n, &gc), q = std::sqrt(c * c + 0.01), cv = 9 * (0.33 - q), ex = std::exp(-raw * raw / 300); g = g * (1 - cv * ex * raw / 150) - gc * (9 * ex * c / q); raw += cv * ex; }   // coves
  const double v16 = raw * raw / 16, e = 1.2 * std::exp(-v16); double y = raw * (1 + e); D3 og = g * (1 + e * (1 - 2 * v16));
  double y0 = y; if (raw > 0) {
    { const double t = std::tanh(y / 8), ex = std::exp(std::min((raw - 90) / 15, 40.0)), k = 1 - t * t; y = 8 * t + 0.06 * raw + 7.5 * std::log(1 + ex) - 0.0185676 * std::exp(-2 * raw); og = og * k + g * (0.06 + 0.5 * ex / (1 + ex) + 0.0371352 * std::exp(-2 * raw)); }   // the last part: no step where land meets sea
    auto rise = [](double a, double b, double x, double& d) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); d = 6 * t * (1 - t) / (b - a); return t * t * (3 - 2 * t); };
    if (raw > 12) { const double w = 0.85 * o[3] + 0.35 * o[2]; const D3 wg = go[3] * 0.85 + go[2] * 0.35; double d1, d2; const double k1 = rise(-0.06, 0.50, w, d1), k2 = rise(12, 48, raw, d2), m = k1 * k2; if (m > 0) {   // mountains
      auto ridge = [](double v, D3 gv, D3& gr) { const double q = std::sqrt(v * v + 0.0025), r = 1 - q; gr = gv * (-2 * r * v / q); return r * r; }; D3 g23, ga, gb, gc, gd; const double n23 = noise(23, n, &g23);
      const double a = ridge(n23, g23, ga), b = ridge(o[4], go[4], gb), c = ridge(o[5], go[5], gc), d = ridge(o[6], go[6], gd), h = 30 + 520 * a + 290 * a * b + 120 * b * c + 46 * c * d + 14 * d;
      y += m * h; og = og + (ga * (520 + 290 * b) + gb * (290 * a + 120 * c) + gc * (120 * b + 46 * d) + gd * (46 * c + 14)) * m + (wg * (d1 * k2) + g * (k1 * d2)) * h; high = m; } }
    if (worn && raw > 8) { double ds; const double s = rise(8, 28, raw, ds), a = o[4] + 1, b = o[5] + 1, c = o[6] + 1, h = 26 * a * a + 10 * b * b + 3 * c * c; y += s * h; og = og + (go[4] * (52 * a) + go[5] * (20 * b) + go[6] * (6 * c)) * s + g * (h * ds); }   // hills on the plain (earthAt)
    if (worn) { constexpr int GK[4] = { 6, 7, 8, 9 }; constexpr double GA[4] = { 16.0, 5.0, 1.6, 0.5 }; const double amt = (0.35 + 0.65 * high) * (0.35 + 0.65 * step(-0.4, 0.4, noise(11, n)));   // gullies (earthAt)
      for (int i = 0; i < 4; i++) { const D3 gt = og - n * dot(og, n); const double sl = std::sqrt(dot(gt, gt)) / R, st = amt * step(6, 20, y) * step(0.08, 0.35, sl); if (st <= 0) continue;
        D3 gv; const double v = gully(GK[i], n, unit(cross(n, gt)), &gv), q = std::sqrt(v * v + 0.02); y += st * GA[i] * (0.5 - q); og = og - gv * (st * GA[i] * v / q); } }
    y0 = y;
    for (int i = 0; i < 1; i++) {      // riverAt
      if (y < -1.5 || y > 40) break; D3 g; const double v = noise(21 + i, n, &g), l = std::max(std::sqrt(dot(g, g)), 0.5 * FREQ[21 + i]), d = std::fabs(v) * R / l, over = std::max(0.0, y - 11), bed = -(i ? 0.5 : 1.1) + 0.35 * (std::sqrt(d * d + 9) - 3) + over * 1.1 + 30 * (1 - riverGate(n)), h = std::clamp(0.5 + 0.5 * (bed - y) / 0.8, 0.0, 1.0); y = bed + (y - bed) * h - 0.8 * h * (1 - h);
    }
  }
  if (raw > 0 && y0 < 7.2 && y > 1.2) { const double w = step(1.2, 3.0, y) * (1 - step(5.2, 7.2, y0)) * step(-0.30, 0.05, noise(3, n) - 0.6 * noise(2, n)); if (w > 0) { const double q = noise(7, n), r = 1 - std::sqrt(q * q + 0.004); y += w * (3.6 * r * r - 1.1); } }   // dunes
  if (!bare) for (const Fall& q : falls) { double u, v; if (fallLocal(q, n, u, v)) { y = fallShape(y, u, v, noise(9, n), noise(10, n), q.top, q.run); break; } }
  if (broad) return y; const double L = step(1, 6, y), B[4] = { 0.60 * L, 0.03 + 0.14 * L, 0.08, 0.015 + 0.01 * L };
  const double crag = 1 + 3.5 * high; for (int k = 0; k < 4; k++) y += B[k] * (k < 1 ? crag : 1) * noise(7 + k, n); return y;
}

// A flat chart that touches the globe. The globe is cut into about 1.2 km squares on the faces of a cube, and each has one chart, always
// the same, so ground that was dug is found again cell for cell.
struct Chart {
  D3 X, N, Z; uint64_t id = 0;
  static Chart of(D3 n) {
    const double a[3] = { std::fabs(n.x), std::fabs(n.y), std::fabs(n.z) }; const int ax = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2; const double v[3] = { n.x, n.y, n.z }, m = a[ax]; const int face = ax * 2 + (v[ax] < 0); const int M = body ? 51 : 192;   // squares of about 980 m on both
    auto bin = [&](double q) { return std::clamp((int)std::floor((std::atan(q) / (PI / 4) * 0.5 + 0.5) * M), 0, M - 1); }; const int i = bin(v[(ax + 1) % 3] / m), j = bin(v[(ax + 2) % 3] / m);
    double c[3]; c[ax] = v[ax] < 0 ? -1 : 1; c[(ax + 1) % 3] = std::tan(((i + 0.5) / M * 2 - 1) * PI / 4); c[(ax + 2) % 3] = std::tan(((j + 0.5) / M * 2 - 1) * PI / 4);
    Chart k; k.N = unit({ c[0], c[1], c[2] }); const D3 h = std::fabs(k.N.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 }; k.X = unit(h - k.N * dot(h, k.N)); k.Z = cross(k.X, k.N); k.id = uint64_t(face) << 32 | uint64_t(i) << 16 | uint64_t(j) | 1ull << 40 | uint64_t(body) << 41; return k;
  }
  D3 dir(double x, double z) const { return unit(N + X * (x / R) + Z * (z / R)); }
  void at(D3 n, double& x, double& z) const { const double q = R / dot(n, N); x = dot(n, X) * q; z = dot(n, Z) * q; }
  void axes(D3 n, D3& cx, D3& cz) const { cx = unit(X - n * dot(X, n)); cz = cross(cx, n); }   // the chart's axes, level where n is
};

// must match Planet in shaders/planet.glsl
struct Gpu {
  float X[3], R_, N[3], sea, Z[3], alt, cx[3], y0, cn[3], dark, cz[3], turn, cd[3], shift; int32_t win[4], old[4]; float ring[4], spot[4], from[4];
  int32_t I[24][3]; float F[24][3], f[24], D[6][3], kR[6], ph[6]; int32_t shNow[4], shNext[4]; float fall[4][12]; int32_t falls[4];
};
static_assert(sizeof(Gpu) == 7 * 16 + 5 * 16 + 24 * 28 + 6 * 20 + 32 + 208);

// The trees. Each stands in a square of 4.8 m of a grid on the faces of a cube, so it belongs to the globe and not to a chart. Those round
// you are kept in a ring of 256 x 256 squares; moving on, only new squares are worked out, the nearest first, a few hundred a frame.
struct Wood {
  static constexpr int M = 39000; int SIDE = 256; double reach = 590; struct Tree { int face = -1, i = 0, j = 0, kind = -1; D3 n; float y = 0, size = 1; }; std::vector<Tree> t; std::vector<std::pair<int, int>> order; int at[3] = { -1, 0, 0 }; size_t next = 0; bool dirty = true;
  static double density(D3 n, double y) {   // woodsAt in shaders/planetground.glsl
    const double m = (1 - step(0.05, 0.30, noise(1, n) + 0.45 * noise(3, n))) * step(7.0, 9.0, y) * (1 - step(170, 250, y)); return m <= 0 ? 0 : m * (0.0016 + 0.095 * step(0.26, 0.62, noise(5, n) + 0.5 * noise(6, n)));
  }
  void to(double m) { const double r = m > 560 ? m + 40 : 590; const int side = r > 590 ? 512 : 256; if (r == reach && side == SIDE) return; reach = r; SIDE = side; t.clear(); order.clear(); at[0] = -1; next = 0; dirty = true; }   // how far trees are wanted
  void update(D3 n, int budget) {
    if (t.empty()) { t.resize(SIDE * SIDE); const int q = std::min(SIDE / 2 - 6, int(reach / 4.8) + 1); for (int z = -q; z <= q; z++) for (int x = -q; x <= q; x++) if (x * x + z * z <= q * q) order.push_back({ x, z }); std::sort(order.begin(), order.end(), [](auto a, auto b) { return a.first * a.first + a.second * a.second < b.first * b.first + b.second * b.second; }); }
    const double a[3] = { std::fabs(n.x), std::fabs(n.y), std::fabs(n.z) }, v[3] = { n.x, n.y, n.z }; const int ax = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2, face = ax * 2 + (v[ax] < 0);
    auto cell = [&](double q) { return (int)std::floor((std::atan(q) / (PI / 4) * 0.5 + 0.5) * M); }; const int ci = cell(v[(ax + 1) % 3] / a[ax]), cj = cell(v[(ax + 2) % 3] / a[ax]); if (at[0] != face || std::abs(at[1] - ci) > 2 || std::abs(at[2] - cj) > 2) { at[0] = face; at[1] = ci; at[2] = cj; next = 0; }
    for (; next < order.size() && budget > 0; next++) {
      const int i = at[1] + order[next].first, j = at[2] + order[next].second; Tree& k = t[(i & (SIDE - 1)) + SIDE * (j & (SIDE - 1))]; if (k.face == face && k.i == i && k.j == j) continue; if (k.kind >= 0) dirty = true; k = {}; k.face = face; k.i = i; k.j = j;
      auto rnd = [&](uint32_t s) { return hash(hash(uint32_t(i) * 0x9e3779b9u + s) ^ hash(uint32_t(j) + 0x85ebca6bu * uint32_t(face + 1)) ^ SEED[0]) / 4294967296.0; }; const double pick = rnd(1); if (pick > 0.107) continue;
      double c[3]; c[ax] = face & 1 ? -1 : 1; c[(ax + 1) % 3] = std::tan(((i + 0.5 + (rnd(2) - 0.5) * 0.72) / M * 2 - 1) * PI / 4); c[(ax + 2) % 3] = std::tan(((j + 0.5 + (rnd(3) - 0.5) * 0.72) / M * 2 - 1) * PI / 4); k.n = unit({ c[0], c[1], c[2] });
      budget--; const double y = height(k.n, true); if (y > 1.9 && y < 5.5 && std::fabs(k.n.y) < 0.85 && pick < 0.034 * step(-0.05, 0.30, noise(6, k.n) + 0.6 * noise(5, k.n))) { bool way = false; for (const Fall& q : falls) { double u, v; if (fallLocal(q, k.n, u, v) && u > -3.5) way = true; } if (!way) { k.y = (float)height(k.n); k.size = float(0.80 + 0.40 * rnd(4)); k.kind = rnd(5) < 0.72 ? 24 : 25; dirty = true; } continue; }   // palms in groves behind the beach
      if (y < 7.0 || y > 250 || pick > density(k.n, y)) continue; { bool way = false; for (const Fall& q : falls) { double u, v; if (fallLocal(q, k.n, u, v) && (std::fabs(v) < 5 || u > -3.5)) way = true; } if (way) continue; } k.y = (float)height(k.n); k.size = float(0.78 + 0.42 * rnd(4)); const double r = rnd(5), cold = step(12, 40, y + 14 * noise(4, k.n)); dirty = true;
      k.kind = r < 0.62 * cold + 0.02 ? int(rnd(6) * 3) : r < 0.74 * cold + 0.06 ? 4 + int(rnd(6) * 2) : rnd(7) < 0.40 ? 7 : rnd(7) < 0.68 ? 6 : rnd(7) < 0.84 ? 3 : 10 + int(rnd(6) * 2);
    }
  }
  // for the GPU: sorted into squares of the chart you are on
  void table(const Chart& c, D3 n, float* to) const {
    memset(to, 0, (size_t)SIDE * SIDE * 32); for (const Tree& k : t) { if (k.kind < 0) continue; const D3 d = k.n - n; if (dot(d, d) > (reach / R) * (reach / R)) continue; double x, z; c.at(k.n, x, z); float* p = to + 8 * (((int)std::floor(x / 4.8) & (SIDE - 1)) + SIDE * ((int)std::floor(z / 4.8) & (SIDE - 1))); if (p[3] > 0.5f) { p += 4; if (p[3] > 0.5f) continue; } p[0] = (float)x; p[1] = k.y; p[2] = (float)z; p[3] = k.kind + 1 + (k.size - 0.5f) * 0.5f; }
  }
};

// the waterfall of a local map, if it has a place for one: high ground beside a river, well inside the map
inline Fall findFall(const Chart& c) {
  Fall best; double score = 0; for (uint32_t i = 0; i < 48; i++) {
    const double hx = hash(uint32_t(c.id) * 31 + i * 977 + 5) / 4294967296.0 - 0.5, hz = hash(uint32_t(c.id >> 16) * 57 + i * 1013 + 11) / 4294967296.0 - 0.5; D3 n = c.dir(hx * 960, hz * 960); D3 g; double l = 1; const D3 from = n;
    for (int k = 0; k < 5; k++) { const double v = noise(21, n, &g); g = g - n * dot(g, n); l = std::sqrt(dot(g, g)); if (l < 0.4 * FREQ[21]) break; n = unit(n - g * (v / (l * l))); } if (l < 0.4 * FREQ[21] || std::fabs(noise(21, n, &g)) * R / l > 1) continue;
    const D3 d = n - from; if (std::sqrt(dot(d, d)) * R > 420 || riverGate(n) < 0.97 || height(n, true, true) > -0.6 || Chart::of(n).id != c.id) continue; const D3 across = unit(g - n * dot(g, n));
    for (int s = -1; s <= 1; s += 2) { const D3 a = across * double(s), lip = unit(n + a * (15 / R)); const double h1 = height(unit(n + a * (28 / R)), true, true), h2 = height(unit(n + a * (48 / R)), true, true); if (h1 < 4.2 || h1 > 11 || h2 < 4) continue; const double q = 10 + h1 + 0.3 * std::min(h2, 12.0); if (q > score) { score = q; best.is = true; best.n = lip; best.f = unit(a * -1.0 + lip * dot(a, lip)); best.r = cross(best.f, lip); best.top = std::clamp(h1 + 2.2, 7.0, 12.5); best.run = 15; } }
  }
  if (!best.is && hash(uint32_t(c.id) * 7 + uint32_t(c.id >> 16)) % 4 == 0) for (uint32_t i = 0; i < 16 && !best.is; i++) {   // a bluff on the coast
    const double hx = hash(uint32_t(c.id) * 37 + i * 977 + 3) / 4294967296.0 - 0.5, hz = hash(uint32_t(c.id >> 16) * 59 + i * 1013 + 7) / 4294967296.0 - 0.5; D3 n = c.dir(hx * 900, hz * 900), a; double h = 0, l = 0;
    for (int k = 0; k < 8; k++) { const D3 x = c.X, z = c.Z; h = height(n, true, true); const double gx = (height(unit(n + x * (2 / R)), true, true) - h) / 2, gz = (height(unit(n + z * (2 / R)), true, true) - h) / 2; l = std::hypot(gx, gz); if (l < 0.004) break; a = x * (gx / l) + z * (gz / l); if (std::fabs(h) < 0.1) break; n = unit(n - a * (std::clamp(h / l, -60.0, 60.0) / R)); }
    if (l < 0.03 || std::fabs(h) > 0.3 || Chart::of(n).id != c.id) continue; const double h1 = height(unit(n + a * (30 / R)), true, true), sea = height(unit(n - a * (25 / R)), true, true); if (h1 < 1.8 || h1 > 9 || sea > -1.0) continue;
    best.is = true; best.n = unit(n + a * (12 / R)); best.f = unit(a * -1.0 + best.n * dot(a, best.n)); best.r = cross(best.f, best.n); best.top = std::clamp(h1 + 4.0, 7.0, 10.5); best.run = 16;
  }
  return best;
}
// go over to the other body's numbers. Where you are has to be worked out anew afterwards
inline void toBody(int b) { body = b; R = b ? RMOON : RPLANET; FREQ = b ? FMOON : FPLANET; falls.clear(); }
using Tile = std::array<uint32_t, 128>;   // 8 x 8 cells: height over the sea, materials
struct Key { uint64_t chart; int32_t x, z; bool operator==(const Key& o) const { return chart == o.chart && x == o.x && z == o.z; } };
struct KeyHash { size_t operator()(const Key& k) const { uint64_t h = k.chart * 0x9E3779B97F4A7C15ull ^ (uint64_t(uint32_t(k.x)) << 32 | uint32_t(k.z)); h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ull; return size_t(h ^ h >> 32); } };

struct World {
  Chart chart; double datum = 0; int win[2] = {}; bool on = false; D3 drift; D3 sun0{ 0, 1, 0 };   // sun0: where the sun stands over the globe. drift: how far the wind has carried the clouds, in radii
  std::unordered_map<Key, Tile, KeyHash> kept;   // ground that is not as nature made it. Tiles inside the window have their truth on the GPU
  Wood wood; std::wstring file; bool dirty = false; double wavePhase[6] = {}; D3 waveDir[6];
  World() { const double a[6] = { 0.4, 1.3, 2.5, 3.9, 5.1, 0.9 }, y[6] = { 0.25, -0.5, 0.55, -0.2, 0.7, -0.75 }; for (int i = 0; i < 6; i++) { const double c = std::sqrt(1 - y[i] * y[i]); waveDir[i] = { c * std::cos(a[i]), y[i], c * std::sin(a[i]) }; } }

  // the waterfalls of this local map and the ones beside it, the nearest first
  std::unordered_map<uint64_t, Fall> known; D3 fallsAt{ 9, 9, 9 };
  bool lookForFalls(D3 n) {
    if (body) return false;
    const D3 m = n - fallsAt; if (dot(m, m) < (60 / R) * (60 / R)) return false; fallsAt = n; const D3 h = std::fabs(n.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 }, x = unit(h - n * dot(h, n)), z = cross(x, n); std::vector<Fall> all; std::vector<uint64_t> ids;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const Chart c = Chart::of(unit(n + x * (i * 1000 / R) + z * (j * 1000 / R))); if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) continue; ids.push_back(c.id); auto it = known.find(c.id); if (it == known.end()) it = known.emplace(c.id, findFall(c)).first; if (it->second.is) all.push_back(it->second); }
    std::sort(all.begin(), all.end(), [&](const Fall& a, const Fall& b) { const D3 p = a.n - n, q = b.n - n; return dot(p, p) < dot(q, q); }); if (all.size() > 4) all.resize(4); falls = all; return true;
  }
  void fill(Gpu& g, double x, double z, double alt, double azHalf) const {
    auto put = [](float* to, D3 v) { to[0] = (float)v.x; to[1] = (float)v.y; to[2] = (float)v.z; }; const D3 n = chart.dir(x, z); D3 cx, cz; chart.axes(n, cx, cz);
    put(g.X, chart.X); put(g.N, chart.N); put(g.Z, chart.Z); put(g.cx, cx); put(g.cn, n); put(g.cz, cz); put(g.cd, n - chart.N); g.R_ = (float)R; g.sea = (float)-datum; g.alt = (float)alt; g.y0 = -(float)std::sqrt(std::max(0.0, 1 - std::pow(R / (R + std::max(alt, 0.0)), 2))); g.dark = (float)step(2500, 16000, alt);
    g.falls[0] = alt < 4000 ? (int32_t)falls.size() : 0; g.falls[1] = 0; g.falls[2] = height(n, true) > 18; g.falls[3] = body; for (size_t i = 0; i < falls.size(); i++) { const Fall& q = falls[i]; const D3 d = q.n - chart.N, e = q.n - n; float* p = g.fall[i]; put(p, d); p[3] = (float)q.top; put(p + 4, q.f); p[7] = (float)q.run; put(p + 8, q.r); p[11] = float(std::sqrt(dot(e, e)) * R); if (i == 0 && p[11] < 75) g.falls[1] = 1; }
    static const double CF[4] = { 720, 144, 42857, 16667 }; (void)CF;
    for (int k = 0; k < OCT; k++) { const D3 drift = !body && k >= 15 && k < 21 ? this->drift : D3{}; const D3 v = (chart.N + drift) * FREQ[k]; const double b[3] = { std::floor(v.x), std::floor(v.y), std::floor(v.z) }; for (int i = 0; i < 3; i++) g.I[k][i] = (int32_t)b[i]; g.F[k][0] = float(v.x - b[0]); g.F[k][1] = float(v.y - b[1]); g.F[k][2] = float(v.z - b[2]); g.f[k] = (float)FREQ[k]; }
    static const double T[6] = { 7.1, 5.6, 4.4, 3.5, 2.8, 2.2 }; for (int i = 0; i < 6; i++) { const double k = 2 * PI / (T[i] * 8.86) * R; put(g.D[i], waveDir[i]); g.kR[i] = (float)k; g.ph[i] = (float)std::fmod(k * dot(waveDir[i], chart.N) + 1.7 * i, 2 * PI); }
    // rings: 5 cm apart under your feet, then even on screen to the farthest hill that can stick out over the horizon
    const double over = std::max(0.0, alt - std::max(0.0, height(n, true))), top = std::max(alt, 0.0) + 2, far_ = std::min(R * (std::acos(R / (R + top)) + std::acos(R / (R + (body ? 3400 : 1100)))), R * 3.0), A = std::clamp(10 * std::max(1.0, over / 4), 10.0, far_ * 0.2), near_ = std::log(std::min(far_ * 0.6, std::max(6 * A, 60.0)) / A) / 90; g.ring[0] = (float)A; g.ring[1] = (float)near_; g.ring[2] = float((std::log(far_ / A) - near_ * 90) / 70); g.ring[3] = (float)(1 + 1.4 * step(150, 2500, over)); (void)azHalf;
  }

  // file: "AVP2", seed, how many, then per tile its chart, place and cells
  void load(const std::wstring& f) {
    file = f; FILE* h = _wfopen(f.c_str(), L"rb"); if (!h) return; uint32_t head[3] = {}; bool good = fread(head, 4, 3, h) == 3 && head[0] == 0x32505641 && head[1] == SEED[0] && head[2] < 4000000;
    for (uint32_t i = 0; good && i < head[2]; i++) { Key k{}; Tile t; good = fread(&k.chart, 8, 1, h) == 1 && fread(&k.x, 4, 2, h) == 2 && fread(t.data(), 4, 128, h) == 128; if (good) { for (int c = 0; c < 64 && good; c++) { float y; memcpy(&y, &t[2 * c], 4); good = std::isfinite(y) && std::fabs(y) < 4000; } if (good) kept[k] = t; } } fclose(h);
  }
  bool save() {                        // beside the old one first, so a power cut cannot lose both
    if (!dirty || file.empty()) return true; const std::wstring t = file + L".new"; FILE* h = _wfopen(t.c_str(), L"wb"); if (!h) return false; const uint32_t head[3] = { 0x32505641, SEED[0], (uint32_t)kept.size() }; bool good = fwrite(head, 4, 3, h) == 3;
    for (auto& [k, v] : kept) good = good && fwrite(&k.chart, 8, 1, h) == 1 && fwrite(&k.x, 4, 2, h) == 2 && fwrite(v.data(), 4, 128, h) == 128; good = fclose(h) == 0 && good; if (good) good = MoveFileExW(t.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0; if (good) dirty = false; return good;
  }
};
// the first stretch of coast the old flight mode found its beach on, searched again with this ground: level enough to walk, steep enough to surf
inline D3 landing(D3& uphill) {
  const D3 s = unit({ .69, .65, .32 }); D3 t{ .65, -.12, -.92 }; t = unit(t - s * dot(t, s)); auto at = [&](double a) { return s * std::cos(a) + t * std::sin(a); }; D3 best = s; double score = -1e9;
  for (double a = -1.2; a < 1.2; a += 0.0005) {
    if ((height(at(a), true) > 0) == (height(at(a + 0.0005), true) > 0)) continue; double lo = a, hi = a + 0.0005; const bool up = height(at(lo), true) > 0; for (int i = 0; i < 40; i++) { const double m = 0.5 * (lo + hi); ((height(at(m), true) > 0) == up ? lo : hi) = m; } const D3 n = at(lo), x = unit(cross(n, t)), z = cross(x, n);
    auto h = [&](double dx, double dz) { return height(unit(n + x * (dx / R) + z * (dz / R)), true); }; const double gx = (h(2, 0) - h(-2, 0)) / 4, gz = (h(0, 2) - h(0, -2)) / 4, g = std::hypot(gx, gz); if (g < 1e-4) continue; const double ux = gx / g, uz = gz / g;
    const double in_ = h(ux * 60, uz * 60), out = h(-ux * 80, -uz * 80), q = -std::fabs(g - 0.10) * 40 - std::fabs(in_ - 6) * 0.15 - std::max(0.0, out + 5) * 0.8 - (in_ < 2.5 ? 5 : 0); if (q > score) { score = q; best = n; uphill = x * ux + z * uz; }
  }
  return best;
}
}  // namespace planet
