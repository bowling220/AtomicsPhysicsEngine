// The animals of the land: where they live, what they do, and how they are hunted. Part of struct Game (game.h). Their shapes
// are in shaders/beast.glsl. The seeded planet says who lives where; they are made when you come near and dropped when you are
// far, so nothing of them is saved.

struct BeastArrow {
  Vec3 at, dir;  // in the animal's own frame, as it stands
  int item;
};

struct BeastAnimal {
  int kind = Survival::A_DEER, does = 1;  // does: see Herds; 1 stands
  uint64_t home = 0;
  Vec3 p, goal, from;  // from: what it runs from
  float yaw = 0, speed = 0, hp = 1, seed = 0, pitch = 0;
  float t = 0, phase = 0, down = 0, look = 0, lookTo = 0;  // down: how far the head is lowered
  float alarm = 0, swerve = 0, swerveIn = 0, bleed = 0, dripIn = 0, sinceDead = 0, strikeIn = 0;
  int took = 0;  // of meat, hide and bone
  bool wounded = false;
  int prey = -1;  // the fox: seed of the hare it is after
  std::vector<BeastArrow> stuck;
};

struct Herds {
  enum Does { GRAZE, STAND, WALK, FLEE, CHARGE, DYING, DEAD };

  using Arrow = BeastArrow;

  using Animal = BeastAnimal;

  struct Drop {
    Vec3 p;
    float age, seed;
  };

  struct Home {
    int kind = 0, many = 0;  // 0: nobody lives here
    bool stag = false;
    planet::D3 n;
  };

  struct Gone {
    int n;
    double when;
  };

  std::vector<Animal> all;
  std::vector<Drop> blood;
  std::unordered_map<uint64_t, Home> homes;
  std::unordered_map<uint64_t, Gone> killed;  // by home: they come back after a while
  const Survival* of = nullptr;
  planet::Chart on;
  float lookIn = 0, noise = 0;  // noise: how much longer felling is heard
  size_t fallen = 0;
  bool still = false;  // the test holds them where it put them
  int seen_[4] = {};   // for the test: flights, charges, hits, falls

  static constexpr int HOMES = 48, MOST = 14;
};

#define SURVIVAL_BEASTS  // the animals are here: hitBeast is theirs

namespace beasts {

// what each kind is: how fast, how hard to kill, how large, and the measures of shaders/beast.glsl that the game needs
struct Kind {
  float walk, run, hp, high, walkStride, runStride;  // high: the height the strides go with
  float radius;                                     // of the room it needs
  int meat, hide, bone;
  float chestZ, chestY, rumpZ, rumpY, thick, wide;  // the trunk: a capsule, and half its width
  float neckZ, neckY, upZ, upY, feedZ, feedY, runZ, runY, head, nose;
  float scale;
};

static const Kind& kind(int k) {
  static const Kind K[5] = {
    { 0.8f, 8.6f, 100, 1.25f, 0.53f, 2.1f, 0.30f, 4, 2, 2, 0.23f, 0.70f, -0.34f, 0.75f, 0.19f, 0.155f, 0.355f, 0.77f, 0.515f,
      1.155f, 0.69f, 0.30f, 0.75f, 1.005f, 0.10f, 0.24f, 1.00f },
    { 0.8f, 8.2f, 150, 1.25f, 0.53f, 2.1f, 0.36f, 5, 3, 3, 0.23f, 0.70f, -0.34f, 0.75f, 0.19f, 0.155f, 0.355f, 0.77f, 0.515f,
      1.155f, 0.69f, 0.30f, 0.75f, 1.005f, 0.10f, 0.24f, 1.21f },
    { 1.1f, 9.0f, 14, 0.29f, 0.53f, 4.5f, 0.14f, 1, 1, 0, 0.05f, 0.165f, -0.10f, 0.17f, 0.085f, 0.075f, 0.085f, 0.16f, 0.135f,
      0.29f, 0.215f, 0.10f, 0.205f, 0.215f, 0.055f, 0.12f, 1.00f },
    { 0.7f, 6.8f, 180, 0.56f, 0.53f, 2.6f, 0.30f, 5, 2, 2, 0.17f, 0.50f, -0.28f, 0.47f, 0.22f, 0.185f, 0.33f, 0.505f, 0.52f,
      0.56f, 0.545f, 0.30f, 0.58f, 0.47f, 0.13f, 0.33f, 1.00f },
    { 1.0f, 7.2f, 40, 0.455f, 0.53f, 3.2f, 0.16f, 1, 1, 1, 0.095f, 0.29f, -0.15f, 0.30f, 0.09f, 0.07f, 0.165f, 0.335f, 0.262f,
      0.455f, 0.33f, 0.15f, 0.345f, 0.355f, 0.06f, 0.17f, 1.00f },
  };
  return K[std::clamp(k - Survival::A_DEER, 0, 4)];
}

// the frame an animal stands in: x to its left side, y up, z ahead, tilted with the slope
static void frame(const BeastAnimal& a, Vec3& X, Vec3& Y, Vec3& Z) {
  const float s = std::sin(a.yaw), c = std::cos(a.yaw), sp = std::sin(a.pitch), cp = std::cos(a.pitch);
  Z = { s * cp, sp, c * cp };
  Y = { -s * sp, cp, -c * sp };
  X = { c, 0, -s };
}

static Vec3 toLocal(const BeastAnimal& a, Vec3 w) {
  Vec3 X, Y, Z;
  frame(a, X, Y, Z);
  const float k = 1 / kind(a.kind).scale;
  const Vec3 d{ w.x - a.p.x, w.y - a.p.y, w.z - a.p.z };
  return { k * (d.x * X.x + d.y * X.y + d.z * X.z), k * (d.x * Y.x + d.y * Y.y + d.z * Y.z),
           k * (d.x * Z.x + d.y * Z.y + d.z * Z.z) };
}

static Vec3 toWorld(const BeastAnimal& a, Vec3 l) {
  Vec3 X, Y, Z;
  frame(a, X, Y, Z);
  const float k = kind(a.kind).scale;
  return { a.p.x + k * (l.x * X.x + l.y * Y.x + l.z * Z.x), a.p.y + k * (l.x * X.y + l.y * Y.y + l.z * Z.y),
           a.p.z + k * (l.x * X.z + l.y * Y.z + l.z * Z.z) };
}

// lying on its right side (beast.glsl): where a place of the standing animal is now
static Vec3 lain(const BeastAnimal& a, Vec3 s) {
  const Kind& k = kind(a.kind);
  return { k.chestY - s.y, s.x + 0.96f * k.wide, s.z };
}

// where the two segments come nearest: how far apart, and how far along the first
static float apart(Vec3 a, Vec3 b, Vec3 c, Vec3 d, float& along) {
  const Vec3 u = Game::add(b, a, -1), v = Game::add(d, c, -1), w = Game::add(a, c, -1);
  auto dot = [](Vec3 p, Vec3 q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
  const float uu = std::max(dot(u, u), 1e-9f), vv = std::max(dot(v, v), 1e-9f), uv = dot(u, v), uw = dot(u, w), vw = dot(v, w),
              det = uu * vv - uv * uv;
  float s = det > 1e-9f ? std::clamp((uv * vw - vv * uw) / det, 0.f, 1.f) : 0;
  const float t = std::clamp((uv * s + vw) / vv, 0.f, 1.f);
  s = std::clamp((uv * t - uw) / uu, 0.f, 1.f);
  along = s;
  const Vec3 e = Game::add(Game::add(w, u, s), v, -t);
  return std::sqrt(dot(e, e));
}

// does the way from a to b meet this animal? s: how far along; zone: what a hit there is worth
static bool meets(const BeastAnimal& h, Vec3 a, Vec3 b, float slack, float& s, float& zone) {
  const Kind& k = kind(h.kind);
  const Vec3 p = toLocal(h, a), q = toLocal(h, b);
  const Vec3 head = h.speed > 2.5f ? Vec3{ 0, k.runY, k.runZ }
                                   : Vec3{ 0, k.upY + (k.feedY - k.upY) * h.down, k.upZ + (k.feedZ - k.upZ) * h.down };
  const float droop = h.down > 0.5f ? k.nose : 0;
  const Vec3 nose{ 0, head.y - droop, head.z + k.nose - 0.3f * droop };
  float best = 2, at;
  zone = 0;
  auto part = [&](Vec3 c, Vec3 d, float r, float worth) {
    if (apart(p, q, c, d, at) < r + slack && at < best) {
      best = at;
      zone = worth;
    }
  };
  part(head, nose, k.head, 2.2f);
  part({ 0, k.neckY, k.neckZ }, head, k.head * 0.95f, 1.6f);
  part({ 0, k.chestY, k.chestZ }, { 0, k.chestY, k.chestZ * 0.3f }, k.thick, 1.6f);
  part({ 0, k.chestY, k.chestZ * 0.3f }, { 0, k.rumpY, k.rumpZ }, k.thick * 0.95f, 1.0f);
  s = best;
  return best <= 1;
}

}  // namespace beasts

// ---- the ground they can stand on

// is there a trunk within r of the place? out: the way out of it
bool Game::beastTree(float x, float z, float r, float* out) const {
  const auto& wood = W.wood;
  if (wood.t.empty()) return false;
  const planet::D3 n = W.chart.dir(x, z);
  const double a[3] = { std::fabs(n.x), std::fabs(n.y), std::fabs(n.z) }, v[3] = { n.x, n.y, n.z };
  const int ax = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2, face = ax * 2 + (v[ax] < 0);
  auto cell = [&](double q) { return (int)std::floor((std::atan(q) / (planet::PI / 4) * 0.5 + 0.5) * planet::Wood::M); };
  const int ci = cell(v[(ax + 1) % 3] / a[ax]), cj = cell(v[(ax + 2) % 3] / a[ax]);
  for (int j = cj - 1; j <= cj + 1; j++)
    for (int i = ci - 1; i <= ci + 1; i++) {
      const auto& t = wood.t[(i & (wood.SIDE - 1)) + wood.SIDE * (j & (wood.SIDE - 1))];
      if (t.face != face || t.i != i || t.j != j || t.kind < 24 || t.kind >= 36) continue;
      double tx, tz;
      W.chart.at(t.n, tx, tz);
      const float dx = x - (float)tx, dz = z - (float)tz, d = std::hypot(dx, dz), room = r + 0.10f + 0.12f * t.size;
      if (d >= room) continue;
      if (out) {
        out[0] = dx / std::max(d, 0.01f) * (room - d);
        out[1] = dz / std::max(d, 0.01f) * (room - d);
      }
      return true;
    }
  return false;
}

// can an animal of this kind stand there? Dry ground (a boar wades), not steep rock, no trunk, no wall
// squeeze: past a trunk or over a bank that it would rather go round
bool Game::beastGround(int kind_, float x, float z, bool squeeze) const {
  const double h = planet::height(W.chart.dir(x, z));
  if (h < (kind_ == Survival::A_BOAR ? -0.18 : 0.06)) return false;
  const float g = groundAt(x, z), e = 0.6f;
  if (!squeeze && (std::fabs(groundAt(x + e, z) - g) > 0.55f || std::fabs(groundAt(x, z + e) - g) > 0.55f)) return false;
  const float r = beasts::kind(kind_).radius;
  if (beastTree(x, z, squeeze ? 0.4f * r : r, nullptr)) return false;
  for (const Solid& o : solids) {
    if (o.high + o.rise < g + 0.25f || o.low > g + 1.4f) continue;  // stairs climb
    const float dx = x - o.c.x, dz = z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs;
    if (std::fabs(u) < o.hx + r && std::fabs(v) < o.hz + r) return false;
  }
  return true;
}

// ---- who lives where

static Herds::Home beastHome(int face, int i, int j) {
  using S = Survival;
  Herds::Home o;
  const uint64_t id = S::name(face, i, j, 7);
  for (int k = 0; k < 6; k++) {
    const planet::D3 n = S::onFace(face, i + 0.1 + 0.8 * S::rnd(id, 10 + k), j + 0.1 + 0.8 * S::rnd(id, 30 + k), Herds::HOMES);
    const double y = planet::height(n, true);
    if (y < 0.5 || y > 60 || planet::grade(n) > 0.32) continue;
    const double wet = planet::swamp(n, 99), wood = planet::Wood::density(n, y), q = S::rnd(id, 1), m = S::rnd(id, 2);
    int what = 0;
    if (wet > 0.25) what = q < 0.65 ? S::A_BOAR : 0;
    else if (wood > 0.2) what = q < 0.45 ? S::A_DEER : q < 0.68 ? S::A_BOAR : q < 0.80 ? S::A_FOX : q < 0.86 ? S::A_HARE : 0;
    else what = q < 0.40 ? S::A_DEER : q < 0.72 ? S::A_HARE : q < 0.82 ? S::A_FOX : 0;
    if (!what) break;
    o.kind = what;
    o.n = n;
    o.many = what == S::A_DEER ? 3 + int(3.99 * m) : what == S::A_HARE ? 1 + int(2.99 * m) : what == S::A_BOAR ? 1 + int(2.5 * m) : 1;
    o.stag = what == S::A_DEER && S::rnd(id, 3) < 0.45;
    break;
  }
  return o;
}

BeastAnimal& Game::beastPut(int kind_, Vec3 p, float yaw_) {
  BeastAnimal a;
  a.kind = kind_;
  a.p = p;
  a.p.y = groundAt(p.x, p.z);
  a.goal = a.p;
  a.yaw = yaw_;
  a.hp = beasts::kind(kind_).hp;
  a.seed = any(0, 999);
  a.t = any(0.5f, 6);
  a.does = any(0, 1) < 0.6f && kind_ != Survival::A_FOX ? Herds::GRAZE : Herds::STAND;
  a.down = a.does == Herds::GRAZE ? 1.f : 0.f;
  herds->all.push_back(a);
  return herds->all.back();
}

// make those whose homes are near, drop those that are far
void Game::beastsAbout() {
  Herds& H = *herds;
  Survival& s = *surv;
  std::erase_if(H.all, [&](const BeastAnimal& a) { return std::hypot(a.p.x - eye.x, a.p.z - eye.z) > 175; });
  if (eye.y + W.datum > 220) return;
  int worked = 0;
  Survival::squares(under(), Herds::HOMES, 110, [&](int f, int i, int j) {
    const uint64_t id = Survival::name(f, i, j, 7);
    auto it = H.homes.find(id);
    if (it == H.homes.end()) {
      if (worked++ >= 2) return;  // a few new squares at a time
      it = H.homes.emplace(id, beastHome(f, i, j)).first;
    }
    const Herds::Home& h = it->second;
    if (!h.kind) return;
    for (const auto& a : H.all)
      if (a.home == id) return;
    const Vec3 c = localOf(h.n, 0);
    const float far_ = std::hypot(c.x - eye.x, c.z - eye.z);
    // not before your eyes: only well away from you, or where you have this moment arrived
    if (far_ > 125 || far_ < (H.lookIn < -5 ? 22.f : 55.f)) return;
    int many = h.many;
    if (auto k = H.killed.find(id); k != H.killed.end()) {
      if (s.lived - k->second.when > 900) H.killed.erase(k);
      else many -= k->second.n;
    }
    for (int k = 0; k < many && (int)H.all.size() < Herds::MOST; k++)
      for (int tries = 0; tries < 6; tries++) {
        const float x = c.x + any(-9, 9), z = c.z + any(-9, 9);
        const int what = k == 0 && h.stag ? Survival::A_STAG : h.kind;
        if (!beastGround(what, x, z)) continue;
        beastPut(what, { x, 0, z }, any(-3.14f, 3.14f)).home = id;
        break;
      }
  });
}

// ---- what they do

void Game::beastCall(int what, Vec3 at, float how) {
  const Vec3 d = add(at, eye, -1);
  const float far_ = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  const float e = how / (1 + far_ * far_ / 400) * loud();
  if (e < 0.01f || e < sound.call) return;
  sound.callPan = 0.5f + 0.4f * (d.x * std::cos(yaw) - d.z * std::sin(yaw)) * -1 / std::max(far_, 1.f);
  sound.callKind = what;
  sound.call = e;
}

// something has frightened it (or enraged it)
void Game::beastAlarm(BeastAnimal& a, Vec3 from) {
  using S = Survival;
  if (a.does >= Herds::DYING) return;
  a.from = from;
  if (a.does == Herds::FLEE || a.does == Herds::CHARGE) return;
  a.does = Herds::FLEE;
  a.t = 0;
  a.alarm = 1.5f;
  a.swerveIn = 0;
  herds->seen_[0]++;
  if (a.kind == S::A_DEER || a.kind == S::A_STAG) beastCall(0, a.p, a.kind == S::A_STAG ? 0.8f : 0.55f);
  if (a.kind == S::A_BOAR) beastCall(2, a.p, 0.7f);
  // the herd goes with it
  if (a.kind == S::A_DEER || a.kind == S::A_STAG)
    for (auto& b : herds->all)
      if (&b != &a && b.home == a.home && b.does < Herds::FLEE && std::hypot(b.p.x - a.p.x, b.p.z - a.p.z) < 30) {
        b.does = Herds::FLEE;
        b.t = -any(0.05f, 0.5f);  // a moment later
        b.from = from;
        b.alarm = 1.5f;
        b.swerveIn = 0;
      }
}

void Game::beastDie(BeastAnimal& a) {
  if (a.does >= Herds::DYING) return;
  a.does = Herds::DYING;
  a.t = 0;
  a.speed = 0;
  a.hp = 0;
  herds->seen_[3]++;
  auto& k = herds->killed[a.home];
  k.n++;
  k.when = surv->lived;
}

void Game::beastHurt(BeastAnimal& a, float damage) {
  herds->seen_[2]++;
  a.hp -= damage;
  a.wounded = true;
  a.bleed = 60;
  a.dripIn = 0;
  if (a.hp <= 0) {
    beastDie(a);
    return;
  }
  if (a.kind == Survival::A_BOAR && std::hypot(a.p.x - eye.x, a.p.z - eye.z) < 28) {  // it comes for you
    a.does = Herds::CHARGE;
    a.t = 0;
    herds->seen_[1]++;
    beastCall(3, a.p, 1);
  } else {
    a.does = Herds::STAND;
    beastAlarm(a, eye);
  }
}

// which way to go: as near to the wish as the ground allows
float Game::beastSteer(const BeastAnimal& a, float wish, bool& any_) const {
  const float ahead = beasts::kind(a.kind).radius + 0.5f + 0.35f * a.speed;
  const float side = std::fmod(a.seed, 2.f) < 1 ? 1.f : -1.f;
  static constexpr float TRY[] = { 0, 0.45f, -0.45f, 0.9f, -0.9f, 1.5f, -1.5f, 2.2f, -2.2f, 3.14f };
  any_ = true;
  for (float o : TRY) {
    const float y = wish + o * side, s = std::sin(y), c = std::cos(y);
    if (beastGround(a.kind, a.p.x + s * ahead, a.p.z + c * ahead) &&
        beastGround(a.kind, a.p.x + s * ahead * 0.5f, a.p.z + c * ahead * 0.5f))
      return y;
  }
  any_ = false;
  return a.yaw + 1;
}

void Game::beastMoves(BeastAnimal& a, float dt) {
  using S = Survival;
  using H = Herds;
  const beasts::Kind& k = beasts::kind(a.kind);
  const bool deer = a.kind == S::A_DEER || a.kind == S::A_STAG, boar = a.kind == S::A_BOAR, hare = a.kind == S::A_HARE;
  const float dx = a.p.x - eye.x, dz = a.p.z - eye.z, far_ = std::hypot(dx, dz), toYou = std::atan2(-dx, -dz);
  a.t += dt;
  a.strikeIn -= dt;

  if (a.does == H::DEAD || a.does == H::DYING) {
    a.sinceDead += dt;
    a.down = 0;
    if (a.does == H::DYING && a.t > 0.75f) {
      a.does = H::DEAD;
      sound.thud = std::min(0.5f, 3 / std::max(far_, 3.f)) * loud();
    }
    return;
  }
  // it loses blood, and a bad wound ends it
  if (a.bleed > 0) {
    a.bleed -= dt;
    a.dripIn -= dt;
    const float bad = 1 - a.hp / k.hp;
    if (a.dripIn < 0) {
      a.dripIn = (a.speed > 0.1f ? 0.42f : 2.5f) / (0.3f + bad);
      beastDrop(a);
    } else if (a.speed > 1) a.dripIn = std::min(a.dripIn, 0.4f);
    if (bad > 0.6f && (a.hp -= dt * 1.2f) <= 0) {
      beastDie(a);
      return;
    }
  }

  // ---- what it hears and sees of you
  const float moves = std::hypot(vel.x, vel.z);
  const bool runs = in.key[VK_SHIFT] && moves > 3, low = crouching();
  float hears = runs ? 34.f : moves > 0.4f ? (low ? 7.f : 17.f) : (low ? 4.f : 9.f);
  if (herds->noise > 0) hears = 55;  // wood being felled
  const bool ahead = std::cos(toYou - a.yaw) > -0.35f;
  float sees = ahead ? (low ? 13.f : 28.f) * (moves > 0.4f ? 1.f : 0.7f) : 0;
  float range = std::max(hears, sees);
  if (boar) range *= 0.55f;
  if (hare) range *= 0.6f;
  if (a.kind == S::A_FOX) range *= 0.85f;
  if (fly && !testing) range = 0;
  if (a.does < H::FLEE) {
    if (far_ < range) a.alarm += dt * (0.35f + 1.6f * (1 - far_ / range));
    else a.alarm = std::max(0.f, a.alarm - dt * 0.2f);
    if (boar) {
      if (far_ < 3.2f && a.alarm > 0.6f) {  // too near: it will not give way
        a.does = H::CHARGE;
        a.t = 0;
        herds->seen_[1]++;
        beastCall(3, a.p, 1);
      } else if (a.alarm > 1.6f) beastAlarm(a, eye);
    } else if (a.alarm > 1.1f || far_ < range * 0.3f) beastAlarm(a, eye);
    if (a.does < H::FLEE && a.alarm > 0.35f) {  // head up, eyes on you
      if (a.does != H::STAND) {
        a.does = H::STAND;
        a.t = 0;
        if (boar) beastCall(2, a.p, 0.5f);
      }
    }
  }

  float want = 0, wish = a.yaw, turn = 2.2f, headTo = 0;
  if (a.does == H::GRAZE || a.does == H::STAND || a.does == H::WALK) {
    if (a.alarm > 0.35f) {
      a.lookTo = std::clamp(std::remainder(toYou - a.yaw, 6.2831853f), -0.95f, 0.95f);
      // it turns itself round to have you before it
      if (std::fabs(std::remainder(toYou - a.yaw, 6.2831853f)) > 1.3f && a.t > 0.8f) {
        wish = toYou;
        a.yaw += std::clamp(std::remainder(wish - a.yaw, 6.2831853f), -1.2f * dt, 1.2f * dt);
      }
      a.t = std::min(a.t, 2.f);
    } else if (a.does == H::WALK) {
      want = k.walk;
      const float gx = a.goal.x - a.p.x, gz = a.goal.z - a.p.z;
      wish = std::atan2(gx, gz);
      a.lookTo = 0;
      if (std::hypot(gx, gz) < 0.6f || a.t > 14) {
        a.does = a.kind == S::A_FOX && any(0, 1) < 0.5f ? H::STAND : any(0, 1) < 0.75f ? H::GRAZE : H::STAND;
        a.t = 0;
      }
    } else {
      if (a.does == H::GRAZE) headTo = 1, a.lookTo = 0;
      else if (any(0, 1) < dt * 0.5f) a.lookTo = any(-0.9f, 0.9f);  // looking round
      const float span = a.does == H::GRAZE ? 5 + std::fmod(a.seed, 9.f) : 2 + std::fmod(a.seed, 3.f);
      if (a.t > span) {
        const float q = any(0, 1);
        a.t = 0;
        a.seed = std::fmod(a.seed + 17.3f, 999.f);
        a.does = q < 0.45f ? H::WALK : q < 0.75f && a.does != H::GRAZE ? H::GRAZE : H::STAND;
        if (a.does == H::WALK) {
          // near the others of its herd
          Vec3 c = a.p;
          int n = 1;
          for (const auto& b : herds->all)
            if (&b != &a && b.home == a.home && b.does < H::DYING) c = add(c, b.p, 1), n++;
          const float spread = a.kind == S::A_FOX ? 22.f : hare ? 6.f : 7.f;
          a.goal = { c.x / n + any(-spread, spread), a.p.y, c.z / n + any(-spread, spread) };
          if (!beastGround(a.kind, a.goal.x, a.goal.z)) a.does = H::STAND;
        }
        // the fox goes for a hare
        if (a.kind == S::A_FOX && any(0, 1) < 0.35f)
          for (const auto& b : herds->all)
            if (b.kind == S::A_HARE && b.does < H::DYING && std::hypot(b.p.x - a.p.x, b.p.z - a.p.z) < 35) {
              a.prey = int(b.seed * 100);
              a.does = H::CHARGE;
              break;
            }
      }
    }
  }
  if (a.does == H::FLEE) {
    a.down = 0;
    if (far_ < 12) a.from = eye;  // away from where you are now, not from where you were when it took fright
    if (a.t < 0) want = 0;  // not yet
    else {
      if ((a.swerveIn -= dt) < 0) {
        a.swerveIn = hare ? any(0.3f, 0.8f) : any(0.7f, 1.8f);
        a.swerve = hare ? any(-1.3f, 1.3f) : any(-0.6f, 0.6f);
      }
      float ax = a.p.x - a.from.x, az = a.p.z - a.from.z;
      const float l = std::max(std::hypot(ax, az), 0.1f);
      ax /= l;
      az /= l;
      if (deer)  // together, but not into one another
        for (const auto& b : herds->all) {
          if (&b == &a || b.home != a.home || b.does >= H::DYING) continue;
          const float bx = b.p.x - a.p.x, bz = b.p.z - a.p.z, d = std::hypot(bx, bz);
          if (d > 5 && d < 40) ax += 0.12f * bx / d, az += 0.12f * bz / d;
          else if (d < 2.2f) ax -= 0.8f * bx / std::max(d, 0.1f), az -= 0.8f * bz / std::max(d, 0.1f);
        }
      wish = std::atan2(ax, az) + a.swerve;
      want = k.run * (a.kind == S::A_STAG ? 0.95f : 1.f);
      turn = hare ? 9.f : 5.f;
      a.lookTo = 0;
      // cornered, a boar turns on you
      if (boar && far_ < 4 && a.t > 1) {
        a.does = H::CHARGE;
        a.t = 0;
        herds->seen_[1]++;
        beastCall(3, a.p, 1);
      }
      if (a.t > (hare ? 3.5f : 6.f) && far_ > (hare ? 28.f : 48.f)) {
        a.does = H::STAND;  // it stops and looks back
        a.t = 0;
        a.alarm = 0.7f;
      }
    }
  } else if (a.does == H::CHARGE && a.kind == S::A_FOX) {
    BeastAnimal* prey = nullptr;
    for (auto& b : herds->all)
      if (b.kind == S::A_HARE && b.does < H::DYING && int(b.seed * 100) == a.prey) prey = &b;
    if (!prey || a.t > 14) a.does = H::STAND, a.t = 0;
    else {
      const float px = prey->p.x - a.p.x, pz = prey->p.z - a.p.z, d = std::hypot(px, pz);
      wish = std::atan2(px, pz);
      want = d > 7 && prey->does != H::FLEE ? 0.7f : k.run;  // creeping, then the rush
      turn = 5;
      if (d < 7) beastAlarm(*prey, a.p);
      if (d < 0.5f) {
        if (any(0, 1) < 0.5f) beastDie(*prey);
        a.does = H::STAND;
        a.t = 0;
      }
    }
  } else if (a.does == H::CHARGE) {
    a.down = 0;
    want = k.run * (a.t < 0.45f ? 0.05f : 1.f);  // it gathers itself first: time to step aside
    // it cannot turn sharply at speed
    turn = a.t < 0.45f ? 5.f : 0.9f;
    const bool past = a.t > 0.6f && std::cos(toYou - a.yaw) < 0;
    wish = past && far_ < 7 ? a.yaw : toYou;
    if (far_ < 0.95f && std::fabs(eye.y - 1.6f - a.p.y) < 1.4f && a.strikeIn <= 0) {
      a.strikeIn = 2.5f;
      hurt(0.25f, "A boar ran you down");
      jerk(0.3f);
      sound.thud = loud();
      a.t = 0.5f;
    }
    if (a.t > 7 || far_ > 30) {
      a.does = H::STAND;
      a.alarm = 1;
      beastAlarm(a, eye);
    }
  }
  // wounded it grows slow
  if (a.wounded) want *= 0.3f + 0.7f * std::clamp(a.hp / k.hp, 0.f, 1.f);
  // the head comes up before it walks, and goes down when it stops
  a.down = std::clamp(a.down + (headTo > 0.5f ? dt * 0.9f : -dt * (a.alarm > 0.3f ? 2.8f : 1.4f)), 0.f, 1.f);
  if (a.down > 0.15f && a.does < H::FLEE) want = 0;
  a.look += std::clamp(a.lookTo - a.look, -2.0f * dt, 2.0f * dt);
  a.speed += std::clamp(want - a.speed, -14 * dt, (boar ? 6.f : 12.f) * dt);

  if (a.speed > 0.03f && !herds->still) {
    bool open;
    const float way = beastSteer(a, wish, open);
    a.yaw = std::remainder(a.yaw + std::clamp(std::remainder(way - a.yaw, 6.2831853f), -turn * dt, turn * dt), 6.2831853f);
    const float x = a.p.x + std::sin(a.yaw) * a.speed * dt, z = a.p.z + std::cos(a.yaw) * a.speed * dt;
    if (beastGround(a.kind, x, z)) a.p.x = x, a.p.z = z;
    else {
      a.yaw += std::clamp(std::remainder(way - a.yaw, 6.2831853f), -6 * dt, 6 * dt);
      // round what is in the way, or past it, but never on the spot
      bool went = false;
      const float step = 0.6f * a.speed * dt;
      for (int squeeze = 0; squeeze < 2 && !went; squeeze++)
        for (float o : { 0.f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f }) {
          const float y = way + o, nx = a.p.x + std::sin(y) * step, nz = a.p.z + std::cos(y) * step;
          if (!beastGround(a.kind, nx, nz, squeeze)) continue;
          a.p.x = nx, a.p.z = nz;
          went = true;
          break;
        }
      a.speed *= std::max(0.f, 1 - (went ? 2 : 6) * dt);
      if (boar && a.does == H::FLEE && !open && far_ < 9) a.does = H::CHARGE, a.t = 0, beastCall(3, a.p, 1);
    }
  }
  // never inside a trunk: a tree may also come to be known under its feet
  float out[2];
  if (beastTree(a.p.x, a.p.z, k.radius * 0.8f, out)) a.p.x += out[0], a.p.z += out[1];

  // ---- the step
  const bool gallop = a.speed > k.walk * 2.2f;
  const float cycle = k.high * k.scale * (gallop ? k.runStride : k.walkStride), was = a.phase;
  a.phase += a.speed * dt / cycle;
  if (gallop && std::floor(was * 2) != std::floor(a.phase * 2) && far_ < 35 && !hare) {
    const float e = (boar ? 0.6f : a.kind == S::A_FOX ? 0.15f : 0.8f) / (1 + far_ * far_ / 80) * loud();
    if (e > sound.hoof) sound.hoof = e;
  }
  a.phase = std::fmod(a.phase, 1.f);
}

// a drop of blood where it is
void Game::beastDrop(const BeastAnimal& a) {
  auto& B = herds->blood;
  Herds::Drop d;
  d.p = { a.p.x + any(-0.15f, 0.15f), 0, a.p.z + any(-0.15f, 0.15f) };
  d.p.y = groundAt(d.p.x, d.p.z);
  d.age = 0;
  d.seed = any(0, 999);
  B.push_back(d);
  if (B.size() > 80) B.erase(B.begin());
}

// once a frame, from survive()
void Game::beastsOn(float dt) {
  Survival& s = *surv;
  if (!herds || herds->of != surv) {
    herds = std::make_shared<Herds>();
    herds->of = surv;
    herds->on = W.chart;
    herds->lookIn = -10;  // just arrived: they may be quite near
    herds->fallen = falling.size();
  }
  Herds& H = *herds;
  if (H.on.id != W.chart.id) {  // the ground has another map now
    auto over = [&](Vec3& p) {
      double x, z;
      W.chart.at(H.on.dir(p.x, p.z), x, z);
      p.x = (float)x;
      p.z = (float)z;
    };
    for (auto& a : H.all) over(a.p), over(a.goal), over(a.from);
    for (auto& d : H.blood) over(d.p);
    H.on = W.chart;
    for (auto& a : H.all) a.p.y = groundAt(a.p.x, a.p.z);
    for (auto& d : H.blood) d.p.y = groundAt(d.p.x, d.p.z);
  }
  H.noise = std::max(0.f, H.noise - dt);
  if (falling.size() > H.fallen || s.hand == Survival::AXE && s.swing > 0) H.noise = 1.5f;
  H.fallen = falling.size();
  for (auto& d : H.blood) d.age += dt;
  std::erase_if(H.blood, [](const Herds::Drop& d) { return d.age > 300; });
  if ((H.lookIn -= dt) < 0) {
    const bool first = H.lookIn < -5;
    beastsAbout();
    H.lookIn = first && H.lookIn > -9 ? 0.4f : first ? H.lookIn + 0.4f : 0.4f;  // a little while the first ones may be near
  }
  const float step_ = std::min(dt, 0.05f);
  for (size_t i = 0; i < H.all.size(); i++) {
    BeastAnimal& a = H.all[i];
    beastMoves(a, step_);
    // on the ground, leaning with it
    const beasts::Kind& k = beasts::kind(a.kind);
    const float g = groundAt(a.p.x, a.p.z), l = k.chestZ * k.scale * 1.4f, sn = std::sin(a.yaw), cs = std::cos(a.yaw);
    const float lean = std::atan2(groundAt(a.p.x + sn * l, a.p.z + cs * l) - groundAt(a.p.x - sn * l, a.p.z - cs * l), 2 * l);
    a.p.y = g;
    a.pitch += (std::clamp(lean, -0.6f, 0.6f) - a.pitch) * std::min(1.f, 6 * dt);
  }
  std::erase_if(H.all, [](const BeastAnimal& a) { return a.does == Herds::DEAD && (a.sinceDead > 420 || a.took >= 99); });
}

// ---- hunting

// an arrow or a spear on its way from one place to the next: does it stick in an animal?
bool Game::beastShot(Survival::Shot& o, Vec3 from, Vec3 tip) {
  if (!herds || o.cave) return false;
  BeastAnimal* hit = nullptr;
  float best = 2, zone = 0;
  for (auto& a : herds->all) {
    float s, z;
    if (std::hypot(a.p.x - from.x, a.p.z - from.z) > 6 + std::hypot(tip.x - from.x, tip.z - from.z)) continue;
    if (a.does < Herds::DYING && beasts::meets(a, from, tip, 0.015f, s, z) && s < best) best = s, zone = z, hit = &a;
  }
  if (!hit) return false;
  const Vec3 at = mix(from, tip, best), way = unit(o.v);
  Vec3 wall;
  int what;
  if (blocked(from, at, wall, what)) return false;
  const float fast = std::sqrt(o.v.x * o.v.x + o.v.y * o.v.y + o.v.z * o.v.z);
  // an arrow by its speed (the crossbow throws the faster ones), a spear by what it does in the hand
  const float damage = o.item == Survival::ARROW ? fast * 0.7f : Survival::tool(o.item).damage * 1.3f;
  // it stays in the body: the middle of its length so that the point is inside
  const float length = o.item == Survival::ARROW ? 0.22f : 0.62f;
  const Vec3 middle = add(at, way, -length);
  Herds::Arrow q;
  q.at = beasts::toLocal(*hit, middle);
  q.dir = add(beasts::toLocal(*hit, add(middle, way, beasts::kind(hit->kind).scale)), q.at, -1);
  q.item = o.item;
  hit->stuck.push_back(q);
  o.stuck = true;
  o.age = 1e9f;
  sound.thud = 0.5f * loud();
  tell("Hit!", 1.5f);
  beastHurt(*hit, damage * zone);
  return true;
}

// a blow from close by
bool Game::hitBeast(Vec3 from, Vec3 dir, float reach, float damage) {
  if (!herds || surv->inCave) return false;
  const Vec3 to = add(from, dir, reach);
  BeastAnimal* hit = nullptr;
  float best = 2, zone = 0;
  for (auto& a : herds->all) {
    float s, z;
    if (a.does < Herds::DYING && std::hypot(a.p.x - from.x, a.p.z - from.z) < reach + 2 &&
        beasts::meets(a, from, to, 0.12f, s, z) && s < best)
      best = s, zone = z, hit = &a;
  }
  Vec3 wall;
  int what;
  if (!hit || blocked(from, mix(from, to, best), wall, what)) return false;
  sound.thud = 0.6f * loud();
  jerk(0.06f);
  tell("Hit!", 1.2f);
  beastHurt(*hit, damage * zone);
  return true;
}

// E at a fallen animal: meat, hide and bone, one after another
bool Game::beastReach(bool doIt, std::string& words) {
  using S = Survival;
  if (!herds) return false;
  S& s = *surv;
  const Vec3 d = fwd();
  for (auto& a : herds->all) {
    if (a.does != Herds::DEAD) continue;
    const beasts::Kind& k = beasts::kind(a.kind);
    const Vec3 mid = beasts::toWorld(a, beasts::lain(a, { 0, k.chestY, 0 }));
    const Vec3 to = add(mid, eye, -1);
    if (std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z) > 3.0f || toLine(mid, eye, add(eye, d, 3.2f)) > 0.75f) continue;
    const int has[3] = { k.meat, k.hide, k.bone };
    int step = a.took;
    while (step < 3 && !has[step]) step++;
    if (step >= 3) continue;
    if (!s.have[S::KNIFE] && !s.have[S::IRON_KNIFE]) {
      words = "A knife would dress it";
      return true;
    }
    static const char* const NAME[5] = { "deer", "stag", "hare", "boar", "fox" };
    static const char* const PART[3] = { "meat", "hide", "bones" };
    words = std::string("E  take the ") + PART[step] + " of the " + NAME[a.kind - S::A_DEER];
    if (doIt) {
      static constexpr int ITEM[3] = { S::MEAT, S::HIDE, S::BONE };
      gain(ITEM[step], has[step]);
      for (const auto& q : a.stuck) gain(q.item, 1);
      a.stuck.clear();
      a.took = step + 1;
      while (a.took < 3 && !has[a.took]) a.took++;
      if (a.took >= 3) a.took = 99;
      sound.creak = 0.25f * loud();
    }
    return true;
  }
  return false;
}

// ---- what is drawn of them

// put(where, turn, kind, size, seed, pose)
template <class F>
void Game::beastStage(F put_) {
  if (!herds || surv->inCave) return;
  const Vec3 f = fwd();
  auto seen = [&](Vec3 p, float r) {
    const Vec3 d = add(p, eye, -1);
    return d.x * f.x + d.y * f.y + d.z * f.z > -r;
  };
  for (const BeastAnimal& a : herds->all) {
    if (!seen(a.p, 2)) continue;
    const beasts::Kind& k = beasts::kind(a.kind);
    Vec3 X, Y, Z, p = a.p;
    beasts::frame(a, X, Y, Z);
    float pose;
    if (a.does == Herds::DEAD) pose = 5;
    else if (a.does == Herds::DYING) {
      // the legs give way and it rolls onto its side: what beast.glsl draws as lying is this, turned the whole way
      const float t = std::min(1.f, a.t / 0.75f), fall = t * t, c = std::cos(fall * 1.5708f), s = std::sin(fall * 1.5708f);
      p = add(add(a.p, X, fall * k.chestY * k.scale), Y, fall * 0.96f * k.wide * k.scale);
      const Vec3 up = add(add({}, Y, c), X, -s);
      X = add(add({}, X, c), Y, s);
      Y = up;
      pose = -1.5f;
    } else if (a.speed > k.walk * 2.2f) pose = 2 + std::min(a.phase, 0.999f);
    else if (a.speed > 0.04f) pose = std::min(a.phase, 0.999f);
    else if (a.down >= 0.999f) pose = 4 + std::fmod(a.t * 0.45f + a.seed, 0.999f);
    else if (a.down > 0.001f) pose = 3 + std::min(a.down, 0.999f);
    else pose = -1 - std::clamp(a.look / 1.9f + 0.5f, 0.f, 0.999f);
    put_(p, Quat::of(X, Y, Z), a.kind, 1.f, a.seed, pose);
    for (const Herds::Arrow& q : a.stuck) {
      Vec3 at = q.at, dir = q.dir;
      if (a.does == Herds::DEAD) {
        if (at.x < 0) at.x = -at.x, dir.x = -dir.x;  // on the side you see
        at = beasts::lain(a, at);
        dir = { -dir.y, dir.x, dir.z };
      }
      const Vec3 w = beasts::toWorld(a, at), y = unit(add(beasts::toWorld(a, add(at, dir, 1)), w, -1));
      const Vec3 side = unit(cross(y, std::fabs(y.y) < 0.9f ? Vec3{ 0, 1, 0 } : Vec3{ 1, 0, 0 }));
      put_(w, Quat::of(side, y, cross(side, y)), q.item == Survival::ARROW ? Survival::S_ARROW : Survival::S_SPEAR, 1.f, a.seed,
           0.f);
    }
  }
  for (const Herds::Drop& d : herds->blood)
    if (std::hypot(d.p.x - eye.x, d.p.z - eye.z) < 30 && seen(d.p, 0.2f)) {
      const float e = 0.15f, g = d.p.y;
      const Vec3 up = unit({ (g - groundAt(d.p.x + e, d.p.z)) / e, 1, (g - groundAt(d.p.x, d.p.z + e)) / e });
      put_(d.p, upright(up, { 0, 0, 1 }), Survival::A_HIDE, 1.f, d.seed, -1.f - std::min(d.age / 90.f, 0.999f));
    }
}
