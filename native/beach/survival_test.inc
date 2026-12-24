// --beach-shot terrain survival [part ...]: the survival planet and what you do there. Writes docs\terrain.txt and
// docs\survival_<n>.png. Included by beachmap.cpp.
std::string testSurvival(void (*pump)()) {
  using planet::D3;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  set_.file.clear();
  set_.preset(3);
  set_.v[Settings::WEATHER] = 1;
  G.give();
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\survival_" + n + L".png";
    run(1);
  };
  auto speed = [&](const char* n) {
    vkDeviceWaitIdle(ctx.dev);
    const double t0 = now();
    run(60);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = (now() - t0) * 1000 / 60;
    note("  %-28s %5.1f ms a frame, %.0f fps | gpu before %.1f steps %.1f after %.1f draw %.1f picture %.1f\n", n, ms, 1000 / ms,
         ctx.ms[0], ctx.ms[1], ctx.ms[2], ctx.ms[3], ctx.ms[4]);
  };
  auto passes = [&] {
    auto& B = G.beach;
    B.profile = true;
    run(60);
    const std::pair<VkPipeline, const char*> N[] = {
      { B.tiles, "tiles" }, { B.treeC, "trees" }, { B.lit, "land light" }, { B.shadow, "shadow" }, { B.water, "water" },
      { B.sand, "sand" },   { B.foam, "foam" },   { B.derive, "derive" },  { B.grass, "grass" },   { B.sky_, "sky" },
      { B.body, "body" },   { B.splat, "splat" }, { B.splash, "splash" },  { B.part, "part" },     { B.fire, "fire" },
      { B.page, "page" },   { B.cover, "cover" }, { B.rings, "rings" },    { B.voxC, "columns" }
    };
    std::map<std::string, double> sum;
    for (size_t i = 0; i < B.names.size(); i++) {
      const char* n = "other";
      for (auto& q : N)
        if (q.first == B.names[i]) n = q.second;
      sum[n] += ctx.ms[i];
    }
    const size_t m = B.names.size();
    static const char* const D[] = { "draw bodies", "draw plants", "draw land and water", "draw sky", "draw particles" };
    for (int i = 0; i < 5; i++) sum[D[i]] = ctx.ms[m + i];
    log += "   ";
    for (auto& [n, ms] : sum)
      if (ms > 0.05) note(" %s %.2f,", n.c_str(), ms);
    log += "\n";
    B.profile = false;
    run(5);
  };
  const double t0_ = now();
  G.mode(true);
  run(90);
  note("  ready after %.0f s\n", now() - t0_);
  say("on the small planet", planet::wild && planet::R == planet::RWILD);

  // gallery KIND[:pose[:glow]] ...: each thing from the front, the side and close by: docs\survival_g<kind>_<a|b|c>.png
  if (const wchar_t* w = wcsstr(GetCommandLineW(), L" gallery")) {
    G.surv->hand = -1;
    G.fly = true;
    G.vel = {};
    const Vec3 eye0 = G.add(G.eye, { 0, 0.4f, 0 });
    std::wistringstream words(w + 8);
    for (std::wstring one; words >> one;) {
      int kind = 0;
      float pose = 0, glow = 0;
      if (swscanf(one.c_str(), L"%d:%f:%f", &kind, &pose, &glow) < 1) break;
      // sizes: GALLERY metres from the eye by family
      const float big = kind < 100 ? 1.6f : kind < 200 ? 6.5f : kind < 300 ? 1.6f : 3.2f;
      for (int v = 0; v < 3; v++) {
        G.eye = eye0;
        G.pitch = kind < 200 && kind >= 100 ? -0.12f : -0.25f;
        const Vec3 f = G.fwd();
        const float d = v == 2 ? 0.5f * big : big;
        Vec3 p = G.add(eye0, f, d);
        if (kind >= 100 && kind < 200 || kind >= 300) p.y = G.groundAt(p.x, p.z);
        const float a = std::atan2(-f.x, -f.z) + (v == 1 ? 1.5708f : 0.6f);
        G.gallery = { { p, upright({ 0, 1, 0 }, { std::sin(a), 0, std::cos(a) }), kind, 7, pose, glow } };
        run(v ? 6 : 25);
        pic(L"g" + std::to_wstring(kind) + L"_" + wchar_t(L'a' + v));
      }
    }
    G.gallery.clear();
    return log;
  }
  // tools: each in the hand, at rest, drawn back and at the hit: docs\survival_t<item>_<a|b|c>.png
  if (wcsstr(GetCommandLineW(), L" tools")) {
    Survival& s = *G.surv;
    G.placeOn(G.home[1], G.home[0], 1.7);
    G.pitch = -0.12f;
    run(40);
    for (int i = 0; i < Survival::ITEMS; i++)
      if (Survival::held(i)) s.have[i] = 1;
    s.have[Survival::ARROW] = 5;
    for (int i = 0; i < Survival::ITEMS; i++) {
      if (!Survival::held(i)) continue;
      s.hand = i;
      run(30);
      pic(L"t" + std::to_wstring(i) + L"_a");
      if (i == Survival::TORCH || i == Survival::ROD || i == Survival::BOW || i == Survival::LANTERN) continue;
      for (int k = 0; k < 2; k++) {
        s.struck = true;
        s.swing = k ? 0.56f : 0.71f;
        pic(L"t" + std::to_wstring(i) + wchar_t(L'b' + k));
      }
      s.swing = 0;
    }
    return log;
  }
  // closeup KIND:pose:glow:far:up ...: a thing side on and three quarters, its height `up` in the middle of the picture:
  // docs\survival_l<kind>_<a|b>.png
  if (const wchar_t* w = wcsstr(GetCommandLineW(), L" closeup")) {
    G.surv->hand = -1;
    G.fly = true;
    G.vel = {};
    const Vec3 eye0 = G.add(G.eye, { 0, 0.4f, 0 });
    std::wistringstream words(w + 8);
    for (std::wstring one; words >> one;) {
      int kind = 0;
      float pose = 0, glow = 0, far_ = 1, up = 0;
      if (swscanf(one.c_str(), L"%d:%f:%f:%f:%f", &kind, &pose, &glow, &far_, &up) < 1) break;
      G.eye = eye0;
      G.pitch = -0.45f;
      const Vec3 f = G.fwd();
      Vec3 p = G.add(eye0, f, far_);
      p.y -= up;
      for (int v = 0; v < 2; v++) {
        const float a = std::atan2(-f.x, -f.z) + (v ? 0.7f : 1.5708f);
        G.gallery = { { p, upright({ 0, 1, 0 }, { std::sin(a), 0, std::cos(a) }), kind, 7, pose, glow } };
        run(v ? 6 : 25);
        pic(L"l" + std::to_wstring(kind) + L"_" + wchar_t(L'a' + v));
      }
    }
    G.gallery.clear();
    return log;
  }
  // outcrops: the three forms of the way into a cave, six seeds of each, from 3, 8 and 20 m, with no trees round them: by turns
  // from straight before and from a side: docs\survival_o<form>_<seed>_<how far>.png
  if (wcsstr(GetCommandLineW(), L" outcrops")) {
    G.surv->hand = -1;
    G.fly = true;
    G.vel = {};
    const Vec3 middle = G.add(G.eye, G.fwd(), 16);
    const float ground = G.groundAt(middle.x, middle.z), front = G.yaw + 3.1415927f;
    G.beach.only = ~1u;
    for (int form = 0; form < 3; form++)
      for (int n = 0; n < 6; n++) {
        G.gallery = { { { middle.x, ground - 0.12f, middle.z }, upright({ 0, 1, 0 }, { std::sin(front), 0, std::cos(front) }),
                        Survival::S_MOUTH, float(3 * (n * 37 + 11) + form) + 0.4f, 0.12f } };
        for (int side = 0; side < 3; side++) {
          const float a = front + (n % 3 == 1 ? 0.6f : n % 3 == 2 ? -1.1f : 0.0f), far_ = side == 0 ? 3.0f : side == 1 ? 8.0f : 20.0f;
          // (3 m from the rock's face, which stands about a metre before the middle)
          G.eye = { middle.x + (far_ + 1) * std::sin(a), 0, middle.z + (far_ + 1) * std::cos(a) };
          G.eye.y = std::max(G.groundAt(G.eye.x, G.eye.z), ground) + 1.7f;
          G.lookAt(G.eye, { middle.x, ground + (side ? 1.6f : 1.9f), middle.z });
          run(side || n ? 12 : 40);
          pic(L"o" + std::to_wstring(form) + L"_" + std::to_wstring(n) + L"_" + std::to_wstring(side));
        }
      }
    G.gallery.clear();
    G.beach.only = ~0u;
    return log;
  }
  // a save written by the game before the caves changed (saves\old_survival.txt): all is read but what was dug in them
  if (wcsstr(GetCommandLineW(), L" oldsave")) {
    Survival old;
    const bool read = old.load(docs + L"\\..\\saves\\old_survival.txt");
    int things = 0;
    for (int i = 0; i < Survival::ITEMS; i++) things += old.have[i];
    note("  read: %d things, %d houses, %d pieces, %d taken, %d caves dug\n", things, (int)old.houses.size(), (int)old.pieces.size(),
         (int)old.taken.size(), (int)old.digs.size());
    say("an old save is read, its digs dropped", read && things == 12 && old.houses.size() == 1 && old.pieces.size() == 1 &&
                                                      old.taken.size() == 1 && old.digs.empty());
    return log;
  }
  if (wcsstr(GetCommandLineW(), L" land")) {
    // the processor's ground against the card's, in the window
    const auto S = ctx.read(G.beach.S[G.beach.s]);
    const auto& p = G.beach.pg;
    double worst = 0, sum = 0;
    int n = 0;
    for (int i = 0; i < 4000; i++) {
      const int x = p.win[0] + rand() % 768, z = p.win[1] + rand() % 768;
      const float* c = S.data() + 4 * ((size_t)((x % 768 + 768) % 768) + 768 * (size_t)((z % 768 + 768) % 768));
      const double card = c[0] - p.sea, here = planet::height(G.W.chart.dir((x + 0.5) * 0.05, (z + 0.5) * 0.05));
      if (here < -7) continue;
      worst = std::max(worst, std::fabs(card - here));
      sum += std::fabs(card - here);
      n++;
    }
    note("  ground, card against processor: %.4f m on average, %.3f m at worst, of %d\n", sum / std::max(n, 1), worst, n);
    say("both know the same ground", n > 0 && sum / n < 0.03);
    int land = 0, marsh = 0, river = 0, woods = 0, high = 0, pools = 0;
    double top = 0;
    for (int i = 0; i < 20000; i++) {
      const double y = 2 * ((i + 0.5) / 20000 - 0.5), r = std::sqrt(1 - y * y), a = i * 2.399963;
      const D3 q{ r * std::cos(a), y, r * std::sin(a) };
      const double h = planet::height(q, true), w = planet::swamp(q, 99);
      top = std::max(top, h);
      land += h > 0;
      marsh += h > 0 && w > 0.5;
      pools += h < 0 && h > -2.5 && w > 0.5;
      river += h < 0 && h > -2 && planet::riverGate(q) > 0.5 && w < 0.1;
      woods += h > 0 && planet::Wood::density(q, h) > 0.2;
      high += h > 30;
    }
    note("  land %.0f %%, woods %.0f, swamp %.1f, pools %.1f, shallow water %.1f, over 30 m %.1f, highest %.0f m\n", land / 200.0,
         woods / 200.0, marsh / 200.0, pools / 200.0, river / 200.0, high / 200.0, top);
    pic(L"1_start");
    speed("in the woods");
    passes();
    G.yaw += 2.1f;
    run(40);
    pic(L"2_start");
    // the best place of a kind
    auto go = [&](const wchar_t* name, auto good, double up, float tilt) {
      double best = -1e9;
      D3 at = G.home[1];
      for (int i = 0; i < 12000; i++) {
        const double y = 1.4 * ((i + 0.5) / 12000 - 0.5), r = std::sqrt(1 - y * y), a = i * 2.399963;
        const D3 q{ r * std::cos(a), y, r * std::sin(a) };
        const double s = good(q);
        if (s > best) {
          best = s;
          at = q;
        }
      }
      const D3 h = std::fabs(at.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 };
      G.placeOn(at, planet::unit(h - at * planet::dot(h, at)), up);
      G.fly = up > 3;
      G.pitch = tilt;
      run(80);
      pic(name);
      speed("there");
      G.fly || (passes(), true);
    };
    go(
        L"3_swamp",
        [](D3 q) {
          const double h = planet::height(q, true);
          return h > 0.15 && h < 0.7 ? planet::swamp(q, 99) - 4 * std::fabs(planet::noise(25, q) - 0.55) : -9;
        },
        1.7, -0.08f);
    go(L"4_ridge", [](D3 q) { return planet::height(q, true); }, 1.7, -0.12f);
    go(L"5_above", [&](D3 q) { return planet::dot(q, G.home[1]); }, 60, -0.45f);
    go(
        L"6_coast",
        [](D3 q) {
          const double h = planet::height(q, true);
          return h > 0.8 && h < 1.6
                     ? 1 - planet::riverGate(q) - planet::swamp(q, 99) - planet::clime(q).cold - 3 * planet::grade(q)
                     : -9;
        },
        1.7, -0.06f);
  }

  if (wcsstr(GetCommandLineW(), L" owner")) {  // everything at the end of its scale, as somebody may well have it
    set_.preset(5);
    set_.v[Settings::FOV] = 90;
    G.give();
    for (bool on : { false, true }) {
      Settings::soft = on;
      run(60);
      speed(on ? "Max, kept light" : "Max as in the sandbox");
      pic(on ? L"o2" : L"o1");
      if (wcsstr(GetCommandLineW(), L" auto")) note("  render scale %.2f\n", wildPicture.now);
    }
    G.yaw += 1.6f;
    run(200);
    speed("the same, another way");
    if (wcsstr(GetCommandLineW(), L" auto")) note("  render scale %.2f\n", wildPicture.now);
  }
  if (wcsstr(GetCommandLineW(), L" cost")) {
    // what the plants and the things cost, here and at the nearest camp
    run(60);
    for (float turn : { 0.f, 1.6f, 1.6f }) {
      G.yaw += turn;
      run(30);
      pic(L"q" + std::to_wstring(int(turn * 10) + (G.yaw > 3)));
      note("  -- %d things drawn\n", (int)G.beach.things);
      for (uint32_t k : { ~0u, ~2u, ~1u }) {
        G.beach.only = k;
        speed(k == ~0u ? "all" : k == ~2u ? "without things" : "without trees");
        passes();
      }
      G.beach.only = ~0u;
      set_.v[Settings::SCALE] = 0.4f;
      run(30);
      speed("a quarter of the pixels");
      passes();
      set_.v[Settings::SCALE] = 0.77f;
      run(30);
      const auto d = ctx.read(G.beach.TDR);
      const uint32_t* u = (const uint32_t*)d.data();
      note("  trees and plants:");
      uint64_t tri = 0;
      for (int i = 0; i < 120; i++)
        if (u[5 * i + 1]) {
          tri += (uint64_t)u[5 * i] * u[5 * i + 1] / 3;
          note(" %d:%ux%u", i, u[5 * i + 1], u[5 * i] / 3);
        }
      note("\n  %.2f million triangles\n", tri / 1e6);
    }
  }
  if (wcsstr(GetCommandLineW(), L" play")) {
    Survival& s = *G.surv;
    using Sv = Survival;
    auto press = [&](int k) {
      in.hit[k] = true;
      run(1);
    };
    auto near_ = [&](int shape) -> const Game::Near* {
      const Game::Near* q = nullptr;
      for (auto& o : G.near_)
        if (o.f->shape == shape && (!q || o.far_ < q->far_)) q = &o;
      return q;
    };
    auto look = [&](Vec3 at, float back = 1.5f, float side = 0) {  // stand beside it and look at it
      G.eye.x = at.x - back;
      G.eye.z = at.z + side;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(12);
      G.lookAt(G.eye, at);
      run(2);
    };
    run(60);
    int kinds[40] = {};
    for (auto& o : G.near_) kinds[std::clamp(o.f->shape, 0, 39)]++;
    note("  near you: %d things: sticks %d, ferns %d, logs %d, stumps %d, stones %d, flint %d, reeds %d; birds %d, fish %d\n",
         (int)G.near_.size(), kinds[Sv::S_STICK], kinds[Sv::S_FERN], kinds[Sv::S_LOG], kinds[Sv::S_STUMP], kinds[Sv::S_ROCK],
         kinds[Sv::S_FLINT], kinds[Sv::S_REEDS], (int)s.birds.size(), (int)s.fish.size());
    say("there is something to gather", kinds[Sv::S_STICK] > 0 && G.near_.size() > 20);
    if (auto o = near_(Sv::S_STICK)) {
      const Vec3 at = o->p;
      look(at);
      pic(L"p1_stick");
      const int had = s.have[Sv::STICK];
      press('E');
      say("E takes the stick", s.have[Sv::STICK] == had + 1);
    }
    const bool short_ = wcsstr(GetCommandLineW(), L" quick");  // the tools are given
    // carving
    for (int i = 0; i < Sv::KNIFE; i++) s.have[i] = 60;
    auto make = [&](int item) {
      const int had = s.have[item];
      for (int i = 0; i < Sv::RECIPES; i++)
        if (Sv::BOOK[i].makes == item) {
          G.craft(i);
          break;
        }
      if (item == Sv::SPEAR && s.making >= 0) {
        in.left = true;
        int shot = 0;
        for (int i = 0; i < 700 && s.making >= 0; i++) {
          const float a = s.makeT / Sv::STROKE;
          in.left = true;
          if (shot < 4 && a > (shot == 0 ? 2.75f : shot == 1 ? 7.8f : shot == 2 ? 12.7f : 17.6f))
            pic(L"k" + std::to_wstring(++shot));
          run(1);
        }
        in.left = false;
        note("  %d shavings on the ground\n", (int)s.chips.size());
        const float p0 = G.pitch;
        G.pitch = -1.25f;
        run(90);
        pic(L"k5");
        G.pitch = p0;
      } else
        for (int i = 0; i < 800 && s.making >= 0; i++) {
          in.left = true;
          run(1);
        }
      in.left = false;
      run(2);
      return s.have[item] > had;
    };
    say("no spear without a knife", !make(Sv::SPEAR));
    say("a knife", make(Sv::KNIFE));
    if (wcsstr(GetCommandLineW(), L" carve")) {
      make(Sv::SPEAR);
      return log;
    }
    bool all = true;
    if (short_)
      for (int i = Sv::KNIFE; i < Sv::ITEMS; i++) s.have[i] = i == Sv::ARROW ? 40 : 1;
    else
      for (int i : { Sv::SPEAR, Sv::AXE, Sv::PICK, Sv::BOW, Sv::ARROW, Sv::TORCH, Sv::ROD }) all = make(i) && all;
    say("spear, axe, pickaxe, bow, arrows, torch, rod", all);
    // the bow: at a bird that sits
    G.placeOn(G.home[1], G.home[0], 1.7);
    run(20);
    s.birds.clear();
    Sv::Bird b_;
    b_.shape = Sv::S_CROW;
    b_.does = Sv::Bird::SITS;
    b_.t = 100;
    G.pitch = 0;
    const Vec3 d0 = G.fwd();
    b_.p = { G.eye.x + d0.x * 11, 0, G.eye.z + d0.z * 11 };
    b_.p.y = G.groundAt(b_.p.x, b_.p.z) + 0.15f;
    note("  a bird %.1f m away\n", std::hypot(b_.p.x - G.eye.x, b_.p.z - G.eye.z));
    b_.seed = 77;
    s.birds.push_back(b_);
    s.birdIn = 100;
    s.hand = Sv::BOW;
    G.lookAt(G.eye, { b_.p.x, b_.p.y + 0.25f, b_.p.z });
    in.left = true;
    for (int i = 0; i < 70; i++) {
      in.left = true;
      run(1);
    }
    in.left = true;
    pic(L"p3_bow");
    note("  the bird: %.1f m away, does %d, %d solids, %d trunks\n",
         std::hypot(s.birds[0].p.x - G.eye.x, s.birds[0].p.z - G.eye.z), (int)s.birds[0].does, (int)G.solids.size(),
         (int)G.trunks.size());
    in.left = false;
    const int arrows = s.have[Sv::ARROW];
    run(1);
    say("the arrow is off", s.shots.size() == 1 && s.have[Sv::ARROW] == arrows - 1);
    run(120);
    if (!s.shots.empty())
      note("  the arrow: stuck %d, %.1f m away, %.2f over the ground; bird does %d\n", s.shots[0].stuck,
           std::hypot(s.shots[0].p.x - G.eye.x, s.shots[0].p.z - G.eye.z),
           s.shots[0].p.y - G.groundAt(s.shots[0].p.x, s.shots[0].p.z), (int)s.birds[0].does);
    say("the bird is hit", !s.birds.empty() && s.birds[0].does >= Sv::Bird::FALLS);
    if (!s.birds.empty()) {
      const Vec3 at = s.birds[0].p;
      look(at);
      pic(L"p4_bird");
      const int had = s.have[Sv::MEAT];
      press('E');
      press('E');
      press('E');
      say("meat and feathers from it", s.have[Sv::MEAT] > had);
    }
    // each thing in the hand
    G.placeOn(G.home[1], G.home[0], 1.7);
    G.pitch = -0.1f;
    run(20);
    int k = 0;
    for (int i : { Sv::KNIFE, Sv::SPEAR, Sv::AXE, Sv::PICK, Sv::TORCH, Sv::ROD }) {
      s.hand = i;
      run(4);
      pic(L"h" + std::to_wstring(++k));
    }
    // a house
    s.have[Sv::LOG] = 200;
    auto build = [&](int what) {
      for (int i = 0; i < Sv::RECIPES; i++)
        if (Sv::BOOK[i].makes == what) s.building = i;
      s.hand = -1;
      in.left = false;
      run(2);
      const size_t had = s.pieces.size();
      in.left = true;
      run(1);
      in.left = false;
      run(1);
      if (s.pieces.size() == had)
        note("  not built: %s | cell %d %d %d side %d fits %d\n", G.told, G.ghost.i, G.ghost.j, G.ghost.k, G.ghost.side,
             G.ghostFits);
      return s.pieces.size() > had;
    };
    G.pitch = -0.35f;
    run(2);
    const bool first = build(Sv::FLOOR);
    say("a floor", first);
    if (first) {
      Vec3 c;
      float turn;
      G.pieceAt(s.houses[0], s.pieces[0], c, turn);
      auto stand = [&](float u, float v, float to) {  // on the house's own axes
        const float sn = std::sin(turn), cs = std::cos(turn);
        G.eye.x = c.x + u * cs + v * sn;
        G.eye.z = c.z + v * cs - u * sn;
        G.eye.y = c.y + 0.2f + 1.6f;
        G.yaw = turn + to;
        G.pitch = -0.45f;
        run(3);
      };
      stand(0, -0.6f, 0);
      say("you stand on it", std::fabs(G.eye.y - c.y - 1.8f) < 0.12f);
      int walls = 0;
      for (float a : { 0.f, 1.5708f, 3.1416f }) {
        stand(-0.6f * std::sin(a), -0.6f * std::cos(a), a);
        walls += build(Sv::WALL);
      }
      stand(0.6f, 0, -1.5708f);
      walls += build(Sv::DOOR);
      note("  walls and a door: %d of 4\n", walls);
      say("walls snap to its edges", walls == 4);
      say("not twice in the same place", !build(Sv::DOOR));
      stand(0, 0, 0);
      say("a roof", build(Sv::ROOF));
      // you cannot walk through a wall
      s.building = -1;
      stand(0, 0.8f, 0);
      in.key['W'] = true;
      run(120);
      in.key['W'] = false;
      const float gone_ = std::hypot(G.eye.x - c.x, G.eye.z - c.z);
      note("  walked against the wall: %.2f m from the middle\n", gone_);
      say("a wall holds you", gone_ < 1.35f);
      G.eye.x = c.x - 6 * std::cos(turn) - 4 * std::sin(turn);
      G.eye.z = c.z + 6 * std::sin(turn) - 4 * std::cos(turn);
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(30);
      G.lookAt(G.eye, { c.x, c.y + 1.2f, c.z });
      run(30);
      pic(L"p5_house");
      speed("beside the house");
    }
    // saved and read again
    const std::wstring file = docs + L"\\survival_test.txt";
    s.save(file);
    Survival again;
    say("it can be saved and read", again.load(file) && !memcmp(again.have, s.have, sizeof s.have) &&
                                        again.pieces.size() == s.pieces.size() && again.taken.size() == s.taken.size());
    DeleteFileW(file.c_str());
  }
  if (wcsstr(GetCommandLineW(), L" beasts")) {
    // beasts [posing]: the animals of the land. Each kind at a place it lives, what it does, how it is hunted
    Survival& s = *G.surv;
    using Sv = Survival;
    run(30);
    static const char* const NAME[5] = { "deer", "stag", "hare", "boar", "fox" };
    auto flat_ = [&](Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); };
    int inTree = 0, inWater = 0, checked = 0;
    auto watch = [&](int frames) {  // run, and see that none is ever inside a trunk or under water
      for (int i = 0; i < frames; i++) {
        run(1);
        if (i % 3) continue;
        for (const auto& a : G.herds->all) {
          if (a.does >= Herds::DYING) continue;
          checked++;
          inTree += G.beastTree(a.p.x, a.p.z, 0.02f, nullptr);
          inWater += planet::height(G.W.chart.dir(a.p.x, a.p.z)) < (a.kind == Sv::A_BOAR ? -0.2 : 0.0);
        }
      }
    };
    const bool pictures = wcsstr(GetCommandLineW(), L" posing");
    // ---- homes: how many of each, and the nearest to where you start
    Herds::Home best[5];
    double near_[5] = { -2, -2, -2, -2, -2 };
    int homes[5] = {};
    for (int f = 0; f < 6 && !pictures; f++)
      for (int i = 0; i < Herds::HOMES; i++)
        for (int j = 0; j < Herds::HOMES; j++) {
          const Herds::Home h = beastHome(f, i, j);
          if (!h.kind) continue;
          const int k = h.kind - Sv::A_DEER;
          homes[k]++;
          // a meadow to stand and watch from
          const double d = planet::dot(h.n, G.home[1]);
          if (d > near_[k] && planet::grade(h.n) < 0.15) near_[k] = d, best[k] = h;
          if (h.stag && d > near_[1]) near_[1] = d, best[1] = h;
        }
    if (!pictures)
      note("  homes on the planet: deer %d (with a stag %s), hare %d, boar %d, fox %d\n", homes[0], best[1].kind ? "too" : "none",
           homes[2], homes[3], homes[4]);
    auto goTo = [&](const Herds::Home& h, float back) {
      G.placeOn(h.n, G.home[0], 1.7);
      G.fly = false;
      run(10);
      // a dry place that far from the middle of the home
      const Vec3 c = G.localOf(h.n, 0);
      for (int i = 0; i < 24; i++) {
        const float a = i * 2.4f, x = c.x + back * std::sin(a), z = c.z + back * std::cos(a);
        if (planet::height(G.W.chart.dir(x, z)) < 0.3 || G.beastTree(x, z, 0.5f, nullptr)) continue;
        G.eye.x = x;
        G.eye.z = z;
        break;
      }
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      G.lookAt(G.eye, { c.x, G.groundAt(c.x, c.z) + 0.5f, c.z });
      G.herds->all.clear();
      G.herds->killed.clear();
      G.herds->lookIn = -10;
      run(90);
    };
    auto count = [&](int kind) {
      int n = 0;
      for (const auto& a : G.herds->all) n += a.kind == kind;
      return n;
    };
    for (int k : { 0, 2, 3, 4, 1 }) {
      if (pictures || near_[k] < -1) continue;
      const int kind = Sv::A_DEER + k;
      char what[80];
      s.health = 1;
      goTo(best[k], 40);
      snprintf(what, sizeof what, "%s: live at their home (%d there)", NAME[k], count(kind));
      say(what, count(kind) > 0);
      if (!count(kind)) continue;
      // undisturbed: from far off
      std::vector<std::pair<float, Vec3>> was;
      for (const auto& a : G.herds->all) was.push_back({ a.seed, a.p });
      float walked = 0;
      bool grazed = false;
      for (int i = 0; i < 40; i++) {
        watch(30);
        for (const auto& a : G.herds->all) {
          if (a.kind != kind) continue;
          walked = std::max(walked, a.speed);
          grazed = grazed || a.down > 0.99f;
        }
      }
      snprintf(what, sizeof what, "%s: walk about and feed (fastest %.1f m/s)", NAME[k], walked);
      say(what, walked > 0.3f && (grazed || kind == Sv::A_FOX));
      // run at them
      const BeastAnimal* one = nullptr;
      for (const auto& a : G.herds->all)
        if (a.kind == kind) one = &a;
      if (!one) continue;
      const float seed = one->seed;
      const Vec3 at = one->p;
      G.eye.x = at.x - 9;
      G.eye.z = at.z;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      G.lookAt(G.eye, at);
      float before = 9, after = 0, fast = 0;
      bool charged = false;
      for (int i = 0; i < 8; i++) {
        watch(30);
        for (const auto& a : G.herds->all)
          if (a.seed == seed) after = flat_(a.p, G.eye), fast = std::max(fast, a.speed), charged = charged || a.does == Herds::CHARGE;
      }
      snprintf(what, sizeof what, "%s: fly from you (%.0f m to %.0f m, %.1f m/s)%s", NAME[k], before, after, fast,
               charged ? " or charge" : "");
      say(what, fast > 2 && (after > (kind == Sv::A_BOAR ? 12 : 18) || charged));
    }
    note("  %d looks at where they stand: %d in a trunk, %d under water\n", checked, inTree, inWater);
    if (!pictures) say("never inside a tree or under water", checked > 100 && !inTree && !inWater);

    // ---- hunting, on a level meadow
    s.health = 1;
    s.have[Sv::ARROW] = 20;
    s.have[Sv::BOW] = 1;
    s.have[Sv::KNIFE] = 1;
    if (near_[0] > -1) goTo(best[0], 30);
    else G.placeOn(G.home[1], G.home[0], 1.7), run(30);
    G.herds->all.clear();
    G.herds->lookIn = 1e9f;
    auto ahead = [&](float far_) {
      const Vec3 f = G.fwd();
      const float l = std::hypot(f.x, f.z);
      return Vec3{ G.eye.x + f.x / l * far_, 0, G.eye.z + f.z / l * far_ };
    };
    // turn to where the way is level, dry and open: nothing that grows within `room` of the line of sight
    auto openWay = [&](float far_, float room) {
      int bestBad = 1 << 30;
      float to = G.yaw;
      for (int i = 0; i < 64; i++) {
        G.yaw = to + 0;
        const float a = i * 0.0982f;
        const float x0 = G.eye.x, z0 = G.eye.z;
        int bad = 0;
        for (float d = 1; d < far_; d += 0.5f) {
          const float x = x0 + d * std::sin(a), z = z0 + d * std::cos(a);
          bad += 4 * (planet::height(G.W.chart.dir(x, z)) < 0.3);
          bad += std::fabs(G.groundAt(x, z) - (G.eye.y - 1.6f)) > 0.05f * d + 0.12f;
          bad += G.beastTree(x, z, room * (0.4f + 0.6f * d / far_), nullptr) ? 3 : 0;
        }
        if (bad < bestBad) bestBad = bad, to = a;
      }
      G.yaw = to;
      G.pitch = 0;
    };
    openWay(16, 1.5f);
    auto put = [&](int kind, float far_, float turn) -> BeastAnimal& {
      auto& a = G.beastPut(kind, ahead(far_), G.yaw + turn);
      a.does = Herds::STAND;
      a.down = 0;
      a.t = 0;
      return a;
    };
    if (!pictures) {
      G.herds->still = true;
      auto& d = put(Sv::A_DEER, 11, 1.5708f);
      const float seed = d.seed;
      s.hand = Sv::BOW;
      s.building = -1;
      const Vec3 chest = beasts::toWorld(d, { 0, 0.74f, 0.16f });
      G.lookAt(G.eye, { chest.x, chest.y + 0.24f, chest.z });
      auto loose = [&](int frames) {
        for (int i = 0; i < frames; i++) {
          in.left = true;
          run(1);
        }
        in.left = false;
        run(30);
      };
      loose(70);
      loose(70);
      const int arrows = s.have[Sv::ARROW];
      run(10);
      const bool dead = !G.herds->all.empty() && G.herds->all[0].seed == seed && G.herds->all[0].does >= Herds::DYING;
      say("two arrows of the bow in the chest kill a deer", dead);
      if (dead) {
        pic(L"b_dying");
        run(60);
        auto& a = G.herds->all[0];
        note("  %d arrows in it\n", (int)a.stuck.size());
        const Vec3 mid = beasts::toWorld(a, beasts::lain(a, { 0, 0.7f, 0 }));
        G.eye.x = mid.x - (mid.x - G.eye.x) / flat_(mid, G.eye) * 1.7f;
        G.eye.z = mid.z - (mid.z - G.eye.z) / flat_(mid, G.eye) * 1.7f;
        G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
        s.hand = -1;
        G.lookAt(G.eye, mid);
        run(20);
        pic(L"b_dead");
        const int had[3] = { s.have[Sv::MEAT], s.have[Sv::HIDE], s.have[Sv::BONE] };
        for (int i = 0; i < 3; i++) {
          in.hit['E'] = true;
          run(2);
        }
        note("  taken: %d meat, %d hide, %d bone, %d arrows back\n", s.have[Sv::MEAT] - had[0], s.have[Sv::HIDE] - had[1],
             s.have[Sv::BONE] - had[2], s.have[Sv::ARROW] - (arrows));
        say("taking it gives 4 meat, 2 hide, 2 bone",
            s.have[Sv::MEAT] - had[0] == 4 && s.have[Sv::HIDE] - had[1] == 2 && s.have[Sv::BONE] - had[2] == 2);
        say("and it is gone", G.herds->all.empty());
      }
      // every weapon by its own button: a blow from close by, a shot and a throw from some metres
      {
        static constexpr int WEAPON[] = { Sv::KNIFE,  Sv::SPEAR,      Sv::AXE,         Sv::PICK,       Sv::CLUB,     Sv::HAMMER,
                                          Sv::COPPER_AXE, Sv::COPPER_PICK, Sv::IRON_KNIFE, Sv::IRON_AXE, Sv::IRON_PICK, Sv::SWORD,
                                          Sv::IRON_SPEAR, Sv::BOW,     Sv::CROSSBOW,    Sv::SPEAR,      Sv::IRON_SPEAR };
        for (int w = 0; w < 17; w++) {
          const int item = WEAPON[w];
          const bool shot = item == Sv::BOW || item == Sv::CROSSBOW, thrown = w >= 15, melee = !shot && !thrown;
          G.herds->all.clear();
          s.shots.clear();
          run(70);  // the last blow is over
          G.herds->all.clear();
          const float far_ = melee ? 1.25f : thrown ? 6.f : 8.f;
          auto& d = put(Sv::A_DEER, far_, 1.5708f);
          s.hand = item;
          s.have[item] = std::max(s.have[item], 1);
          s.have[Sv::ARROW] = std::max(s.have[Sv::ARROW], 5);
          s.draw = 0;
          s.health = 1;
          Vec3 at = beasts::toWorld(d, { 0, 0.74f, 0.16f });
          at.y += shot ? (item == Sv::BOW ? 0.12f : 0.06f) : thrown ? 0.16f : 0.f;
          G.lookAt(G.eye, at);
          run(2);
          const float had = d.hp;
          for (int i = 0; i < (item == Sv::CROSSBOW ? 130 : item == Sv::BOW ? 70 : 2); i++) {
            (thrown ? in.right : in.left) = true;
            run(1);
          }
          in.left = in.right = false;
          run(45);
          const float took = G.herds->all.empty() ? had : had - G.herds->all[0].hp;
          char what[64];
          snprintf(what, sizeof what, "%s%s wounds a deer (%.0f of 100)", Sv::nameOf(item), thrown ? " thrown" : "", took);
          say(what, took >= 8);
        }
        s.shots.clear();
        G.pitch = 0;
      }
      // by hand
      G.herds->all.clear();
      G.pitch = -0.6f;
      auto& h = put(Sv::A_HARE, 1.6f, 1.5708f);
      const Vec3 to = beasts::toWorld(h, { 0, 0.17f, 0 });
      G.lookAt(G.eye, to);
      const bool struck = G.hitBeast(G.eye, G.fwd(), 2.6f, 16);
      say("a blow kills a hare", struck && G.herds->all[0].does >= Herds::DYING);
      // a wounded deer runs, leaves blood and grows slow
      G.herds->all.clear();
      G.herds->blood.clear();
      G.herds->still = false;
      openWay(16, 1.5f);
      auto& w = put(Sv::A_DEER, 10, 1.5708f);
      G.beastHurt(w, 36);
      float fast = 0;
      for (int i = 0; i < 6; i++) {
        watch(30);
        if (!G.herds->all.empty()) fast = std::max(fast, G.herds->all[0].speed);
      }
      note("  wounded: %.1f m/s, %d drops of blood\n", fast, (int)G.herds->blood.size());
      say("a wounded one flees slower and leaves a trail", fast > 1 && fast < 7 && G.herds->blood.size() > 5);
      if (!G.herds->blood.empty()) {
        const Vec3 p = G.herds->blood.front().p;
        G.eye.x = p.x - 1.2f;
        G.eye.z = p.z;
        G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
        G.lookAt(G.eye, p);
        run(10);
        pic(L"b_blood");
      }
      // the boar
      G.herds->all.clear();
      openWay(14, 1.0f);
      auto& b = put(Sv::A_BOAR, 10, 3.1416f);
      s.health = 1;
      G.beastHurt(b, 20);
      bool came = false;
      for (int i = 0; i < 12; i++) {
        watch(15);
        if (i == 4) pic(L"b_charge");
        came = came || s.health < 0.9f;
      }
      note("  health after the charge %.2f\n", s.health);
      say("a hurt boar charges and runs you down", came);
    }
    // ---- pictures: walking, running and feeding, near and far; a row of them standing in the open
    G.herds->all.clear();
    G.herds->lookIn = 1e9f;
    s.hand = -1;
    s.health = 1;
    G.pitch = 0;
    G.herds->still = true;
    // an open place for them: the flattest, barest meadow near a home of deer
    // below the woods nothing grows but grass
    {
      double near2 = -2;
      planet::D3 at = G.home[1];
      for (int i = 0; i < 40000; i++) {
        const double y = 1.6 * ((i + 0.5) / 40000 - 0.5), r = std::sqrt(1 - y * y), a = i * 2.399963;
        const planet::D3 q{ r * std::cos(a), y, r * std::sin(a) };
        const double h = planet::height(q, true), d = planet::dot(q, G.home[1]);
        if (h > 1.0 && h < 1.5 && d > near2 && planet::swamp(q, 99) < 0.05 && planet::grade(q) < 0.04 && planet::clime(q).cold < 0.1)
          near2 = d, at = q;
      }
      G.placeOn(at, G.home[0], 1.7);
      G.fly = false;
      run(150);
    }
    openWay(28, 4.0f);
    auto row = [&](int kind, float far_, const wchar_t* name) {
      const float H = kind == Sv::A_HARE ? 0.3f : kind == Sv::A_FOX ? 0.4f : kind == Sv::A_BOAR ? 0.7f : 1.1f;
      G.gallery.clear();
      const Vec3 c = ahead(far_);
      const Vec3 side = G.right();
      const float wide = kind == Sv::A_HARE ? 0.6f : kind == Sv::A_FOX ? 1.1f : 2.2f;
      int i = -1;
      for (float pose : { 0.3f, 2.3f, 4.4f }) {
        Vec3 p = G.add(c, side, wide * i++);
        p.y = G.groundAt(p.x, p.z);
        const float a = G.yaw + 1.5708f;
        G.gallery.push_back({ p, upright({ 0, 1, 0 }, { std::sin(a), 0, std::cos(a) }), kind, float(7 + 31 * i), pose, 0 });
      }
      G.lookAt(G.eye, { c.x, G.groundAt(c.x, c.z) + 0.6f * H, c.z });
      run(12);
      pic(name);
    };
    for (int k = 0; k < 5; k++) {
      const int kind = Sv::A_DEER + k;
      const float nearBy = kind == Sv::A_HARE ? 1.3f : kind == Sv::A_FOX ? 2.0f : kind == Sv::A_STAG ? 4.4f : 3.8f;
      row(kind, nearBy, (std::wstring(L"b_near") + std::to_wstring(k)).c_str());
      row(kind, 25, (std::wstring(L"b_far") + std::to_wstring(k)).c_str());
    }
    // close by, as you stand over one: from the side, from before and lying dead
    for (int k = 0; k < 6; k++) {
      const int kind = Sv::A_DEER + k;
      const float H = k == 2 ? 0.45f : k == 4 ? 0.6f : k == 3 ? 0.9f : k == 1 ? 1.8f : k == 5 ? 0.6f : 1.35f;
      int shot = 0;
      for (const auto& [turn, pose] : { std::pair{ 1.5708f, -1.5f }, std::pair{ 2.6f, k == 5 ? 0.f : 4.4f },
                                        std::pair{ 1.3f, k == 5 ? 0.f : 5.f } }) {
        G.gallery.clear();
        Vec3 p = ahead(0.4f + 1.5f * H);
        p.y = G.groundAt(p.x, p.z);
        const float a = G.yaw + turn + (pose >= 5 ? 0 : 0);
        G.gallery.push_back({ p, upright({ 0, 1, 0 }, { std::sin(a), 0, std::cos(a) }), kind, 12, pose, 0 });
        G.lookAt(G.eye, { p.x, p.y + 0.45f * H * (pose >= 5 ? 0.3f : 1.f), p.z });
        run(10);
        pic(L"b_close" + std::to_wstring(k) + L"_" + std::to_wstring(shot++));
      }
    }
    // what they cost: three deer close by
    G.gallery.clear();
    G.pitch = -0.1f;
    run(30);
    speed("no animals");
    row(Sv::A_DEER, 3.2f, L"b_cost");
    speed("three deer close by");
    G.gallery.clear();
  }
  if (wcsstr(GetCommandLineW(), L" forge")) {
    Survival& s = *G.surv;
    using Sv = Survival;
    auto press = [&](int k) {
      in.hit[k] = true;
      run(1);
      run(1);
    };
    run(60);
    say("a first goal is shown", G.goalWords() != nullptr && s.goal == 0);
    pic(L"f0_start");
    for (int i = 0; i < Sv::ITEMS; i++)
      if (!Sv::held(i)) s.have[i] = 12;
    s.have[Sv::KNIFE] = s.have[Sv::HAMMER] = 1;
    // the stations, put up in a row in front of you
    const Vec3 f0 = G.fwd();
    const float hx = G.eye.x + 6 * f0.x, hz = G.eye.z + 6 * f0.z;
    Sv::House h;
    h.n = G.W.chart.dir(hx, hz);
    h.y = (float)planet::height(h.n);
    s.houses.push_back(h);
    const int shapes[6][3] = { { Sv::B_FURNACE, 0, 0 },  { Sv::B_ANVIL, 1, 0 }, { Sv::B_WORKBENCH, -1, 0 },
                               { Sv::B_CHEST, 1, -1 },   { Sv::B_BED, -1, -1 }, { Sv::B_RACK, 0, -1 } };
    for (auto& k : shapes) s.pieces.push_back({ 0, k[0], k[1], k[2], 0, 0 });
    run(5);
    say("six stations, six keys", [&] {
      std::set<uint64_t> keys;
      for (auto& o : G.stations()) keys.insert(o.key);
      return keys.size() == 6;
    }());
    auto at = [&](int shape) {
      for (auto& o : G.stations())
        if (o.shape == shape) return o;
      return Game::Station{};
    };
    auto look = [&](Vec3 p, float back = 1.5f, float up = 0.55f) {
      G.eye.x = p.x;
      G.eye.z = p.z - back;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(8);
      G.lookAt(G.eye, { p.x, p.y + up, p.z });
      run(6);
    };
    auto go = [&](int shape) { look(at(shape).at); };
    auto wait = [&](float seconds, auto done) {
      int i = 0;
      for (; i < int(60 * seconds) && !done(); i++) run(1);
      return done();
    };

    // charcoal
    s.have[Sv::CHARCOAL] = 0;
    s.have[Sv::MEAT] = 0;
    {
      const float fx = G.eye.x + 1.5f, fz = G.eye.z + 1.5f;
      s.fires.push_back({ G.W.chart.dir(fx, fz), float(G.groundAt(fx, fz) + G.W.datum), 600 });
      look({ fx, G.groundAt(fx, fz), fz }, 1.6f, 0.2f);
      note("  at the fire: %s\n", G.prompt.c_str());
      press('E');
      say("a log goes into the fire", s.fires.back().logs == 1 && s.have[Sv::LOG] == 11);
      s.fires.back().cook = Game::CHAR_TIME - 0.5f;
      run(60);
      press('E');
      say("and comes out as charcoal", s.have[Sv::CHARCOAL] == 2);
    }

    // smelting
    s.have[Sv::CHARCOAL] = 12;
    s.have[Sv::COPPER] = s.have[Sv::IRON_BAR] = 0;
    s.have[Sv::IRON] = 0;
    s.have[Sv::COPPER_ORE] = 4;
    go(Sv::B_FURNACE);
    note("  at the furnace: %s\n", G.prompt.c_str());
    press('E');
    note("  at the furnace: %s\n", G.prompt.c_str());
    press('E');
    Sv::Furnace& fu = s.furnaces[at(Sv::B_FURNACE).key];
    say("ore and charcoal are in", fu.ores == 4 && s.have[Sv::COPPER_ORE] == 0 && fu.fuel + (fu.burn > 0) > 0);
    run(60 * 10);
    pic(L"f1_furnace");
    say("it gets hot", fu.heat > 0.8f && G.stationGlow(at(Sv::B_FURNACE).at) > 0.8f);
    wait(60, [&] { return fu.outs == 2; });
    note("  furnace: %d bars, %d ore, fuel %d, heat %.2f\n", fu.outs, fu.ores, fu.fuel, fu.heat);
    say("two copper bars", fu.outs == 2);
    go(Sv::B_FURNACE);
    pic(L"f2_bars");
    press('E');
    say("taken out", s.have[Sv::COPPER] == 2);
    s.have[Sv::IRON] = 4;
    press('E');
    press('E');
    fu.fuel += 3;  // the other charcoal
    wait(90, [&] { return fu.outs == 2; });
    press('E');
    say("iron bars", s.have[Sv::IRON_BAR] == 2);
    s.have[Sv::IRON_BAR] = 12;
    s.have[Sv::COPPER] = 12;

    // the bench and the page
    go(Sv::B_WORKBENCH);
    press('E');
    say("the bench opens the page", menuOpen);
    run(3);
    pic(L"f3_page");
    G.setMenu(false);
    run(3);
    auto make = [&](int item) {
      for (int i = 0; i < Sv::RECIPES; i++)
        if (Sv::BOOK[i].makes == item) {
          G.craft(i);
          break;
        }
    };
    s.have[Sv::COPPER_PICK] = 0;
    make(Sv::COPPER_PICK);
    in.left = false;
    wait(12, [&] { return s.making < 0; });
    say("a copper pickaxe at the bench", s.have[Sv::COPPER_PICK] == 1);

    // forging
    bool chill = false;  // the bar is let cool, to go back into the fire
    int reheated = 0;
    auto forge = [&](int item, const wchar_t* name) {
      go(Sv::B_ANVIL);
      s.hand = -1;
      make(item);
      run(2);
      if (s.work.shape < 0) return false;
      note("  on the anvil: shape %d, heat %.2f\n", s.work.shape, s.work.heat);
      if (s.work.heat < 0.5f) {
        go(Sv::B_FURNACE);
        press('E');
        wait(20, [&] { return !s.work.fire && s.work.heat > 0.9f; });
      }
      go(Sv::B_ANVIL);
      s.hand = Sv::HAMMER;
      int shots = 0, heats = 0, blows = 0;
      if (chill) s.work.heat = 0.1f;
      float was = s.work.progress;
      for (int i = 0; i < 60 * 80 && s.work.shape >= 0 && s.work.progress < 1; i++) {
        if (s.work.heat < 0.4f) {
          in.left = false;
          heats++;
          go(Sv::B_FURNACE);
          press('E');
          if (heats == 1) {
            run(30);
            pic(std::wstring(name) + L"_reheat");
          }
          wait(20, [&] { return !s.work.fire && s.work.heat > 0.9f; });
          go(Sv::B_ANVIL);
        }
        in.left = true;
        run(1);
        if (s.work.progress > was) {
          was = s.work.progress;
          blows++;
          if (shots < 3 && was > 0.3f * shots) {
            run(3);
            pic(std::wstring(name) + L"_" + std::to_wstring(++shots));
          }
        }
      }
      in.left = false;
      reheated = heats;
      note("  %d blows, heated %d times more; progress %.2f\n", blows, heats, s.work.progress);
      say("hammered into shape", s.work.progress >= 1);
      run(20);
      pic(std::wstring(name) + L"_quench");
      wait(5, [&] { return s.work.quench <= 0; });
      return true;
    };
    s.have[Sv::IRON_AXE] = s.have[Sv::SWORD] = s.have[Sv::NAILS] = 0;
    say("forging begins", forge(Sv::IRON_AXE, L"f4_axe"));
    say("waits for its handle", s.work.shape >= 0 && s.have[Sv::IRON_AXE] == 0);
    go(Sv::B_ANVIL);
    note("  at the anvil: %s\n", G.prompt.c_str());
    press('E');
    say("the handle is carved", s.making >= 0 && Sv::BOOK[s.making].makes == Sv::HANDLE);
    for (int i = 0; i < 700 && s.making >= 0; i++) {
      in.left = true;
      if (i == 200) pic(L"f5_handle");
      run(1);
    }
    in.left = false;
    say("an iron axe", s.have[Sv::IRON_AXE] == 1 && s.hand == Sv::IRON_AXE && s.work.shape < 0);
    run(10);
    pic(L"f6_axe");
    chill = true;
    forge(Sv::NAILS, L"f7_nails");
    say("a cold bar goes back into the furnace and comes out hot", reheated > 0);
    say("eight nails, no handle", s.have[Sv::NAILS] == 8 && s.work.shape < 0);
    // a mark in the grip
    s.have[Sv::SWORD] = 1;
    s.hand = Sv::SWORD;
    run(3);
    press('C');
    for (int i = 0; i < 700 && s.making >= 0; i++) {
      in.left = true;
      if (i == 380) pic(L"f8_notch");
      run(1);
    }
    in.left = false;
    say("a mark in the grip", s.notch[Sv::SWORD] == 1);

    // rack, chest, bed, lantern
    s.have[Sv::HIDE] = 2;
    s.have[Sv::LEATHER] = 0;
    s.hand = -1;
    go(Sv::B_RACK);
    press('E');
    Sv::Rack& r = s.racks[at(Sv::B_RACK).key];
    say("hides on the rack", r.hides == 2);
    r.t = Game::RACK_TIME - 0.5f;
    run(60);
    pic(L"f9_rack");
    press('E');
    say("leather", s.have[Sv::LEATHER] == 2);
    go(Sv::B_CHEST);
    press('E');
    say("the chest opens", menuOpen && s.openChest);
    s.chests[s.openChest][Sv::STONE] = 7;
    run(3);
    pic(L"f10_chest");
    G.setMenu(false);
    run(3);
    go(Sv::B_BED);
    G.sunAngle = 4.6f;
    run(30);
    s.have[Sv::LANTERN] = 1;
    s.have[Sv::CHARCOAL] = 3;
    s.hand = Sv::LANTERN;
    run(20);
    pic(L"f11_lantern");
    say("the lantern burns", s.lantern() && s.have[Sv::CHARCOAL] == 2 && !s.lit());
    s.hand = -1;
    run(3);
    press('E');
    say("slept to the morning, in your own bed", G.sunUp(G.sunAngle) > 0.2f && planet::dot(s.bed, s.bed) > 0.5);

    // clay at the river
    {
      s.have[Sv::CLAY] = 0;
      bool found = false;
      const float ex = G.eye.x, ez = G.eye.z;
      for (float rr = 3; rr < 80 && !found; rr += 1)
        for (float a = 0; a < 6.28f && !found; a += 0.15f) {
          const float x = ex + rr * std::sin(a), z = ez + rr * std::cos(a);
          const planet::D3 n = G.W.chart.dir(x, z);
          planet::D3 g;
          const double y = planet::height(n), v = planet::noise(21, n, &g);
          if (y < 0.2 || y > 1.2 || planet::riverGate(n) < 0.6 ||
              std::fabs(v) * planet::R / std::max(std::sqrt(planet::dot(g, g)), 1.0) > 8)
            continue;
          G.eye = { x, G.groundAt(x, z) + 1.6f, z };
          G.pitch = -1.15f;
          run(20);
          found = G.prompt == "E  dig clay";
        }
      press('E');
      pic(L"f12_clay");
      say("clay from the river bank", s.have[Sv::CLAY] == 1);
    }

    // a page at a camp
    {
      const Sv::Site* camp = nullptr;
      for (int f = 0; f < 6; f++)
        for (int i = 0; i < Sv::LARGE; i++)
          for (int j = 0; j < Sv::LARGE; j++) {
            const Sv::Site& q = s.siteAt(f, i, j);
            if (q.what == Sv::CAMP && (!camp || planet::dot(q.n, G.home[1]) > planet::dot(camp->n, G.home[1]))) camp = &q;
          }
      if (camp) {
        G.placeOn(camp->n, G.home[0], 1.7);
        run(60);
        say("a page lies at the camp", !G.pageSpots.empty());
        if (!G.pageSpots.empty()) {
          const Vec3 p = G.pageSpots[0].second;
          look(p, 1.4f, 0);
          pic(L"f13_page");
          press('E');
          say("read into the journal", s.pages == 1 && menuOpen && menuPage == Game::JOURNALPAGE);
          run(3);
          pic(L"f14_journal");
          G.setMenu(false);
          run(3);
        }
      }
    }

    // what flies off the anvil, in the air where it can be seen
    G.placeOn(G.home[1], G.home[0], 1.7);
    G.pitch = -0.2f;
    s.hand = -1;
    run(30);
    G.sparks(G.add(G.eye, G.fwd(), 0.8f), 40, false);
    G.sparks(G.add(G.add(G.eye, G.fwd(), 0.9f), { 0.2f, -0.1f, 0 }), 12, true);
    run(5);
    pic(L"f15_sparks");
    // saved and read again, with something left in every station
    s.work.shape = 3;
    s.work.progress = 0.5f;
    s.furnaces.begin()->second.ores = 2;
    s.furnaces.begin()->second.ore = Sv::IRON;
    const std::wstring file = docs + L"\\survival_test.txt";
    s.save(file);
    Survival again;
    say("it can be saved and read", again.load(file) && !memcmp(again.have, s.have, sizeof s.have) &&
                                        again.pieces.size() == s.pieces.size() && again.furnaces.size() == s.furnaces.size() &&
                                        again.chests.size() == s.chests.size() && again.pages == s.pages &&
                                        again.work.shape == 3 && again.notch[Sv::SWORD] == 1 && again.fires.size() == s.fires.size());
    DeleteFileW(file.c_str());
    // an old save, without any of the new keys
    FILE* o = _wfopen(file.c_str(), L"w");
    fprintf(o, "survival 1\nbody 0.5 0.5 0.5 100 10\nhand -1\nhave 0 3\nfire 1 0 0 2 100\n");
    fclose(o);
    Survival old;
    say("an old save still loads", old.load(file) && old.have[0] == 3 && old.fires.size() == 1 && !old.pages);
    DeleteFileW(file.c_str());
  }
  if (wcsstr(GetCommandLineW(), L" fish")) {
    Survival& s = *G.surv;
    using Sv = Survival;
    run(30);
    // the nearest water one can fish in
    float bx = 0, bz = 0, near_ = 1e9f;
    for (int i = 0; i < 200; i++)
      for (int j = 0; j < 72; j++) {
        const float a = j * 0.0873f, r = 1.f + i, x = G.eye.x + r * std::sin(a), z = G.eye.z + r * std::cos(a);
        if (r < near_ && planet::height(G.W.chart.dir(x, z)) < -0.9) near_ = r, bx = x, bz = z;
      }
    note("  water %.0f m away\n", near_);
    if (near_ < 1e8f) {
      const float dx = (G.eye.x - bx) / near_, dz = (G.eye.z - bz) / near_;
      float back = 0;
      while (back < 30 && planet::height(G.W.chart.dir(bx + dx * back, bz + dz * back)) < 0.15) back += 0.25f;
      G.eye.x = bx + dx * back;
      G.eye.z = bz + dz * back;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(20);
      G.lookAt(G.eye, { bx - 2 * dx, float(-G.W.datum), bz - 2 * dz });
      run(180);
      note("  %d fish, %.1f m from the bank\n", (int)s.fish.size(), back);
      say("fish live there", !s.fish.empty());
      s.have[Sv::ROD] = 1;
      s.hand = Sv::ROD;
      run(5);
      in.left = true;
      run(1);
      in.left = false;
      run(40);
      say("the float is out", s.cast);
      pic(L"f1_fishing");
      const int had = s.have[Sv::MEAT];
      int waited = 0;
      for (; waited < 60 * 45 && !s.bites && s.cast; waited++) run(1);
      note("  it bit after %.0f s\n", waited / 60.f);
      if (s.bites) {
        in.left = true;
        run(1);
        in.left = false;
        run(1);
      }
      say("a fish on the bank", s.have[Sv::MEAT] > had);
      // and with the spear
      if (!s.fish.empty()) {
        G.lookAt(G.eye, s.fish[0].p);
        run(3);
        pic(L"f2_fish");
      }
      const float thirst = s.drink = 0.3f;
      G.pitch = -0.9f;
      run(2);
      in.hit['E'] = true;
      run(2);
      note("  water %.2f\n", s.drink);
      say("you can drink", s.drink > thirst);
    }
  }
  if (wcsstr(GetCommandLineW(), L" sites") || wcsstr(GetCommandLineW(), L" cave")) {
    // the nearest place of each kind
    Survival& s = *G.surv;
    using Sv = Survival;
    int count[4] = {};
    const Sv::Site* best[4] = {};
    for (int f = 0; f < 6; f++)
      for (int i = 0; i < Sv::LARGE; i++)
        for (int j = 0; j < Sv::LARGE; j++) {
          const Sv::Site& q = s.siteAt(f, i, j);
          count[q.what]++;
          if (q.what && (!best[q.what] || planet::dot(q.n, G.home[1]) > planet::dot(best[q.what]->n, G.home[1])))
            best[q.what] = &q;
        }
    note("  ruins %d, camps %d, caves %d on the whole planet\n", count[Sv::RUIN], count[Sv::CAMP], count[Sv::CAVE]);
    auto visit = [&](const Sv::Site& q, float far_, const wchar_t* name) {
      const Vec3 p = G.localOf(q.n, q.y);
      G.placeOn(q.n, G.home[0], 1.7);
      run(5);
      Vec3 at;
      Quat turn;
      G.poseOf(q.parts[0], at, turn);
      const Vec3 z = turn.turn({ 0, 0, 1 });
      G.eye.x += far_ * z.x + 0.35f * far_ * z.z;
      G.eye.z += far_ * z.z - 0.35f * far_ * z.x;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(50);
      G.poseOf(q.parts[0], at, turn);
      G.lookAt(G.eye, { at.x, at.y + 0.9f, at.z });
      run(30);
      pic(name);
      (void)p;
      speed("there");
      passes();
    };
    if (wcsstr(GetCommandLineW(), L" sites")) {
      if (best[Sv::RUIN]) visit(*best[Sv::RUIN], 7, L"s1_ruin");
      if (best[Sv::CAMP]) visit(*best[Sv::CAMP], 6, L"s2_camp");
    }
    if (wcsstr(GetCommandLineW(), L" mouths")) {
      // the nearest way into a cave of each of the three forms, from far and near, and what it costs to draw
      const Sv::Site* of[3] = {};
      for (int f = 0; f < 6; f++)
        for (int i = 0; i < Sv::LARGE; i++)
          for (int j = 0; j < Sv::LARGE; j++) {
            const Sv::Site& q = s.siteAt(f, i, j);
            if (q.what != Sv::CAVE) continue;
            const int k = int(q.parts[0].seed) % 3;
            if (!of[k] || planet::dot(q.n, G.home[1]) > planet::dot(of[k]->n, G.home[1])) of[k] = &q;
          }
      for (int k = 0; k < 3; k++) {
        if (!of[k]) continue;
        note("  form %d, the ground falls %.2f there\n", k, std::hypot(of[k]->parts[0].lean[0], of[k]->parts[0].lean[1]));
        visit(*of[k], 15, (L"m" + std::to_wstring(k) + L"_a").c_str());
        visit(*of[k], 7.5f, (L"m" + std::to_wstring(k) + L"_b").c_str());
        Vec3 at;
        Quat turn;
        G.poseOf(of[k]->parts[0], at, turn);
        const Vec3 z = turn.turn({ 0, 0, 1 });
        G.eye.x = at.x + 4.2f * z.x, G.eye.z = at.z + 4.2f * z.z;
        G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
        G.lookAt(G.eye, { at.x, at.y + 1.3f, at.z });
        run(40);
        pic((L"m" + std::to_wstring(k) + L"_c").c_str());
        speed("before the mouth");
        const uint64_t mouth = of[k]->parts[0].id;
        s.taken[mouth] = s.lived;
        run(10);
        speed("without the mouth");
        s.taken.erase(mouth);
        G.beach.only = ~2u;
        run(10);
        speed("without things");
        G.beach.only = ~0u;
        // and in: walking at it from in front
        G.eye.x = at.x + 4.2f * z.x, G.eye.z = at.z + 4.2f * z.z;
        G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
        G.lookAt(G.eye, { at.x, at.y + 1, at.z });
        run(20);
        const double t0 = now();
        while (s.caveReady != 2 && now() - t0 < 10) run(1);
        in.key['W'] = true;
        for (int i = 0; i < 600 && !s.inCave; i++) run(1);
        in.key['W'] = false;
        const std::string what = "walking into form " + std::to_string(k) + " leads into the cave";
        say(what.c_str(), s.inCave);
        if (s.inCave) {
          run(20);
          pic((L"m" + std::to_wstring(k) + L"_in").c_str());
          G.leaveCave();
          run(20);
        }
      }
    }
    if (best[Sv::CAVE] && wcsstr(GetCommandLineW(), L" cave")) {
      const Sv::Site& q = *best[Sv::CAVE];
      visit(q, 7, L"c1_mouth");
      const double t0 = now();
      while (s.caveReady != 2 && now() - t0 < 10) run(1);
      note("  the cave was ready after %.2f s more\n", now() - t0);
      Vec3 at;
      Quat turn;
      G.poseOf(q.parts[0], at, turn);
      const Vec3 z = turn.turn({ 0, 0, 1 });
      G.eye.x = at.x + 2.4f * z.x;
      G.eye.z = at.z + 2.4f * z.z;
      G.lookAt(G.eye, { at.x, at.y + 1, at.z });
      in.key['W'] = true;
      for (int i = 0; i < 240 && !s.inCave; i++) run(1);
      in.key['W'] = false;
      say("walking into the hole leads into the cave", s.inCave);
      if (s.inCave) {
        s.have[Sv::TORCH] = 2;
        s.have[Sv::PICK] = 1;
        s.hand = Sv::TORCH;
        run(40);
        pic(L"c2_way_in");
        // along the way in, by whichever side is open
        auto walk = [&](int n) {
          for (int i = 0; i < n; i++) {
            const cave::V c = s.cave_.corner;
            float far_ = -1, a = G.yaw;
            for (int k = -4; k <= 4; k++) {
              float t = 12;
              cave::V nn;
              const float y = G.yaw + k * 0.22f;
              if (!s.cave_.ray({ s.caveEye.x - c.x, s.caveEye.y - 0.3f - c.y, s.caveEye.z - c.z },
                               { std::sin(y), 0, std::cos(y) }, 12, t, nn))
                t = 12;
              if (t - 0.5f * std::abs(k) > far_) {
                far_ = t - 0.5f * std::abs(k);
                a = y;
              }
            }
            G.yaw += std::clamp(a - G.yaw, -0.03f, 0.03f);
            in.key['W'] = true;
            run(1);
          }
          in.key['W'] = false;
          run(4);
        };
        const Vec3 e0 = s.caveEye;
        walk(420);
        note("  walked %.1f m into the cave\n", std::hypot(s.caveEye.x - e0.x, s.caveEye.z - e0.z));
        pic(L"c3_inside");
        speed("in the cave");
        walk(420);
        pic(L"c4_deeper");
        speed("deeper");
        passes();
        {
          // round the things worth seeing: each vein, the hole in the roof, the camp, the water
          const cave::V c = s.cave_.corner;
          const Vec3 was = s.caveEye;
          const float yaw0 = G.yaw, pitch0 = G.pitch;
          auto stand = [&](cave::V from, cave::V to, const std::wstring& name) {
            s.caveEye = { from.x + c.x, from.y + c.y + 0.3f, from.z + c.z };
            G.lookAt(s.caveEye, { to.x + c.x, to.y + c.y, to.z + c.z });
            s.cave_.adapt = 0, s.cave_.head(), s.cave_.dirty = true;
            run(30);
            pic(name);
          };
          static const char* const ROCK[cave::ROCKS] = { "",     "",     "",        "",     "coal",
                                                         "iron", "",     "crystal", "",     "copper" };
          int n = 0;
          for (const cave::Cave::Vein& v : s.cave_.veins) {
            // two metres short of the wall
            const cave::V d = v.from - v.at;
            const float l = std::max(cave::length(d), 1e-3f);
            stand(v.at + d * (std::min(2.2f, l) / l), v.at, L"v" + std::to_wstring(n++) + L"_" + std::wstring(ROCK[v.rock], ROCK[v.rock] + strlen(ROCK[v.rock])));
          }
          float ore[cave::ROCKS];
          s.cave_.ore(ore);
          note("  lumps in the walls: copper %.1f, coal %.1f, iron %.1f, crystal %.1f\n", ore[cave::COPPER], ore[cave::COAL],
               ore[cave::IRON], ore[cave::CRYSTAL]);
          // each pick at the veins: what comes off them
          auto swing = [&](int rock, int pick, int item) {
            int got_ = 0;
            for (const cave::Cave::Vein& v : s.cave_.veins) {
              if (v.rock != rock || got_) continue;
              const cave::V d = v.from - v.at;
              stand(v.at + d * (1.3f / std::max(cave::length(d), 1e-3f)), v.at, L"tier");
              s.have[pick] = 1;
              s.hand = pick;
              auto held_ = [&] {
                int n_ = s.have[item];
                for (const Sv::Lump& o : s.lumps) n_ += o.item == item;
                return n_;
              };
              const int was = held_();
              for (int i = 0; i < 10 * 36; i++) {
                G.lookAt(s.caveEye, { v.at.x + c.x, v.at.y + c.y, v.at.z + c.z });
                in.left = true;
                in.key['W'] = i % 72 < 8;
                run(1);
              }
              in.left = false, in.key['W'] = false;
              run(40);
              got_ = held_() - was;
            }
            note("  %s on %s: %d\n", pick == Sv::PICK ? "stone pick" : "copper pick", rock == cave::COPPER ? "copper" : "iron", got_);
            return got_;
          };
          say("the stone pick gets copper", swing(cave::COPPER, Sv::PICK, Sv::COPPER_ORE) > 0);
          say("the stone pick gets no iron", swing(cave::IRON, Sv::PICK, Sv::IRON) == 0);
          say("the copper pick gets iron", swing(cave::IRON, Sv::COPPER_PICK, Sv::IRON) > 0);
          s.have[Sv::COPPER_PICK] = 0;
          s.hand = Sv::TORCH;
          const cave::V sky{ s.cave_.sky[0], s.cave_.veins[1].from.y, s.cave_.sky[1] };
          stand({ sky.x - 5.0f, sky.y, sky.z + 1.5f }, { sky.x, sky.y + 0.6f, sky.z }, L"c7_hall");
          speed("the hall");
          stand({ sky.x - 2.5f, sky.y, sky.z + 1.0f }, { sky.x, sky.y + 6, sky.z }, L"c8_roof");
          const cave::Prop& camp = s.cave_.camp[0];
          stand({ camp.x + 2.6f, camp.y + 1.3f, camp.z - 1.8f }, { camp.x, camp.y + 0.2f, camp.z + 0.3f }, L"c9_camp");
          s.caveEye = was, G.yaw = yaw0, G.pitch = pitch0;
          run(5);
        }
        // the pickaxe
        s.hand = Sv::PICK;
        G.pitch = -0.2f;
        const size_t e = s.cave_.edits().size();
        const int stone = s.have[Sv::STONE];
        auto ahead = [&] {
          const cave::V c = s.cave_.corner;
          const Vec3 d = G.fwd();
          float t = 9;
          cave::V nn;
          return s.cave_.ray({ s.caveEye.x - c.x, s.caveEye.y - c.y, s.caveEye.z - c.z }, { d.x, d.y, d.z }, 9, t, nn) ? t : 9.f;
        };
        for (int i = 0; i < 400 && ahead() > 1.5f; i++) {
          in.key['W'] = true;
          run(1);
        }
        in.key['W'] = false;
        note("  rock %.2f m ahead\n", ahead());
        for (int i = 0; i < 14 * 36; i++) {
          in.left = true;
          in.key['W'] = ahead() > 1.6f;
          run(1);
        }
        in.key['W'] = false;
        in.left = false;
        // a step back from the face, at rest: what was broken, not the swing
        in.key['S'] = true;
        run(20);
        in.key['S'] = false;
        run(60);
        pic(L"c5_dig");
        note("  %d blows into the rock, %d lumps broke off, %d stones in the bag\n", int(s.cave_.edits().size() - e) / 2,
             (int)s.lumps.size(), s.have[Sv::STONE] - stone);
        say("the pickaxe breaks rock", s.cave_.edits().size() > e);
        G.leaveCave();
        run(30);
        say("out again, on the ground", !s.inCave && std::fabs(G.eye.y - 1.6f - G.groundAt(G.eye.x, G.eye.z)) < 0.6f);
        pic(L"c6_out");
      }
    }
  }
  return log;
}
