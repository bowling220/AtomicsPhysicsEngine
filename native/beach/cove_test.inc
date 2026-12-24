// A cove: a round bay between headlands. Pictures of it, then things of every sort dropped into its water: how deep they go, how
// high they come back up, whether they end where Archimedes puts them, and how the ripples run out and come back from the shore.
// "terrain cove". Included by beachmap.cpp.
std::string testCove(void (*pump)()) {
  using planet::D3;
  using S = Settings;
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char b[300];
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const char* n) {
    G.shot = docs + L"\\cove_" + std::wstring(n, n + strlen(n)) + L".png";
    run(1);
  };
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();

  // water a metre deep, with land round about half of it 32 m away and the open sea on one side
  const D3 home = G.home[1];
  D3 cx, cz, best = home, mouth = cx;
  planet::Chart::of(home).axes(home, cx, cz);
  auto at = [&](D3 n, double a, double r) {
    D3 x, z;
    planet::Chart::of(n).axes(n, x, z);
    return planet::unit(n + x * (std::cos(a) * r / planet::R) + z * (std::sin(a) * r / planet::R));
  };
  double most = -1;
  for (int r = 2; r < 900 && most < 0.70; r++)
    for (int i = 0; i < 8 * r; i += 3) {
      const D3 p = at(home, 2 * planet::PI * i / (8 * r), r * 9.0);
      const double y = planet::height(p, true);
      if (y > -0.9 || y < -2.6) continue;
      const auto c = planet::clime(p);
      if (c.cold > 0.1) continue;
      int land = 0, deep = 0;
      double sx = 0, sz = 0;
      for (int k = 0; k < 24; k++) {
        const double a = 2 * planet::PI * k / 24, h = planet::height(at(p, a, 32), true);
        land += h > 0.2;
        if (h < -2) deep++, sx += std::cos(a), sz += std::sin(a);
      }
      const double score = land / 24.0;
      if (deep >= 3 && std::hypot(sx, sz) > 0.7 * deep && score > most) {
        most = score;
        best = p;
        mouth = at(p, std::atan2(sz, sx), 18);
      }
    }
  note("a cove %.2f km from the start, %.0f%% of its shore is land\n",
       std::sqrt(planet::dot(best - home, best - home)) * planet::R / 1000, 100 * most);
  say("there is a cove", most > 0.45);

  // from the beach behind it, towards the mouth
  const D3 out = mouth - best, back = planet::unit(best - out * 0.75);
  G.placeOn(back, out, 1.9);
  G.fly = true;
  G.pitch = -0.12f;
  run(420);
  pic("shore");
  G.placeOn(back, out, 9);
  G.fly = true;
  G.pitch = -0.45f;
  run(200);
  pic("above");
  G.placeOn(best, best - mouth, 0.9);
  G.fly = true;
  G.pitch = -0.10f;
  run(260);
  pic("water");

  // still water, and things that fall into it from 3 m above it
  G.waves = 0;
  G.placeOn(planet::unit(best - out * 0.25), out, 2.2);
  G.fly = true;
  G.pitch = -0.30f;
  run(400);
  pic("still");

  struct Kind {
    int type;
    const char* name;
    bool floats;
  };

  const Kind kinds[] = { { 2, "ball", true }, { 3, "crate", true }, { 1, "rock", false }, { 4, "can", true } };
  const Vec3 ahead = G.beach.last.fwd;
  const float flat = std::hypot(ahead.x, ahead.z), fx = ahead.x / flat, fz = ahead.z / flat;
  float side = -2.4f;
  for (const Kind& k : kinds) {
    const Vec3 p{ G.eye.x + fx * 4.5f - fz * side, G.eye.y + 1.2f, G.eye.z + fz * 4.5f + fx * side };
    side += 1.6f;
    G.put(k.type, p);
    const int slot = G.slot;
    double low = 1e9, high = -1e9, last = 0, sum = 0;
    bool in = false;
    std::string trace;
    for (int f = 0; f < 240; f++) {
      run(1);
      if (f % 4) continue;
      const auto B = ctx.read(G.beach.B[G.beach.b]);
      const double y = B[slot * 20 + 1] - G.beach.pg.sea;
      if (!in && y < 0.3) in = true;
      if (in) {
        low = std::min(low, y);
        if (y > low + 0.01) high = std::max(high, y);
      }
      if (f % 8 == 0) {
        snprintf(b, sizeof b, " %.2f", y);
        trace += b;
      }
      if (f >= 200) sum += y / 10, last = y;
      if (f == 28 || f == 48) pic((std::string(k.name) + (f == 28 ? "_in" : "_out")).c_str());
    }
    note("  %s: lowest %.2f, then up to %.2f, at the end %.2f m from still water |%s\n", k.name, low, high, last, trace.c_str());
    say((std::string(k.name) + (k.floats ? " floats" : " sinks")).c_str(), k.floats ? last > -0.35 : last < -0.35);
  }
  set_ = keep;
  return log;
}
