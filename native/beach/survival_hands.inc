// What you hold in your hands, seen by yourself: the pose of every tool, at rest, walking and striking. Game::stage (in
// survival_play.inc) calls this first, so that these are the first things of the list (gear.vert knows them by their number).

namespace {
// a place of a hand: where the grip is, where the tool points and where its edge looks, all in right, up, ahead
struct HandKey {
  Vec3 at, y, z;
};

// a blow of four places: rest, drawn back, the hit, and a little on past it (or back, where it stuck)
struct HandBlow {
  HandKey rest, back, hit, after;
};

Vec3 handMix(Vec3 a, Vec3 b, float k) { return { a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k }; }
HandKey handMix(const HandKey& a, const HandKey& b, float k) {
  return { handMix(a.at, b.at, k), handMix(a.y, b.y, k), handMix(a.z, b.z, k) };
}

// w from 0 to 1 over a blow. The card strikes at 0.45: drawn back slowly, down fast and faster, stopped dead, and home again
HandKey handSwing(const HandBlow& b, float w) {
  auto soft = [](float t) { return t * t * (3 - 2 * t); };
  if (w <= 0 || w >= 1) return b.rest;
  if (w < 0.30f) return handMix(b.rest, b.back, soft(w / 0.30f));
  if (w < 0.45f) {
    const float t = (w - 0.30f) / 0.15f;
    return handMix(b.back, b.hit, t * t);
  }
  if (w < 0.64f) return handMix(b.hit, b.after, std::sin(1.5708f * (w - 0.45f) / 0.19f));
  return handMix(b.after, b.rest, soft((w - 0.64f) / 0.36f));
}
}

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
  // the walk, the run, a tool just taken: each eases in and out
  const float t = (float)s.lived, dt = std::clamp(float(s.lived - handAt), 0.f, 0.1f);
  handAt = s.lived;
  if (s.hand != handShown) {
    handShown = s.hand;
    handUp = 1;
  }
  handUp = std::max(0.f, handUp - dt / 0.35f);
  const bool runs = in.key[VK_SHIFT] && (in.key['W'] || in.key['A'] || in.key['D']) && !s.inCave;
  handRun += ((runs ? 1.f : 0.f) - handRun) * std::min(1.f, 7 * dt);
  if (s.swing > handWas + 0.01f) handSwings++;
  handWas = s.swing;
  const float step_ = std::sin(stride * 4.3f), walk = step_ * (0.010f + 0.012f * handRun) - 0.055f * handRun,
              sway = step_ * (leftFoot ? 0.008f : -0.008f) * (1 + handRun), idle = 0.004f * std::sin(1.6f * t),
              raise = handUp * handUp;
  if (!menuOpen && !editing && !plain) {
    if (s.making >= 0) {
      const Sv::Recipe& r = Sv::BOOK[s.making];
      const float k = std::sin(s.makeT * 13.8f);
      if (r.carved) {
        // the stick lies across, its point to the right and away; it is turned so that the face to be cut looks up at you
        const int what = r.makes == Sv::SPEAR    ? 0
                         : r.makes == Sv::BOW    ? 1
                         : r.makes == Sv::CLUB   ? 3
                         : r.makes == Sv::HANDLE ? 4
                         : r.makes == Sv::NOTCH  ? 5
                                                 : 2;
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
        put_(add(at, blade, -0.105f), Quat::of(X, blade, cross(X, blade)), Sv::M_KNIFE, 1, 3);
        s.chipAt = add(at, e, 0);
        s.chipV = Y;
      } else
        put_(held_(0.02f, -0.24f + 0.006f * k, 0.62f), basis({ 0.95f, 0.25f, 0.1f }, { 0, 0.4f, -1 }),
             Sv::shapeOf(r.makes), r.makes == Sv::PLANK ? 0.35f : 0.8f, 7);
      if (!r.carved) put_(held_(0.16f, -0.18f + 0.03f * k, 0.55f), basis({ 0, 1, 0 }, { 0, 0, 1 }), Sv::S_FLINT, 0.8f, 3);
    } else if (s.hand >= 0) {
      const float w = s.swing > 0 ? 1 - s.swing : 0;
      const int kind = Sv::shapeOf(s.hand);
      const float mark = 100.f * s.notch[s.hand];  // the notches ride on the seed
      auto show = [&](HandKey k, float size, float pose = 0, float glow = 0) {
        // carried: swaying with the steps, low and tipped inwards on the run, coming up from below when just taken
        const Vec3 p{ k.at.x + sway, k.at.y + walk + idle - 0.22f * raise, k.at.z };
        const Vec3 y{ k.y.x - 0.30f * handRun + 0.3f * raise, k.y.y - 0.15f * handRun, k.y.z + 0.25f * raise };
        put_(held_(p.x, p.y, p.z), basis(y, k.z), kind, size, 5 + mark, pose, glow);
      };
      if (s.hand == Sv::BOW) {
        const float d = ease(s.draw);
        const Vec3 at = held_(0.16f - 0.09f * d + sway, -0.13f + 0.05f * d + walk + idle - 0.22f * raise, 0.72f + 0.30f * d);
        const Quat q = basis({ 0.32f * (1 - 0.7f * d), 1, 0 }, { -0.05f, 0, 1 });
        put_(at, q, Sv::S_BOW, 0.92f, 5, s.draw, 0);
        if (s.have[Sv::ARROW] > 0)
          put_(add(at, F, 0.20f - 0.42f * d), basis({ -0.05f, 0, 1 }, { 0, 1, 0 }), Sv::S_ARROW, 0.95f, 5, 0, 0);
      } else if (s.hand == Sv::SPEAR || s.hand == Sv::IRON_SPEAR) {
        static const HandBlow THRUST = {
          { { 0.24f, -0.22f, 0.30f }, { -0.19f, 0.24f, 0.95f }, { -0.6f, 0.75f, -0.3f } },
          { { 0.28f, -0.21f, 0.12f }, { -0.14f, 0.15f, 0.98f }, { -0.4f, 0.90f, -0.1f } },
          { { 0.10f, -0.15f, 0.92f }, { -0.08f, 0.09f, 0.99f }, { -0.7f, 0.7f, -0.1f } },
          { { 0.11f, -0.16f, 0.84f }, { -0.08f, 0.08f, 0.99f }, { -0.7f, 0.7f, -0.1f } } };
        show(handSwing(THRUST, w), 1);
      } else if (s.hand == Sv::ROD) {
        const float k = w > 0 ? std::sin(3.1416f * w) : 0;
        put_(held_(0.22f + sway, -0.30f + walk + idle - 0.22f * raise, 0.55f),
             basis({ -0.10f, 0.80f - 0.8f * k, 0.6f + 0.6f * k }, { 0, -0.6f, 0.8f }), Sv::S_ROD, 1, 5, s.bites ? 1.f : 0.f, 0);
      } else if (s.hand == Sv::CROSSBOW) {
        // both hands: it bucks when let go, then is pulled down and spanned again
        const float kick = w > 0 ? std::sin(3.1416f * std::min(1.f, w / 0.28f)) : 0,
                    span = w > 0.28f ? std::sin(3.1416f * (w - 0.28f) / 0.72f) : 0;
        show({ { 0.13f - 0.05f * span, -0.175f + 0.035f * kick - 0.06f * span, 0.54f - 0.075f * kick - 0.07f * span },
               { -0.04f, 1.0f, -0.16f * kick + 0.55f * span }, { -0.09f, 0.16f * kick - 0.55f * span, 1 } },
             0.9f, w > 0 && w < 0.72f ? 0.f : 1.f);
      } else if (s.hand != Sv::TORCH && s.hand != Sv::LANTERN) {
        const bool knife = s.hand == Sv::KNIFE || s.hand == Sv::IRON_KNIFE;
        const bool pick = s.hand == Sv::PICK || s.hand == Sv::COPPER_PICK || s.hand == Sv::IRON_PICK;
        const bool axe = s.hand == Sv::AXE || s.hand == Sv::COPPER_AXE || s.hand == Sv::IRON_AXE || s.hand == Sv::CLUB;
        static const HandBlow JAB = {
          { { 0.18f, -0.135f, 0.42f }, { -0.36f, 0.80f, 0.48f }, { -0.62f, -0.55f, 0.55f } },
          { { 0.24f, -0.16f, 0.36f }, { -0.45f, 0.45f, 0.77f }, { -0.55f, -0.80f, 0.15f } },
          { { 0.09f, -0.09f, 0.58f }, { -0.52f, 0.32f, 0.79f }, { -0.55f, -0.80f, -0.05f } },
          { { 0.11f, -0.10f, 0.53f }, { -0.50f, 0.38f, 0.78f }, { -0.55f, -0.80f, -0.05f } } };
        static const HandBlow SLICE = {
          JAB.rest,
          { { 0.27f, -0.07f, 0.46f }, { 0.45f, 0.84f, 0.30f }, { -0.85f, 0.40f, 0.30f } },
          { { 0.04f, -0.15f, 0.52f }, { -0.72f, 0.38f, 0.58f }, { -0.55f, -0.80f, 0.25f } },
          { { -0.09f, -0.22f, 0.48f }, { -0.90f, 0.02f, 0.43f }, { -0.2f, -0.95f, 0.2f } } };
        static const HandBlow CHOP = {  // diagonal, from over the right shoulder
          { { 0.25f, -0.28f, 0.52f }, { -0.20f, 0.93f, 0.28f }, { -0.72f, -0.24f, 0.64f } },
          { { 0.24f, -0.23f, 0.60f }, { 0.34f, 0.90f, -0.26f }, { -0.66f, 0.42f, 0.62f } },
          { { 0.09f, -0.20f, 0.57f }, { -0.55f, 0.40f, 0.73f }, { -0.50f, -0.80f, 0.06f } },
          { { 0.11f, -0.19f, 0.54f }, { -0.45f, 0.55f, 0.70f }, { -0.55f, -0.70f, 0.20f } } };
        static const HandBlow OVERHEAD = {
          { { 0.25f, -0.31f, 0.55f }, { -0.18f, 0.94f, 0.22f }, { -0.75f, -0.18f, 0.63f } },
          { { 0.19f, -0.27f, 0.64f }, { 0.08f, 0.90f, -0.42f }, { -0.62f, 0.36f, 0.66f } },
          { { 0.11f, -0.21f, 0.60f }, { -0.18f, 0.22f, 0.96f }, { -0.30f, -0.93f, 0.18f } },
          { { 0.13f, -0.18f, 0.55f }, { -0.16f, 0.44f, 0.88f }, { -0.30f, -0.86f, 0.40f } } };
        static const HandBlow HAMMER_ = {  // short and from the wrist
          { { 0.23f, -0.23f, 0.48f }, { -0.25f, 0.90f, 0.34f }, { -0.75f, -0.30f, 0.58f } },
          { { 0.24f, -0.19f, 0.52f }, { 0.12f, 0.95f, -0.28f }, { -0.62f, 0.30f, 0.72f } },
          { { 0.13f, -0.20f, 0.55f }, { -0.36f, 0.38f, 0.85f }, { -0.30f, -0.91f, 0.28f } },
          { { 0.14f, -0.18f, 0.52f }, { -0.30f, 0.58f, 0.76f }, { -0.35f, -0.78f, 0.52f } } };
        static const HandBlow ANVIL_ = {  // at the anvil: carried low and to the side, the bar stays in sight
          { { 0.29f, -0.27f, 0.50f }, { 0.04f, 0.94f, 0.34f }, { -0.80f, -0.24f, 0.55f } },
          { { 0.28f, -0.19f, 0.52f }, { 0.34f, 0.92f, -0.18f }, { -0.66f, 0.34f, 0.67f } },
          { { 0.19f, -0.22f, 0.56f }, { -0.52f, 0.20f, 0.83f }, { -0.24f, -0.95f, 0.08f } },
          { { 0.21f, -0.19f, 0.53f }, { -0.42f, 0.50f, 0.76f }, { -0.35f, -0.82f, 0.45f } } };
        static const HandBlow SLASH = {  // the sword: from the right
          { { 0.25f, -0.27f, 0.52f }, { -0.36f, 0.83f, 0.42f }, { -0.70f, -0.50f, 0.50f } },
          { { 0.31f, -0.08f, 0.50f }, { 0.68f, 0.72f, 0.08f }, { -0.68f, 0.68f, 0.28f } },
          { { 0.05f, -0.18f, 0.58f }, { -0.66f, 0.28f, 0.70f }, { -0.66f, -0.75f, 0.0f } },
          { { -0.10f, -0.25f, 0.52f }, { -0.95f, -0.10f, 0.30f }, { -0.10f, -0.99f, 0.0f } } };
        static const HandBlow BACKHAND = {  // and back from the left
          SLASH.rest,
          { { -0.05f, -0.12f, 0.50f }, { -0.74f, 0.66f, 0.10f }, { 0.60f, 0.74f, 0.28f } },
          { { 0.14f, -0.18f, 0.60f }, { 0.36f, 0.32f, 0.88f }, { 0.88f, -0.42f, -0.20f } },
          { { 0.30f, -0.23f, 0.52f }, { 0.92f, 0.10f, 0.38f }, { 0.38f, -0.92f, 0.0f } } };
        const bool odd = handSwings & 1;
        const HandBlow& b = knife                  ? (odd ? JAB : SLICE)
                            : pick                 ? OVERHEAD
                            : axe                  ? CHOP
                            : s.hand == Sv::SWORD  ? (odd ? SLASH : BACKHAND)
                                                   : s.work.shape >= 0      ? ANVIL_
                                                   : HAMMER_;
        show(handSwing(b, w), knife ? 1.f : s.hand == Sv::SWORD ? 0.80f : 0.85f);
      }
    }
  }
  if (!menuOpen && !editing && !plain && s.have[Sv::LANTERN] > 0 && (s.hand == Sv::LANTERN || s.lantern())) {
    // it hangs from the fist and swings behind the steps
    const bool right = s.hand == Sv::LANTERN, burns = s.lantern();
    const float swayed = 0.10f * step_ + 0.03f * std::sin(2.3f * t);
    const Vec3 p = held_((right ? 0.24f : -0.27f) + sway, -0.005f + walk + idle - 0.22f * raise, 0.56f);
    put_(p, basis({ swayed * 0.6f, 1, 0.05f * std::sin(1.7f * t) }, { right ? -0.4f : 0.4f, 0, 1 }), Sv::M_LANTERN, 0.8f, 5, 0,
         burns ? 1.f : 0.f);
    if (burns) light(held_(right ? 0.20f : -0.23f, -0.14f + walk, 0.55f), 2.4f);  // over 2: a light that does not flicker
  }
  if (!menuOpen && !editing && !plain && s.lit()) {
    const Vec3 p = held_(-0.30f + sway, -0.30f + walk + idle, 0.62f);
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
