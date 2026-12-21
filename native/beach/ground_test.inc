// --beach-shot terrain ground [before]: sand, dirt, gravel and a broken rock from close by, for comparing two builds.
// Writes docs\ground_<view>_<before|after>.png. Included by beachmap.cpp.
std::string testSoil(void (*pump)()) {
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
  const wchar_t* end = wcsstr(GetCommandLineW(), L" before") ? L"_before.png" : L"_after.png";
  auto pic = [&](const wchar_t* n) {
    run(30);
    G.shot = docs + L"\\ground_" + n + end;
    run(2);
  };
  auto speed = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 90;
    snprintf(b, sizeof b, "  %-34s %6.2f ms, %.0f fps\n", what, ms, 1000 / ms);
    log += b;
  };
  // a dry level place near the start, the same one every time
  const D3 start = G.home[1], sea = G.home[0];
  auto flat = [](D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); };
  auto off = [&](D3 n, double ahead, double right) {
    const D3 f = flat(sea, n), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  D3 dry = start;
  double best = 1e9;
  for (int i = 0; i < 3000; i++) {
    const D3 q = off(start, -20 - (i % 60) * 4, (i / 60 - 25) * 6);
    const double h = planet::height(q, true),
                 g = std::fabs(planet::height(off(q, 4, 0), true) - h) + std::fabs(planet::height(off(q, 0, 4), true) - h),
                 s = g + (h < 3 ? 10 : 0);
    if (s < best) {
      best = s;
      dry = q;
    }
  }
  // looking so that the light comes from the side
  G.placeOn(dry, flat(G.W.sun0, dry), 1.7);
  G.fly = true;
  run(120);
  const Vec3 e = G.eye;
  const float gy = e.y - 1.7f;
  D3 cx, cz;
  G.W.chart.axes(dry, cx, cz);
  const float sun = float(std::atan2(planet::dot(G.W.sun0, cx), planet::dot(G.W.sun0, cz))), an = sun + 1.0f;
  const float fx = std::sin(an), fz = std::cos(an), rx = -fz, rz = fx;
  const bool quick = wcsstr(GetCommandLineW(), L" quick") != nullptr;
  snprintf(b, sizeof b, "  eye at %.2f %.2f %.2f\n", e.x, e.y, e.z);
  log += b;
  G.yaw = an;
  G.pitch = -0.35f;
  pic(L"walk");
  speed("standing on sand");
  G.lookAt({ e.x, gy + 0.40f, e.z }, { e.x + fx * 0.45f, gy, e.z + fz * 0.45f });
  pic(L"sand_near");
  const wchar_t* names[3] = { L"heap_sand", L"heap_dirt", L"heap_gravel" };
  for (int k = quick ? 2 : 0; k < 3; k++) {
    const float x = e.x + fx * 2 + rx * (k - 1) * 1.7f, z = e.z + fz * 2 + rz * (k - 1) * 1.7f;
    G.stuff = k;
    G.brush = 0.45f;
    G.lookAt({ x - fx * 1.5f, gy + 1.6f, z - fz * 1.5f }, { x, gy, z });
    run(6);
    in.right = true;
    run(60);
    in.right = false;
    run(90);
    G.lookAt({ x - fx * 1.05f, gy + 0.75f, z - fz * 1.05f }, { x, gy + 0.12f, z });
    pic(names[k]);
    if (k == 2) speed("over a heap of gravel");
    G.lookAt({ x - fx * 0.48f, gy + 0.52f, z - fz * 0.48f }, { x - fx * 0.1f, gy + 0.15f, z - fz * 0.1f });
    pic((std::wstring(names[k]) + L"_near").c_str());
  }
  if (quick) {
    G.waves = 1;
    set_ = keep;
    G.give();
    return log;
  }
  G.stuff = 0;
  G.lookAt({ e.x - fx * 0.3f, gy + 1.7f, e.z - fz * 0.3f }, { e.x + fx * 2, gy, e.z + fz * 2 });
  pic(L"heaps");
  // a rock, then the hammer
  const float qx = e.x - fx * 3, qz = e.z - fz * 3;
  G.sizes[1] = 0.55f;
  G.put(1, { qx, gy + 0.6f, qz });
  run(150);
  const float* r = G.beach.stateAt(32 + G.slot);
  const Vec3 c{ r[0], r[1], r[2] };
  G.lookAt({ c.x - fx * 1.9f, c.y + 1.0f, c.z - fz * 1.9f }, c);
  pic(L"rock_whole");
  G.power = Game::HAMMER;
  G.using_ = false;
  in.key['Y'] = true;
  run(2);
  in.key['Y'] = false;
  run(200);
  pic(L"rock_broken");
  G.lookAt({ c.x - fx * 1.0f, gy + 0.7f, c.z - fz * 1.0f }, { c.x, gy + 0.05f, c.z });
  pic(L"rock_broken_near");
  speed("over the broken rock");
  G.waves = 1;
  set_ = keep;
  G.give();
  return log;
}
