// --beach-shot terrain forest: an oak wood, a fir stand and birches from inside, the moss on the ground, on a boulder and on bark
// from close by, the edge of a wood, and the forests from the air. Also checks how much of the mild land is forest and how little
// is farmed. Writes docs\forest_<view>.png. Included by beachmap.cpp.
std::string testForest(void (*pump)()) {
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
  auto pic = [&](const char* n) {
    std::wstring w(n, n + strlen(n));
    G.shot = docs + L"\\forest_" + w + L".png";
    run(2);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto pace = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto t0 = std::chrono::steady_clock::now();
    run(40);
    vkDeviceWaitIdle(ctx.dev);
    note("  %s: %.1f ms a frame\n", what, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 25);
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
  // only the oaks and firs, with the time of every pass
  const bool quick = wcsstr(GetCommandLineW(), L" forest quick");
  auto flat = [](D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); };
  auto off = [](D3 n, D3 d, double m) { return planet::unit(n + d * (m / planet::R)); };
  auto apart = [](D3 p, D3 q) {
    const D3 d = p - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  };
  auto high = [](D3 p) { return planet::height(p, true); };
  auto mild = [](D3 p) {
    const auto c = planet::clime(p);
    return c.desert + c.jungle + c.blossom + c.cold < 0.05;
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);

  if (!quick) {  // the shares, on places spread evenly over the globe
    // all_: every place above the sea; land: the low, mild part, where woods and fields can be
    int all_ = 0, land = 0, woods = 0, farms = 0;
    for (int i = 0; i < 400000; i++) {
      const double y = 1 - 2 * (i + 0.5) / 400000, a = i * 2.399963, q = std::sqrt(1 - y * y);
      const D3 n{ q * std::cos(a), y, q * std::sin(a) };
      const double h = high(n);
      all_ += h > 2;
      if (h < 10 || h > 60 || !mild(n)) continue;
      land++;
      woods += planet::Wood::density(n, h) > 0.15;
      farms += planet::farm(n, h) > 0.5;
    }
    note("  mild land: %d places, %.1f%% forest, %.1f%% farming country, %.2f%% of all land\n", land, 100.0 * woods / land,
         100.0 * farms / land, 100.0 * farms / all_);
    say("about half of the mild land is forest", woods > 0.35 * land && woods < 0.70 * land);
    say("fields are rare", farms > 0 && farms < 0.1 * land && farms < 0.01 * all_);
  }
  auto find = [&](auto fits) {
    for (int r = 4; r < 700; r++) {
      const int n = 8 * r;
      for (int i = 0; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p = planet::unit(home + cx * (std::cos(a) * r * 30 / planet::R) + cz * (std::sin(a) * r * 30 / planet::R));
        if (fits(p)) return p;
      }
    }
    return home;
  };
  auto stand = [](D3 n) {
    const D3 m{ n.y, n.z, n.x };
    return planet::noise(5, m) + 0.6 * planet::noise(6, m);
  };
  auto inWood = [&](D3 p) {
    const double y = high(p);
    return y > 12 && y < 45 && mild(p) && planet::grade(p) < 0.25 && planet::Wood::density(p, y) > 0.29;
  };
  auto look = [&](D3 at, D3 to, double up, double aim) {
    G.placeOn(at, flat(to - at, at), up);
    G.fly = true;
    run(6);
    double x, z;
    G.W.chart.at(to, x, z);
    G.lookAt(G.eye, { (float)x, float(planet::height(to) - G.W.datum + aim), (float)z });
  };
  const D3 spots[3] = { find([&](D3 p) { return inWood(p) && std::fabs(stand(p)) < 0.05; }),
                        find([&](D3 p) { return inWood(p) && stand(p) > 0.40; }),
                        find([&](D3 p) { return inWood(p) && stand(p) < -0.40; }) };
  const char* NAME[3] = { "oak", "fir", "birch" };
  for (int k = 0; k < (quick ? 2 : 3); k++) {
    const D3 p = spots[k];
    if (apart(p, home) < 1) {
      note("%s: ", NAME[k]);
      say("such a wood was found", false);
      continue;
    }
    const D3 s = flat(G.W.sun0, p), to = planet::unit(s * -0.5 + planet::cross(s, p) * 0.9);
    G.placeOn(p, to, 1.7);
    G.fly = true;
    G.pitch = 0.04f;
    run(160);
    pic(NAME[k]);
    pace(NAME[k]);
    passes();
    if (quick)
      for (int m = 1; m < Picture::N; m++) {
        picture.mode = m;
        run(30);
        pace(Picture::NAME[m]);
      }
    picture.mode = 3;
    int near_ = 0, kinds[3] = {};
    for (const auto& t : G.W.wood.t)
      if (t.kind >= 24 && apart(t.n, p) < 100) {
        near_++;
        kinds[0] += t.kind == 28;
        kinds[1] += t.kind == 32;
        kinds[2] += t.kind == 30;
      }
    note("  %.1f km from the start, %.0f m up, %d trees within 100 m: %d oak, %d fir, %d birch\n", apart(p, home) / 1000, high(p),
         near_, kinds[0], kinds[1], kinds[2]);
    say(k == 0   ? "it is a wood"
        : k == 1 ? "most of them are firs"
                 : "birches are many",
        k == 0 ? near_ > 150 : 2 * kinds[k] > (k == 1 ? near_ : near_ / 2));
    G.pitch = -0.55f;
    run(30);
    pic((std::string(NAME[k]) + "_floor").c_str());
    const planet::Wood::Tree* t = nullptr;
    for (const auto& q : G.W.wood.t)
      if (q.kind == (k == 0 ? 28 : k == 1 ? 32 : 30) && (!t || apart(q.n, p) < apart(t->n, p))) t = &q;
    if (t) {
      const D3 n = t->n;
      look(off(n, planet::unit(s * -0.8 + planet::cross(s, p) * 0.5), 1.9), n, 1.2, 0.45);
      run(60);
      pic((std::string(NAME[k]) + "_bark").c_str());
    }
    if (k == 0 && !quick) {
      G.placeOn(p, to, 0.45);
      G.fly = true;
      G.pitch = -0.75f;
      run(60);
      pic("moss_ground");
      pace("moss close by");

      struct Stone {
        Vec3 p;
        float r;
      } best{ {}, 0 };

      D3 at = p;
      for (int turn = 0; turn < 40 && best.r < 0.45f; turn++) {
        at = off(p, planet::unit(cx * std::cos(turn * 2.4) + cz * std::sin(turn * 2.4)), 25 + 12 * turn);
        if (!inWood(at)) continue;
        G.placeOn(at, to, 2);
        G.fly = true;
        run(40);
        const auto B = ctx.read(G.beach.B[G.beach.b]);
        for (int i = 0; i < 64; i++) {
          const float* r = &B[i * 20];
          if ((int)r[3] == 1 && r[16] > best.r) best = { { r[0], r[1], r[2] }, r[16] };
        }
      }
      note("  boulder of %.2f m\n", best.r);
      if (best.r > 0.2f) {
        const float d = best.r * 2.2f + 0.5f;
        G.lookAt({ best.p.x + d * 0.8f, best.p.y + d * 0.55f, best.p.z + d * 0.6f }, best.p);
        run(60);
        pic("boulder");
        G.lookAt({ best.p.x + best.r * 0.9f, best.p.y + best.r * 1.25f, best.p.z + best.r * 0.7f },
                 { best.p.x, best.p.y + best.r * 0.7f, best.p.z });
        run(40);
        pic("boulder_close");
      } else say("a boulder in the wood was found", false);
    }
  }
  if (quick) {
    set_ = keep;
    G.give();
    return log;
  }
  const D3 p = spots[0], e = find([&](D3 q) {
                           const double y = high(q);
                           return y > 12 && y < 45 && mild(q) && planet::grade(q) < 0.2 && planet::Wood::density(q, y) < 0.02 &&
                                  inWood(off(q, cx, 90));
                         });
  look(off(e, cx, -60), off(e, cx, 60), 2.2, 4);
  run(160);
  pic("edge");
  pace("the edge of a wood");
  const D3 s = flat(G.W.sun0, p);
  look(p, off(p, planet::cross(s, p), 400), 70, 0);
  G.pitch = -0.22f;
  run(160);
  pic("air");
  pace("from 70 m up");
  look(p, off(p, planet::cross(s, p), 1500), 420, 0);
  G.pitch = -0.35f;
  run(160);
  pic("high");
  pace("from 420 m up");
  G.waves = 1;
  set_ = keep;
  G.give();
  return log;
}
