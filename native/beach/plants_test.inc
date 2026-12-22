// The small plants (shaders/small.glsl) close up: goes to a wood and to open land, asks the card which plants it drew, walks up
// to the nearest of each kind and takes its picture. Included by beachmap.cpp.
std::string testPlants(void (*pump)()) {
  using planet::D3;
  static const std::pair<int, const wchar_t*> KINDS[] = { { 12, L"fern" },   { 13, L"fern_upright" }, { 14, L"seedling" },
                                                          { 19, L"clover" }, { 20, L"daisies" },      { 21, L"dandelion" },
                                                          { 22, L"poppy" },  { 23, L"dead_leaves" } };
  static constexpr int SLOTS = 16384;  // as in shaders/tree.glsl
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char line[200];
  bool found[std::size(KINDS)] = {};
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  uint32_t meadow = 0, most = 0;
  for (int turn = 0; turn < 60; turn++) {
    if (meadow && std::all_of(std::begin(found), std::end(found), [](bool b) { return b; })) break;
    const double a = 2.4 * turn, r = 300 + 260 * turn;
    const D3 p = planet::unit(home + cx * (std::cos(a) * r / planet::R) + cz * (std::sin(a) * r / planet::R));
    const double y = planet::height(p, true);
    if (y < 8 || y > 90 || planet::dot(G.W.sun0, p) < 0.35) continue;
    G.placeOn(p, planet::unit(home - p), 1.5);
    G.fly = true;
    G.pitch = -0.5f;
    run(70);
    if (!meadow) {
      const auto draws = ctx.read(G.beach.TDR);
      const uint32_t* d = (const uint32_t*)draws.data();
      const uint32_t n = d[5 * 66 + 1] + d[5 * 67 + 1];
      most = std::max(most, n);
      if (n > 900) {
        meadow = n;
        G.pitch = -0.22f;
        D3 sx, sz;
        G.W.chart.axes(G.under(), sx, sz);
        G.yaw = (float)std::atan2(-planet::dot(G.W.sun0, sx), -planet::dot(G.W.sun0, sz));  // the sun behind you
        run(40);
        G.shot = docs + L"\\plant_meadow.png";
        run(1);
        G.eye.y -= 0.75f;
        run(40);
        G.shot = docs + L"\\plant_meadow_low.png";
        run(1);
        G.eye.y += 0.75f;
        G.pitch = -0.5f;
        run(10);
      }
    }
    for (size_t k = 0; k < std::size(KINDS); k++) {
      if (found[k]) continue;
      const auto draws = ctx.read(G.beach.TDR);
      const auto plants = ctx.read(G.beach.INST);
      const uint32_t* d = (const uint32_t*)draws.data();
      const float* best = nullptr;
      float near_ = 14;
      for (int detail = 0; detail < 2; detail++) {
        const int m = KINDS[k].first * 3 + detail;
        for (uint32_t i = 0; i < std::min<uint32_t>(d[5 * m + 1], SLOTS); i++) {
          const float* t = (const float*)plants.data() + 8 * (size_t(m) * SLOTS + i);
          const float far_ = std::hypot(t[0] - G.eye.x, t[2] - G.eye.z);
          if (t[3] > 0.6f && far_ < near_) {
            near_ = far_;
            best = t;
          }
        }
      }
      if (!best) continue;
      found[k] = true;
      const Vec3 c{ best[0], best[1], best[2] };
      const int kind = KINDS[k].first;
      const float away = kind < 14    ? 1.1f
                         : kind == 14 ? 0.6f
                         : kind == 22 ? 0.5f
                                      : 0.26f,
                  up = kind < 14                  ? 0.7f
                       : kind == 14 || kind == 22 ? 0.5f
                                                  : 0.22f,
                  mid = kind < 14    ? 0.2f
                        : kind == 14 ? 0.2f
                        : kind == 22 ? 0.36f
                                     : 0.05f;
      G.lookAt({ c.x + away, c.y + up, c.z + 0.3f * away }, { c.x, c.y + mid, c.z });
      run(20);
      G.lookAt(G.eye, { c.x, c.y + mid, c.z });
      run(40);
      G.shot = docs + L"\\plant_" + KINDS[k].second + L".png";
      run(1);
      G.placeOn(p, planet::unit(home - p), 1.5);
      G.pitch = -0.5f;
      run(20);
    }
  }
  // the redwoods: a grove where the sun stands half way up, seen against the light, up the trunks and down to the ferns
  D3 grove = home;
  double sunny = 0;
  for (int r = 20; r <= 500 && !sunny; r++)
    for (int i = 0; i < 8 * r && !sunny; i++) {
      const double a = 2 * planet::PI * i / (8 * r);
      const D3 p = planet::unit(home + cx * (std::cos(a) * r * 100 / planet::R) + cz * (std::sin(a) * r * 100 / planet::R));
      const double y = planet::height(p, true), up = planet::dot(G.W.sun0, p);
      if (y < 12 || y > 110 || up < 0.35 || up > 0.75 || planet::Wood::density(p, y) < 0.27 || planet::grove(p) < 0.99) continue;
      grove = p;
      sunny = up;
    }
  if (sunny) {
    const D3 s = planet::unit(G.W.sun0 - grove * sunny), side = planet::cross(s, grove);

    static const struct {
      const wchar_t* name;
      double up, ahead;
      float pitch, turn;
    } VIEWS[] = { { L"into_the_light", 1.7, 0, 0.10f, 0.45f },
                  { L"up_the_trunks", 1.7, 0, 0.95f, 0.3f },
                  { L"floor", 1.2, 6, -0.45f, 0.9f },
                  { L"with_the_light", 1.7, 12, 0.06f, 2.6f },
                  { L"from_above", 75, 0, -0.35f, 0.6f } };

    for (const auto& v : VIEWS) {
      G.placeOn(planet::unit(grove + side * (v.ahead / planet::R)), planet::unit(s * std::cos(v.turn) + side * std::sin(v.turn)),
                v.up);
      G.fly = true;
      G.pitch = v.pitch;
      run(200);
      const double t0 = now();
      run(60);
      vkDeviceWaitIdle(ctx.dev);
      snprintf(line, sizeof line, "  grove, %ls: %.1f ms a frame\n", v.name, (now() - t0) / 60 * 1000);
      log += line;
      G.shot = docs + L"\\grove_" + v.name + L".png";
      run(1);
    }
    int giants = 0;
    for (const auto& t : G.W.wood.t) {
      const D3 d = t.n - grove;
      giants += t.kind == 32 && t.size > 1.7f && planet::dot(d, d) < 1e4 / (planet::R * planet::R);
    }
    const D3 d = grove - home;
    snprintf(line, sizeof line, "  %d redwoods within 100 m, %.1f km from the start\n", giants,
             std::sqrt(planet::dot(d, d)) * planet::R / 1000);
    log += line;
  }
  snprintf(line, sizeof line, "%-20s was found %s\n", "a grove in the sun", sunny ? "ok" : "FAILED");
  log += line;
  snprintf(line, sizeof line, "%-20s has %u tall flowers in view %s\n", "a meadow", most, meadow ? "ok" : "FAILED");
  log += line;
  for (size_t k = 0; k < std::size(KINDS); k++) {
    snprintf(line, sizeof line, "%-20ls grows and is drawn %s\n", KINDS[k].second, found[k] ? "ok" : "FAILED");
    log += line;
  }
  return log;
}
