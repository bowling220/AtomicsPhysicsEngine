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
    note("  %-28s %5.1f ms a frame, %.0f fps | gpu before %.1f steps %.1f after %.1f draw %.1f picture %.1f, scale %.2f\n", n, ms, 1000 / ms,
         ctx.ms[0], ctx.ms[1], ctx.ms[2], ctx.ms[3], ctx.ms[4], float(ctx.low.width) / ctx.size.width);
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
  // sheet KIND:far[:pose[:glow]] ...: one picture of each thing, a little from the side and above, its middle in the middle:
  // docs\survival_s<number>.png
  if (const wchar_t* w = wcsstr(GetCommandLineW(), L" sheet")) {
    G.surv->hand = -1;
    G.fly = true;
    G.vel = {};
    const Vec3 eye0 = G.add(G.eye, { 0, 0.8f, 0 });
    std::wistringstream words(w + 6);
    int n = 0;
    for (std::wstring one; words >> one;) {
      int kind = 0;
      float pose = 0, glow = 0, far_ = 2, up = 0;
      if (swscanf(one.c_str(), L"%d:%f:%f:%f:%f", &kind, &far_, &up, &pose, &glow) < 2) break;
      G.eye = eye0;
      G.pitch = -0.32f;
      const Vec3 f = G.fwd();
      Vec3 p = G.add(eye0, f, far_);
      p.y -= up;
      const float a = std::atan2(-f.x, -f.z) - 0.55f;
      G.gallery = { { p, upright({ 0, 1, 0 }, { std::sin(a), 0, std::cos(a) }), kind, 7, pose, glow } };
      run(n ? 9 : 40);
      pic(L"s" + std::to_wstring(100 + n++).substr(1));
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
  if (wcsstr(GetCommandLineW(), L" creative")) {
    Survival& s = *G.surv;
    const std::wstring file = docs + L"\\..\\saves\\creative_test.txt";
    auto tap = [&](int key) {
      in.hit[key] = true;
      run(1);
    };
    std::fill(s.have, s.have + Survival::ITEMS, 0);
    s.have[Survival::STICK] = 3, s.have[Survival::KNIFE] = 1;
    s.food = 0.4f;
    set_.v[Settings::CREATIVE] = 1;
    run(3);
    bool all = true, makes = true, tools = true;
    for (int i = 0; i < Survival::ITEMS; i++) all = all && s.have[i] > 0;
    for (const auto& r : Survival::BOOK) makes = makes && s.can(r);
    say("you have everything and can make everything", all && makes);
    for (int i = 0; i < Survival::ITEMS; i++)
      if (Survival::held(i)) s.hand = i, run(2), tools = tools && s.hand == i;
    say("every tool can be held", tools);
    s.hand = Survival::IRON_AXE;
    G.hurt(5, "Test");
    say("nothing hurts, and you are not hungry", s.health == 1 && s.food > 0.99f);
    run(60);
    pic(L"cr1_ground");
    s.save(file);
    Survival back;
    back.load(file);
    say("the save keeps your own things", back.have[Survival::STICK] == 3 && back.have[Survival::KNIFE] == 1 && !back.have[Survival::IRON_AXE]);
    _wremove(file.c_str());
    G.fly = false;
    testing = false;  // as it is played
    tap(VK_SPACE), run(4), tap(VK_SPACE);
    const bool flew = G.fly;
    in.key[VK_SPACE] = true;
    run(90);
    in.key[VK_SPACE] = false;
    const float high = G.eye.y - G.groundAt(G.eye.x, G.eye.z);
    note("  flying %.1f m up\n", high);
    pic(L"cr2_flying");
    tap('F');
    run(150);
    const float low = G.eye.y - G.groundAt(G.eye.x, G.eye.z);
    testing = true;
    say("Space twice flies, F lands", flew && high > 4 && !G.fly && low < 2.2f);
    menuOpen = true, menuPage = Settings::CHEATS;
    run(20);
    pic(L"cr3_page");
    menuPage = Settings::POWERPAGE;
    run(20);
    pic(L"cr4_make");
    menuOpen = false;
    set_.v[Settings::CREATIVE] = 0;
    run(3);
    int n = 0;
    for (int i = 0; i < Survival::ITEMS; i++) n += s.have[i];
    say("turned off, you have your own things again", n == 4 && s.have[Survival::STICK] == 3 && s.hand < 0);
    run(400);
    G.hurt(0.3f, "Test");
    say("and can be hurt again", s.health < 0.9f);
    const bool wasOff = !G.fly;
    G.fly = false, testing = false;
    tap(VK_SPACE), run(4), tap(VK_SPACE);
    testing = true;
    say("and cannot fly", wasOff && !G.fly);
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
    in.left = true;  // once, as the window tells it: a button that is held stays held
    run(70);
    say("a held button draws the bow", s.draw > 0.95f);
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
        if (Sv::BOOK[i].makes == what) G.craft(i);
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
    if (wcsstr(GetCommandLineW(), L" chase")) {  // run at each kind five times, from another side each time
      static constexpr const char* WHAT[] = { "grazes", "stands", "walks", "flees", "charges", "dies", "is dead" };
      for (int k : { 4, 1, 0, 2, 3 }) {
        int far5 = 0, tries = 0;
        for (int round = 0; round < 5 && near_[k] > -1; round++) {
          const int kind = Sv::A_DEER + k;
          s.health = 1;
          goTo(best[k], 40);
          G.herds->still = false;
          Vec3 last;
          bool any_ = false;
          for (const auto& a : G.herds->all)
            if (a.kind == kind && !any_) last = a.p, any_ = true;
          if (!any_) continue;
          const float turn = round * 1.2566f;
          G.eye.x = last.x - 9 * std::sin(turn);
          G.eye.z = last.z - 9 * std::cos(turn);
          G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
          std::string trace;
          float after = 0;
          bool charged = false;
          for (int i = 0; i < 48; i++) {
            in.key['W'] = in.key[VK_SHIFT] = i < 12;
            G.lookAt(G.eye, i < 12 ? last : G.add(G.eye, G.fwd(), 5));
            watch(5);
            const BeastAnimal* b = nullptr;
            for (const auto& a : G.herds->all)
              if (a.kind == kind && (!b || flat_(a.p, last) < flat_(b->p, last))) b = &a;
            if (!b) break;
            last = b->p, after = flat_(last, G.eye), charged = charged || b->does == Herds::CHARGE;
            char t[60];
            snprintf(t, sizeof t, " %s %.0f m %.1f/s;", WHAT[b->does], after, b->speed);
            if (i % 6 == 5) trace += t;
          }
          in.key['W'] = in.key[VK_SHIFT] = false;
          tries++;
          far5 += after > (kind == Sv::A_BOAR ? 12 : 18) || charged;
          note("  %s %d:%s\n", NAME[k], round, trace.c_str());
        }
        char what[80];
        snprintf(what, sizeof what, "%s: gets away %d of %d times", NAME[k], far5, tries);
        say(what, tries && far5 >= tries - 1);
      }
      return log;
    }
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
      const Vec3 at = one->p;
      Vec3 last = at;  // it is known by its place: its seed changes with what it does
      G.eye.x = at.x - 9;
      G.eye.z = at.z;
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      G.lookAt(G.eye, at);
      float before = 9, after = 0, fast = 0;
      bool charged = false;
      for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 6; j++) {
          // run for the first second: who stands still behind an animal is not noticed
          in.key['W'] = in.key[VK_SHIFT] = i < 2;
          watch(5);
          const BeastAnimal* near_ = nullptr;
          for (const auto& a : G.herds->all)
            if (a.kind == kind && (!near_ || flat_(a.p, last) < flat_(near_->p, last))) near_ = &a;
          if (!near_) break;
          last = near_->p;
          after = flat_(last, G.eye), fast = std::max(fast, near_->speed), charged = charged || near_->does == Herds::CHARGE;
        }
      }
      in.key['W'] = in.key[VK_SHIFT] = false;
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
    // many times, turn about: the card's pace wanders more than the animals cost, so the middle one of the differences counts
    {
      auto timed = [&] {
        vkDeviceWaitIdle(ctx.dev);
        const double t0 = now();
        run(40);
        vkDeviceWaitIdle(ctx.dev);
        return std::pair{ (now() - t0) * 1000 / 40, (double)ctx.ms[3] };
      };
      std::vector<double> frame, draw;
      for (int again = 0; again < 10; again++) {
        row(Sv::A_DEER, 3.2f, again ? L"b_cost_again" : L"b_cost");
        const auto with_ = timed();
        G.gallery.clear();  // the same view without them
        run(8);
        const auto without = timed();
        frame.push_back(with_.first - without.first);
        draw.push_back(with_.second - without.second);
      }
      std::sort(frame.begin(), frame.end());
      std::sort(draw.begin(), draw.end());
      note("  three deer close by cost %.1f ms a frame (draw pass %.1f), middle of ten; from %.1f to %.1f\n",
           (frame[4] + frame[5]) / 2, (draw[4] + draw[5]) / 2, frame[1], frame[8]);
    }
    G.gallery.clear();
  }
  // the crafting screen, worked with the mouse as a player does: docs\survival_k<n>.png
  if (wcsstr(GetCommandLineW(), L" craftui")) {
    Survival& s = *G.surv;
    using Sv = Survival;
    auto& o = G.craft_;
    auto press = [&](int k) {
      in.hit[k] = true;
      run(2);
    };
    auto hot = [&](int what, int which) -> const Game::CraftScreen::Hot* {
      for (auto& h : o.hot)
        if (h.what == what && h.which == which) return &h;
      return nullptr;
    };
    auto point = [&](int what, int which) {
      const auto* h = hot(what, which);
      if (!h) return false;
      ui.px = int((h->x + h->w / 2) * ui.scale);
      ui.py = int((h->y + h->h / 2) * ui.scale);
      run(1);
      return true;
    };
    auto click = [&](int what, int which) {
      if (!point(what, which)) return false;
      ui.mPressed = ui.mDown = true;
      run(1);
      ui.mDown = false;
      ui.mReleased = true;
      run(1);
      return true;
    };
    auto away = [&] {
      ui.px = ui.py = 2;
      run(1);
    };
    auto recipe = [&](int makes) {
      for (int i = 0; i < Sv::RECIPES; i++)
        if (Sv::BOOK[i].makes == makes && Sv::BOOK[i].where != Sv::JOB) return i;
      return -1;
    };
    auto until = [&](float seconds, auto done) {
      for (int i = 0; i < int(60 * seconds) && !done(); i++) run(1);
      return done();
    };
    // the window: so many dots inside its frame
    HWND parent = GetAncestor(hwnd, GA_ROOT);
    RECT full, in_;
    GetWindowRect(parent, &full);
    auto size = [&](int w, int h) {
      RECT o_;
      GetWindowRect(parent, &o_);
      GetClientRect(parent, &in_);
      SetWindowPos(parent, nullptr, 0, 0, w + (o_.right - o_.left) - in_.right, h + (o_.bottom - o_.top) - in_.bottom,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
      run(20);
    };
    size(1920, 1080);
    // the pictures of the things are made while you play
    const double t0 = now();
    until(60, [&] { return G.beach.crafting.made >= (int)G.beach.crafting.things.size(); });
    note("  %d of %d pictures after %.1f s\n", G.beach.crafting.made, (int)G.beach.crafting.things.size(), now() - t0);
    say("all pictures are made", G.beach.crafting.made > 40 && G.beach.crafting.made == (int)G.beach.crafting.things.size());
    G.pitch = -0.1f;
    run(30);
    speed("the world alone");

    // nothing in the bag
    for (int i = 0; i < Sv::ITEMS; i++) s.have[i] = 0;
    s.hand = -1;
    press(VK_TAB);
    say("Tab opens it", menuOpen && menuPage == Settings::POWERPAGE && !o.hot.empty());
    until(5, [&] { return !G.beach.crafting.fresh; });
    run(3);
    away();
    pic(L"k0_empty");
    speed("with the screen open");
    {  // what making the board costs: once a frame here, else only when its size or the station changes
      double t[2];
      for (int k = 0; k < 2; k++) {
        vkDeviceWaitIdle(ctx.dev);
        const double t1 = now();
        for (int i = 0; i < 40; i++) {
          G.beach.crafting.fresh = k == 1;
          run(1);
        }
        vkDeviceWaitIdle(ctx.dev);
        t[k] = (now() - t1) * 1000 / 40;
      }
      note("  making the board: %.1f ms, once (%d x %d dots)\n", t[1] - t[0], G.beach.crafting.wide, G.beach.crafting.high);
    }
    const int rope = recipe(Sv::ROPE), knife = recipe(Sv::KNIFE);
    {
      click('r', knife);
      say("a click chooses a recipe", o.chosen == knife);
      const auto before = std::vector<int>(s.have, s.have + Sv::ITEMS);
      click('m', 0);
      click('b', 0);
      click('b', 1);
      in.hit[VK_RETURN] = true;
      run(30);
      say("what cannot be made does nothing", menuOpen && s.making < 0 && before == std::vector<int>(s.have, s.have + Sv::ITEMS));
      away();
      pic(L"k1_lacking");
    }

    // some of everything
    const std::pair<int, int> SOME[] = { { Sv::STICK, 14 }, { Sv::STONE, 7 },  { Sv::FLINT, 3 }, { Sv::FIBRE, 23 }, { Sv::LOG, 6 },
                                         { Sv::KNIFE, 1 },  { Sv::AXE, 1 },    { Sv::MEAT, 2 },  { Sv::FEATHER, 5 }, { Sv::HIDE, 3 },
                                         { Sv::TORCH, 2 },  { Sv::CHARCOAL, 4 } };
    for (auto [i, n] : SOME) s.have[i] = n;
    run(2);
    click('r', rope);
    away();
    pic(L"k2_mixed");
    {
      const Sv::Recipe& r = Sv::BOOK[rope];
      const int item = r.of[0].item, cost = r.of[0].n, a = s.have[item], got = s.have[Sv::ROPE];
      click('m', 0);
      say("a click on the result begins it", s.making == rope && menuOpen);
      until(12, [&] { return s.making < 0; });
      say("one is made and paid for", s.have[Sv::ROPE] == got + r.n && s.have[item] == a - cost);
      const int b1 = s.have[item], most = b1 / cost;
      o.shift = true;
      click('m', 0);
      o.shift = false;
      until(60, [&] { return s.making < 0 && !o.more; });
      note("  with Shift: %d more, %d of %d left\n", (s.have[Sv::ROPE] - got) / r.n - 1, s.have[item], b1);
      say("with Shift as many as can be", s.have[Sv::ROPE] == got + r.n * (1 + most) && s.have[item] == b1 - most * cost);
      s.have[item] += cost;
      in.hit[VK_RETURN] = true;
      run(2);
      say("Enter makes one as well", s.making == rope);
      until(12, [&] { return s.making < 0; });
    }
    // lay two things down
    for (auto [i, n] : SOME) s.have[i] = n;
    run(1);
    click('n', 0);
    click('i', Sv::STICK);
    say("a thing can be laid down", o.laid[0] == Sv::STICK && s.have[Sv::STICK] == 14);
    pic(L"k3_laid");
    click('n', 0);
    say("and taken back", o.laid[0] < 0);
    if (const auto* h = hot('i', Sv::STICK)) {  // the same by dragging
      const float x = h->x + h->w / 2, y = h->y + h->h / 2;
      ui.px = int(x * ui.scale);
      ui.py = int(y * ui.scale);
      run(1);
      ui.mPressed = ui.mDown = true;
      run(1);
      const auto* n = hot('n', 1);
      const float X = n->x + n->w / 2, Y = n->y + n->h / 2;
      for (int k = 1; k <= 8; k++) {
        ui.px = int((x + (X - x) * k / 8) * ui.scale);
        ui.py = int((y + (Y - y) * k / 8) * ui.scale);
        run(1);
      }
      say("it hangs on the mouse", o.dragging);
      ui.mDown = false;
      ui.mReleased = true;
      run(2);
      say("a thing can be dragged there", std::count(o.laid, o.laid + 4, (int)Sv::STICK) == 1 && !o.dragging);
    }
    std::fill(o.laid, o.laid + 4, -1);
    o.chosen = -1;
    click('o', 0);
    say("only what can be made", o.only && std::all_of(o.hot.begin(), o.hot.end(), [&](auto& h) {
      return h.what != 'r' || s.can(Sv::BOOK[h.which]);
    }));
    away();
    pic(L"k4_only");
    click('o', 0);
    press(VK_ESCAPE);
    say("Esc closes it", !menuOpen);
    press(VK_ESCAPE);
    say("and then opens the ordinary menu", menuOpen && menuPage != Settings::POWERPAGE);
    press(VK_ESCAPE);

    // at the stations
    const Vec3 f0 = G.fwd();
    const float hx = G.eye.x + 6 * f0.x, hz = G.eye.z + 6 * f0.z;
    Sv::House h;
    h.n = G.W.chart.dir(hx, hz);
    h.y = (float)planet::height(h.n);
    s.houses.push_back(h);
    const int shapes[4][3] = { { Sv::B_WORKBENCH, -3, 0 }, { Sv::B_FURNACE, 0, 0 }, { Sv::B_ANVIL, 3, 0 }, { Sv::B_CHEST, 0, -3 } };
    for (auto& k : shapes) s.pieces.push_back({ 0, k[0], k[1], k[2], 0, 0 });
    run(5);
    auto go = [&](int shape) {
      Game::Station at{};
      for (auto& q : G.stations())
        if (q.shape == shape) at = q;
      G.eye.x = at.at.x + 1.5f * std::sin(at.turn);
      G.eye.z = at.at.z + 1.5f * std::cos(at.turn);
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(8);
      G.lookAt(G.eye, { at.at.x, at.at.y + 0.55f, at.at.z });
      run(6);
    };
    for (int i = 0; i < Sv::ITEMS; i++)
      if (!Sv::held(i)) s.have[i] = 3 + (i * 7) % 11;
    for (int i : { Sv::KNIFE, Sv::AXE, Sv::HAMMER, Sv::SPEAR, Sv::BOW, Sv::PICK }) s.have[i] = 1;
    s.have[Sv::ARROW] = 24;
    run(2);
    go(Sv::B_WORKBENCH);
    press('E');
    say("E at the workbench opens it", menuOpen && menuPage == Settings::POWERPAGE && !s.openChest);
    int bench = -1;
    for (int i = 0; i < Sv::RECIPES; i++)
      if (Sv::BOOK[i].where == Sv::BENCH && !Sv::BOOK[i].carved && Sv::BOOK[i].makes < Sv::ITEMS) bench = i;
    o.shelf = 0;
    run(1);
    if (bench >= 0) {
      const Sv::Recipe& r = Sv::BOOK[bench];
      for (const Sv::Need& n : r.of)
        if (n.n) s.have[n.item] = std::max(s.have[n.item], n.n);
      o.chosen = bench;
      run(1);
      away();
      pic(L"k5_bench");
      const int was = s.have[r.makes];
      click('b', 0);
      until(20, [&] { return s.making < 0; });
      say("the button makes a thing of the workbench", s.have[r.makes] == was + r.n);
    }
    if (hot('r', knife)) point('r', knife);
    pic(L"k6_hint");
    // small window, then larger and smaller letters
    size(1280, 720);
    away();
    pic(L"k7_small");
    const float size0 = set_.v[Settings::UISIZE];
    for (float k : { 1.4f, 0.8f }) {
      set_.v[Settings::UISIZE] = k;
      run(8);
      pic(k > 1 ? L"k8_small140" : L"k8_small80");
      if (k < 1) continue;
      for (auto& q : o.hot)  // the wheel, over the book
        if (q.what == 'r') {
          ui.px = int((q.x + 9) * ui.scale);
          ui.py = int((q.y + 9) * ui.scale);
          break;
        }
      const int row = o.from;
      ui.wheel = -2;
      run(2);
      say("the wheel turns the book", o.from > row);
      o.from = 0;
      away();
    }
    set_.v[Settings::UISIZE] = size0;
    size(1920, 1080);
    say("another size of letters does no harm", menuOpen && !o.hot.empty());
    G.setMenu(false);
    go(Sv::B_FURNACE);
    G.openPage(Settings::POWERPAGE);
    o.chosen = recipe(Sv::COPPER);
    run(4);
    away();
    pic(L"k9_furnace");
    G.setMenu(false);
    go(Sv::B_ANVIL);
    G.openPage(Settings::POWERPAGE);
    o.chosen = recipe(Sv::SWORD);
    run(4);
    away();
    pic(L"ka_anvil");
    G.setMenu(false);

    // the chest
    go(Sv::B_CHEST);
    press('E');
    say("E at the chest opens it", menuOpen && s.openChest);
    if (s.openChest) {
      auto& box = s.chests[s.openChest];
      const int n = s.have[Sv::LOG];
      click('i', Sv::LOG);
      say("a click puts a stack in", box[Sv::LOG] == n && !s.have[Sv::LOG]);
      click('i', Sv::STONE);
      click('i', Sv::HIDE);
      away();
      pic(L"kb_chest");
      click('c', Sv::LOG);
      say("and takes it out", !box[Sv::LOG] && s.have[Sv::LOG] == n);
      o.shift = true;
      click('c', Sv::STONE);
      o.shift = false;
      int left = 0;
      for (int i = 0; i < Sv::ITEMS; i++) left += box[i];
      say("with Shift everything", !left && s.have[Sv::STONE] && s.have[Sv::HIDE]);
    }
    G.setMenu(false);

    // the cheat Creative mode
    set_.v[Settings::CREATIVE] = 1;
    run(5);
    G.openPage(Settings::POWERPAGE);
    o.chosen = recipe(Sv::IRON_AXE);
    run(4);
    away();
    pic(L"kc_creative");
    say("everything is free in Creative mode", s.creative && G.craftMany(rope) > 1);
    G.setMenu(false);
    set_.v[Settings::CREATIVE] = 0;
    run(5);
    say("and your own things come back", s.have[Sv::STONE] < 900);
    SetWindowPos(parent, nullptr, 0, 0, full.right - full.left, full.bottom - full.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    run(5);
    return log;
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
    auto look = [&](Vec3 p, float back = 1.5f, float up = 0.55f, float turn = 3.1415927f) {
      G.eye.x = p.x + back * std::sin(turn);
      G.eye.z = p.z + back * std::cos(turn);
      G.eye.y = G.groundAt(G.eye.x, G.eye.z) + 1.6f;
      run(8);
      G.lookAt(G.eye, { p.x, p.y + up, p.z });
      run(6);
    };
    auto go = [&](int shape) { look(at(shape).at, 1.5f, 0.55f, at(shape).turn); };  // where its front is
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
        {  // where it goes from there: without the way in, without all things, without the trees
          const uint64_t way = of[k]->parts[0].id;
          s.taken[way] = s.lived;
          run(10);
          speed("  the same without the mouth");
          s.taken.erase(way);
          for (uint32_t o : { ~2u, ~1u }) {
            G.beach.only = o;
            run(10);
            speed(o == ~2u ? "  without things" : "  without trees");
          }
          G.beach.only = ~0u;
          run(5);
        }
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
          {  // struck right beside it, the iron stays whole, and doing the digs again from the save gives the same
            auto trial = std::make_unique<cave::Cave>(s.cave_), again = std::make_unique<cave::Cave>(s.cave_);
            const size_t old_ = trial->edits().size();
            float before[cave::ROCKS], after[cave::ROCKS], redone[cave::ROCKS], got[cave::ROCKS], iron = 0, copper = 0;
            trial->ore(before);
            for (const cave::Cave::Vein& v : s.cave_.veins)
              if (v.rock == cave::IRON)
                for (int i = 0; i < 27; i++) {
                  trial->dig({ v.at.x + (i % 3 - 1) * 0.4f, v.at.y + (i / 3 % 3 - 1) * 0.4f, v.at.z + (i / 9 - 1) * 0.4f }, 0.36f, got, true);
                  iron += got[cave::IRON];
                }
            trial->ore(after);
            const std::vector<uint32_t> all = trial->edits();
            again->redo(std::vector<uint32_t>(all.begin() + old_, all.end()));
            again->ore(redone);
            for (const cave::Cave::Vein& v : s.cave_.veins)
              if (v.rock == cave::IRON) trial->dig(v.at, 0.36f, got, false), copper += got[cave::IRON];
            note("  iron: %.2f lumps, after stone %.2f, from the save %.2f; %d digs; a copper pick then takes %.1f litres\n", before[cave::IRON],
                 after[cave::IRON], redone[cave::IRON], int(all.size() - old_) / 2, copper);
            say("stone beside iron leaves the iron whole", iron == 0 && all.size() > old_ && std::fabs(before[cave::IRON] - after[cave::IRON]) < 0.01f &&
                                                               std::fabs(after[cave::IRON] - redone[cave::IRON]) < 0.01f && copper > 0);
          }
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
  // village: what 64 of each thing one builds costs a frame, near and far, and 64 mixed
  if (wcsstr(GetCommandLineW(), L" village")) {
    Survival& s = *G.surv;
    using Sv = Survival;
    run(60);
    G.surv->hand = -1;
    G.fly = true;
    // the flattest open ground near home
    const D3 h = G.home[1], e = std::fabs(h.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 },
             ax = planet::unit(e - h * planet::dot(e, h)), az = planet::cross(ax, h);
    D3 site = h;
    double rough = 1e9;
    for (int r = 20; r < 500; r += 15)
      for (int k = 0; k < 24; k++) {
        const D3 n = planet::unit(h + ax * (r * std::cos(k * 0.2618) / planet::R) + az * (r * std::sin(k * 0.2618) / planet::R));
        const double y = planet::height(n, true);
        if (y < 2 || y > 40) continue;
        double bad = 0;
        for (int j = 0; j < 9; j++)
          bad += std::fabs(planet::height(planet::unit(n + ax * ((j % 3 - 1) * 14 / planet::R) + az * ((j / 3 - 1) * 14 / planet::R)),
                                          true) - y);
        if (bad < rough) rough = bad, site = n;
      }
    G.placeOn(site, ax, 1.7);
    run(120);
    const Vec3 mid{ G.eye.x, 0, G.eye.z };
    auto lay = [&](int kind) {  // kind 0: every kind in turn
      s.things.clear();
      s.furnaces.clear();
      for (int i = 0; i < 64; i++) {
        const float x = mid.x + (i % 8 - 3.5f) * 3.3f, z = mid.z + (i / 8 - 3.5f) * 3.3f;
        Sv::Thing t;
        t.shape = kind ? kind : PIECES[i % PIECE_KINDS].shape;
        t.n = G.W.chart.dir(x, z);
        t.y = float(G.groundAt(x, z) + G.W.datum);
        s.things.push_back(t);
        if (t.shape == Sv::B_FURNACE) {
          Sv::Furnace& f = s.furnaces[thingKey(t)];
          f.heat = 1;
          f.burn = 1e9f;
        }
      }
    };
    auto view = [&](float back, float up) {
      G.eye = { mid.x, G.groundAt(mid.x, mid.z - back) + up, mid.z - back };
      G.vel = {};
      G.lookAt(G.eye, { mid.x, G.groundAt(mid.x, mid.z) + 1.0f, mid.z });
      run(20);
    };
    const float BACK[] = { 17, 70 }, UP[] = { 11, 22 };  // from above the undergrowth
    double base[2] = {};
    auto measure = [&](const char* name, int kind) {
      double ms[2], draw[2];
      for (int v = 0; v < 2; v++) {
        view(BACK[v], UP[v]);
        vkDeviceWaitIdle(ctx.dev);
        const double t0 = now();
        run(60);
        vkDeviceWaitIdle(ctx.dev);
        ms[v] = (now() - t0) * 1000 / 60;
        draw[v] = ctx.ms[3];
        if (kind < 0) base[v] = ms[v];
        if (kind == 0) pic(v ? L"v_far" : L"v_near");
      }
      note("  %-22s near %5.1f ms (%+5.1f, draw %4.1f)   far %5.1f ms (%+5.1f, draw %4.1f)\n", name, ms[0], ms[0] - base[0], draw[0],
           ms[1], ms[1] - base[1], draw[1]);
    };
    s.things.clear();
    run(120);
    measure("nothing built", -1);
    lay(0);
    run(30);
    measure("64 mixed", 0);
    for (const BuildPlan& p : PIECES) {
      lay(p.shape);
      run(10);
      char name[40];
      snprintf(name, sizeof name, "64 %s", p.name);
      measure(name, p.shape);
    }
    measure("64 again (last)", 1);
    s.things.clear();
    measure("nothing again", 1);
    return log;
  }

  if (wcsstr(GetCommandLineW(), L" home")) {
    // a room of 9 x 6 m, furnished with one of everything through the keys and the mouse, then used, saved and taken apart
    Survival& s = *G.surv;
    using Sv = Survival;
    using P = Sv::Piece;
    run(60);
    auto stock = [&] {
      for (int i = 0; i < Sv::ITEMS; i++)
        if (!Sv::held(i)) s.have[i] = 300;
    };
    stock();
    auto tap = [&](int k) {
      in.hit[k] = true;
      run(1);
      run(1);
    };
    auto recipe = [](int makes) {
      for (int i = 0; i < Sv::RECIPES; i++)
        if (Sv::BOOK[i].makes == makes) return i;
      return -1;
    };
    // flat open ground
    const D3 h0 = G.home[1], e = std::fabs(h0.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 }, x0 = planet::unit(e - h0 * planet::dot(e, h0)),
             z0 = planet::cross(x0, h0);
    auto off = [&](D3 n, double a, double b) { return planet::unit(n + x0 * (a / planet::R) + z0 * (b / planet::R)); };
    D3 site = h0;
    double best = 1e9;
    for (double r = 20; r < 500; r += 8)
      for (int k = 0; k < 24; k++) {
        const D3 n = off(h0, r * std::cos(k * 0.2618), r * std::sin(k * 0.2618));
        const double y = planet::height(n, true);
        if (y < 2 || y > 40 || planet::swamp(n, 99) > 0.2) continue;
        double rough = 0;
        for (int a = -2; a <= 2; a++)
          for (int b = -2; b <= 2; b++) rough = std::max(rough, std::fabs(planet::height(off(n, 3 * a, 3 * b), true) - y));
        const double v = rough + planet::Wood::density(n, y);
        if (v < best) best = v, site = n;
      }
    G.placeOn(site, x0, 1.7);
    G.sunAngle = 0.62f;
    set_.v[Settings::WEATHER] = 1;
    run(50);
    Sv::House h;
    h.n = site;
    h.y = (float)planet::height(site) + 0.35f;
    s.houses.push_back(h);
    const int house = (int)s.houses.size() - 1;
    auto raise = [&](int shape, int i, int j, int k, int side) { s.pieces.push_back({ house, shape, i, j, k, side }); };
    for (int i = 0; i < 3; i++)
      for (int j = 0; j < 2; j++) raise(Sv::B_FOUNDATION, i, j, 0, 0), raise(Sv::B_PLANKFLOOR, i, j, 1, 0);
    raise(Sv::B_PLANKWINDOW, 0, -1, 0, 0);
    raise(Sv::B_PLANKDOOR, 1, -1, 0, 0);
    raise(Sv::B_PLANKWINDOW, 2, -1, 0, 0);
    for (int i = 0; i < 3; i++) raise(i == 2 ? Sv::B_STONEWALL : Sv::B_PLANKWALL, i, 1, 0, 0);
    raise(Sv::B_PLANKWALL, -1, 0, 0, 1);
    raise(Sv::B_PLANKWALL, -1, 1, 0, 1);
    raise(Sv::B_PLANKWINDOW, 2, 0, 0, 1);
    raise(Sv::B_STONEWALL, 2, 1, 0, 1);
    run(5);
    const P first = s.pieces[s.pieces.size() - 22];
    auto W_ = [&](float u, float y, float v) {
      Vec3 o;
      float turn;
      G.pieceAt(s.houses[house], first, o, turn);
      return fromAxes(o, turn, u, y, v);
    };
    auto stand = [&](float u, float v) {
      if (G.seat >= 0) G.getUp();
      const Vec3 p = W_(u, 0.2f, v);
      G.eye = { p.x, p.y + 1.6f, p.z };
      G.vel = {};
      G.airborne = false;
      run(3);
    };
    auto look = [&](float u, float v, Vec3 to) {
      stand(u, v);
      G.lookAt(G.eye, to);
      run(3);
    };
    auto count = [&](int shape) {
      int n = 0;
      for (auto& t : s.things) n += t.shape == shape;
      for (auto& p : s.pieces) n += p.shape == shape;
      return n;
    };
    int missed = 0;
    // choose it in the crafting list, stand, look, press
    auto put = [&](int shape, float u, float v, Vec3 to, int turns = 0) {
      stand(u, v);
      G.setMenu(false);
      s.hand = -1;
      if (const int r = recipe(Sv::PIECE + shape); r >= 0) G.craft(r);
      else G.buildPick(shape);
      const bool chosen = s.building >= 0 && PIECES[s.building].shape == shape;
      G.lookAt(G.eye, to);
      run(2);
      for (int i = 0; i < turns; i++) tap('R');
      run(1);
      const int n = count(shape);
      in.left = true;
      run(1);
      in.left = false;
      run(2);
      const bool ok = count(shape) == n + 1;
      if (!ok) note("  not built (%s, chosen %d): %s / %s\n", Game::nameOfPiece(shape), chosen, G.ghostWhy.c_str(), G.told), missed++;
      if (s.building >= 0) tap('B');
      return ok;
    };
    auto thing = [&](int shape) -> Sv::Thing* {
      for (auto& t : s.things)
        if (t.shape == shape) return &t;
      return nullptr;
    };
    auto at = [&](int shape, float up) {
      Vec3 c{};
      float turn = 0;
      if (Sv::Thing* t = thing(shape)) G.thingAt(*t, c, turn);
      c.y += up;
      return c;
    };
    say("every furnishing has a recipe", [&] {
      for (const Sv::Home_& k : Sv::HOMES)
        if (recipe(Sv::PIECE + k.shape) < 0) return false;
      return true;
    }());

    look(2.0f, -0.6f, W_(6.4f, 1.1f, 3.6f));
    run(30);
    speed("the empty room");
    note("  shelter %.2f\n", G.shelterHere());
    passes();
    // the floor first
    put(Sv::H_MAT, 3, 0.6f, W_(3, 0.2f, 2.5f));
    put(Sv::H_HIDERUG, 5.2f, 0.4f, W_(5.6f, 0.2f, 1.9f));
    put(Sv::H_HEARTH, 4.7f, 3, W_(6.98f, 0.2f, 3));
    put(Sv::H_CHIMNEY, 5, 2.6f, W_(6.8f, 0.2f, 3));
    put(Sv::H_CHIMNEY, 5, 2.6f, W_(6.8f, 0.2f, 3));
    put(Sv::H_COOKPOT, 5, 3, W_(6.8f, 0.3f, 3));
    put(Sv::B_TABLE, 3, 0.8f, W_(3, 0.2f, 2.9f));
    put(Sv::H_CHAIR, 4.4f, 1.2f, W_(3.2f, 0.2f, 2.0f));
    put(Sv::H_BENCH, 4.5f, 3.75f, W_(3, 0.2f, 3.75f), 6);
    put(Sv::H_PLANKBED, -0.4f, 0.8f, W_(-0.7f, 0.2f, 3.3f));
    put(Sv::H_DESK, 0.6f, 0.4f, W_(-1.05f, 0.2f, 0.4f));
    put(Sv::H_MAPTABLE, 5.0f, 1.5f, W_(5.6f, 0.2f, -0.6f));
    put(Sv::H_BARREL, 5.8f, 4.1f, W_(6.95f, 0.2f, 4.1f));
    put(Sv::H_CRATE, 5, 2.2f, W_(4.9f, 0.2f, 4.1f));
    put(Sv::H_SACK, 5.6f, 2.4f, W_(5.55f, 0.2f, 4.1f));
    put(Sv::H_BASKET, 5.4f, 1.5f, W_(6.95f, 0.2f, 1.75f));
    put(Sv::S_DRUM, 6.8f, 0.6f, W_(7.05f, 0.2f, -1.05f));
    put(Sv::S_CRATE, 0.4f, 1.0f, W_(0.6f, 0.2f, -0.95f));
    put(Sv::H_POT, 0.4f, 1.0f, W_(-1.1f, 0.2f, -1.05f));
    put(Sv::H_SURVEYLAMP, 5.2f, 1.2f, W_(7.0f, 0.2f, 0.6f));
    say("what stands on the floor", missed == 0);
    missed = 0;
    put(Sv::H_SHELF, 3.3f, 2.2f, W_(3.0f, 1.75f, 4.4f));
    put(Sv::H_TOOLRACK, 4.6f, 2.2f, W_(5.2f, 1.75f, 4.3f));
    put(Sv::H_PANEL, 0.6f, 2.0f, W_(-1.4f, 1.75f, 2.3f));
    put(Sv::H_CANVAS, 0.8f, 2.6f, W_(0.4f, 1.85f, 4.4f));
    put(Sv::H_BUNDLE, 5.4f, 2.4f, W_(6.6f, 1.95f, 4.3f));
    put(Sv::H_DRYLINE, 1.0f, 0.4f, W_(-1.4f, 2.2f, 0.4f));
    say("what hangs on a wall", missed == 0);
    missed = 0;
    put(Sv::H_SHUTTERS, 0, 0.6f, W_(0, 1.5f, -1.5f));
    put(Sv::H_GLASS, 6, 0.8f, W_(6, 1.5f, -1.5f));
    put(Sv::H_GLASS, 6, 0.4f, W_(7.5f, 1.5f, 0));
    say("glass and shutters in the windows", missed == 0);
    missed = 0;
    put(Sv::H_JUG, 3, 1.9f, W_(3.0f, 0.97f, 2.95f));
    put(Sv::H_BOWL, 3, 1.9f, W_(2.6f, 0.97f, 2.8f));
    put(Sv::H_CUPS, 3, 1.9f, W_(3.4f, 0.97f, 2.75f));
    put(Sv::H_CANDLE, 3, 1.9f, W_(3.45f, 0.97f, 3.1f));
    put(Sv::H_FLOWERS, 5.6f, 0.9f, W_(5.1f, 1.0f, -0.5f));
    put(Sv::H_FIGURE, 5.4f, 3, W_(6.72f, 1.27f, 3.3f));
    say("small things on the tables and the mantel", missed == 0);
    missed = 0;
    put(Sv::H_BEAM, 3, 1.6f, W_(3, 2.0f, 4.4f));
    put(Sv::H_BEAM, 6, 1.6f, W_(6, 2.0f, 4.4f));
    put(Sv::H_HANGLAMP, 3, 2.0f, W_(3, 2.55f, 2.9f));
    put(Sv::H_HANGLAMP, 0.6f, 0.6f, W_(0, 2.7f, 0.2f));
    put(Sv::H_CURTAIN, 2.4f, 2.6f, W_(1.5f, 1.2f, 3));
    say("beams, lanterns and the curtain", missed == 0);
    if (wcsstr(GetCommandLineW(), L" quick")) {  // only what a furnished room costs
      look(2.0f, -0.6f, W_(6.4f, 1.1f, 3.6f));
      run(30);
      speed("furnished, by day");
      passes();
      return log;
    }
    say("no two in one place", [&] {
      put(Sv::H_JUG, 3, 1.9f, W_(3.0f, 0.97f, 2.95f));
      put(Sv::H_SHELF, 3.3f, 2.2f, W_(3.0f, 1.75f, 4.4f));
      put(Sv::H_GLASS, 6, 0.8f, W_(6, 1.5f, -1.5f));
      put(Sv::H_CHAIR, 3, 0.8f, W_(3, 0.2f, 2.9f));
      return missed == 4;
    }());

    // used, each with E
    auto use = [&](int shape, float up, float u, float v) {
      look(u, v, at(shape, up));
      const std::string was = G.prompt;
      tap('E');
      return was;
    };
    note("  chair: %s\n", use(Sv::H_CHAIR, 0.45f, 4.5f, 1.2f).c_str());
    run(40);
    note("  seat %d, eye %.2f over it\n", G.seat, G.eye.y - at(Sv::H_CHAIR, 0).y);
    say("you sit down", G.seat >= 0 && std::fabs(G.eye.y - at(Sv::H_CHAIR, 0).y - 1.18f) < 0.1f);
    in.key['W'] = true;
    run(3);
    in.key['W'] = false;
    run(30);
    say("and a step gets you up", G.seat < 0 && std::fabs(G.eye.y - W_(0, 1.8f, 0).y) < 0.15f);
    s.have[Sv::MEAT] = 9;
    note("  hearth: %s\n", use(Sv::H_HEARTH, 0.25f, 5.4f, 3).c_str());
    for (int i = 0; i < 3; i++) tap('E');
    Sv::Thing* hearth = thing(Sv::H_HEARTH);
    say("the hearth burns", hearth && hearth->t > 200);
    note("  pot: %s\n", use(Sv::H_COOKPOT, 0.2f, 5.4f, 3).c_str());
    Sv::Thing* pot = thing(Sv::H_COOKPOT);
    say("meat and herbs go into the pot", pot && pot->a == 2 && s.have[Sv::MEAT] <= 7);
    s.have[Sv::MEAT] = 6;
    if (pot) pot->t = Game::STEW_TIME - 1;
    run(90);
    s.food = 0.3f;
    note("  pot: %s\n", use(Sv::H_COOKPOT, 0.2f, 5.4f, 3).c_str());
    say("and stew comes out", pot && pot->b == 4 && s.food > 0.65f);
    note("  line: %s\n", use(Sv::H_DRYLINE, -0.2f, 0.6f, 0.4f).c_str());
    Sv::Thing* line = thing(Sv::H_DRYLINE);
    const bool hung = line && line->a == 2 && line->b == 6;
    if (line) line->t = Game::DRY_TIME - 0.5f;
    run(50);
    const int jerky = s.have[Sv::JERKY];
    note("  line: %s\n", use(Sv::H_DRYLINE, -0.2f, 0.6f, 0.4f).c_str());
    say("meat dries on the line", hung && s.have[Sv::JERKY] == jerky + 6);
    if (line) line->a = 1, line->b = 5;
    s.have[Sv::HAMMER] = s.have[Sv::KNIFE] = s.have[Sv::IRON_AXE] = s.have[Sv::IRON_PICK] = 1;
    for (int tool : { Sv::HAMMER, Sv::IRON_AXE, Sv::IRON_PICK }) {
      look(4.9f, 2.6f, at(Sv::H_TOOLRACK, 0));
      s.hand = tool;
      run(2);
      note("  rack: %s\n", G.prompt.c_str());
      tap('E');
    }
    Sv::Thing* rack = thing(Sv::H_TOOLRACK);
    say("tools hang on the rack", rack && !s.have[Sv::HAMMER] && !s.have[Sv::IRON_AXE] && !s.have[Sv::IRON_PICK]);
    // stores: opened with E; something of each into them
    int opened = 0;
    auto fill = [&](int shape, float up, float u, float v, std::initializer_list<int> what) {
      const std::string w = use(shape, up, u, v);
      if (!s.openChest || !menuOpen) note("  %s does not open: %s\n", Game::nameOfPiece(shape), w.c_str());
      else {
        opened++;
        for (int i : what) s.chests[s.openChest][i] += 12;
        run(3);
        if (shape == Sv::H_CRATE) pic(L"h1_store");
      }
      G.setMenu(false);
      run(2);
    };
    fill(Sv::H_SHELF, 0.05f, 3.2f, 2.2f, { Sv::LOG, Sv::COPPER, Sv::CRYSTAL, Sv::HERBS });
    fill(Sv::H_CRATE, 0.3f, 4.9f, 2.6f, { Sv::STONE, Sv::STICK });
    fill(Sv::H_BARREL, 0.7f, 5.9f, 4.0f, { Sv::COAL });
    fill(Sv::H_SACK, 0.35f, 5.5f, 2.7f, { Sv::CLAY });
    fill(Sv::H_BASKET, 0.2f, 5.7f, 1.6f, { Sv::FIBRE });
    fill(Sv::S_DRUM, 0.6f, 6.6f, 0.4f, { Sv::SCRAP });
    fill(Sv::S_CRATE, 0.5f, 0.6f, 0.6f, { Sv::PLANK });
    say("seven stores open", opened == 7);
    // carving
    s.hand = -1;
    look(0.2f, 2.3f, at(Sv::H_PANEL, 0));
    tap('E');
    tap('E');
    Sv::Thing* panel = thing(Sv::H_PANEL);
    say("E changes the pattern of a panel", panel && panel->a == 2);
    if (panel) panel->a = 0;
    s.hand = Sv::KNIFE;
    s.have[Sv::KNIFE] = 1;
    run(3);
    in.left = true;
    run(420);
    note("  panel after 7 s: %.2f; %s; %d chips\n", panel ? panel->how : -1, G.prompt.c_str(), (int)s.chips.size());
    pic(L"h2_carving");
    run(480);
    in.left = false;
    run(5);
    say("the knife carves it", panel && panel->how >= 0.99f);
    if (Sv::Thing* f = thing(Sv::H_FIGURE)) f->a = 1, f->how = 0.99f;
    s.hand = -1;
    // shutters, lamps, the curtain
    note("  shutters: %s\n", use(Sv::H_SHUTTERS, 0, 0, 0.4f).c_str());
    run(60);
    Sv::Thing* sh = thing(Sv::H_SHUTTERS);
    say("the shutters move", sh && sh->how == 1 && sh->eased > 0.95f);
    note("  lamp: %s\n", use(Sv::H_HANGLAMP, -0.45f, 3, 1.9f).c_str());
    const bool out_ = thing(Sv::H_HANGLAMP) && thing(Sv::H_HANGLAMP)->how == 0;
    tap('E');
    say("a lantern goes out and is lit again", out_ && thing(Sv::H_HANGLAMP)->how == 1);
    look(2.6f, 2.6f, W_(1.5f, 1.2f, 2.6f));
    note("  curtain: %s\n", G.prompt.c_str());
    tap('E');
    say("the curtain is drawn", [&] {
      for (auto& p : s.pieces)
        if (p.shape == Sv::H_CURTAIN) return p.open;
      return false;
    }());

    // pictures by day, then by night
    auto view = [&](float u, float v, Vec3 to, const wchar_t* name) {
      look(u, v, to);
      run(14);
      pic(name);
    };
    view(2.0f, -0.6f, W_(6.4f, 1.1f, 3.6f), L"h3_room");
    view(6.6f, 3.6f, W_(0, 1.0f, 0.4f), L"h4_room");
    view(4.6f, 1.0f, W_(4.4f, 1.3f, 4.5f), L"h5_wall");
    speed("furnished, by day");
    passes();
    G.sunAngle = -0.7f;
    run(40);
    view(2.0f, -0.6f, W_(6.4f, 1.1f, 3.6f), L"h6_night");
    view(5.6f, 2.0f, W_(7.0f, 0.9f, 3.1f), L"h7_hearth");
    view(2.4f, 0.4f, W_(-1.0f, 1.1f, 2.6f), L"h8_bed");
    speed("in the furnished room at night");
    // rest
    use(Sv::H_CHAIR, 0.45f, 4.5f, 1.2f);
    run(60 * 16);
    note("  after 16 s by the fire: rested %.0f, kinds %d, shelter %.2f, warm %d; %s\n", s.rested, G.homeKinds(), G.shelterHere(), G.homeWarm, G.told);
    say("rested by your own fire", s.rested > 600);
    pic(L"h9_rest");
    G.sunAngle = 0.62f;
    note("  desk: %s\n", use(Sv::H_DESK, 0.75f, 0.5f, 0.4f).c_str());
    say("the desk opens the journal", menuOpen && !G.mapOpen);
    G.setMenu(false);
    run(2);
    note("  map: %s\n", use(Sv::H_MAPTABLE, 0.8f, 5.8f, 1.0f).c_str());
    run(4);
    say("the table shows the map", menuOpen && G.mapOpen);
    pic(L"hm_map");
    G.setMenu(false);
    run(2);
    {
      const Vec3 p = W_(-4.5f, 0, -8);
      G.eye = { p.x, G.groundAt(p.x, p.z) + 1.9f, p.z };
      run(8);
      G.lookAt(G.eye, W_(3.5f, 1.9f, 1));
      run(40);
      pic(L"hs_outside");
    }

    // saved and read again
    const std::wstring file = docs + L"\\survival_test.txt";
    s.save(file);
    Survival again;
    bool same = again.load(file) && again.things.size() == s.things.size() && again.pieces.size() == s.pieces.size() &&
                std::fabs(again.rested - s.rested) < 1 && again.chests == s.chests;
    for (size_t i = 0; same && i < s.things.size(); i++) {
      const Sv::Thing &a = s.things[i], &b = again.things[i];
      same = a.shape == b.shape && a.a == b.a && a.b == b.b && std::fabs(a.how - b.how) < 0.01f && std::fabs(a.t - b.t) < 0.6f &&
             std::equal(a.hold, a.hold + 4, b.hold);
      if (!same) note("  differs: %s\n", Game::nameOfPiece(a.shape));
    }
    say("the house is saved and read", same);
    DeleteFileW(file.c_str());

    // the hammer: what stood on a table comes along, what hung on a wall falls with it
    auto down = [&](Vec3 to, float u, float v) {
      s.have[Sv::HAMMER] = 1;
      look(u, v, to);
      s.hand = Sv::HAMMER;
      run(2);
      in.key['E'] = true;
      in.left = true;
      run(1);
      in.left = false;
      in.key['E'] = false;
      run(150);
    };
    down(W_(2.42f, 0.95f, 3.0f), 1.9f, 1.2f);
    note("  left: tables %d, jugs %d, cups %d, candles %d\n", count(Sv::B_TABLE), count(Sv::H_JUG), count(Sv::H_CUPS), count(Sv::H_CANDLE));
    say("what stood on the table comes down with it", !count(Sv::B_TABLE) && !count(Sv::H_JUG) && !count(Sv::H_CUPS));
    const int axes = s.have[Sv::IRON_AXE];
    down(W_(5.9f, 2.3f, 4.4f), 5.9f, 2.2f);
    note("  left: racks %d, bundles %d, axes %+d\n", count(Sv::H_TOOLRACK), count(Sv::H_BUNDLE), s.have[Sv::IRON_AXE] - axes);
    say("what hung on the wall falls with it, and the tools are yours again",
        !count(Sv::H_TOOLRACK) && !count(Sv::H_BUNDLE) && s.have[Sv::IRON_AXE] == axes + 1);
    say("the rest still stands", count(Sv::H_HEARTH) == 1 && count(Sv::H_CHIMNEY) == 2 && count(Sv::H_SHELF) == 1 && count(Sv::H_PANEL) == 1);

    // sand by the sea
    s.hand = -1;
    bool dug = false;
    for (double r = 20; r < 1500 && !dug; r += 25)
      for (int k = 0; k < 24 && !dug; k++) {
        const D3 n = off(h0, r * std::cos(k * 0.2618), r * std::sin(k * 0.2618));
        const double y = planet::height(n, true);
        if (y < 0.5 || y > 1.6) continue;
        G.placeOn(n, x0, 1.7);
        G.pitch = -1.3f;
        run(12);
        if (G.footing() != synth::Steps::SAND) continue;
        const int had = s.have[Sv::SAND];
        note("  on sand: %s\n", G.prompt.c_str());
        tap('E');
        dug = s.have[Sv::SAND] == had + 1;
        break;
      }
    say("sand is dug by the water", dug);
    // what the Survey left: a drum, a tent, an empty crate
    int salvaged = 0;
    for (int kind : { Sv::S_DRUM, Sv::S_TENT, Sv::S_CRATE }) {
      bool got = false;
      for (int f = 0; f < 6 && !got; f++)
        for (int i = 0; i < Sv::LARGE && !got; i++)
          for (int j = 0; j < Sv::LARGE && !got; j++) {
            const Sv::Site& q = s.siteAt(f, i, j);
            const Sv::Find* it = nullptr;
            for (const Sv::Find& p : q.parts)
              if (p.shape == kind) it = &p;
            if (!it || q.what == Sv::CAVE) continue;
            G.placeOn(it->n, G.home[0], 1.7);
            run(30);
            Vec3 p;
            Quat turn;
            G.poseOf(*it, p, turn);
            const Vec3 e_{ p.x + 1.3f, 0, p.z + 0.6f };
            G.eye = { e_.x, G.groundAt(e_.x, e_.z) + 1.6f, e_.z };
            run(4);
            G.poseOf(*it, p, turn);
            G.lookAt(G.eye, { p.x, p.y + 0.5f, p.z });
            s.have[Sv::KNIFE] = 1;
            if (kind == Sv::S_CRATE) s.taken[it->id] = 1e15;
            run(3);
            const int scrap = s.have[Sv::SCRAP], cloth = s.have[Sv::CANVAS];
            const std::string words = G.prompt;
            tap('E');
            run(5);
            got = s.have[Sv::SCRAP] + s.have[Sv::CANVAS] > scrap + cloth;
            note("  %s: %s; scrap %+d, canvas %+d, then: %s\n", got ? "taken" : "not taken", words.c_str(), s.have[Sv::SCRAP] - scrap,
                 s.have[Sv::CANVAS] - cloth, G.prompt.c_str());
            goto next;
          }
    next:
      salvaged += got;
    }
    say("a drum, a tent and an empty crate are taken apart", salvaged == 3);
    G.openPage(Settings::POWERPAGE);
    for (int k : { FURNITURE, DECOR }) {
      G.craft_.shelf = k;
      G.craft_.from = 0;
      run(k == FURNITURE ? 400 : 8);
      pic(k == FURNITURE ? L"hc_furniture" : L"hc_decor");
    }
    G.setMenu(false);
    return log;
  }
  if (wcsstr(GetCommandLineW(), L" build")) {
    // shelters, a house on a slope, the hammer and what falls without its support: all through the keys and the mouse
    Survival& s = *G.surv;
    using Sv = Survival;
    using P = Sv::Piece;
    run(60);
    auto stock = [&] {
      for (int i : { Sv::STICK, Sv::LOG, Sv::STONE, Sv::FIBRE, Sv::CLAY, Sv::PLANK, Sv::ROPE, Sv::NAILS, Sv::LEATHER, Sv::IRON_BAR })
        s.have[i] = 500;
    };
    stock();
    auto tap = [&](int k) {
      in.hit[k] = true;
      run(1);
    };
    auto lmb = [&] {
      in.left = true;
      run(1);
      in.left = false;
      run(2);
    };
    // B, the group's number as often as needed
    auto pick = [&](int shape) {
      if (s.building < 0) tap('B');
      const int tab = PIECES[planOf(shape)].tab;
      for (int i = 0; i < 16 && (s.building < 0 || PIECES[s.building].shape != shape); i++) tap('1' + tab);
      return s.building >= 0 && PIECES[s.building].shape == shape;
    };
    auto stop = [&] {
      if (s.building >= 0) tap('B');
      s.hand = -1;
      run(1);
    };
    // the nearest spot to home with this much slope and no trees
    auto spot = [&](double lowSlope, double highSlope, double from, D3& downhill) {
      const D3 h = G.home[1], e = std::fabs(h.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 },
               x = planet::unit(e - h * planet::dot(e, h)), z = planet::cross(x, h);
      auto at = [&](D3 n, double a, double b) { return planet::unit(n + x * (a / planet::R) + z * (b / planet::R)); };
      // of all that will do, the one with the fewest trees
      D3 best = h;
      double score = 1e9, wooded = 0;
      downhill = x;
      int n_[3] = {};  // fail at: the land, the slope, the roughness
      for (double r = from; r < from + 900; r += 6)
        for (int k = 0; k < 48; k++) {
          const D3 n = at(h, r * std::cos(k * 0.1309), r * std::sin(k * 0.1309));
          const double y = planet::height(n, true);
          if (y < (lowSlope > 0.1 ? 4 : 1.5) || y > 60 || planet::swamp(n, 99) > 0.2) {
            n_[0]++;
            continue;
          }
          const double gx = (planet::height(at(n, 4, 0), true) - planet::height(at(n, -4, 0), true)) / 8,
                       gz = (planet::height(at(n, 0, 4), true) - planet::height(at(n, 0, -4), true)) / 8, g = std::hypot(gx, gz);
          if (g < lowSlope || g > highSlope) {
            n_[1]++;
            continue;
          }
          double off = 0;  // how far from a plane
          for (int a = -2; a <= 2; a++)
            for (int b = -2; b <= 2; b++)
              off = std::max(off, std::fabs(planet::height(at(n, 2.5 * a, 2.5 * b), true) - y - 2.5 * a * gx - 2.5 * b * gz));
          if (off > 0.4 + highSlope) {
            n_[2]++;
            continue;
          }
          const double wood = planet::Wood::density(n, y), v = wood + off * 0.02 + r * 2e-6;
          if (v >= score) continue;
          score = v;
          wooded = wood;
          best = n;
          downhill = planet::unit(x * -gx + z * -gz);
        }
      note("  a spot: %s, woods %.3f (passed over: %d land, %d slope, %d rough)\n", score < 1e9 ? "found" : "NONE", wooded, n_[0],
           n_[1], n_[2]);
      return best;
    };
    auto ground = [&](Vec3 p) { return std::max(G.groundAt(p.x, p.z), G.standing(p.x, p.z, p.y)); };
    auto stand = [&](float x, float z, float yaw) {
      G.eye = { x, G.groundAt(x, z) + 1.6f, z };
      G.yaw = yaw;
      G.vel = {};
      G.airborne = false;
      G.fly = false;
      run(6);
    };
    D3 down;
    const D3 camp = spot(0, 0.05, 8, down);
    G.placeOn(camp, down, 1.7);
    G.sunAngle = 0.62f;
    set_.v[Settings::WEATHER] = 1;
    run(60);
    const Vec3 mid = G.eye;
    note("  camp: %d things, %d pieces before\n", (int)s.things.size(), (int)s.pieces.size());

    // ---- (a) the camp of shelters
    auto put = [&](int shape, float yaw, float ahead) {
      stand(mid.x, mid.z, yaw);
      const bool got = pick(shape);
      const Vec3 at{ G.eye.x + std::sin(yaw) * ahead, 0, G.eye.z + std::cos(yaw) * ahead };
      G.lookAt(G.eye, { at.x, G.groundAt(at.x, at.z), at.z });
      run(3);
      const size_t had = s.things.size() + s.fires.size();
      lmb();
      const bool ok = got && s.things.size() + s.fires.size() > had;
      if (!ok) note("  not built (%s): %s / %s\n", PIECES[planOf(shape)].name, G.ghostWhy.c_str(), G.told);
      return ok;
    };
    const int sticks = s.have[Sv::STICK];
    bool a = put(Sv::B_LEANTO, 0, 3.5f);
    say("a lean-to from the build strip", a && s.have[Sv::STICK] == sticks - 8);
    a = put(Sv::B_DEBRIS, 1.57f, 3.8f);
    say("a debris hut", a);
    say("a tarp", put(Sv::B_TARP, -1.57f, 4.2f));
    say("a campfire", put(Sv::S_FIRE, 3.14f, 2.5f));
    // a ghost to look at, green
    stand(mid.x, mid.z, 0.8f);
    pick(Sv::B_WORKBENCH);
    G.pitch = -0.5f;
    run(4);
    say("the ghost is green on open ground", G.ghostFits);
    const float turn0 = G.ghostThing.turn;
    tap('R');
    in.wheel = 1;
    run(3);
    say("R and the wheel turn it by 15 degrees each",
        std::fabs(std::remainder(G.ghostThing.turn - turn0 - 0.5236f, 6.2832f)) < 0.02f);
    pic(L"b1_ghost");
    lmb();
    say("a workbench, and it is near", G.nearThing(Sv::B_WORKBENCH, 5) && !G.nearThing(Sv::B_FURNACE, 5));
    stop();
    // warmth: a night outside and one under the lean-to
    const float sun = G.sunAngle;
    G.sunAngle = -0.6f;
    for (Sv::Fire& f : s.fires) f.left = 0;
    stand(mid.x + 7, mid.z + 7, 0);
    s.warmth = 0.8f;
    run(600);
    const float out_ = s.warmth, sh0 = G.shelterHere();
    Vec3 leanAt = mid;
    float leanTurn = 0;
    for (const Sv::Thing& t : s.things)
      if (t.shape == Sv::B_LEANTO) G.thingAt(t, leanAt, leanTurn);
    stand(leanAt.x, leanAt.z, leanTurn);
    s.warmth = 0.8f;
    run(600);
    note("  shelter outside %.2f, under the lean-to %.2f; warmth after 10 s of night: %.3f and %.3f\n", sh0, G.shelterHere(), out_,
         s.warmth);
    say("night is cold outside, warm under a roof", sh0 < 0.4f && G.shelterHere() >= 0.5f && out_ < 0.8f && s.warmth > 0.8f);
    G.sunAngle = sun;
    s.warmth = 1;
    // pictures of the camp
    stand(mid.x + 7.5f, mid.z + 6.5f, 0);
    G.lookAt(G.eye, { mid.x, G.groundAt(mid.x, mid.z) + 0.4f, mid.z });
    run(20);
    pic(L"b2_camp");
    stand(mid.x - 6, mid.z - 7, 0);
    G.lookAt(G.eye, { mid.x, G.groundAt(mid.x, mid.z) + 0.4f, mid.z });
    run(20);
    pic(L"b3_camp");

    // ---- (b) a house of two storeys on a slope
    stock();
    const D3 hill = spot(0.19, 0.25, 30, down);
    G.placeOn(hill, down, 1.7);
    run(60);
    // the first floor is turned so that its x axis runs downhill
    D3 cx, cz;
    G.W.chart.axes(hill, cx, cz);
    const float yaw = std::atan2(-(float)planet::dot(down, cz), (float)planet::dot(down, cx));
    const Vec3 c0{ G.eye.x, 0, G.eye.z };
    const size_t before = s.pieces.size();
    stand(c0.x - 3.6f * std::sin(yaw), c0.z - 3.6f * std::cos(yaw), yaw);
    say("a foundation chosen", pick(Sv::B_FOUNDATION));
    G.lookAt(G.eye, { c0.x, G.groundAt(c0.x, c0.z), c0.z });
    run(3);
    pic(L"b4_first");
    lmb();
    say("the first foundation", s.pieces.size() == before + 1);
    if (s.pieces.size() == before) {
      note("  %s / %s\n", G.ghostWhy.c_str(), G.told);
      return log;
    }
    const int house = s.pieces.back().house;
    const P first = s.pieces.back();
    // on the house's own axes, from the origin of the first cell
    Vec3 o;
    float turn = 0;
    auto frame = [&] { G.pieceAt(s.houses[house], first, o, turn); };
    auto W_ = [&](float u, float y, float v) {
      frame();
      return fromAxes(o, turn, u, y, v);
    };
    auto standOn = [&](float u, float v, float y) {
      const Vec3 p = W_(u, y, v);
      G.eye = { p.x, p.y + 1.6f, p.z };
      G.vel = {};
      G.airborne = false;
      run(5);
    };
    auto find = [&](int group, int i, int j, int k, int side) -> P* {
      for (P& p : s.pieces)
        if (p.house == house && p.group() == group && p.i == i && p.j == j && p.k == k && (side < 0 || p.side == side)) return &p;
      return nullptr;
    };
    int missed = 0;
    // stand, look, press: is that piece there now?
    auto want = [&](int shape, float su, float sv, float sy, Vec3 to, int i, int j, int k, int side) {
      standOn(su, sv, sy);
      pick(shape);
      G.lookAt(G.eye, to);
      run(3);
      lmb();
      P* p = find(P::groupOf(shape), i, j, k, P::groupOf(shape) == P::EDGES || P::groupOf(shape) == P::GABLES ? side : -1);
      const bool ok = p && p->shape == shape;
      if (!ok) {
        frame();
        float au, av, eu_, ev_;
        inAxes(o, turn, G.aimPoint(), au, av);
        inAxes(o, turn, G.eye, eu_, ev_);
        note("  eye %.2f %.2f %.2f pitch %.2f, aim %.2f %.2f\n", eu_, G.eye.y - o.y, ev_, G.pitch, au, av);
        missed++;
        note("  not built (%s at %d %d %d %d): %s / %s | ghost %d %d %d %d fits %d\n", PIECES[planOf(shape)].name, i, j, k, side,
             G.ghostWhy.c_str(), G.told, G.ghost.i, G.ghost.j, G.ghost.k, G.ghost.side, G.ghostFits);
      }
      return ok;
    };
    auto slopeSpot = [&](float u, float v) {  // on the ground beside the house
      const Vec3 p = W_(u, 0, v);
      return G.groundAt(p.x, p.z) - o.y;
    };
    for (int i : { 1, 2, 3 }) {
      const Vec3 t = W_(3.f * i, 0, 0);
      want(Sv::B_FOUNDATION, 3.f * i, -3.8f, slopeSpot(3.f * i, -3.8f), { t.x, G.groundAt(t.x, t.z), t.z }, i, 0, 0, 0);
    }
    const P* lower = find(P::FLOORS, 3, 0, 0, -1);
    note("  ground under the cells, against the first floor: %.2f %.2f %.2f %.2f m; half storeys of 1, 2, 4: %d %d %d\n",
         slopeSpot(0, 0), slopeSpot(9, 0),
         slopeSpot(3, 0), slopeSpot(6, 0), first.half, find(P::FLOORS, 1, 0, 0, -1) ? find(P::FLOORS, 1, 0, 0, -1)->half : 9,
         lower ? lower->half : 9);
    say("foundations on a slope, the lowest half a storey down", lower && lower->half < 0 && missed == 0);
    // ground floor: door, windows, walls; one wall of wattle, to be raised later
    auto wall = [&](int shape, int cell, int i, int side, int j, int k, float up) {
      // from the middle of the cell, at the foot of the edge
      const float u = side ? (i == cell ? 1.45f : -1.45f) : 0, v = side ? 0 : (j == 0 ? 1.45f : -1.45f);
      return want(shape, 3.f * cell, 0, up, W_(3.f * cell + u, up + 0.05f, v), i, j, k, side);
    };
    missed = 0;
    wall(Sv::B_PLANKDOOR, 0, 0, 0, -1, 0, 0.2f);
    wall(Sv::B_PLANKWINDOW, 0, 0, 0, 0, 0, 0.2f);
    wall(Sv::B_WATTLE, 0, -1, 1, 0, 0, 0.2f);
    wall(Sv::B_PLANKWINDOW, 1, 1, 0, -1, 0, 0.2f);
    wall(Sv::B_PLANKWALL, 1, 1, 0, 0, 0, 0.2f);
    wall(Sv::B_PLANKWINDOW, 1, 1, 1, 0, 0, 0.2f);
    say("door, windows and walls snap to the edges", missed == 0);
    want(Sv::B_PLANKFLOOR, 0.1f, 0.1f, 0.2f, W_(0, 3.4f, 0.05f), 0, 0, 1, 0);
    say("an upper floor on the walls", find(P::FLOORS, 0, 0, 1, -1) != nullptr);
    standOn(0, 0, 0.2f);
    pick(Sv::B_PLANKFLOOR);
    G.lookAt(G.eye, W_(3, 3.0f, 0));
    run(3);
    const bool overStairs = G.ghostFits;
    want(Sv::B_STAIRS, 4.3f, 0, 0.2f, W_(2.6f, 0.2f, 0), 1, 0, 0, -1);
    say("stairs in the second cell", find(P::STAIRS, 1, 0, 0, -1) != nullptr);
    standOn(0, 0, 0.2f);
    pick(Sv::B_PLANKFLOOR);
    G.lookAt(G.eye, W_(3, 3.0f, 0));
    run(3);
    note("  floor over the stair cell before the stairs: %s, after: %s\n", overStairs ? "fits" : "no",
         G.ghostFits && G.ghost.i == 1 ? "fits" : "no");
    stop();
    // walk up
    standOn(4.25f, 0, 0.2f);
    frame();
    G.yaw = turn - 1.5708f;
    G.pitch = -0.1f;
    float u = 4.25f, v = 0;
    pic(L"b5_stairs");
    for (int i = 0; i < 400 && u > -0.4f; i++) {
      in.key['W'] = true;
      run(1);
      frame();
      inAxes(o, turn, G.eye, u, v);
    }
    in.key['W'] = false;
    run(20);
    note("  walked up: at u %.2f, feet %.2f over the first floor's base\n", u, G.eye.y - 1.6f - o.y);
    say("you walk up the stairs and out on the upper floor", u < 0.1f && std::fabs(G.eye.y - 1.6f - o.y - 2.9f) < 0.2f);
    // upper walls
    missed = 0;
    wall(Sv::B_PLANKWINDOW, 0, 0, 0, -1, 1, 2.9f);
    wall(Sv::B_PLANKWALL, 0, 0, 0, 0, 1, 2.9f);
    wall(Sv::B_PLANKWINDOW, 0, -1, 1, 0, 1, 2.9f);
    want(Sv::B_PLANKWALL, 0.4f, 0, 2.9f, W_(3, 3.1f, -1.5f), 1, -1, 1, 0);
    want(Sv::B_PLANKWALL, 0.4f, 0, 2.9f, W_(3, 3.1f, 1.5f), 1, 0, 1, 0);
    want(Sv::B_PLANKWINDOW, 0.6f, 0, 2.9f, W_(4.5f, 3.3f, 0), 1, 0, 1, 1);
    say("walls of the second storey", missed == 0);
    missed = 0;
    want(Sv::B_THATCH, 0.2f, 0, 2.9f, W_(0, 5.6f, 0), 0, 0, 1, 0);
    want(Sv::B_THATCH, 0.8f, 0, 2.9f, W_(3, 5.6f, 0), 1, 0, 1, 0);
    want(Sv::B_GABLE, 0.6f, 0, 2.9f, W_(-1.5f, 5.6f, 0), -1, 0, 1, 1);
    want(Sv::B_GABLE, 0.9f, 0, 2.9f, W_(4.5f, 5.8f, 0), 1, 0, 1, 1);
    say("a gable roof", missed == 0);
    note("  in the house: shelter %.2f\n", G.shelterHere());
    say("the house shelters", G.shelterHere() >= 0.6f);
    stop();
    pic(L"b6_upstairs");
    // a torch on the back wall
    {
      standOn(0, -0.2f, 0.2f);
      pick(Sv::B_WALLTORCH);
      G.lookAt(G.eye, W_(-0.8f, 1.8f, 1.4f));
      run(3);
      const size_t n = s.things.size();
      lmb();
      say("a torch on the wall", s.things.size() == n + 1);
      if (s.things.size() == n) note("  %s\n", G.ghostWhy.c_str());
      stop();
      run(5);
      pic(L"b10_torch");
    }
    // animals take the same walls for walls
    {
      run(2);
      const Vec3 in_ = W_(0, 0, -0.5f), wall_ = W_(0, 0, -1.5f);
      say("an animal cannot walk through a wall",
          !G.beastGround(Sv::A_BOAR, wall_.x, wall_.z) && !G.beastGround(Sv::A_BOAR, wall_.x + 0.1f, wall_.z + 0.1f));
    }
    // the door: E opens it, walk through; shut it holds you
    auto outside = [&] {
      standOn(0, -3.2f, slopeSpot(0, -3.2f));
      G.lookAt(G.eye, W_(0, 1.3f, -1.5f));
      run(4);
    };
    auto walk = [&](int n) {
      frame();
      G.yaw = turn;
      G.pitch = -0.1f;
      for (int i = 0; i < n; i++) {
        in.key['W'] = true;
        run(1);
      }
      in.key['W'] = false;
      run(2);
      frame();
      inAxes(o, turn, G.eye, u, v);
      return v;
    };
    outside();
    const float shut = walk(90);
    outside();
    note("  the prompt at the door: %s\n", G.prompt.c_str());
    tap('E');
    P* door = find(P::EDGES, 0, -1, 0, 0);
    say("E opens the door", door && door->open);
    const float open_ = walk(90);
    note("  walking at the door: shut v %.2f, open v %.2f (the wall is at -1.5)\n", shut, open_);
    say("a shut door holds you, an open one lets you through", shut < -1.5f && open_ > -1.0f);
    auto view = [&](float pu, float pv, float tu, float ty, const wchar_t* name) {
      const Vec3 p = W_(pu, 0, pv);
      G.eye = { p.x, G.groundAt(p.x, p.z) + 1.7f, p.z };
      G.vel = {};
      run(10);
      G.lookAt(G.eye, W_(tu, ty, 0));
      run(25);
      pic(name);
    };
    view(-7, -9, 2, 2.4f, L"b7_house");
    view(12, -8, 2, 1.6f, L"b8_house");
    view(8, 9, 2, 2.0f, L"b9_house");
    speed("beside the house");

    // ---- (c) the hammer: raise a wall; take down what others hang on
    stock();
    s.have[Sv::HAMMER] = 1;
    standOn(0, 0, 0.2f);
    s.hand = Sv::HAMMER;
    G.lookAt(G.eye, W_(-1.5f, 1.2f, 0));
    run(3);
    note("  the hammer says: %s\n", G.prompt.c_str());
    const int logs = s.have[Sv::LOG];
    lmb();
    run(30);
    P* side = find(P::EDGES, -1, 0, 0, 1);
    say("the hammer raises wattle to logs", side && side->shape == Sv::S_LOGWALL && s.have[Sv::LOG] == logs - 4);
    stop();
    // a floor, one wall, a floor on it, a wall and a roof: all on that one wall
    const D3 flat = spot(0, 0.05, 1000, down);  // well away from the camp
    G.placeOn(flat, down, 1.7);
    run(60);
    const Vec3 t0{ G.eye.x, 0, G.eye.z };
    const size_t had = s.pieces.size();
    stand(t0.x, t0.z - 3.6f, 0);
    pick(Sv::S_FLOOR);
    G.lookAt(G.eye, { t0.x, G.groundAt(t0.x, t0.z), t0.z });
    run(3);
    lmb();
    say("a second house begins", s.pieces.size() == had + 1 && s.pieces.back().house != house);
    if (s.pieces.size() == had + 1) {
      const P base = s.pieces.back();
      auto Q = [&](float pu, float y, float pv) {
        Vec3 c;
        float r;
        G.pieceAt(s.houses[base.house], base, c, r);
        return fromAxes(c, r, pu, y, pv);
      };
      auto on = [&](float pu, float pv, float y) {
        const Vec3 p = Q(pu, y, pv);
        G.eye = { p.x, p.y + 1.6f, p.z };
        G.vel = {};
        run(5);
      };
      auto add_ = [&](int shape, float y, Vec3 to) {
        on(0, -0.2f, y);
        pick(shape);
        G.lookAt(G.eye, to);
        run(3);
        const size_t n = s.pieces.size();
        lmb();
        if (s.pieces.size() == n) note("  not built (%s): %s / %s\n", PIECES[planOf(shape)].name, G.ghostWhy.c_str(), G.told);
      };
      add_(Sv::B_PLANKWALL, 0.2f, Q(0, 0.45f, 1.45f));
      add_(Sv::B_PLANKFLOOR, 0.2f, Q(0, 3.4f, 0));
      add_(Sv::B_PLANKWALL, 2.9f, Q(0, 3.15f, 1.45f));
      add_(Sv::B_THATCH, 2.9f, Q(0, 5.6f, 0));
      stop();
      say("a tower on one wall", s.pieces.size() == had + 5);
      auto seeTower = [&](const wchar_t* name) {
        const Vec3 p = Q(5.5f, 0, -6);
        G.eye = { p.x, G.groundAt(p.x, p.z) + 1.7f, p.z };
        run(10);
        G.lookAt(G.eye, Q(0, 2.6f, 0));
        run(10);
        pic(name);
      };
      seeTower(L"c1_tower");
      on(0, -0.2f, 0.2f);
      s.hand = Sv::HAMMER;
      G.lookAt(G.eye, Q(0, 1.2f, 1.5f));
      run(3);
      const int planks = s.have[Sv::PLANK];
      {
        int pi, ti;
        const bool seen = G.lookedAt(pi, ti, 4.5f);
        note("  looked at: %d, piece %d shape %d, thing %d; it says: %s\n", seen, pi, pi < 0 ? -1 : s.pieces[pi].shape, ti,
             G.prompt.c_str());
      }
      in.key['E'] = true;
      lmb();
      in.key['E'] = false;
      const size_t at0 = s.pieces.size(), falling = s.falls.size();
      note("  taken down: %d pieces left, %d coming down, planks %+d\n", (int)at0, (int)falling, s.have[Sv::PLANK] - planks);
      run(12);
      const size_t mid_ = s.falls.size();
      run(150);
      note("  after 0.2 s %d still to fall, after 3 s %d; pieces %d\n", (int)mid_, (int)s.falls.size(), (int)s.pieces.size());
      say("what hung on the wall comes down, one after another",
          falling == 3 && mid_ > 0 && mid_ < 3 + 1 && s.falls.empty() && s.pieces.size() == had + 1);
      stop();
      seeTower(L"c2_fallen");
    }
    // saved and read again
    int halves = 0, opened = 0;
    for (const P& p : s.pieces) halves += p.half != 0, opened += p.open;
    const std::wstring file = docs + L"\\survival_test.txt";
    s.save(file);
    Survival again;
    bool same = again.load(file) && again.pieces.size() == s.pieces.size() && again.things.size() == s.things.size();
    for (size_t i = 0; same && i < s.pieces.size(); i++) {
      const P &p = s.pieces[i], &q = again.pieces[i];
      same = p == q && p.shape == q.shape && p.side == q.side && p.half == q.half && p.open == q.open;
    }
    for (size_t i = 0; same && i < s.things.size(); i++) same = s.things[i].shape == again.things[i].shape;
    note("  saved: %d pieces (%d stepped, %d open doors), %d things, %d fires\n", (int)s.pieces.size(), halves, opened,
         (int)s.things.size(), (int)s.fires.size());
    say("buildings are saved and read", same && halves > 0 && opened > 0);
    DeleteFileW(file.c_str());

    // ---- (d) the stations, built from the strip and used with E; after a reload; and broken with things in them
    {
      stock();
      const D3 yard = spot(0, 0.04, 1900, down);
      G.placeOn(yard, down, 1.7);
      run(60);
      const Vec3 m = G.eye;
      s.hand = -1;
      stop();
      static constexpr int WHAT[6] = { Sv::B_FURNACE, Sv::B_ANVIL, Sv::B_CHEST, Sv::B_BED, Sv::B_RACK, Sv::B_WORKBENCH };
      int up = 0;
      for (int i = 0; i < 6; i++) {
        stand(m.x, m.z, i * 1.0472f);
        pick(WHAT[i]);
        const Vec3 at{ G.eye.x + 2.8f * std::sin(G.yaw), 0, G.eye.z + 2.8f * std::cos(G.yaw) };
        G.lookAt(G.eye, { at.x, G.groundAt(at.x, at.z), at.z });
        run(3);
        const size_t n = s.things.size();
        lmb();
        if (s.things.size() > n) up++;
        else note("  not built (%s): %s\n", PIECES[planOf(WHAT[i])].name, G.ghostWhy.c_str());
        stop();
      }
      say("six stations built from the strip", up == 6);
      auto at = [&](int shape) {
        for (auto& q : G.stations())
          if (q.shape == shape && std::hypot(q.at.x - G.eye.x, q.at.z - G.eye.z) < 9) return q;
        return Game::Station{};
      };
      auto go = [&](int shape) {
        const Vec3 p = at(shape).at;
        const float dx = p.x - G.eye.x, dz = p.z - G.eye.z;
        float cx = 0, cz = 0;
        int k = 0;
        for (const Sv::Thing& t : s.things)
          for (int w : WHAT)
            if (t.shape == w) {
              Vec3 c;
              float r;
              G.thingAt(t, c, r);
              if (std::hypot(c.x - p.x, c.z - p.z) < 8) cx += c.x, cz += c.z, k++;
            }
        cx = k ? cx / k : p.x - dx, cz = k ? cz / k : p.z - dz;
        const float l = std::max(0.1f, std::hypot(cx - p.x, cz - p.z));
        stand(p.x + 1.5f * (cx - p.x) / l, p.z + 1.5f * (cz - p.z) / l, 0);
        G.lookAt(G.eye, { p.x, p.y + 0.5f, p.z });
        run(4);
      };
      auto wait = [&](float seconds, auto done) {
        for (int i = 0; i < int(60 * seconds) && !done(); i++) run(1);
        return done();
      };
      auto make = [&](int item) {
        for (int i = 0; i < Sv::RECIPES; i++)
          if (Sv::BOOK[i].makes == item) {
            G.craft(i);
            break;
          }
      };
      auto smelt = [&] {
        s.have[Sv::COPPER_ORE] = 2;
        s.have[Sv::CHARCOAL] = 4;
        s.have[Sv::COPPER] = 0;
        go(Sv::B_FURNACE);
        tap('E');
        tap('E');
        const uint64_t key = at(Sv::B_FURNACE).key;
        const bool hot = wait(60, [&] { return s.furnaces[key].outs == 1; });
        tap('E');
        return hot && s.have[Sv::COPPER] == 1;
      };
      auto smith = [&] {
        s.have[Sv::IRON_BAR] = 10;
        s.have[Sv::HAMMER] = 1;
        s.have[Sv::NAILS] = 0;
        go(Sv::B_ANVIL);
        s.hand = -1;
        make(Sv::NAILS);
        run(2);
        if (s.work.shape < 0) return false;
        for (int i = 0; i < 60 * 90 && s.work.shape >= 0 && s.work.progress < 1; i++) {
          if (s.work.heat < 0.4f) {
            in.left = false;
            s.have[Sv::CHARCOAL] = 4;
            go(Sv::B_FURNACE);
            tap('E');
            wait(20, [&] { return !s.work.fire && s.work.heat > 0.9f; });
            go(Sv::B_ANVIL);
          }
          in.left = true;
          run(1);
        }
        in.left = false;
        wait(5, [&] { return s.work.shape < 0; });
        s.hand = -1;
        return s.have[Sv::NAILS] == 8;
      };
      auto rack = [&] {
        s.have[Sv::HIDE] = 2;
        s.have[Sv::LEATHER] = 0;
        go(Sv::B_RACK);
        tap('E');
        Sv::Rack& r = s.racks[at(Sv::B_RACK).key];
        const bool hung = r.hides == 2;
        r.t = Game::RACK_TIME - 0.5f;
        run(60);
        tap('E');
        return hung && s.have[Sv::LEATHER] == 2;
      };
      auto chest = [&] {
        go(Sv::B_CHEST);
        tap('E');
        const bool open = menuOpen && s.openChest == at(Sv::B_CHEST).key;
        G.setMenu(false);
        run(3);
        return open;
      };
      auto sleep = [&] {
        go(Sv::B_BED);
        G.sunAngle = 4.6f;
        run(5);
        s.bed = {};
        tap('E');
        return G.sunUp(G.sunAngle) > 0.2f && planet::dot(s.bed, s.bed) > 0.5;
      };
      say("furnace: ore smelted with E", smelt());
      say("anvil: nails forged", smith());
      say("chest: opens with E", chest());
      say("rack: hides to leather", rack());
      say("bed: sleep to the morning", sleep());
      go(Sv::B_WORKBENCH);
      tap('E');
      say("workbench: opens the page", menuOpen);
      G.setMenu(false);
      run(3);
      pic(L"d1_stations");

      // something in each, saved, read again
      const uint64_t fk = at(Sv::B_FURNACE).key, ck = at(Sv::B_CHEST).key, rk = at(Sv::B_RACK).key;
      s.chests[ck][Sv::STONE] = 7;
      s.racks[rk].hides = 3;
      s.furnaces[fk] = {};
      s.furnaces[fk].ore = Sv::IRON;
      s.furnaces[fk].ores = 2;
      const std::wstring yardFile = docs + L"\\survival_test2.txt";
      s.save(yardFile);
      s.houses.clear(), s.pieces.clear(), s.things.clear(), s.fires.clear(), s.chests.clear(), s.racks.clear(),
          s.furnaces.clear();
      const bool read = s.load(yardFile);
      DeleteFileW(yardFile.c_str());
      run(3);
      say("after loading, the contents are still in their stations",
          read && at(Sv::B_FURNACE).key == fk && s.furnaces[fk].ores == 2 && at(Sv::B_CHEST).key == ck && s.chests[ck][Sv::STONE] == 7 &&
              at(Sv::B_RACK).key == rk && s.racks[rk].hides == 3);
      s.racks[rk] = {};
      s.furnaces[fk] = {};
      say("after loading: smelt, forge, rack, chest, bed", smelt() && smith() && rack() && chest() && sleep());

      // broken with things in them
      s.have[Sv::HAMMER] = 1;
      auto breakIt = [&](int shape) {
        go(shape);
        s.hand = Sv::HAMMER;
        run(2);
        const size_t n = s.things.size();
        in.key['E'] = true;
        in.hit['E'] = true;
        run(2);
        in.left = true;
        run(1);
        in.left = false;
        in.key['E'] = false;
        run(3);
        const bool gone_ = s.things.size() == n - 1;
        if (!gone_) {
          int pi, ti;
          const bool seen = G.lookedAt(pi, ti, 4.5f);
          note("  not broken: %s | %s | hand %d building %d making %d menu %d seen %d piece %d thing %d\n", G.prompt.c_str(),
               G.told, s.hand, s.building, s.making, (int)menuOpen, (int)seen, pi, ti);
        }
        if (menuOpen) G.setMenu(false), run(3);
        s.hand = -1;
        return gone_;
      };
      s.chests[ck][Sv::STONE] = 7;
      s.have[Sv::STONE] = 0;
      bool got = breakIt(Sv::B_CHEST);
      say("a broken chest gives back what was in it", got && s.have[Sv::STONE] >= 7 && !s.chests.count(ck));
      s.furnaces[fk].ore = Sv::IRON;
      s.furnaces[fk].ores = 2;
      s.have[Sv::IRON] = 0;
      got = breakIt(Sv::B_FURNACE);
      say("a broken furnace gives back the ore", got && s.have[Sv::IRON] == 2 && !s.furnaces.count(fk));
      s.racks[rk].hides = 3;
      s.have[Sv::HIDE] = 0;
      got = breakIt(Sv::B_RACK);
      say("a broken rack gives back the hides", got && s.have[Sv::HIDE] == 3 && !s.racks.count(rk));
      s.have[Sv::IRON_BAR] = 10;
      go(Sv::B_ANVIL);
      make(Sv::NAILS);
      const int bars = s.have[Sv::IRON_BAR];
      s.work.heat = 0;
      got = breakIt(Sv::B_ANVIL);
      say("a broken anvil gives back the bar on it", got && s.work.shape < 0 && s.have[Sv::IRON_BAR] > bars);
      got = breakIt(Sv::B_BED);
      say("a broken bed is no place to wake any more", got && planet::dot(s.bed, s.bed) < 0.5);
    }
  }
  return log;
}
