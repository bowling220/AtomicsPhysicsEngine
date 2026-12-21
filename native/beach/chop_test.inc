// --beach-shot terrain chop: a palm is chopped with the axe, falls, lies still and is cut into logs. Measures the fall: the
// pieces must keep together, the fall must take as long as a trunk of that length needs, and nothing may sink into the ground or
// jump. Writes docs\chop_<view>.png. Included by beachmap.cpp.
std::string testChop(void (*pump)()) {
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
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\chop_" + n + L".png";
    run(2);
  };
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto flat = [](D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); };
  auto apart = [](D3 p, D3 q) {
    const D3 d = p - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  };
  auto add = [](Vec3 p, Vec3 d, float s) { return Vec3{ p.x + d.x * s, p.y + d.y * s, p.z + d.z * s }; };

  struct Piece {
    int id;
    Vec3 p, up;
    float half, r, m;
    float q[4];
    float mark, a, b, crown, v;
  };

  auto pieces = [&] {
    const auto B = ctx.read(G.beach.B[G.beach.b]), K = ctx.read(G.beach.RK);
    std::vector<Piece> o;
    for (int i = 0; i < 224; i++) {
      const float *r = &B[i * 20], *k = &K[i * 48];
      if (r[3] != 11) continue;
      const float x = r[4], y = r[5], z = r[6], w = r[7];
      o.push_back({ i,
                    { r[0], r[1], r[2] },
                    { 1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y) },
                    r[16],
                    r[17],
                    r[19],
                    { x, y, z, w },
                    k[0],
                    k[1],
                    k[2],
                    k[3],
                    std::hypot(r[8], std::hypot(r[9], r[10])) });
    }
    std::sort(o.begin(), o.end(), [](const Piece& a, const Piece& b) { return a.a != b.a ? a.a < b.a : a.crown < b.crown; });
    return o;
  };
  auto gap = [&](const std::vector<Piece>& o) {
    float most = 0;
    for (size_t i = 0; i + 1 < o.size(); i++)
      if (o[i].mark == o[i + 1].mark && o[i + 1].crown < 0.5f) {
        const Vec3 e = add(o[i].p, o[i].up, o[i].half), f = add(o[i + 1].p, o[i + 1].up, -o[i + 1].half);
        most = std::max(most, std::hypot(e.x - f.x, std::hypot(e.y - f.y, e.z - f.z)));
      }
    return most;
  };
  run(100);
  const auto& t = G.W.wood.t;
  planet::Wood::Tree k{};
  double best = 1e9;
  for (const auto& o : t)
    if (o.kind == 24) {
      const planet::Palm p(24, o.y, o.size);
      const double s = std::fabs(p.H - 7.5) + 0.02 * apart(o.n, G.home[1]);
      if (s < best) {
        best = s;
        k = o;
      }
    }
  if (k.kind < 0) {
    set_ = keep;
    G.give();
    return "there are palms FAILED\n";
  }
  const planet::Palm P(24, k.y, k.size);
  note("  a palm %.2f m high that leans %.2f m, %.2f m thick at the axe\n", P.H, P.out(1), 2 * P.thick(1 / P.H));
  const D3 s0 = flat(G.W.sun0, k.n), side = planet::cross(s0, k.n);
  double x, z;
  auto stand = [&](double off, double turn, float up, float at) {
    const D3 from = planet::unit(k.n + (s0 * std::cos(turn) + side * std::sin(turn)) * (off / planet::R));
    G.placeOn(from, flat(k.n - from, from), up);
    G.fly = true;
    run(6);
    G.W.chart.at(k.n, x, z);
    G.lookAt(G.eye, { (float)x, float(k.y - G.W.datum + at), (float)z });
  };
  stand(1.5, 0.9, 1.5f, 0.9f);
  run(70);
  const float* st = G.beach.stateAt(23);
  note("  looking at place %.0f, height %.2f, %.2f m away\n", st[0], st[1], st[3]);
  say("the axe finds the trunk", st[0] > 0.5f);
  G.power = Game::AXE;
  G.using_ = false;
  in.key['Y'] = true;
  int frames = 0;
  bool shown = false;
  while (frames < 1500 && !G.beach.logs) {
    run(1);
    frames++;
    const auto it = G.W.wood.cuts.empty() ? G.W.wood.cuts.end() : G.W.wood.cuts.begin();
    if (!shown && it != G.W.wood.cuts.end() && it->second.deep > 0.4f) {
      shown = true;
      in.key['Y'] = false;
      run(20);
      pic(L"notch");
      in.key['Y'] = true;
    }
  }
  in.key['Y'] = false;
  say("it comes down", G.beach.logs);
  const auto c0 = G.W.wood.cuts.empty() ? planet::Cut{} : G.W.wood.cuts.begin()->second;
  note("  after %.1f s of chopping\n", frames / 60.f);
  // from the side, so the fall is seen
  run(2);
  auto o = pieces();
  if (o.empty()) {
    set_ = keep;
    G.give();
    return log;
  }
  {
    const Vec3 u = o[0].up, p0 = o[0].p;
    const float l = std::max(0.05f, std::hypot(u.x, u.z));
    G.W.chart.at(k.n, x, z);
    const Vec3 mid{ p0.x + u.x / l * 2.5f, 0, p0.z + u.z / l * 2.5f },
        e{ mid.x - u.z / l * 10, G.groundAt(mid.x, mid.z) + 1.9f, mid.z + u.x / l * 10 };
    G.eye = e;
    G.lookAt(e, { mid.x, e.y + 1.0f, mid.z });
  }
  run(1);
  note("  %d pieces, %.0f kg\n", (int)o.size(), [&] {
    float m = 0;
    for (auto& q : o) m += q.m;
    return m;
  }());
  float top0 = 0, most = 0, fast = 0, down = -1;
  const float gy = float(k.y - G.W.datum);
  for (int f = 0; f < 300; f++) {
    run(1);
    if (f % 6 == 0 || f < 3) {
      o = pieces();
      most = std::max(most, gap(o));
      if (o.empty()) break;
      const Piece& c = o.back();
      fast = std::max(fast, c.v);
      const float up = c.p.y - gy;
      if (f == 0) top0 = up;
      if (down < 0 && up < 0.35f * top0) down = f / 60.f;
      if (f % 30 == 0)
        note("  %.1f s: crown %.2f m up, %.1f m/s, foot tilted %.0f degrees\n", f / 60.f, up, c.v,
             std::acos(std::clamp(o[0].up.y, -1.f, 1.f)) * 57.3f);
    }
    if (f == 36) pic(L"falling_1");
    if (f == 66) pic(L"falling_2");
    if (f == 84) pic(L"falling_3");
  }
  pic(L"down");
  o = pieces();
  float low = 9, quick = 0;
  int groups = 0;
  std::vector<float> marks;
  for (auto& q : o) {
    low = std::min(low, q.p.y - G.groundAt(q.p.x, q.p.z));
    quick = std::max(quick, q.v);
    if (std::find(marks.begin(), marks.end(), q.mark) == marks.end()) marks.push_back(q.mark);
  }
  groups = (int)marks.size();
  note(
      "  down after %.2f s, crown at most %.1f m/s, widest gap %.1f mm, %d parts, lowest middle %.2f m over the ground, still "
      "moving %.2f m/s\n",
      down, fast, most * 1000, groups, low, quick);
  say("it falls over in 1 to 6 seconds", down > 0.8f && down < 6);
  say("the pieces keep together", most < 0.03f);
  say("no faster than a real fall", fast > 3 && fast < 1.3f * std::sqrt(3 * 9.81f * P.H));
  say("it lies on the ground, not in it", low > -0.12f && low < 1.0f);
  say("it comes to rest", quick < 0.15f);
  stand(1.6, 0.9, 1.6f, 0.5f);
  run(50);
  pic(L"stump");
  if (o.size() > 4) {  // chop the trunk where it lies
    const Piece q = o[o.size() / 2];
    const Vec3 e{ q.p.x + 0.9f * q.up.z, q.p.y + 1.25f, q.p.z - 0.9f * q.up.x };
    G.lookAt(e, add(q.p, q.up, 0.1f));
    run(60);
    G.using_ = false;
    in.key['Y'] = true;
    run(150);
    in.key['Y'] = false;
    run(10);
    pic(L"log_notch");
    in.key['Y'] = true;
    run(330);
    in.key['Y'] = false;
    run(60);
    pic(L"logs");
    const auto n = pieces();
    std::vector<float> m2;
    for (auto& w : n)
      if (std::find(m2.begin(), m2.end(), w.mark) == m2.end()) m2.push_back(w.mark);
    note("  %d pieces in %d parts after chopping the log\n", (int)n.size(), (int)m2.size());
    say("the axe cuts the trunk into logs", (int)m2.size() > groups);
  }
  stand(9, 1.6, 2.2f, 0.4f);
  run(50);
  pic(L"after");
  // still a stump when you have been away
  const auto who = std::array<int, 3>{ k.face, k.i, k.j };
  G.placeOn(planet::unit(k.n + s0 * (1500 / planet::R)), s0, 1.7);
  run(60);
  stand(9, 1.6, 2.2f, 0.4f);
  run(90);
  say("a felled palm stays felled", G.W.wood.cuts.count(who) && G.W.wood.cuts[who].deep >= 1);
  pic(L"back");
  (void)c0;
  G.waves = 1;
  set_ = keep;
  G.give();
  return log;
}
