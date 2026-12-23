// --beach-shot terrain clime [name]: the nearest place of every climate, seen from the ground and from above, with the frame time
// and the check that the card's ground is the processor's. Writes docs\clime_<name>.png and docs\clime_<name>_air.png. Included
// by beachmap.cpp.
std::string testClimes(void (*pump)()) {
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
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto off = [&](D3 n, double dx, double dz) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    return planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R));
  };
  auto slope = [&](D3 n) {
    auto h = [&](double x, double z) { return planet::height(off(n, x, z), true); };
    return std::hypot(h(2, 0) - h(-2, 0), h(0, 2) - h(0, -2)) / 4;
  };
  auto find = [&](auto fits, int step_, int most) {
    for (int r = 1; r <= most; r++) {
      const int n = 8 * r;
      for (int i = 0; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p = planet::unit(home + cx * (std::cos(a) * r * step_ / planet::R) + cz * (std::sin(a) * r * step_ / planet::R));
        if (fits(p)) return p;
      }
    }
    return home;
  };
  auto H = [](D3 p) { return planet::height(p, true); };
  auto C = [](D3 p) { return planet::clime(p); };
  auto woods = [&](D3 p, double y) { return planet::Wood::density(p, y); };

  struct View {
    const char* name;
    D3 at;
    double up;
    float pitch;
    D3 look;
  };

  std::vector<View> V;
  auto add = [&](const char* n, D3 at, double up, float pitch, D3 look) { V.push_back({ n, at, up, pitch, look }); };
  auto same = [&](D3 p) { return std::fabs(p.x - home.x) + std::fabs(p.z - home.z) < 1e-9; };
  const D3 cherry = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y > 6 && y < 40 && C(p).blossom > 0.97 && slope(p) < 0.12 && woods(p, y) > 0.10;
               },
               90, 400),
           jungle = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y > 5 && y < 40 && C(p).jungle > 0.97 && slope(p) < 0.15 && woods(p, y) > 0.28;
               },
               90, 400);
  const D3 dune = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y > 12 && y < 30 && C(p).desert > 0.97 && y > H(off(p, 60, 0)) + 4 && y > H(off(p, -60, 0)) + 4;
               },
               90, 500),
           pool = find(
               [&](D3 p) {
                 return C(p).desert > 0.95 && H(p) < -0.9 && planet::oasis(p) > 0.95 && H(off(p, 130, 0)) > 4 &&
                        H(off(p, -130, 0)) > 4 && H(off(p, 0, 130)) > 4 && H(off(p, 0, -130)) > 4;
               },
               60, 900);
  const D3 canyon = find(
      [&](D3 p) {
        const double y = H(p);
        if (y > 16 || y < 6 || C(p).desert < 0.95) return false;
        int walls = 0;
        for (int i = 0; i < 4; i++) {
          const double a = i * planet::PI / 4;
          walls += H(off(p, 75 * std::cos(a), 75 * std::sin(a))) > y + 28 &&
                   H(off(p, -75 * std::cos(a), -75 * std::sin(a))) > y + 28;
        }
        return walls >= 1 && slope(p) < 0.3;
      },
      60, 900);
  const D3 field = find(
               [&](D3 p) {
                 const double y = H(p);
                 const auto c = C(p);
                 return y > 10 && y < 45 && c.desert + c.jungle + c.blossom + c.cold < 0.02 && slope(p) < 0.15;
               },
               90, 400),
           cold = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y > 10 && y < 60 && C(p).cold > 0.97 && slope(p) < 0.15;
               },
               120, 900),
           creek = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y < -0.2 && y > -1.0 && C(p).blossom > 0.9 && H(off(p, 14, 0)) > 1 && H(off(p, -14, 0)) > 1;
               },
               60, 900);
  const D3 lake = find(
               [&](D3 p) {
                 return C(p).cold > 0.95 && planet::oasis(p) > 0.9 && H(p) == planet::ICE && H(off(p, 40, 0)) == planet::ICE &&
                        H(off(p, 120, 0)) > 2;
               },
               60, 900),
           ledge = find(
               [&](D3 p) {
                 const double y = H(p);
                 return y > 14 && y < 200 && C(p).cold > 0.9 && slope(p) > 1.0 && slope(off(p, 6, 0)) > 0.8;
               },
               45, 900);
  const D3 shore = [&] {
    D3 q = pool;
    for (int d = 10; d < 160; d += 4) {
      q = off(pool, d, 0);
      if (H(q) > 1.2) break;
    }
    return q;
  }();
  add("cherry", cherry, 1.7, 0.03f, {});
  add("jungle", jungle, 1.7, 0.05f, {});
  add("dunes", dune, 1.7, -0.08f, {});
  add("oasis", shore, 2.2, -0.05f, pool);
  add("canyon", canyon, 1.7, 0.16f, {});
  add("fields", field, 1.7, 0.0f, {});
  add("cold", cold, 1.7, 0.02f, {});
  add("creek", creek, 2.4, -0.15f, {});
  add("icelake", lake, 1.7, -0.22f, {});
  {
    const double e = 1.5;
    D3 at = ledge;
    const double gx = H(off(ledge, e, 0)) - H(off(ledge, -e, 0)), gz = H(off(ledge, 0, e)) - H(off(ledge, 0, -e)),
                 l = std::hypot(gx, gz);
    at = off(ledge, -gx / l * 6, -gz / l * 6);
    add("ledge", at, 1.7, 0.30f, ledge);
  }
  for (const View& v : V) {
    {
      wchar_t w[40];
      swprintf(w, 40, L" %hs", v.name);
      bool some = false;
      for (const View& o : V) {
        wchar_t q[40];
        swprintf(q, 40, L" %hs", o.name);
        some |= wcsstr(GetCommandLineW(), q) != nullptr;
      }
      if (some && !wcsstr(GetCommandLineW(), w)) continue;
    }
    if (same(v.at)) {
      note("%s: ", v.name);
      say("such a place was found", false);
      continue;
    }
    {
      const D3 d = v.at - home;
      const auto c = C(v.at);
      note("%s, %.1f km from the start, %.0f m up: desert %.2f jungle %.2f cherry %.2f cold %.2f\n", v.name,
           std::sqrt(planet::dot(d, d)) * planet::R / 1000, H(v.at), c.desert, c.jungle, c.blossom, c.cold);
    }
    const D3 to = v.look.x != 0 ? planet::unit(v.look - v.at) : planet::unit(G.W.sun0 - v.at);
    G.placeOn(v.at, to, v.up);
    G.fly = true;
    G.yaw += v.look.x != 0 ? 0.f : 2.3f;
    G.pitch = v.pitch;
    run(110);
    {
      const int32_t* w = G.beach.pg.win;
      const auto s =
          ctx.read(G.beach.M[G.beach.s]); /* the height each cell was made with: loose ground on steep places has slid since */
      double worst = 0;
      int n = 0, good = 0;
      for (int i = 0; i < 1000; i++) {
        const int x = w[0] + 60 + (i * 7919) % (G.beach.N - 120), z = w[1] + 60 + (i * 104729) % (G.beach.N - 120), N = G.beach.N;
        const size_t k = ((x % N + N) % N) + (size_t)N * ((z % N + N) % N);
        const double gpu = s[k * 4 + 3],
                     cpu = planet::height(G.W.chart.dir((x + 0.5) * planet::DX, (z + 0.5) * planet::DX)) - G.W.datum,
                     d = std::fabs(gpu - cpu);
        n++;
        good += d < 0.04;
        if (d > worst + 0.3) {
          const D3 q = G.W.chart.dir((x + 0.5) * planet::DX, (z + 0.5) * planet::DX);
          double u = 0, v_ = 0;
          if (!planet::falls.empty()) planet::fallLocal(planet::falls[0], q, u, v_);
          note("    cell %d %d: card %.2f, processor %.2f, without falls %.2f; falls %d, from the nearest %.0f %.0f; pool %.2f\n",
               x - w[0], z - w[1], gpu, cpu, planet::height(q, false, true) - G.W.datum, (int)planet::falls.size(), u, v_,
               planet::oasis(q));
        }
        worst = std::max(worst, d);
      }
      note("  ground: %d of %d places within 4 cm, worst %.2f m\n", good, n, worst);
      say("the card's ground is the processor's", good > 0.93 * n);
    }
    std::wstring nm(v.name, v.name + strlen(v.name));
    G.shot = docs + L"\\clime_" + nm + L".png";
    run(1);
    {
      const auto t0 = std::chrono::steady_clock::now();
      run(40);
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
      note("  %.1f ms a frame, %.0f fps\n", ms, 1000 / ms);
      // the parts of the drawing, each timed on its own
      G.beach.profile = true;
      run(60);
      const size_t m = G.beach.names.size();
      double before = 0;
      for (size_t i = 0; i < m; i++) before += ctx.ms[i];
      note("  gpu ms, one after the other: before %.1f, bodies %.2f, plants %.2f, land and water %.2f, sky %.2f, the rest %.2f, "
           "scene of %u x %u\n",
           before, ctx.ms[m], ctx.ms[m + 1], ctx.ms[m + 2], ctx.ms[m + 3], ctx.ms[m + 4], ctx.low.width, ctx.low.height);
      std::map<std::string, double> most;
      for (size_t i = 0; i < m; i++) most[ctx.called[G.beach.names[i]]] += ctx.ms[i];
      log += "   ";
      for (const auto& [n, t] : most)
        if (t > 0.25) note(" %s %.2f", n.c_str(), t);
      log += "\n";
      G.beach.profile = false;
      run(4);
    }
    if (!strcmp(v.name, "cold") || !strcmp(v.name, "icelake")) {
      // what snow and ice do: on foot, then a blast
      const bool onIce = v.name[0] == 'i';
      G.fly = false;
      run(60);
      auto S0 = ctx.read(G.beach.S[G.beach.s]);
      const float x0 = G.eye.x, z0 = G.eye.z;
      in.key['W'] = true;
      run(80);
      in.key['W'] = false;
      const float xs = G.eye.x, zs = G.eye.z;
      run(60);
      const float slid = std::hypot(G.eye.x - xs, G.eye.z - zs), walked = std::hypot(xs - x0, zs - z0);
      auto S1 = ctx.read(G.beach.S[G.beach.s]);
      int pressed = 0;
      double gone = 0, deepest = 0;
      for (size_t i = 0; i < S1.size(); i += 4) {
        const double d = S0[i] - S1[i];
        gone += d;
        pressed += d > 0.03;
        deepest = std::max(deepest, d);
      }
      note("  walked %.1f m, slid %.2f m; %d cells pressed, deepest %.3f m, packed away %.4f m3\n", walked, slid, pressed,
           deepest, gone * planet::DX * planet::DX);
      G.yaw += 3.14159f;
      G.pitch = -0.5f;
      run(40);
      G.shot = docs + L"\\clime_" + nm + L"_track.png";
      run(1);
      if (!onIce) say("feet press tracks into the snow, and it packs", pressed > 25 && gone > 0);
      else {
        say("ice carries you, takes no tracks, and you slide on it", pressed == 0 && slid > 0.3 && G.eye.y + G.W.datum > 1.4);
        const Vec3 f = G.fwd();
        const float bx = G.eye.x + f.x * 4.5f, bz = G.eye.z + f.z * 4.5f;
        G.boom({ bx, float(planet::ICE - G.W.datum) + 0.1f, bz }, 1.0f);
        run(150);
        auto hole = [&](double& deep, double& level) {
          const auto s = ctx.read(G.beach.S[G.beach.s]), u = ctx.read(G.beach.U[G.beach.u]);
          const int N = G.beach.N, cx_ = (int)std::floor(bx / planet::DX), cz_ = (int)std::floor(bz / planet::DX);
          int n = 0;
          deep = level = 0;
          for (int z = -60; z <= 60; z++)
            for (int x = -60; x <= 60; x++) {
              const size_t k = (((cx_ + x) % N + N) % N + (size_t)N * (((cz_ + z) % N + N) % N)) * 4;
              if (s[k] + G.W.datum < -1.0) {
                n++;
                deep += s[k] + G.W.datum;
                level += s[k] + s[k + 2] + u[k] + G.W.datum;
              }
            }
          if (n) {
            deep /= n;
            level /= n;
          }
          return n;
        };
        double deep, level, d2, l2;
        const int n1 = hole(deep, level);
        G.shot = docs + L"\\clime_icelake_hole.png";
        run(1);
        run(400);
        const int n2 = hole(d2, l2);
        note("  blast: a hole of %d cells, floor %.2f m, water %.2f m; %.0f s later %d cells\n", n1, deep, level, 400 / 60.0, n2);
        say("a blast opens the ice and water fills the hole", n1 > 40 && std::fabs(level) < 0.15);
        say("and it begins to freeze over again", n2 < n1);
      }
    }
    G.placeOn(off(v.at, 0, 0), to, 70);
    G.fly = true;
    G.yaw += v.look.x != 0 ? 0.f : 2.3f;
    G.pitch = -0.32f;
    run(70);
    G.shot = docs + L"\\clime_" + nm + L"_air.png";
    run(1);
  }
  set_ = keep;
  G.give();
  return log;
}
