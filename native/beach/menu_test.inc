// The Esc menu: every page, every quality level with its frame rate, the ways of making the picture, and the clouds from below,
// inside and above. Included by beachmap.cpp.
std::string testMenu(void (*pump)()) {
  using S = Settings;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\menu_" + n + L".png";
    run(1);
  };
  auto fps = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const double a = now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = (now() - a) * 1000 / 90;
    snprintf(b, sizeof b, "%-26s %6.2f ms, %3.0f fps, drawn at %u x %u\n", what, ms, 1000 / ms, ctx.low.width, ctx.low.height);
    log += b;
  };
  const planet::D3 start = G.home[1], sea = G.home[0], land = start - sea;
  const bool some = wcsstr(GetCommandLineW(), L"clouds");
  G.placeOn(start, land, 1.7);
  G.fly = true;
  run(200);
  auto passes = [&] {
    G.beach.profile = true;
    run(90);
    std::vector<std::pair<VkPipeline, double>> sum;
    for (size_t i = 0; i < G.beach.names.size(); i++) {
      auto it = std::find_if(sum.begin(), sum.end(), [&](auto& x) { return x.first == G.beach.names[i]; });
      if (it == sum.end()) sum.push_back({ G.beach.names[i], ctx.ms[i] });
      else it->second += ctx.ms[i];
    }
    auto& B = G.beach;
    const std::pair<VkPipeline, const char*> N[] = { { B.tiles, "tiles" },   { B.treeC, "trees" },       { B.init_, "init" },
                                                     { B.water, "water" },   { B.sand, "sand" },         { B.foam, "foam" },
                                                     { B.derive, "derive" }, { B.interact, "interact" }, { B.sky_, "sky" },
                                                     { B.body, "body" },     { B.splat, "splat" },       { B.splash, "splash" },
                                                     { B.part, "part" },     { B.sound, "sound" },       { B.page, "page" } };
    log += "  ms:";
    for (auto& x : sum) {
      const char* n = "other";
      for (auto& q : N)
        if (q.first == x.first) n = q.second;
      snprintf(b, sizeof b, " %s %.2f", n, x.second);
      log += b;
    }
    const size_t m = B.names.size();
    const char* D[] = { "draw bodies", "draw plants", "draw land and water", "draw sky", "draw particles" };
    for (int i = 0; i < 5; i++) {
      snprintf(b, sizeof b, " | %s %.2f", D[i], ctx.ms[m + i]);
      log += b;
    }
    log += "\n";
    G.beach.profile = false;
    run(5);
  };
  if (wcsstr(GetCommandLineW(), L"dlss")) {
    // each scale made by the engine's own way and by DLSS: frame rate, and how far from the same moment drawn at 200 %
    log += "DLSS: " + ctx.dlss.why + "\n";
    vk::Buffer hold = ctx.readback((VkDeviceSize)ctx.size.width * ctx.size.height * 4);
    const size_t n = (size_t)ctx.size.width * ctx.size.height * 4;
    auto still = [&](int k) {
      for (int i = 0; i < k; i++) {
        pump();
        G.control(0);
        G.frame(0);
      }
    };
    auto grab = [&] {
      G.film = &hold;
      G.frame(0);
      vkDeviceWaitIdle(ctx.dev);
      G.film = nullptr;
      std::vector<uint8_t> v(n);
      memcpy(v.data(), hold.map, n);
      return v;
    };
    auto off = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& w) {
      double d = 0;
      for (size_t i = 0; i < a.size(); i++)
        if ((i & 3) != 3) {
          const double q = double(a[i]) - w[i];
          d += q * q;
        }
      return 10 * std::log10(255.0 * 255 / std::max(1e-9, d / (a.size() * 0.75)));
    };
    if (wcsstr(GetCommandLineW(), L"things")) {
      // things that move by themselves: dust, spray and flying crates, each time on ground nobody has touched
      for (int t = 0; t < 3; t++)
        for (int u = 0; u < 4; u += 3) {
          const planet::D3 side = planet::unit(planet::cross(start, sea));
          set_.preset(3);
          set_.v[S::SCALE] = 0.67f;
          set_.v[S::UPSCALER] = (float)u;
          G.give();
          G.placeOn(planet::unit(start + side * ((t * 60 + u * 10) / planet::R)), t == 2 ? sea : land, 2);
          G.fly = true;
          G.pitch = t == 2 ? -0.2f : -0.25f;
          run(200);
          const std::wstring n = L"dlss_thing" + std::to_wstring(t) + (u ? L"_dlss_" : L"_own_");
          if (t == 1) {
            G.show(G.TOWER);
            run(150);
          }
          Vec3 q;
          if (G.looksAt(q)) G.boom(q, 1);
          else log += "nothing to look at FAILED\n";
          for (int i = 0; i < 3; i++) {
            run(i ? 12 : 8);
            G.shot = docs + L"\\" + n + std::to_wstring(i) + L".png";
            run(1);
          }
        }
      ctx.destroy(hold);
      set_ = keep;
      G.give();
      return log;
    }
    for (int at = 0; at < 2; at++) {
      set_.preset(3);
      G.give();
      G.placeOn(start, at ? land : planet::unit(planet::cross(start, sea)) + sea * 0.35, at ? 6 : 1.7);
      G.fly = true;
      G.pitch = -0.16f;
      run(300);
      const float yaw = G.yaw;
      const float sharp = set_.v[S::SHARP];
      set_.v[S::SHARP] = 0;
      set_.v[S::SCALE] = 2;
      set_.v[S::UPSCALER] = 0;
      G.give();
      still(80);
      const auto whole = grab();
      writePng(docs + L"\\dlss_" + std::to_wstring(at) + L"_whole.png", whole.data(), ctx.size.width, ctx.size.height);
      const float SC[] = { 1, 0.77f, 0.67f, 0.5f, 0.33f };
      std::vector<uint8_t> got[5][2];
      for (int k = 0; k < 5; k++)
        for (int u = 0; u < 4; u += 3) {
          set_.v[S::SCALE] = SC[k];
          set_.v[S::UPSCALER] = (float)u;
          G.give();
          still(80);
          got[k][u > 0] = grab();
          if (k == 2 && u) {
            ctx.flipJit = true;
            still(80);
            snprintf(b, sizeof b, "  shift the other way round: %.1f dB\n", off(grab(), whole));
            log += b;
            ctx.flipJit = false;
            still(80);
          }
        }
      set_.v[S::SHARP] = sharp;
      for (int k = 0; k < 5; k++)
        for (int u = 0; u < 4; u += 3) {
          set_.v[S::SCALE] = SC[k];
          set_.v[S::UPSCALER] = (float)u;
          G.give();
          run(60);
          snprintf(b, sizeof b, "%s %.0f%% %s", at ? "land " : "shore", SC[k] * 100, u ? "DLSS" : "own");
          fps(b);
          snprintf(b, sizeof b, "      %.1f dB, putting together %.2f ms\n", off(got[k][u > 0], whole), ctx.ms[4]);
          log += b;
          writePng(docs + L"\\dlss_" + std::to_wstring(at) + L"_" + std::to_wstring(k) + (u ? L"_dlss.png" : L"_own.png"),
                   got[k][u > 0].data(), ctx.size.width, ctx.size.height);
          if (k == 2) {
            for (int i = 0; i < 30; i++) {
              G.yaw += 0.02f;
              run(1);
            }
            G.shot = docs + L"\\dlss_" + std::to_wstring(at) + (u ? L"_turning_dlss.png" : L"_turning_own.png");
            G.yaw += 0.02f;
            run(1);
            G.yaw = yaw;
            run(30);
            {
              Vec3 q;
              if (G.looksAt(q)) G.boom(q, 1);
            };
            run(14);
            G.shot = docs + L"\\dlss_" + std::to_wstring(at) + (u ? L"_blast_dlss.png" : L"_blast_own.png");
            run(1);
            run(240);
          }
        }
    }
    log += "DLSS at the end: " + ctx.dlss.why + "\n";
    ctx.destroy(hold);
    set_ = keep;
    G.give();
    return log;
  }
  if (wcsstr(GetCommandLineW(), L"cost")) {
    set_.preset(3);
    G.give();
    run(60);
    for (int k = 0; k < 2; k++) {
      fps("High on the beach");
      passes();
    }
    G.placeOn(start, land, 60);
    G.fly = true;
    G.pitch = -0.15f;
    run(200);
    fps("High, 60 m up");
    passes();
    set_ = keep;
    G.give();
    return log;
  }
  if (!some) {
    in.hit[VK_ESCAPE] = true;
    run(1);
    log += menuOpen ? "Esc opens the menu ok\n" : "Esc opens the menu FAILED\n";
    for (menuPage = 0; menuPage < S::PAGES; menuPage++) {
      run(3);
      pic(L"page" + std::to_wstring(menuPage));
    }
    if (wcsstr(GetCommandLineW(), L" pages")) {  // these only, and one of the survival game
      G.setMenu(false);
      G.mode(true);
      run(60);
      menuPage = S::POWERPAGE;
      G.setMenu(true);
      run(5);
      pic(L"survival");
      G.setMenu(false);
      return log;
    }
    in.hit[VK_ESCAPE] = true;
    run(1);
    log += !menuOpen && !wantMenu ? "Esc closes it ok\n" : "Esc closes it FAILED\n";
    for (int l = 0; l < S::LEVELS; l++) {
      set_.preset(l);
      G.give();
      run(120);
      fps(S::LEVEL[l]);
      pic(L"level" + std::to_wstring(l));
      if (set_.level() != l) log += "level not recognised FAILED\n";
    }
    G.placeOn(start, land, 60);
    G.fly = true;
    G.pitch = -0.12f;
    for (int l = 0; l < S::LEVELS; l += 1) {
      set_.preset(l);
      G.give();
      run(200);
      fps((std::string(S::LEVEL[l]) + ", 60 m up").c_str());
      pic(L"up" + std::to_wstring(l));
    }
    set_.preset(3);
    for (int i = 0; i < S::COUNT; i++)
      if (S::D[i].page == S::DISTANCE) set_.v[i] = S::D[i].level[5];
    G.give();
    run(300);
    fps("ultra render distance");
    pic(L"far");
    set_.preset(3);
    G.placeOn(start, land, 1.7);
    G.fly = true;
    for (int u = 0; u < 4; u++) {
      set_.v[S::SCALE] = 0.5f;
      set_.v[S::UPSCALER] = (float)u;
      G.give();
      run(90);
      fps(S::UPNAME[u]);
      pic(L"scaler" + std::to_wstring(u));
    }
    set_.preset(3);
    set_.v[S::SCALE] = 2;
    G.give();
    run(90);
    fps("scale 200 %");
    pic(L"200");
    set_.preset(3);
    G.give();
    run(30);
  }
  G.give();
  G.sunAngle = 0.9f;

  const struct {
    const wchar_t* n;
    double alt;
    float pitch;
  } C[] = { { L"below", 300, 0.35f },  { L"low", 1100, 0.15f },   { L"in", 1800, 0.f },      { L"top", 2150, -0.05f },
            { L"over", 3000, -0.25f }, { L"high", 6500, -0.45f }, { L"space", 12000, -0.6f } };

  for (auto& c : C) {
    G.placeOn(start, sea, c.alt);
    G.fly = true;
    G.pitch = c.pitch;
    run(150);
    char n[32];
    snprintf(n, sizeof n, "clouds %ls, %.0f m", c.n, c.alt);
    fps(n);
    pic(std::wstring(L"cloud_") + c.n);
  }
  planet::D3 big = start;
  double most = -9;
  {
    const planet::D3 x = planet::unit(sea - start * planet::dot(sea, start)), z = planet::cross(x, start);
    for (int i = -40; i <= 40; i++)
      for (int j = -40; j <= 40; j++) {
        const planet::D3 q = planet::unit(start + x * (i * 250 / planet::R) + z * (j * 250 / planet::R));
        const double c = G.cloudCover(q + G.wind(), G.cover()) - 0.00004 * 250 * std::hypot(i, j);
        if (c > most) {
          most = c;
          big = q;
        }
      }
  }
  const planet::D3 side = planet::unit(planet::cross(big, sea));

  const struct {
    const wchar_t* n;
    double away, alt;
    float pitch;
  } P[] = { { L"near", 3500, 1900, 0.f },
            { L"near_over", 3200, 3000, -0.3f },
            { L"near_below", 2500, 900, 0.25f },
            { L"inside", 0, 1800, 0.f },
            { L"straight_down", 0, 3600, -1.3f } };

  for (auto& c : P) {
    const planet::D3 at = planet::unit(big + side * (c.away / planet::R));
    G.placeOn(at, c.away > 1 ? big - at : side, c.alt);
    G.fly = true;
    G.pitch = c.pitch;
    run(150);
    char n[48];
    snprintf(n, sizeof n, "cloud %ls", c.n);
    fps(n);
    pic(std::wstring(L"cloud_") + c.n);
  }
  {
    const planet::D3 at = planet::unit(big + side * (3000 / planet::R));
    G.placeOn(at, big - at, 1750);
  }
  G.fly = true;
  G.pitch = 0;
  for (int i = 0; i < 4; i++) {
    for (int k = 0; k < 60; k++) {
      const Vec3 d = G.fwd();
      G.eye.x += d.x * 8;
      G.eye.z += d.z * 8;
      run(1);
    }
    pic(L"cloud_fly" + std::to_wstring(i));
  }
  // take a cloud and move it
  {
    const planet::D3 at = planet::unit(big + side * (3500 / planet::R));
    G.placeOn(at, big - at, 60);
  }
  G.fly = true;
  G.pitch = 0.42f;
  run(60);
  G.setEdit(true);
  run(40);
  int got = 0;
  for (int k = 0; k < 60 && !got; k++) {
    ui.px = int(ctx.size.width * (0.25 + 0.5 * (k % 10) / 10));
    ui.py = int(ctx.size.height * (0.5 + 0.06 * (k / 10)));
    ui.mDown = ui.mPressed = true;
    run(1);
    if (G.cloudHeld >= 0) got = k + 1;
    else {
      ui.mDown = false;
      run(1);
    }
  }
  if (got) {
    pic(L"drag0");
    for (int k = 0; k < 40; k++) {
      ui.px += 6;
      ui.py += 3;
      run(1);
    }
    run(20);
    pic(L"drag1");
    const planet::D3 d = G.moved.back().to - G.moved.back().from;
    snprintf(b, sizeof b, "cloud moved %.0f m %s\n", std::sqrt(planet::dot(d, d)) * planet::R,
             std::sqrt(planet::dot(d, d)) * planet::R > 100 ? "ok" : "FAILED");
    log += b;
  } else {
    planet::D3 q;
    const bool in_ = G.cloudAt(q);
    snprintf(b, sizeof b, "no cloud taken FAILED: aim %.2f %.2f %.2f, place %d, hit %.1f, panel %d, reaches %d, cover %.2f\n",
             G.aim[0], G.aim[1], G.aim[2], G.place, G.beach.stateAt(0)[3], (int)ui.wantsMouse, (int)in_,
             in_ ? G.cloudCover(q, G.cover()) : 0.);
    log += b;
  }
  ui.mDown = false;
  run(2);
  G.setEdit(false);
  G.moved.clear();
  set_ = keep;
  G.give();
  return log;
}

std::string testPeaks(void (*pump)()) {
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
    G.shot = docs + L"\\peaks_" + n + L".png";
    run(1);
  };
  auto fps = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const double a = now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = (now() - a) * 1000 / 90;
    snprintf(b, sizeof b, "%-26s %6.2f ms, %3.0f fps\n", what, ms, 1000 / ms);
    log += b;
  };
  const planet::D3 start = G.home[1], sea = G.home[0], x = planet::unit(sea - start * planet::dot(sea, start)),
                   z = planet::cross(x, start);
  auto at = [&](planet::D3 o, double i, double j) { return planet::unit(o + x * (i / planet::R) + z * (j / planet::R)); };
  G.sunAngle = 0.75f;
  planet::D3 top = start;
  double most = -1e9;
  for (int i = -60; i <= 60; i++)
    for (int j = -60; j <= 60; j++) {
      const planet::D3 q = at(start, i * 100, j * 100);
      const double h = planet::height(q, true) - 0.04 * 100 * std::hypot(i, j);
      if (h > most) {
        most = h;
        top = q;
      }
    }
  for (double s = 40; s > 1; s *= 0.6)
    for (int k = 0; k < 8; k++) {
      const planet::D3 q = at(top, s * std::cos(k * 0.785), s * std::sin(k * 0.785));
      if (planet::height(q, true) > planet::height(top, true)) top = q;
    }
  {
    const planet::D3 d = top - start;
    snprintf(b, sizeof b, "the nearest high peak: %.0f m, %.1f km from the landing beach\n", planet::height(top),
             std::sqrt(planet::dot(d, d)) * planet::R / 1000);
    log += b;
  }
  const planet::D3 to = top - start;
  // the two formulas for the ground have to agree
  auto agree = [&](const char* what) {
    run(120);
    const float* f = G.beach.stateAt(1);
    const double cpu = planet::height(G.under()) - G.W.datum;
    snprintf(b, sizeof b, "%s: ground %.3f m by the processor, %.3f m by the card %s\n", what, cpu, f[3],
             std::fabs(cpu - f[3]) < 0.06 ? "ok" : "FAILED");
    log += b;
  };
  G.placeOn(start, to, 1.7);
  G.fly = true;
  G.pitch = 0.06f;
  run(200);
  fps("from the landing beach");
  pic(L"0_beach");
  G.placeOn(start, to, 60);
  G.pitch = 0.02f;
  run(150);
  fps("60 m over the beach");
  pic(L"1_over");
  const planet::D3 half = planet::unit(start + to * 0.55);
  G.placeOn(half, to, 1.7);
  run(200);
  G.pitch = 0.18f;
  agree("half way");
  fps("half way there");
  pic(L"2_half");
  for (double k : { 0.75, 0.86, 0.94 }) {
    const planet::D3 q = planet::unit(start + to * k);
    G.placeOn(q, to, 1.7);
    G.pitch = 0.2f;
    run(200);
    agree("on the slope");
    fps("on the slope");
    pic(L"3_slope" + std::to_wstring(int(k * 100)));
  }
  G.placeOn(top, start - top, 1.7);
  G.fly = false;
  G.pitch = -0.12f;
  run(200);
  agree("on the top");
  fps("on the top");
  {
    const auto B = ctx.read(G.beach.B[G.beach.b]), S = ctx.read(G.beach.DS);
    const int32_t* w = G.beach.pg.win;
    for (int i : { 93, 94, 95, 96 }) {
      const float* r = &B[i * 20];
      const int cx = (int)std::floor(r[0] / 0.05f), cz = (int)std::floor(r[2] / 0.05f);
      const size_t at_ = (size_t)((cx % 768 + 768) % 768) + 768 * (size_t)((cz % 768 + 768) % 768);
      double cpu = planet::height(G.W.chart.dir(r[0], r[2])) - G.W.datum;
      snprintf(b, sizeof b,
               "body %d at %.2f %.2f %.2f, window %d %d, ground %.3f on the card, %.3f by the formula, speed %.3f %.3f %.3f\n", i,
               r[0], r[1], r[2], w[0], w[1], S[at_ * 4], cpu, r[8], r[9], r[10]);
      log += b;
    }
    snprintf(b, sizeof b, "eye %.3f, datum %.1f\n", G.eye.y, G.W.datum);
    log += b;
  }
  for (const planet::D3& q : { top, start }) { (void)q; }
  pic(L"4_top");
  G.yaw += 3.14159f;
  run(60);
  pic(L"5_top_back");
  G.pitch = -0.9f;
  run(30);
  G.brush = 0.3f;
  in.left = true;
  run(90);
  in.left = false;
  run(40);
  pic(L"6_dug");
  G.placeOn(top, start - top, 1.7);
  G.fly = true;
  G.pitch = -0.1f;
  run(200);
  pic(L"7_after");
  G.placeOn(planet::unit(start + to * 0.5), to, 900);
  G.pitch = -0.15f;
  run(200);
  fps("from the air");
  pic(L"8_air");
  G.placeOn(at(start, 3000, 0), start - sea, 2600);
  G.pitch = -0.2f;
  run(200);
  fps("from 2600 m");
  pic(L"9_high");
  return log;
}

// The physics showcase and the tools for the mouse: blasts, towers, rain, the giant wave, pulling the ground, drawing out a ball
// of water.
std::string testForce(void (*pump)()) {
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  G.give();
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\force_" + n + L".png";
    run(1);
  };
  auto say = [&](const char* what, bool ok) {
    log += what;
    log += ok ? " ok\n" : " FAILED\n";
  };
  auto fps = [&](const char* what, int n = 60) {
    vkDeviceWaitIdle(ctx.dev);
    const double a = now();
    run(n);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = (now() - a) * 1000 / n;
    snprintf(b, sizeof b, "  %-24s %6.2f ms, %3.0f fps, simulation %.2f ms\n", what, ms, 1000 / ms, ctx.ms[1]);
    log += b;
  };
  const planet::D3 start = G.home[1], sea = G.home[0], land = start - sea, side = planet::cross(start, sea);
  auto off = [&](planet::D3 o, double m) {
    const planet::D3 u = planet::unit(land);
    return planet::unit(o + u * (m / planet::R));
  };
  auto litres = [&] {
    std::vector<float> S = ctx.read(G.beach.S[G.beach.s]);
    double v = 0;
    for (size_t i = 0; i < S.size(); i += 4) v += S[i];
    return v * 2.5;
  };

  struct Th {
    int type;
    float x, y, z, v;
  };

  auto things = [&] {
    std::vector<Th> o;
    const auto B = ctx.read(G.beach.B[G.beach.b]);
    for (int i = 98; i < 224; i++) {
      const float* r = &B[i * 20];
      if (r[3] > 0.5f) o.push_back({ (int)r[3], r[0], r[1], r[2], std::sqrt(r[8] * r[8] + r[9] * r[9] + r[10] * r[10]) });
    }
    return o;
  };
  planet::D3 dry = start;
  {
    double best = 1e9;
    for (int i = 0; i < 4000; i++) {
      const planet::D3 q = planet::unit(start + planet::unit(land) * ((15 + (i % 60) * 3) / planet::R) +
                                        planet::unit(side) * ((i / 60 - 33) * 5 / planet::R));
      const double h = planet::height(q, true);
      double g = 0;
      for (int k = 0; k < 8; k++) {
        const double a = k * 0.785;
        g = std::max(g, std::fabs(planet::height(planet::unit(q + planet::unit(land) * (5 * std::cos(a) / planet::R) +
                                                              planet::unit(side) * (5 * std::sin(a) / planet::R)),
                                                 true) -
                                  h));
      }
      const double s = g + (h < 1.5 ? 10 : 0) + h * 0.02;
      if (s < best) {
        best = s;
        dry = q;
      }
    }
    snprintf(b, sizeof b, "  level place: %.2f m of slope over 5 m, %.1f m up\n", best, planet::height(dry));
    log += b;
  }
  G.waves = 0;
  const planet::D3 spot = dry;
  auto stand = [&](double back, float pitch) {
    G.placeOn(off(spot, -back), land, 1.7);
    G.fly = true;
    G.pitch = pitch;
    G.eye.y += 0.4f;
    run(90);
  };
  // a blast in dry sand
  stand(7, -0.22f);
  {
    Vec3 p;
    say("the crosshair finds the ground", G.looksAt(p));
    const double v0 = litres();
    in.hit['H'] = true;
    run(1);
    in.hit['H'] = false;
    run(6);
    pic(L"blast_1");
    run(12);
    pic(L"blast_2");
    run(20);
    pic(L"blast_3");
    fps("just after a blast");
    run(400);
    const double v1 = litres();
    pic(L"blast_4");
    snprintf(b, sizeof b, "  %.2f litres of sand missing after the blast\n", v0 - v1);
    log += b;
    say("a blast loses no sand", std::fabs(v0 - v1) < 2);
  }
  // a tower, and a blast under it
  stand(9, -0.04f);
  {
    G.show(Game::TOWER);
    run(90);
    run(240);
    auto t = things();
    float y0 = 1e9f, y1 = -1e9f, v = 0;
    for (auto& q : t) {
      y0 = std::min(y0, q.y);
      y1 = std::max(y1, q.y);
      v = std::max(v, q.v);
    }
    snprintf(b, sizeof b, "  %zu crates, %.2f m from the lowest to the highest, fastest %.2f m/s\n", t.size(), y1 - y0, v);
    log += b;
    pic(L"tower");
    say("a tower of 40 crates stands", t.size() == 40 && y1 - y0 > 3.2f);
    fps("looking at the tower");
    Vec3 p = { t[0].x, y0 - 0.2f, t[0].z };
    G.boom(p, 1.5f);
    run(14);
    pic(L"tower_blast");
    run(20);
    pic(L"tower_blast_2");
    fps("the tower in the air");
    run(200);
    pic(L"tower_down");
    t = things();
    float far_ = 0;
    for (auto& q : t) far_ = std::max(far_, std::hypot(q.x - p.x, q.z - p.z));
    snprintf(b, sizeof b, "  %zu crates, the furthest lies %.1f m away\n", t.size(), far_);
    log += b;
    say("a blast throws it about", far_ > 4);
  }
  G.show(Game::CLEARALL);
  run(30);
  say("everything cleared away", things().empty());
  {
    const planet::D3 q = planet::unit(spot + planet::unit(side) * (16 / planet::R));
    G.placeOn(off(q, -9), land, 1.7);
    G.fly = true;
    G.pitch = -0.02f;
    G.eye.y += 0.4f;
    run(90);
  }
  {
    G.show(Game::WALL);
    run(260);
    pic(L"wall");
    auto t = things();
    float y0 = 1e9f, y1 = -1e9f;
    for (auto& q : t) {
      y0 = std::min(y0, q.y);
      y1 = std::max(y1, q.y);
    }
    snprintf(b, sizeof b, "  wall: %zu crates, %.2f m high\n", t.size(), y1 - y0);
    log += b;
    say("the wall stands", t.size() > 45 && y1 - y0 > 2.0f);
    G.show(Game::ROCKRAIN);
    run(150);
    pic(L"rocks_1");
    fps("rain of rocks", 90);
    run(200);
    pic(L"rocks_2");
    snprintf(b, sizeof b, "  %zu things\n", things().size());
    log += b;
  }
  G.show(Game::CLEARALL);
  run(30);
  stand(9, -0.05f);
  G.show(Game::BALLRAIN);
  run(170);
  pic(L"balls_1");
  fps("rain of balls", 90);
  run(150);
  pic(L"balls_2");
  G.show(Game::CLEARALL);
  run(30);
  stand(9, -0.12f);
  G.show(Game::BLASTS);
  run(75);
  pic(L"row_1");
  run(50);
  pic(L"row_2");
  run(200);
  pic(L"row_3");
  // pulling the ground about
  {
    stand(6, -0.15f);
    G.setEdit(true);
    G.place = Game::PULL;
    G.brush = 0.6f;
    ui.px = ctx.size.width / 2;
    ui.py = ctx.size.height * 6 / 10;
    run(5);
    const float* hit = G.beach.stateAt(0);
    const float h0 = hit[1];
    ui.mDown = ui.mPressed = true;
    run(2);
    const bool took = G.pulling;
    for (int i = 0; i < 60; i++) {
      ui.py -= 4;
      run(1);
    }
    run(20);
    const float up = G.beach.stateAt(0)[1] - h0;
    pic(L"pull_up");
    for (int i = 0; i < 60; i++) {
      ui.px += 5;
      run(1);
    }
    run(20);
    pic(L"pull_side");
    for (int i = 0; i < 70; i++) {
      ui.py += 6;
      run(1);
    }
    run(20);
    pic(L"pull_down");
    ui.mDown = false;
    run(60);
    snprintf(b, sizeof b, "  pulled up %.2f m\n", up);
    log += b;
    say("the ground follows the mouse", took && up > 0.5f);
    G.place = 0;
    G.setEdit(false);
  }
  // the sea: a blast in it, a ball of it, the giant wave
  planet::D3 shore = start;
  for (double d = 0; d < 80 && planet::height(shore) > -0.75; d += 0.25) shore = off(start, -d);
  G.placeOn(off(shore, 1), sea, 1.7);
  G.fly = true;
  run(60);
  {
    G.brush = 0.35f;
    const float wy = (float)-G.W.datum, wx = G.eye.x + 1.6f * std::sin(G.yaw), wz = G.eye.z + 1.6f * std::cos(G.yaw);
    G.lookAt({ G.eye.x, wy + 1.3f, G.eye.z }, { wx, wy, wz });
    run(120);
    in.left = true;
    run(50);
    G.pitch = 0.02f;
    run(40);
    say("a ball of the sea", G.beach.stateAt(2)[3] == 7);
    pic(L"orb_0");
    in.hit[VK_MENU] = true;
    run(1);
    in.left = false;
    say("Alt frees the mouse", in.loose);
    auto toPix = [&](Vec3 e) {
      const float t = G.tan_(), a = (float)ctx.size.width / ctx.size.height;
      ui.px = int((e.x / (t * a * e.z) + 1) * 0.5f * ctx.size.width);
      ui.py = int((1 - e.y / (t * e.z)) * 0.5f * ctx.size.height);
    };
    Vec3 c{ G.orbBase * 0.5f, -0.16f, G.endA.z };
    toPix(c);
    ui.mDown = ui.mPressed = true;
    run(2);
    for (int i = 0; i < 40; i++) {
      ui.px += 8;
      ui.py -= 3;
      run(1);
      if (i == 12) pic(L"orb_1");
    }
    pic(L"orb_2");
    run(60);
    ui.mDown = false;
    run(40);
    pic(L"orb_3");
    Vec3 d{ G.endB.x - G.endA.x, G.endB.y - G.endA.y, G.endB.z - G.endA.z };
    const float l1 = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    toPix(G.endA);
    ui.mDown = ui.mPressed = true;
    run(2);
    for (int i = 0; i < 50; i++) {
      ui.px -= 9;
      ui.py += 1;
      run(1);
    }
    run(30);
    ui.mDown = false;
    pic(L"orb_4");
    d = { G.endB.x - G.endA.x, G.endB.y - G.endA.y, G.endB.z - G.endA.z };
    const float l2 = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    const auto B = ctx.read(G.beach.B[G.beach.b]);
    const float* r = &B[(int(G.beach.stateAt(2)[0]) - 1) * 20];
    snprintf(b, sizeof b, "  %.2f litres, %.2f m long, then %.2f m; the body is %.2f m by %.3f m, %.2f litres\n",
             G.beach.stateAt(12)[0], l1, l2, 2 * r[17], 2 * r[16], 4189 * r[16] * r[17] * r[18]);
    log += b;
    say("the ball is drawn out and keeps its water",
        l2 > l1 && std::fabs(4189 * r[16] * r[17] * r[18] - G.beach.stateAt(12)[0]) < 0.05f * G.beach.stateAt(12)[0]);
    in.hit[VK_MENU] = true;
    run(30);
    say("Alt again, and you still hold it", !in.loose && G.beach.stateAt(2)[3] == 7);
    in.left = true;
    run(3);
    in.left = false;
    run(12);
    pic(L"orb_5");
    run(60);
    say("a click drops it", G.beach.stateAt(2)[0] < 0.5f);
  }
  {
    G.placeOn(off(shore, 6), sea, 1.7);
    G.fly = true;
    G.pitch = -0.15f;
    run(90);
    in.hit['H'] = true;
    run(1);
    run(8);
    pic(L"sea_1");
    run(14);
    pic(L"sea_2");
    run(60);
    pic(L"sea_3");
  }
  G.waves = 1;
  G.placeOn(off(shore, 14), sea + side * 0.5, 1.7);
  G.fly = true;
  G.pitch = -0.02f;
  run(200);
  G.show(Game::TIDE);
  bool sound = true;
  for (int i = 0; i < 12; i++) {
    run(80);
    pic(L"tide_" + std::to_wstring(i));
  }
  {
    const auto U = ctx.read(G.beach.U[G.beach.u]);
    for (size_t i = 0; i < U.size(); i += 4) sound = sound && std::isfinite(U[i]) && U[i] < 8;
  }
  say("the sea survives the giant wave", sound);
  set_ = keep;
  G.give();
  return log;
}
