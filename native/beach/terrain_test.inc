// --beach-shot terrain: the worn land and the rock formations (docs/superpowers/specs/2026-12-18-terrain-design.md). Every view
// is taken with the land as it was (Beach::old bit 64, planet::worn false) and as it is now, and the processor's ground is
// checked against the card's. Writes docs\terrain.txt and docs\terrain_<view>_before.png, _after.png. Included by beachmap.cpp.
std::string testTerrain(void (*pump)()) {
  if (wcsstr(GetCommandLineW(), L" terrain record")) return testRecord(pump);
  if (wcsstr(GetCommandLineW(), L" terrain memory")) return testMemory(pump);
  if (wcsstr(GetCommandLineW(), L" terrain dive")) return testDive(pump);
  if (wcsstr(GetCommandLineW(), L" terrain things")) return testThings(pump);
  if (wcsstr(GetCommandLineW(), L" terrain scan")) return testScan(pump);
  if (wcsstr(GetCommandLineW(), L" terrain forest")) return testForest(pump);
  if (wcsstr(GetCommandLineW(), L" terrain fire")) return testFire(pump);
  if (wcsstr(GetCommandLineW(), L" terrain ice ")) return testIce(pump);
  if (wcsstr(GetCommandLineW(), L" terrain moon")) return testMoon(pump);
  if (wcsstr(GetCommandLineW(), L" terrain drift")) return testFields(pump);
  if (wcsstr(GetCommandLineW(), L" terrain blobs")) return testBlobs(pump);
  if (wcsstr(GetCommandLineW(), L" palm")) return testPalms(pump);
  if (wcsstr(GetCommandLineW(), L" ground")) return testSoil(pump);
  if (wcsstr(GetCommandLineW(), L" chop")) return testChop(pump);
  if (wcsstr(GetCommandLineW(), L" grass")) return testGrass(pump);
  if (wcsstr(GetCommandLineW(), L" clime")) return testClimes(pump);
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
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  // what was worked out with the other land. The window is closed first: closing it keeps its ground, which was the other land
  auto worn = [&](bool on) {
    if (planet::worn != on) {
      if (G.beach.world && G.beach.live()) G.closeWindow();
      G.W.kept.clear();
      auto& wd = G.W.wood;
      wd.t.clear();
      wd.order.clear();
      wd.at[0] = -1;
      wd.next = 0;
      wd.dirty = true;
    }
    planet::worn = on;
    G.beach.old = on ? (G.beach.old & ~64) : (G.beach.old | 64);
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto at = [&](double x, double z) { return planet::unit(home + cx * (x / planet::R) + cz * (z / planet::R)); };
  auto slope = [&](D3 n) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    auto h = [&](double dx, double dz) {
      return planet::height(planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R)));
    };
    return std::hypot(h(2, 0) - h(-2, 0), h(0, 2) - h(0, -2)) / 4;
  };
  // the nearest place round the start that fits, searched in rings of 250 m out to 40 km, so every run finds the same one
  auto find = [&](auto fits) {
    for (int r = 1; r <= 160; r++) {
      const int n = 8 * r;
      for (int i = 0; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p = at(std::cos(a) * r * 250.0, std::sin(a) * r * 250.0);
        if (fits(p)) return p;
      }
    }
    return home;
  };

  // away: the way back from the spot to the eye; off: metres back; up: metres over the spot's height (in the air) or the eye's
  // height (on the ground)
  struct View {
    const char* name;
    D3 spot, away;
    double off, up;
    bool ground;
  };

  auto downhill = [&](D3 n) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    auto h = [&](double dx, double dz) {
      return planet::height(planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R)));
    };
    const double gx = h(2, 0) - h(-2, 0), gz = h(0, 2) - h(0, -2);
    return planet::unit(ax * -gx + az * -gz);
  };
  const D3 peak = find([&](D3 p) { return planet::height(p, true) > 250; }), hill = find([&](D3 p) {
                                                                               const double y = planet::height(p, true);
                                                                               return y > 140 && y < 220;
                                                                             });
  const D3 steep = find([&](D3 p) {
    const double y = planet::height(p, true);
    return y > 40 && y < 120 && slope(p) > 0.6 && planet::clime(p).desert < 0.02;
  }),
           inland = find([&](D3 p) {
             const double y = planet::height(p, true);
             return y > 20 && y < 60 && slope(p) < 0.15;
           });
  // the plain: over 1 km round a place, how much the height spreads, now or with the land as it was
  auto spread = [&](D3 c, bool now) {
    planet::worn = now;
    D3 ax, az;
    planet::Chart::of(c).axes(c, ax, az);
    double s1 = 0, s2 = 0;
    int n = 0;
    for (int i = -10; i <= 10; i++)
      for (int j = -10; j <= 10; j++) {
        const double y = planet::height(planet::unit(c + ax * (i * 50.0 / planet::R) + az * (j * 50.0 / planet::R)), true);
        s1 += y;
        s2 += y * y;
        n++;
      }
    planet::worn = true;
    return std::sqrt(std::max(0.0, s2 / n - s1 * s1 / n / n));
  };
  // flat as the land was
  const D3 plain = find([&](D3 p) {
    planet::worn = false;
    const double y = planet::height(p, true);
    planet::worn = true;
    return y > 9 && y < 16 && spread(p, false) < 3;
  });
  const D3 ax0 = planet::unit(home - G.home[0]);  // inland from the start
  const View V[] = { { "mountains_600m", peak, ax0 * -1.0, 1400, 600, false },
                     { "mountain_120m", hill, downhill(hill), 350, 120, false },
                     { "steep", steep, downhill(steep), 25, 1.7, true },
                     { "inland", inland, ax0 * -1.0, 0, 1.7, true },
                     { "plain", plain, ax0 * -1.0, 0, 1.7, true },
                     { "plain_80m", plain, ax0, 600, 80, false },
                     { "coast", home, ax0, 0, 1.7, true } };
  auto take = [&](const View& v, bool now) {
    worn(now);
    const D3 away = planet::unit(v.away - v.spot * planet::dot(v.away, v.spot)),
             from = v.off > 0 ? planet::unit(v.spot + away * (v.off / planet::R)) : v.spot;
    const double hs = std::max(0.0, planet::height(v.spot)), hf = std::max(0.0, planet::height(from));
    G.placeOn(from, away * -1.0, v.ground ? 1.7 : std::max(8.0, hs + v.up - hf));
    double x, z;
    G.W.chart.at(v.spot, x, z);
    if (v.ground) {
      G.fly = false;
      if (v.off > 0) G.lookAt(G.eye, { (float)x, float(planet::height(v.spot) - G.W.datum + 6), (float)z });
      else G.pitch = -0.05f;
    } else G.lookAt(G.eye, { (float)x, float(planet::height(v.spot) - G.W.datum), (float)z });
    run(v.ground ? 200 : 120);
    G.shot = docs + L"\\terrain_" + std::wstring(v.name, v.name + strlen(v.name)) + (now ? L"_after.png" : L"_before.png");
    run(1);
  };
  if (wcsstr(GetCommandLineW(), L" rock")) {
    // only bare rock: the old way (bit 512) and the new from the same place, about a minute
    const View Q[] = { { "rock_mountain", hill, downhill(hill), 350, 120, false },
                       { "rock_sunny", hill, G.W.sun0, 700, 320, false },
                       { "rock_range", peak, ax0 * -1.0, 1400, 600, false },
                       { "rock_slope", steep, downhill(steep), 25, 1.7, true },
                       { "rock_close", steep, downhill(steep), 12, 5, false } };
    // the new way only, against the old pictures there are
    const bool quick = wcsstr(GetCommandLineW(), L" quick") != nullptr;
    for (const View& v : Q) {
      if (quick) {
        take(v, true);
        continue;
      }
      G.beach.old |= 512;
      take(v, true);
      G.beach.old &= ~512;
      const std::wstring n = docs + L"\\terrain_" + std::wstring(v.name, v.name + strlen(v.name));
      run(2);
      MoveFileExW((n + L"_after.png").c_str(), (n + L"_before.png").c_str(), MOVEFILE_REPLACE_EXISTING);
      run(40);
      G.shot = n + L"_after.png";
      run(3);
    }
    set_ = keep;
    G.give();
    return "pictures only\n";
  }
  if (wcsstr(GetCommandLineW(), L" tone")) {
    // only the light and the display curve: the old way (bit 256) and the new, at the same places
    for (int bit : { 256, 0 }) {
      G.beach.old = (G.beach.old & ~256) | bit;
      G.beach.sunDone = { 9, 9, 9 };
      for (const View& v : V) {
        take(v, true);
        if (bit) {
          const std::wstring n = docs + L"\\terrain_" + std::wstring(v.name, v.name + strlen(v.name));
          MoveFileExW((n + L"_after.png").c_str(), (n + L"_oldtone.png").c_str(), MOVEFILE_REPLACE_EXISTING);
        }
      }
    }
    set_ = keep;
    G.give();
    return "pictures only\n";
  }
  for (const View& v : V) {
    snprintf(b, sizeof b, "  %-16s %7.1f m over the sea, slope %.2f\n", v.name, planet::height(v.spot), slope(v.spot));
    log += b;
    take(v, false);
    take(v, true);
    // and without the land's light on itself, to compare
    const std::wstring n = docs + L"\\terrain_" + std::wstring(v.name, v.name + strlen(v.name));
    MoveFileExW((n + L"_after.png").c_str(), (n + L"_lit.png").c_str(), MOVEFILE_REPLACE_EXISTING);
    G.beach.old |= 128;
    take(v, true);
    G.beach.old &= ~128;
    MoveFileExW((n + L"_after.png").c_str(), (n + L"_unlit.png").c_str(), MOVEFILE_REPLACE_EXISTING);
    MoveFileExW((n + L"_lit.png").c_str(), (n + L"_after.png").c_str(), MOVEFILE_REPLACE_EXISTING);
  }
  // the card's ground against the processor's: 1000 cells of a fresh window, where nobody dug and the sand lies still
  auto heightMatch = [&](D3 spot) {
    worn(true);
    G.placeOn(spot, cx, 1.7);
    G.fly = false;
    run(240);
    const auto Sg = ctx.read(G.beach.M[G.beach.s]);
    const int* w = G.beach.pg.win;
    int good = 0, n = 0;
    double worst = 0;
    uint32_t h = 12345;
    // as it was made: loose ground on a steep slope has slid a little by now
    for (int i = 0; i < 1000; i++) {
      h = planet::hash(h + i);
      const int x = w[0] + 40 + int(h % 688), z = w[1] + 40 + int((h >> 12) % 688);
      if (std::hypot((x + 0.5) * planet::DX - G.eye.x, (z + 0.5) * planet::DX - G.eye.z) < 3) {
        i--;
        continue;
      } /* not under your feet: you push loose ground down a steep slope */
      const float gpu = Sg[size_t(((z % 768) + 768) % 768 * 768 + ((x % 768) + 768) % 768) * 4 + 3];
      const double cpu = planet::height(G.W.chart.dir((x + 0.5) * planet::DX, (z + 0.5) * planet::DX)) - G.W.datum;
      const double d = std::fabs(gpu - cpu);
      n++;
      good += d < 0.02;
      if (d > worst) {
        const D3 q = G.W.chart.dir((x + 0.5) * planet::DX, (z + 0.5) * planet::DX);
        snprintf(b, sizeof b, "    worst so far: cell %d %d, card %.2f, processor %.2f, without falls %.2f, falls near %d\n",
                 x - w[0], z - w[1], gpu, cpu, planet::height(q, false, true) - G.W.datum, (int)planet::falls.size());
        if (d > 0.05) log += b;
      }
      worst = std::max(worst, d);
    }
    snprintf(b, sizeof b, "  heights: %d of %d within 2 cm, worst %.3f m\n", good, n, worst);
    log += b;
    return good >= n * 995 / 1000;
  };
  {
    const double was = spread(plain, false), now = spread(plain, true);
    snprintf(b, sizeof b, "  the plain over 1 km: heights spread %.1f m, before %.1f m\n", now, was);
    log += b;
    say("the plain has hills of its own", now >= 6 && was < 3);
  }
  // gullies: across the slope of the mountain view, how sharply the height bends every 5 m, now and with the land as it was
  auto rough = [&](D3 c, bool now) {
    planet::worn = now;
    const D3 dn = downhill(c), along = planet::unit(planet::cross(c, dn));
    std::vector<double> h;
    for (int i = -20; i <= 20; i++) h.push_back(planet::height(planet::unit(c + along * (i * 5.0 / planet::R)), true));
    planet::worn = true;
    double s2 = 0;
    for (size_t i = 1; i + 1 < h.size(); i++) {
      const double d = h[i - 1] - 2 * h[i] + h[i + 1];
      s2 += d * d;
    }
    return std::sqrt(s2 / (h.size() - 2));
  };
  {
    const double was = rough(hill, false), now = rough(hill, true);
    snprintf(b, sizeof b, "  across the mountain: bends %.2f m every 5 m, before %.2f m\n", now, was);
    log += b;
    say("gullies cut the mountain", now >= 2 * was);
  }
  // no walls: down the steep slope and across it, every half metre for 60 m, the ground never climbs more than 1.5 m in a metre.
  // Sharp gully creases once made 2.4 m steps in half a metre
  {
    const D3 dn = downhill(steep), al = planet::unit(planet::cross(steep, dn));
    double mx = 0;
    for (const D3 dir : { dn, al }) {
      double prev = 0;
      for (int i = -60; i <= 60; i++) {
        const double y = planet::height(planet::unit(steep + dir * (i * 0.5 / planet::R)));
        if (i > -60) mx = std::max(mx, std::fabs(y - prev) / 0.5);
        prev = y;
      }
    }
    snprintf(b, sizeof b, "  the steep slope at its steepest: %.2f\n", mx);
    log += b;
    say("no walls on the steep slope", mx < 1.5);
  }
  say("the card's ground is the processor's, inland", heightMatch(inland));
  say("and on a steep slope", heightMatch(steep));
  worn(true);
  set_ = keep;
  G.give();
  return log;
}
