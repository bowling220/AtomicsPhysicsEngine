// --beach-shot speed: the frame rate as a player gets it. Each frame is given the real time since the last one, so above 120 fps
// not every frame has a simulation step, as in the game. Writes docs\speed.txt. Included by beachmap.cpp.
std::string testSpeed(void (*pump)()) {
  using S = Settings;
  std::string log;
  char b[700];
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
  auto live = [&](const std::string& what, int n = 400) {
    vkDeviceWaitIdle(ctx.dev);
    double last = now();
    const double a = last, w0 = ctx.waited;
    double worst = 0;
    for (int i = 0; i < n; i++) {
      pump();
      const double t = now(), dt = std::min(t - last, 0.05);
      if (i > 10) worst = std::max(worst, t - last);
      last = t;
      G.control((float)dt);
      G.frame(dt);
    }
    const double wait = (ctx.waited - w0) * 1000 / n;
    vkDeviceWaitIdle(ctx.dev);
    const double ms = (now() - a) * 1000 / n;
    snprintf(b, sizeof b,
             "%-28s %6.2f ms, %4.0f fps (worst %5.1f ms), cpu %5.2f ms, %s, drawn at %u x %u of %u x %u | gpu ms: before %.2f "
             "steps %.2f after %.2f draw %.2f picture %.2f\n",
             what.c_str(), ms, 1000 / ms, worst * 1000, ms - wait, ctx.lastAsync ? "two queues" : "one queue", ctx.low.width,
             ctx.low.height, ctx.size.width, ctx.size.height, ctx.ms[0], ctx.ms[1], ctx.ms[2], ctx.ms[3], ctx.ms[4]);
    log += b;
  };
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
    const std::pair<VkPipeline, const char*> N[] = {
      { B.tiles, "tiles" }, { B.treeC, "trees" }, { B.lit, "land light" }, { B.init_, "init" },        { B.water, "water" },
      { B.sand, "sand" },   { B.foam, "foam" },   { B.derive, "derive" },  { B.interact, "interact" }, { B.sky_, "sky" },
      { B.body, "body" },   { B.splat, "splat" }, { B.splash, "splash" },  { B.part, "part" },         { B.sound, "sound" },
      { B.page, "page" },   { B.power, "power" }, { B.cover, "cover" },    { B.rings, "rings" }
    };
    log += "    ms (2 steps a frame):";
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
  snprintf(b, sizeof b, "simulation queue: %s (family %u, drawing on family %u)\n", ctx.canAsync ? "its own" : "shared",
           ctx.simFamily, ctx.family);
  log += b;
  const planet::D3 start = G.home[1], sea = G.home[0], land = start - sea;
  G.placeOn(start, land, 1.7);
  G.fly = true;
  G.pitch = -0.12f;
  run(200);
  // only what the light costs, about a minute
  const bool hidden = wcsstr(GetCommandLineW(), L" hidden") != nullptr;  // only what the test for trees behind hills saves
  if (!hidden) {
    for (int l : { 0, 1, 3, 4 }) {
      if (l != 3 && wcsstr(GetCommandLineW(), L" two")) continue;
      set_.preset(l);
      set_.v[S::WEATHER] = 1;
      G.give();
      run(120);
      live(std::string(S::LEVEL[l]) + ", on the beach");
      if (l == 3) passes();
    }
    set_.preset(3);
    set_.v[S::WEATHER] = 1;
    G.give();
    G.placeOn(start, sea, 1.7);
    G.fly = true;
    G.pitch = -0.12f;
    run(200);
    live("High, facing the sea");
    passes();
    if (wcsstr(GetCommandLineW(), L" short") ||
        wcsstr(GetCommandLineW(), L" two")) {  // the levels and two views, about a minute: for before and after a change
      set_ = keep;
      G.give();
      return log;
    }
    for (int u = 0; u < 4; u++) {
      set_.preset(3);
      set_.v[S::WEATHER] = 1;
      set_.v[S::SCALE] = 0.5f;
      set_.v[S::UPSCALER] = (float)u;
      G.give();
      G.placeOn(start, land, 1.7);
      G.fly = true;
      G.pitch = -0.12f;
      run(120);
      live(std::string("50 %, ") + S::UPNAME[u]);
    }
    for (int m : { 120, 480 }) {
      set_.preset(3);
      set_.v[S::WEATHER] = 1;
      set_.v[S::MESH] = (float)m;
      G.give();
      G.placeOn(start, land, 1.7);
      G.fly = true;
      G.pitch = -0.12f;
      run(120);
      live("High, land mesh " + std::to_string(m));
    }
  }
  // each change against the way before it, in turns at the same place, so that whatever else the card is doing falls on both
  // alike
  auto timed = [&](int n) {
    vkDeviceWaitIdle(ctx.dev);
    double last = now();
    const double a = last;
    for (int i = 0; i < n; i++) {
      pump();
      const double t = now(), dt = std::min(t - last, 0.05);
      last = t;
      G.control((float)dt);
      G.frame(dt);
    }
    vkDeviceWaitIdle(ctx.dev);
    return (now() - a) * 1000 / n;
  };
  auto median = [](std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
  };
  auto ab = [&](const char* what, int bits) {
    std::vector<double> was, now_;
    for (int r = 0; r < (hidden ? 3 : 5); r++)
      for (int k = 0; k < 2; k++) {
        G.beach.old = k ? 0 : bits;
        run(20);
        (k ? now_ : was).push_back(timed(hidden ? 60 : 150));
      }
    G.beach.old = 0;
    const double a = median(was), b2 = median(now_);
    snprintf(b, sizeof b, "    %-22s before %6.2f ms (%4.0f fps), now %6.2f ms (%4.0f fps): %+.0f %%\n", what, a, 1000 / a, b2,
             1000 / b2, (a / b2 - 1) * 100);
    log += b;
  };
  if (hidden) {
    set_.preset(3);
    set_.v[S::WEATHER] = 1;
    G.give();
    planet::D3 cx, cz;
    planet::Chart::of(start).axes(start, cx, cz);
    int n = 0;
    for (int r = 4; r <= 400 && n < 2; r += 4)
      for (int i = 0; i < 16 && n < 2; i++) {
        const double a = 2 * planet::PI * i / 16, l = r * 150.0 / planet::R;
        const planet::D3 p = planet::unit(start + cx * (std::cos(a) * l) + cz * (std::sin(a) * l));
        const double y = planet::height(p, true);
        if (y < 8 || y > 160 || planet::Wood::density(p, y) < 0.12 || planet::grade(p) < 0.12 + 0.05 * n ||
            planet::dot(G.W.sun0, p) < 0.3 || planet::clime(p).jungle > 0.2)
          continue;
        // uphill, the way hills hide most
        const planet::D3 q = planet::unit(p + cx * (30 / planet::R)), w = planet::unit(p + cz * (30 / planet::R));
        const planet::D3 up = planet::unit(cx * (planet::height(q, true) - y) + cz * (planet::height(w, true) - y));
        G.placeOn(p, up, 1.7);
        G.fly = true;
        G.pitch = 0;
        run(200);
        auto trees = [&] {
          const auto d = ctx.read(G.beach.TDR);
          int sum = 0;
          for (int k = 24 * 3; k < 40 * 3; k++) sum += (int)((const uint32_t*)d.data())[5 * k + 1];
          return sum;
        };
        G.beach.old = 64;
        run(4);
        const int all = trees();
        G.shot = docs + L"\\hidden_" + std::to_wstring(n) + L"a.png";
        run(1);
        G.beach.old = 0;
        run(4);
        const int left = trees();
        G.shot = docs + L"\\hidden_" + std::to_wstring(n) + L"b.png";
        run(1);
        snprintf(b, sizeof b, "Wooded slope %d: %d plants in view, %d of them not behind a hill\n", n, all, left);
        log += b;
        ab("trees behind hills", 64);
        n++;
        r += 40;
      }
    set_ = keep;
    G.give();
    return log;
  }
  // the mountains: the nearest place round the start more than 250 m up, looked at from 1.4 km off and 600 m over it
  planet::D3 peak = start;
  {
    bool found = false;
    planet::D3 cx, cz;
    planet::Chart::of(start).axes(start, cx, cz);
    for (int r = 1; r <= 160 && !found; r++)
      for (int i = 0; i < 8 * r; i++) {
        const double a = 2 * planet::PI * i / (8 * r);
        const planet::D3 p =
            planet::unit(start + cx * (std::cos(a) * r * 250.0 / planet::R) + cz * (std::sin(a) * r * 250.0 / planet::R));
        if (planet::height(p, true) > 250) {
          peak = p;
          found = true;
          break;
        }
      }
  }
  const planet::D3 toPeak = planet::unit(peak - start), over = planet::unit(peak - toPeak * (1400 / planet::R));

  struct Scene {
    const char* n;
    int level;
    int at;
  } scenes[] = { { "Potato, on the beach", 0, 0 },
                 { "High, on the beach", 3, 0 },
                 { "High, facing the sea", 3, 1 },
                 { "High, over the mountains", 3, 2 } };

  for (auto& sc : scenes) {
    set_.preset(sc.level);
    set_.v[S::WEATHER] = 1;
    G.give();
    if (sc.at == 2) {
      G.placeOn(over, toPeak, std::max(0.0, planet::height(peak)) + 600 - std::max(0.0, planet::height(over)));
    } else G.placeOn(start, sc.at ? sea : land, 1.7);
    G.fly = true;
    G.pitch = sc.at == 2 ? -0.35f : -0.12f;
    run(200);
    log += std::string("A/B, ") + sc.n + ":\n";
    // the picture both ways, to see they match
    {
      const std::wstring dir = docs + L"\\..\\native\\bin\\speed_shots";
      CreateDirectoryW(dir.c_str(), nullptr);
      const std::wstring n = std::wstring(sc.n, sc.n + strlen(sc.n));
      for (int k = 0; k < 2; k++) {
        G.beach.old = k ? 0 : 63;
        run(60);
        G.shot = dir + L"\\" + (k ? L"new " : L"old ") + n + L".png";
        run(1);
      }
      G.beach.old = 0;
    }
    ab("sky a quarter a frame", 1);
    ab("passes only on steps", 2);
    ab("thinner land mesh", 4);
    ab("shadow per cell", 8);
    ab("sun rays only if any", 16);
    ab("second queue", 32);
    ab("all of these", 63);
  }
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  G.placeOn(start, land, 1.7);
  G.fly = true;
  G.pitch = -0.12f;
  run(120);
  live("High, on the beach, again");
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  G.placeOn(start, land, 60);
  G.fly = true;
  G.pitch = -0.15f;
  run(200);
  live("High, 60 m up");
  passes();
  set_ = keep;
  G.give();
  return log;
}
