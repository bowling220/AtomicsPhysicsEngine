// The land: a palm grove, dunes, a field, a wood and a cove, found by the formulas of the ground. Included by beachmap.cpp.
std::string testScenery(void (*pump)()) {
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
    G.shot = docs + L"\\scenery_" + n + L".png";
    run(1);
  };
  const planet::D3 start = G.home[1], sea = G.home[0];
  auto off = [&](planet::D3 n, double ahead, double right) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  auto grove = [&](planet::D3 n) { return planet::noise(6, n) + 0.6 * planet::noise(5, n); };
  auto find = [&](auto good, planet::D3& at) {
    for (int ring = 1; ring < 130; ring++)
      for (int i = -ring; i <= ring; i++)
        for (int e = 0; e < 4; e++) {
          const double a = i * 35.0, c = ring * 35.0;
          const planet::D3 n = e == 0   ? off(start, a, c)
                               : e == 1 ? off(start, a, -c)
                               : e == 2 ? off(start, c, a)
                                        : off(start, -c, a);
          if (good(n, planet::height(n, true, true))) {
            at = n;
            return true;
          }
        }
    return false;
  };
  auto uphill = [&](planet::D3 n, double s) {
    planet::D3 best = off(n, 1, 0);
    double h = -1e9;
    for (int i = 0; i < 24; i++) {
      const double a = i * planet::PI / 12;
      const planet::D3 q = off(n, s * std::cos(a), s * std::sin(a));
      const double y = planet::height(q, true, true);
      if (y > h) {
        h = y;
        best = q;
      }
    }
    return best;
  };

  struct Spot {
    const wchar_t* name;
    planet::D3 n, to;
    float up, pitch;
    bool fly;
  };

  std::vector<Spot> spots;
  planet::D3 n;
  if (find(
          [&](planet::D3 q, double y) {
            return y > 0.5 && y < 1.1 && grove(uphill(q, 25)) > 0.25 && planet::height(uphill(q, 25), true, true) > 2.2;
          },
          n)) {
    const planet::D3 u = uphill(n, 30);
    spots.push_back({ L"1_palms", n, u, 1.7f, 0.06f, false });
    spots.push_back({ L"2_palms_along", n, off(u, 0, 60), 1.7f, 0.04f, false });
    spots.push_back({ L"3_palms_air", planet::unit(n * 2 - u), u, 14, -0.25f, true });
  } else log += "no palms found\n";
  if (find(
          [&](planet::D3 q, double y) {
            return y > 4.2 && y < 5.4 && planet::noise(3, q) - 0.6 * planet::noise(2, q) > 0.1 &&
                   planet::height(q, true, true) > planet::height(off(q, 12, 0), true, true) + 0.8;
          },
          n)) {
    spots.push_back({ L"4_dunes", n, off(n, 60, 20), 1.7f, -0.05f, false });
    spots.push_back({ L"5_dunes_back", n, off(n, -60, 30), 1.7f, -0.05f, false });
  } else log += "no dunes found\n";
  if (find(
          [&](planet::D3 q, double y) {
            const double d = planet::Wood::density(q, y);
            return y > 7.8 && d > 0.0008 && d < 0.008 && planet::Wood::density(off(q, 120, 0), 9) > 0.03;
          },
          n)) {
    spots.push_back({ L"6_field", n, off(n, 100, 0), 1.7f, -0.02f, false });
    spots.push_back({ L"7_field_down", n, off(n, 100, 40), 1.7f, -0.35f, false });
  } else log += "no field found\n";
  if (find([&](planet::D3 q, double y) { return planet::Wood::density(q, y) > 0.08; }, n))
    spots.push_back({ L"8_wood", n, off(n, 100, 0), 1.7f, 0.03f, false });
  else log += "no wood found\n";
  spots.push_back({ L"9_cove", off(start, 60, 0), off(start, -200, 60), 60, -0.30f, true });
  for (const Spot& s : spots) {
    G.placeOn(s.n, s.to - s.n, s.up);
    if (s.fly) {
      G.fly = true;
      G.eye.y = float(std::max(planet::height(s.n), 0.0) + s.up - G.W.datum);
    } else G.fly = false;
    G.pitch = s.pitch;
    run(260);
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 90;
    const planet::D3 d = s.n - start;
    snprintf(b, sizeof b, "%-16ls %6.2f ms, %4.0f fps, %5.0f m from the start, ground %.1f m, %d trees near\n", s.name, ms,
             1000 / ms, std::sqrt(planet::dot(d, d)) * planet::R, planet::height(s.n),
             (int)std::count_if(G.W.wood.t.begin(), G.W.wood.t.end(), [](const planet::Wood::Tree& t) { return t.kind >= 0; }));
    log += b;
    pic(s.name);
  }
  return log;
}
