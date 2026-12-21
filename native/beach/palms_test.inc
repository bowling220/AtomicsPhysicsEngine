// --beach-shot terrain palm [before]: the palms and the loose rocks from fixed places, for comparing two builds. With "before"
// the pictures are named _before, otherwise _after. Writes docs\palm_<view>_<before|after>.png. Included by beachmap.cpp.
std::string testPalms(void (*pump)()) {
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
  const wchar_t* end = wcsstr(GetCommandLineW(), L" before") ? L"_before.png" : L"_after.png";
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\palm_" + n + end;
    run(2);
  };
  auto speed = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(90);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 90;
    snprintf(b, sizeof b, "  %-34s %6.2f ms, %.0f fps\n", what, ms, 1000 / ms);
    log += b;
  };
  // only one half of it
  const bool trees = !wcsstr(GetCommandLineW(), L" stones"), stones = !wcsstr(GetCommandLineW(), L" trees");
  // the thickest grove near the start, the same one every time: the tall palm with the most others within 25 m
  run(240);
  const auto& t = G.W.wood.t;
  auto best = [&](int kind, auto score) {
    const planet::Wood::Tree* f = nullptr;
    double most = -1e9;
    for (const auto& k : t)
      if (k.kind == kind) {
        const double s = score(k);
        if (s > most || s == most && f && std::make_pair(k.i, k.j) < std::make_pair(f->i, f->j)) {
          most = s;
          f = &k;
        }
      }
    return f ? *f : planet::Wood::Tree{};
  };
  auto apart = [](D3 p, D3 q) {
    const D3 d = p - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  };
  const auto tall = best(24, [&](const auto& k) {
    int n = 0;
    for (const auto& o : t)
      if (o.kind >= 24 && apart(o.n, k.n) < 25) n++;
    return double(std::min(n, 9));
  });
  if (tall.kind < 0) {
    set_ = keep;
    G.give();
    return "there are palms FAILED\n";
  }
  const auto young = best(25, [&](const auto& k) { return -apart(k.n, tall.n); });
  const D3 sea = G.home[0];
  auto flat = [](D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); };
  // an eye `off` metres from the tree, turned `turn` from the direction of the sun, `up` metres over the ground there, looking at
  // a height of the tree
  auto see = [&](const planet::Wood::Tree& k, double off, double turn, float up, float at, const wchar_t* name) {
    const D3 s = flat(G.W.sun0, k.n), r = planet::cross(s, k.n),
             from = planet::unit(k.n + (s * std::cos(turn) + r * std::sin(turn)) * (off / planet::R));
    G.placeOn(from, flat(k.n - from, from), up);
    G.fly = true;
    run(6);
    double x, z;
    G.W.chart.at(k.n, x, z);
    G.lookAt(G.eye, { (float)x, float(k.y - G.W.datum + at), (float)z });
    run(150);
    pic(name);
  };
  if (trees) {
    see(tall, 30, 0.9, 1.7f, 5.0f, L"grove");
    speed("in front of the grove");
    see(tall, 9, 0.8, 1.7f, 5.5f, L"one");
    speed("under one palm");
    see(tall, 5, 0.6, 1.7f, 7.5f, L"crown");
    see(tall, 1.5, 0.5, 1.5f, 1.2f, L"trunk");
    see(tall, 10, 3.0, 1.7f, 5.5f, L"against_sun");
    see(tall, 140, 1.2, 4.0f, 4.0f, L"far");
    if (young.kind > 0) see(young, 6, 0.8, 1.6f, 1.6f, L"young");
    see(tall, 14, 0.7, 12.0f, 0.0f, L"shade");
  }
  if (!stones) {
    set_ = keep;
    G.give();
    return log;
  }
  // the rockiest stretch of coast near the start, as in rocks_test.inc, and the stones lying there
  const D3 start = G.home[1];
  auto off = [&](D3 n, double ahead, double right) {
    const D3 f = flat(sea - n * planet::dot(sea, n), n), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  D3 cove = start;
  double most = -1;
  for (int i = 0; i < 60000; i++) {
    const D3 q = off(start, -1500 + 12.0 * (i % 250), (i / 250 - 120) * 25.0);
    const double y = planet::height(q, true);
    if (y < 0.5 || y > 1.5) continue;
    const double r = planet::noise(6, q) * 0.75 + planet::noise(7, q) * 0.45;
    if (r > most) {
      most = r;
      cove = q;
    }
  }
  G.placeOn(cove, flat(G.W.sun0, cove) * -1.0, 1.7);
  G.fly = true;
  G.pitch = -0.18f;
  run(200);
  pic(L"cove");
  speed("in the cove");
  G.yaw += 1.57f;
  run(60);
  pic(L"cove_side");
  const auto B = ctx.read(G.beach.B[G.beach.b]);

  struct St {
    float s;
    int i;
  };

  std::vector<St> big, mid;
  for (int i = 0; i < 128; i++) {
    const float* r = &B[i * 20];
    if (r[3] != 1 || r[1] + G.W.datum < 0.9) continue;
    const float d = std::hypot(r[0] - G.eye.x, r[2] - G.eye.z);
    (r[17] > 0.3f ? big : mid).push_back({ d, i });
  }
  auto near_ = [](const St& p, const St& q) { return p.s < q.s; };
  std::sort(big.begin(), big.end(), near_);
  std::sort(mid.begin(), mid.end(), near_);
  D3 cx, cz;
  G.W.chart.axes(cove, cx, cz);
  const float an = float(std::atan2(planet::dot(G.W.sun0, cx), planet::dot(G.W.sun0, cz))) + 0.7f;
  for (int k = 0; k < 7; k++) {
    const bool little = k == 6;
    const auto& L = little ? mid : big;
    const size_t at = little ? 0 : k;
    if (at >= L.size()) continue;
    const float* r = &B[L[at].i * 20];
    const float wide = std::max(r[16], r[18]), away = little ? 0.7f : wide + 1.0f;
    G.lookAt({ r[0] + std::sin(an) * away, r[1] + (little ? 0.45f : r[17] + 0.35f), r[2] + std::cos(an) * away },
             { r[0], r[1], r[2] });
    run(60);
    snprintf(b, sizeof b, "  rock %d: half sizes %.2f %.2f %.2f\n", k, r[16], r[17], r[18]);
    log += b;
    pic((L"rock_" + std::to_wstring(k)).c_str());
  }
  set_ = keep;
  G.give();
  return log;
}
