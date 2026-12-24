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
  seat = -1;
  mapOpen = beach.indoors = false;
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
  settleFalls();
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
      if (p.y > o.low && p.y < o.high + o.rise) {
        const float dx = p.x - o.c.x, dz = p.z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs;
        if (std::fabs(u) < o.hx && std::fabs(v) < o.hz && p.y < o.top(v)) {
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
