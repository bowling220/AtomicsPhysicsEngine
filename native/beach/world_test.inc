// --beach-shot terrain worlds [rime ember walk fly speed]: the two voxel worlds from the ground, from the air and from space, the
// ground under your feet against the formula, digging, and the way there and back. Writes docs\world_*.png. Included by
// beachmap.cpp.
std::string testWorlds(void (*pump)()) {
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
  const wchar_t* line = wcsstr(GetCommandLineW(), L" terrain worlds") + 15;
  auto want = [&](const wchar_t* n) { return wcsstr(line, n) != nullptr; };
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
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\world_" + n + L".png";
    run(1);
  };
  auto speed = [&](const char* n) {
    vkDeviceWaitIdle(ctx.dev);
    const auto t0 = std::chrono::steady_clock::now();
    run(60);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 60;
    note("  %-28s %5.1f ms a frame, %.0f fps | gpu before %.1f steps %.1f after %.1f draw %.1f picture %.1f\n", n, ms, 1000 / ms,
         ctx.ms[0], ctx.ms[1], ctx.ms[2], ctx.ms[3], ctx.ms[4]);
  };
  auto up = [&](double metres, float tilt, float turn) {
    G.fly = true;
    G.eye.y = float(std::max(planet::height(G.under()), 0.0) + metres - G.W.datum);
    G.vel = {};
    G.pitch = tilt;
    G.yaw += turn;
    run(12);
  };
  run(10);
  for (int w : { 2, 3 }) {
    const std::wstring name = w == 2 ? L"rime" : L"ember";
    if (!want(name.c_str())) continue;
    const char* n = planet::NAME[w];
    note("%s\n", n);
    G.travel(w);
    run(50);
    say("you stand there", planet::body == w && G.beach.live());
    const float *st = G.beach.stateAt(1), yaw0 = G.yaw;
    note("  ground %.2f m, formula %.2f m, eye %.2f m\n", st[0] + G.W.datum, planet::height(G.under()), G.eye.y + G.W.datum);
    say("the ground under your feet is where the formula says", std::fabs(st[0] + G.W.datum - planet::height(G.under())) < 0.3);
    {  // the columns the card keeps against the formula here
      const auto kept = ctx.read(G.beach.INST);
      const uint32_t* q = (const uint32_t*)kept.data();
      const auto& g = G.beach.pg;
      int looked = 0, wrong = 0;
      for (int l = 0; l < 24; l++) {
        const int32_t* o = g.voxNow[l];
        if (o[0] < 0) continue;
        const int k = l & 7, face = g.voxI[l >> 3][2], first = wrong;
        double said = 0, is = 0;
        for (int i = 0; i < 400; i++) {
          const int x = o[0] + rand() % 512, z = o[1] + rand() % 512, mid = (1 << k) >> 1;
          const auto v = planet::vox::voxColumn(w, face, (x << k) + mid, (z << k) + mid, k);
          const uint32_t e = q[2 * ((l * 512 + (z & 511)) * 512 + (x & 511))];
          looked++;
          if (std::fabs((e & 65535) / 8.0 - v.h) > 0.6 || (e >> 16 & 15) != (uint32_t)v.mat) {
            wrong++;
            said = (e & 65535) / 8.0;
            is = v.h;
          }
        }
        int low = 0;
        for (int i = 0; i < 200; i++) {  // the highest of each 8 x 8
          const int x = rand() % 64, z = rand() % 64;
          uint32_t top = 0, ground = 0, hang = 65535;
          for (int u = 0; u < 64; u++) {
            const uint32_t* e = q + 2 * ((l * 512 + z * 8 + u / 8) * 512 + x * 8 + u % 8);
            ground = std::max(ground, e[0] & 65535);
            top = std::max(top, std::max(e[0] & 65535, (e[1] >> 16) * 2));
            if (e[1] >> 16) hang = std::min(hang, (e[1] & 65535) * 2);
          }
          const uint32_t* e = q + 2 * (24 * 512 * 512 + l * 4096 + z * 64 + x);
          low += e[0] != top || e[1] != (ground | hang << 16);
        }
        if (low) note("  level %d of face %d: %d of 200 blocks have the wrong top\n", k, face, low);
        wrong += low;
        if (wrong > first + 8) note("  level %d of face %d: %d of 400 differ, as %.1f and %.1f m\n", k, face, wrong - first, said, is);
      }
      say("the card's columns are the formula's", looked > 0 && wrong < looked / 50);
      const auto c = planet::Column::of(G.under());
      for (int q2 = 0; q2 < 2; q2++) {
        const float *N = g.voxN[c.face * 2 + q2], *T = g.voxT[c.face * 2 + q2];
        note("  walls %d: N %.4f %.4f %.4f %.3f, T %.4f %.4f %.4f %.1f, first %d, you at %.2f\n", q2, N[0], N[1], N[2], N[3], T[0], T[1],
             T[2], T[3], g.voxI[c.face][q2], g.voxI[c.face][q2] + std::atan(N[3] / T[3]) / 2.39684498e-5);
      }
      note("  you: face %d column %d %d; the squares: %d %d of face %d, %d %d of face %d, %d %d of face %d\n", c.face, c.i, c.j, g.voxNow[0][0],
           g.voxNow[0][1], g.voxI[0][2], g.voxNow[8][0], g.voxNow[8][1], g.voxI[1][2], g.voxNow[16][0], g.voxNow[16][1], g.voxI[2][2]);
    }
    pic(name + L"_1_ground");
    speed("on the ground");
    G.yaw = yaw0 + 2.1f;
    run(12);
    pic(name + L"_2_ground");
    G.yaw = yaw0 + 4.2f;
    run(12);
    pic(name + L"_3_ground");
    G.yaw = yaw0;
    if (want(L"walk")) {
      G.pitch = -0.7f;
      run(8);
      in.right = true;
      run(70);
      in.right = false;
      run(20);
      pic(name + L"_4_dug");
      G.pitch = -0.02f;
      double worst = 0;
      int bad = 0;
      in.key['W'] = in.key[VK_SHIFT] = true;
      for (int i = 0; i < 240; i++) {
        if (i % 60 == 0) G.yaw += 0.9f;
        run(1);
        const double e = std::fabs(G.eye.y + G.W.datum - 1.6 - planet::height(G.under()));
        worst = std::max(worst, e);
        bad += e > 1.2;
      }
      in.key['W'] = in.key[VK_SHIFT] = false;
      note("  walked: worst %.2f m off the ground, %d frames of 240 over 1.2 m\n", worst, bad);
      say("walking keeps to the ground", bad < 25);
      say("no number is broken", std::isfinite(G.eye.x + G.eye.y + G.eye.z));
    }
    if (want(L"fly")) {
      up(25, -0.18f, 0);
      pic(name + L"_5_25m");
      up(160, -0.25f, 0.7f);
      pic(name + L"_6_160m");
      speed("160 m up");
      up(900, -0.45f, 0.7f);
      pic(name + L"_7_900m");
      up(4000, -0.7f, 0);
      pic(name + L"_8_4km");
      up(9000, -0.8f, 0);
      pic(name + L"_9_9km");
      up(60000, -1.2f, 0);
      run(20);
      pic(name + L"_a_60km");
      speed("60 km up");
      G.travel(w);
      G.sunAngle = 3.6f;
      run(50);
      G.pitch = 0.25f;
      run(10);
      pic(name + L"_b_night");
    }
  }
  if (want(L"space")) {
    // from the planet to Rime through space, straight
    G.travel(0);
    run(10);
    G.sunAngle = 0.9f;
    up(60000, 0.5f, 0);
    auto face = [&](int to) {
      const D3 d = planet::unit(G.wayTo(to));
      Game::Frame3 q = G.frame3();
      q.F = d;
      q.R = planet::unit(planet::cross(d, planet::D3{ 0.3, 0.8, 0.52 }));
      q.U = planet::cross(q.R, q.F);
      G.settle(G.standAt(), q);
    };
    for (int to : { 2, 0, 3 }) {
      in.key['W'] = in.key[VK_SHIFT] = true;
      int n = 0;
      bool shot = false;
      while (planet::body != to && n++ < 6000) {
        // round the body you leave, if it stands in the way
        face(to);
        const D3 p = G.standAt();
        const D3 d = planet::unit(G.wayTo(to));
        if (const double t = -planet::dot(p, d); t > 0) {
          const D3 c = p + d * t;
          if (std::sqrt(planet::dot(c, c)) < planet::R * 1.3) {
            Game::Frame3 q = G.frame3();
            q.F = planet::unit(p);
            q.R = planet::unit(planet::cross(q.F, planet::D3{ 0.3, 0.8, 0.52 }));
            q.U = planet::cross(q.R, q.F);
            G.settle(p, q);
          }
        }
        run(1);
        const D3 l = G.wayTo(to);
        if (!shot && std::sqrt(planet::dot(l, l)) < 600000) {
          shot = true;
          pic(L"space_to_" + std::to_wstring(to));
        }
      }
      note("  to %s: %d frames, body now %s\n", planet::NAME[to], n, planet::NAME[planet::body]);
      say("you get there by flying", planet::body == to);
      in.key['W'] = in.key[VK_SHIFT] = false;
      run(2);
      pic(L"space_at_" + std::to_wstring(to));
    }
  }
  G.travel(0);
  run(40);
  say("back on the beach", planet::body == 0 && G.beach.live());
  pic(L"home");
  set_ = keep;
  G.give();
  return log;
}
