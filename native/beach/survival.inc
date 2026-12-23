// The survival game: a small planet of its own (planet.h, wild), where everything has to be made by hand. Part of struct Game
// (game.h). The world is the one of the sandbox with other numbers, so ground, water, plants and fire are shared; what is new is
// kept in struct Survival (survival.h).

// from one game to the other. The world you leave is saved
void Game::mode(bool survival) {
  if (survival == planet::wild) return;
  const bool had = beach.world && beach.vk;
  if (had && beach.live()) closeWindow();
  W.save();
  saveSurvival();
  const planet::D3 sun0 = W.sun0;
  W = planet::World();
  W.sun0 = sun0;
  if (survival) planet::survive();
  else planet::thrive();
  for (Lost& l : lost) l = {};
  if (!testing) W.load(docs + (survival ? L"\\..\\saves\\survival_1.bin" : L"\\..\\saves\\planet_5_5f3759df.bin"));
  if (!survival && surv) {
    delete surv;
    surv = nullptr;
  }
  if (survival) {
    surv = new Survival;
    if (!testing) surv->load(survivalFile());
    planet::cleared = [](planet::D3 n) { return clearedBy && clearedBy->cleared(n); };
    clearedBy = surv;
  } else clearedBy = nullptr;
  // the numbers of another body, even if its name is the same
  planet::body = -1;
  goTo(0);
  beach.cave_ = surv ? &surv->cave_ : nullptr;
  if (survival && beach.vk) beach.makeSurvival();
  if (survival) startSurvival();
  else startPlanet();
  beach.world = &W;
}

// Where it begins: dry level ground in the woods, a river close by
void Game::startSurvival() {
  using planet::D3;
  roll = 0;
  airborne = false;
  sunAngle = 0.62f;
  D3 best{ 1, 0, 0 }, look{ 0, 0, 1 };
  double score = -1e9;
  for (int i = 0; i < 9000; i++) {
    const double y = 1.4 * ((i + 0.5) / 9000 - 0.5), r = std::sqrt(1 - y * y), a = i * 2.399963;
    const D3 n{ r * std::cos(a), y, r * std::sin(a) };
    if (planet::riverGate(n) < 0.9) continue;
    D3 g;
    const double v = planet::noise(21, n, &g), l = std::sqrt(planet::dot(g, g)),
                 away = std::fabs(v) * planet::R / std::max(l, 1.0);
    if (away < 9 || away > 40) continue;
    const double h = planet::height(n, true);
    if (h < 1.6 || h > 7) continue;
    const double s = 8 * planet::Wood::density(n, h) - 6 * planet::grade(n) - 0.05 * std::fabs(away - 14) -
                     3 * planet::clime(n).cold;
    if (s <= score) continue;
    score = s;
    best = n;
    const D3 to = g * (v > 0 ? -1.0 : 1.0);
    look = planet::unit(to - n * planet::dot(to, n));
  }
  home[1] = best;
  home[0] = look;
  home[2] = planet::cross(look, best);
  if (surv && planet::dot(surv->at, surv->at) > 0.5) {  // where you left
    placeOn(surv->at, look, 1.7);
    yaw = surv->atYaw;
    pitch = -0.04f;
    return;
  }
  placeOn(best, planet::unit(look + home[2] * 0.8), 1.7);
  pitch = -0.04f;
}

std::wstring Game::survivalFile() const { return testing ? L"" : docs + L"\\..\\saves\\survival_1.txt"; }

void Game::saveSurvival() {
  if (!surv || !planet::wild) return;
  surv->at = under();
  surv->atYaw = yaw;
  if (surv->inCave) surv->digs[surv->caveIs] = surv->cave_.edits();
  surv->save(survivalFile());
}

// ---- where things are

// a place on the ground as the camera counts, and how a thing that stands there is turned
static Quat upright(Vec3 up, Vec3 ahead) {
  const Vec3 y = Game::unit(up), x = Game::unit(Game::cross(y, ahead)), z = Game::cross(x, y);
  return Quat::of(x, y, z);
}

Vec3 Game::localOf(planet::D3 n, float y) const {
  double x, z;
  W.chart.at(n, x, z);
  return { (float)x, float(y - W.datum), (float)z };
}

// a thing the formulas put somewhere: lean and turn are along the axes north and east of its place
void Game::poseOf(const Survival::Find& f, Vec3& p, Quat& q) const {
  using planet::D3;
  p = localOf(f.n, f.y);
  const D3 h = std::fabs(f.n.x) < 0.75 ? D3{ 1, 0, 0 } : D3{ 0, 0, 1 }, x = planet::unit(h - f.n * planet::dot(h, f.n)),
           z = planet::cross(x, f.n), a = x * std::sin(f.turn) + z * std::cos(f.turn);
  const bool flat = f.shape == Survival::S_WALL || f.shape == Survival::S_MOUTH || f.shape == Survival::S_REEDS ||
                    f.shape == Survival::S_FERN;
  const D3 u = flat ? f.n : planet::unit(f.n - x * f.lean[0] - z * f.lean[1]);
  D3 cx, cz;
  W.chart.axes(f.n, cx, cz);
  auto to = [&](D3 v) { return Vec3{ (float)planet::dot(v, cx), (float)planet::dot(v, f.n), (float)planet::dot(v, cz) }; };
  q = upright(to(u), to(a));
}

// the first ground, tree, wall or rock on the way from a to b
bool Game::blocked(Vec3 a, Vec3 b, Vec3& at, int& what) {
  const Survival& s = *surv;
  if (s.inCave) {
    const cave::V c = s.cave_.corner, from{ a.x - c.x, a.y - c.y, a.z - c.z }, d{ b.x - a.x, b.y - a.y, b.z - a.z };
    float t;
    cave::V n;
    if (!s.cave_.ray(from, d, cave::length(d), t, n)) return false;
    const float l = std::max(cave::length(d), 1e-6f);
    at = add(a, add(b, a, -1), t / l);
    what = 1;
    return true;
  }
  const int steps = std::max(1, (int)std::ceil(std::hypot(b.x - a.x, b.y - a.y, b.z - a.z) / 0.25f));
  for (int i = 1; i <= steps; i++) {
    const Vec3 p = mix(a, b, float(i) / steps);
    if (p.y < groundAt(p.x, p.z)) {
      at = p;
      what = planet::height(W.chart.dir(p.x, p.z)) < 0 ? 3 : 1;
      return true;
    }
    for (const Solid& o : solids)
      if (p.y > o.low && p.y < o.high) {
        const float dx = p.x - o.c.x, dz = p.z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs;
        if (std::fabs(u) < o.hx && std::fabs(v) < o.hz) {
          at = p;
          what = 2;
          return true;
        }
      }
    for (const Vec3& t : trunks)
      if (std::hypot(p.x - t.x, p.z - t.z) < t.y) {
        at = p;
        what = 2;
        return true;
      }
  }
  return false;
}

// how high what you may stand on is, under a foot at this height: floors, crates
float Game::standing(float x, float z, float foot) const {
  float best = -1e9f;
  for (const Solid& o : solids) {
    const float dx = x - o.c.x, dz = z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs;
    if (std::fabs(u) < o.hx + 0.1f && std::fabs(v) < o.hz + 0.1f && o.high < foot + 0.55f) best = std::max(best, o.high);
  }
  return best;
}

// out of walls
void Game::bump() {
  const float foot = eye.y - 1.6f;
  for (const Solid& o : solids) {
    if (o.high < foot + 0.5f || o.low > foot + 1.7f) continue;
    const float dx = eye.x - o.c.x, dz = eye.z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs, r = 0.28f,
                a = o.hx + r - std::fabs(u), b = o.hz + r - std::fabs(v);
    if (a <= 0 || b <= 0) continue;
    const float pu = a < b ? std::copysign(a, u) : 0, pv = a < b ? 0 : std::copysign(b, v);
    eye.x += pu * o.cs + pv * o.sn;
    eye.z += pv * o.cs - pu * o.sn;
  }
}

// ---- buildings

void Game::pieceAt(const Survival::House& h, const Survival::Piece& p, Vec3& at, float& turn) const {
  using S = Survival;
  const Vec3 o = localOf(h.n, h.y);
  planet::D3 cx, cz;
  // a house keeps its direction over the ground, whichever chart you are on
  const planet::D3 a = std::fabs(h.n.x) < 0.75 ? planet::D3{ 1, 0, 0 } : planet::D3{ 0, 0, 1 },
                   x = planet::unit(a - h.n * planet::dot(a, h.n));
  W.chart.axes(h.n, cx, cz);
  turn = h.turn + (float)std::atan2(planet::dot(x, cx), planet::dot(x, cz));
  float u = p.i * S::WIDE, v = p.j * S::WIDE, y = p.k * S::HIGH;
  const float s = std::sin(turn), c = std::cos(turn);
  if (p.group() == 1) {
    if (p.side == 0) v += S::WIDE / 2;
    else u += S::WIDE / 2;
    y += S::SILL;
  }
  if (p.group() == 2) y += S::HIGH;
  at = { o.x + u * c + v * s, o.y + y, o.z + v * c - u * s };
  if (p.group() == 1 && p.side == 1) turn += 1.5707963f;
}

// where the piece you want to build would go; fits: it may be built there
Survival::Piece Game::snapped(int shape, Survival::House& house, bool& fresh, bool& fits, const char*& why) {
  using S = Survival;
  S& s = *surv;
  S::Piece p;
  p.shape = shape;
  fits = fresh = false;
  why = "Look at level ground, or at your house";
  const Vec3 d = fwd();
  Vec3 to = add(eye, d, 3.4f);
  for (float t = 1; t < 7; t += 0.2f) {
    const Vec3 q = add(eye, d, t);
    Vec3 at;
    int what;
    if (q.y < std::max(groundAt(q.x, q.z), standing(q.x, q.z, q.y + 0.2f)) || blocked(q, add(q, d, 0.2f), at, what)) {
      to = q;
      break;
    }
  }
  int best = -1;
  float near_ = 7;
  for (const S::Piece& q : s.pieces) {
    Vec3 at;
    float turn;
    pieceAt(s.houses[q.house], q, at, turn);
    const float l = std::hypot(at.x - to.x, at.z - to.z);
    if (l < near_) {
      near_ = l;
      best = q.house;
    }
  }
  if (best < 0) {
    if (shape != S::S_FLOOR) {
      why = "Begin with a floor";
      return p;
    }
    fresh = true;
    house.n = W.chart.dir(to.x, to.z);
    house.turn = yaw + s.ghostTurn * 0.2618f;
    const planet::D3 a = std::fabs(house.n.x) < 0.75 ? planet::D3{ 1, 0, 0 } : planet::D3{ 0, 0, 1 },
                     x = planet::unit(a - house.n * planet::dot(a, house.n));
    planet::D3 cx, cz;
    W.chart.axes(house.n, cx, cz);
    house.turn -= (float)std::atan2(planet::dot(x, cx), planet::dot(x, cz));
    float lo = 1e9f, hi = -1e9f;
    for (int k = 0; k < 9; k++) {
      const float y = float(planet::height(W.chart.dir(to.x + (k % 3 - 1) * 1.5f, to.z + (k / 3 - 1) * 1.5f)));
      lo = std::min(lo, y);
      hi = std::max(hi, y);
    }
    house.y = hi - 0.03f;
    p.house = (int)s.houses.size();
    fits = hi - lo < 1.0f && lo > -0.6f && std::hypot(to.x - eye.x, to.z - eye.z) < 6;
    if (hi - lo >= 1.0f) why = "Too steep for a floor";
    return p;
  }
  house = s.houses[best];
  p.house = best;
  Vec3 o;
  float turn;
  pieceAt(house, S::Piece{ best, S::S_FLOOR, 0, 0, 0, 0 }, o, turn);
  const float sn = std::sin(turn), cs = std::cos(turn), dx = to.x - o.x, dz = to.z - o.z, u = dx * cs - dz * sn,
              v = dx * sn + dz * cs;
  p.i = (int)std::floor(u / S::WIDE + 0.5f);
  p.j = (int)std::floor(v / S::WIDE + 0.5f);
  const int level = std::max(0, (int)std::floor((eye.y - 1.0f - o.y) / S::HIGH));
  p.k = shape == S::S_FLOOR && pitch > 0.35f ? level + 1 : level;
  auto any_ = [&](auto f) {
    return std::any_of(s.pieces.begin(), s.pieces.end(), [&](const S::Piece& q) { return q.house == best && f(q); });
  };
  auto floorIn = [&](int i, int j, int k) {
    return any_([&](const S::Piece& q) { return q.group() == 0 && q.i == i && q.j == j && q.k == k; });
  };
  auto wallAt = [&](int i, int j, int side, int k) {
    return any_([&](const S::Piece& q) { return q.group() == 1 && q.i == i && q.j == j && q.side == side && q.k == k; });
  };
  auto walled = [&](int i, int j, int k) {
    return wallAt(i, j, 0, k) || wallAt(i, j, 1, k) || wallAt(i, j - 1, 0, k) || wallAt(i - 1, j, 1, k);
  };
  // may it stand there? why: what is missing
  auto may = [&](const S::Piece& q) {
    if (std::find(s.pieces.begin(), s.pieces.end(), q) != s.pieces.end()) {
      why = "There is one already";
      return false;
    }
    if (q.group() == 1) {
      why = "A wall stands on the edge of a floor";
      return floorIn(q.i, q.j, q.k) || (q.side ? floorIn(q.i + 1, q.j, q.k) : floorIn(q.i, q.j + 1, q.k)) ||
             q.k > 0 && wallAt(q.i, q.j, q.side, q.k - 1);
    }
    if (q.group() == 0) {
      why = q.k ? "The upper floor needs walls under it" : "The floor has to touch the house";
      return q.k == 0
                 ? floorIn(q.i + 1, q.j, 0) || floorIn(q.i - 1, q.j, 0) || floorIn(q.i, q.j + 1, 0) || floorIn(q.i, q.j - 1, 0)
                 : walled(q.i, q.j, q.k - 1);
    }
    why = "A roof needs a wall under it";
    return walled(q.i, q.j, q.k);
  };
  // it jumps to the nearest place where it may stand; with none in reach it shows where you look, and says why not
  const S::Piece aim = p;
  float nearest = 1e9f;
  const char* reason = nullptr;
  for (int i = aim.i - 2; i <= aim.i + 2; i++)
    for (int j = aim.j - 2; j <= aim.j + 2; j++)
      for (int side = 0; side < (aim.group() == 1 ? 2 : 1); side++) {
        S::Piece q = aim;
        q.i = i;
        q.j = j;
        q.side = side;
        const bool wall = q.group() == 1;
        // a wall is judged by the middle of its edge, the others by the middle of their square
        const float l =
            std::hypot(u - i * S::WIDE - (wall && side ? S::WIDE / 2 : 0), v - j * S::WIDE - (wall && !side ? S::WIDE / 2 : 0));
        const bool good = may(q);
        // a roof belongs over a floor, unless you point well past it
        const float off = q.group() == 2 && !floorIn(i, j, q.k) ? 2.f : 0.f;
        if (!good && l < 1.6f && !fits && !reason) reason = why, p = q;
        if (good && l < 3.6f && l + off < nearest) {
          nearest = l + off;
          p = q;
          fits = true;
        }
      }
  why = reason ? reason : "Too far from the house";
  return p;
}
