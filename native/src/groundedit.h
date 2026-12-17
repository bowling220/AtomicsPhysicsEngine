// What the player has dug away or piled up in the streamed world: a height offset on a 25 cm lattice (the vertices of
// the finest terrain tiles), kept in blocks of 8 m. wg::heightAt adds it, so the drawn ground, the hidden collision
// voxels, the sea floor and loose water all follow one edit. Written by the frame thread, read by the builder threads.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <array>
#include <shared_mutex>
#include <mutex>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <algorithm>

namespace groundedit {

constexpr double CELL = 0.25;
constexpr int B = 32;   // lattice points along a block

struct Edits {
  std::unordered_map<uint64_t, std::array<float, B * B>> blocks; mutable std::shared_mutex mu;
  std::atomic<bool> any{ false }; std::atomic<uint32_t> version{ 0 }; bool dirty = false;

  static int fl(int a) { return a >= 0 ? a / B : -((-a + B - 1) / B); }
  static uint64_t key(int bx, int bz) { return ((uint64_t)(uint32_t)bx << 32) | (uint32_t)bz; }
  float raw(int x, int z) const { int bx = fl(x), bz = fl(z); auto it = blocks.find(key(bx, bz)); return it == blocks.end() ? 0.f : it->second[(size_t)(z - bz * B) * B + (x - bx * B)]; }
  // offset at a point (m), bilinear
  double at(double x, double z) const {
    if (!any.load(std::memory_order_relaxed)) return 0;
    double u = x / CELL, w = z / CELL; int ix = (int)std::floor(u), iz = (int)std::floor(w); u -= ix; w -= iz;
    std::shared_lock<std::shared_mutex> l(mu);
    return (raw(ix, iz) * (1 - u) + raw(ix + 1, iz) * u) * (1 - w) + (raw(ix, iz + 1) * (1 - u) + raw(ix + 1, iz + 1) * u) * w;
  }
  // is anything changed inside a box (m)? May say yes for a box beside a change, never no for a changed one
  bool touches(double x0, double z0, double x1, double z1) const {
    if (!any.load(std::memory_order_relaxed)) return false; std::shared_lock<std::shared_mutex> l(mu);
    for (int bz = fl((int)std::floor(z0 / CELL)); bz <= fl((int)std::floor(z1 / CELL) + 1); bz++) for (int bx = fl((int)std::floor(x0 / CELL)); bx <= fl((int)std::floor(x1 / CELL) + 1); bx++) if (blocks.count(key(bx, bz))) return true;
    return false;
  }
  void clear() { std::unique_lock<std::shared_mutex> l(mu); blocks.clear(); any = false; dirty = false; version++; }
  // put back a patch of lattice points, w x h from (x0, z0)
  void write(int x0, int z0, int w, int h, const std::vector<double>& d) {
    std::unique_lock<std::shared_mutex> l(mu);
    for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) { float v = (float)d[(size_t)z * w + x]; int X = x0 + x, Z = z0 + z, bx = fl(X), bz = fl(Z); uint64_t k = key(bx, bz); auto it = blocks.find(k);
      if (it == blocks.end()) { if (v == 0.f) continue; it = blocks.emplace(k, std::array<float, B * B>{}).first; } it->second[(size_t)(Z - bz * B) * B + (X - bx * B)] = v; }
    any = !blocks.empty(); dirty = true; version++;
  }
  double litres() const { std::shared_lock<std::shared_mutex> l(mu); double s = 0; for (auto& [k, b] : blocks) for (float v : b) s += v; return s * CELL * CELL * 1000; }

  bool save(const wchar_t* path) const {
    std::shared_lock<std::shared_mutex> l(mu); std::wstring tmp = std::wstring(path) + L".tmp"; FILE* f = _wfopen(tmp.c_str(), L"wb"); if (!f) return false;
    uint32_t head[2] = { 0x31444E47u, (uint32_t)blocks.size() }; bool ok = fwrite(head, 4, 2, f) == 2;
    for (auto& [k, b] : blocks) ok = ok && fwrite(&k, 8, 1, f) == 1 && fwrite(b.data(), 4, B * B, f) == B * B;
    ok = fclose(f) == 0 && ok; return ok && MoveFileExW(tmp.c_str(), path, MOVEFILE_REPLACE_EXISTING);   // a crash while saving never costs the old file
  }
  void load(const wchar_t* path) {
    clear(); FILE* f = _wfopen(path, L"rb"); if (!f) return; uint32_t head[2] = {}; std::unique_lock<std::shared_mutex> l(mu);
    if (fread(head, 4, 2, f) == 2 && head[0] == 0x31444E47u) for (uint32_t i = 0; i < head[1]; i++) { uint64_t k; std::array<float, B * B> b; if (fread(&k, 8, 1, f) != 1 || fread(b.data(), 4, B * B, f) != B * B) break; for (float& v : b) if (!(std::fabs(v) < 100.f)) v = 0; blocks[k] = b; }
    fclose(f); any = !blocks.empty();
  }
};
inline Edits& edits() { static Edits e; return e; }

enum Tool { DIG, RAISE, SMOOTH, LEVEL };
struct Box { double x0, z0, x1, z1; bool changed = false; };

// One dab of a brush of radius R at (cx, cz). land(x, z, h, slope): the ground as generated and the steepest
// slope loose ground holds there. What is dug or piled slides down until it rests, and sliding neither makes nor loses any.
inline Box dab(Tool tool, double cx, double cz, double R, double strength, double level, double floorY, double topY,
               const std::function<void(double, double, double&, double&)>& land) {
  Edits& E = edits(); int m = (int)std::ceil(R / CELL) + 10, x0 = (int)std::floor(cx / CELL) - m, z0 = (int)std::floor(cz / CELL) - m, W = 2 * m + 2;
  std::vector<double> g((size_t)W * W), d(g.size()), s(g.size()), was;
  for (int z = 0; z < W; z++) for (int x = 0; x < W; x++) { size_t i = (size_t)z * W + x; double X = (x0 + x) * CELL, Z = (z0 + z) * CELL; land(X, Z, g[i], s[i]); s[i] *= CELL; d[i] = E.raw(x0 + x, z0 + z); }
  was = d; double mean = 0, mw = 0;
  auto weight = [&](int x, int z) { double q = std::hypot((x0 + x) * CELL - cx, (z0 + z) * CELL - cz) / R; return q < 1 ? (1 - q * q) * (1 - q * q) : 0.0; };
  for (int z = 0; z < W; z++) for (int x = 0; x < W; x++) { size_t i = (size_t)z * W + x; double w = weight(x, z); mean += w * (g[i] + d[i]); mw += w; }
  mean /= std::max(mw, 1e-9);
  for (int z = 1; z < W - 1; z++) for (int x = 1; x < W - 1; x++) { double w = weight(x, z); if (w <= 0) continue; size_t i = (size_t)z * W + x; double h = g[i] + d[i], to = h;
    if (tool == DIG) to = h - w * strength * std::min(0.22, R * 0.35); else if (tool == RAISE) to = h + w * strength * std::min(0.22, R * 0.35);
    else if (tool == SMOOTH) { double av = 0; for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) av += g[i + k * W + j] + was[i + k * W + j]; to = h + (av / 9 - h) * std::min(1.0, w * 2) * strength; }
    else to = h + (level - h) * std::min(1.0, w * 3) * strength * 0.5;
    d[i] = std::clamp(to, std::min(h, floorY), std::max(h, topY)) - g[i]; }
  for (int it = 0; it < 60; it++) { double most = 0;   // slide: half of what is too steep moves down, only where the ground was disturbed
    for (int a = 0; a < 2; a++) for (int odd = 0; odd < 2; odd++) for (int z = 1; z < W - 1 - a; z++) for (int x = 1; x < W - 1 - (1 - a); x++) {
      if (((a ? z : x) & 1) != odd) continue; size_t i = (size_t)z * W + x, j = i + (a ? W : 1); if (d[i] == 0 && d[j] == 0) continue;
      double lim = std::max(0.5 * (s[i] + s[j]), std::fabs(g[i] - g[j])), h = g[i] + d[i] - g[j] - d[j], over = std::fabs(h) - lim; if (over <= 1e-4) continue;
      double q = 0.5 * over * (h > 0 ? 1 : -1); d[i] -= q; d[j] += q; most = std::max(most, over); }
    if (most < 0.004) break; }
  Box o{ 1e18, 1e18, -1e18, -1e18 };
  for (int z = 0; z < W; z++) for (int x = 0; x < W; x++) { size_t i = (size_t)z * W + x; if (std::fabs(d[i] - was[i]) < 1e-6) { d[i] = was[i]; continue; } o.changed = true;
    o.x0 = std::min(o.x0, (x0 + x - 1) * CELL); o.x1 = std::max(o.x1, (x0 + x + 1) * CELL); o.z0 = std::min(o.z0, (z0 + z - 1) * CELL); o.z1 = std::max(o.z1, (z0 + z + 1) * CELL); }
  if (o.changed) E.write(x0, z0, W, W, d);
  return o;
}

}  // namespace groundedit
