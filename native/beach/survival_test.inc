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
        pic(L"c5_dig");
        in.left = false;
        run(60);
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
          if (y < 1.5 || y > 60 || planet::swamp(n, 99) > 0.2) {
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
      return want(shape, 3.f * cell, 0, up, W_(3.f * cell + u, up + 0.25f, v), i, j, k, side);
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
    for (int i = 0; i < 400 && u > 0.4f; i++) {
      in.key['W'] = true;
      run(1);
      frame();
      inAxes(o, turn, G.eye, u, v);
      if (i == 40) pic(L"b5_stairs");
    }
    in.key['W'] = false;
    run(20);
    note("  walked up: at u %.2f, feet %.2f over the first floor's base\n", u, G.eye.y - 1.6f - o.y);
    say("you can walk up the stairs", u < 1.2f && std::fabs(G.eye.y - 1.6f - o.y - 2.9f) < 0.2f);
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
  }
  return log;
}
