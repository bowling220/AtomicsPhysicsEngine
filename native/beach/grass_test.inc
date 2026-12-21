// --beach-shot terrain grass: the grass bends under what lies on it and under your feet, leans with the wind and swings back.
// Checks the solver's numbers (shaders/grass.comp) and writes docs\grass_<view>.png. Included by beachmap.cpp.
std::string testGrass(void (*pump)()) {
  using S = Settings;
  using planet::D3;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  G.waves = 0;
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\grass_" + n + L".png";
    run(2);
  };
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto slope = [&](D3 n) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    auto h = [&](double dx, double dz) {
      return planet::height(planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R)));
    };
    return std::hypot(h(2, 0) - h(-2, 0), h(0, 2) - h(0, -2)) / 4;
  };
  D3 spot = home;
  for (int r = 1; r <= 160 && spot.x == home.x; r++)
    for (int i = 0; i < 8 * r; i++) {
      const double a = 2 * planet::PI * i / (8 * r);
      const D3 p = planet::unit(home + cx * (std::cos(a) * r * 250 / planet::R) + cz * (std::sin(a) * r * 250 / planet::R));
      const double y = planet::height(p, true);
      if (y > 12 && y < 60 && slope(p) < 0.10 && planet::noise(11, p) > 0.1) {
        spot = p;
        break;
      }
    }

  struct Sum {
    float lean = 0, rate = 0, most = 0;
  };

  auto half = [](uint32_t h) {
    const int e = h >> 10 & 31;
    const float m = float(h & 1023), v = e ? std::ldexp(1024 + m, e - 25) : std::ldexp(m, -24);
    return h & 0x8000 ? -v : v;
  };
  auto around = [&](float x, float z, float R) {
    const auto f = ctx.read(G.beach.GRS);
    const uint32_t* q = (const uint32_t*)f.data();
    Sum s;
    int n = 0;
    const int N = G.beach.N;
    for (int j = -int(R / 0.05f); j <= int(R / 0.05f); j++)
      for (int i = -int(R / 0.05f); i <= int(R / 0.05f); i++) {
        if (i * i + j * j > R * R * 400) continue;
        const int cx_ = ((int)std::floor(x / 0.05f) + i + 1000 * N) % N, cz_ = ((int)std::floor(z / 0.05f) + j + 1000 * N) % N;
        const uint32_t* o = q + 4 * (cx_ + N * cz_);
        const float l = std::hypot(half(o[0] & 65535), half(o[0] >> 16));
        s.lean += l;
        s.most = std::max(s.most, l);
        s.rate += std::hypot(half(o[1] & 65535), half(o[1] >> 16));
        n++;
      }
    s.lean /= n;
    s.rate /= n;
    return s;
  };
  G.placeOn(spot, planet::unit(home - spot), 1.7);
  G.fly = false;
  G.pitch = -0.12f;
  run(200);
  pic(L"field");
  G.pitch = -0.75f;
  run(30);
  pic(L"close");
  const Sum calm = around(G.eye.x + 3, G.eye.z, 1);
  note("  a fair wind: leans %.2f on average, %.2f at most\n", calm.lean, calm.most);
  say("wind leans it but does not lay it flat", calm.lean > 0.05f && calm.lean < 0.8f);
  const Vec3 f = G.fwd();
  const float fl = std::hypot(f.x, f.z), px = G.eye.x + f.x / fl * 1.9f, pz = G.eye.z + f.z / fl * 1.9f;
  G.sizes[1] = 0.42f;
  G.put(1, { px, G.groundAt(px, pz) + 0.6f, pz });
  const int id = G.slot;
  run(120);
  pic(L"rock");
  const float* r = G.beach.stateAt(32 + id);
  const float rx = r[0], rz = r[2];
  const Sum under = around(rx, rz, 0.15f);
  note("  under a rock: leans %.2f\n", under.lean);
  say("a rock presses it flat", under.lean > 1.1f);
  // the same place in the list of bodies, 6 m behind you: the rock is gone from here
  {
    const Vec3 away{ G.eye.x - f.x / fl * 6, G.eye.y + 1, G.eye.z - f.z / fl * 6 };
    for (int k = 0; k < 400; k++) {
      G.put(1, away);
      if (G.slot == id) break;
    }
    run(4);
  }
  const Sum s0 = around(rx, rz, 0.15f);
  run(20);
  const Sum s1 = around(rx, rz, 0.15f);
  run(160);
  const Sum s2 = around(rx, rz, 0.15f);
  pic(L"after_rock");
  note("  rock gone: leans %.2f, after 0.4 s %.2f moving %.1f/s, after 3 s %.2f\n", s0.lean, s1.lean, s1.rate, s2.lean);
  say("it rises again when the rock is gone, but not at once all the way", s2.lean < 0.85f && s2.lean < 0.8f * under.lean);
  // walk a few metres and look back at the track
  const Vec3 was = G.eye;
  in.key['W'] = true;
  run(110);
  in.key['W'] = false;
  G.lookAt(G.eye, { was.x, was.y - 1.5f, was.z });
  run(10);
  pic(L"track");
  const Sum path = around((was.x + G.eye.x) / 2, (was.z + G.eye.z) / 2, 0.1f);
  note("  your track: leans %.2f; you walked %.1f m\n", path.lean, std::hypot(G.eye.x - was.x, G.eye.z - was.z));
  say("your feet leave a track", path.lean > calm.lean + 0.1f);
  G.waves = 1;
  set_ = keep;
  G.give();
  return log;
}
