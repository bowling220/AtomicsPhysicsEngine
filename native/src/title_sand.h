// The name of the game, made of grains of sand: they pour in, settle into the letters, and the mouse pushes them about. Included
// by start_menu.h.
#pragma once
#include "ui.h"

struct TitleSand {
  // the name with its upper left corner at x, y (units of the UI); returns how wide it is
  float draw(UI& ui, const char* name, float x, float y, double now) {
    if (made != ui.scale || at[0] != x || at[1] != y) build(ui, name, x, y);
    const float dt = (float)std::clamp(now - last, 0.0, 1 / 30.0), size = (float)step, reach = 38 * ui.scale;
    // away for a while: it pours in again
    if (now - last > 1) began = now;
    last = now;
    const float t = float(now - began), mx = (float)ui.px, my = (float)ui.py, t0 = 0.5f / ui.atlasW;
    const bool near_ = mx > left - reach && mx < left + wide + reach && my > top - reach && my < top + tall + reach;
    for (Grain& g : grains) {
      const float since = t - g.waits;
      if (since < 0) continue;
      if (!g.landed) {
        // falls from above; a grain that lies deeper has further to go
        const float d = -g.drop + 0.5f * 2600 * ui.scale * since * since;
        g.x = g.hx + g.lean * std::min(0.f, d);
        g.y = g.hy + std::min(0.f, d);
        if (d >= 0) {
          g.landed = true;
          g.vy = -g.lean * 500 * ui.scale;
        }
      } else {
        float ax = (g.hx - g.x) * 90 - g.vx * 13, ay = (g.hy - g.y) * 90 - g.vy * 13;
        if (near_) {
          const float dx = g.x - mx, dy = g.y - my, r = std::sqrt(dx * dx + dy * dy) + 1;
          if (r < reach) {
            const float push = 16000 * ui.scale * (1 - r / reach);
            ax += dx / r * push;
            ay += dy / r * push;
          }
        }
        g.vx += ax * dt;
        g.vy += ay * dt;
        g.x += g.vx * dt;
        g.y += g.vy * dt;
      }
      const float X = std::round(g.x), Y = std::round(g.y);
      ui.quad(X, Y, X + size, Y + size, t0, t0, t0, t0, g.c);
    }
    return wide / ui.scale;
  }

private:
  struct Grain {
    float hx, hy;  // where it belongs, in dots
    float x, y, vx, vy, waits, drop, lean;
    bool landed;
    float c[4];
  };

  std::vector<Grain> grains;
  float made = 0, at[2] = {}, left = 0, top = 0, wide = 0, tall = 0;
  int step = 2;
  double last = -9, began = 0;

  void build(UI& ui, const char* name, float x, float y) {
    grains.clear();
    made = ui.scale;
    at[0] = x;
    at[1] = y;
    step = std::max(2, (int)std::lround(1.6f * ui.scale));
    float X = std::round(x * ui.scale);
    left = X;
    top = std::round(y * ui.scale);
    tall = 0;
    uint32_t seed = 1;
    auto chance = [&] {
      seed = seed * 1664525u + 1013904223u;
      return (seed >> 8) / 16777216.f;
    };
    for (; *name; name++) {
      const UI::Glyph& G = ui.face[UI::TITLE][*name - 32];
      const int u = (int)std::lround(G.u0 * ui.atlasW), v = (int)std::lround(G.v0 * ui.atlasH),
                h = (int)std::lround((G.v1 - G.v0) * ui.atlasH);
      tall = (float)h;
      for (int j = 0; j < h; j += step)
        for (int i = 0; i < G.w; i += step) {
          const int a = std::min(v + j + step / 2, ui.atlasH - 1), b = std::min(u + i + step / 2, ui.atlasW - 1);
          if (ui.sheetNow[(size_t)a * ui.atlasW + b] < 120) continue;
          Grain g{ X + i, top + j };
          g.drop = (130 + 90 * chance()) * ui.scale + j;
          // the lowest first, and from left to right
          g.waits = 0.10f + 0.45f * (g.hx - left) / (560 * ui.scale) + 0.35f * (1 - float(j) / h) + 0.10f * chance();
          g.lean = 0.24f * (chance() - 0.5f);
          const float k = chance(), l = 0.90f + 0.10f * chance() - 0.05f * float(j) / h;
          const UI::Col c = k < 0.70f   ? UI::Col{ 1.0f, 0.965f, 0.875f }
                            : k < 0.93f ? UI::Col{ 0.985f, 0.860f, 0.610f }
                                        : UI::Col{ 0.80f, 0.62f, 0.38f };
          g.c[0] = c.r * l;
          g.c[1] = c.g * l;
          g.c[2] = c.b * l;
          g.c[3] = 1;
          grains.push_back(g);
        }
      X += G.w + std::round(2 * ui.scale);
    }
    wide = X - left;
  }
};
