// --beach-shot terrain trees: one tree of every breed (breedOf in shaders/tree.glsl) planted alone on open ground and seen whole,
// then the woods they stand in. Writes docs\tree_<name>.png and docs\wood_<name>.png. Included by beachmap.cpp.
std::string testTrees(void (*pump)()) {
  using planet::D3;

  struct Breed {
    const wchar_t* name;
    int kind, breed;
    float high;
  };

  static const Breed ALL[] = { { L"cherry", 26, 0, 6 }, { L"plum", 26, 1, 6 },    { L"jacaranda", 26, 2, 6 },
                               { L"maple", 27, 0, 6 },  { L"ginkgo", 27, 1, 6 },  { L"oak", 28, 0, 8 },
                               { L"willow", 28, 1, 7 }, { L"poplar", 28, 2, 13 }, { L"acacia", 28, 3, 6 },
                               { L"beech", 28, 4, 8 },  { L"dead", 28, 5, 8 },    { L"baobab", 28, 6, 9 },
                               { L"olive", 28, 7, 5 },  { L"birch", 30, 0, 8 },   { L"aspen", 30, 1, 8 },
                               { L"fir", 32, 0, 12 },   { L"pine", 32, 2, 12 },   { L"cypress", 32, 3, 12 },
                               { L"larch", 32, 4, 12 } };
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[Settings::WEATHER] = 1;
  G.give();
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto find = [&](auto fits) {
    for (int r = 1; r <= 400; r++)
      for (int i = 0; i < 24; i++) {
        const double a = 2 * planet::PI * (i + 0.5 * (r & 1)) / 24, l = r * 150.0 / planet::R;
        const D3 p = planet::unit(home + cx * (std::cos(a) * l) + cz * (std::sin(a) * l));
        if (planet::dot(G.W.sun0, p) > 0.35 && fits(p)) return p;
      }
    return home;
  };
  std::string log;
  char b[200];
  auto say = [&](const wchar_t* what, bool good) {
    snprintf(b, sizeof b, "%-60ls %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  const D3 open = find([&](D3 p) {
    const double y = planet::height(p, true);
    return y > 11 && y < 40 && planet::grade(p) < 0.05 && planet::Wood::density(p, y) < 0.01 && planet::clime(p).desert < 0.02;
  });
  G.placeOn(open, planet::unit(G.W.sun0 * -1.0 - open * -planet::dot(G.W.sun0, open)), 1.7);
  G.fly = true;
  run(150);
  auto& wood = G.W.wood;
  // the place nearest to 1 m in front of the camera's feet that has a place in the table
  for (const Breed& w : ALL) {
    const float back = 1.35f * w.high;
    double best = 1e9;
    planet::Wood::Tree* here = nullptr;
    for (auto& t : wood.t) {
      if (t.face < 0) continue;
      if (t.kind >= 0) {
        double x, z;
        G.W.chart.at(t.n, x, z);
        if (std::hypot(x - G.eye.x, z - G.eye.z) < 60) t.kind = -1;
      }
    }
    const Vec3 f = { std::sin(G.yaw), 0, std::cos(G.yaw) };
    D3 at{};
    for (const auto& [i, j] : wood.order) {
      auto& t = wood.t[((wood.at[1] + i) & (wood.SIDE - 1)) + wood.SIDE * ((wood.at[2] + j) & (wood.SIDE - 1))];
      const D3 n = G.W.chart.dir(G.eye.x + f.x * back, G.eye.z + f.z * back);
      const double d = std::hypot(i, j);
      if (d < best && t.face >= 0) {
        best = d;
        here = &t;
        at = n;
      }
    }
    if (!here) continue;
    here->n = at;
    here->y = (float)planet::height(at);
    here->kind = w.kind;
    here->breed = w.breed;
    here->size = 1;
    wood.dirty = true;
    wood.now = true;
    G.pitch = 0.18f;
    run(45);
    const auto draws = ctx.read(G.beach.TDR);
    const uint32_t* d = (const uint32_t*)draws.data();
    say(w.name, d[5 * (w.kind * 3) + 1] + d[5 * (w.kind * 3 + 1) + 1] + d[5 * (w.kind * 3 + 2) + 1] > 0);
    G.shot = docs + L"\\tree_" + w.name + L".png";
    run(1);
  }
  // where they grow: the nearest wood that is mostly of one breed
  wood.t.clear();
  wood.order.clear();
  wood.at[0] = -1;
  wood.dirty = true;

  struct Stand {
    const wchar_t* name;
    int kind, breed;
  };

  static const Stand STANDS[] = { { L"willow", 28, 1 }, { L"beech", 28, 4 }, { L"acacia", 28, 3 },
                                  { L"pine", 32, 2 },   { L"larch", 32, 4 }, { L"aspen", 30, 1 } };
  for (const Stand& w : STANDS) {
    const D3 p = find([&](D3 p) {
      const double y = planet::height(p, true);
      if (y < 3 || y > 120 || planet::Wood::density(p, y) < (w.breed == 3 ? 0.03 : 0.08) || planet::grade(p) > 0.25) return false;
      const planet::Clime c = planet::clime(p);
      if (planet::grove(p) > 0.1 || c.cold > 0.5 || c.jungle > 0.3 || c.blossom > 0.2 || w.breed == 3 && c.desert < 0.2)
        return false;
      if (w.kind == 28 && w.breed == 1) return planet::Wood::low(p, y);
      int n = 0;
      for (int i = 0; i < 20; i++) n += planet::Wood::breed(w.kind, p, y, c, (i + 0.5) / 20, 0.5) == w.breed;
      return n >= 10;
    });
    G.placeOn(p, planet::unit(G.W.sun0 * -1.0 - p * -planet::dot(G.W.sun0, p)), 1.7);
    G.fly = true;
    G.pitch = 0.05f;
    run(200);
    int n = 0, all = 0;
    for (const auto& t : wood.t) {
      const D3 d = t.n - p;
      if (t.kind < 26 || t.kind == 31 || t.kind > 33 || planet::dot(d, d) * planet::R * planet::R > 1e4) continue;
      all++;
      n += t.kind == w.kind && t.breed == w.breed;
    }
    snprintf(b, sizeof b, "  %ls: %d of %d trees within 100 m, %.1f km from the start\n", w.name, n, all,
             std::acos(std::clamp(planet::dot(p, home), -1.0, 1.0)) * planet::R / 1000);
    log += b;
    say(w.name, n > 0);
    G.shot = docs + L"\\wood_" + w.name + L".png";
    run(1);
  }
  set_ = keep;
  G.give();
  return log;
}
