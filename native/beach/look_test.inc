// The props close up, and the sky: clouds and their shade, mist, rays, the moon, what still water mirrors. Included by
// beachmap.cpp.
std::string testLook(void (*pump)()) {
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
    G.shot = docs + L"\\look_" + n + L".png";
    run(1);
  };
  auto fps = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 90;
    snprintf(b, sizeof b, "%-22s %6.2f ms, %4.0f fps\n", what, ms, 1000 / ms);
    log += b;
  };
  const planet::D3 start = G.home[1], sea = G.home[0];
  auto off = [&](planet::D3 n, double ahead, double right) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  // the props on the sand, with sand, water and a hand's work
  const bool brief = wcsstr(GetCommandLineW(), L" sky");  // only the sky and still water
  run(brief ? 60 : 200);
  if (!brief) {
    const Vec3 e0 = G.eye;
    const float fx = std::sin(G.yaw), fz = std::cos(G.yaw), gx = e0.x - fx * 2.0f, gz = e0.z - fz * 2.0f;
    G.lookAt({ gx, e0.y, gz }, { gx - fx * 2, e0.y - 1.6f, gz - fz * 2 });
    run(20);
    const float gy = G.beach.stateAt(0)[1];
    const float cx = gx - fx * 2, cz = gz - fz * 2;
    G.put(8, { cx, gy + 0.22f, cz });
    run(3);
    const int bucket = G.slot;
    G.put(9, { cx + fz * 0.45f, gy + 0.15f, cz - fx * 0.45f });
    run(3);
    G.put(3, { cx - fz * 1.0f, gy + 0.45f, cz + fx * 1.0f });
    run(3);
    G.put(10, { cx + fx * 0.55f, gy + 0.15f, cz + fz * 0.55f });
    run(3);
    run(150);
    auto at = [&](int slot) {
      const auto B = ctx.read(G.beach.B[G.beach.b]);
      const float* r = &B[slot * 20];
      return Vec3{ r[0], r[1], r[2] };
    };
    auto see = [&](Vec3 c, float away, float up, const wchar_t* n) {
      G.fly = true;
      G.lookAt({ c.x + fx * away, c.y + up, c.z + fz * away }, c);
      run(50);
      pic(n);
    };
    const Vec3 c = at(bucket);
    see(c, 1.7f, 0.9f, L"01_props");
    see(c, 0.55f, 0.35f, L"02_bucket");
    see(at(bucket + 1), 0.28f, 0.16f, L"03_cup");
    see(at(bucket + 2), 1.1f, 0.6f, L"04_crate");
    see(at(bucket + 3), 0.5f, 0.45f, L"05_stick");
    {
      const Vec3 q{ c.x + fx * 1.2f, c.y, c.z + fz * 1.2f };
      G.brush = 0.35f;
      G.lookAt({ q.x + fx, c.y + 1.3f, q.z + fz }, { q.x, c.y - 0.2f, q.z });
      run(20);
      in.left = true;
      run(40);
      G.lookAt({ c.x + fx * 0.95f, c.y + 1.05f, c.z + fz * 0.95f }, { c.x, c.y + 0.35f, c.z });
      run(100);
      in.left = false;
      run(120);
      see(c, 0.60f, 0.55f, L"06_bucket_sand");
    }
  }
  // the sky, from the beach
  const float sun0 = G.sunAngle;

  struct Sky {
    const wchar_t* name;
    float sun, pitch;
    double turn;
  };

  const Sky K[] = { { L"10_noon", 1.2f, 0.16f, 0 },          { L"11_afternoon", 0.7f, 0.12f, 0.9 },
                    { L"12_low", 0.16f, 0.05f, 0 },          { L"13_low_side", 0.16f, 0.0f, 1.2 },
                    { L"14_dusk", -0.02f, 0.08f, 0 },        { L"15_moon", -0.42f, 0.36f, 9.0 },
                    { L"16_moon_land", -0.75f, -0.05f, 1.2 } };
  for (const Sky& k : K) {
    if (wcsstr(GetCommandLineW(), L" sky water")) break;
    G.placeOn(start, sea, 1.7);
    G.fly = true;
    G.sunAngle = k.sun;
    run(2);
    const Vec3 s{ G.beach.last.day[0], G.beach.last.day[1], G.beach.last.day[2] };
    G.yaw = std::atan2(s.x, s.z) + (float)k.turn;
    if (k.turn > 8) G.yaw = std::atan2(G.beach.last.moon[0], G.beach.last.moon[2]) + 0.15f;
    G.pitch = k.pitch;
    run(brief ? 120 : k.sun < -0.1f ? 420 : 180);
    if (!brief) fps("sky");
    snprintf(b, sizeof b, "  %ls: sun at height %.2f, light from %.2f\n", k.name, s.y, G.beach.last.sun.y);
    log += b;
    pic(k.name);
  }
  G.sunAngle = sun0;
  // mirrors: the palms and cliffs across still water, low over the sea
  for (int k = 0; k < 3; k++) {
    G.placeOn(off(start, 60 + 60 * k, 40 * k), start - sea, 1.2);
    G.fly = true;
    G.eye.y = float((k ? 1.4 : 0.9) - G.W.datum);
    G.pitch = -0.04f;
    run(brief ? 90 : 240);
    pic(L"2" + std::to_wstring(k) + L"_mirror");
  }
  if (brief) return log;
  G.placeOn(off(start, 0, 0), sea, 400);
  G.fly = true;
  G.pitch = -0.35f;
  run(200);
  fps("from 400 m");
  pic(L"30_shadows");
  G.placeOn(start, sea, 12000);
  G.fly = true;
  G.pitch = -0.6f;
  run(120);
  pic(L"31_high");
  return log;
}
