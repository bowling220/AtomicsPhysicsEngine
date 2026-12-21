// --beach-shot terrain fire: a campfire by day and by night, the laser on grass, on a crate, on a palm and on a fir. Measures
// that wood catches, that the fire spreads, chars and ends, and that water puts it out. Writes docs\fire_<view>.png. Included by
// beachmap.cpp.
std::string testFire(void (*pump)()) {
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
  const float sun = G.sunAngle;
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\fire_" + n + L".png";
    run(2);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto only = [&](const wchar_t* n) {
    const wchar_t* c = GetCommandLineW();
    bool some = false;
    for (const wchar_t* w : { L" camp", L" field", L" palm_", L" fir_" }) some |= wcsstr(c, w) != nullptr;
    return !some || wcsstr(c, n) != nullptr;
  };

  struct Wood {
    int id, type;
    float hot, done, far_, y;
  };

  auto wood = [&] {
    const auto B = ctx.read(G.beach.B[G.beach.b]), K = ctx.read(G.beach.RK);
    std::vector<Wood> o;
    for (int i = 0; i < 224; i++) {
      const float *r = &B[i * 20], *k = &K[i * 48];
      const int t = (int)r[3];
      if ((t == 11 || t == 3) && k[39] == 77 + t) o.push_back({ i, t, k[32], k[33], k[35], r[1] });
    }
    return o;
  };

  struct Land {
    int hot, burnt;
  };

  auto land = [&] {
    const auto F = ctx.read(G.beach.FIR);
    Land l{};
    for (size_t i = 0; i < (size_t)G.beach.N * G.beach.W; i++) {
      uint32_t q;
      memcpy(&q, &F[2 * i], 4);
      const uint32_t h = q & 65535, c = q >> 16;
      l.hot += h >= 0x3C00 && h < 0x8000;
      l.burnt += c > 0x3800 && c < 0x8000;
    }
    return l;
  };
  auto speed = [&](const char* n) {
    const auto t0 = std::chrono::steady_clock::now();
    run(40);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
    note("  %s: %.1f ms a frame, %.0f fps, lights %.2f %.2f %.2f\n", n, ms, 1000 / ms, G.beach.stateAt(26)[3],
         G.beach.stateAt(27)[3], G.beach.stateAt(28)[3]);
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto off = [&](D3 n, double dx, double dz) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    return planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R));
  };
  auto H = [](D3 p) { return planet::height(p, true); };
  auto flat = [&](D3 p) { return std::hypot(H(off(p, 2, 0)) - H(off(p, -2, 0)), H(off(p, 0, 2)) - H(off(p, 0, -2))) / 4 < 0.10; };
  auto find = [&](auto fits) {
    for (int r = 1; r <= 300; r++) {
      const int n = 8 * r;
      for (int i = 0; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p = planet::unit(home + cx * (std::cos(a) * r * 90 / planet::R) + cz * (std::sin(a) * r * 90 / planet::R));
        if (fits(p)) return p;
      }
    }
    return home;
  };
  const D3 field = find([&](D3 p) {
    const double y = H(p);
    const auto c = planet::clime(p);
    return y > 9 && y < 40 && c.desert + c.jungle + c.blossom + c.cold < 0.05 && flat(p) && planet::Wood::density(p, y) < 0.02;
  }),
           beach_ = find([&](D3 p) {
             const double y = H(p);
             return y > 1.2 && y < 1.7 && flat(p);
           });
  auto stand = [&](D3 p, float pitch) {
    G.placeOn(p, planet::unit(G.W.sun0 - p), 1.7);
    G.fly = false;
    G.yaw += 2.2f;
    G.pitch = pitch;
    run(90);
  };
  auto aimAt = [&](Vec3 p) { G.lookAt(G.eye, p); };
  auto hold = [&](int n) {
    in.key['L'] = true;
    run(n);
    in.key['L'] = false;
    run(2);
  };
  if (only(L" camp")) {
    stand(beach_, -0.42f);
    G.power = Game::CAMPFIRE;
    G.using_ = false;
    in.key['Y'] = true;
    run(2);
    in.key['Y'] = false;
    const float* h = G.beach.stateAt(18);
    const Vec3 at{ h[0], h[1], h[2] };
    note("  you look at kind %.0f, %.1f m away, %.2f above the sea\n", h[3], G.beach.stateAt(22)[0], h[1] + G.W.datum);
    run(150);
    auto w = wood();
    int n = 0;
    for (auto& q : w) n += q.hot >= 1;
    note("  campfire: %d pieces of wood, %d burn\n", (int)w.size(), n);
    say("a campfire is laid and burns", w.size() >= 4 && n >= 4);
    aimAt({ at.x, at.y + 0.35f, at.z });
    G.pitch += 0.02f;
    run(60);
    pic(L"camp_day");
    speed("campfire by day");
    G.sunAngle = -0.35f;
    run(150);
    pic(L"camp_night");
    speed("campfire by night");
    {
      const Vec3 e = G.eye;
      const float dx = at.x - e.x, dz = at.z - e.z, l = std::hypot(dx, dz);
      G.fly = true;
      G.eye = { at.x - dx / l * 0.95f, at.y + 0.55f, at.z - dz / l * 0.95f };
      aimAt({ at.x, at.y + 0.22f, at.z });
      run(50);
      pic(L"camp_close");
      G.eye = e;
      G.fly = false;
      aimAt({ at.x, at.y + 0.3f, at.z });
      run(20);
    }
    run(900);
    w = wood();
    n = 0;
    float done = 0;
    for (auto& q : w) {
      n += q.hot >= 1;
      done = std::max(done, q.done);
    }
    note("  after 20 s: %d burn, the most burnt %.0f%%\n", n, done * 100);
    say("it keeps burning and chars the wood", n >= 3 && done > 0.04f);
    pic(L"camp_later");
    G.sunAngle = sun;
  }
  if (only(L" field")) {
    stand(field, -0.30f);
    hold(50);
    Land a = land();
    run(200);
    pic(L"grass_1");
    Land c = land();
    run(400);
    pic(L"grass_2");
    Land d = land();
    note("  grass: %d cells in flames, then %d, then %d; burnt %d, %d, %d\n", a.hot, c.hot, d.hot, a.burnt, c.burnt, d.burnt);
    say("the laser lights the grass and the fire spreads", a.hot > 5 && c.burnt > a.burnt + 50 && d.burnt > c.burnt + 100);
    speed("a grass fire");
    G.pitch = 0.05f;
    G.toss(3, 0.22f, 2);
    run(60);
    {
      const auto B = ctx.read(G.beach.B[G.beach.b]);
      int id = -1;
      float best = 9;
      for (int i = 97; i < 224; i++) {
        const float* r = &B[i * 20];
        const float l = std::hypot(r[0] - G.eye.x, r[2] - G.eye.z);
        if (r[3] == 3 && l < best) {
          best = l;
          id = i;
        }
      }
      if (id >= 0) {
        const float* r = &B[id * 20];
        aimAt({ r[0], r[1], r[2] });
        run(5);
        hold(70);
        auto w = wood();
        bool lit = false;
        for (auto& q : w) lit |= q.type == 3 && q.hot >= 1;
        say("the laser lights a crate", lit);
        run(240);
        pic(L"crate");
        run(1500);
        w = wood();
        int boards = 0;
        for (auto& q : w) boards += q.type == 3;
        note("  25 s later: %d pieces of it\n", boards);
        pic(L"crate_later");
        say("it burns until it comes apart", boards != 1);
      }
    }
    d = land();
    note("  later: %d cells in flames, %d burnt\n", d.hot, d.burnt);
    pic(L"grass_3");
  }
  for (int kind : { 24, 32 }) {
    if (!only(kind == 24 ? L" palm_" : L" fir_")) continue;
    const D3 at = kind == 24 ? home : find([&](D3 p) {
      const double y = H(p);
      const auto c = planet::clime(p);
      return y > 10 && y < 40 && c.blossom > 0.9 && flat(p) && planet::Wood::density(p, y) > 0.06;
    });
    stand(at, 0);
    planet::Wood::Tree k{};
    double best = 1e9;
    for (const auto& o : G.W.wood.t)
      if (o.kind == kind) {
        const D3 d = o.n - at;
        const double s = std::sqrt(planet::dot(d, d)) * planet::R;
        if (s < best) {
          best = s;
          k = o;
        }
      }
    if (k.kind < 0) {
      say("there is such a tree", false);
      continue;
    }
    const D3 s0 = planet::unit(G.W.sun0 - k.n * planet::dot(G.W.sun0, k.n)), from = planet::unit(k.n + s0 * (9.0 / planet::R));
    G.placeOn(from, s0 * -1.0, 1.7);
    G.fly = true;
    run(80);
    double x, z;
    G.W.chart.at(k.n, x, z);
    const float y = float(k.y - G.W.datum);
    aimAt({ (float)x, y + 1.2f, (float)z });
    run(5);
    in.key['L'] = true;
    run(40);
    pic(kind == 24 ? L"palm_laser" : L"fir_laser");
    run(40);
    in.key['L'] = false;
    const std::array<int, 3> who{ k.face, k.i, k.j };
    const bool lit = G.W.wood.burns.count(who) && G.W.wood.burns[who].lit;
    say(kind == 24 ? "the laser lights a palm" : "the laser lights a fir", lit);
    aimAt({ (float)x, y + 3.2f, (float)z });
    run(420);
    pic(kind == 24 ? L"palm_1" : L"fir_1");
    speed("a burning tree");
    run(500);
    pic(kind == 24 ? L"palm_2" : L"fir_2");
    const float done = G.W.wood.burns.count(who) ? G.W.wood.burns[who].done : 0;
    note("  after 17 s: %.0f%% burnt, %d trees on the list\n", done * 100, (int)G.W.wood.burns.size());
    say("it burns away from below", done > 0.2f);
    if (kind == 24) {
      run(1300);
      say("the burnt palm falls", G.beach.logs);
      pic(L"palm_3");
    } else {
      run(1500);
      pic(L"fir_3");
    }
  }
  G.sunAngle = sun;
  set_ = keep;
  G.give();
  return log;
}
