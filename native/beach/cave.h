#pragma once
// The cave of the survival game: a box of 192 x 96 x 192 cells of 25 cm that holds, for every cell, how far the nearest rock
// is and what that rock is. shaders/cave.frag draws it from the same numbers; walking, digging and saving are here.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

namespace cave {

struct V {
  float x, y, z;
};

inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }

inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }

inline V operator*(V a, float s) { return { a.x * s, a.y * s, a.z * s }; }

inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline float length(V a) { return std::sqrt(dot(a, a)); }

enum Rock : uint8_t { LIMESTONE, BASALT, DIRT, GRAVEL, COAL, IRON, FLINT, CRYSTAL, MOSSY, COPPER, ROCKS };

// the upper byte of a cell: its rock in the low four bits, and marks: green and rust stains round a vein, grown flowstone, and
// stone broken by the pickaxe
enum Mark : uint16_t { GREEN = 0x1000, RUST = 0x2000, FLOW = 0x4000, BROKEN = 0x8000 };

// the litres of rock that give one lump of ore
constexpr float LUMP = 60;

struct Prop {  // what the Hollow Survey left: where it stands, how it is turned
  float x, y, z, turn;
  int what;  // 0 drum, 1 crate, 2 pack, 3 rifle
};

namespace detail {

inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

inline float smooth(float a, float b, float x) {
  const float t = clampf((x - a) / (b - a), 0, 1);
  return t * t * (3 - 2 * t);
}

inline float smin(float a, float b, float k) {
  const float h = std::max(k - std::fabs(a - b), 0.f) / k;
  return std::min(a, b) - h * h * k * 0.25f;
}

inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }

inline float lattice(int x, int y, int z, uint32_t seed) {
  uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ seed;
  h = (h ^ (h >> 15)) * 0x2c1b3c6du;
  h = (h ^ (h >> 12)) * 0x297a2d39u;
  return float((h ^ (h >> 15)) >> 8) * (1.f / 16777216.f);
}

// noise in space, -1 to 1
inline float noise(float x, float y, float z, uint32_t seed) {
  const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int i = int(fx), j = int(fy), k = int(fz);
  float a = x - fx, b = y - fy, c = z - fz;
  a = a * a * (3 - 2 * a), b = b * b * (3 - 2 * b), c = c * c * (3 - 2 * c);
  auto L = [&](int u, int v, int w) { return lattice(i + u, j + v, k + w, seed); };
  return 2 * mixf(mixf(mixf(L(0, 0, 0), L(1, 0, 0), a), mixf(L(0, 1, 0), L(1, 1, 0), a), b),
                  mixf(mixf(L(0, 0, 1), L(1, 0, 1), a), mixf(L(0, 1, 1), L(1, 1, 1), a), b), c) -
         1;
}

struct Rand {
  uint32_t s;

  float next() {
    s = s * 1664525u + 1013904223u;
    return float(s >> 8) * (1.f / 16777216.f);
  }

  float in(float a, float b) { return a + (b - a) * next(); }
};

struct Way {  // a passage, or with a == b a chamber
  V a, b;  // ends; y is the floor there
  float wa, wb, ha, hb;  // half width and height at the two ends
};

// rock that grows: a cone with round ends from a to b
struct Grow {
  V a, b;
  float ra, rb;
};

inline float coneTo(V p, const Grow& g) {
  const V d = g.b - g.a, q = p - g.a;
  const float t = clampf(dot(q, d) / std::max(dot(d, d), 1e-6f), 0, 1);
  return length(q - d * t) - mixf(g.ra, g.rb, t);
}

template <class F>
inline void split(int n, F f) {  // 0..n on four threads
  std::thread t[3];
  for (int k = 0; k < 3; k++)
    t[k] = std::thread([=] {
      for (int i = k + 1; i < n; i += 4) f(i);
    });
  for (int i = 0; i < n; i += 4) f(i);
  for (auto& w : t) w.join();
}

}  // namespace detail

struct Cave {
  static constexpr int X = 192, Y = 96, Z = 192, HEAD = 16;
  static constexpr float CELL = 0.25f;

  std::vector<uint32_t> words;  // header + cells, uploaded as it is
  // corner, mouth and water are in the camera's frame; out is a direction
  V corner{}, mouth{}, out{};
  float mouthR = 0, water = -1e9f;
  float adapt = 0;  // 1 as you come in from the daylight, falls to 0 as the eyes take to the dark
  uint32_t seed = 0;
  std::vector<Prop> camp;  // places from the corner

  struct Shard {  // a cluster of crystals: where it is rooted, which way it stands, how large
    V at, n;
    float size;
  };

  struct Vein {  // where a body of ore shows, from where it is best seen, and what it is
    V from, at;
    int rock;
  };

  std::vector<Vein> veins;
  std::vector<Shard> shards;
  float sky[2] = {};       // the hole in the roof of the hall: x and z from the corner
  int dirtyLo[3]{}, dirtyHi[3]{};
  bool dirty = false;

  static constexpr float SHELL = 0.75f;

  // ---- making it

  void make(uint32_t seed_) {
    using namespace detail;
    seed = seed_;
    words.assign(HEAD + size_t(X) * Y * Z / 2, 0u);
    dug.clear();
    Rand R{ seed_ * 2654435761u + 12345u };
    const float WX = X * CELL, WY = Y * CELL, WZ = Z * CELL;

    // ---- the plan: a way in, a ring of chambers, side pockets
    auto at_ = [&](float x, float y, float z, float j) { return V{ x + R.in(-j, j), y + R.in(-0.25f, 0.25f), z + R.in(-j, j) }; };
    const float mz = 24 + R.in(-1.5f, 1.5f), my = 8.6f;
    const V mouth0{ 0, my, mz }, porch{ 6, my - 0.2f, mz + R.in(-1, 1) },
        hall = at_(17.5f, 7.3f, 21, 1.0f), north = at_(29, 6.4f, 12.5f, 1.2f), pool = at_(34, 5.2f, 29, 1.0f),
        south = at_(20.5f, 6.5f, 36, 1.2f);
    std::vector<Way> ways;
    auto room = [&](V c, float w, float h) { ways.push_back({ c, c, w, w, h, h }); };
    auto passage = [&](V a, V b, float w, float h) {  // with a bend in the middle
      V m = (a + b) * 0.5f;
      const V d = b - a;
      const float l = std::max(std::sqrt(d.x * d.x + d.z * d.z), 1e-3f), bend = R.in(-2.2f, 2.2f);
      m.x += -d.z / l * bend, m.z += d.x / l * bend;
      const float wm = w * R.in(0.8f, 1.15f), hm = h * R.in(0.85f, 1.15f);
      ways.push_back({ a, m, w, wm, h, hm });
      ways.push_back({ m, b, wm, w, hm, h });
    };
    ways.push_back({ { -2, my, mz }, porch, 2.0f, 2.1f, 3.3f, 3.5f });
    passage(porch, hall, 1.8f, 3.4f);
    passage(hall, north, 1.6f, 3.0f);
    passage(north, pool, 1.7f, 3.2f);
    passage(pool, south, 1.9f, 3.1f);
    passage(south, hall, 1.5f, 2.8f);
    room(hall, 7.6f, 8.8f);
    room(north, 5.0f, 5.4f);
    room(pool, 7.4f, 7.2f);
    room(south, 4.6f, 4.6f);
    // pockets: short dead ends with ore
    std::vector<V> pockets;
    auto pocket = [&](V from, float x, float y, float z) {
      const V p = at_(x, y, z, 0.8f);
      passage(from, p, 1.15f, 2.6f);
      room(p, 2.3f, 3.1f);
      pockets.push_back(p);
    };
    pocket(hall, 14, 7.6f, 9);
    pocket(north, 40, 6.6f, 9.5f);
    pocket(south, 9.5f, 7.0f, 39);
    // the farthest pocket, through a squeeze
    const V gem = at_(41.5f, 6.0f, 40.5f, 0.6f), neck = at_(39.0f, 5.9f, 35.5f, 0.4f);
    passage(pool, neck, 0.9f, 2.4f);
    ways.push_back({ neck, gem, 0.62f, 0.66f, 2.1f, 2.2f });
    room(gem, 2.5f, 3.2f);
    pockets.push_back(gem);
    const float poolR = 4.6f, level = pool.y - 0.40f;
    const V poolAt{ pool.x + 1.2f, level, pool.z + 0.6f };
    // a stream runs out of the pool into a crack under the far wall
    const V stream[3] = { { poolAt.x - 2.0f, level, poolAt.z - 1.0f },
                          { pool.x - 2.2f + R.in(-.5f, .5f), level, pool.z - 4.2f },
                          { pool.x - 5.0f, level, pool.z - 7.2f + R.in(-.5f, .5f) } };
    // the daylight comes down a hole in the roof of the hall
    const V skyAt{ hall.x + 1.8f + R.in(-.5f, .5f), 0, hall.z - 1.2f + R.in(-.5f, .5f) };
    sky[0] = skyAt.x, sky[1] = skyAt.z;
    // the old camp, against the wall of the south chamber
    const V campAt{ south.x - 2.0f, south.y, south.z + 1.6f };

    // ---- the floor, one height for every column
    std::vector<float> floor_(size_t(X) * Z), path(size_t(X) * Z);
    split(Z, [&](int z) {
      for (int x = 0; x < X; x++) {
        const float px = (x + 0.5f) * CELL, pz = (z + 0.5f) * CELL;
        float sum = 0, all = 0, way = 1e9f;
        for (const Way& w : ways) {
          const float dx = w.b.x - w.a.x, dz = w.b.z - w.a.z,
                      t = clampf(((px - w.a.x) * dx + (pz - w.a.z) * dz) / std::max(dx * dx + dz * dz, 1e-6f), 0, 1),
                      ex = px - w.a.x - dx * t, ez = pz - w.a.z - dz * t, l = std::sqrt(ex * ex + ez * ez);
          const bool isRoom = dx == 0 && dz == 0;
          const float q = l / (isRoom ? mixf(w.wa, w.wb, t) * 0.75f : 1.6f), k = 1 / (q * q + 0.08f), k3 = k * k * k;
          sum += k3 * mixf(w.a.y, w.b.y, t), all += k3;
          if (!isRoom) way = std::min(way, l);
        }
        floor_[x + size_t(X) * z] = sum / all;
        path[x + size_t(X) * z] = way;
      }
    });
    for (int pass = 0; pass < 6; pass++) {  // no sharp steps where two ways meet
      std::vector<float> was = floor_;
      for (int z = 1; z < Z - 1; z++)
        for (int x = 1; x < X - 1; x++) {
          const size_t i = x + size_t(X) * z;
          floor_[i] = (was[i] * 4 + (was[i - 1] + was[i + 1] + was[i - X] + was[i + X]) * 2 + was[i - X - 1] + was[i - X + 1] +
                       was[i + X - 1] + was[i + X + 1]) /
                      16;
        }
    }
    // the camp stands on level ground
    for (int z = 0; z < Z; z++)
      for (int x = 0; x < X; x++) {
        const float l = std::hypot((x + 0.5f) * CELL - campAt.x, (z + 0.5f) * CELL - campAt.z);
        if (l < 3) floor_[x + size_t(X) * z] = mixf(floor_[x + size_t(X) * z], campAt.y, smooth(3, 1.6f, l));
      }
    // the pool's basin, and small ups and downs
    for (int z = 0; z < Z; z++)
      for (int x = 0; x < X; x++) {
        const float px = (x + 0.5f) * CELL, pz = (z + 0.5f) * CELL;
        const float l = std::hypot(px - poolAt.x, pz - poolAt.z) + 0.6f * noise(px * 0.7f, 0, pz * 0.7f, seed + 3);
        float& f = floor_[x + size_t(X) * z];
        f -= 1.15f * smooth(poolR, poolR * 0.25f, l);
        float bank = 1e9f;
        for (int k = 0; k < 2; k++) {
          const V a = stream[k], d = stream[k + 1] - a;
          const float t = clampf(((px - a.x) * d.x + (pz - a.z) * d.z) / std::max(d.x * d.x + d.z * d.z, 1e-6f), 0, 1);
          bank = std::min(bank, std::hypot(px - a.x - d.x * t, pz - a.z - d.z * t));
        }
        bank += 0.45f * noise(px * 0.9f, 1.7f, pz * 0.9f, seed + 6);
        if (bank < 2.2f) f = mixf(f, std::min(f, level - 0.28f), smooth(2.2f, 0.45f, bank));
        f += 0.07f * noise(px * 0.9f, 0.3f, pz * 0.9f, seed + 4) + 0.04f * noise(px * 2.3f, 0.7f, pz * 2.3f, seed + 5);
      }
    auto floorAt = [&](float px, float pz) {
      const float qx = clampf(px / CELL - 0.5f, 0, X - 1.001f), qz = clampf(pz / CELL - 0.5f, 0, Z - 1.001f);
      const int i = int(qx), k = int(qz);
      const float a = qx - i, c = qz - k;
      const float* f = &floor_[i + size_t(X) * k];
      return mixf(mixf(f[0], f[1], a), mixf(f[X], f[X + 1], a), c);
    };

    // the plain shape, + = air
    auto shape = [&](float px, float py, float pz) {
      float d = -4;
      for (const Way& w : ways) {
        const float dx = w.b.x - w.a.x, dz = w.b.z - w.a.z,
                    t = clampf(((px - w.a.x) * dx + (pz - w.a.z) * dz) / std::max(dx * dx + dz * dz, 1e-6f), 0, 1),
                    ex = px - w.a.x - dx * t, ez = pz - w.a.z - dz * t, l2 = ex * ex + ez * ez, wide = mixf(w.wa, w.wb, t),
                    high = mixf(w.ha, w.hb, t), cy = mixf(w.a.y, w.b.y, t) + high * 0.30f, up = high * 0.70f;
        if (l2 > (wide + 4) * (wide + 4)) continue;
        const float q = std::sqrt(l2 / (wide * wide) + (py - cy) * (py - cy) / (up * up));
        d = smax(d, (1 - q) * std::min(wide, up), 0.9f);
      }
      return d;
    };

    // ---- the cells
    // the large shapes are smooth enough to be worked out every half metre
    const int HX = X / 2 + 1, HY = Y / 2 + 1, HZ = Z / 2 + 1;
    std::vector<float> C(size_t(HX) * HY * HZ);
    split(HZ, [&](int z) {
      for (int y = 0; y < HY; y++)
        for (int x = 0; x < HX; x++) {
          const float px = x * 2 * CELL, py = y * 2 * CELL, pz = z * 2 * CELL;
          float d = shape(px, py, pz);
          if (d > -2.6f) {
            const float wob = noise(px * 0.33f, py * 0.45f, pz * 0.33f, seed + 10);
            d += 0.55f * wob + 0.36f * noise(px * 0.85f, py * 1.1f, pz * 0.85f, seed + 11);
            // ribs of flowstone down the walls
            const float rib = noise(px * 1.7f, py * 0.18f, pz * 1.7f, seed + 13);
            d -= 0.28f * smooth(0.25f, 0.75f, rib) * smooth(-0.1f, 0.5f, noise(px * 0.2f, 2, pz * 0.2f, seed + 14));
          }
          C[x + size_t(HX) * (z + size_t(HZ) * y)] = d;
        }
    });
    std::vector<float> D(size_t(X) * Y * Z);
    split(Z, [&](int z) {
      for (int y = 0; y < Y; y++)
        for (int x = 0; x < X; x++) {
          const float px = (x + 0.5f) * CELL, py = (y + 0.5f) * CELL, pz = (z + 0.5f) * CELL;
          const float a = (x & 1) ? 0.75f : 0.25f, b = (y & 1) ? 0.75f : 0.25f, c = (z & 1) ? 0.75f : 0.25f;
          const float* f = &C[x / 2 + size_t(HX) * (z / 2 + size_t(HZ) * (y / 2))];
          const size_t dz = HX, dy = size_t(HX) * HZ;
          float d = mixf(mixf(mixf(f[0], f[1], a), mixf(f[dy], f[dy + 1], a), b),
                         mixf(mixf(f[dz], f[dz + 1], a), mixf(f[dz + dy], f[dz + dy + 1], a), b), c);
          const float floorY = floor_[x + size_t(X) * z];
          if (d > -1.6f && d < 1.8f && py > floorY - 1.5f) {
            // rough walls; limestone lies in beds that stand out by turns
            d += 0.10f * noise(px * 2.1f, py * 2.4f, pz * 2.1f, seed + 12);
            // beds, thick and thin, hard ones standing out and soft ones worn back
            const float bed = py * 1.25f + 0.7f * noise(px * 0.33f, py * 0.45f, pz * 0.33f, seed + 10) + 0.05f * px +
                              0.55f * noise(3.3f, py * 0.9f, 1.7f, seed + 17),
                        w = bed - std::floor(bed), hard = lattice(int(std::floor(bed)), 0, 0, seed + 18);
            d += (0.10f + 0.34f * (1 - hard)) * (smooth(0.0f, 0.3f, w) - smooth(0.75f, 1.0f, w)) - 0.16f;
            // and joints that break them into blocks
            const float u = px * 0.62f + pz * 0.35f + 0.2f * noise(px * 0.5f, py * 0.2f, pz * 0.5f, seed + 19),
                        v = pz * 0.55f - px * 0.28f + 0.2f * noise(px * 0.5f, py * 0.2f, pz * 0.5f, seed + 32),
                        j = std::min(std::fabs(u - std::floor(u) - 0.5f), std::fabs(v - std::floor(v) - 0.5f));
            d += 0.15f * smooth(0.11f, 0.0f, j) *
                 smooth(-0.2f, 0.4f, noise(px * 0.21f, py * 0.3f, pz * 0.21f, seed + 33));
          }
          d = smin(d, py - floorY, 0.45f);
          // closed, but for the way in
          const float shell = std::min({ px, WX - px, pz, WZ - pz, py, WY - py }) - 1.6f;
          if (d > shell) {
            float tube = -4;
            if (px < 9)
              tube = 2.3f - std::hypot(pz - mz, (py - my - 1.2f) * 1.1f) - std::max(px - 5.f, 0.f) +
                     0.25f * noise(px * 1.3f, py * 1.3f, pz * 1.3f, seed + 15);
            d = std::min(d, std::max(shell, std::min(tube, py - floorY)));
          }
          // and always room to walk along the ways
          const float clear = std::min({ 0.75f - path[x + size_t(X) * z], py - floorY, floorY + 2.3f - py });
          if (clear > -1) d = smax(d, clear, 0.3f);
          // the hole in the roof, up into the day
          if (py > hall.y + 4) {
            const float hole = std::min(1.7f - std::hypot(px - skyAt.x, pz - skyAt.z) +
                                            0.55f * noise(px * 0.9f, py * 0.6f, pz * 0.9f, seed + 34),
                                        py - hall.y - 4.5f);
            d = std::max(d, hole);
          }
          D[x + size_t(X) * (z + size_t(Z) * y)] = d;
        }
    });

    // ---- what grows and what has fallen
    auto cellD = [&](V p) {
      const int x = std::clamp(int(p.x / CELL), 0, X - 1), y = std::clamp(int(p.y / CELL), 0, Y - 1),
                z = std::clamp(int(p.z / CELL), 0, Z - 1);
      return D[x + size_t(X) * (z + size_t(Z) * y)];
    };
    auto pathAt = [&](float px, float pz) {
      return path[std::clamp(int(px / CELL), 0, X - 1) + size_t(X) * std::clamp(int(pz / CELL), 0, Z - 1)];
    };
    std::vector<Grow> grows, rubble;
    auto ceilOver = [&](float px, float py, float pz) {
      for (float y = py; y < WY - 1; y += 0.2f)
        if (cellD({ px, y, pz }) < 0) return y;
      return -1.f;
    };
    int columns = 0;
    for (int n = 0, made = 0; n < 6000 && made < 300; n++) {
      const Way& w = ways[size_t(R.next() * ways.size()) % ways.size()];
      const float t = R.next(), a = R.next() * 6.2832f, rr = std::sqrt(R.next()) * (mixf(w.wa, w.wb, t) + 0.3f);
      const float px = w.a.x + (w.b.x - w.a.x) * t + std::cos(a) * rr, pz = w.a.z + (w.b.z - w.a.z) * t + std::sin(a) * rr;
      if (px < 6 || px > WX - 2.5f || pz < 2.5f || pz > WZ - 2.5f) continue;
      const float fy = floorAt(px, pz), away = pathAt(px, pz);
      if (cellD({ px, fy + 0.6f, pz }) <= 0.1f) continue;
      if (std::hypot(px - campAt.x, pz - campAt.z) < 2.4f) continue;
      const float cy = ceilOver(px, fy + 0.6f, pz);
      if (cy < 0) continue;
      const float high = cy - fy, kind = R.next();
      made++;
      if (kind < 0.04f && away > 1.7f && columns < 7 && high < 6.5f) {
        columns++;
        const float r = R.in(0.30f, 0.55f), mid = fy + high * R.in(0.4f, 0.6f);
        grows.push_back({ { px, fy - 0.2f, pz }, { px + R.in(-.15f, .15f), mid, pz + R.in(-.15f, .15f) }, r * 1.7f, r * 0.6f });
        grows.push_back({ { px + R.in(-.15f, .15f), mid, pz }, { px, cy + 0.4f, pz }, r * 0.6f, r * 1.6f });
      } else if (kind < 0.55f) {  // hanging, often in a row along a crack
        const float ang = R.next() * 3.1416f;
        const int in_ = 1 + int(R.next() * 4);
        for (int k = 0; k < in_; k++) {
          const float qx = px + std::cos(ang) * k * R.in(0.3f, 0.6f), qz = pz + std::sin(ang) * k * R.in(0.3f, 0.6f);
          const float c = ceilOver(qx, fy + 1.2f, qz);
          if (c < 0) continue;
          float len = R.in(0.35f, 1.0f) * (R.next() < 0.15f ? 2.0f : 1.0f);
          if (pathAt(qx, qz) < 1.1f) len = std::min(len, c - floorAt(qx, qz) - 2.3f);
          if (len < 0.25f) continue;
          const float r = 0.09f + len * R.in(0.11f, 0.20f);
          grows.push_back({ { qx, c + 0.25f, qz }, { qx + R.in(-.06f, .06f), c - len, qz + R.in(-.06f, .06f) }, r, 0.075f });
          if (k == 0 && away > 1.3f && R.next() < 0.6f) {  // what drips off it has built up below
            const float h = R.in(0.25f, 0.55f) * len + 0.15f;
            grows.push_back({ { qx, fy - 0.15f, qz }, { qx, fy + h, qz }, r * 1.5f, 0.11f });
          }
        }
      } else if (away > 1.2f) {  // fallen stones, mostly at the foot of walls
        const float r = R.in(0.14f, 0.34f) * (R.next() < 0.1f ? 2.0f : 1.0f);
        const float ox = R.in(-1, 1), oz = R.in(-1, 1);
        rubble.push_back({ { px - ox * r * 0.6f, fy + r * 0.15f, pz - oz * r * 0.6f },
                           { px + ox * r * 0.6f, fy + r * R.in(0.1f, 0.6f), pz + oz * r * 0.6f },
                           r,
                           r * R.in(0.55f, 0.9f) });
      }
    }
    // what fell out of the roof lies under the hole
    for (int n = 0; n < 16; n++) {
      const float a = R.next() * 6.2832f, rr = R.in(0.2f, 2.3f), px = skyAt.x + std::cos(a) * rr, pz = skyAt.z + std::sin(a) * rr,
                  r = R.in(0.18f, 0.55f) * (1.2f - rr * 0.3f), fy = floorAt(px, pz);
      if (pathAt(px, pz) < 1.0f) continue;
      rubble.push_back({ { px - r * R.in(-.6f, .6f), fy + r * 0.2f, pz - r * R.in(-.6f, .6f) },
                         { px + r * R.in(-.6f, .6f), fy + r * R.in(0.1f, 0.7f), pz + r * R.in(-.6f, .6f) },
                         r, r * R.in(0.5f, 0.85f) });
    }
    std::vector<uint8_t> flow(D.size(), 0);
    auto splat = [&](const Grow& g, float k, float rough, float freq, bool grown) {
      const float r = std::max(g.ra, g.rb) + 1.0f;
      const int lo[3] = { std::max(int((std::min(g.a.x, g.b.x) - r) / CELL), 1),
                          std::max(int((std::min(g.a.y, g.b.y) - r) / CELL), 1),
                          std::max(int((std::min(g.a.z, g.b.z) - r) / CELL), 1) };
      const int hi[3] = { std::min(int((std::max(g.a.x, g.b.x) + r) / CELL) + 1, X - 1),
                          std::min(int((std::max(g.a.y, g.b.y) + r) / CELL) + 1, Y - 1),
                          std::min(int((std::max(g.a.z, g.b.z) + r) / CELL) + 1, Z - 1) };
      for (int y = lo[1]; y < hi[1]; y++)
        for (int z = lo[2]; z < hi[2]; z++)
          for (int x = lo[0]; x < hi[0]; x++) {
            const V p{ (x + 0.5f) * CELL, (y + 0.5f) * CELL, (z + 0.5f) * CELL };
            float& d = D[x + size_t(X) * (z + size_t(Z) * y)];
            float s = coneTo(p, g);
            if (s < 0.6f) s += rough * noise(p.x * freq, p.y * freq, p.z * freq, seed + 16);
            if (grown && s < 0.18f && s < d + 0.06f) flow[x + size_t(X) * (z + size_t(Z) * y)] = 1;
            d = smin(d, s, k);
          }
    };
    for (const Grow& g : grows) splat(g, 0.22f, 0.05f, 3.5f, true);
    for (const Grow& g : rubble) splat(g, 0.06f, 0.13f, 2.6f, false);

    // ---- true distances: from the cells at the surface outwards
    const size_t N = D.size();
    const int stride[3] = { 1, X * Z, X };
    std::vector<float> E(N);
    split(Y, [&](int y) {
      for (int z = 0; z < Z; z++)
        for (int x = 0; x < X; x++) {
          const size_t i = x + size_t(X) * (z + size_t(Z) * y);
          const int c[3] = { x, y, z }, m[3] = { X, Y, Z };
          const float d = D[i];
          float g2 = 0;
          bool edge = false;
          for (int a = 0; a < 3; a++) {
            float g = 0;
            for (int s = -1; s <= 1; s += 2) {
              if (c[a] + s < 0 || c[a] + s >= m[a]) continue;
              const float o = D[i + s * stride[a]];
              if ((o < 0) != (d < 0)) edge = true, g = std::max(g, std::fabs(d - o) / CELL);
            }
            g2 += g * g;
          }
          E[i] = edge ? std::min(std::fabs(d) / std::sqrt(g2), CELL) : 1.0f;
        }
    });

    struct Near {
      int o;
      float l;
      int x, y, z;
    };

    std::vector<Near> near_;
    for (int y = -1; y <= 1; y++)
      for (int z = -1; z <= 1; z++)
        for (int x = -1; x <= 1; x++) {
          const int o = x + X * (z + Z * y);
          if (o < 0) near_.push_back({ o, CELL * std::sqrt(float(x * x + y * y + z * z)), x, y, z });
        }
    for (int way = 1; way >= -1; way -= 2)
      for (int n = 0; n < Y - 2; n++) {
        const int y = way > 0 ? 1 + n : Y - 2 - n;
        for (int m = 0; m < Z - 2; m++) {
          const int z = way > 0 ? 1 + m : Z - 2 - m;
          for (int k = 0; k < X - 2; k++) {
            const int x = way > 0 ? 1 + k : X - 2 - k;
            const size_t i = x + size_t(X) * (z + size_t(Z) * y);
            float e = E[i];
            if (e < CELL || std::fabs(D[i]) > 1.7f) continue;
            for (const Near& q : near_) e = std::min(e, E[i + way * q.o] + q.l);
            E[i] = e;
          }
        }
      }

    // ---- only air that is joined to the way in stays
    std::vector<uint8_t> seen(N, 0);
    std::vector<uint32_t> todo;
    {
      const int x = 8, y = std::min(int((floorAt(2.1f, mz) + 1.2f) / CELL), Y - 1), z = std::min(int(mz / CELL), Z - 1);
      todo.push_back(uint32_t(x + X * (z + Z * y)));
      seen[todo[0]] = 1;
    }
    for (size_t h = 0; h < todo.size(); h++) {
      const int i = int(todo[h]), x = i % X, z = i / X % Z, y = i / (X * Z);
      const int c[3] = { x, y, z }, m[3] = { X, Y, Z };
      for (int a = 0; a < 3; a++)
        for (int s = -1; s <= 1; s += 2) {
          if (c[a] + s < 0 || c[a] + s >= m[a]) continue;
          const int j = i + s * stride[a];
          if (!seen[j] && D[j] > 0) seen[j] = 1, todo.push_back(uint32_t(j));
        }
    }

    // ---- what the rock is
    const V flintAt = pockets[0];
    auto rockOf = [&](V p, float d) -> int {
      const float fy = floorAt(p.x, p.z), n1 = noise(p.x * 0.8f, p.y * 0.8f, p.z * 0.8f, seed + 20),
                  n2 = noise(p.x * 2.2f, p.y * 2.2f, p.z * 2.2f, seed + 21),
                  big = noise(p.x * 0.12f, p.y * 0.12f, p.z * 0.12f, seed + 22);
      const float tomouth = length(p - V{ 0.5f, my + 1, mz });
      const bool basalt = big + 0.10f * n1 + 0.9f * smooth(11, 4, length(p - north)) - smooth(18, 11, tomouth) > 0.45f;
      int m = basalt ? BASALT : LIMESTONE;
      // the floor: a skin of dirt or gravel
      if (p.y < fy + 0.22f && p.y > fy - 0.55f && d < 0.6f && d > -0.7f) {
        const float g = noise(p.x * 0.45f, 0.5f, p.z * 0.45f, seed + 23) + 0.3f * n2 +
                        1.2f * smooth(poolR + 1.5f, poolR - 0.5f, std::hypot(p.x - poolAt.x, p.z - poolAt.z));
        m = g > 0.3f ? GRAVEL : DIRT;
        if (tomouth < 6 && n1 > 0.15f) m = DIRT;
        return m;
      }
      if (tomouth + 2.2f * n1 < 8.5f) return MOSSY;
      auto rich = [&](V c, float reach) { return smooth(reach, reach * 0.3f, length(p - c)); };
      if (noise(p.x * 1.6f, p.y * 2.6f, p.z * 1.6f, seed + 28) + 0.2f * rich(flintAt, 6) >
              (rich(flintAt, 6) > 0 ? 0.55f : 0.92f) &&
          !basalt)
        return FLINT;
      return m;
    };
    uint16_t* cells = reinterpret_cast<uint16_t*>(words.data() + HEAD);
    std::vector<uint8_t> deep(N / 8);
    split(Z / 2, [&](int z) {
      for (int y = 0; y < Y / 2; y++)
        for (int x = 0; x < X / 2; x++)
          deep[x + X / 2 * (z + Z / 2 * y)] = uint8_t(rockOf({ (x * 2 + 1) * CELL, (y * 2 + 1) * CELL, (z * 2 + 1) * CELL }, -1));
    });
    split(Y, [&](int y) {
      for (int z = 0; z < Z; z++)
        for (int x = 0; x < X; x++) {
          const size_t i = x + size_t(X) * (z + size_t(Z) * y);
          float d = std::min(E[i], 1.f);
          d = D[i] >= 0 && seen[i] ? d : -d;
          if (D[i] >= 0 && !seen[i]) d = -0.05f;
          const int m = std::fabs(d) < 0.55f ? rockOf({ (x + 0.5f) * CELL, (y + 0.5f) * CELL, (z + 0.5f) * CELL }, d)
                                             : deep[x / 2 + X / 2 * (z / 2 + Z / 2 * (y / 2))];
          cells[i] = uint16_t(code(d) | m << 8 | (flow[i] && std::fabs(d) < 0.55f ? FLOW : 0));
        }
    });

    veins.clear();
    shards.clear();
    // ---- the veins: each a thin body of ore that shows on a wall, with just as much rock in it as it shall give
    auto vein = [&](V from, V toward, int rock, float lumps, V thin, uint16_t stain) {
      // the wall that is met going that way
      V c = from;
      const V d = toward * (1 / std::max(length(toward), 1e-3f));
      for (int k = 0; k < 140 && at(c) > 0; k++) c = c + d * 0.1f;
      veins.push_back({ from, c, rock });
      thin = thin * (1 / length(thin));
      struct Spot {
        float score;
        uint32_t i;
      };
      std::vector<Spot> spots;
      const float reach = 3.0f;
      for (int y = std::max(int((c.y - reach) / CELL), 1); y < std::min(int((c.y + reach) / CELL) + 1, Y - 1); y++)
        for (int z = std::max(int((c.z - reach) / CELL), 1); z < std::min(int((c.z + reach) / CELL) + 1, Z - 1); z++)
          for (int x = std::max(int((c.x - reach) / CELL), 1); x < std::min(int((c.x + reach) / CELL) + 1, X - 1); x++) {
            const uint32_t i = uint32_t(x + X * (z + Z * y));
            const int code_ = cells[i] & 255, has = cells[i] >> 8 & 15;
            if (std::abs(code_ - 128) > 40 || has == COAL || has == IRON || has == CRYSTAL || has == COPPER) continue;
            const V p{ (x + 0.5f) * CELL, (y + 0.5f) * CELL, (z + 0.5f) * CELL };
            if (p.y < floorAt(p.x, p.z) + 0.3f) continue;
            const V q = p - c;
            const float off = dot(q, thin) + 0.22f * noise(p.x * 1.1f, p.y * 1.1f, p.z * 1.1f, seed + 40),
                        along = length(q - thin * dot(q, thin));
            const float score = std::fabs(off) / 0.22f + along / 1.5f + 0.5f * noise(p.x * 2.3f, p.y * 2.3f, p.z * 2.3f, seed + 41);
            spots.push_back({ score, i });
          }
      std::sort(spots.begin(), spots.end(), [](const Spot& a, const Spot& b) { return a.score < b.score; });
      float want = lumps * LUMP * 1.06f, most = 0;
      for (const Spot& o : spots) {
        const float litres = detail::clampf(0.5f - (int(cells[o.i] & 255) - 128) / 127.f / CELL, 0, 1) * CELL * CELL * CELL * 1000;
        if (want > 0) {
          cells[o.i] = uint16_t((cells[o.i] & ~0x0f00) | rock << 8);
          want -= litres;
          most = o.score;
        } else if (stain) {
          // the water has carried it downwards: little above the seam, a long way below
          const uint32_t x = o.i % X, z = o.i / X % Z, y = o.i / X / Z;
          const V p{ (x + 0.5f) * CELL, (y + 0.5f) * CELL, (z + 0.5f) * CELL };
          const float below = c.y - p.y, side = std::hypot(p.x - c.x, p.z - c.z);
          if (below < 0.15f && o.score < most * 1.2f + 0.3f || below > 0 && below < 2.2f && side < 0.75f - 0.2f * below)
            cells[o.i] |= stain;
        }
      }
    };
    auto chest = [](V c) { return V{ c.x, c.y + 1.3f, c.z }; };
    // copper shows first, green on the walls just past the way in
    vein(chest(porch), { 0.35f, 0.05f, -1 }, COPPER, 3, { 0.55f, 0.8f, 0.2f }, GREEN);
    vein(chest(hall), { -0.35f, 0.0f, 1 }, COPPER, 5, { 0.7f, 0.7f, 0 }, GREEN);
    vein(chest(hall), { 0.1f, 0.05f, -1 }, COPPER, 4, { -0.5f, 0.85f, 0.2f }, GREEN);
    // coal lies flat, in seams
    vein(chest(north), { 0.3f, -0.05f, -1 }, COAL, 7, { 0.1f, 1, -0.06f }, 0);
    vein(chest(south), { 0.6f, 0.0f, 0.8f }, COAL, 7, { -0.08f, 1, 0.1f }, 0);
    // iron deeper in
    vein(chest(pool), { 1, 0.0f, -0.35f }, IRON, 4, { 0.6f, 0.6f, 0.5f }, RUST);
    vein(chest(pool), { -0.2f, 0.0f, 1 }, IRON, 3, { -0.7f, 0.7f, 0 }, RUST);
    vein(chest(pockets[1]), { -1, 0.0f, 0.3f }, IRON, 3, { 0.3f, 0.8f, -0.5f }, RUST);
    // and crystal in the last pocket
    {
      // a hollow in the wall, lined with crystal
      const V from = chest(pockets[3]), way = V{ 0.5f, 0.1f, 1 } * (1 / length({ 0.5f, 0.1f, 1 }));
      V c = from;
      for (int k = 0; k < 140 && at(c) > 0; k++) c = c + way * 0.1f;
      const V heart = c + way * 0.25f;
      for (int y = std::max(int((heart.y - 1.3f) / CELL), 1); y < std::min(int((heart.y + 1.3f) / CELL) + 1, Y - 1); y++)
        for (int z = std::max(int((heart.z - 1.3f) / CELL), 1); z < std::min(int((heart.z + 1.3f) / CELL) + 1, Z - 1); z++)
          for (int x = std::max(int((heart.x - 1.3f) / CELL), 1); x < std::min(int((heart.x + 1.3f) / CELL) + 1, X - 1); x++) {
            const V p{ (x + 0.5f) * CELL, (y + 0.5f) * CELL, (z + 0.5f) * CELL };
            const float open = 0.85f - length(p - heart);
            uint16_t& o = cells[x + size_t(X) * (z + size_t(Z) * y)];
            const int now_ = o & 255, want = std::clamp(128 + int(open * 127), 0, 255);
            if (want > now_) o = uint16_t((o & 0xff00) | want);
          }
      vein(from, way, CRYSTAL, 3, { 0.2f, 1, 0.4f }, 0);
      for (int k = 0; k < 9; k++) {
        const float turn = k * 2.4f, out_ = 0.25f + 0.09f * k;
        V d = way + V{ std::cos(turn) * out_, std::sin(turn) * out_ - 0.25f, std::sin(turn * 1.7f) * out_ };
        d = d * (1 / length(d));
        V q = heart;
        for (int i = 0; i < 60 && at(q) > 0; i++) q = q + d * 0.05f;
        if (at(q) <= 0) shards.push_back({ q, d * -1.f, 0.9f + 1.2f * float((k * 7) % 9) / 8.f });
      }
    }

    camp.clear();
    auto put = [&](float dx, float dz, float turn, int what) {
      camp.push_back({ campAt.x + dx, floorAt(campAt.x + dx, campAt.z + dz), campAt.z + dz, turn, what });
    };
    put(-0.5f, 0.55f, 0.4f, 0);
    put(0.55f, 0.75f, 1.9f, 1);
    put(-0.9f, -0.45f, 2.6f, 2);
    put(0.6f, -0.35f, 0.9f, 3);

    local_[0] = { 0.0f, floorAt(0.5f, mz) + 1.3f, mz };
    out = { -1, 0, 0 };
    mouthR = 2.0f;
    water_ = level;
    pool_[0] = poolAt.x, pool_[1] = poolAt.z, pool_[2] = 11.0f;  // (water shows only where the floor lies lower)
    place(corner);
  }

  // header: [0..2] corner, [3] how far the eyes have yet to take to the dark, [4..6] mouth, [7] its radius, [8..10] the way out,
  // [11] water, [12..14] the pool: x and z from the corner, how far it reaches, [15] the hole in the roof: x and z from the
  // corner in quarter metres, x + 256 z
  void place(V corner_) {
    corner = corner_;
    mouth = corner + local_[0];
    water = water_ < -1e8f ? -1e9f : corner.y + water_;
    head();
    dirtyLo[0] = dirtyLo[1] = dirtyLo[2] = 0;
    dirtyHi[0] = X, dirtyHi[1] = Y, dirtyHi[2] = Z;
    dirty = true;
  }

  // the eyes: only the header changes
  void adapted(float a) {
    if (a == adapt) return;
    adapt = a;
    head();
    if (!dirty) {
      dirtyLo[0] = dirtyLo[1] = dirtyLo[2] = 0;
      dirtyHi[0] = dirtyHi[1] = dirtyHi[2] = 0;
    }
    dirty = true;
  }

  void head() {
    const float h[HEAD] = { corner.x, corner.y, corner.z, adapt,
                            mouth.x,  mouth.y,  mouth.z,  mouthR,
                            out.x,    out.y,    out.z,    water,
                            pool_[0], pool_[1], pool_[2], float(int(sky[0] * 4) + 256 * int(sky[1] * 4)) };
    std::memcpy(words.data(), h, sizeof h);
  }

  // the lumps of ore the walls still hold
  void ore(float out_[ROCKS]) const {
    for (int i = 0; i < ROCKS; i++) out_[i] = 0;
    const uint16_t* cells = reinterpret_cast<const uint16_t*>(words.data() + HEAD);
    for (size_t i = 0; i < size_t(X) * Y * Z; i++) {
      const float rock = detail::clampf(0.5f - (int(cells[i] & 255) - 128) / 127.f / CELL, 0, 1);
      if (rock > 0) out_[std::min(cells[i] >> 8 & 15, int(ROCKS) - 1)] += rock * CELL * CELL * CELL * 1000 / LUMP;
    }
  }

  // ---- asking it

  static int code(float d) { return int(std::lround(detail::clampf(d, -1, 1) * 127)) + 128; }

  uint16_t cell(int x, int y, int z) const {
    return reinterpret_cast<const uint16_t*>(words.data() + HEAD)[x + size_t(X) * (z + size_t(Z) * y)];
  }

  static float dist(uint16_t c) { return (int(c & 255) - 128) * (1.f / 127); }

  float at(V p) const {
    using detail::clampf, detail::mixf;
    const float qx = clampf(p.x / CELL - 0.5f, 0, X - 1.001f), qy = clampf(p.y / CELL - 0.5f, 0, Y - 1.001f),
                qz = clampf(p.z / CELL - 0.5f, 0, Z - 1.001f);
    const int i = int(qx), j = int(qy), k = int(qz);
    const float a = qx - i, b = qy - j, c = qz - k;
    auto D = [&](int u, int v, int w) { return dist(cell(i + u, j + v, k + w)); };
    return mixf(mixf(mixf(D(0, 0, 0), D(1, 0, 0), a), mixf(D(0, 1, 0), D(1, 1, 0), a), b),
                mixf(mixf(D(0, 0, 1), D(1, 0, 1), a), mixf(D(0, 1, 1), D(1, 1, 1), a), b), c);
  }

  V normal(V p) const {
    const float h = 0.12f;
    const V n{ at({ p.x + h, p.y, p.z }) - at({ p.x - h, p.y, p.z }), at({ p.x, p.y + h, p.z }) - at({ p.x, p.y - h, p.z }),
               at({ p.x, p.y, p.z + h }) - at({ p.x, p.y, p.z - h }) };
    const float l = length(n);
    return l > 1e-6f ? n * (1 / l) : V{ 0, 1, 0 };
  }

  int rockAt(V p) const {
    if (at(p) > 0) p = p - normal(p) * (at(p) + 0.1f);  // from the air: what the nearest wall is made of
    const int x = std::clamp(int(p.x / CELL), 0, X - 1), y = std::clamp(int(p.y / CELL), 0, Y - 1),
              z = std::clamp(int(p.z / CELL), 0, Z - 1);
    return std::min(int(cell(x, y, z) >> 8 & 15), int(ROCKS) - 1);
  }

  bool ray(V from, V dir, float most, float& t, V& n) const {
    const float l = length(dir);
    if (l < 1e-6f) return false;
    dir = dir * (1 / l);
    float s = 0, was = 0;
    for (int i = 0; i < 600 && s <= most; i++) {
      const V p = from + dir * s;
      const float d = at(p);
      if (d <= 0) {
        float lo = was, hi = s;
        for (int k = 0; k < 8; k++) {
          const float m = (lo + hi) / 2;
          (at(from + dir * m) > 0 ? lo : hi) = m;
        }
        t = hi;
        n = normal(from + dir * hi);
        return true;
      }
      was = s;
      s += std::max(d * 0.8f, 0.02f);
    }
    return false;
  }

  // ---- digging

  // stone: the pickaxe is of stone, iron stays where it is and stands out of the broken rock
  bool dig(V p, float r, float got[ROCKS], bool stone = false) {
    // the dig is kept rounded, so that doing it again from the save gives the same cave
    const uint32_t x = uint32_t(std::clamp(int(std::lround(p.x * 32)), 0, 2047)),
                   y = uint32_t(std::clamp(int(std::lround(p.y * 32)), 0, 1023)),
                   z = uint32_t(std::clamp(int(std::lround(p.z * 32)), 0, 2047)),
                   mm = uint32_t(std::clamp(int(std::lround(r * 1000)), 1, 4000));
    for (int i = 0; i < ROCKS; i++) got[i] = 0;
    bool changed = false;  // the distances may change where nothing was taken: that is kept too
    const bool took = carve({ x / 32.f, y / 32.f, z / 32.f }, mm / 1000.f, got, changed, stone);
    if (changed) dug.push_back(x | y << 11 | z << 21), dug.push_back(mm | (stone ? 1u << 16 : 0));
    return took;
  }

  std::vector<uint32_t> edits() const { return dug; }

  void redo(const std::vector<uint32_t>& e) {
    float got[ROCKS];
    for (size_t i = 0; i + 1 < e.size(); i += 2)
      dig({ (e[i] & 2047) / 32.f, (e[i] >> 11 & 1023) / 32.f, (e[i] >> 21) / 32.f }, (e[i + 1] & 0xffff) / 1000.f, got, e[i + 1] >> 16 & 1);
  }

  // ---- walking

  V walk(V eye, V wish, float dt, float& fall, bool jump, float eyeHeight = 1.7f) const {
    V feet{ eye.x, eye.y - eyeHeight, eye.z };
    dt = std::min(dt, 0.1f);
    const float speed = std::sqrt(wish.x * wish.x + wish.z * wish.z);
    const int n = std::max({ 1, int(std::ceil(speed * dt / 0.08f)), int(std::ceil(dt / 0.02f)) });
    const float h = dt / n;
    for (int s = 0; s < n; s++) {
      const float under = ground(feet);
      const bool stands = fall >= 0 && feet.y - under < 0.06f;
      // along: the move, then out of whatever it has run into
      V to{ feet.x + wish.x * h, feet.y, feet.z + wish.z * h };
      if (speed > 0 && push(to, eyeHeight)) {
        const float g = ground(to);
        // no climbing what is too steep, step by step
        const float rise = g - feet.y;
        if (rise < 0.36f && at({ to.x, std::max(g, feet.y) + eyeHeight, to.z }) > 0.1f &&
            (rise < 0.01f || normal({ to.x, g + 0.05f, to.z }).y > 0.55f ||
             at({ to.x + wish.x / speed * 0.3f, g + 0.45f, to.z + wish.z / speed * 0.3f }) > 0.2f))
          feet = to;
      }
      // up and down
      const float g = ground(feet);
      if (jump && stands) fall = -4.2f, jump = false;
      if (fall >= 0 && (g >= feet.y - 0.02f || (stands && feet.y - g < 0.36f))) {
        feet.y = g;
        fall = 0;
      } else {
        fall = std::min(fall + 9.81f * h, 20.f);
        float y = feet.y - fall * h;
        if (fall < 0 && at({ feet.x, y + eyeHeight, feet.z }) < 0.22f) y = feet.y, fall = 0;  // the head
        if (fall >= 0 && y <= g) y = g, fall = 0;
        feet.y = y;
      }
    }
    // never into rock: rather not move at all
    auto fits = [&](V f) {
      return at({ f.x, f.y + eyeHeight, f.z }) > 0.05f && at({ f.x, f.y + eyeHeight * 0.55f, f.z }) > 0.1f;
    };
    if (!fits(feet)) {
      const V was{ eye.x, eye.y - eyeHeight, eye.z };
      if (fits(was)) {
        fall = 0;
        return eye;
      }
      for (int k = 0; k < 20 && !fits(feet); k++) {  // began in rock: out towards the air
        const V m{ feet.x, feet.y + eyeHeight * 0.55f, feet.z };
        feet = feet + normal(m) * 0.1f;
      }
    }
    return { feet.x, feet.y + eyeHeight, feet.z };
  }

private:
  V local_[1]{};
  float water_ = -1e9f, pool_[3]{};
  std::vector<uint32_t> dug;

  // the body from knee to eyes is pushed out of the walls; false: it does not fit there
  bool push(V& f, float eyeHeight) const {
    const float low = 0.66f, high = std::max(eyeHeight - 0.05f, low);
    for (int it = 0; it < 4; it++) {
      bool clear = true;
      for (int k = 0; k < 4; k++) {
        const V c{ f.x, f.y + detail::mixf(low, high, k / 3.f), f.z };
        const float d = at(c);
        if (d >= 0.30f) continue;
        V n = normal(c);
        const float flat = std::sqrt(n.x * n.x + n.z * n.z);
        if (flat < 0.2f) {
          if (d < 0.18f && n.y < 0) return false;  // too low overhead
          continue;
        }
        const float by = std::min((0.30f - d) / flat, 0.12f);
        f.x += n.x / flat * by, f.z += n.z / flat * by;
        if (d < 0.27f) clear = false;
      }
      if (clear) return true;
    }
    for (int k = 0; k < 4; k++)
      if (at({ f.x, f.y + detail::mixf(low, high, k / 3.f), f.z }) < 0.20f) return false;
    return true;
  }

  // the height the feet would come to rest on
  float ground(V f) const {
    const float r = 0.16f;
    float y = f.y + 0.55f;
    if (at({ f.x, y, f.z }) < r) {
      y = f.y + r;
      if (at({ f.x, y, f.z }) < 0) return f.y + 0.4f;
    }
    for (int i = 0; i < 80; i++) {
      const float d = at({ f.x, y, f.z });
      if (d <= r + 0.004f) break;
      y -= std::max((d - r) * 0.8f, 0.004f);
      if (y < f.y - 30) break;
    }
    return y - r;
  }

  bool carve(V c, float r, float got[ROCKS], bool& changed, bool stone) {
    using namespace detail;
    const float reach = r * 1.2f + 1.0f;
    const float size[3] = { X * CELL, Y * CELL, Z * CELL }, cc[3] = { c.x, c.y, c.z };
    const int n[3] = { X, Y, Z };
    int lo[3], hi[3], clo[3] = { X, Y, Z }, chi[3] = { 0, 0, 0 };
    for (int a = 0; a < 3; a++) {
      lo[a] = std::clamp(int((cc[a] - reach) / CELL), 0, n[a]);
      hi[a] = std::clamp(int((cc[a] + reach) / CELL) + 1, 0, n[a]);
    }
    uint16_t* cells = reinterpret_cast<uint16_t*>(words.data() + HEAD);
    bool any = false;
    for (int y = lo[1]; y < hi[1]; y++)
      for (int z = lo[2]; z < hi[2]; z++)
        for (int x = lo[0]; x < hi[0]; x++) {
          const float px = (x + 0.5f) * CELL, py = (y + 0.5f) * CELL, pz = (z + 0.5f) * CELL;
          float s = r - length(V{ px, py, pz } - c);
          if (s <= -1) continue;
          // the stone breaks off in facets with sharp edges between them
          s += r * (0.18f * (std::fabs(noise(px * 3.6f, py * 4.4f, pz * 3.6f, seed + 30)) - 0.25f) +
                    0.07f * (std::fabs(noise(px * 8, py * 8, pz * 8, seed + 31)) - 0.25f));
          const float shell = std::min({ px, size[0] - px, py, size[1] - py, pz, size[2] - pz }) - SHELL - CELL / 2;
          const size_t i = x + size_t(X) * (z + size_t(Z) * y);
          const int was = cells[i] & 255, now = code(std::min(s, shell));
          if (now <= was || (stone && (cells[i] >> 8 & 15) == IRON)) continue;
          auto air = [](int b) { return clampf(0.5f + (b - 128) / 127.f / CELL, 0, 1); };
          const float out_ = air(now) - air(was);
          if (out_ > 0) got[std::min(cells[i] >> 8 & 15, int(ROCKS) - 1)] += out_ * CELL * CELL * CELL * 1000, any = true;
          // what the pickaxe has touched is fresh stone: no growth on it any more
          cells[i] = uint16_t((cells[i] & 0xff00 & ~FLOW) | now | (out_ > 0 ? BROKEN : 0));
          const int at_[3] = { x, y, z };
          for (int a = 0; a < 3; a++) clo[a] = std::min(clo[a], at_[a]), chi[a] = std::max(chi[a], at_[a] + 1);
        }
    changed = clo[0] < chi[0];
    if (changed) {
      for (int a = 0; a < 3; a++) {
        dirtyLo[a] = dirty ? std::min(dirtyLo[a], clo[a]) : clo[a];
        dirtyHi[a] = dirty ? std::max(dirtyHi[a], chi[a]) : chi[a];
      }
      dirty = true;
    }
    return any;
  }
};

}  // namespace cave
