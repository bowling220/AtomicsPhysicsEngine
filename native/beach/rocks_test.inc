// Boulders, and sand dropped on them, with the real controls. Included by beachmap.cpp.
std::string testRocks(void (*pump)()) {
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
    G.shot = docs + L"\\rocks_" + n + L".png";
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
  pic(L"01_landing");
  run(200);
  pic(L"02_landing_later");
  // the rockiest stretch of coast within a few kilometres
  planet::D3 best = start, look = sea;
  double most = -1;
  for (int i = 0; i < 60000; i++) {
    const planet::D3 q = off(start, -1500 + 12.0 * (i % 250), (i / 250 - 120) * 25.0);
    const double y = planet::height(q, true);
    if (y < 0.5 || y > 1.5) continue;
    const double r = planet::noise(6, q) * 0.75 + planet::noise(7, q) * 0.45;
    if (r > most) {
      most = r;
      best = q;
    }
  }
  {
    double lo = 1e9;
    for (int k = 0; k < 24; k++) {
      const planet::D3 q = off(best, 14 * std::cos(k * 0.2618), 14 * std::sin(k * 0.2618));
      const double y = planet::height(q, true);
      if (y < lo) {
        lo = y;
        look = q - best;
      }
    }
    look = planet::unit(look);
  }
  G.placeOn(best, look, 1.7);
  G.pitch = -0.18f;
  G.fly = true;
  run(200);
  pic(L"03_cove");
  snprintf(b, sizeof b, "rocky %.2f\n", most);
  log += b;
  for (int k = 0; k < 3; k++) {
    G.yaw += 1.57f;
    run(60);
    pic(L"04_round_" + std::to_wstring(k));
  }
  G.yaw += 1.57f;
  {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(120);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 120;
    snprintf(b, sizeof b, "  among the rocks %.2f ms, %.0f fps, %u x %u\n", ms, 1000 / ms, ctx.low.width, ctx.low.height);
    log += b;
  }
  // a boulder on dry ground
  const auto B = ctx.read(G.beach.B[G.beach.b]);
  int n = 0, far_ = 0, pick = -1;
  double score = -1e9;
  for (int i = 0; i < 512; i++) {
    const float* r = &B[i * 20];
    if (r[3] != 1) continue;
    (i < 128 ? n : far_)++;
    const double y = r[1] + G.W.datum, d = std::hypot(r[0] - G.eye.x, r[2] - G.eye.z);
    if (i < 128) {
      const double s = -std::fabs(r[17] - 0.5) * 8 - (y < 0.9 ? 6 : 0) - d * 0.05;
      if (r[17] > 0.25 && s > score) {
        score = s;
        pick = i;
      }
    }
  }
  snprintf(b, sizeof b, "  %d rocks in the window, %d round it, chosen %d\n", n, far_, pick);
  log += b;
  if (pick < 0) {
    say("there is a boulder", false);
    return log;
  }
  const float* r = &B[pick * 20];
  const Vec3 c{ r[0], r[1], r[2] };
  const float tall = r[17], wide = std::max(r[16], r[18]);
  snprintf(b, sizeof b, "  boulder: half sizes %.2f %.2f %.2f, %.0f kg\n", r[16], r[17], r[18], r[19]);
  log += b;
  const float dx = std::sin(G.yaw + 2.4f), dz = std::cos(G.yaw + 2.4f);
  G.lookAt({ c.x + dx * (wide + 1.5f), c.y + 1.1f, c.z + dz * (wide + 1.5f) }, c);
  run(80);
  pic(L"05_boulder");
  G.lookAt({ c.x + dx * (wide + 0.5f), c.y + tall + 0.25f, c.z + dz * (wide + 0.5f) }, { c.x, c.y + tall * 0.7f, c.z });
  run(40);
  pic(L"06_boulder_near");
  auto total = [&] {
    const auto S = ctx.read(G.beach.S[G.beach.s]), T = ctx.read(G.beach.TP[0]);
    double v = 0, t = 0;
    for (size_t i = 0; i < S.size(); i += 4) {
      v += S[i];
      t += T[i];
    }
    return std::pair<double, double>(v * 2.5, t * 2.5);
  };
  run(120);
  const auto v0 = total();
  G.waves = 0;
  for (int round = 0; round < 3; round++) {
    const float gx = c.x + dx * (wide + 1.1f), gz = c.z + dz * (wide + 1.1f);
    G.brush = 0.40f;
    G.lookAt({ gx + dx * 1.0f, c.y + 1.4f, gz + dz * 1.0f }, { gx, c.y - 0.3f, gz });
    run(30);
    in.left = true;
    run(45);
    const bool has = G.beach.stateAt(2)[3] == 7;
    if (round == 0) say("a clump of sand in your hands", has);
    G.lookAt({ c.x + dx * 1.25f, c.y + tall + 1.1f, c.z + dz * 1.25f }, { c.x, c.y + tall + 0.95f, c.z });
    run(90);
    if (round == 0) pic(L"10_held");
    in.left = false;
    const std::wstring w = L"1" + std::to_wstring(round + 1);
    run(12);
    pic(w + L"_a_falling");
    run(8);
    pic(w + L"_b_hits");
    run(12);
    pic(w + L"_c_bursts");
    run(60);
    pic(w + L"_d_after_1s");
    run(240);
    G.lookAt({ c.x + dx * (wide + 0.8f), c.y + tall + 0.35f, c.z + dz * (wide + 0.8f) }, { c.x, c.y + tall * 0.6f, c.z });
    run(30);
    pic(w + L"_e_after_5s");
    const auto v = total();
    snprintf(b, sizeof b, "  %.2f litres lie on the rock, %.4f litres missing\n", v.second,
             v0.first + v0.second - v.first - v.second);
    log += b;
    if (round == 0) say("sand stays on the rock", v.second > 0.3);
    say("nothing is lost", std::fabs(v0.first + v0.second - v.first - v.second) < 0.15);
  }
  // and on the ground beside it
  {
    const float gx = c.x + dx * (wide + 2.0f), gz = c.z + dz * (wide + 2.0f);
    G.lookAt({ gx + dx, c.y + 1.4f, gz + dz }, { gx, c.y - 0.2f, gz });
    run(30);
    in.left = true;
    run(60);
    G.pitch = 0.1f;
    run(60);
    in.left = false;
    run(14);
    pic(L"20_ground_a");
    run(14);
    pic(L"20_ground_b");
    run(25);
    G.pitch = -0.6f;
    run(10);
    pic(L"20_ground_c");
    run(200);
    pic(L"20_ground_d");
  }
  G.waves = 1;
  return log;
}
