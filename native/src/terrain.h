// AtomicsVoxelEngine native — mesh terrain for the procedural world.
//
// What you see in the world is this: a heightmap terrain of real triangle meshes, not voxels. A quadtree picks tiles
// around the camera (16 m tiles near, doubling outwards to 1 km), every tile is the same 64 x 64 quad grid, so detail
// falls off smoothly with distance. Each tile has a skirt (a strip hanging down along its edges) so neighbours of
// different detail never show cracks. Tiles are built on a background thread and uploaded under a time budget; a
// tile stays drawn until all four of its children are ready, so nothing ever pops to a hole.
//
// Physics does not use these meshes: a hidden voxel grid, generated from the same height function, is what props and
// both waters collide with (see docs/DIRECTION.md). Height comes from wg::heightAt with what the player dug (groundedit.h).
#pragma once
#include "glload.h"
#include "worldgen.h"
#include "mathx.h"
#include <vector>
#include <unordered_map>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <functional>
#include <cmath>
#include <algorithm>

namespace terrain {

constexpr int N = 64;                       // quads per tile side
constexpr int NV = (N + 1) * (N + 1) + 4 * (N + 1);
constexpr double LEAF = 16.0;               // smallest tile (m): 0.25 m vertex spacing
constexpr double ROOT = 1024.0;
constexpr int OC = 8, AZ = 2048;            // occluder cells per tile side; horizon bins round the camera

struct Vtx { float p[3]; float n[3]; uint8_t c[4]; };   // c: albedo rgb + wetness/rockiness

static const char* VS_SRC = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol;
uniform mat4 uView, uProj; uniform vec3 uOff; uniform vec3 uTileW;
out vec3 vN; out vec3 vCol; out vec3 vW; out vec3 vRel; out float vRock;
void main(){ vec3 p = aPos + uOff; vRel = p; vN = aNrm; vCol = aCol.rgb; vRock = aCol.a; vW = aPos + uTileW; gl_Position = uProj * uView * vec4(p, 1.0); })";
// SEA_GRID (seawater.h) goes in front of this. Sand: grains, wind ripples, wet where the sea has been, and under water the
// light that the waves above focus on it (caustics).
static const char* FS_SRC = R"(
layout(std430, binding = 10) readonly buffer Dep { float gH[]; }; layout(std430, binding = 11) readonly buffer Wat { vec4 gU[]; }; layout(std430, binding = 12) readonly buffer Gnd { float gB[]; };
uniform mat4 uView; uniform vec4 uSea; uniform vec2 uInWin, uEyeF; uniform ivec2 uEyeC; uniform vec3 uSun; uniform float uSeaT;   // uSea: window corner (cells), sea level under the eye, 1 simulated / 0.5 flat sea / 0 none
int at(ivec2 c) { return slotAt(ivec2(uSea.xy), c); }
float focusAt(vec2 l, vec2 p, float depth, float px, bool sim) {   // how strongly the bent sun rays converge at a point `depth` metres down
  vec3 R = refract(-uSun, vec3(0, 1, 0), 0.75), H; vec2 g, off = -R.xz / max(-R.y, 0.2) * depth; ripples(p + off, uSeaT, px, smoothstep(0.0, 0.2, depth), g, H);
  if (sim && px < 0.3) { ivec2 c = ivec2(floor((l + off) / 0.25)); int s = at(c), a = at(c + ivec2(1, 0)), b = at(c - ivec2(1, 0)), d = at(c + ivec2(0, 1)), e = at(c - ivec2(0, 1));
    if (min(min(gH[a], gH[b]), min(gH[d], gH[e])) > 0.05) { float m = 2.0 * (gB[s] + gH[s]); H += 0.35 * clamp(vec3(gB[a] + gH[a] + gB[b] + gH[b] - m, gB[d] + gH[d] + gB[e] + gH[e] - m, 0.0) * 16.0, vec3(-1.5), vec3(1.5)); } }
  H *= 0.8 * min(depth, 2.5); float J = abs((1.0 - H.x) * (1.0 - H.y) - H.z * H.z); return mix(min(0.55 / max(J, 0.16), 3.0) + 0.25, 1.0, smoothstep(1.5, 6.0, depth));
}
in vec3 vN; in vec3 vCol; in vec3 vW; in vec3 vRel; in float vRock; layout(location=0) out vec4 oAlb; layout(location=1) out vec4 oNrm;
float h2(vec2 p){ return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vn(vec2 p){ vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h2(i), h2(i + vec2(1,0)), f.x), mix(h2(i + vec2(0,1)), h2(i + vec2(1,1)), f.x), f.y); }
void main(){
  // detail: small colour mottling so the ground never reads as one flat colour, fading out with distance
  float d = length(dFdx(vW.xz)) + length(dFdy(vW.xz));
  float m = vn(vW.xz * 0.9) * 0.55 + vn(vW.xz * 3.7) * 0.3 + vn(vW.xz * 13.0) * 0.15 * clamp(1.0 - d * 8.0, 0.0, 1.0);
  vec3 c = vCol * (0.84 + 0.32 * m);
  c = mix(c, c * vec3(0.92, 0.95, 1.0), vRock * (vn(vW.xz * 0.35 + 9.0)));
  vec3 n = normalize(vN); float px = max(length(dFdx(vRel.xz)), length(dFdy(vRel.xz))), sand = 1.0 - smoothstep(0.05, 0.20, distance(vCol, vec3(0.62, 0.55, 0.40))), wet = 0.0, depth = 0.0, shine = 0.0;
  if (uSea.w > 0.25) {
    vec2 l = vRel.xz + uInWin; bool sim = uSea.w > 0.75 && all(greaterThan(l, vec2(1.0))) && all(lessThan(l, vec2(127.0))); float over = vRel.y - uSea.z;
    if (sim) { vec2 q = l / 0.25 - 0.5; ivec2 b = ivec2(floor(q)); vec2 t = q - vec2(b); float lv = 0.0, k = 0.0;
      for (int i = 0; i < 4; i++) { ivec2 o = ivec2(i & 1, i >> 1); int s = at(b + o); float w = (o.x == 1 ? t.x : 1.0 - t.x) * (o.y == 1 ? t.y : 1.0 - t.y); wet += w * gU[s].w; if (gH[s] > 0.004) { k += w; lv += w * (gB[s] + gH[s]); } }
      if (k > 0.35) depth = max(0.0, lv / k - vW.y); }   // vW.y: true height
    else { depth = max(0.0, -over); wet = sand * smoothstep(0.35, 0.05, over); }
    if (depth > 0.003) wet = 1.0;
    if (sand > 0.0 && px < 0.12) {   // grains: cells of 2.2 and 6 mm, counted in whole cells so they stay sharp anywhere in the world
      vec2 q = (vRel.xz + uEyeF) / 0.25; ivec2 b = ivec2(floor(q)); vec2 f = q - vec2(b); b += uEyeC; float g1 = clamp(1.5 - px * 260.0, 0.0, 1.0), g2 = clamp(1.5 - px * 60.0, 0.0, 1.0), dry = 1.0 - smoothstep(0.05, 0.45, wet);
      vec3 h1 = g1 > 0.0 ? hash3(b * 112 + ivec2(f * 112.0), 1) : vec3(0.5), h3 = g2 > 0.0 ? hash3(b * 42 + ivec2(f * 42.0), 2) : vec3(0.5); vec2 g = (h1.xy - 0.5) * 0.5 * g1 * (1.0 - 0.6 * wet) + (h3.xy - 0.5) * 0.22 * g2 * (1.0 - 0.7 * wet);
      if (dry > 0.0) { float w = vW.x * 46.0 + 5.0 * vnoise(vW.xz * 1.7) + 1.5 * sin(vW.z * 5.0 + 3.0 * vnoise(vW.xz)); g += vec2(1.0, 0.15) * cos(w) * 0.10 * dry * smoothstep(0.35, 0.7, vnoise(vW.xz * 0.6 + 9.0)) * clamp(2.0 - px * 60.0, 0.0, 1.0); }
      n = normalize(n + vec3(-g.x, 0.0, -g.y) * sand); c *= mix(1.0, mix(1.0, 0.86 + 0.28 * h1.z, g1) * mix(1.0, 0.94 + 0.12 * h3.z, g2), sand);
    }
    c *= mix(vec3(1.0), vec3(0.70, 0.67, 0.62), smoothstep(0.1, 0.8, wet)); shine = smoothstep(0.72, 0.99, wet) * sand;   // water between the grains traps light
    if (depth > 0.003) { shine = 0.0; float sunY = max(-refract(-uSun, vec3(0, 1, 0), 0.75).y, 0.3); c = pow(pow(c, vec3(2.2)) * exp(-vec3(0.46, 0.105, 0.075) * depth / sunY) * mix(1.0, focusAt(l, vW.xz, depth, max(px, 0.004), sim), 0.8), vec3(1.0 / 2.2)); }
  }
  n = normalize(mat3(uView) * n); oAlb = vec4(min(c, vec3(1.0)), 1.0 - 0.5 * shine); oNrm = vec4(n * 0.5 + 0.5, 1.0); })";

struct Tile {
  int level; long long ix, iz;              // level 0 = ROOT size; size = ROOT / 2^level
  GLuint vao = 0, vbo = 0; bool ready = false, queued = false, stale = false; int lastUsed = 0;
  float hmin = 0, hmax = 0; float cmin[OC * OC] = {};   // cmin: lowest ground in each of 8 x 8 cells (and their neighbours), the tile as an occluder
};

struct System {
  wg::Params P;
  std::string water;                                   // GLSL put in front of the fragment shader (sea::SEA_GRID)
  std::function<void(GLuint)> ground;                  // sets the uniforms that tell the ground about the sea
  GLuint prog = 0, ibo = 0; int indexCount = 0, frameNo = 0;
  std::unordered_map<uint64_t, Tile> tiles;
  double viewRadius = 3000;
  int maxLevel = 6;                        // ROOT / 2^6 = 16 m
  // background builder
  struct Job { uint64_t key; int level; long long ix, iz; std::vector<Vtx> v; float hmin, hmax; double pri; float cmin[OC * OC]; };
  std::mutex mu; std::condition_variable cv; std::vector<Job> todo; std::deque<Job> done; std::thread worker[4]; std::atomic<bool> quit{ false };   // workers run below normal priority: they never preempt the frame thread
  int drawnTiles = 0, pendingTiles = 0; double uploadBudgetMs = 2.0;
  struct Draw { const Tile* t; float off[3]; };
  std::vector<Draw> draws;

  static uint64_t key(int level, long long ix, long long iz) { return ((uint64_t)level << 58) | (((uint64_t)(ix + (1ll << 28)) & 0x1FFFFFFF) << 29) | ((uint64_t)(iz + (1ll << 28)) & 0x1FFFFFFF); }
  static double size(int level) { return ROOT / double(1 << level); }

  double height(double x, double z) const { return wg::heightAt(P, x, z); }   // what the player dug is in there

  bool init(std::string& err) {
    prog = compileProgram((std::string("#version 450\n") + VS_SRC).c_str(), ("#version 450\n" + water + FS_SRC).c_str(), err); if (!prog) return false;
    // shared index buffer: grid + 4 skirts
    std::vector<uint16_t> idx;
    auto gi = [](int x, int z) { return (uint16_t)(x + (N + 1) * z); };
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
      uint16_t a = gi(x, z), b = gi(x + 1, z), c = gi(x, z + 1), d = gi(x + 1, z + 1);
      idx.insert(idx.end(), { a, c, b, b, c, d });
    }
    int base = (N + 1) * (N + 1);
    // skirt e: 0 = z=0 edge, 1 = x=N edge, 2 = z=N edge, 3 = x=0 edge; skirt vertex k sits below edge vertex k
    for (int e = 0; e < 4; e++) for (int k = 0; k < N; k++) {
      auto ev = [&](int kk) -> uint16_t { switch (e) { case 0: return gi(kk, 0); case 1: return gi(N, kk); case 2: return gi(kk, N); default: return gi(0, kk); } };
      uint16_t a = ev(k), b = ev(k + 1), sa = (uint16_t)(base + e * (N + 1) + k), sb = (uint16_t)(sa + 1);
      // both windings: skirts are seen from either side
      idx.insert(idx.end(), { a, b, sa, sa, b, sb, a, sa, b, sa, sb, b });
    }
    indexCount = (int)idx.size();
    glGenBuffers(1, &ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * 2, idx.data(), GL_STATIC_DRAW);
    for (auto& w : worker) { w = std::thread([this] { run(); }); SetThreadPriority((HANDLE)w.native_handle(), THREAD_PRIORITY_BELOW_NORMAL); }
    return true;
  }
  ~System() { shutdown(); }
  void shutdown() { quit = true; cv.notify_all(); for (auto& w : worker) if (w.joinable()) w.join(); }

  void clear() {
    { std::lock_guard<std::mutex> l(mu); todo.clear(); done.clear(); }
    for (auto& [k, t] : tiles) { if (t.vao) glDeleteVertexArrays(1, &t.vao); if (t.vbo) glDeleteBuffers(1, &t.vbo); }
    tiles.clear();
  }

  // colour of the ground at a point: sand by the sea, grass by moisture, rock on slopes, snow high and cold
  void colourAt(double x, double z, double h, double slope, uint8_t* c) const {
    wg::Sample s = wg::sample(P, x, z);
    double above = h - P.seaY, moved = std::fabs(h - s.h);
    auto mixc = [](const double* a, const double* b, double t, double* o) { for (int i = 0; i < 3; i++) o[i] = a[i] + (b[i] - a[i]) * t; };
    const double sand[3] = { 0.62, 0.55, 0.40 }, lush[3] = { 0.17, 0.31, 0.08 }, dry[3] = { 0.36, 0.38, 0.16 }, dark[3] = { 0.12, 0.23, 0.06 },
                 rock[3] = { 0.40, 0.38, 0.35 }, snow[3] = { 0.88, 0.90, 0.93 }, seabed[3] = { 0.54, 0.48, 0.35 };
    double g[3], o[3];
    double m = std::clamp(s.moist * 1.6 + 0.5 + wg::simplex(x / 9.0, z / 9.0, P.seed + 9) * 0.25, 0.0, 1.0);
    if (m < 0.5) mixc(dry, lush, m * 2, g); else mixc(lush, dark, (m - 0.5) * 2, g);
    if (moved > 0.01) { const double soil[3] = { 0.25, 0.17, 0.10 }; mixc(g, soil, wg::smooth(0.02, 0.12, moved), g); }   // turf cut away or buried
    double beach = wg::smooth(0.9, 0.2, s.h - P.seaY) * wg::smooth(0.16, 0.08, s.cont);   // only along the coast, not in inland hollows
    mixc(g, above < -0.3 ? seabed : sand, beach, o);
    double rk = wg::smooth(0.55, 0.95, slope) * (1 - wg::smooth(0.02, 0.12, moved)); mixc(o, rock, rk, o);
    double sn = wg::smooth(-0.45, -0.65, s.temp) * wg::smooth(14 * P.amp, 20 * P.amp, above) * (1 - rk * 0.7); mixc(o, snow, sn, o);
    for (int i = 0; i < 3; i++) c[i] = (uint8_t)std::clamp(o[i] * 255.0, 0.0, 255.0);
    c[3] = (uint8_t)(rk * 255);
  }

  void build(Job& j) const {
    double sz = size(j.level), step = sz / N, x0 = j.ix * sz, z0 = j.iz * sz;
    // heights on a grid with a one-sample border for normals
    int W = N + 3; std::vector<double> H((size_t)W * W);
    for (int z = 0; z < W; z++) for (int x = 0; x < W; x++) H[(size_t)z * W + x] = height(x0 + (x - 1) * step, z0 + (z - 1) * step);
    j.v.resize(NV); float hmin = 1e9f, hmax = -1e9f;
    for (int z = 0; z <= N; z++) for (int x = 0; x <= N; x++) {
      double h = H[(size_t)(z + 1) * W + x + 1];
      double hx = H[(size_t)(z + 1) * W + x + 2] - H[(size_t)(z + 1) * W + x], hz = H[(size_t)(z + 2) * W + x + 1] - H[(size_t)z * W + x + 1];
      double nx = -hx, ny = 2 * step, nz = -hz, l = std::sqrt(nx * nx + ny * ny + nz * nz); nx /= l; ny /= l; nz /= l;
      Vtx& v = j.v[x + (N + 1) * z];
      v.p[0] = float(x * step); v.p[1] = float(h); v.p[2] = float(z * step);
      v.n[0] = float(nx); v.n[1] = float(ny); v.n[2] = float(nz);
      colourAt(x0 + x * step, z0 + z * step, h, std::sqrt(1 - ny * ny) / std::max(ny, 0.05), v.c);
      hmin = std::min(hmin, (float)h); hmax = std::max(hmax, (float)h);
    }
    double drop = std::max(0.6, step * 3);
    int base = (N + 1) * (N + 1);
    for (int e = 0; e < 4; e++) for (int k = 0; k <= N; k++) {
      int x = e == 1 ? N : e == 3 ? 0 : k, z = e == 0 ? 0 : e == 2 ? N : k;
      Vtx v = j.v[x + (N + 1) * z]; v.p[1] -= (float)drop; j.v[base + e * (N + 1) + k] = v;
    }
    j.hmin = hmin - (float)drop; j.hmax = hmax;
    float c[OC * OC]; const int q = N / OC;
    for (int cz = 0; cz < OC; cz++) for (int cx = 0; cx < OC; cx++) { float lo = 1e9f;
      for (int z = cz * q; z <= cz * q + q; z++) for (int x = cx * q; x <= cx * q + q; x++) lo = std::min(lo, j.v[x + (N + 1) * z].p[1]); c[cz * OC + cx] = lo; }
    for (int cz = 0; cz < OC; cz++) for (int cx = 0; cx < OC; cx++) { float lo = 1e9f;
      for (int z = std::max(0, cz - 1); z <= std::min(OC - 1, cz + 1); z++) for (int x = std::max(0, cx - 1); x <= std::min(OC - 1, cx + 1); x++) lo = std::min(lo, c[z * OC + x]); j.cmin[cz * OC + cx] = lo; }
  }
  void run() {
    for (;;) {
      Job j;
      { std::unique_lock<std::mutex> l(mu); cv.wait(l, [&] { return quit || !todo.empty(); }); if (quit) return;
        auto it = std::min_element(todo.begin(), todo.end(), [](const Job& a, const Job& b) { return a.pri < b.pri; });
        j = std::move(*it); *it = std::move(todo.back()); todo.pop_back(); }
      build(j);
      { std::lock_guard<std::mutex> l(mu); done.push_back(std::move(j)); }
    }
  }

  void request(Tile& t, double pri) {
    if (t.ready || t.queued) return; t.queued = true;
    Job j; j.key = key(t.level, t.ix, t.iz); j.level = t.level; j.ix = t.ix; j.iz = t.iz; j.pri = pri;
    { std::lock_guard<std::mutex> l(mu); todo.push_back(std::move(j)); } cv.notify_one();
  }
  Tile& get(int level, long long ix, long long iz) {
    auto& t = tiles[key(level, ix, iz)]; t.level = level; t.ix = ix; t.iz = iz; return t;
  }
  void upload(Job& j) {
    auto it = tiles.find(j.key); if (it == tiles.end()) return;
    Tile& t = it->second;
    if (!t.vao) { glGenVertexArrays(1, &t.vao); glGenBuffers(1, &t.vbo); }
    glBindVertexArray(t.vao); glBindBuffer(GL_ARRAY_BUFFER, t.vbo); glBufferData(GL_ARRAY_BUFFER, j.v.size() * sizeof(Vtx), j.v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (void*)24);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBindVertexArray(0);
    t.ready = true; t.queued = t.stale;
    if (t.stale) { t.stale = false; Job k; k.key = j.key; k.level = j.level; k.ix = j.ix; k.iz = j.iz; k.pri = -1; { std::lock_guard<std::mutex> l(mu); todo.push_back(std::move(k)); } cv.notify_one(); }   // dug again while it was being built
    t.hmin = j.hmin; t.hmax = j.hmax; memcpy(t.cmin, j.cmin, sizeof t.cmin);
  }
  // rebuild every resident tile touching a box (after a terraform edit)
  void invalidate(double x0, double z0, double x1, double z1) {
    for (auto& [k, t] : tiles) { double s = size(t.level), tx = t.ix * s, tz = t.iz * s;
      if (tx > x1 || tz > z1 || tx + s < x0 || tz + s < z0) continue;
      if (t.queued) t.stale = true; else if (t.ready) { t.queued = true; Job j; j.key = k; j.level = t.level; j.ix = t.ix; j.iz = t.iz; j.pri = -1;
        { std::lock_guard<std::mutex> l(mu); todo.push_back(std::move(j)); } cv.notify_one(); } }
  }

  // ---- occlusion: tiles are visited strictly front to back, so one horizon (highest ground slope so far per direction)
  // is enough. A tile whose highest point is under the horizon in every direction it spans is behind a hill: skipped,
  // children included. Directions use the diamond angle (no atan2): monotone round the circle, 0..4.
  bool occlude = true; int hiddenTiles = 0; std::vector<float> hor;
  static double dia(double x, double z) { double a = std::fabs(x) + std::fabs(z); if (a < 1e-9) return 0; double t = z / a; return x >= 0 ? (t >= 0 ? t : 4 + t) : 2 - t; }
  // direction interval [a, b] of a box not containing the camera, b may pass 4 (wraps); false when the camera is inside
  static bool span(double x0, double z0, double x1, double z1, double& a, double& b) {
    if (x0 <= 0 && x1 >= 0 && z0 <= 0 && z1 >= 0) return false;
    double c = dia((x0 + x1) * 0.5, (z0 + z1) * 0.5), lo = 0, hi = 0; const double X[2] = { x0, x1 }, Z[2] = { z0, z1 };
    for (int k = 0; k < 4; k++) { double d = dia(X[k & 1], Z[k >> 1]) - c; if (d > 2) d -= 4; if (d < -2) d += 4; lo = std::min(lo, d); hi = std::max(hi, d); }
    a = c + lo; b = c + hi; if (a < 0) { a += 4; b += 4; } return true;
  }
  static double nearD(double x0, double z0, double x1, double z1) { double x = std::max(0.0, std::max(x0, -x1)), z = std::max(0.0, std::max(z0, -z1)); return std::sqrt(x * x + z * z); }
  static double farD(double x0, double z0, double x1, double z1) { double x = std::max(std::fabs(x0), std::fabs(x1)), z = std::max(std::fabs(z0), std::fabs(z1)); return std::sqrt(x * x + z * z); }
  bool behindHills(double x0, double z0, double s, double top) const {
    double a, b; if (!span(x0, z0, x0 + s, z0 + s, a, b)) return false;
    double m = (top > 0 ? top / std::max(nearD(x0, z0, x0 + s, z0 + s), 1e-3) : top / farD(x0, z0, x0 + s, z0 + s)) + 0.002;
    int i0 = (int)(a * (AZ / 4)), i1 = (int)(b * (AZ / 4)); for (int i = i0; i <= i1; i++) if (hor[i & (AZ - 1)] < m) return false;
    return true;
  }
  void addOccluder(const Tile& t, double x0, double z0, double s, double ey) {
    double q = s / OC;
    for (int cz = 0; cz < OC; cz++) for (int cx = 0; cx < OC; cx++) {
      double X = x0 + cx * q, Z = z0 + cz * q, a, b; if (!span(X, Z, X + q, Z + q, a, b)) continue;
      double h = t.cmin[cz * OC + cx] - ey; float m = float(h > 0 ? h / farD(X, Z, X + q, Z + q) : h / std::max(nearD(X, Z, X + q, Z + q), 1e-3));
      int i0 = (int)std::ceil(a * (AZ / 4) - 0.5), i1 = (int)std::floor(b * (AZ / 4) - 0.5);   // bins whose centre the cell covers
      for (int i = i0; i <= i1; i++) { float& o = hor[i & (AZ - 1)]; if (m > o) o = m; }
    }
  }

  // per frame: take finished tiles, pick the tile set, request what is missing. ex/ey/ez = camera (world m)
  void update(double ex, double ey, double ez, const float (*planes)[4]) {
    frameNo++;
    double t0 = clock();
    for (;;) {
      Job j; { std::lock_guard<std::mutex> l(mu); if (done.empty()) break; j = std::move(done.front()); done.pop_front(); }
      upload(j);
      if ((clock() - t0) * 1000.0 / CLOCKS_PER_SEC > uploadBudgetMs) break;
    }
    draws.clear(); drawnTiles = 0;
    double rs = ROOT; long long r0 = (long long)std::floor((ex - viewRadius) / rs), r1 = (long long)std::floor((ex + viewRadius) / rs);
    long long q0 = (long long)std::floor((ez - viewRadius) / rs), q1 = (long long)std::floor((ez + viewRadius) / rs);
    hor.assign(AZ, -1e9f); hiddenTiles = 0;
    { long long cx = (long long)std::floor(ex / rs), cz = (long long)std::floor(ez / rs); static std::vector<std::pair<long long, std::pair<long long, long long>>> order; order.clear();
      for (long long iz = q0; iz <= q1; iz++) for (long long ix = r0; ix <= r1; ix++) order.push_back({ std::llabs(ix - cx) + std::llabs(iz - cz), { ix, iz } });
      std::sort(order.begin(), order.end());   // any ray from the camera meets squares of a grid in this order
      for (auto& o : order) visit(0, o.second.first, o.second.second, ex, ey, ez, planes); }
    { std::lock_guard<std::mutex> l(mu); pendingTiles = (int)todo.size(); }
    // forget tiles unused for a while (GL frees: a few per frame)
    if ((frameNo & 31) == 0) {
      int freed = 0;
      for (auto it = tiles.begin(); it != tiles.end() && freed < 64;) {
        Tile& t = it->second;
        if (!t.queued && frameNo - t.lastUsed > 240) { if (t.vao) glDeleteVertexArrays(1, &t.vao); if (t.vbo) glDeleteBuffers(1, &t.vbo); it = tiles.erase(it); freed++; }
        else ++it;
      }
    }
  }
  // returns true if this tile (or its children) covered its area this frame
  bool visit(int level, long long ix, long long iz, double ex, double ey, double ez, const float (*planes)[4]) {
    double s = size(level), x0 = ix * s, z0 = iz * s;
    double nx = std::clamp(ex, x0, x0 + s), nz = std::clamp(ez, z0, z0 + s), dist = std::hypot(nx - ex, nz - ez);
    if (dist > viewRadius) return true;
    Tile& t = get(level, ix, iz); t.lastUsed = frameNo;
    // frustum (only once heights are known)
    if (t.ready) {
      double bx0 = x0 - ex, bx1 = bx0 + s, bz0 = z0 - ez, bz1 = bz0 + s, by0 = t.hmin - ey, by1 = t.hmax - ey;
      for (int p = 0; p < 6; p++) { const float* P = planes[p];
        double px = P[0] >= 0 ? bx1 : bx0, py = P[1] >= 0 ? by1 : by0, pz = P[2] >= 0 ? bz1 : bz0;
        if (P[0] * px + P[1] * py + P[2] * pz + P[3] < 0) return true; }
      if (occlude && behindHills(bx0, bz0, s, by1 + s * 0.01)) {   // finer children can stand a little above this tile's samples
        hiddenTiles++; return true; }
    }
    double dy = std::max(0.0, std::fabs(ey - (t.ready ? (t.hmin + t.hmax) * 0.5 : ey)) - s * 0.5);
    bool split = level < maxLevel && std::hypot(dist, dy) < s * 1.6;
    if (split) {
      bool all = true;
      for (int k = 0; k < 4; k++) { Tile& c = get(level + 1, ix * 2 + (k & 1), iz * 2 + (k >> 1)); c.lastUsed = frameNo; if (!c.ready) { all = false; request(c, dist + s * 0.25 * level); } }
      if (all || !t.ready) {
        bool covered = true; const int near4 = (ex > x0 + s * 0.5 ? 1 : 0) | (ez > z0 + s * 0.5 ? 2 : 0);   // nearest quadrant first, the opposite one last
        for (int kk = 0; kk < 4; kk++) { int k = kk ^ near4; covered &= visit(level + 1, ix * 2 + (k & 1), iz * 2 + (k >> 1), ex, ey, ez, planes); }
        if (covered || !t.ready) return covered;
      }
    }
    if (!t.ready) { request(t, dist); return false; }
    Draw d; d.t = &t; d.off[0] = float(x0 - ex); d.off[1] = float(-ey); d.off[2] = float(z0 - ez); draws.push_back(d); drawnTiles++;
    if (occlude) addOccluder(t, x0 - ex, z0 - ez, s, ey);
    return true;
  }
  void draw(const float* view, const float* proj, double ex, double ez) {
    glUseProgram(prog); glEnable(GL_CULL_FACE);
    glUniformMatrix4fv(glGetUniformLocation(prog, "uView"), 1, GL_FALSE, view); glUniformMatrix4fv(glGetUniformLocation(prog, "uProj"), 1, GL_FALSE, proj);
    if (ground) ground(prog);
    GLint lo = glGetUniformLocation(prog, "uOff"), lw = glGetUniformLocation(prog, "uTileW");
    for (auto& d : draws) {
      double s = size(d.t->level);
      float tw[3] = { float(std::fmod(d.t->ix * s, 4096.0)), 0.0f, float(std::fmod(d.t->iz * s, 4096.0)) };
      glUniform3fv(lo, 1, d.off); glUniform3fv(lw, 1, tw);
      glBindVertexArray(d.t->vao); glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_SHORT, nullptr);
    }
    glBindVertexArray(0);
  }
};

} // namespace terrain
