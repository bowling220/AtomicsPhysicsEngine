// --beach-shot terrain ice : the frozen lake under blows. Cracks from a hammer, a hole with floating slabs from more of them, a
// blast, the laser, a crate that falls on it.
// --beach-shot terrain blobs: a floating ball of every material, whole and pulled out long. Both write docs\ice_*.png,
// docs\blob_*.png. Included by beachmap.cpp.
std::string testIce(void (*pump)()) {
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
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\ice_" + n + L".png";
    run(2);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  auto off = [&](D3 n, double dx, double dz) {
    D3 ax, az;
    planet::Chart::of(n).axes(n, ax, az);
    return planet::unit(n + ax * (dx / planet::R) + az * (dz / planet::R));
  };
  auto H = [](D3 p) { return planet::height(p, true); };
  D3 lake = home;
  bool got = false;
  for (int r = 1; r <= 900 && !got; r++) {
    const int n = 8 * r;
    for (int i = 0; i < n && !got; i++) {
      const double a = 2 * planet::PI * i / n;
      const D3 p = planet::unit(home + cx * (std::cos(a) * r * 60 / planet::R) + cz * (std::sin(a) * r * 60 / planet::R));
      if (planet::clime(p).cold > 0.95 && planet::oasis(p) > 0.9 && H(p) == planet::ICE && H(off(p, 40, 0)) == planet::ICE &&
          H(off(p, 120, 0)) > 2) {
        lake = p;
        got = true;
      }
    }
  }
  if (!got) {
    say("a frozen lake was found", false);
    return log;
  }
  G.placeOn(lake, planet::unit(G.W.sun0 - lake), 1.7);
  G.fly = false;
  G.yaw += 2.3f;
  G.pitch = -0.62f;
  run(100);
  const float yaw = G.yaw;

  struct Slabs {
    int n, low;
    float top;
  };

  const float sea = float(-G.W.datum);
  auto slabs = [&] {
    const auto B = ctx.read(G.beach.B[G.beach.b]), K = ctx.read(G.beach.RK);
    Slabs s{ 0, 0, 0 };
    for (int i = 97; i < 224; i++)
      if (B[i * 20 + 3] == 1 && K[i * 48 + 19] == 917) {
        s.n++;
        s.low += B[i * 20 + 1] < sea - 0.4f;
        s.top = std::max(s.top, B[i * 20 + 1] - sea);
      }
    return s;
  };
  auto holes = [&] {
    const auto s = ctx.read(G.beach.S[G.beach.s]), m = ctx.read(G.beach.M[G.beach.s]);
    int n = 0;
    for (size_t i = 0; i < s.size(); i += 4) n += s[i] + G.W.datum < -1.0 && std::fabs(m[i + 3] + G.W.datum - planet::ICE) < 1e-3;
    return n;
  };
  auto hit = [&](int P) {
    G.power = P;
    G.using_ = false;
    in.key['Y'] = true;
    run(2);
    in.key['Y'] = false;
    run(2);
  };
  auto speed = [&](const char* n) {
    const auto t0 = std::chrono::steady_clock::now();
    run(40);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
    note("  %s: %.1f ms a frame, %.0f fps\n", n, ms, 1000 / ms);
  };
  speed("whole ice");
  const int h0 = holes();
  hit(Game::HAMMER);
  pic(L"hammer_1");
  run(30);
  pic(L"hammer_2");
  note("  one blow: %d cracks, %.2f m far\n", (int)G.blows.size(), G.blows.empty() ? 0 : G.blows[0].reach);
  say("a hammer cracks the ice and does not break it", G.blows.size() == 1 && holes() == h0);
  for (int i = 0; i < 4; i++) {
    hit(Game::HAMMER);
    run(12);
  }
  pic(L"hammer_3");
  run(40);
  Slabs s = slabs();
  const int h1 = holes();
  note("  five blows: a hole of %d cells, %d pieces, highest %.2f m\n", h1, s.n, s.top);
  say("more blows break a hole", h1 > 20 && s.n > 0);
  run(120);
  pic(L"hammer_4");
  G.yaw = yaw + 1.6f;
  G.pitch = -0.35f;
  run(40);
  const Vec3 f = G.fwd();
  const float bx = G.eye.x + f.x * 5.5f, bz = G.eye.z + f.z * 5.5f;
  G.boom({ bx, sea + float(planet::ICE) + 0.1f, bz }, 1.2f);
  run(7);
  pic(L"blast_1");
  run(26);
  pic(L"blast_2");
  run(200);
  pic(L"blast_3");
  s = slabs();
  const int h2 = holes();
  note("  blast: %d cells open, %d pieces, %d of them sunk, highest %.2f m\n", h2, s.n, s.low, s.top);
  say("a blast breaks the ice into slabs that float", h2 > h1 + 400 && s.n > 8 && s.low <= s.n / 5 && s.top < 0.5f);
  speed("a broken lake");
  {
    const Vec3 e = G.eye;
    const float y0 = G.yaw, p0 = G.pitch;
    G.fly = true;
    G.eye = { bx - f.x * 2.0f, sea + 0.75f, bz - f.z * 2.0f };
    G.lookAt(G.eye, { bx, sea, bz });
    run(50);
    pic(L"slabs");
    G.eye = { bx - f.x, sea + 6, bz - f.z };
    G.lookAt(G.eye, { bx, sea, bz });
    run(40);
    pic(L"above");
    G.eye = e;
    G.yaw = y0;
    G.pitch = p0;
    G.fly = false;
  }
  G.yaw = yaw + 3.1f;
  G.pitch = -0.45f;
  run(40);
  const int h3 = holes();
  in.key['L'] = true;
  for (int i = 0; i < 110; i++) {
    G.yaw += 0.004f;
    run(1);
  }
  in.key['L'] = false;
  run(40);
  pic(L"laser");
  const int h4 = holes();
  note("  laser: %d more cells open\n", h4 - h3);
  say("the laser cuts through the ice", h4 > h3 + 20);
  G.yaw = yaw + 4.4f;
  G.pitch = -0.5f;
  run(40);
  const size_t n0 = G.blows.size();
  const Vec3 g = G.fwd();
  G.spawn[0] = G.eye.x + g.x * 3.5f;
  G.spawn[1] = sea + 6;
  G.spawn[2] = G.eye.z + g.z * 3.5f;
  G.spawn[3] = 1;
  G.spawnV[0] = G.spawnV[2] = 0;
  G.spawnV[1] = -2;
  G.spawnV[3] = 0.40f;
  G.nextSlot();
  run(150);
  pic(L"rock");
  Game::Blow hardest;
  for (size_t i = std::min(n0, G.blows.size()); i < G.blows.size(); i++)
    if (G.blows[i].E > hardest.E) hardest = G.blows[i];
  note("  a falling rock: %d new blows, the strongest %.0f J\n", (int)(G.blows.size() - n0), hardest.E);
  say("a heavy rock breaks through", hardest.hole > 0.3f);
  set_ = keep;
  G.give();
  return log;
}

std::string testBlobs(void (*pump)()) {
  using S = Settings;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\blob_" + n + L".png";
    run(2);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  run(120);
  const float brush = G.brush;
  for (int k = 0; k < 5; k++) {
    // sand, then earth, gravel, moss as painted on the ground first, then water
    static const wchar_t* name[5] = { L"sand", L"dirt", L"gravel", L"moss", L"water" };
    G.goTo(0);
    G.yaw += k == 4 ? 0.f : 3.1f;
    G.pitch = k == 4 ? -0.16f : -0.5f;
    if (k == 4) {
      in.key['W'] = true;
      for (int i = 0; i < 900 && G.beach.stateAt(1)[1] < G.beach.stateAt(1)[0] + 0.45f; i++) run(1);
      in.key['W'] = false;
      G.pitch = -0.45f;
    }
    run(60);
    if (k > 0 && k < 4) {
      G.stuff = k;
      G.brush = 0.45f;
      in.right = true;
      run(50);
      in.right = false;
      run(60);
    }
    G.brush = 0.35f;
    in.left = true;
    run(50);
    const float held = G.beach.stateAt(2)[3];
    G.pitch = -0.05f;
    run(70);
    pic(name[k]);
    if (held != 7) note("%ls: nothing was taken up (%.0f)\n", name[k], held);
    const auto t0 = std::chrono::steady_clock::now();
    run(30);
    note("%ls: %.1f ms a frame\n", name[k],
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 30);
    G.keepOrb = G.strand = true;
    G.orbBase = std::cbrt(std::max(0.01f, G.beach.stateAt(12)[0]) * 0.001f / 4.19f);
    const float z = 1.0f + 2 * G.orbBase;
    for (int i = 0; i <= 70; i++) {
      const float w = G.orbBase + 0.011f * i;
      G.endA = { -w, -0.10f, z };
      G.endB = { w, 0.02f, z };
      in.loose = true;
      run(1);
    }
    run(30);
    pic(std::wstring(name[k]) + L"_long");
    in.loose = false;
    G.keepOrb = G.strand = false;
    in.left = false;
    run(30);
  }
  G.brush = brush;
  G.stuff = 0;
  set_ = keep;
  G.give();
  return log;
}
