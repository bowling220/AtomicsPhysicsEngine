// --beach-shot tour action [draft [wide]] [numbers]: a film of two minutes with short scenes, into recordings\action\NN.mp4: the
// lands seen from between their flowers, moss, earth and gravel, rocks, crates and ice broken, a fast dive, the moon blown up over a
// meadow and the planet blown up from the moon. Nothing here
// shakes or nods: every way of the camera is a smooth curve, and the lens is told what to be sharp on. Included by tour.inc.

// low over the land, faster than one walks
Tour::Act Tour::glide(Way w, double speed, double pitch0, double pitch1, double turn0, double turn1, double rise) {
  return [=, this](float t) {
    const double s = speed * t, u = smooth(0, 1, t / length);
    const D3 n = off(w.from, w.to, s);
    stand(n, over(w, s) + rise * u, turned(level(w.to, n), n, turn0 + (turn1 - turn0) * u), pitch0 + (pitch1 - pitch0) * u,
          w.to * speed);
  };
}

void Tour::lens(float open, float sharp) {
  set_.v[S::FOCUS] = open;
  G.focusAt = sharp;
}

void Tour::cut(float in_, float out) {
  fadeIn = in_;
  fadeOut = out;
}

// a charge under the ground: earth flies, no fire
void Tour::puff(Vec3 p, float strength) {
  G.blastAt = p;
  G.blast = strength;
  G.sound.boom = 0.6f;
}

void Tour::action() {
  auto C = [](D3 p) { return planet::clime(p); };
  auto woods = [](D3 p, double y) { return planet::Wood::density(p, y); };
  set_.v[S::SHAKE] = 0;
  cut(0, 0);
  auto take = [&](int n) {  // the same dice for a scene, whichever scenes are filmed with it
    srand(100 + n);
    return wants(n);
  };
  if (take(40)) {  // out of space, down to the surf
    const double R = planet::R, ground = std::max(planet::height(off(start, sea, 1.2)), 0.0);
    sun(start, 30, true);
    lens(1, 200);
    go(start, sea, 400000);
    auto last = std::make_shared<D3>(start);
    cut(0.5f, 0);
    scene(40, "out of space", 6, 0.5f, [=, this](float t) {
      const double u = std::clamp(t / 6.0, 0.0, 1.0), k = 1 - std::pow(1 - u, 1.5),
                   h = 2.2 * std::exp(std::log(400000 / 2.2) * (1 - k)), dip = std::acos(R / (R + h)),
                   p = -std::min(1.53, dip * 1.15 + 0.07 + 0.16 * std::exp(-std::pow(std::log(h / 60.0) / 2.2, 2)));
      const D3 to = planet::unit(side * 0.95 + sea * (0.34 + 0.25 * (1 - u))),
               n = off(off(start, sea, 1.2), to, -std::min(h * 1.1, 70000.0)), v = (n - *last) * (R * rate);
      *last = n;
      stand(n, ground + h, to, p, v);
    });
    cut(0, 0);
  }
  // close over the grass, the lens sharp on what comes next
  auto skim = [&](int n, const char* what, float seconds, D3 p, double sunHigh, double away, double room, double like, double high,
                  double speed, float open, float sharp, double from = 0) {
    sun(p, sunHigh, true);
    lens(open, sharp);
    const D3 f = clear(p, away, room, 0, sunDir(G.sunAngle), like);
    scene(n, what, seconds, 2.5f, glide(way(off(p, f, from), level(f, off(p, f, from)), away + 2 - from, high, 8), speed, -0.03, 0.02, -0.12, 0.12));
  };
  if (take(41)) {  // a meadow, and the lens goes from the nearest flower to the hills and back
    const D3 p = meadow();
    sun(p, 24, true);
    const D3 f = clear(p, 12, 2.5, 0, sunDir(G.sunAngle), -4);
    const Act move = glide(way(p, f, 12, 0.42, 6), 1.2, -0.10, -0.12, -0.08, 0.10);
    scene(41, "the lens in a meadow", 6, 3, [=, this](float t) {
      const double k = smooth(1.0, 2.6, t) * (1 - smooth(3.8, 5.6, t));
      lens(3, float(std::exp(std::log(0.75) + (std::log(45.0) - std::log(0.75)) * k)));
      move(t);
    });
  }
  if (take(42)) {  // the cherry hills
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 6 && y < 40 && C(q).blossom > 0.97 && steep(q) < 0.12 && woods(q, y) > 0.10;
        },
        90, 400);
    skim(42, "the cherry hills", 5, p, 22, 34, 4, 3, 0.55, 4.4, 3, 2.2f, 7);
  }
  if (take(43)) {  // the jungle
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 5 && y < 40 && C(q).jungle > 0.97 && steep(q) < 0.15 && woods(q, y) > 0.28;
        },
        90, 400);
    skim(43, "the jungle", 5, p, 40, 26, 2.4, -4, 0.6, 4.4, 3, 2.4f);
  }
  const auto inWood = [&](D3 q) {
    const double y = H(q);
    return y > 14 && y < 70 && mild(q) && steep(q) < 0.18 && woods(q, y) > 0.24;
  };
  if (take(44)) {  // sideways past the trunks
    const D3 p = find(inWood, 70, 600);
    sun(p, 38, true);
    lens(2, 7);
    const D3 f = clear(p, 22, 2.2, 0, sunDir(G.sunAngle), 0);
    scene(44, "past the trunks", 5, 2, glide(way(p, f, 24, 1.1, 10), 3.4, 0.05, 0.05, 1.25, 1.45));
  }
  if (take(45)) {  // the moss on a boulder
    const D3 p = find(inWood, 70, 600);
    sun(p, 42, true);
    lens(0, 0);
    cam = {};
    Vec3 mid;
    float big = 0;
    for (int turn = 0; turn < 40 && big < 0.45f; turn++) {
      const D3 q = off(off(p, sea, std::cos(turn * 2.4) * (25 + 12 * turn)), side, std::sin(turn * 2.4) * (25 + 12 * turn));
      if (!inWood(q)) continue;
      go(q, sea, 2);
      wait(0.7);
      const auto stones = ctx.read(G.beach.B[G.beach.b]);
      for (int i = 0; i < 64; i++) {
        const float* v = &stones[i * 20];
        if ((int)v[3] == 1 && v[16] > big) {
          big = v[16];
          mid = { v[0], v[1], v[2] };
        }
      }
    }
    char b[80];
    snprintf(b, sizeof b, "  a boulder of %.2f m\n", big);
    log += b;
    if (big > 0) {
      const Vec3 top{ mid.x, mid.y + 0.55f * big, mid.z };
      scene(45, "moss", 6, 2, [=, this](float t) {
        const double k = smooth(-1, 7, t), a = 0.4 + 0.9 * k, d = big * (2.0 - 0.45 * k);
        const Vec3 e{ mid.x + float(d * std::cos(a)), mid.y + big * float(1.25 - 0.1 * k), mid.z + float(d * std::sin(a)) };
        G.lookAt(e, top);
        G.vel = {};
        lens(1.6f, std::hypot(top.x - e.x, std::hypot(top.y - e.y, top.z - e.z)) - 0.65f * big);
      });
    }
  }
  if (take(46)) {  // into a leaf, down to the smallest there is
    const D3 p = meadow();
    sun(p, 24, true);
    go(p, sea, 1.0);
    lens(0, 0);
    const float scale = set_[S::SCALE];
    set_.v[S::SCALE] = std::min(scale, 1.f);  // there is no edge in there that more points would make finer
    G.give();
    wait(1.5);
    G.dive.begin(Dive::PLANT);
    G.pitch = -0.6f;
    const float yaw = G.yaw;
    scene(46, "the dive", 7, 0, [=, this](float t) {
      static constexpr double T[] = { 0, 4.0, 4.9, 5.8, 8 }, A[] = { 3.0, 15.6, 18.4, 33.0, 33.8 };
      // the same way at an even pace, then made round by its mean over a second
      auto way_ = [](double x) {
        x = std::clamp(x, 0.0, 8.0);
        int i = 0;
        while (i < 3 && x > T[i + 1]) i++;
        return A[i] + (A[i + 1] - A[i]) * (x - T[i]) / (T[i + 1] - T[i]);
      };
      double d = 0;
      for (int k = 0; k < 32; k++) d += way_(t + (k + 0.5) / 32 - 0.5) / 32;
      G.dive.on = true;
      G.dive.pace = 1;
      G.dive.depth = std::min(d, Dive::DEEPEST);
      G.yaw = yaw + 0.05f * t;
      G.pitch = -0.6f;
    });
    G.dive.on = false;
    set_.v[S::SCALE] = scale;
    G.give();
  }
  if (take(47)) {  // earth and gravel poured close before the lens, then blown into the air
    sun(start, 34, false);
    beachPlace(-95);
    const Vec3 a = near_(0.3f, -0.55f, 0.16f), b = near_(0.3f, 0.65f, 0.16f), mid = near_(0.3f, 0.05f, 0.30f);
    scene(
        47, "earth and gravel", 12, 1,
        [=, this](float t) {
          const float k = (float)smooth(3.6, 4.6, t), back = (float)smooth(6.9, 8.2, t);
          const Vec3 e = mix(mix(near_(-0.70f, -0.70f, 0.46f), near_(-0.70f, 0.50f, 0.46f), k), near_(-2.0f, 0.25f, 0.50f), back),
                     l = mix(mix(a, b, k), mid, back);
          G.lookAt(e, l);
          G.vel = {};
          // grains in the air have no depth of their own: an open lens would blur them like the sky behind them
          lens(0.35f, std::hypot(l.x - e.x, std::hypot(l.y - e.y, l.z - e.z)));
          // after control(), which empties the shovel
          for (int k = 0; k < 2; k++)
            if (filmer.on && during(t, 4.f * k + 0.2f, 4.f * k + 3.2f)) {
              G.stuff = 1 + k;
              G.spill(near_(0.3f, k ? 0.65f : -0.55f, 0.95f), { 0, -0.6f, 0 }, (int)std::lround(1200 * dt));
              G.loadWet = 1;  // or it smokes
            }
          const Vec3 back_ = near_(-1, 0, 0);
          for (int k = 0; k < 2; k++)  // and up it goes again, some of it towards you
            if (filmer.on && during(t, 8.3f + 1.7f * k, 8.5f + 1.7f * k)) {
              G.stuff = 1 + k;
              G.spill(near_(0.3f, k ? 0.65f : -0.55f, 0.35f), { 0.9f * (back_.x - o.x), 3.9f, 0.9f * (back_.z - o.z) },
                      (int)std::lround(3600 * dt));
            }
        },
        [=, this](float t) {
          G.speedOfTime = float(1 - 0.62 * smooth(0.4, 0.9, t) * (1 - smooth(7.2, 7.8, t)) -
                                0.76 * smooth(8.35, 8.5, t));
          if (at(8.3f)) puff(near_(0.35f, -0.55f, 0.10f), 0.40f);
          if (at(10.0f)) puff(near_(0.35f, 0.65f, 0.10f), 0.40f);
        });
  }
  if (take(48)) {  // rocks under the hammer
    sun(start, 30, true);
    beachPlace(85);
    std::array<int, 3> slots{};
    auto spot = std::make_shared<std::array<Vec3, 3>>();
    for (int k = 0; k < 3; k++) {
      const Vec3 q = near_(1.2f, -2.0f + 2.0f * k, 0);
      G.put(1, { q.x, G.groundAt(q.x, q.z) + 0.45f, q.z });
      G.spawnV[3] = 0.40f + 0.03f * k;
      slots[k] = G.slot;
      wait(0.2);
    }
    scene(
        48, "rocks broken", 8, 3,
        [=, this](float t) {
          if (t <= 0)
            for (int k = 0; k < 3; k++) {
              const float* r = G.beach.stateAt(32 + slots[k]);
              (*spot)[k] = { r[0], r[1], r[2] };
            }
          const double k = smooth(2.1, 3.0, t) + smooth(4.8, 5.7, t);
          const int i = std::min((int)k, 1);
          const Vec3 e = near_(-0.95f, -1.65f + 2.0f * (float)k, 1.15f), l = mix((*spot)[i], (*spot)[i + 1], k - i);
          G.lookAt(e, l);
          G.vel = {};
          lens(2, std::hypot(l.x - e.x, std::hypot(l.y - e.y, l.z - e.z)));
        },
        [=, this](float t) {
          in.use = false;
          double slow = 0;
          for (int k = 0; k < 3; k++) {
            if (at(2.7f * k + 0.7f)) use(Game::HAMMER);
            slow += smooth(2.7 * k + 0.72, 2.7 * k + 0.8, t) * (1 - smooth(2.7 * k + 1.6, 2.7 * k + 2.2, t));
          }
          G.speedOfTime = float(1 - 0.75 * slow);
        });
  }
  if (take(49)) {  // a wall of crates, blown up, slowly
    sun(start, 35, true);
    beachPlace(185);
    const Vec3 q = near_(6, 0, 0);
    const bool x = std::fabs(uz) > std::fabs(ux);
    float top = -1e9f;
    for (int k = -8; k <= 8; k++) top = std::max(top, G.groundAt(q.x + (x ? k * 0.3f : 0), q.z + (x ? 0 : k * 0.3f)));
    for (int y = 0; y < 7; y++)
      for (int k = 0; k < 9 - (y & 1); k++) {
        const float d = (k - 4 + 0.5f * (y & 1)) * (x ? 0.52f : 0.62f);
        G.jobs.push_back(
            { G.beach.simTime, 3, 0.24f, { q.x + (x ? d : 0), top + 0.196f + y * 0.388f, q.z + (x ? 0 : d) }, {}, true });
      }
    lens(1.5f, 7);
    scene(
        49, "a wall of crates blown up", 6, 2.4f,
        [=, this](float t) {
          G.lookAt(mix(near_(-1.8f, 2.4f, 1.4f), near_(-1.0f, -2.0f, 1.2f), smooth(-1, 8, t)), near_(6, 0, 1.2f));
          G.vel = {};
        },
        [=, this](float t) {
          G.speedOfTime = 1 - 0.80f * float(smooth(0.75, 0.9, t) * (1 - smooth(3.6, 4.8, t)));
          if (at(0.85f)) G.boom(near_(6.8f, 0.3f, 0.35f), 1.9f);
        });
  }
  if (take(50)) {  // burning rocks fall on the beach at dusk
    sun(start, 3, true);
    beachPlace(240);
    lens(1, 14);
    scene(
        50, "burning rocks from the sky", 8, 1,
        [=, this](float t) {
          G.lookAt(mix(near_(-5.0f, -2.0f, 1.7f), near_(-6.0f, 1.6f, 2.1f), smooth(-1, 9, t)), near_(9, 0, 2.4f));
          G.vel = {};
        },
        [this](float t) {
          G.speedOfTime = float(1 - 0.7 * smooth(5.4, 5.6, t));
          static constexpr float F[][3] = { { 0.05f, 13, -5 }, { 0.7f, 9, 4 },   { 1.2f, 15, 1 },
                                            { 1.8f, 8, -3 },   { 2.4f, 12, 6 },  { 2.9f, 10, -6 } };
          for (auto& f : F)
            if (at(f[0])) {
              const Vec3 p = near_(f[1], f[2], 0);
              G.meteor({ p.x, G.groundAt(p.x, p.z), p.z }, any(1.0f, 1.8f), any(0.25f, 0.45f), 0,
                       { near_(26, 0, 0).x - o.x, 52, near_(26, 0, 0).z - o.z });
            }
          if (at(4.1f)) {
            const Vec3 p = near_(12, 0, 0);
            G.meteor({ p.x, G.groundAt(p.x, p.z), p.z }, 6, 0.9f, 0, { near_(26, 14, 0).x - o.x, 52, near_(26, 14, 0).z - o.z });
          }
        });
  }
  if (take(51)) {  // the land of snow
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 10 && y < 60 && C(q).cold > 0.97 && steep(q) < 0.15 && woods(q, y) > 0.06;
        },
        120, 900);
    skim(51, "the land of snow", 4, p, 16, 27, 3, 2, 0.6, 4.6, 2.5f, 3.5f, 5);
  }
  if (take(52)) {  // the ice of a lake cracks, close by, and is blown open
    const D3 p = find(
        [&](D3 q) {
          if (C(q).cold < 0.95 || planet::oasis(q) < 0.9 || H(q) != planet::ICE) return false;
          D3 x, z;
          planet::Chart::of(q).axes(q, x, z);
          return H(off(q, x, 25)) == planet::ICE && H(off(q, z, 25)) == planet::ICE && H(off(q, x, 120)) > 2;
        },
        60, 900);
    sun(p, 20, true);
    lens(1, 6);
    {
      const D3 f = level(sunDir(G.sunAngle), p);
      go(off(p, f, -19), f, 1.6);
      wait(1);
      const double h = planet::height(p) + 1.6;
      cam = [=, this](float) { stand(p, h, f, -0.2); };
      wait(1);
      here();
    }
    sun(p, 24, false);  // from the other side: no glare on the ice
    const Vec3 hit = near_(0.9f, 2.2f, 0.02f), charge = near_(3.4f, 2.4f, 0.05f);
    scene(
        52, "the ice of a lake breaks", 9, 2,
        [=, this](float t) {
          const float k = (float)smooth(5.0, 6.2, t);
          const Vec3 e = mix(near_(-0.55f, 2.9f, 0.85f), near_(-0.65f, 1.6f, 0.80f), smooth(-1, 10, t)), l = mix(hit, charge, k);
          G.lookAt(e, l);
          G.vel = {};
          lens(2.6f, std::hypot(l.x - e.x, std::hypot(l.y - e.y, l.z - e.z)));
        },
        [=, this](float t) {
          in.use = false;
          double slow = 0;
          for (double w : { 0.8, 2.3, 3.8 }) {
            if (at((float)w)) use(Game::HAMMER);
            slow += 0.65 * smooth(w + 0.02, w + 0.1, t) * (1 - smooth(w + 0.8, w + 1.2, t));
          }
          if (at(6.2f)) G.boom(charge, 1.0f);
          slow += 0.75 * smooth(6.22, 6.35, t);
          G.speedOfTime = float(1 - slow);
        });
  }
  if (take(53)) {  // out of the flowers up to the moon, which comes apart, and on into space to look at what is left
    const D3 p = meadow();
    weather(1);
    double least = 1e9;
    float when = 0;
    for (int i = 0; i < 720; i++) {  // the sun low, the moon up
      G.sunAngle = i * 6.2831853f / 720;
      const double cost = 2 * std::fabs(planet::dot(G.moonWay(), p) - 0.42) + std::fabs(planet::dot(sunDir(G.sunAngle), p) - 0.03);
      if (cost < least) {
        least = cost;
        when = G.sunAngle;
      }
    }
    G.sunAngle = when;
    const D3 moon = G.moonWay() * planet::MOONWAY, f = level(G.moonWay(), p);
    go(off(p, f, -19), f, 1);  // the toys lie where one arrives
    wait(1);
    const Way w = way(p, f, 14, 0.5, 6);
    auto from = std::make_shared<D3>();
    scene(
        53, "the moon blown up over a meadow", 15, 3,
        [=, this](float t) {
          const double s = 0.7 * std::min(t, 6.5f), away = smooth(6.6, 13.5, t), up = smooth(1.6, 3.6, t);
          const D3 n = off(w.from, w.to, s), foot = n * (planet::R + over(w, s)), o = planet::unit(moon - foot);
          set_.v[S::FOV] = float(60 - 26 * up);
          lens(float(3 * (1 - smooth(6.6, 7.5, t))), float(std::exp(std::log(0.9) + (std::log(300.0) - std::log(0.9)) * up)));
          if (t < 6.6f) {
            const double high = std::asin(planet::dot(o, n));
            stand(n, over(w, s), level(o, n), -0.06 + (high - 0.10 + 0.06) * up);
            *from = foot;
            return;
          }
          const double gone = std::exp(std::log(0.55 * planet::MOONWAY + 1) * away) - 1;
          const D3 at_ = *from + planet::unit(planet::unit(*from) * 0.7 + o) * gone, F0 = planet::unit(moon - at_),
                   U0 = planet::unit(*from), R0 = planet::unit(planet::cross(F0, U0)), U1 = planet::cross(R0, F0);
          // from a little above the meadow's horizon to the middle of the picture
          const double a = -0.10 * (1 - smooth(6.6, 10, t));
          const D3 F = F0 * std::cos(a) + U1 * std::sin(a), U = planet::cross(R0, F);
          G.settle(at_, { F, U, R0, {} });
          G.vel = {};
        },
        [this](float) {
          if (at(3.7f)) in.hit['J'] = true;
        });
    mend();
    G.roll = 0;
    go(start, sea, 1.7);
    wait(1);
  }
  if (wants(54) || wants(55)) {  // low over the moon; then the planet itself, seen from there
    weather(0);
    lens(0, 0);
    G.goTo(1);
    const D3 s = sunDir(G.sunAngle), Q = G.moonWay() * -1.0, p = planet::unit(Q + s * -planet::dot(Q, s)),
             c = planet::cross(s, p);
    auto moon = [&](double up, double a) {
      return planet::unit(s * up + (p * std::cos(a) + c * std::sin(a)) * std::sqrt(1 - up * up));
    };
    if (take(54)) {
      const D3 n0 = moon(0.22, 0.9), f = level(Q, n0);
      const Way w = way(n0, f, 1000, 26, 60);
      go(n0, f, 60);
      scene(54, "over the moon", 4, 1, glide(w, 180, 0.02, 0.30, -0.12, 0.0));
    }
    if (take(55)) {
      const D3 n = moon(0.30, 0.9);
      go(n, Q, 1.7);
      wait(1);
      const double h = planet::height(n) + 1.75;
      const D3 u = planet::unit(G.other()), d = level(u, n);
      const double up = std::asin(std::clamp(planet::dot(u, n), -1.0, 1.0));
      cut(0, 1.2f);
      scene(
          55, "the planet blown up, seen from the moon", 14, 3,
          [=, this](float t) {
            const double wide = smooth(6.5, 11, t);
            set_.v[S::FOV] = float(24 + 36 * wide);
            stand(n, h, d, up - 0.02 - 0.14 * wide);
          },
          [this](float) {
            if (at(1.0f)) in.hit['J'] = true;
          });
      cut(0, 0);
    }
    mend();
    G.goTo(0);
  }
  G.focusAt = 0;
}

// the open place with the most flowers near the first beach, as meadows() finds it
Tour::D3 Tour::meadow() {
  if (flowers.x != 0) return flowers;
  uint32_t most = 0;
  int seen = 0;
  for (int turn = 1; turn < 4000 && seen < 16; turn++) {
    const double a = 2.4 * turn, r = 260 * std::sqrt((double)turn);
    const D3 p = off(off(start, sea, std::cos(a) * r), side, std::sin(a) * r);
    const double y = H(p);
    if (y < 8 || y > 90 || !mild(p) || steep(p) > 0.25 || planet::farm(p, y) > 0.1) continue;
    seen++;
    sun(p, 30, true);
    cam = {};
    go(p, level(sunDir(G.sunAngle), p), 1.5);
    wait(0.6);
    const auto draws = ctx.read(G.beach.TDR);
    const uint32_t *d = (const uint32_t*)draws.data(), n = d[5 * 66 + 1] + d[5 * 67 + 1];
    if (n >= most) {
      most = n;
      flowers = p;
    }
  }
  return flowers;
}
