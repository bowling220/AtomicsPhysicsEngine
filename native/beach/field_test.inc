// --beach-shot terrain drift [beach] [fields]: driftwood on a beach is looked at, chopped where it lies, burnt by the laser and
// walked into; and the farmland inland is seen from the ground and the air, with the check that card and processor agree on where
// it is. Writes docs\field_<view>.png. Included by beachmap.cpp.
std::string testFields(void (*pump)()) {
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
  auto pic = [&](const char* n) {
    std::wstring w(n, n + strlen(n));
    G.shot = docs + L"\\field_" + w + L".png";
    run(2);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto pace = [&](const char* what) {
    const auto t0 = std::chrono::steady_clock::now();
    run(40);
    note("  %s: %.1f ms a frame\n", what,
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40);
  };
  const bool every = !wcsstr(GetCommandLineW(), L" beach") && !wcsstr(GetCommandLineW(), L" fields");
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto off = [&](D3 n, D3 d, double m) { return planet::unit(n + d * (m / planet::R)); };
  auto flat = [](D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); };
  auto apart = [](D3 p, D3 q) {
    const D3 d = p - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  };
  auto find = [&](auto fits, int step_, int most, D3 from) {
    for (int r = 1; r <= most; r++) {
      const int n = 8 * r;
      for (int i = 0; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p = planet::unit(from + cx * (std::cos(a) * r * step_ / planet::R) + cz * (std::sin(a) * r * step_ / planet::R));
        if (fits(p)) return p;
      }
    }
    return home;
  };
  auto look = [&](D3 at, D3 to, double up, double aim) {
    G.placeOn(at, flat(to - at, at), up);
    G.fly = true;
    run(6);
    double x, z;
    G.W.chart.at(to, x, z);
    G.lookAt(G.eye, { (float)x, float(planet::height(to) - G.W.datum + aim), (float)z });
  };
  if (every || wcsstr(GetCommandLineW(), L" beach")) {
    run(100);

    struct Log {
      int id;
      Vec3 p;
      float half, r, m, a, b, size, heat, done;
    };

    auto logs = [&] {
      const auto B = ctx.read(G.beach.B[G.beach.b]), K = ctx.read(G.beach.RK);
      std::vector<Log> o;
      for (int i = 0; i < 224; i++) {
        const float *r = &B[i * 20], *k = &K[i * 48];
        if (r[3] == 11 && k[7] > 9)
          o.push_back({ i, { r[0], r[1], r[2] }, r[16], r[17], r[19], k[1], k[2], k[7] - 10, k[32], k[33] });
      }
      return o;
    };
    std::vector<planet::Wood::Tree> w;
    for (const auto& t : G.W.wood.t)
      if (t.kind == 36) w.push_back(t);
    std::sort(w.begin(), w.end(), [&](auto& p, auto& q) { return apart(p.n, home) < apart(q.n, home); });
    note("  %d pieces of driftwood within %.0f m\n", (int)w.size(), G.W.wood.reach);
    say("there is driftwood on the beach", w.size() > 3);
    if (w.size() < 4) {
      set_ = keep;
      G.give();
      return log;
    }
    const auto k = *std::max_element(w.begin(), w.begin() + std::min<size_t>(12, w.size()), [](auto& p, auto& q) {
      return p.size * planet::Palm::part(p.y * 91.7f) < q.size * planet::Palm::part(q.y * 91.7f);
    });
    const D3 along = flat(D3{ k.along[0], k.along[1], k.along[2] }, k.n), side = planet::cross(along, k.n);
    note("  the one looked at: %.2f m over the sea, size %.2f\n", k.y, k.size);
    look(off(off(k.n, side, 13), along, -9), k.n, 2.2, 0.2);
    run(60);
    pic("beach");
    pace("beach");
    look(off(off(k.n, side, 3.2), along, -1.5), k.n, 1.5, 0.15);
    run(60);
    pic("drift");
    look(off(off(k.n, side, 1.1), along, 0.3), k.n, 0.9, 0.12);
    run(40);
    pic("drift_close");
    look(off(k.n, side, 1.9), off(k.n, along, 0.3), 1.55, 0.12);
    run(40);
    const float* st = G.beach.stateAt(23);
    note("  looking at place %.0f, %.2f along it, %.2f m away, kind %.0f\n", st[0], st[1], st[3], G.beach.stateAt(18)[3]);
    say("the axe finds it", G.beach.stateAt(18)[3] == 6);
    const float where = st[1];
    G.power = Game::AXE;
    G.using_ = false;
    in.key['Y'] = true;
    run(40);
    in.key['Y'] = false;
    run(30);
    auto o = logs();
    say("the first blow makes it a thing of its own", o.size() == 1);
    if (!o.empty()) note("  %.0f kg, %.2f m long, %.2f m thick\n", o[0].m, 2 * o[0].half, 2 * o[0].r);
    pic("notch");
    in.key['Y'] = true;
    int f = 0;
    while (f < 900 && logs().size() < 2) {
      run(10);
      f += 10;
    }
    in.key['Y'] = false;
    run(60);
    o = logs();
    note("  %d pieces after %.1f s\n", (int)o.size(), f / 60.f);
    say("it is cut through", o.size() >= 2);
    if (o.size() >= 2) {
      std::sort(o.begin(), o.end(), [](auto& p, auto& q) { return p.a < q.a; });
      note("  cut at %.2f, aimed at %.2f\n", o[0].b, where);
      say("where the axe was aimed", std::fabs(o[0].b - where) < 0.08f);
    }
    pic("cut");
    for (int turn = 0; turn < 2; turn++) {
      o = logs();
      const auto big = *std::max_element(o.begin(), o.end(), [](auto& p, auto& q) { return p.half < q.half; });
      const size_t n = o.size();
      G.lookAt({ big.p.x + 0.9f, big.p.y + 1.35f, big.p.z + 0.9f }, big.p);
      run(30);
      in.key['Y'] = true;
      for (f = 0; f < 900 && logs().size() <= n; f += 10) run(10);
      in.key['Y'] = false;
      run(40);
      say("a piece can be cut again", logs().size() > n);
    }
    pic("logs");
    {
      const auto who = std::array<int, 3>{ k.face, k.i, k.j };
      int still = 0;
      for (size_t i = 0; i < G.W.wood.placed.size(); i++)
        if (G.W.wood.placed[i] >= 0 && G.W.wood.t[G.W.wood.placed[i]].kind == 36) still++;
      say("the table remembers that it is gone", G.W.wood.cuts.count(who) == 1 && still > 0);
    }
    const auto k2 = *std::find_if(w.begin(), w.end(), [&](auto& t) { return apart(t.n, k.n) > 12; });
    const D3 a2 = flat(D3{ k2.along[0], k2.along[1], k2.along[2] }, k2.n), s2 = planet::cross(a2, k2.n);
    size_t n = logs().size();
    look(off(k2.n, s2, 2.6), k2.n, 1.6, 0.1);
    run(40);
    n = logs().size();
    G.etchMode = 0;
    G.power = Game::LASER;
    in.key['Y'] = true;
    run(150);
    in.key['Y'] = false;
    run(90);
    o = logs();
    float hot = 0;
    for (auto& l : o) hot = std::max(hot, l.heat);
    note("  after the laser: %d pieces, hottest %.2f\n", (int)o.size(), hot);
    say("the laser sets it on fire", o.size() > n && hot > 0.1f);
    pic("burning");
    const auto k3 = *std::find_if(w.begin(), w.end(), [&](auto& t) { return apart(t.n, k.n) > 12 && apart(t.n, k2.n) > 12; });
    const D3 s3 = planet::cross(flat(D3{ k3.along[0], k3.along[1], k3.along[2] }, k3.n), k3.n);
    look(off(k3.n, s3, 3), k3.n, 1.6, 0.1);
    run(30);
    n = logs().size();
    G.fly = false;
    run(20);
    in.key['W'] = true;
    for (f = 0; f < 300 && logs().size() <= n; f += 10) run(10);
    in.key['W'] = false;
    run(20);
    note("  walked for %.1f s, now %.2f m from its middle\n", f / 60.f, apart(G.under(), k3.n));
    say("it wakes when you walk into it", logs().size() > n);
  }
  if (every || wcsstr(GetCommandLineW(), L" fields")) {
    auto crop = [](D3 p) {
      const double a[3] = { std::fabs(p.x), std::fabs(p.y), std::fabs(p.z) }, v[3] = { p.x, p.y, p.z };
      const int ax = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2;
      auto cell = [&](double q) { return (int)std::floor((std::atan(q) / (planet::PI / 4) * 0.5 + 0.5) * planet::Wood::M); };
      const int i = cell(v[(ax + 1) % 3] / a[ax]), j = cell(v[(ax + 2) % 3] / a[ax]), x = i % planet::PLOTX,
                z = j % planet::PLOTZ;
      return x < 2 || z < 2 || x > 4 || z > 5 || planet::fallow(i, j, ax * 2 + (v[ax] < 0))
                 ? -1
                 : planet::cropOf(i, j, ax * 2 + (v[ax] < 0));
    };
    auto farm = [&](D3 p) {
      const double y = planet::height(p, true);
      return y > 12 && y < 60 && planet::farm(p, y) > 0.9 && planet::grade(p) < 0.10;
    };
    const char* NAME[5] = { "wheat", "lavender", "green", "ploughed", "stubble" };
    D3 first = home;
    for (int c = 0; c < 5; c++) {
      const double room = c ? 25 : 70;  // metres of farmland wanted on every side; the wheat is also seen from the air
      auto fits = [&](D3 q) {
        if (crop(q) != c || !farm(q)) return false;
        for (int i = 0; i < 8; i++)
          if (!farm(off(q, cx * std::cos(i * 0.785) + cz * std::sin(i * 0.785), room))) return false;
        return true;
      };
      // fields are few and far between, but stand together: look round the wheat first, then everywhere. find() gives home back
      // when there is nothing
      D3 p = c ? find(fits, 14, 400, first) : home;
      if (apart(p, home) < 1) p = find(fits, 60, 1500, home);
      if (apart(p, home) < 1) {
        note("%s: ", NAME[c]);
        say("such a field was found", false);
        continue;
      }
      if (c == 0) first = p;
      note("%s, %.1f km from the start, %.0f m up\n", NAME[c], apart(p, home) / 1000, planet::height(p));
      D3 ax, az;
      planet::Chart::of(p).axes(p, ax, az);
      look(p, off(p, flat(G.W.sun0, p) * -0.6 + planet::cross(flat(G.W.sun0, p), p) * 0.8, 30), 1.75, 0.2);
      run(110);
      pic(NAME[c]);
      pace(NAME[c]);
      G.pitch -= 0.35f;
      G.yaw += 0.5f;
      run(30);
      pic((std::string(NAME[c]) + "_near").c_str());
    }
    if (apart(first, home) > 1) {
      look(off(first, planet::unit(G.W.sun0 - first * planet::dot(G.W.sun0, first)), 60), first, 45, 0);
      G.pitch = -0.28f;
      run(110);
      pic("air");
      pace("from 45 m up");
      look(off(first, planet::unit(G.W.sun0 - first * planet::dot(G.W.sun0, first)), 300), first, 260, 0);
      run(90);
      pic("high");
      const planet::Wood::Tree* h = nullptr;
      for (const auto& t : G.W.wood.t)
        if (t.kind == 37 && (!h || apart(t.n, first) < apart(h->n, first))) h = &t;
      int hedges = 0, bales = 0;
      for (const auto& t : G.W.wood.t) {
        hedges += t.kind == 37;
        bales += t.kind == 38;
      }
      note("  %d stretches of hedge, %d bales\n", hedges, bales);
      say("hedges stand round the fields", hedges > 40);
      if (h) {
        const auto q = *h;
        const D3 a = flat(D3{ q.along[0], q.along[1], q.along[2] }, q.n), s = planet::cross(a, q.n);
        look(off(off(q.n, s, 4.5), a, -5), q.n, 1.7, 0.9);
        run(90);
        pic("hedge");
        pace("hedge");
        look(off(q.n, s, 1.6), q.n, 1.4, 0.9);
        run(40);
        pic("hedge_close");
      }
      const planet::Wood::Tree* l = nullptr;
      for (const auto& t : G.W.wood.t)
        if (t.kind == 38 && (!l || apart(t.n, first) < apart(l->n, first))) l = &t;
      if (l) {
        const auto q = *l;
        const D3 a = flat(D3{ q.along[0], q.along[1], q.along[2] }, q.n), s = planet::cross(a, q.n);
        look(off(off(q.n, s, 2.6), a, 3.2), q.n, 1.6, 0.6);
        run(90);
        pic("bale");
      }
    }
  }
  G.waves = 1;
  set_ = keep;
  G.give();
  return log;
}
