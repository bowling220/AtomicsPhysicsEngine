// What you do with your hands: the shovel, throwing, and drawing out a ball of water or earth. Part of struct Game (game.h).

void Game::stretchOrb(float) {
  const bool orb = held && beach.stateAt(2)[3] == 7 && !editing && !shovel;
  if (in.loose && (!orb || menuOpen || editing)) {
    in.loose = endHeld = false;
    if (!menuOpen && !editing && !testing) capture(true);
  }
  if (!orb) {
    if (strand || keepOrb) { keepOrb = strand = false; }
    return;
  }
  if (in.hit[VK_MENU]) {
    in.hit[VK_MENU] = false;
    in.loose = !in.loose;
    endHeld = false;
    ui.mDown = ui.mPressed = false;
    if (in.loose) {
      keepOrb = true;
      capture(false);
      POINT q;
      GetCursorPos(&q);
      ScreenToClient(hwnd, &q);
      ui.mx = q.x - ctx.boxX;
      ui.my = q.y - ctx.boxY;
      if (!strand) {
        orbBase = std::cbrt(std::max(0.01f, beach.stateAt(12)[0]) * 0.001f / 4.19f);
        const float z = 0.85f + 2 * orbBase;
        strand = true;
        morphPickup = false;
        endA = { 0, -0.16f - orbBase, z };
        endB = { 0, -0.16f + orbBase, z };
      }
    } else if (!testing) capture(true);
  }
  if (!in.loose) return;
  if (!ui.mDown) endHeld = false;
  auto under = [&](float z) {
    const float t = tan_(), w = (float)std::max(1u, ctx.box.width), h = (float)std::max(1u, ctx.box.height);
    return Vec3{ (2 * ui.mx / w - 1) * t * w / h * z, (1 - 2 * ui.my / h) * t * z, z };
  };
  if (ui.mPressed) {
    const Vec3 C = add(endA, add(endB, endA, -1), 0.5f), ax = add(endB, endA, -1);
    const float L = std::sqrt(ax.x * ax.x + ax.y * ax.y + ax.z * ax.z);
    Vec3 m = under(C.z);
    const float k = std::clamp(((m.x - endA.x) * ax.x + (m.y - endA.y) * ax.y) / std::max(1e-5f, ax.x * ax.x + ax.y * ax.y), 0.f,
                               1.f),
                gap = std::hypot(m.x - endA.x - ax.x * k, m.y - endA.y - ax.y * k);
    if (gap < 1.5f * orbBase + 0.03f) {
      endHeld = true;
      if (L < 2.6f * orbBase) {
        Vec3 q{ m.x - C.x, m.y - C.y, 0 };
        const float l = std::hypot(q.x, q.y);
        q = l > 0.1f * orbBase ? Vec3{ q.x / l, q.y / l, 0 } : Vec3{ 1, 0, 0 };
        endA = add(C, q, -orbBase);
        endB = add(C, q, orbBase);
      } else if (k < 0.5f) std::swap(endA, endB);
      m = under(endB.z);
      endOff = add(endB, m, -1);
    }
  }
  if (endHeld) {
    if (in.wheel != 0) endB.z = std::clamp(endB.z * std::pow(1.08f, in.wheel), 0.4f, 12.f);
    const Vec3 m = under(endB.z);
    Vec3 to{ m.x + endOff.x, m.y + endOff.y, endB.z }, d = add(to, endA, -1);
    const float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), least = 1.1f * orbBase,
                most = 2 * orbBase * std::exp(2 * std::log(orbBase / 0.006f));
    if (l > 1e-4f) endB = add(endA, d, std::clamp(l, least, most) / l);
  }
  in.wheel = 0;
}

void Game::useShovel(float dt) {
  const float* st = beach.stateAt(2);
  const bool have = held && st[3] == 5 && !editing;
  if (have && !shovel) {
    act = REST;
    load = 0;
    hint = 12;
  }
  dig = 0;
  pour[3] = 0;
  const bool l = in.left && !wasL, r = in.right && !wasR;
  wasL = in.left;
  wasR = in.right;
  const Vec3 H{ std::sin(yaw), 0, std::cos(yaw) }, R{ -std::cos(yaw), 0, std::sin(yaw) };
  const Vec3 d = fwd();
  if (!have) {
    if (shovel && load > 0) spill(add(eye, H, 0.6f), { 0, 0, 0 }, (int)std::lround((1 - poured) * GRAINS));
    shovel = false;
    if (pour[3] == 0) load = 0;
    return;
  }
  shovel = true;
  tool[0] = 0;
  const float* hit = beach.stateAt(0);
  const Vec3 at{ hit[0], hit[1], hit[2] };
  const float reach = std::hypot(at.x - eye.x, std::hypot(at.y - eye.y, at.z - eye.z));
  const bool near_ = hit[3] > 0.5f && reach < 2.7f;
  if (act == REST) {
    if (l && load == 0 && near_) {
      act = SCOOP;
      actT = 0;
      mark = at;
    } else if (l && load > 0) {
      act = TIP;
      actT = 0;
      from = poured;
      mark = near_ ? at : add(add(eye, H, 1.1f), { 0, -0.9f, 0 });
    } else if (r && load > 0) {
      act = FLING;
      actT = 0;
      from = poured;
    }
  }
  actT += dt;
  // where the middle of the shovel is, where its blade points, and the side the blade opens to
  Vec3 C = add(add(add(eye, H, 0.60f), R, 0.20f), { 0, -0.30f + 0.38f * std::sin(pitch), 0 }),
       D = unit(add(H, { 0, load > 0 ? 0.04f : 0.6f * std::sin(pitch) - 0.10f, 0 })), U{ 0, 1, 0 };
  auto pose = [&](Vec3 tip, Vec3 dir, Vec3& c) { c = add(tip, dir, -0.30f); };
  if (act == SCOOP) {  // down to the sand, in and forward, then up with the blade level
    const Vec3 in1 = unit(add(H, { 0, -1.1f, 0 })), in2 = unit(add(H, { 0, -0.25f, 0 }));
    Vec3 a, b, e;
    pose(add(mark, { 0, 0.02f, 0 }), in1, a);
    pose(add(add(mark, H, 0.10f), { 0, -0.05f, 0 }), in2, b);
    pose(add(add(mark, H, 0.08f), { 0, 0.18f, 0 }), unit(add(H, { 0, 0.08f, 0 })), e);
    const float t1 = 0.18f, t2 = t1 + DIG, t3 = t2 + 0.16f, t4 = t3 + 0.22f;
    if (actT < t1) {
      float k = ease(actT / t1);
      C = mix(C, a, k);
      D = unit(mix(D, in1, k));
    } else if (actT < t2) {
      float k = (actT - t1) / DIG;
      C = mix(a, b, k);
      D = unit(mix(in1, in2, k));
      dig = std::min(dt, t2 - actT + dt);
    } else if (actT < t3) {
      float k = ease((actT - t2) / 0.16f);
      C = mix(b, e, k);
      D = unit(mix(in2, unit(add(H, { 0, 0.08f, 0 })), k));
    } else {
      float k = ease((actT - t3) / 0.22f);
      C = mix(e, C, k);
      D = unit(mix(unit(add(H, { 0, 0.08f, 0 })), D, k));
    }
    // dig: the part of the bite taken this frame
    const float done = std::clamp((actT - t1) / DIG, 0.f, 1.f);
    if (done > load) {
      tool[0] = 1;
      dig = done - load;
      if (load == 0)
        for (int k = 0; k < 3; k++) loadMat[k] = beach.stateAt(10)[k];
      load = done;
      loadWet = beach.stateAt(1)[2];
    }
    if (actT >= t4) {
      act = REST;
      load = 1;
    }
  } else if (act == TIP) {  // over the spot, roll the blade over, come back
    Vec3 over;
    pose(add(add(mark, H, 0.10f), { 0, 0.22f, 0 }), H, over);
    const float k = ease(actT / 0.22f) * (1 - ease((actT - 0.75f) / 0.25f)),
                roll = 2.4f * ease((actT - 0.18f) / 0.28f) * (1 - ease((actT - 0.75f) / 0.2f));
    C = mix(C, over, k);
    D = unit(mix(D, H, k));
    U = add(Vec3{ 0, std::cos(roll), 0 }, R, std::sin(roll));
    if (actT > 0.30f)
      spill(add(C, D, 0.2f), { 0, -0.2f, 0 },
            (int)(GRAINS * std::min(1.f, from + (1 - from) * (actT - 0.30f) / 0.30f) + 0.5f) - (int)std::lround(poured * GRAINS));
    if (actT >= 1.0f) act = REST;
  } else if (act == FLING) {  // back, then a fast swing forward and up
    const float back = ease(actT / 0.16f) * (1 - ease((actT - 0.16f) / 0.12f)),
                out = ease((actT - 0.16f) / 0.14f) * (1 - ease((actT - 0.42f) / 0.25f));
    C = add(add(add(C, H, 0.35f * out - 0.22f * back), { 0, 1, 0 }, 0.26f * out - 0.10f * back), R, -0.1f * out);
    D = unit(add(D, { 0, 1, 0 }, 0.8f * out - 0.2f * back));
    if (actT > 0.24f) {
      const Vec3 v = add(Vec3{ d.x * 5.2f, d.y * 5.2f, d.z * 5.2f }, { 0, 1, 0 }, 1.6f);
      spill(add(C, D, 0.25f), v,
            (int)(GRAINS * std::min(1.f, from + (1 - from) * (actT - 0.24f) / 0.08f) + 0.5f) - (int)std::lround(poured * GRAINS));
    }
    if (actT >= 0.68f) act = REST;
  }
  // loose grains roll off the heap while you carry it: the faster you move or turn, the more. They are part of the load
  if (act == REST && load > 0) {
    const float go = std::hypot(C.x - holdP[0], std::hypot(C.y - holdP[1], C.z - holdP[2])) / std::max(dt, 1e-3f);
    shake += dt * std::min(go, 4.f) * 2.5f;
    if (shake > 1) {
      shake = 0;
      spill(add(add(C, D, 0.16f + 0.10f * (rand() % 100) / 100),
                { R.x * (rand() % 2 ? 0.07f : -0.07f), 0.02f, R.z * (rand() % 2 ? 0.07f : -0.07f) }),
            { 0, 0, 0 }, 1);
    }
  } else shake = 0;
  if (act == REST && poured >= 0.999f) {
    load = 0;
    poured = 0;
  }
  // axes of the model: the blade is at -x, it opens to +y
  const Vec3 X{ -D.x, -D.y, -D.z }, Z = unit(cross(X, U)), Y = cross(Z, X);
  const float m[9] = { X.x, Y.x, Z.x, X.y, Y.y, Z.y, X.z, Y.z, Z.z }, tr = m[0] + m[4] + m[8];
  float* q = holdQ;
  if (tr > 0) {
    float s = std::sqrt(tr + 1) * 2;
    q[3] = s / 4;
    q[0] = (m[7] - m[5]) / s;
    q[1] = (m[2] - m[6]) / s;
    q[2] = (m[3] - m[1]) / s;
  } else if (m[0] > m[4] && m[0] > m[8]) {
    float s = std::sqrt(1 + m[0] - m[4] - m[8]) * 2;
    q[3] = (m[7] - m[5]) / s;
    q[0] = s / 4;
    q[1] = (m[1] + m[3]) / s;
    q[2] = (m[2] + m[6]) / s;
  } else if (m[4] > m[8]) {
    float s = std::sqrt(1 + m[4] - m[0] - m[8]) * 2;
    q[3] = (m[2] - m[6]) / s;
    q[0] = (m[1] + m[3]) / s;
    q[1] = s / 4;
    q[2] = (m[5] + m[7]) / s;
  } else {
    float s = std::sqrt(1 + m[8] - m[0] - m[4]) * 2;
    q[3] = (m[3] - m[1]) / s;
    q[0] = (m[2] + m[6]) / s;
    q[1] = (m[5] + m[7]) / s;
    q[2] = s / 4;
  }
  holdP[0] = C.x;
  holdP[1] = C.y;
  holdP[2] = C.z;
}

// n grains leave the blade this frame (64 at most: the rest follows in the next ones)
void Game::spill(Vec3 p, Vec3 v, int n) {
  // amounts are heights in a 5 cm cell
  n = std::clamp(n, 0, 64);
  pour[0] = p.x;
  pour[1] = p.y;
  pour[2] = p.z;
  pour[3] = (float)n;
  pourV[0] = v.x;
  pourV[1] = v.y;
  pourV[2] = v.z;
  pourV[3] = 3.14159265f * BITE * BITE / 2 * DEEP / (0.05f * 0.05f) / GRAINS;
  poured += n / GRAINS;
}

void Game::toss(int type, float size, float speed) {
  Vec3 d = fwd();
  spawn[0] = eye.x + d.x * 0.8f;
  spawn[1] = eye.y + d.y * 0.8f - 0.1f;
  spawn[2] = eye.z + d.z * 0.8f;
  spawn[3] = (float)type;
  if (type != 6) speed *= set_[Settings::THROW];
  spawnV[0] = d.x * speed;
  spawnV[1] = d.y * speed + 1;
  spawnV[2] = d.z * speed;
  spawnV[3] = size;
  if (type != 6) nextSlot();
}
