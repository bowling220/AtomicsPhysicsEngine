// --beach-shot terrain: the worn land and the rock formations (docs/superpowers/specs/2026-12-18-terrain-design.md). Every view is taken with
// the land as it was (Beach::old bit 64, planet::worn false) and as it is now, and the processor's ground is checked against the card's.
// Writes docs\terrain.txt and docs\terrain_<view>_before.png, _after.png. Included by beachmap.cpp.
std::string testTerrain(void (*pump)()) {
  using S = Settings; using planet::D3; std::string log; char b[400]; Game& G = *game; G.hint = -1; const Settings keep = set_; set_.file.clear(); set_.preset(3); set_.v[S::WEATHER] = 1; G.give();
  auto run = [&](int n) { for (int i = 0; i < n; i++) { pump(); G.control(1 / 60.f); G.frame(1 / 60.0); } };
  auto say = [&](const char* what, bool good) { snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED"); log += b; };
  auto worn = [&](bool on) { planet::worn = on; G.beach.old = on ? (G.beach.old & ~64) : (G.beach.old | 64); };
  const D3 home = G.home[1]; D3 cx, cz; planet::Chart::of(home).axes(home, cx, cz);
  auto at = [&](double x, double z) { return planet::unit(home + cx * (x / planet::R) + cz * (z / planet::R)); };
  auto slope = [&](D3 n) { D3 ax, az; planet::Chart::of(n).axes(n, ax, az); auto h = [&](double dx, double dz) { return planet::height(planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R))); }; return std::hypot(h(2, 0) - h(-2, 0), h(0, 2) - h(0, -2)) / 4; };
  // the nearest place round the start that fits, searched in rings of 250 m out to 40 km, so every run finds the same one
  auto find = [&](auto fits) { for (int r = 1; r <= 160; r++) { const int n = 8 * r; for (int i = 0; i < n; i++) { const double a = 2 * planet::PI * i / n; const D3 p = at(std::cos(a) * r * 250.0, std::sin(a) * r * 250.0); if (fits(p)) return p; } } return home; };
  struct View { const char* name; D3 spot, away; double off, up; bool ground; };   // away: the way back from the spot to the eye; off: metres back; up: metres over the spot's height (in the air) or the eye's height (on the ground)
  auto downhill = [&](D3 n) { D3 ax, az; planet::Chart::of(n).axes(n, ax, az); auto h = [&](double dx, double dz) { return planet::height(planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R))); }; const double gx = h(2, 0) - h(-2, 0), gz = h(0, 2) - h(0, -2); return planet::unit(ax * -gx + az * -gz); };
  const D3 peak = find([&](D3 p) { return planet::height(p, true) > 250; }), hill = find([&](D3 p) { const double y = planet::height(p, true); return y > 140 && y < 220; });
  const D3 steep = find([&](D3 p) { const double y = planet::height(p, true); return y > 40 && y < 120 && slope(p) > 0.6; }), inland = find([&](D3 p) { const double y = planet::height(p, true); return y > 20 && y < 60 && slope(p) < 0.15; });
  const D3 ax0 = planet::unit(home - G.home[0]);   // inland from the start
  const View V[] = { { "mountains_600m", peak, ax0 * -1.0, 1400, 600, false }, { "mountain_120m", hill, downhill(hill), 350, 120, false }, { "steep", steep, downhill(steep), 25, 1.7, true }, { "inland", inland, ax0 * -1.0, 0, 1.7, true }, { "coast", home, ax0, 0, 1.7, true } };
  auto take = [&](const View& v, bool now) {
    worn(now); const D3 away = planet::unit(v.away - v.spot * planet::dot(v.away, v.spot)), from = v.off > 0 ? planet::unit(v.spot + away * (v.off / planet::R)) : v.spot; const double hs = std::max(0.0, planet::height(v.spot)), hf = std::max(0.0, planet::height(from));
    G.placeOn(from, away * -1.0, v.ground ? 1.7 : std::max(8.0, hs + v.up - hf)); double x, z; G.W.chart.at(v.spot, x, z);
    if (v.ground) { G.fly = false; if (v.off > 0) G.lookAt(G.eye, { (float)x, float(planet::height(v.spot) - G.W.datum + 6), (float)z }); else G.pitch = -0.05f; } else G.lookAt(G.eye, { (float)x, float(planet::height(v.spot) - G.W.datum), (float)z });
    run(v.ground ? 200 : 120); G.shot = docs + L"\\terrain_" + std::wstring(v.name, v.name + strlen(v.name)) + (now ? L"_after.png" : L"_before.png"); run(1);
  };
  for (const View& v : V) { snprintf(b, sizeof b, "  %-16s %7.1f m over the sea, slope %.2f\n", v.name, planet::height(v.spot), slope(v.spot)); log += b; take(v, false); take(v, true); }
  // the card's ground against the processor's: 1000 cells of a fresh window, where nobody dug and the sand lies still
  auto heightMatch = [&](D3 spot) {
    worn(true); G.placeOn(spot, cx, 1.7); G.fly = false; run(240); const auto Sg = ctx.read(G.beach.S[G.beach.s]); const int* w = G.beach.pg.win; int good = 0, n = 0; double worst = 0; uint32_t h = 12345;
    for (int i = 0; i < 1000; i++) { h = planet::hash(h + i); const int x = w[0] + 40 + int(h % 688), z = w[1] + 40 + int((h >> 12) % 688); const float gpu = Sg[size_t(((z % 768) + 768) % 768 * 768 + ((x % 768) + 768) % 768) * 4];
      const double cpu = planet::height(G.W.chart.dir((x + 0.5) * planet::DX, (z + 0.5) * planet::DX)) - G.W.datum; const double d = std::fabs(gpu - cpu); n++; good += d < 0.02; worst = std::max(worst, d); }
    snprintf(b, sizeof b, "  heights: %d of %d within 2 cm, worst %.3f m\n", good, n, worst); log += b; return good >= n * 98 / 100;   // about 1 % of cells differ on the land before 2026-12-18 too: sand that slid, things lying on it
  };
  say("the card's ground is the processor's, inland", heightMatch(inland)); say("and on a steep slope", heightMatch(steep));
  worn(true); set_ = keep; G.give(); return log;
}
