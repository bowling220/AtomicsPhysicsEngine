// The sandbox loop, over and over with the real controls: take a clump, shape it with the wheel, throw it, fill a bucket, pour it
// out. Included by beachmap.cpp. Nothing may be lost, and what you throw has to fly like a thrown thing.
std::string testLoop(void (*pump)(), int rounds) {
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = 0;
  bool all = true;
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
    all = all && good;
  };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* n) {
    G.shot = docs + L"\\loop_" + n + L".png";
    run(1);
  };

  struct Blob {
    int id = -1;
    float p[3] = {}, v[3] = {}, r[3] = {};
    double kg = 0, units = 0, mix[4] = {};
  };

  auto blob = [&](int i) {
    Blob a;
    if (i < 120 || i > 127) return a;
    const auto B = ctx.read(G.beach.B[G.beach.b]), K = ctx.read(G.beach.RK);
    const float* q = &B[size_t(i) * 20];
    if (q[3] != 7) return a;
    a.id = i;
    for (int k = 0; k < 3; k++) {
      a.p[k] = q[k];
      a.v[k] = q[8 + k];
      a.r[k] = q[16 + k];
    }
    a.kg = q[19];
    for (int k = 0; k < 4; k++) a.mix[k] = K[size_t(i) * 48 + k];
    a.units = K[size_t(i) * 48 + 4];
    return a;
  };
  auto inHand = [&] {
    run(2);
    return blob(int(G.beach.stateAt(2)[0]) - 1);
  };
  auto ground = [&] {
    const auto S = ctx.read(G.beach.S[G.beach.s]);
    double v = 0;
    for (size_t i = 0; i < S.size(); i += 4) v += S[i];
    return v * 2.5;
  };
  auto inside = [&](int slot) {
    const auto v = ctx.read(G.beach.BIN);
    double n = 0;
    for (int k = 1; k < 5; k++) {
      uint32_t u;
      memcpy(&u, &v[size_t(slot) * 8 + k], 4);
      n += u / 1048576.0 * 2.5;
    }
    uint32_t u0;
    memcpy(&u0, &v[size_t(slot) * 8], 4);
    return std::pair<double, double>(n, u0 / 1048576.0 * 2.5);
  };
  const Vec3 eye0 = G.eye;
  const float yaw0 = G.yaw, pitch0 = G.pitch, waves0 = G.waves;
  G.waves = 0;
  G.fly = true;
  // a dry level place, 6 x 4 m
  {
    const planet::D3 start = G.home[1], sea = G.home[0], side = planet::cross(sea, start);
    planet::D3 dry = start;
    double best = 1e9;
    for (int i = 0; i < 4000; i++) {
      const planet::D3 q = planet::unit(start - sea * ((12 + (i % 80) * 3) / planet::R) + side * ((i / 80 - 25) * 6 / planet::R));
      double lo = 1e9, hi = -1e9;
      for (int k = 0; k < 9; k++) {
        const double h =
            planet::height(planet::unit(q + sea * ((k % 3 - 1) * 3 / planet::R) + side * ((k / 3 - 1) * 3 / planet::R)));
        lo = std::min(lo, h);
        hi = std::max(hi, h);
      }
      const double s = hi - lo + (lo < 1.6 ? 10 : 0);
      if (s < best) {
        best = s;
        dry = q;
      }
    }
    G.placeOn(dry, sea, 1.6);
  }
  G.pitch = -0.2f;
  G.fly = true;
  run(90);
  const float gy = G.beach.stateAt(1)[0], ux = std::sin(G.yaw), uz = std::cos(G.yaw), rx = -uz, rz = ux;
  const Vec3 o{ G.eye.x, gy, G.eye.z };
  auto at = [&](float f, float r, float y) { return Vec3{ o.x + ux * f + rx * r, gy + y, o.z + uz * f + rz * r }; };
  G.lookAt(at(-1.2f, -1.2f, 1.6f), at(0.4f, -1.2f, 0));
  run(20);
  G.put(8, at(0.4f, -1.2f, 0.45f));
  const int bucket = G.slot;
  run(90);
  const char* names[4] = { "sand", "dirt", "gravel", "moss" };
  double worstLost = 0, worstG = 0, leastSpeed = 99, mostSpeed = 0, worstRange = 0, leastFill = 99, mostFill = 0, worstPour = 0;
  int shaped = 0, thrown = 0, filled = 0, poured = 0, kinds = 0;
  const auto t0 = std::chrono::steady_clock::now();
  const double before = ground();
  for (int n = 0; n < rounds; n++) {
    const int k = n % 4;
    G.stuff = k;
    G.brush = 0.35f;
    const float s = 1.0f + 0.5f * (n % 3);
    // a pile of the material, and a clump out of it
    G.lookAt(at(-0.9f, s, 1.5f), at(0.7f, s, 0));
    run(10);
    in.right = true;
    run(30);
    in.right = false;
    run(50);
    const double v0 = ground() + inside(bucket).first;
    in.key[VK_SHIFT] = true;
    in.left = true;
    run(1);
    in.key[VK_SHIFT] = false;
    run(45);
    const Blob a = inHand();
    if (n == 0) pic(L"1_held");
    in.wheel = -100;
    run(25);
    const Blob flat = inHand();
    if (n == 0) pic(L"2_flat");
    in.wheel = 100;
    run(25);
    const Blob tall = inHand();
    if (n == 0) pic(L"3_tall");
    in.wheel = -6.25f;
    run(25);
    const Blob round = inHand();
    auto same = [&](const Blob& x) {
      return x.id == a.id && x.units == a.units && x.kg == a.kg &&
             std::fabs(double(x.r[0]) * x.r[1] * x.r[2] / (double(a.r[0]) * a.r[1] * a.r[2]) - 1) < 1e-3;
    };
    const bool shape = a.id >= 0 && same(flat) && same(tall) && same(round) && flat.r[1] < 0.55f * flat.r[0] &&
                       tall.r[1] > 1.9f * tall.r[0];
    shaped += shape;
    const double share = k ? a.mix[k - 1] : 1 - a.mix[0] - a.mix[1] - a.mix[2];
    kinds += share > 0.5;
    // throw it along the ground, away from the bucket, and follow it
    const float up = 0.10f + 0.15f * (n % 4);
    const Vec3 e = G.eye;
    G.lookAt(e, { e.x + ux, e.y + up, e.z + uz });
    run(25);
    const Blob ready = inHand();
    in.right = true;
    run(1);
    in.right = in.left = false;
    std::vector<Blob> path;
    for (int i = 0; i < 90; i++) {
      run(1);
      const Blob q = blob(a.id);
      if (q.id < 0) break;
      path.push_back(q);
      if (n == 0 && i == 8) pic(L"4_thrown");
      if (i > 4 && q.v[1] > path[path.size() - 2].v[1] + 0.05f) break;
    }
    double g = 0, speed = 0, range = 0;
    if (path.size() > 8) {
      const Blob &p = path[1], &q = path[path.size() - 3];
      const double t = (path.size() - 4 + (n == 0 && path.size() > 9 ? 1 : 0)) / 60.0;
      speed = std::sqrt(double(p.v[0]) * p.v[0] + p.v[1] * p.v[1] + p.v[2] * p.v[2]);
      g = (p.v[1] - q.v[1]) / t;
      const double fx = p.p[0] + p.v[0] * t, fy = p.p[1] + p.v[1] * t - 0.5 * 9.81 * t * t, fz = p.p[2] + p.v[2] * t;
      range = std::sqrt((fx - q.p[0]) * (fx - q.p[0]) + (fy - q.p[1]) * (fy - q.p[1]) + (fz - q.p[2]) * (fz - q.p[2]));
    }
    const bool flew = path.size() > 8 && std::fabs(g - 9.81) < 1.0 && speed > 5 && speed < 11 && range < 0.35;
    thrown += flew;
    worstG = std::max(worstG, std::fabs(g - 9.81));
    leastSpeed = std::min(leastSpeed, speed);
    mostSpeed = std::max(mostSpeed, speed);
    worstRange = std::max(worstRange, range);
    (void)ready;
    if (n == 0) {
      run(6);
      pic(L"5_landed");
    }
    run(150);
    const double v1 = ground() + inside(bucket).first;
    worstLost = std::max(worstLost, std::fabs(v1 - v0));
    // the bucket: a clump into it, then pick it up and pour it out
    G.lookAt(at(-0.9f, s, 1.5f), at(0.7f, s, 0));
    run(10);
    const double f0 = inside(bucket).first;
    in.left = true;
    run(40);
    auto B = ctx.read(G.beach.B[G.beach.b]);
    const float* q = &B[size_t(bucket) * 20];
    const Vec3 w{ q[0], q[1], q[2] };
    G.lookAt({ w.x - 0.95f * ux, w.y + 1.0f, w.z - 0.95f * uz }, { w.x, w.y + 0.33f, w.z });
    run(90);
    if (n == 0) pic(L"6_over_bucket");
    in.left = false;
    run(80);
    const double f1 = inside(bucket).first;
    if (n == 0) pic(L"7_bucket_full");
    filled += f1 - f0 > 3;
    leastFill = std::min(leastFill, f1 - f0);
    mostFill = std::max(mostFill, f1 - f0);
    // set down, not dropped: from higher up it falls over
    G.lookAt({ w.x - 1.1f * ux, w.y + 0.95f, w.z - 1.1f * uz }, { w.x, w.y, w.z });
    run(6);
    in.left = true;
    run(45);
    const bool got = int(G.beach.stateAt(2)[0]) == bucket + 1;
    G.lookAt(at(-1.3f, -1.2f, 1.5f), at(0.2f, -1.2f, 0.65f));
    run(50);
    in.right = true;
    run(60);
    if (n == 0) pic(L"8_pouring");
    run(130);
    in.right = false;
    run(70);
    for (int i = 0; i < 60; i++) {
      const float y = 0.65f - 0.0085f * i;
      G.lookAt(at(-1.0f, -1.2f, y + 0.65f), at(0.2f, -1.2f, y));
      run(1);
    }
    run(30);
    in.left = false;
    run(80);
    const double f2 = inside(bucket).first;
    poured += got && f2 < 0.3;
    worstPour = std::max(worstPour, f2);
    const double v2 = ground() + inside(bucket).first;
    worstLost = std::max(worstLost, std::fabs(v2 - v0));
    // set it upright again for the next round, where it belongs
    B = ctx.read(G.beach.B[G.beach.b]);
    q = &B[size_t(bucket) * 20];
    const float* h = G.beach.stateAt(2);
    if (!shape || !flew || f1 - f0 <= 3 || !got || f2 >= 0.3) {
      snprintf(b, sizeof b,
               "  round %d (%s): shape %d, throw %d (%.1f m/s, g %.2f, off by %.2f m, %zu frames), filled %.2f, taken %d, left "
               "%.2f, bucket at %.2f %.2f %.2f, hand %d\n",
               n + 1, names[k], shape, flew, speed, g, range, path.size(), f1 - f0, got, f2, q[0] - o.x, q[1] - gy, q[2] - o.z,
               (int)h[0]);
      log += b;
    }
  }
  const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  (void)before;
  snprintf(b, sizeof b,
           "  %d rounds in %.0f s. Throws: %.2f to %.2f m/s, gravity off by at most %.2f m/s2, path off by at most %.2f m. "
           "Bucket: %.2f to %.2f litres a clump, at most %.2f left after pouring. Most that went missing: %.4f litres\n",
           rounds, sec, leastSpeed, mostSpeed, worstG, worstRange, leastFill, mostFill, worstPour, worstLost);
  log += b;
  snprintf(b, sizeof b, "loop: the clump is the material you took it from (%d/%d)", kinds, rounds);
  {
    const std::string t = b;
    say(t.c_str(), kinds == rounds);
  }
  snprintf(b, sizeof b, "loop: the wheel shapes it, same volume and mass (%d/%d)", shaped, rounds);
  {
    const std::string t = b;
    say(t.c_str(), shaped == rounds);
  }
  snprintf(b, sizeof b, "loop: it flies and falls as it should (%d/%d)", thrown, rounds);
  {
    const std::string t = b;
    say(t.c_str(), thrown == rounds);
  }
  snprintf(b, sizeof b, "loop: ground dropped in the bucket stays in it (%d/%d)", filled, rounds);
  {
    const std::string t = b;
    say(t.c_str(), filled == rounds);
  }
  snprintf(b, sizeof b, "loop: the bucket pours out (%d/%d)", poured, rounds);
  {
    const std::string t = b;
    say(t.c_str(), poured == rounds);
  }
  say("loop: no ground is lost", worstLost < 0.05);
  G.stuff = 0;
  G.brush = 0.35f;
  G.eye = eye0;
  G.yaw = yaw0;
  G.pitch = pitch0;
  G.waves = waves0;
  G.fly = false;
  run(2);
  ui.verts.clear();
  return log;
}
