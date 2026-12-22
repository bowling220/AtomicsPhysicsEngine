// --beach-shot terrain props: what people left on the planet (shaders/props.glsl). Finds one of each, looks at it from near by
// and writes docs\prop_<name>.png; then walks into some and throws a ball at them. Included by beachmap.cpp.
std::string testProps(void (*pump)()) {
  using planet::D3;
  static const wchar_t* NAME[] = { L"torii", L"lantern", L"boat", L"well", L"mill", L"dolmen", L"ruin", L"igloo", L"lighthouse" };
  static const float BACK[] = { 8, 3.4f, 4.6f, 4.6f, 17, 6.5f, 11, 6.5f, 24 },
                     UP[] = { 2.2f, 1.1f, 0.5f, 1.2f, 5.6f, 1.2f, 2.0f, 0.9f, 7.5f };
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[Settings::WEATHER] = 1;
  G.give();
  std::string log;
  char b[200];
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
  const auto& wood = G.W.wood;
  // one of each in daylight, from all over the planet
  planet::Wood::Site found[9];
  int count[9] = {}, lots = 0;
  for (uint32_t k = 0; k < 60000; k++) {
    const int face = k % 6, i = int(k * 2654435761u >> 12) % planet::Wood::LOTS,
              j = int(k * 1597334677u >> 11) % planet::Wood::LOTS;
    const planet::Wood::Site s = planet::Wood::choose(face, i, j);
    lots++;
    if (s.what < 0) continue;
    count[s.what]++;
    if (found[s.what].what < 0 && planet::dot(G.W.sun0, s.n) > 0.45 && planet::dot(G.W.sun0, s.n) < 0.85 &&
        (s.what != 8 || s.y < 9))
      found[s.what] = s;
    bool all = true;
    for (const auto& f : found) all &= f.what >= 0;
    if (all && k > 3000) break;
  }
  int sum = 0;
  for (int w = 0; w < 9; w++) {
    snprintf(b, sizeof b, "  %-12ls %5d in %d squares\n", NAME[w], count[w], lots);
    log += b;
    sum += count[w];
  }
  for (int w = 0; w < 9; w++) {
    if (found[w].what < 0) {
      snprintf(b, sizeof b, "%ls stands somewhere", NAME[w]);
      say(b, false);
      continue;
    }
    const D3 n = found[w].n;
    // from its front, a little to the side, the sun not in the picture if that can be had
    D3 east = planet::unit(planet::cross(std::fabs(n.y) < 0.9 ? D3{ 0, 1, 0 } : D3{ 1, 0, 0 }, n));
    G.placeOn(n, east, 1.7);
    G.fly = true;
    run(3);
    double x, z;
    G.W.chart.at(n, x, z);
    const float a = (found[w].turn + 0.09f) * 6.2832f, r = BACK[w];
    const D3 at = G.W.chart.dir(x + std::cos(a) * r, z + std::sin(a) * r);
    G.placeOn(at, planet::unit(n - at), 1.7);
    G.fly = true;
    run(2);
    G.W.chart.at(n, x, z);
    G.yaw = (float)std::atan2(x - G.eye.x, z - G.eye.z);
    const float foot = float(found[w].y - G.W.datum);
    G.eye.y = std::max(G.eye.y, foot + (w == 8 ? 11.f : w == 4 ? 2.2f : 1.5f));
    G.pitch = std::atan2(foot + UP[w] - G.eye.y, r);
    run(170);
    for (int k = 0; k < 224; k++) {  // what moves here
      const float* q = G.beach.stateAt(32 + k);
      if ((int)q[3] == 0) continue;
      const float d = std::hypot(q[0] - (float)x, q[2] - (float)z);
      if (d < 9) {
        snprintf(b, sizeof b, "    body %d of kind %d, %.2f m from its middle, %.2f above its foot\n", k, (int)q[3], d,
                 q[1] - foot);
        log += b;
      }
    }
    G.shot = docs + L"\\prop_" + NAME[w] + L".png";
    run(1);
    snprintf(b, sizeof b, "%ls is in the table of the card", NAME[w]);
    say(b, G.beach.pg.propN[0] > 0 && int(G.beach.pg.props[0][3]) == w);
    const float* hit = G.beach.stateAt(18);
    snprintf(b, sizeof b, "  you point at kind %.0f, part %.0f, %.1f m away\n", hit[3], G.beach.stateAt(22)[3],
             G.beach.stateAt(22)[0]);
    log += b;
    if (w != 0 && w != 6) say("the pointer meets it", hit[3] == 7);
    if (w == 1 || w == 3) {  // a ball thrown at it does not come through
      G.toss(2, 0.19f, 10);
      float far_ = 0;
      const float X = std::sin(G.yaw), Z = std::cos(G.yaw);
      run(6);
      int slot = -1;
      float nearest = 6;
      for (int k = 0; k < 224; k++) {
        const float* q = G.beach.stateAt(32 + k);
        const float d = std::hypot(q[0] - G.eye.x, q[2] - G.eye.z);
        if ((int)q[3] == 2 && d < nearest) slot = k, nearest = d;
      }
      for (int i = 0; i < 90 && slot >= 0; i++) {
        run(1);
        G.W.chart.at(n, x, z);
        const float* q = G.beach.stateAt(32 + slot);
        const float along = (q[0] - (float)x) * X + (q[2] - (float)z) * Z, side = (q[0] - (float)x) * Z - (q[2] - (float)z) * X;
        if (std::fabs(side) < 0.25f && q[1] < foot + 0.8f * UP[w] * 2) far_ = std::max(far_, along + 10);
      }
      snprintf(b, sizeof b, "  the ball (body %d) comes to %.2f m of its middle\n", slot, far_ - 10);
      log += b;
      say("a thrown ball does not go through", slot >= 0 && far_ < 10);
    }
    if (w == 1 || w == 3 || w == 5) {  // walk straight at it: you must not come through
      G.fly = false;
      G.pitch = 0;
      run(20);
      in.key['W'] = true;
      float least = 1e9f;
      for (int i = 0; i < 300; i++) {
        run(1);
        G.W.chart.at(n, x, z);
        G.yaw = (float)std::atan2(x - G.eye.x, z - G.eye.z);
        least = std::min(least, (float)std::hypot(x - G.eye.x, z - G.eye.z));
      }
      in.key['W'] = false;
      snprintf(b, sizeof b, "  %ls: you come as near as %.2f m to its middle\n", NAME[w], least);
      log += b;
      if (w == 5) say("you can walk into it", least < 0.5f);
      else say("it stops you", least > (w == 3 ? 0.9f : 0.3f));
    }
  }
  set_ = keep;
  G.give();
  return log;
}
