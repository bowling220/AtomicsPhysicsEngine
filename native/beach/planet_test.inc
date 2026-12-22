// The planet's own test: views from the sand to space, then every tool and material with the real controls. Included by
// beachmap.cpp.
std::string testPlanet(void (*pump)(), bool pictures) {
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = 0;
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\planet_" + n + L".png";
    run(1);
  };
  auto speed = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(120);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 120;
    snprintf(b, sizeof b, "  %-28s %.2f ms, %.0f fps\n", what, ms, 1000 / ms);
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
  const planet::D3 start = G.home[1], sea = G.home[0];
  const planet::D3 side = planet::cross(start, sea);
  auto off = [&](planet::D3 n, double ahead, double right) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  auto view = [&](const wchar_t* name, planet::D3 n, planet::D3 look, double above, float pitch, int n_) {
    G.placeOn(n, look, above);
    G.pitch = pitch;
    G.fly = true;
    run(n_);
    pic(name);
  };
  // every cell remembers the height nature gave it: it must be the one the formula has for that place. Counts the 8 x 8 tiles
  // where it is not
  int badTiles = 0;
  auto audit = [&](const char* when) {
    if (!G.beach.live()) return;
    const auto M = ctx.read(G.beach.M[G.beach.s]);
    const int32_t* w = G.beach.pg.win;
    int bad = 0;
    double worst = 0;
    for (int z = 4; z < 768; z += 8)
      for (int x = 4; x < 768; x += 8) {
        const int cx = w[0] + x, cz = w[1] + z;
        double y = planet::height(G.W.chart.dir((cx + 0.5) * planet::DX, (cz + 0.5) * planet::DX));
        if (y < -6) y = -8 + 2 * std::exp((y + 6) * 0.5);
        const double d =
            std::fabs(M[size_t((((cz % 768) + 768) % 768) * 768 + ((cx % 768) + 768) % 768) * 4 + 3] + G.W.datum - y);
        bad += d > 0.02;
        worst = std::max(worst, d);
      }
    badTiles += bad;
    if (bad) {
      snprintf(b, sizeof b, "  %s: %d tiles of ground in the wrong place, up to %.2f m, window %d %d, zero at %.0f m\n", when,
               bad, worst, w[0], w[1], G.W.datum);
      log += b;
    }
  };
  run(5);
  audit("first");
  say("the window opens where you land", G.beach.live());
  pic(L"01_first");
  run(400);
  G.fly = true;
  pic(L"02_beach");
  speed("on the beach");
  passes();
  {
    std::vector<float> U = ctx.read(G.beach.U[G.beach.u]);
    double most = 0, wet = 0;
    bool sound = true;
    for (size_t i = 0; i < U.size(); i += 4) {
      sound = sound && std::isfinite(U[i]);
      wet += U[i] > 0.01f;
      most = std::max(most, (double)U[i]);
    }
    snprintf(b, sizeof b, "  water over %.0f %% of the window, %.2f m at its deepest\n", wet / (U.size() / 4) * 100, most);
    log += b;
    say("the sea is real water", sound && wet > 5000);
  }
  if (pictures) {
    const planet::D3 back = sea * -1.0, along = side;
    view(L"03_along", start, along + sea * 0.35, 2.2, -0.12f, 300);
    view(L"04_low_air", off(start, -30, 0), sea, 25, -0.35f, 200);
    view(L"05_coast_120m", off(start, -120, 0), sea + along, 120, -0.45f, 30);
    view(L"06_coast_600m", off(start, -500, 0), sea + along * 1.5, 600, -0.4f, 10);
    speed("600 m up");
    view(L"07_coast_4km", start, along, 4000, -0.5f, 5);
    view(L"08_20km", start, along, 20000, -0.7f, 5);
    view(L"09_space", start, along, 180000, -1.25f, 5);
    speed("in space");
    passes();
    view(L"10_globe", start, along, 330000, -1.5f, 5);
    planet::D3 in = off(start, -900, 0);
    for (double d = 600; d < 30000 && planet::height(in, true) < 6; d += 200) in = off(start, -d, d * 0.3);
    G.placeOn(in, back, 1.6);
    G.pitch = -0.2f;
    G.fly = false;
    run(120);
    G.fly = true;
    pic(L"11_inland");
    speed("inland");
    passes();
    G.pitch = -0.9f;
    run(20);
    pic(L"12_ground");
    planet::D3 hill = in;
    double top = 0;
    for (int i = 0; i < 4000; i++) {
      const planet::D3 q = off(start, -3000 + 15 * (i % 80) * 10, (i / 80 - 25) * 400);
      const double h = planet::height(q, true);
      if (h > top) {
        top = h;
        hill = q;
      }
    }
    view(L"13_hill", hill, sea, 12, -0.15f, 60);
    view(L"16_window_edge", off(start, 0, 0), along + sea, 36, -0.75f, 200);
    view(L"17_edge_inland", in, back, 30, -0.6f, 60);
    planet::D3 wood = in;
    {
      double most = -1;
      for (int i = 0; i < 6000; i++) {
        const planet::D3 q = off(start, -1500 + 60 * (i % 100), (i / 100 - 30) * 60);
        const double y = planet::height(q, true), d = planet::Wood::density(q, y) - std::fabs(y - 14) * 0.004;
        if (d > most) {
          most = d;
          wood = q;
        }
      }
      snprintf(b, sizeof b, "  thickest wood: %.2f\n", most);
      log += b;
    }
    view(L"30_wood", wood, sea, 2.0, 0.05f, 250);
    speed("in the thickest wood");
    G.beach.trees = false;
    speed("the same, no trees at all");
    G.beach.trees = true;
    run(60);
    view(L"34_wood_500m", off(wood, -300, 0), sea, 450, -0.6f, 250);
    view(L"31_wood_air", wood, sea, 60, -0.35f, 250);
    view(L"32_wood_200m", off(wood, -200, 0), sea, 200, -0.5f, 250);
    speed("200 m over the woods");
    {
      planet::D3 rim = wood;
      for (double d = 0; d < 1500; d += 10) {
        rim = off(wood, d, 0);
        if (planet::Wood::density(rim, planet::height(rim, true)) < 0.08) break;
      }
      view(L"33_wood_rim", rim, sea * -1.0, 2.0, 0.0f, 250);
    }
    const float sun = G.sunAngle;
    G.sunAngle = 0.10f;
    view(L"14_low_sun", start, along + sea * 0.6, 2.0, -0.05f, 200);
    G.sunAngle = -0.5f;
    view(L"15_night", start, along + sea * 0.6, 2.0, 0.1f, 60);
    G.sunAngle = sun;
  }
  G.startPlanet();
  run(200);
  audit("back at the start");
  // walk: out of the chart's window and over several recentrings, the ground stays under your feet
  {
    G.fly = false;
    G.pitch = -0.15f;
    const int w0 = G.beach.pg.win[0], w1 = G.beach.pg.win[1];
    const planet::D3 a = G.under();
    double worst = 0;
    G.yaw += 1.5708f;
    in.key['W'] = true;
    for (int i = 0; i < 1500; i++) {
      run(1);
      if (i % 50 == 0) audit("walking");
      if (i > 60) {
        const double h = planet::height(G.under());
        worst = std::max(worst, std::fabs(G.eye.y + G.W.datum - 1.6 - h));
      }
    }
    in.key['W'] = false;
    const planet::D3 d = G.under() - a;
    const double far_ = std::sqrt(planet::dot(d, d)) * planet::R;
    snprintf(b, sizeof b, "  walked %.0f m, window moved %d, %d cells, eye at most %.2f m off the ground formula\n", far_,
             G.beach.pg.win[0] - w0, G.beach.pg.win[1] - w1, worst);
    log += b;
    say("you walk and the physics comes with you",
        far_ > 30 && worst < 0.9 && (G.beach.pg.win[0] != w0 || G.beach.pg.win[1] != w1));
    pic(L"20_walked");
  }
  // take off, fly high, come down again
  {
    G.fly = false;
    in.key[VK_SPACE] = true;
    in.hit[VK_SPACE] = true;
    run(3);
    in.hit[VK_SPACE] = true;
    run(1);
    int n = 0;
    while (G.eye.y + G.W.datum < 3000 && n < 3000) {
      run(1);
      n++;
    }
    in.key[VK_SPACE] = false;
    const double up = G.eye.y + G.W.datum;
    const bool shut = !G.beach.live();
    G.pitch = -0.2f;
    in.key['W'] = true;
    run(120);
    in.key['W'] = false;
    in.hit['F'] = true;
    run(1);
    in.hit['F'] = false;
    int d = 0;
    const double top = G.eye.y + G.W.datum;
    auto high = [&] { return G.eye.y + G.W.datum - std::max(planet::height(G.under()), -1.4); };
    while ((high() > 2 || !G.beach.live()) && d < 3000) {
      run(1);
      d++;
    }
    run(60);
    snprintf(b, sizeof b, "  %.1f s up to %.0f m, %.1f s down from %.0f m, eye %.2f m over the ground\n", n / 60.0, up, d / 60.0,
             top, high());
    log += b;
    say("Space twice takes off, F lands you on your feet",
        up >= 3000 && shut && d < 3000 && G.beach.live() && high() > 1.2 && high() < 2.0);
    pic(L"27_landed");
    audit("landed");
  }
  // over the edge of a local map, carrying something
  {
    const planet::D3 m = G.W.chart.N;
    planet::D3 e = m;
    G.placeOn(start, sea, 1.6);
    run(10);
    G.W.wood.update(G.under(), 100000);
    double turn = 0;
    {
      double best = -1e9;
      for (int i = 0; i < 360; i++) {
        const double a = i * 0.0174533;
        double lo = 1e9, hi = -1e9;
        for (int d = 936; d < 975; d += 3) {
          const double h = planet::height(G.W.chart.dir(d * std::sin(a), d * std::cos(a)));
          lo = std::min(lo, h);
          hi = std::max(hi, h);
        }
        const double s = std::min(lo, 2.5) - 0.5 * (hi - lo);
        if (s > best) {
          best = s;
          turn = a;
        }
      }
    }
    G.eye.x = (float)(949.2 * std::sin(turn));
    G.eye.z = (float)(949.2 * std::cos(turn));
    G.yaw = (float)turn;
    G.pitch = -0.7f;
    G.fly = false;
    G.eye.y = float(std::max(planet::height(G.under()), 0.0) + 1.6 - G.W.datum);
    (void)e;
    run(60);
    const uint64_t id = G.W.chart.id;
    G.brush = 0.3f;
    in.left = true;
    run(50);
    const bool had = G.beach.stateAt(2)[3] == 7;
    const int kept0 = (int)G.W.kept.size();
    planet::D3 last = G.under();
    double jump = 0;
    in.key['W'] = true;
    int k = 0;
    for (; k < 900 && G.W.chart.id == id; k++) {
      run(1);
      const planet::D3 q = G.under() - last;
      jump = std::max(jump, std::sqrt(planet::dot(q, q)) * planet::R);
      last = G.under();
    }
    run(90);
    in.key['W'] = false;
    run(30);
    const bool still = G.beach.stateAt(2)[3] == 7;
    const float* g = G.beach.stateAt(1);
    const double err = std::fabs(g[3] + G.W.datum - planet::height(G.under()));
    snprintf(b, sizeof b,
             "  new map after %d frames, largest step %.2f m, ground %.2f m off, held before/after %d/%d, %d tiles kept\n", k,
             jump, err, had, still, (int)G.W.kept.size() - kept0);
    log += b;
    say("crossing to the next local map, what you hold comes along", k < 900 && jump < 0.5 && err < 0.4 && had && still);
    pic(L"28_crossed");
    audit("crossed");
    in.left = false;
    run(90);
  }
  G.startPlanet();
  run(100);
  // a dry level place for the materials
  planet::D3 dry = start;
  {
    double best = 1e9;
    for (int i = 0; i < 3000; i++) {
      const planet::D3 q = off(start, -20 - (i % 60) * 4, (i / 60 - 25) * 6);
      const double h = planet::height(q, true),
                   g = std::fabs(planet::height(off(q, 4, 0), true) - h) + std::fabs(planet::height(off(q, 0, 4), true) - h),
                   s = g + (h < 3 ? 10 : 0);
      if (s < best) {
        best = s;
        dry = q;
      }
    }
  }
  auto litres = [&] {
    std::vector<float> S = ctx.read(G.beach.S[G.beach.s]);
    double v = 0;
    for (size_t i = 0; i < S.size(); i += 4) v += S[i];
    return v * 2.5;
  };
  auto held = [&](double* m) {
    const int i = int(G.beach.stateAt(2)[0]) - 1;
    for (int k = 0; k < 5; k++) m[k] = 0;
    if (i < 120) return 0.0;
    const auto r = ctx.read(G.beach.RK);
    for (int k = 0; k < 4; k++) m[k] = r[size_t(i) * 48 + k];
    return (double)r[size_t(i) * 48 + 4];
  };
  run(1);
  audit("start again");
  G.placeOn(dry, sea, 1.6);
  G.fly = true;
  G.waves = 0;
  for (int i = 0; i < 12; i++) {
    run(5);
    audit("the dry place");
  }
  const Vec3 e0 = G.eye;
  const float gy = G.eye.y - 1.6f;
  const char* names[4] = { "sand", "dirt", "gravel", "moss" };
  const float ux = std::sin(G.yaw), uz = std::cos(G.yaw), rx = -uz, rz = ux;
  for (int k = 0; k < 4; k++) {
    const float s = (k - 1.5f) * 1.5f, tx = e0.x + 2.2f * ux + s * rx, tz = e0.z + 2.2f * uz + s * rz;
    G.stuff = k;
    G.brush = 0.35f;
    G.lookAt({ tx - 1.5f * ux, gy + 1.5f, tz - 1.5f * uz }, { tx, gy, tz });
    run(60);
    in.right = true;
    run(45);
    in.right = false;
    run(120);
    const double v0 = litres();
    in.left = true;
    run(50);
    double m[5];
    const float* st = G.beach.stateAt(2);
    const bool has = st[3] == 7;
    const double units = held(m), v1 = litres();
    const std::wstring w(names[k], names[k] + strlen(names[k]));
    pic((L"21_" + w + L"_held").c_str());
    run(60);
    const double same = held(m);
    in.left = false;
    run(260);
    const double v2 = litres();
    pic((L"22_" + w + L"_down").c_str());
    snprintf(b, sizeof b, "  %s: took %.2f litres (mix %.2f %.2f %.2f, water %.2f), %.4f litres missing after it fell\n",
             names[k], v0 - v1, m[0], m[1], m[2], m[3], v0 - v2);
    log += b;
    const double share = k == 0 ? 1 - m[0] - m[1] - m[2] : m[k - 1];
    snprintf(b, sizeof b, "%s: pick up, carry, drop, nothing lost", names[k]);
    const std::string t = b;
    say(t.c_str(),
        has && v0 - v1 > 1.0 && units == same && share > 0.5 && std::fabs(v0 - v2) < 0.1 && G.beach.stateAt(2)[0] < 0.5f);
  }
  G.lookAt({ e0.x - 0.8f * ux, gy + 1.9f, e0.z - 0.8f * uz }, { e0.x + 2.4f * ux, gy, e0.z + 2.4f * uz });
  run(60);
  pic(L"23_four_piles");
  // leave, so far that the window closes, and come back: the piles must still be there
  {
    G.stuff = 2;
    auto cellsNow = [&] {
      std::vector<float> S = ctx.read(G.beach.S[G.beach.s]), M = ctx.read(G.beach.M[G.beach.s]);
      std::vector<float> o;
      for (int z = -60; z < 60; z++)
        for (int x = -60; x < 60; x++) {
          const int cx = (int)std::floor(e0.x / 0.05f) + x + int(ux * 44), cz = (int)std::floor(e0.z / 0.05f) + z + int(uz * 44),
                    i = (((cz % 768) + 768) % 768) * 768 + (((cx % 768) + 768) % 768);
          o.push_back(S[i * 4] + (float)G.W.datum);
          for (int q = 0; q < 3; q++) o.push_back(M[i * 4 + q]);
        }
      return o;
    };
    run(200);
    const auto a = cellsNow();
    const Vec3 e = G.eye;
    const float y0 = G.yaw, p0 = G.pitch;
    const double d0 = G.W.datum;
    G.eye.x += 100;
    run(100);
    G.eye.y = float(300 - G.W.datum);
    run(20);
    const bool closed = !G.beach.live();
    const size_t kept = G.W.kept.size();
    G.placeOn(dry, sea, 1.6);
    G.fly = true;
    run(10);
    G.eye = { e.x, float(e.y + d0 - G.W.datum), e.z };
    G.yaw = y0;
    G.pitch = p0;
    run(2);
    const auto c2 = cellsNow();
    run(118);
    const auto c = cellsNow();
    {
      size_t w = 0;
      for (size_t i = 0; i < a.size(); i += 4)
        if (std::fabs(a[i] - c[i]) > std::fabs(a[w] - c[w])) w = i;
      snprintf(b, sizeof b,
               "  worst at cell %d, %d: before %.4f, put back %.4f, later %.4f, untouched %.4f, materials %.2f %.2f %.2f\n",
               int(w / 4 % 120), int(w / 4 / 120), a[w], c2[w], c[w],
               planet::height(G.W.chart.dir(e0.x + (int(w / 4 % 120) - 60 + int(ux * 44)) * 0.05,
                                            e0.z + (int(w / 4 / 120) - 60 + int(uz * 44)) * 0.05)),
               a[w + 1], a[w + 2], a[w + 3]);
      log += b;
    }
    double worst = 0, mat = 0, built = 0;
    for (size_t i = 0; i < a.size(); i += 4) built = std::max(built, (double)std::fabs(a[i] - c2[i]));
    for (size_t i = 0; i < a.size(); i++) {
      const double d = std::fabs(a[i] - c[i]);
      if (i % 4 == 0) {
        worst = std::max(worst, d);
      } else mat = std::max(mat, d);
    }
    snprintf(b, sizeof b,
             "  %zu tiles kept, %d handed over, %d put back; put back to within %.1f mm; %.1f mm after two seconds of settling, "
             "materials %.3f\n",
             kept, G.beach.handed, G.beach.restored, built * 1000, worst * 1000, mat);
    log += b;
    say("ground you changed is there when you come back", closed && kept > 4 && built < 0.0045 && worst < 0.025 && mat < 0.16);
    pic(L"24_back_again");
  }
  // the file
  {
    const std::wstring f = docs + L"\\planet_test.bin";
    G.beach.flush();
    G.W.wood.cuts[{ 3, 111, 222 }] = { 0.25f, 1.0f, 2.5f };
    G.W.file = f;
    G.W.dirty = true;
    const bool w = G.W.save();
    planet::World r;
    r.load(f);
    bool same = w && r.kept.size() == G.W.kept.size() && !r.kept.empty();
    for (auto& [k, v] : G.W.kept) {
      auto it = r.kept.find(k);
      same = same && it != r.kept.end() && it->second == v;
    }
    say("the save file gives back the same ground", same);
    {
      const auto it = r.wood.cuts.find({ 3, 111, 222 });
      say("and the chopped palms", r.wood.cuts.size() == G.W.wood.cuts.size() && it != r.wood.cuts.end() &&
                                       it->second.at == 0.25f && it->second.deep == 1.0f && it->second.side == 2.5f);
      G.W.wood.cuts.erase({ 3, 111, 222 });
    }
    DeleteFileW(f.c_str());
    G.W.file.clear();
  }
  // water, at the beach
  planet::D3 shore = start;
  for (double d = 0; d < 60 && planet::height(shore) > -0.55; d += 0.25) shore = off(start, d, 0);
  G.placeOn(off(shore, -1.6, 0), sea, 1.6);
  G.fly = true;
  run(60);
  {
    const float wx = G.eye.x + 1.6f * std::sin(G.yaw), wz = G.eye.z + 1.6f * std::cos(G.yaw), wy = (float)-G.W.datum;
    G.brush = 0.35f;
    G.lookAt({ G.eye.x, wy + 1.3f, G.eye.z }, { wx, wy, wz });
    run(200);
    in.left = true;
    run(50);
    const float* st = G.beach.stateAt(2);
    const float* l = G.beach.stateAt(12);
    const bool has = st[3] == 7 && l[1] == 2;
    const double got = l[0];
    pic(L"25_water_held");
    in.left = false;
    run(8);
    pic(L"26_water_falls");
    run(60);
    snprintf(b, sizeof b, "  a ball of %.2f litres of sea\n", got);
    log += b;
    say("water: pick up, drop, splash", has && got > 1 && G.beach.stateAt(2)[0] < 0.5f);
  }
  G.waves = 1;
  G.startPlanet();
  run(30);
  audit("the end");
  say("every piece of ground is in its place", badTiles == 0);
  return log;
}
