// What you hold in your hands, seen by yourself: the pose of every tool, at rest, walking and striking. Game::stage (in
// survival_play.inc) calls this first, so that these are the first things of the list (gear.vert knows them by their number).
void Game::stageHands(const Globals& g, const PutThing& put, const PutLamp& light) {
  Sv& s = *surv;
  const Vec3 e = g.cam;
  auto put_ = [&](Vec3 p, Quat q, int kind, float size, float seed, float pose = 0, float glow = 0) {
    put(p, q, kind, size, seed, pose, glow);
  };
  // the things in your hands first: gear.vert knows them by their number
  const Vec3 R = g.right, U = g.up, F = g.fwd;
  auto held_ = [&](float r, float u, float f) { return add(add(add(e, R, r), U, u), F, f); };
  auto basis = [&](Vec3 y, Vec3 z) {  // y, z in right, up, ahead
    auto w = [&](Vec3 v) { return add(add(add({}, R, v.x), U, v.y), F, v.z); };
    const Vec3 Y = unit(w(y)), X = unit(cross(Y, w(z))), Z = cross(X, Y);
    return Quat::of(X, Y, Z);
  };
  const float walk = std::sin(stride * 4.3f) * 0.012f, t = (float)s.lived, idle = 0.004f * std::sin(1.6f * t);
  if (!menuOpen && !editing && !plain) {
    if (s.making >= 0) {
      const Sv::Recipe& r = Sv::BOOK[s.making];
      const float k = std::sin(s.makeT * 13.8f);
      static constexpr int SHAPE[Sv::ITEMS] = { Sv::S_STICK,   Sv::S_ROCK,  Sv::S_FLINT, Sv::S_FIBRE, Sv::S_LOG,
                                                Sv::S_FEATHER, Sv::S_ROCK,  Sv::S_ROCK,  Sv::S_ROCK,  Sv::S_MEAT,
                                                Sv::S_MEAT,    Sv::S_ARROW, Sv::S_KNIFE, Sv::S_SPEAR, Sv::S_BOW,
                                                Sv::S_AXE,     Sv::S_PICK,  Sv::S_TORCH, Sv::S_ROD };
      if (r.carved) {
        // the stick lies across, its point to the right and away; it is turned so that the face to be cut looks up at you
        const int what = r.makes == Sv::SPEAR ? 0 : r.makes == Sv::BOW ? 1 : 2;
        const float all = std::min(s.makeT / Sv::STROKE, Sv::STROKES - 0.001f);
        const int i = int(all);
        const float in_ = all - i, cut = std::clamp((in_ - Sv::REACH) / (0.97f - Sv::REACH), 0.f, 1.f),
                    way = cut * cut * (3 - 2 * cut);
        auto face = [](int j) { return 1.0472f * (j % 6) + 0.35f * (j / 6); };
        const float to = ease(std::min(1.f, in_ / (0.8f * Sv::REACH))), was = i ? face(i - 1) : face(0);
        float step_ = face(i) - was;
        if (step_ < -3.2f) step_ += 6.2832f;
        const float a = was + step_ * to;
        auto world = [&](Vec3 v) { return add(add(add({}, R, v.x), U, v.y), F, v.z); };
        const Vec3 Y = unit(world({ 0.86f, 0.20f, 0.47f }));
        Vec3 N = world({ -0.10f, 0.80f, -0.60f });
        N = unit(add(N, Y, -dot3(N, Y)));
        const Vec3 B = cross(N, Y);
        const Quat q = Quat::of(add(add({}, N, std::cos(a)), B, -std::sin(a)), Y, add(add({}, N, std::sin(a)), B, std::cos(a)));
        // it gives a little under the blade
        const Vec3 mid = add(held_(what ? 0.02f : -0.36f, (what ? -0.13f : -0.19f) + idle, what ? 0.52f : 0.30f), N,
                             -0.004f * std::sin(3.1416f * way));
        put_(mid, q, Sv::S_BLANK, 1, 7, 64.f * what + i + (cut > 0 ? std::min(way, 0.999f) : 0.f));
        // the knife: drawn back over the wood, set on, pushed along it with the blade nearly flat
        const float late = 0.030f * ((i * 5) % 3), y0 = what ? -0.42f + late : 0.48f - 0.075f * (i / 6) - late,
                    y1 = what ? 0.42f + late : 0.61f;
        const float before = i ? y1 : y0, y = cut > 0 ? y0 + (y1 - y0) * way : before + (y0 - before) * to,
                    off = 0.016f + 0.055f * std::sin(3.1416f * std::min(1.f, in_ / Sv::REACH)) * (in_ < Sv::REACH);
        const Vec3 at = add(add(mid, Y, y), N, off);
        const Vec3 blade = unit(add(add(add({}, B, 0.93f), Y, -0.28f), N, -0.10f)),
                   flat = unit(add(add({}, Y, 0.95f), N, -0.24f));
        const Vec3 X = unit(cross(blade, flat));
        put_(add(at, blade, -0.105f), Quat::of(X, blade, cross(X, blade)), Sv::S_KNIFE, 1, 3);
        s.chipAt = add(at, e, 0);
        s.chipV = Y;
      } else
        put_(held_(0.02f, -0.24f + 0.006f * k, 0.62f), basis({ 0.95f, 0.25f, 0.1f }, { 0, 0.4f, -1 }),
             r.makes == Sv::ARROW ? Sv::S_ARROW : SHAPE[r.makes], 0.8f, 7);
      if (!r.carved) put_(held_(0.16f, -0.18f + 0.03f * k, 0.55f), basis({ 0, 1, 0 }, { 0, 0, 1 }), Sv::S_FLINT, 0.8f, 3);
    } else if (s.hand >= 0) {
      // a blow: back over the shoulder, then down through what you look at
      const float w = 1 - s.swing, blow = s.swing <= 0 ? 0
                                          : w < 0.35f  ? -0.9f * ease(w / 0.35f)
                                          : w < 0.55f  ? -0.9f + 2.2f * ease((w - 0.35f) / 0.2f)
                                                       : 1.3f * (1 - ease((w - 0.55f) / 0.45f));
      const float c = std::cos(blow), k = std::sin(blow);
      if (s.hand == Sv::BOW) {
        const float d = ease(s.draw);
        const Vec3 at = held_(0.16f - 0.09f * d, -0.13f + 0.05f * d + walk + idle, 0.72f + 0.30f * d);
        const Quat q = basis({ 0.32f * (1 - 0.7f * d), 1, 0 }, { -0.05f, 0, 1 });
        put_(at, q, Sv::S_BOW, 0.92f, 5, s.draw);
        if (s.have[Sv::ARROW] > 0)
          put_(add(at, F, 0.20f - 0.42f * d), basis({ -0.05f, 0, 1 }, { 0, 1, 0 }), Sv::S_ARROW, 0.95f, 5);
      } else if (s.hand == Sv::SPEAR) {
        const float out_ = s.swing > 0 ? 0.55f * std::sin(3.1416f * std::min(1.f, 1.25f * w)) : 0;
        put_(held_(0.27f, -0.24f + walk + idle, 0.50f + out_), basis({ -0.10f, 0.05f, 1 }, { 0, 1, 0 }), Sv::S_SPEAR, 1, 5);
      } else if (s.hand == Sv::ROD) {
        put_(held_(0.22f, -0.30f + walk + idle, 0.55f),
             basis({ -0.10f, 0.80f - 0.8f * std::max(0.f, k), 0.6f + 0.6f * std::max(0.f, k) }, { 0, -0.6f, 0.8f }), Sv::S_ROD, 1,
             5, s.bites ? 1.f : 0.f);
      } else if (s.hand != Sv::TORCH) {
        const bool knife = s.hand == Sv::KNIFE;
        static constexpr int SHAPE[] = { Sv::S_KNIFE, 0, 0, Sv::S_AXE, Sv::S_PICK };
        const Vec3 y{ -0.18f, c * 0.97f - 0.25f * k, 0.25f * c + 0.97f * k },
            z{ -0.12f, -k * 0.97f - 0.25f * c, 0.97f * c - 0.25f * k };
        put_(held_(0.25f - 0.06f * std::fabs(k), (knife ? -0.20f : -0.27f) + 0.05f * k + walk + idle,
                   (knife ? 0.46f : 0.52f) + 0.16f * std::max(0.f, k)),
             basis(y, z), SHAPE[s.hand - Sv::KNIFE], knife ? 1.f : 0.85f, 5);
      }
    }
  }
  if (!menuOpen && !editing && !plain && s.lit()) {
    const Vec3 p = held_(-0.30f, -0.30f + walk + idle, 0.62f);
    const Quat q = basis({ 0.10f, 1, 0.18f }, { 0, 0, 1 });
    put_(p, q, Sv::S_TORCH, 0.8f, 5, 0, 1);
    // in a narrow passage the flame would be inside the rock: its light stays on your side
    Vec3 flame = add(p, q.turn({ 0, 1, 0 }), 0.42f);
    if (s.inCave) {
      const cave::V c = s.cave_.corner;
      const Vec3 d = add(flame, e, -1);
      const float l = leng(d);
      float t = l;
      cave::V nn;
      if (s.cave_.ray({ e.x - c.x, e.y - c.y, e.z - c.z }, { d.x / l, d.y / l, d.z / l }, l + 0.25f, t, nn))
        flame = add(e, d, std::max(0.f, t - 0.25f) / l);
    }
    light(flame, 1);
  }
}
