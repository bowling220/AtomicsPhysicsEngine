// Rivers and waterfalls: how many there are, and the nearest fall from all round. Included by beachmap.cpp.
std::string testFalls(void (*pump)()) {
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\falls_" + n + L".png";
    run(1);
  };
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  const planet::D3 start = G.home[1], sea = G.home[0];
  auto off = [&](planet::D3 n, double ahead, double right) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  std::vector<std::pair<double, planet::Fall>> all;
  std::vector<uint64_t> ids;
  int land = 0, river = 0;
  for (int i = -9; i <= 9; i++)
    for (int j = -9; j <= 9; j++) {
      const planet::D3 n = off(start, i * 1000.0, j * 1000.0);
      const planet::Chart c = planet::Chart::of(n);
      if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) continue;
      ids.push_back(c.id);
      const planet::Fall f = planet::findFall(c);
      if (!f.is) continue;
      const planet::D3 d = f.n - start;
      all.push_back({ std::sqrt(planet::dot(d, d)) * planet::R, f });
    }
  for (int i = 0; i < 40000; i++) {
    const planet::D3 n = off(start, (i % 200 - 100) * 90.0, (i / 200 - 100) * 90.0);
    if (planet::height(n, true, true) > 2 || planet::noise(0, n) > 2) { land++; }
    if (planet::riverGate(n) > 0.9) river++;
  }
  std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.first < b.first; });
  snprintf(b, sizeof b, "%zu local maps looked at, %zu have a waterfall; land %.0f %%, river country %.0f %%\n", ids.size(),
           all.size(), land / 400.0, river / 400.0);
  log += b;
  for (size_t i = 0; i < all.size() && i < 6; i++) {
    snprintf(b, sizeof b, "  %.0f m from the start, bluff %.1f m\n", all[i].first, all[i].second.top);
    log += b;
  }
  say("there are waterfalls", !all.empty());
  if (all.empty()) return log;
  G.placeOn(off(start, -900, 0), sea * -1.0, 900);
  G.pitch = -0.5f;
  run(10);
  pic(L"00_from_900m");
  for (int q = 0; q < 2 && q < (int)all.size(); q++) {
    const planet::Fall f = all[q].second;
    const std::wstring w = q ? L"b" : L"";
    auto at = [&](double u, double v) { return planet::unit(f.n + f.f * (u / planet::R) + f.r * (v / planet::R)); };
    auto view = [&](const wchar_t* name, double u, double v, double up, double tu, double tv, double ty, int frames) {
      const planet::D3 n = at(u, v), t = at(tu, tv);
      G.placeOn(n, t - n, up);
      G.eye.y = float(std::max(planet::height(n), 0.0) + up - G.W.datum);
      G.fly = true;
      const double h = planet::height(t);
      (void)h;
      const planet::D3 d = t - n;
      G.pitch = (float)std::atan2(ty - (G.eye.y + G.W.datum), std::sqrt(planet::dot(d, d)) * planet::R);
      run(frames);
      pic(w + name);
    };
    view(L"01_front", 15, 3, 1.6, 0, 0, f.top * 0.55, 500);
    if (q == 0) {
      vkDeviceWaitIdle(ctx.dev);
      const auto a = std::chrono::steady_clock::now();
      run(120);
      vkDeviceWaitIdle(ctx.dev);
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 120;
      snprintf(b, sizeof b, "  in front of it %.2f ms, %.0f fps, %u x %u\n", ms, 1000 / ms, ctx.low.width, ctx.low.height);
      log += b;
      const auto U = ctx.read(G.beach.U[G.beach.u]);
      const auto S = ctx.read(G.beach.S[G.beach.s]);
      const auto M = ctx.read(G.beach.M[G.beach.s]);
      double lip = 0, foot = 0, moved = 0;
      double x, z;
      for (double v = -2; v <= 2; v += 0.05)
        for (int k = 0; k < 2; k++) {
          G.W.chart.at(at(k ? 2.0 : -1.0, v), x, z);
          const int i = int((((int)std::floor(z / 0.05) % 768) + 768) % 768) * 768 +
                        int((((int)std::floor(x / 0.05) % 768) + 768) % 768);
          (k ? foot : lip) += U[i * 4];
        }
      for (double u = -3; u < 4; u += 0.25)
        for (double v = -8; v <= 8; v += 0.5) {
          G.W.chart.at(at(u, v), x, z);
          const int i = int((((int)std::floor(z / 0.05) % 768) + 768) % 768) * 768 +
                        int((((int)std::floor(x / 0.05) % 768) + 768) % 768);
          moved = std::max(moved, (double)std::fabs(S[i * 4] - M[i * 4 + 3]));
        }
      snprintf(b, sizeof b, "  water over the lip %.3f m2, at the foot %.3f m2; the cliff moved at most %.3f m\n", lip * 0.05,
               foot * 0.05, moved);
      log += b;
      say("water runs over the lip and down", lip * 0.05 > 0.05 && foot > 0);
      say("the cliff stands", moved < 0.08);
    }
    view(L"02_side", 8, 9, 1.8, 1, 0, 3.5, 250);
    view(L"03_close", 6.5, -2.5, 1.5, 1, 0, 3.0, 250);
    view(L"04_top", -9, 2.5, 1.7, 2, 0, 5, 250);
    view(L"05_from_60m", 60, 12, 8, 0, 0, 4, 60);
    view(L"06_air", 30, 25, 22, 0, 0, 3, 120);
  }
  return log;
}
