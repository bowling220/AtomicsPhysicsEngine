// The furnishings of a house (Survival::HOMES, shaders/home.glsl): where each may stand or hang, what holds it, and what E does
// with it: sitting, stores, the hearth and its pot, lamps, shutters, carving, the map, and the good of an evening by your own
// fire. Part of struct Game (game.h).

// ---- where they go

// the flat top of a piece that small things may stand on, in its own axes
struct HomeTop {
  int shape;
  float y, hx, z0, z1;
};

static const HomeTop* topOf(int shape) {
  using S = Survival;
  static constexpr HomeTop TOPS[] = {
    { S::B_TABLE, 0.773f, 0.62f, -0.32f, 0.32f },      { S::B_WORKBENCH, 0.850f, 0.80f, -0.20f, 0.20f },
    { S::B_STOOL, 0.485f, 0.06f, -0.06f, 0.06f },      { S::H_BENCH, 0.455f, 0.62f, -0.06f, 0.06f },
    { S::H_SHELF, 0.000f, 0.52f, 0.13f, 0.18f },       { S::H_HEARTH, 1.063f, 0.72f, 0.28f, 0.28f },
    { S::H_DESK, 0.773f, 0.56f, -0.04f, 0.26f },       { S::H_MAPTABLE, 0.797f, 0.74f, -0.45f, 0.45f }
  };
  for (const HomeTop& t : TOPS)
    if (t.shape == shape) return &t;
  return nullptr;
}

static constexpr float CEILING = Survival::SILL + 2.5f;  // the top of the walls over the floor they stand on
static constexpr float BEAM_DEEP = 0.187f, HEARTH_TOP = 1.36f, FLUE = 1.5f, FLUE_BACK = -0.12f;

static bool isWindow(int shape) {
  using S = Survival;
  return shape == S::B_LOGWINDOW || shape == S::B_PLANKWINDOW || shape == S::B_STONEWINDOW;
}

// how far the skin of a wall stands out from its middle
static float faceOf(int wall) {
  return wall >= Survival::B_STONEWALL && wall <= Survival::B_STONEDOOR ? 0.16f : 0.09f;
}

// how many lengths of chimney stand on a hearth
static int flues(const Game& G, const Survival::Thing& hearth) {
  using S = Survival;
  Vec3 c, at;
  float a, b;
  G.thingAt(hearth, c, a);
  const Vec3 foot = fromAxes(c, a, 0, HEARTH_TOP, FLUE_BACK);
  int n = 0;
  for (const S::Thing& t : G.surv->things) {
    if (t.shape != S::H_CHIMNEY) continue;
    G.thingAt(t, at, b);
    if (std::hypot(at.x - foot.x, at.z - foot.z) < 0.25f && at.y > foot.y - 0.2f) n++;
  }
  return n;
}

// does something still hold it? rest: what the pieces of the house have left (restAll)
static bool homeHolds(const Game& G, const Survival::Thing& t, const Survival::Home_& h, const std::vector<int>& rest) {
  using S = Survival;
  using P = S::Piece;
  const S& s = *G.surv;
  Vec3 at, c;
  float turn, a, u, v;
  G.thingAt(t, at, turn);
  auto pieces = [&](auto good) {
    for (size_t n = 0; n < s.pieces.size(); n++) {
      if (rest[n] < 0) continue;
      G.pieceAt(s.houses[s.pieces[n].house], s.pieces[n], c, a);
      inAxes(c, a, at, u, v);
      if (good(s.pieces[n])) return true;
    }
    return false;
  };
  auto things = [&](int shape, auto good) {
    for (const S::Thing& o : s.things) {
      if (shape && o.shape != shape || &o == &t) continue;
      G.thingAt(o, c, a);
      inAxes(c, a, at, u, v);
      if (good(o)) return true;
    }
    return false;
  };
  switch (h.where) {
    case S::ON_WALL:
    case S::IN_WINDOW:
      return pieces([&](const P& o) {
        return o.group() == P::EDGES && !P::weak(o.shape) && (h.where == S::ON_WALL || isWindow(o.shape)) && std::fabs(u) < 1.6f &&
               std::fabs(v) < 0.35f && at.y > c.y - 0.1f && at.y < c.y + 2.6f;
      });
    case S::ON_TOP:
      return things(0, [&](const S::Thing& o) {
        const HomeTop* q = topOf(o.shape);
        return q && std::fabs(at.y - c.y - q->y) < 0.06f && std::fabs(u) < q->hx + 0.08f && v > q->z0 - 0.08f && v < q->z1 + 0.08f;
      });
    case S::ON_CEILING:
      return things(S::H_BEAM, [&](const S::Thing&) {
               return std::fabs(u) < 1.5f && std::fabs(v) < 0.2f && std::fabs(at.y - c.y + BEAM_DEEP) < 0.1f;
             }) ||
             pieces([&](const P& o) {
               return o.group() == P::FLOORS && std::fabs(u) < 1.5f && std::fabs(v) < 1.5f && std::fabs(at.y - c.y + 0.03f) < 0.1f;
             });
    case S::AS_BEAM: {
      // a wall or a post under one of its ends, or a beam that goes on there and has one
      auto ends = [&](Vec3 b, float way) {
        for (float k : { -1.5f, 1.5f }) {
          const Vec3 e = fromAxes(b, way, k, 0, 0);
          for (size_t n = 0; n < s.pieces.size(); n++) {
            const P& o = s.pieces[n];
            if (rest[n] < 0 || o.group() != P::POSTS && o.group() != P::EDGES || P::weak(o.shape)) continue;
            G.pieceAt(s.houses[o.house], o, c, a);
            inAxes(c, a, e, u, v);
            if (std::fabs(b.y - c.y - 2.5f) < 0.2f && std::fabs(v) < 0.3f && std::fabs(u) < (o.group() == P::POSTS ? 0.3f : 1.6f)) return true;
          }
        }
        return false;
      };
      if (ends(at, turn)) return true;
      for (const S::Thing& o : s.things) {
        if (o.shape != S::H_BEAM || &o == &t) continue;
        Vec3 b;
        float way, x, z;
        G.thingAt(o, b, way);
        inAxes(at, turn, b, x, z);
        if (std::fabs(b.y - at.y) < 0.1f && std::fabs(z) < 0.2f && std::fabs(std::fabs(x) - 3) < 0.2f && ends(b, way)) return true;
      }
      return false;
    }
    case S::ON_HEARTH:
      return things(0, [&](const S::Thing& o) {
        if (o.shape == S::H_HEARTH) return std::fabs(u) < 0.2f && std::fabs(v - FLUE_BACK) < 0.2f && std::fabs(at.y - c.y - HEARTH_TOP) < 0.1f;
        return o.shape == S::H_CHIMNEY && std::fabs(u) < 0.2f && std::fabs(v) < 0.2f && std::fabs(at.y - c.y - FLUE) < 0.1f;
      });
    case S::IN_HEARTH:
      return things(S::H_HEARTH, [&](const S::Thing&) { return std::fabs(u) < 0.4f && std::fabs(v) < 0.4f && std::fabs(at.y - c.y) < 0.6f; });
  }
  return false;
}

// where one would go that does not stand on the floor by itself
Survival::Thing Game::homePlaced(const Survival::Home_& h, bool& fits, const char*& why) {
  using S = Survival;
  using P = S::Piece;
  S& s = *surv;
  S::Thing t;
  t.shape = h.shape;
  const Vec3 d = fwd(), to = aimPoint();
  Vec3 at = to, c;
  float turn = yaw + 3.14159265f + s.ghostTurn * 0.2618f, a, u, v;
  auto done = [&](const char* no) {
    t.n = W.chart.dir(at.x, at.z);
    t.y = float(at.y + W.datum);
    t.turn = turn - turnAt(t.n, 0);
    why = no;
    fits = !*no;
    return t;
  };

  if (h.where == S::ON_WALL || h.where == S::IN_WINDOW) {
    // the wall you look at, and the height
    const P* wall = nullptr;
    for (float l = 0.3f; l < 4.6f && !wall; l += 0.05f) {
      const Vec3 q = add(eye, d, l);
      for (const P& o : s.pieces) {
        if (o.group() != P::EDGES || P::weak(o.shape)) continue;
        pieceAt(s.houses[o.house], o, c, a);
        inAxes(c, a, q, u, v);
        if (std::fabs(u) > 1.5f || std::fabs(v) > 0.18f || q.y < c.y || q.y > c.y + 2.5f) continue;
        wall = &o;
        break;
      }
    }
    if (!wall) return done(h.where == S::IN_WINDOW ? "Look at a window" : "Look at a wall");
    float eu, ev, pu, pv;
    inAxes(c, a, eye, eu, ev);
    inAxes(c, a, add(c, d, 1), pu, pv);  // pv: how much you look through the wall
    const float side = ev > 0 ? 1.f : -1.f, face = faceOf(wall->shape), along = std::fabs(pv) > 0.05f ? (side * face - ev) / pv : 0,
                far_ = std::clamp(along, 0.f, 6.f);
    turn = a + (side > 0 ? 0 : 3.14159265f);
    float x = std::clamp(eu + pu * far_, -1.48f + h.hx, 1.48f - h.hx), y = eye.y + d.y * far_ - c.y;
    if (h.hx > 1.48f) x = 0;
    y = std::clamp(std::round(y * 10) / 10, 0.05f + h.hy - h.mid, 2.45f - h.hy - h.mid);
    if (h.where == S::IN_WINDOW) {
      at = fromAxes(c, a, 0, 1.40f, h.shape == S::H_GLASS ? 0 : side * face);
      if (!isWindow(wall->shape)) return done("Look at a window");
      for (const S::Thing& o : s.things) {
        Vec3 q;
        float b;
        thingAt(o, q, b);
        if (o.shape == h.shape && leng(add(q, at, -1)) < 0.5f) return done("There is one already");
      }
      return done("");
    }
    at = fromAxes(c, a, x, y, side * face);
    // the hole of a door or a window
    const bool door = P::door(wall->shape), window = isWindow(wall->shape);
    if ((door || window) && std::fabs(x) < h.hx + (door ? 0.68f : 0.52f) && y + h.mid - h.hy < (door ? 2.2f : 1.88f) &&
        y + h.mid + h.hy > (door ? 0.f : 0.92f))
      return done("There is no wall behind it");
    for (const S::Thing& o : s.things) {
      const S::Home_* q = S::homeOf(o.shape);
      if (o.shape != S::B_WALLTORCH && !(q && q->where == S::ON_WALL)) continue;
      Vec3 p;
      float b, x1, z1;
      thingAt(o, p, b);
      inAxes(c, a, p, x1, z1);
      const BuildBox k = boxOf(o.shape);
      if (std::fabs(z1 - side * face) < 0.12f && std::fabs(x1 - x) < h.hx + k.hx && std::fabs(p.y - c.y + k.mid - y - h.mid) < h.hy + k.hy - 0.01f)
        return done("Something hangs there");
    }
    return done("");
  }

  if (h.where == S::ON_TOP) {
    // the nearest table or shelf under your look, else the floor
    float nearest = std::min(leng(add(to, eye, -1)) + 0.45f, 4.f);
    const S::Thing* on = nullptr;
    for (const S::Thing& o : s.things) {
      const HomeTop* q = topOf(o.shape);
      if (!q || d.y > -0.02f) continue;
      thingAt(o, c, a);
      const float l = (c.y + q->y - eye.y) / d.y;
      if (l < 0.3f || l > nearest) continue;
      const Vec3 p = add(eye, d, l);
      inAxes(c, a, p, u, v);
      if (std::fabs(u) > q->hx + 0.12f || v < q->z0 - 0.14f || v > q->z1 + 0.14f) continue;
      nearest = l;
      on = &o;
      at = fromAxes(c, a, std::clamp(u, -q->hx, q->hx), q->y, std::clamp(v, q->z0, q->z1));
    }
    if (!on) {
      at.y = std::max(groundAt(at.x, at.z), standing(at.x, at.z, at.y - 0.30f));
      if (at.y > eye.y - 0.4f || at.y < to.y - 0.6f) return done("Look at a table, a shelf or the floor");
      if (planet::height(W.chart.dir(at.x, at.z)) < 0.05) return done("Not in the water");
    }
    if (std::hypot(at.x - eye.x, at.z - eye.z) > 4.5f) return done("Too far");
    for (const S::Thing& o : s.things) {
      if (&o == on) continue;
      const S::Home_* q = S::homeOf(o.shape);
      if (o.shape == S::H_MAT || o.shape == S::H_HIDERUG) continue;
      thingAt(o, c, a);
      inAxes(c, a, at, u, v);
      const BuildBox k = boxOf(o.shape);
      if (std::fabs(u) < k.hx + 0.8f * h.hx && std::fabs(v) < k.hz + 0.8f * h.hz && at.y < c.y + k.mid + k.hy - 0.02f &&
          at.y + 2 * h.hy > c.y + k.mid - k.hy + 0.02f)
        return done(q && q->where == S::ON_TOP ? "Something stands there" : "Look at its top");
    }
    return done("");
  }

  if (h.where == S::ON_CEILING) {
    float nearest = 4.5f;
    bool any = false;
    for (const S::Thing& o : s.things) {
      if (o.shape != S::H_BEAM) continue;
      thingAt(o, c, a);
      // along the look: where it passes nearest to the beam
      for (float l = 0.4f; l < nearest; l += 0.05f) {
        const Vec3 p = add(eye, d, l);
        inAxes(c, a, p, u, v);
        if (std::fabs(p.y - c.y + 0.1f) > 0.25f || std::fabs(v) > 0.3f || std::fabs(u) > 1.45f) continue;
        nearest = l;
        any = true;
        at = fromAxes(c, a, std::clamp(u, -1.3f, 1.3f), -BEAM_DEEP, 0);
        break;
      }
    }
    if (!any && d.y > 0.1f)
      for (const P& o : s.pieces) {
        if (o.group() != P::FLOORS) continue;
        pieceAt(s.houses[o.house], o, c, a);
        const float l = (c.y - 0.03f - eye.y) / d.y;
        if (l < 0.2f || l > nearest) continue;
        inAxes(c, a, add(eye, d, l), u, v);
        if (std::fabs(u) > 1.4f || std::fabs(v) > 1.4f) continue;
        nearest = l;
        any = true;
        at = add(eye, d, l);
      }
    if (!any) return done("Look up at a beam or an upper floor");
    for (const S::Thing& o : s.things) {
      if (o.shape != h.shape) continue;
      thingAt(o, c, a);
      if (leng(add(c, at, -1)) < 0.35f) return done("Something hangs there");
    }
    return done("");
  }

  if (h.where == S::AS_BEAM) {
    // the cell you look into, on your storey
    const P* cell = nullptr;
    float high_ = -1e9f, best = 1e9f;
    Vec3 look = eye;
    look.x += 1.6f * std::sin(yaw), look.z += 1.6f * std::cos(yaw);
    for (const P& o : s.pieces) {
      if (o.group() != P::FLOORS) continue;
      pieceAt(s.houses[o.house], o, c, a);
      if (c.y > eye.y - 0.8f || c.y < eye.y - 2.4f) continue;
      const float l = std::hypot(c.x - look.x, c.z - look.z);
      if (l > 2.4f || l > best) continue;
      best = l;
      high_ = c.y;
      cell = &o;
    }
    if (!cell) return done("Stand in the room it is for");
    pieceAt(s.houses[cell->house], *cell, c, a);
    at = { c.x, high_ + CEILING, c.z };
    turn = a + 1.5707963f * ((int)std::lround(std::remainder(yaw - a, 6.2831853f) / 1.5707963f) + s.ghostTurn + 1 & 1);  // along your look
    for (const S::Thing& o : s.things) {
      if (o.shape != S::H_BEAM) continue;
      thingAt(o, c, a);
      if (leng(add(c, at, -1)) < 0.3f) return done("There is one already");
    }
    const S::Thing probe = done("");
    return done(homeHolds(*this, probe, h, restAll(*this)) ? "" : "It needs a wall under its end. R turns it");
  }

  if (h.where == S::ON_HEARTH || h.where == S::IN_HEARTH) {
    const S::Thing* hearth = nullptr;
    float best = 1.3f;
    for (const S::Thing& o : s.things) {
      if (o.shape != S::H_HEARTH) continue;
      thingAt(o, c, a);
      const float l = std::hypot(c.x - to.x, c.z - to.z);
      if (l < best && std::hypot(c.x - eye.x, c.z - eye.z) < 5) best = l, hearth = &o;
    }
    if (!hearth) return done("Look at a hearth");
    thingAt(*hearth, c, turn);
    if (h.where == S::ON_HEARTH) {
      const int n = flues(*this, *hearth);
      at = fromAxes(c, turn, 0, HEARTH_TOP + FLUE * n, FLUE_BACK);
      return done(n >= 6 ? "It is high enough" : "");
    }
    at = fromAxes(c, turn, 0, 0.192f, 0.05f);
    for (const S::Thing& o : s.things) {
      if (o.shape != h.shape) continue;
      Vec3 q;
      thingAt(o, q, a);
      if (leng(add(q, at, -1)) < 0.3f) return done("There is one already");
    }
    return done("");
  }
  return done("Not here");
}

// ---- what is seen of them

// what is most in an open store, and how full it is
static float fillOf(const Survival& s, uint64_t key) {
  using S = Survival;
  const auto it = s.chests.find(key);
  if (it == s.chests.end()) return 0;
  int kind[6] = {}, all = 0;
  for (int i = 0; i < S::ITEMS; i++) {
    const int n = it->second[i], k = i == S::STICK || i == S::LOG || i == S::PLANK                                       ? 1
                                     : i == S::STONE || i == S::FLINT || i == S::COPPER_ORE || i == S::IRON || i == S::CRYSTAL ? 2
                                     : i == S::COAL || i == S::CHARCOAL                                                  ? 3
                                     : i == S::CLAY || i == S::SAND                                                      ? 4
                                                                                                                         : 5;
    kind[k] += n;
    all += n;
  }
  if (!all) return 0;
  return float(std::max_element(kind, kind + 6) - kind) + std::min(0.97f, 0.12f + all / 50.f);
}

float Game::homePose(const Survival::Thing& t) const {
  using S = Survival;
  switch (t.shape) {
    case S::H_CRATE:
    case S::H_BARREL:
    case S::H_BASKET: return fillOf(*surv, thingKey(t));
    case S::H_CHIMNEY: {
      Vec3 at, c;
      float a;
      thingAt(t, at, a);
      for (const S::Thing& o : surv->things)
        if (o.shape == S::H_CHIMNEY && &o != &t) {
          thingAt(o, c, a);
          if (c.y > at.y + 1 && c.y < at.y + 2 && std::hypot(c.x - at.x, c.z - at.z) < 0.25f) return 0;
        }
      return 1;
    }
    case S::H_COOKPOT: return t.b ? 0.17f * t.b : t.a ? 0.75f : 0;
    case S::H_DRYLINE: return t.b ? 10.f * (t.a == 1 ? 1 : t.t >= DRY_TIME ? 3 : 2) + t.b : 0;
    case S::H_SHUTTERS: return t.eased < 0 ? t.how : t.eased;
    case S::H_PANEL:
    case S::H_FIGURE: return t.a + std::min(t.how, 0.99f);
  }
  return 0;
}

float Game::homeGlow(const Survival::Thing& t) const {
  using S = Survival;
  if (t.shape == S::H_HEARTH) return t.t > 0 ? std::min(1.f, 0.45f + t.t / 120) : 0;
  if (t.shape == S::H_COOKPOT) return hearthOf(t) ? 1.f : 0.f;
  return t.how > 0 && lampOf(t.shape) ? 1.f : 0.f;
}

// what burns with a flame of its own: how high over its origin, how far in front, how strong. 0: nothing does
const Game::Lamp* Game::lampOf(int shape) {
  using S = Survival;
  static constexpr Lamp LAMPS[] = { { S::B_WALLTORCH, 1.95f, 0.30f, 1.0f }, { S::H_HANGLAMP, -0.62f, 0, 1.0f },
                                    { S::H_CANDLE, 0.24f, 0.02f, 0.45f },   { S::H_DESK, 1.02f, 0.10f, 0.40f },
                                    { S::H_SURVEYLAMP, 1.38f, 0.35f, 3.0f } };
  for (const Lamp& l : LAMPS)
    if (l.shape == shape) return &l;
  return nullptr;
}

// the burning hearth a pot hangs in
const Survival::Thing* Game::hearthOf(const Survival::Thing& pot) const {
  Vec3 at, c;
  float a;
  thingAt(pot, at, a);
  for (const Survival::Thing& o : surv->things) {
    if (o.shape != Survival::H_HEARTH || o.t <= 0) continue;
    thingAt(o, c, a);
    if (leng(add(c, at, -1)) < 0.6f) return &o;
  }
  return nullptr;
}

// what lies on a shelf and hangs on a rack
void Game::homeShown(std::vector<Shown>& out) const {
  using S = Survival;
  const S& s = *surv;
  for (const S::Thing& t : s.things) {
    if (t.shape != S::H_SHELF && t.shape != S::H_TOOLRACK) continue;
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    if (leng(add(c, eye, -1)) > 14) continue;
    const Vec3 x = fromAxes({}, turn, 1, 0, 0), z = fromAxes({}, turn, 0, 0, 1), y{ 0, 1, 0 };
    if (t.shape == S::H_TOOLRACK) {
      for (int i = 0; i < 4; i++) {
        if (t.hold[i] < 0) continue;
        // the head lies on the upper pegs, flat against the wall
        const int kind = S::shapeOf(t.hold[i]);
        const bool up = t.hold[i] == S::LANTERN;
        const float size = t.hold[i] == S::BOW || t.hold[i] == S::SPEAR || t.hold[i] == S::IRON_SPEAR || t.hold[i] == S::ROD ? 0.42f : 0.85f;
        out.push_back({ fromAxes(c, turn, (i - 1.5f) * 0.32f, up ? 0.16f : -0.14f, 0.10f), up ? Quat::of(x, y, z) : Quat::of(add({}, z, -1), y, x),
                        kind, 5 + 100.f * s.notch[t.hold[i]], 0, 0, size });
      }
      continue;
    }
    const auto it = s.chests.find(thingKey(t));
    if (it == s.chests.end()) continue;
    int n = 0;
    for (int i = 0; i < S::ITEMS && n < 4; i++) {  // no more: every one is a thing for the card to walk through
      if (!it->second[i]) continue;
      const bool lies = S::held(i) || i == S::STICK || i == S::LOG || i == S::PLANK || i == S::ARROW || i == S::FEATHER;
      const float size = i == S::LOG                                      ? 0.12f
                         : i == S::PLANK                                  ? 0.20f
                         : S::held(i) || i == S::STICK || i == S::ARROW   ? 0.33f
                         : i == S::HIDE || i == S::JERKY                  ? 0.16f
                         : i == S::SAND || i == S::SCRAP                  ? 0.30f
                         : i == S::GLASS || i == S::CANVAS                ? 0.22f
                         : i == S::HERBS                                  ? 0.40f
                                                                          : 0.70f;
      const float lift = i == S::GLASS || i == S::CANVAS ? 0.11f : i == S::HERBS ? 0.17f : i == S::JERKY ? 0.10f : lies ? 0.03f : 0;
      const Vec3 at = fromAxes(c, turn, (n - 1.5f) * 0.28f, 0.002f + lift, 0.15f);
      out.push_back({ at, lies ? Quat::of(y, unit(add(x, z, 0.5f)), cross(y, unit(add(x, z, 0.5f)))) : Quat::of(x, y, z), S::shapeOf(i), 5.f + n,
                      i == S::ROAST ? 1.f : i == S::JERKY ? 34.f : 0.f, 0, size });
      n++;
    }
  }
}

// ---- what E does with them

static std::string lowered(std::string t) {
  if (!t.empty()) t[0] = (char)std::tolower(t[0]);
  return t;
}

const char* Game::nameOfPiece(int shape) {
  const int i = planOf(shape);
  return i < 0 ? "" : PIECES[i].name;
}

static constexpr const char* CARVED[2][4] = { { "the sun over the hills", "a fern", "two bands", "the mountain" },
                                              { "an owl", "a bear", "a trout", "three faces" } };

bool Game::homeUse(bool doIt, std::string& words) {
  using S = Survival;
  S& s = *surv;
  int piece, thing;
  if (s.inCave || seat >= 0 || !lookedAt(piece, thing, 3.2f) || thing < 0) return false;
  if (s.things[thing].shape == S::H_COOKPOT && !s.things[thing].b && !hearthOf(s.things[thing])) {  // first a fire under it
    Vec3 at, c;
    float a;
    thingAt(s.things[thing], at, a);
    for (size_t i = 0; i < s.things.size(); i++) {
      thingAt(s.things[i], c, a);
      if (s.things[i].shape == S::H_HEARTH && leng(add(c, at, -1)) < 0.6f) {
        thing = (int)i;
        break;
      }
    }
  }
  S::Thing& t = s.things[thing];
  const std::string name = lowered(nameOfPiece(t.shape));
  auto pct = [](float v) { return std::to_string(int(std::clamp(v, 0.f, 1.f) * 100)) + " %"; };
  auto spend = [&](int item, int n) { s.have[item] = std::max(0, s.have[item] - n); };
  Vec3 c;
  float turn, u, v;
  thingAt(t, c, turn);
  switch (t.shape) {
    case S::H_CHAIR:
    case S::H_BENCH:
    case S::B_STOOL:
      words = "E  sit down";
      if (doIt) {
        seat = thing;
        s.hand = -1;
        // (you turn round and look where the seat does)
        yaw = t.shape == S::B_STOOL ? yaw + 3.14159265f : turn;
        pitch = 0;
        sound.creak = 0.4f * loud();
      }
      return true;
    case S::H_PLANKBED:
      words = sunUp(sunAngle) > 0.12f ? "E  make this your bed (sleep when it is dark)" : "E  sleep until morning";
      if (doIt) sleepAt();
      return true;
    case S::H_TOOLRACK: {
      // the peg you look at, or the nearest that will do
      const Vec3 q = add(eye, fwd(), leng(add(c, eye, -1)));
      inAxes(c, turn, q, u, v);
      const bool hang = S::held(s.hand);
      int best = -1;
      for (int i = 0; i < 4; i++)
        if (t.hold[i] < 0 == hang && (best < 0 || std::fabs((i - 1.5f) * 0.32f - u) < std::fabs((best - 1.5f) * 0.32f - u))) best = i;
      if (best < 0) words = hang ? "The rack is full" : "A tool rack. Take a tool in your hand to hang it here";
      else if (hang) {
        words = "E  hang up the " + lowered(S::NAME[s.hand]);
        if (doIt) {
          t.hold[best] = s.hand;
          spend(s.hand, 1);
          s.hand = -1;
          sound.thud = 0.2f * loud();
        }
      } else {
        words = "E  take the " + lowered(S::NAME[t.hold[best]]);
        if (doIt) {
          const int item = t.hold[best];
          t.hold[best] = -1;
          gain(item, 1);
          if (s.creative) s.bag[item]++;
          s.hand = item;
          sound.creak = 0.3f * loud();
        }
      }
      return true;
    }
    case S::H_HEARTH: {
      const bool burns = t.t > 0;
      const int fuel = s.have[S::LOG] ? S::LOG : s.have[S::STICK] > 1 ? S::STICK : -1;
      if (burns && s.have[S::MEAT] && !s.creative) {
        words = "E  roast meat";
        if (doIt && roastFor <= 0) roastFor = 4;
      } else if (t.t > 900) words = "It will burn for a long while";
      else if (fuel < 0) words = burns ? "Bring logs or sticks to feed it" : "A cold hearth. It wants logs or sticks";
      else {
        words = !burns ? "E  light the hearth" : fuel == S::LOG ? "E  lay a log on" : "E  put sticks on";
        if (doIt) {
          spend(fuel, fuel == S::LOG ? 1 : 2);
          t.t = std::max(t.t, 0.f) + (fuel == S::LOG ? 300 : 90);
          sound.thud = 0.25f * loud();
          sparks(fromAxes(c, turn, 0, 0.25f, 0.10f), 10, false);
        }
      }
      return true;
    }
    case S::H_COOKPOT: {
      // a: meat in it, how: with herbs, b: bowls that are ready
      if (t.b) {
        words = "E  eat the stew (" + std::to_string(t.b) + ")";
        if (doIt) {
          t.b--;
          s.food = std::min(1.f, s.food + 0.40f);
          s.drink = std::min(1.f, s.drink + 0.15f);
          s.warmth = std::min(1.f, s.warmth + 0.15f);
          if (t.how > 0) s.health = std::min(1.f, s.health + 0.08f);
          if (!t.b) t.how = 0;
          tell(t.b ? "Hot and thick." : "The pot is empty.", 2);
        }
      } else if (t.a) words = hearthOf(t) ? "The stew simmers, " + pct(t.t / STEW_TIME) : "The stew wants a fire under it";
      else if (s.have[S::MEAT] >= 2) {
        words = s.have[S::HERBS] ? "E  put in 2 meat and herbs" : "E  put in 2 meat";
        if (doIt) {
          spend(S::MEAT, 2);
          t.how = s.have[S::HERBS] > 0;
          if (t.how > 0) spend(S::HERBS, 1);
          t.a = 2;
          t.t = 0;
          sound.splash = 0.25f * loud();
        }
      } else words = "A pot for stew: two pieces of raw meat, and herbs if you have them";
      return true;
    }
    case S::H_DRYLINE: {
      const bool ready = t.b && (t.a == 1 || t.t >= DRY_TIME);
      if (ready) {
        const int item = t.a == 1 ? S::HERBS : S::JERKY;
        words = t.a == 1 ? "E  take the herbs down" : "E  take the dried meat";
        if (doIt) gain(item, t.b), t.a = t.b = 0, t.t = 0;
      } else if (t.b) words = "Meat drying, " + pct(t.t / DRY_TIME);
      else if (s.have[S::MEAT] || s.have[S::HERBS]) {
        const int item = s.have[S::MEAT] ? S::MEAT : S::HERBS, n = std::min(6, s.have[item]);
        words = item == S::MEAT ? "E  hang meat up to dry" : "E  hang up the herbs";
        if (doIt) {
          spend(item, n);
          t.a = item == S::MEAT ? 2 : 1;
          t.b = n;
          t.t = 0;
          sound.creak = 0.2f * loud();
        }
      } else words = "A drying line, for meat and herbs";
      return true;
    }
    case S::H_HANGLAMP:
    case S::H_CANDLE:
    case S::H_SURVEYLAMP:
      words = t.how > 0 ? "E  put it out" : "E  light it";
      if (doIt) t.how = t.how > 0 ? 0.f : 1.f, sound.creak = 0.1f * loud();
      return true;
    case S::H_SHUTTERS:
      words = t.how > 0 ? "E  shut the shutters" : "E  open the shutters";
      if (doIt) {
        if (t.eased < 0) t.eased = t.how;
        t.how = t.how > 0 ? 0.f : 1.f;
        sound.creak = 0.5f * loud();
      }
      return true;
    case S::H_DESK:
      words = "E  read the journal";
      if (doIt) sound.creak = 0.15f * loud(), openPage(JOURNALPAGE);
      return true;
    case S::H_MAPTABLE:
      words = "E  look at the map";
      if (doIt) mapOpen = true, sound.creak = 0.15f * loud(), openPage(JOURNALPAGE);
      return true;
    case S::H_PANEL:
    case S::H_FIGURE: {
      const char* what = CARVED[t.shape == S::H_FIGURE][t.a & 3];
      const bool knife = s.hand == S::KNIFE || s.hand == S::IRON_KNIFE;
      if (t.how >= 0.99f) return false;
      if (t.how > 0) words = knife ? "Hold LMB to carve   " + pct(t.how / 0.99f) : "Half carved. Take the knife in your hand";
      else {
        words = (knife ? std::string("Hold LMB to carve ") : std::string("To be carved with a knife: ")) + what + "     E  another pattern";
        if (doIt) t.a = (t.a + 1) & 3, sound.creak = 0.08f * loud();
      }
      return true;
    }
  }
  if (!S::stores(t.shape) || t.shape == S::B_CHEST) return false;
  words = t.shape == S::H_SHELF ? "E  put things on the shelf, or take them" : "E  open the " + name;
  if (doIt) s.openChest = thingKey(t), storeName = name, openPage(Settings::POWERPAGE);
  return true;
}

// the knife at a panel or a figure that stands before you. True: the button is taken
bool Game::carveHome(float dt, bool down) {
  using S = Survival;
  S& s = *surv;
  int piece, thing;
  if (s.hand != S::KNIFE && s.hand != S::IRON_KNIFE || s.inCave || !lookedAt(piece, thing, 2.6f) || thing < 0) return false;
  S::Thing& t = s.things[thing];
  if (t.shape != S::H_PANEL && t.shape != S::H_FIGURE || t.how >= 0.99f) return false;
  if (!down) return true;
  const float was = t.how;
  t.how = std::min(0.99f, t.how + dt / (s.hand == S::IRON_KNIFE ? 9.f : 14.f));
  if (s.swing <= 0) s.swing = 1, s.struck = true;  // the hand goes along; it strikes nothing
  if (std::floor(was * 34) != std::floor(t.how * 34)) {
    // shavings fall where the knife is: from the left to the right of a panel, from the head of a figure down
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    const bool flat = t.shape == S::H_PANEL;
    const Vec3 at = flat ? fromAxes(c, turn, 0.84f * (t.how - 0.5f), any(-0.2f, 0.2f), 0.07f) : fromAxes(c, turn, 0, 0.32f * (1 - t.how) + 0.02f, 0.08f);
    const Vec3 out = fromAxes({}, turn, 0, 0, 1);
    sound.creak = 0.30f * loud();
    sound.chop = 0.10f * loud();
    for (int i = 0; i < 3; i++) {
      S::Chip o;
      o.seed = float(rand() % 997);
      o.p = at;
      o.v = add({ any(-0.5f, 0.5f), any(0.2f, 1.1f), any(-0.5f, 0.5f) }, out, any(0.3f, 0.9f));
      o.spin = any(6, 25);
      s.chips.push_back(o);
    }
  }
  if (t.how >= 0.99f) {
    tell((std::string("Finished: ") + CARVED[t.shape == S::H_FIGURE][t.a & 3] + ".").c_str(), 3);
    sound.thud = 0.2f * loud();
    saveSurvival();
  }
  return true;
}

// ---- sitting

void Game::getUp() {
  if (seat < 0) return;
  Survival& s = *surv;
  const int was = seat;
  seat = -1;
  if (was >= (int)s.things.size()) return;
  Vec3 c;
  float turn;
  thingAt(s.things[was], c, turn);
  // to the side that is free, the front first
  for (int k : { 0, 1, 3, 2 }) {
    const Vec3 p = fromAxes(c, turn + k * 1.5707963f, 0, 0.9f, 0.75f);
    if (k != 2 && inSolid(solids, p)) continue;
    eye = { p.x, c.y + 1.6f, p.z };
    break;
  }
  vel = {};
}

// before the feet are asked: a step or a jump gets you up
void Game::sitKeys() {
  if (seat < 0) return;
  Survival& s = *surv;
  bool up = seat >= (int)s.things.size() || s.building >= 0 || s.inCave || fly || in.hit[VK_SPACE];
  if (!up) {
    const int k = s.things[seat].shape;
    up = k != Survival::H_CHAIR && k != Survival::H_BENCH && k != Survival::B_STOOL;
  }
  for (char k : { 'W', 'A', 'S', 'D' }) up = up || in.key[(int)k];
  if (!up) return;
  in.hit[VK_SPACE] = false;
  getUp();
}

// after them: you stay on the seat, whatever the ground says
void Game::sitDown(float dt) {
  if (seat < 0 || seat >= (int)surv->things.size()) return;
  Vec3 c;
  float turn;
  thingAt(surv->things[seat], c, turn);
  const Vec3 to = fromAxes(c, turn, 0, 1.18f, 0.04f);
  const float k = 1 - std::exp(-7 * dt);
  eye = add(eye, add(to, eye, -1), k);
  vel = {};
  airborne = false;
  jump = 0;
  standingOn = -1e9f;
}

// ---- once a frame

void Game::homeTick(float dt) {
  using S = Survival;
  S& s = *surv;
  sitKeys();
  s.rested = std::max(0.f, s.rested - dt);
  const S::Thing* warm = nullptr;
  for (S::Thing& t : s.things) {
    if (t.shape < S::H_CHAIR) continue;
    if (t.shape == S::H_HEARTH && t.t > 0) {
      t.t = std::max(0.f, t.t - dt);
      Vec3 c;
      float turn;
      thingAt(t, c, turn);
      const float l = leng(add(c, eye, -1));
      if (l < 5.5f) warm = &t;
      // smoke out of the chimney, or out of the mouth of a hearth that has none
      if (l < 45 && any(0, 1) < dt * 5) {
        const int n = flues(*this, t);
        sparks(n ? fromAxes(c, turn, 0, HEARTH_TOP + FLUE * n + 0.05f, FLUE_BACK) : fromAxes(c, turn, 0, 0.75f, 0.32f), 1, true);
        if (!s.sparks.empty()) s.sparks.back().life *= 1.8f;
      }
      if (l < 6 && any(0, 1) < dt * 0.8f) sparks(fromAxes(c, turn, 0, 0.28f, 0.10f), 2, false);
    } else if (t.shape == S::H_COOKPOT && t.a && hearthOf(t)) {
      if ((t.t += dt) >= STEW_TIME) t.t = 0, t.b = t.how > 0 ? 5 : 4, t.a = 0;
    } else if (t.shape == S::H_DRYLINE && t.a == 2 && t.t < DRY_TIME) t.t = std::min(DRY_TIME, t.t + dt);
    else if (t.shape == S::H_SHUTTERS && t.eased >= 0) t.eased += std::clamp(t.how - t.eased, -1.6f * dt, 1.6f * dt);
  }
  homeWarm = warm != nullptr;
  // an evening by your own fire: a roof, a hearth that burns, a bed, and some of what makes a house yours. Each kind counts once
  if (seat < 0 || !warm || shelterHere() < 0.5f) {
    s.restT = 0;
    return;
  }
  if (s.restT < 0) return;
  const float was = s.restT;
  s.restT += dt;
  if (was >= REST_TIME || s.restT < REST_TIME) return;
  const int kinds = homeKinds();
  const bool bed = nearThing(S::B_BED, 9) || nearThing(S::H_PLANKBED, 9);
  if (!bed || kinds < 5) {
    tell(bed ? "Good to sit here. A few more things would make it a home." : "Good to sit here. A bed near the fire would make it a home.", 5);
    return;
  }
  s.rested = std::min(1500.f, 420.f + 60 * kinds);
  tell("Rested by your own fire. Hunger, thirst and cold come slower now.", 6);
}

// how many different furnishings are round you
int Game::homeKinds() const {
  std::set<int> kinds;
  for (const Survival::Thing& t : surv->things) {
    if (planOf(t.shape) < 0 || PIECES[planOf(t.shape)].tab < 4) continue;
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    if (std::hypot(c.x - eye.x, c.z - eye.z) < 9 && std::fabs(c.y - eye.y) < 4) kinds.insert(t.shape);
  }
  return (int)kinds.size();
}

// how many windows near you let the night in: neither glass nor shut shutters
int Game::openWindows() const {
  using S = Survival;
  const S& s = *surv;
  int n = 0;
  for (const S::Piece& p : s.pieces) {
    if (!isWindow(p.shape)) continue;
    Vec3 c, q;
    float a, b;
    pieceAt(s.houses[p.house], p, c, a);
    if (std::hypot(c.x - eye.x, c.z - eye.z) > 6 || std::fabs(c.y + 1.4f - eye.y) > 2) continue;
    bool shut = false;
    for (const S::Thing& t : s.things) {
      if (t.shape != S::H_GLASS && (t.shape != S::H_SHUTTERS || t.how > 0)) continue;
      thingAt(t, q, b);
      shut = shut || leng(add(q, { c.x, c.y + 1.4f, c.z }, -1)) < 0.5f;
    }
    n += !shut;
  }
  return n;
}

// ---- the map on the table: what the Survey marked round here. Where you look is up

void Game::mapPage() {
  using S = Survival;
  S& s = *surv;
  ui.words("The Hollow Survey's map. You are in the middle, and up is where you look. Every page of the journal you find shows more of it.");
  ui.cy += 8;
  const float side = std::min(ui.cw - 10.f, 460.f), x0 = ui.cx + (ui.cw - side) / 2, y0 = (float)ui.cy, mid = side / 2;
  const float reach = std::min(500.f, 180.f + 26.f * s.pages);
  ui.round(x0, y0, side, side, { 0.55f, 0.47f, 0.33f }, 1);
  const UI::Col ink{ 0.16f, 0.10f, 0.06f }, blue{ 0.13f, 0.28f, 0.40f };
  const planet::D3 here = under();
  const Vec3 f = fwd();
  const float l = std::max(std::hypot(f.x, f.z), 1e-3f), fx = f.x / l, fz = f.z / l;
  // the water, from the height of the land, in dots
  static constexpr int N = 46;
  if (mapFor != here.x + here.y * 3 + yaw) {
    mapFor = here.x + here.y * 3 + yaw;
    mapWet.assign(N * N, 0);
    for (int j = 0; j < N; j++)
      for (int i = 0; i < N; i++) {
        const float a = ((i + 0.5f) / N * 2 - 1) * reach, b = (1 - (j + 0.5f) / N * 2) * reach;  // to the right, ahead
        const double h = planet::height(W.chart.dir(eye.x + a * -fz + b * fx, eye.z + a * fx + b * fz));
        mapWet[j * N + i] = h < 0.02 ? 1 : h > 25 ? 3 : h > 10 ? 2 : 0;
      }
  }
  const float dot = (side - 16) / N;
  for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++)
      if (const int k = mapWet[j * N + i])
        ui.rect(x0 + 8 + i * dot, y0 + 8 + j * dot, dot + 0.5f, dot + 0.5f, k == 1 ? blue : ink, k == 1 ? 0.62f : k == 2 ? 0.10f : 0.22f);
  for (int k = 1; k < 4; k++) ui.rect(x0 + 8, y0 + side * k / 4, side - 16, 1, ink, 0.16f), ui.rect(x0 + side * k / 4, y0 + 8, 1, side - 16, ink, 0.16f);

  struct Mark {
    int what;
    float far_, a, b;
  };

  std::vector<Mark> marks;
  S::squares(here, S::LARGE, reach, [&](int face, int i, int j) {
    const S::Site& q = s.siteAt(face, i, j);
    if (q.what == S::NOTHING) return;
    double x, z;
    W.chart.at(q.n, x, z);
    const float dx = float(x) - eye.x, dz = float(z) - eye.z, a = dx * -fz + dz * fx, b = dx * fx + dz * fz;
    if (std::max(std::fabs(a), std::fabs(b)) < reach * 0.94f) marks.push_back({ q.what, std::hypot(dx, dz), a, b });
  });
  std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.far_ < b.far_; });
  static constexpr const char* WHAT[4] = { "", "ruin", "camp", "cave" };
  for (const Mark& m : marks) {
    const float x = x0 + mid + m.a / reach * (mid - 8), y = y0 + mid - m.b / reach * (mid - 8);
    if (m.what == S::CAVE) {
      ui.round(x - 7, y - 7, 14, 14, ink, 1);
      ui.round(x - 4, y - 3, 8, 9, { 0.85f, 0.62f, 0.25f }, 1);
    } else if (m.what == S::CAMP) {
      for (int k = 0; k < 6; k++) ui.rect(x - k - 1, y - 6 + 2 * k, 2 * k + 2.f, 2, { 0.50f, 0.13f, 0.07f }, 1);
    } else ui.rect(x - 6, y - 5, 12, 10, ink, 0.95f), ui.rect(x - 3, y - 2, 6, 7, { 0.55f, 0.47f, 0.33f }, 1);
    char t[40];
    snprintf(t, sizeof t, "%s %d m", WHAT[m.what], int(m.far_ + 5) / 10 * 10);
    const float w = (float)ui.textW(t);
    ui.text(x + 10 + w > x0 + side - 6 ? x - 12 - w : x + 10, y - 8, t, ink);
  }
  for (int k = 0; k < 7; k++) ui.rect(x0 + mid - k * 0.6f - 1, y0 + mid - 8 + 2 * k, 2 + 1.2f * k, 2, { 0.75f, 0.10f, 0.05f }, 1);  // you
  ui.cy += (int)side + 12;
  ui.words("Black with a light in it: a cave. Red: an old camp. A square: a ruin. Blue: water.");
}
