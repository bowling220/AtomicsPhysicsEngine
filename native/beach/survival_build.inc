// Building in the survival game: what there is to build and what it costs, where it fits, what holds it up and what comes
// down without it, what stops you, and the strip of the choices. Part of struct Game (game.h).
//
// Pieces of a house sit on its grid: cells of 3 m, storeys of 2.7 m, half storeys where foundations step along a slope. A
// piece's own axes: x along an edge, z out of it. Shelters, stations and furniture stand free, each at its own place.

struct BuildPlan {
  int shape, tab;
  const char* name;
  Survival::Need of[3];
  const char* what;
};

static float leng(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

static constexpr int BUILD_TABS = 9;
static constexpr const char* BUILD_TAB[BUILD_TABS] = { "Shelter", "Floors", "Walls",         "Roofs", "Inside",
                                                          "Furniture", "Stores", "Fire and light", "Decor" };

static constexpr BuildPlan HOUSE[] = {
  { Survival::S_FIRE, 0, "Campfire", { { Survival::STICK, 4 }, { Survival::STONE, 4 } }, "Roasts meat, gives light and warmth" },
  { Survival::B_LEANTO, 0, "Lean-to", { { Survival::STICK, 8 }, { Survival::FIBRE, 4 } }, "A roof of fern against the weather" },
  { Survival::B_DEBRIS, 0, "Debris hut", { { Survival::STICK, 10 }, { Survival::FIBRE, 8 } }, "Low and warm under its leaves" },
  { Survival::B_TARP, 0, "Tarp", { { Survival::STICK, 4 }, { Survival::FIBRE, 6 } }, "A cloth over a rope, quickly up" },
  { Survival::S_FLOOR, 1, "Log floor", { { Survival::LOG, 3 } }, "3 x 3 m. The first one sets the grid of the house" },
  { Survival::B_PLANKFLOOR, 1, "Plank floor", { { Survival::PLANK, 4 } }, "A tight floor of planks" },
  { Survival::B_FOUNDATION, 1, "Foundation", { { Survival::STONE, 8 }, { Survival::CLAY, 2 } }, "Stone, steps down a slope" },
  { Survival::B_STAIRS, 1, "Stairs", { { Survival::PLANK, 4 }, { Survival::STICK, 2 } }, "Up a storey. R turns them" },
  { Survival::B_POST, 1, "Post", { { Survival::LOG, 1 } }, "On a corner, carries what is above" },
  { Survival::B_FENCE, 1, "Fence", { { Survival::STICK, 4 }, { Survival::FIBRE, 1 } }, "End to end, or along a floor" },
  { Survival::B_WATTLE, 2, "Wattle wall", { { Survival::STICK, 6 }, { Survival::FIBRE, 2 } }, "Woven sticks, cheap" },
  { Survival::B_WATTLEDOOR, 2, "Wattle door", { { Survival::STICK, 6 }, { Survival::FIBRE, 3 } }, "E opens and shuts it" },
  { Survival::S_LOGWALL, 2, "Log wall", { { Survival::LOG, 4 }, { Survival::FIBRE, 1 } }, "Solid logs" },
  { Survival::S_DOOR, 2, "Log door", { { Survival::LOG, 3 }, { Survival::FIBRE, 1 } }, "E opens and shuts it" },
  { Survival::B_LOGWINDOW, 2, "Log window", { { Survival::LOG, 4 }, { Survival::FIBRE, 1 } }, "To see out of" },
  { Survival::B_PLANKWALL, 2, "Plank wall", { { Survival::PLANK, 6 } }, "Sawn and tight" },
  { Survival::B_PLANKWINDOW, 2, "Plank window", { { Survival::PLANK, 6 } }, "To see out of" },
  { Survival::B_PLANKDOOR, 2, "Plank door", { { Survival::PLANK, 6 }, { Survival::ROPE, 1 } }, "E opens and shuts it" },
  { Survival::B_HALFWALL, 2, "Half wall", { { Survival::PLANK, 3 } }, "A rail for an upper floor" },
  { Survival::B_STONEWALL, 2, "Stone wall", { { Survival::STONE, 10 }, { Survival::CLAY, 3 } }, "Nothing gets through" },
  { Survival::B_STONEWINDOW, 2, "Stone window", { { Survival::STONE, 9 }, { Survival::CLAY, 3 } }, "A narrow view" },
  { Survival::B_STONEDOOR, 2, "Stone door", { { Survival::STONE, 8 }, { Survival::CLAY, 3 }, { Survival::PLANK, 2 } },
    "E opens and shuts it" },
  { Survival::S_ROOF, 3, "Log roof", { { Survival::LOG, 2 }, { Survival::STICK, 4 }, { Survival::FIBRE, 2 } }, "R turns the ridge" },
  { Survival::B_THATCH, 3, "Thatch", { { Survival::STICK, 6 }, { Survival::FIBRE, 8 } }, "Reed roof. R turns the ridge" },
  { Survival::B_SHINGLES, 3, "Shingles", { { Survival::PLANK, 6 }, { Survival::NAILS, 2 } }, "R turns the ridge" },
  { Survival::B_GABLE, 3, "Gable", { { Survival::STICK, 4 }, { Survival::FIBRE, 2 } }, "Closes the end under a roof" },
  { Survival::B_WORKBENCH, 4, "Workbench", { { Survival::LOG, 3 }, { Survival::STICK, 4 } }, "For finer work" },
  { Survival::B_FURNACE, 4, "Furnace", { { Survival::STONE, 12 }, { Survival::CLAY, 6 } }, "Smelts ore" },
  { Survival::B_ANVIL, 4, "Anvil", { { Survival::IRON_BAR, 4 }, { Survival::LOG, 1 } }, "Iron is hammered on it" },
  { Survival::B_CHEST, 4, "Chest", { { Survival::PLANK, 6 } }, "For your things" },
  { Survival::B_BED, 4, "Bed", { { Survival::STICK, 6 }, { Survival::FIBRE, 10 } }, "Rest comes quicker beside it" },
  { Survival::B_RACK, 4, "Drying rack", { { Survival::STICK, 6 }, { Survival::FIBRE, 3 } }, "Hides dry on it" },
  { Survival::B_WALLTORCH, 4, "Wall torch", { { Survival::STICK, 2 }, { Survival::FIBRE, 2 } }, "Look at a wall" },
  { Survival::B_TABLE, 4, "Table", { { Survival::PLANK, 4 } }, "A place to sit down to" },
  { Survival::B_STOOL, 4, "Stool", { { Survival::PLANK, 2 } }, "To sit on" }
};

static constexpr int PIECE_KINDS = (int)std::size(HOUSE) + Survival::HOME_KINDS;

// the pieces of the house and the furnishings (Survival::HOMES), one list
static constexpr std::array<BuildPlan, PIECE_KINDS> PIECES = [] {
  std::array<BuildPlan, PIECE_KINDS> all{};
  int n = 0;
  for (const BuildPlan& p : HOUSE) all[n++] = p;
  for (const Survival::Home_& h : Survival::HOMES) all[n++] = { h.shape, h.tab, h.name, { h.of[0], h.of[1], h.of[2] }, h.what };
  return all;
}();

static int planOf(int shape) {
  for (int i = 0; i < PIECE_KINDS; i++)
    if (PIECES[i].shape == shape) return i;
  return -1;
}

static bool standsFree(int shape) {
  return shape >= Survival::B_LEANTO && shape <= Survival::B_TARP || shape >= Survival::B_WORKBENCH && shape != Survival::H_CURTAIN ||
         shape == Survival::S_DRUM || shape == Survival::S_CRATE;
}

// the box of a piece in its own axes: the middle above its origin and half the sizes
struct BuildBox {
  float mid, hx, hy, hz;
};

static BuildBox boxOf(int shape) {
  using S = Survival;
  if (shape >= S::H_CHAIR || shape == S::S_DRUM || shape == S::S_CRATE)
    if (const S::Home_* h = S::homeOf(shape)) return { h->mid, h->hx, h->hy, h->hz };
  switch (shape) {
    case S::S_FLOOR:
    case S::B_PLANKFLOOR: return { 0.1f, 1.5f, 0.13f, 1.5f };
    case S::B_FOUNDATION: return { -0.4f, 1.5f, 0.62f, 1.5f };
    case S::S_ROOF:
    case S::B_THATCH:
    case S::B_SHINGLES: return { 0.55f, 1.5f, 0.6f, 1.5f };
    case S::B_GABLE: return { 0.57f, 1.5f, 0.57f, 0.12f };
    case S::B_STAIRS: return { 1.35f, 0.7f, 1.35f, 1.5f };
    case S::B_POST: return { 1.25f, 0.16f, 1.25f, 0.16f };
    case S::B_FENCE: return { 0.5f, 1.5f, 0.5f, 0.12f };
    case S::B_HALFWALL: return { 0.55f, 1.5f, 0.55f, 0.16f };
    case S::B_LEANTO: return { 0.75f, 1.3f, 0.75f, 1.0f };
    case S::B_DEBRIS: return { 0.55f, 0.8f, 0.55f, 1.2f };
    case S::B_TARP: return { 0.7f, 1.14f, 0.7f, 1.55f };
    case S::B_WORKBENCH: return { 0.45f, 0.9f, 0.45f, 0.45f };
    case S::B_FURNACE: return { 0.7f, 0.55f, 0.7f, 0.55f };
    case S::B_ANVIL: return { 0.35f, 0.35f, 0.35f, 0.22f };
    case S::B_CHEST: return { 0.3f, 0.45f, 0.3f, 0.3f };
    case S::B_BED: return { 0.25f, 0.55f, 0.25f, 1.0f };
    case S::B_RACK: return { 0.8f, 0.8f, 0.8f, 0.2f };
    case S::B_WALLTORCH: return { 1.65f, 0.17f, 0.45f, 0.3f };
    case S::B_TABLE: return { 0.38f, 0.7f, 0.38f, 0.45f };
    case S::B_STOOL: return { 0.23f, 0.23f, 0.23f, 0.23f };
    default: return { 1.25f, 1.5f, 1.25f, 0.16f };  // a wall
  }
}

// a place in the axes of something that stands at o, turned by turn; and back
static void inAxes(Vec3 o, float turn, Vec3 p, float& u, float& v) {
  const float s = std::sin(turn), c = std::cos(turn), dx = p.x - o.x, dz = p.z - o.z;
  u = dx * c - dz * s;
  v = dx * s + dz * c;
}

static Vec3 fromAxes(Vec3 o, float turn, float u, float y, float v) {
  const float s = std::sin(turn), c = std::cos(turn);
  return { o.x + u * c + v * s, o.y + y, o.z + v * c - u * s };
}

// ---- where things are

// a house and a thing keep their direction over the ground, whichever chart you are on
float Game::turnAt(planet::D3 n, float turn) const {
  const planet::D3 a = std::fabs(n.x) < 0.75 ? planet::D3{ 1, 0, 0 } : planet::D3{ 0, 0, 1 },
                   x = planet::unit(a - n * planet::dot(a, n));
  planet::D3 cx, cz;
  W.chart.axes(n, cx, cz);
  return turn + (float)std::atan2(planet::dot(x, cx), planet::dot(x, cz));
}

void Game::pieceAt(const Survival::House& h, const Survival::Piece& p, Vec3& at, float& turn) const {
  using S = Survival;
  using P = S::Piece;
  const int g = p.group();
  turn = turnAt(h.n, h.turn);
  float u = p.i * S::WIDE, v = p.j * S::WIDE, y = p.k * S::HIGH + p.half * S::HIGH / 2;
  if (g == P::EDGES || g == P::GABLES) {
    if (p.side == 0) v += S::WIDE / 2;
    else u += S::WIDE / 2;
  }
  if (g == P::POSTS) u += S::WIDE / 2, v += S::WIDE / 2;
  if (g == P::EDGES || g == P::STAIRS || g == P::POSTS) y += S::SILL;
  if (g == P::ROOFS || g == P::GABLES) y += S::HIGH;
  at = fromAxes(localOf(h.n, h.y), turn, u, y, v);
  if ((g == P::EDGES || g == P::GABLES) && p.side == 1) turn += 1.5707963f;
  if (g == P::ROOFS || g == P::STAIRS) turn += p.side * 1.5707963f;
}

void Game::thingAt(const Survival::Thing& t, Vec3& at, float& turn) const {
  at = localOf(t.n, t.y);
  turn = turnAt(t.n, t.turn);
}

// the name of a station by where it stands on the planet, to a quarter metre: its contents are kept under it
static uint64_t thingKey(const Survival::Thing& t) {
  auto q = [](double m) { return uint64_t(std::clamp(std::llround(m * 4) + 32768, 0ll, 65535ll)); };
  return q(t.n.x * planet::R) << 48 | q(t.n.y * planet::R) << 32 | q(t.n.z * planet::R) << 16 | q(t.y);
}

void Game::spill(const Survival::Thing& t) {
  using S = Survival;
  S& s = *surv;
  const uint64_t key = thingKey(t);
  int got[S::ITEMS] = {};
  auto back = [&](int item, int n) {
    if (item >= 0 && item < S::ITEMS && n > 0) got[item] += n;
  };
  for (int item : t.hold) back(item, 1);
  if (t.shape == S::H_COOKPOT) back(S::MEAT, t.a);
  if (t.shape == S::H_DRYLINE) back(t.a == 1 ? S::HERBS : t.t >= DRY_TIME ? S::JERKY : S::MEAT, t.b);
  if (S::stores(t.shape) && s.chests.count(key)) {
    for (int i = 0; i < S::ITEMS; i++) back(i, s.chests[key][i]);
    s.chests.erase(key);
  } else if (t.shape == S::B_FURNACE) {
    if (const auto f = s.furnaces.find(key); f != s.furnaces.end()) {
      back(f->second.ore, f->second.ores);
      back(f->second.out, f->second.outs);
      back(S::CHARCOAL, f->second.fuel);
      s.furnaces.erase(f);
    }
    if (s.work.fire == key) s.work.fire = 0;  // the bar that was heating is back on the anvil
  } else if (t.shape == S::B_RACK) {
    if (const auto r = s.racks.find(key); r != s.racks.end()) {
      back(S::HIDE, r->second.hides);
      back(S::LEATHER, r->second.leather);
      s.racks.erase(r);
    }
  } else if (t.shape == S::B_ANVIL && s.work.shape >= 0 && s.work.anvil == key) {
    for (const S::Recipe& r : S::BOOK)
      if (r.where == S::ANVIL && r.makes == S::FORGE[s.work.shape].item)
        for (const S::Need& n : r.of) back(n.item, n.n);
    s.work = {};
  } else if (t.shape == S::B_BED || t.shape == S::H_PLANKBED) {
    const planet::D3 d = t.n - s.bed;
    if (planet::dot(d, d) * planet::R * planet::R < 16) s.bed = {};  // you wake by the river again
  }
  std::string words;
  for (int i = 0; i < S::ITEMS; i++)
    if (got[i]) {
      s.have[i] += got[i];
      words += (words.empty() ? "" : ", ") + std::to_string(got[i]) + " " + S::NAME[i];
    }
  if (!words.empty()) tell(("You save what was in it: " + words).c_str(), 4);
}

// ---- what holds what

// Every piece hangs on the ground through others. What a piece has left says how far it may still reach out: 2 on the
// ground, 1 held from below, one less with every step sideways, -1 nothing holds it
static int restOf(const Game& G, const Survival::Piece& q, const std::vector<int>& rest) {
  using S = Survival;
  using P = S::Piece;
  const S& s = *G.surv;
  Vec3 at;
  float turn;
  G.pieceAt(s.houses[q.house], q, at, turn);
  const int g = q.group();
  int best = -1;
  auto take = [&](int v) { best = std::max(best, v); };
  if (q.k == 0 && g == P::FLOORS) {
    // the ground reaches it somewhere under it
    const float reach = q.shape == S::B_FOUNDATION ? 1.05f : 0.35f;
    for (int i = 0; i < 9; i++) {
      const Vec3 p = fromAxes(at, turn, (i % 3 - 1) * 1.4f, 0, (i / 3 - 1) * 1.4f);
      if (G.groundAt(p.x, p.z) >= at.y - reach) return 2;
    }
  }
  if (q.k == 0 && (q.shape == S::B_FENCE || g == P::POSTS) && G.groundAt(at.x, at.z) >= at.y - 0.55f) return 2;
  for (size_t n = 0; n < s.pieces.size() && n < rest.size(); n++) {
    const P& o = s.pieces[n];
    const int r = rest[n], og = o.group();
    if (r < 0 || o.house != q.house) continue;
    const int di = o.i - q.i, dj = o.j - q.j, dk = o.k - q.k;
    const bool level = o.half == q.half;
    // does this wall or post carry the cell ci, cj?
    auto carries = [&](int ci, int cj) {
      if (P::weak(o.shape)) return false;
      if (og == P::POSTS) return (o.i == ci || o.i == ci - 1) && (o.j == cj || o.j == cj - 1);
      return og == P::EDGES &&
             (o.side == 0 ? o.i == ci && (o.j == cj || o.j == cj - 1) : o.j == cj && (o.i == ci || o.i == ci - 1));
    };
    if (g == P::FLOORS) {
      if (og == P::FLOORS && dk == 0 && std::abs(di) + std::abs(dj) == 1 && (level || q.k == 0 && std::abs(o.half - q.half) < 2))
        take(r - 1);
      if (dk == -1 && level && carries(q.i, q.j)) take(1);
    } else if (g == P::EDGES) {
      const bool beside = q.side == 0 ? di == 0 && (dj == 0 || dj == 1) : dj == 0 && (di == 0 || di == 1);
      if (og == P::FLOORS && dk == 0 && level && beside) take(r);
      if (og == P::EDGES && dk == -1 && level && di == 0 && dj == 0 && o.side == q.side && !P::weak(o.shape))
        take(1);
    } else if (g == P::ROOFS) {
      if (dk == 0 && level && carries(q.i, q.j)) take(1);
      if (og == P::ROOFS && dk == 0 && level && std::abs(di) + std::abs(dj) == 1) take(r - 1);
    } else if (g == P::GABLES) {
      if (og == P::EDGES && dk == 0 && level && di == 0 && dj == 0 && o.side == q.side && !P::weak(o.shape))
        take(1);
    } else if (g == P::STAIRS) {
      if (og == P::FLOORS && dk == 0 && level && di == 0 && dj == 0) take(r);
    } else {
      const bool corner = (di == 0 || di == 1) && (dj == 0 || dj == 1);
      if (og == P::FLOORS && dk == 0 && level && corner) take(r);
      if (og == P::POSTS && dk == -1 && level && di == 0 && dj == 0) take(1);
    }
  }
  return best;
}

static std::vector<int> restAll(const Game& G) {
  std::vector<int> rest(G.surv->pieces.size(), -1);
  for (bool more = true; more;) {
    more = false;
    for (size_t i = 0; i < rest.size(); i++) {
      const int v = restOf(G, G.surv->pieces[i], rest);
      if (v > rest[i]) rest[i] = v, more = true;
    }
  }
  return rest;
}

static bool homeHolds(const Game& G, const Survival::Thing& t, const Survival::Home_& h, const std::vector<int>& rest);

// a free thing stands on the ground or a floor; a torch hangs on a wall
static bool thingHolds(const Game& G, const Survival::Thing& t, const std::vector<int>& rest) {
  using S = Survival;
  using P = S::Piece;
  const S& s = *G.surv;
  Vec3 at;
  float turn;
  G.thingAt(t, at, turn);
  const bool torch = t.shape == S::B_WALLTORCH;
  if (const S::Home_* h = S::homeOf(t.shape); h && h->where != S::ON_FLOOR) {
    if (homeHolds(G, t, *h, rest)) return true;
    if (h->where != S::ON_TOP) return false;
  }
  if (!torch && at.y - G.groundAt(at.x, at.z) < 0.45f) return true;
  for (size_t n = 0; n < s.pieces.size(); n++) {
    const P& o = s.pieces[n];
    if (rest[n] < 0 || o.group() != (torch ? P::EDGES : P::FLOORS)) continue;
    Vec3 c;
    float a, u, v;
    G.pieceAt(s.houses[o.house], o, c, a);
    inAxes(c, a, at, u, v);
    if (torch && std::fabs(u) < 1.6f && std::fabs(v) < 0.35f && std::fabs(at.y - c.y) < 0.1f) return true;
    if (!torch && std::fabs(u) < 1.55f && std::fabs(v) < 1.55f && std::fabs(at.y - c.y - S::SILL) < 0.3f) return true;
  }
  return false;
}

// a foundation is a metre deep: where the ground falls away, or a lower step joins it, more courses go under it
static int courses(const Game& G, const Survival::Piece& p) {
  using S = Survival;
  if (p.shape != S::B_FOUNDATION || p.k != 0) return 0;
  Vec3 c;
  float turn;
  G.pieceAt(G.surv->houses[p.house], p, c, turn);
  float lo = 1e9f;
  for (int i = 0; i < 9; i++) {
    const Vec3 q = fromAxes(c, turn, (i % 3 - 1) * 1.45f, 0, (i / 3 - 1) * 1.45f);
    lo = std::min(lo, float(planet::height(G.W.chart.dir(q.x, q.z)) - G.W.datum));
  }
  int n = std::clamp((int)std::ceil((c.y - 1.0f - lo) / 1.15f), 0, 2);
  for (const S::Piece& o : G.surv->pieces)
    if (o.house == p.house && o.k == 0 && o.shape == S::B_FOUNDATION && o.half < p.half &&
        std::abs(o.i - p.i) + std::abs(o.j - p.j) == 1)
      n = std::max(n, 1);
  return n;
}

// ---- what stops you

void Game::buildSolids() {
  using S = Survival;
  using P = S::Piece;
  const S& s = *surv;
  auto solid = [&](Vec3 c, float turn, float hx, float hz, float low, float high) {
    solids.push_back({ c, std::sin(turn), std::cos(turn), hx, hz, low, high });
  };
  // no grass, bush or bamboo grows through what stands on the ground
  beach.floorN = 0;
  auto bare = [&](Vec3 c, float r) {
    if (beach.floorN >= 48 || std::hypot(c.x - eye.x, c.z - eye.z) > 60) return;
    float* b = beach.floors[beach.floorN++];
    b[0] = c.x, b[1] = c.y, b[2] = c.z, b[3] = r;
  };
  for (const P& p : s.pieces) {
    Vec3 c;
    float turn;
    pieceAt(s.houses[p.house], p, c, turn);
    const bool station = p.shape >= S::B_WORKBENCH && p.shape < S::H_CHAIR;
    if (p.k == 0 && (p.group() == P::FLOORS || station)) bare(c, station ? 0.8f : 2.15f);  // to the corners of its cell
    if (std::hypot(c.x - eye.x, c.z - eye.z) > 80) continue;  // animals mind them far off too
    const float y = c.y;
    if (p.shape >= S::B_WORKBENCH && p.shape < S::H_CHAIR) continue;  // a station on the grid (only the forge test makes such)
    const BuildBox b = boxOf(p.shape);
    // a part of an edge piece: from..to along it, low..high above its foot
    auto part = [&](float from, float to, float low, float high) {
      solid(fromAxes(c, turn, (from + to) / 2, 0, 0), turn, (to - from) / 2, 0.12f, y + low, y + high);
    };
    if (p.group() == P::FLOORS) solid(c, turn, 1.5f, 1.5f, y + b.mid - b.hy - 1.15f * courses(*this, p), y + S::SILL);
    else if (p.group() == P::ROOFS) solid(c, turn, 1.5f, 1.5f, y + 0.1f, y + 0.6f);
    else if (p.group() == P::GABLES) part(-1.5f, 1.5f, 0, 0.8f);
    else if (p.group() == P::STAIRS) {
      solid(c, turn, 0.7f, 1.5f, y, y);
      solids.back().rise = S::HIGH;
    } else if (p.group() == P::POSTS) solid(c, turn, 0.12f, 0.12f, y, y + 2.5f);
    else if (P::door(p.shape) && p.shape != S::H_CURTAIN) {
      part(-1.5f, -0.65f, 0, 2.5f);
      part(0.65f, 1.5f, 0, 2.5f);
      part(-0.65f, 0.65f, 2.3f, 2.5f);
      if (!p.open) part(-0.65f, 0.65f, 0, 2.3f);
    } else if (p.shape == S::B_LOGWINDOW || p.shape == S::B_PLANKWINDOW || p.shape == S::B_STONEWINDOW) {
      part(-1.5f, -0.6f, 0, 2.5f);
      part(0.6f, 1.5f, 0, 2.5f);
      part(-0.6f, 0.6f, 0, 1.0f);
      part(-0.6f, 0.6f, 1.9f, 2.5f);
    } else if (p.shape == S::H_CURTAIN) {
      part(-1.5f, -1.38f, 0, 2.2f);
      part(1.38f, 1.5f, 0, 2.2f);
    } else part(-1.5f, 1.5f, 0, p.shape == S::B_HALFWALL ? 1.1f : p.shape == S::B_FENCE ? 1.0f : 2.5f);
  }
  for (const S::Thing& t : s.things) {
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    if (std::hypot(c.x - eye.x, c.z - eye.z) > 80 || t.shape == S::B_WALLTORCH) continue;
    const S::Home_* home = S::homeOf(t.shape);
    const bool stands = !home || home->where == S::ON_FLOOR;
    // (what stands on a floor needs no ground cleared: the floor has done that)
    if (stands && c.y - groundAt(c.x, c.z) < 0.15f) bare(c, t.shape < S::B_FOUNDATION && !home ? 1.3f : 0.8f);
    if (t.shape == S::H_CHIMNEY) solid(c, turn, 0.36f, 0.28f, c.y, c.y + 1.5f);
    if (!stands || t.shape == S::H_MAT || t.shape == S::H_HIDERUG) continue;
    const BuildBox b = boxOf(t.shape);
    const float y = c.y;
    // the shelters are open: only their walls stop you
    auto part = [&](float u, float v, float hx, float hz, float high) {
      solid(fromAxes(c, turn, u, 0, v), turn, hx, hz, y - 0.5f, y + high);
    };
    if (t.shape == S::B_LEANTO) part(0, -0.85f, 1.3f, 0.12f, 1.4f);
    else if (t.shape == S::B_DEBRIS) {
      part(-0.75f, 0, 0.08f, 1.2f, 0.7f);
      part(0.75f, 0, 0.08f, 1.2f, 0.7f);
    } else if (t.shape == S::B_TARP) {
      for (float v : { -1.45f, 1.45f }) part(0, v, 0.07f, 0.07f, 1.4f);
    } else part(0, 0, b.hx, b.hz, b.mid + b.hy);
  }
  // the bamboo and bushes of the wood, and willows, whose twigs hang like curtains: their places are a table of their own, looked through twice a second
  if (beach.floorN && (ctx.frame & 31) == 0) {
    auto& wood = W.wood;
    for (size_t i = 0; i < std::min<size_t>(wood.order.size(), 420); i++) {
      auto& t = wood.t[(wood.at[1] + wood.order[i].first & wood.SIDE - 1) +
                       wood.SIDE * (wood.at[2] + wood.order[i].second & wood.SIDE - 1)];
      const bool willow = t.kind == 28 && t.breed == 1;
      if (t.kind != 33 && t.kind != 31 && !willow) continue;
      double x, z;
      W.chart.at(t.n, x, z);
      for (int k = 0; k < beach.floorN; k++) {
        const float* b = beach.floors[k];
        if (std::hypot(x - b[0], z - b[2]) > b[3] + (willow ? 4.5f * t.size : t.kind == 33 ? 3.0f * t.size : 0.9f)) continue;
        t.kind = -1;
        wood.dirty = wood.now = true;
        break;
      }
    }
  }
}

// is one of the solids at this place?
static bool inSolid(const std::vector<Game::Solid>& solids, Vec3 p) {
  for (const Game::Solid& o : solids) {
    float u, v;
    inAxes(o.c, std::atan2(o.sn, o.cs), p, u, v);
    if (std::fabs(u) < o.hx && std::fabs(v) < o.hz && p.y > o.low && p.y < o.top(v)) return true;
  }
  return false;
}

// how high what you may stand on is, under a foot at this height: floors, stairs, crates
float Game::standing(float x, float z, float foot) const {
  float best = -1e9f;
  for (const Solid& o : solids) {
    const float dx = x - o.c.x, dz = z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs;
    if (std::fabs(u) < o.hx + 0.1f && std::fabs(v) < o.hz + 0.1f && o.top(v) < foot + 0.55f) best = std::max(best, o.top(v));
  }
  return best;
}

// out of walls
void Game::bump() {
  const float foot = eye.y - 1.6f;
  for (const Solid& o : solids) {
    const float dx = eye.x - o.c.x, dz = eye.z - o.c.z, u = dx * o.cs - dz * o.sn, v = dx * o.sn + dz * o.cs, r = 0.28f,
                a = o.hx + r - std::fabs(u), b = o.hz + r - std::fabs(v);
    if (a <= 0 || b <= 0 || o.top(v) < foot + 0.5f || o.low > foot + 1.7f) continue;
    const float pu = a < b ? std::copysign(a, u) : 0, pv = a < b ? 0 : std::copysign(b, v);
    eye.x += pu * o.cs + pv * o.sn;
    eye.z += pv * o.cs - pu * o.sn;
  }
}

// ---- where it would go

// what you look at: the first floor, ground or wall on the way, else a point ahead
Vec3 Game::aimPoint() {
  const Vec3 d = fwd();
  for (float t = 0.6f; t < 6.5f; t += 0.1f) {
    const Vec3 q = add(eye, d, t);
    if (q.y < groundAt(q.x, q.z) || inSolid(solids, q)) return q;
  }
  return add(eye, d, 3.4f);
}

// does a standing tree go through this box on the ground?
static bool treeIn(const Game& G, Vec3 c, float turn, float hx, float hz) {
  const auto& wood = G.W.wood;
  for (size_t i = 0; i < std::min<size_t>(wood.order.size(), 120); i++) {
    const auto& t = wood.t[(wood.at[1] + wood.order[i].first & wood.SIDE - 1) +
                           wood.SIDE * (wood.at[2] + wood.order[i].second & wood.SIDE - 1)];
    if (t.kind < 24 || t.kind >= 36 || t.kind == 31 || t.kind == 33) continue;  // (bushes and bamboo make way)
    double x, z;
    G.W.chart.at(t.n, x, z);
    float u, v;
    inAxes(c, turn, { (float)x, 0, (float)z }, u, v);
    const float r = 0.10f + 0.12f * t.size;
    if (std::fabs(u) < hx + r && std::fabs(v) < hz + r) return true;
  }
  return false;
}

// where the grid piece you want to build would go; fits: it may be built there
Survival::Piece Game::snapped(int shape, Survival::House& house, bool& fresh, bool& fits, const char*& why) {
  using S = Survival;
  using P = S::Piece;
  S& s = *surv;
  P p;
  p.shape = shape;
  const int g = p.group();
  fits = fresh = false;
  why = "Look at level ground, or at your house";
  Vec3 to = aimPoint();
  int best = -1;
  float near_ = 7;
  for (const P& q : s.pieces) {
    Vec3 at;
    float turn;
    pieceAt(s.houses[q.house], q, at, turn);
    const float l = std::hypot(at.x - to.x, at.z - to.z);
    if (l < near_) {
      near_ = l;
      best = q.house;
    }
  }
  // the lowest and highest ground under a cell
  auto ground = [&](Vec3 c, float turn, float& lo, float& hi) {
    lo = 1e9f, hi = -1e9f;
    for (int k = 0; k < 9; k++) {
      const Vec3 q = fromAxes(c, turn, (k % 3 - 1) * 1.45f, 0, (k / 3 - 1) * 1.45f);
      const float y = float(planet::height(W.chart.dir(q.x, q.z)) - W.datum);
      lo = std::min(lo, y);
      hi = std::max(hi, y);
    }
  };
  if (best < 0) {
    if (g != P::FLOORS) {
      why = "Begin with a floor or a foundation";
      return p;
    }
    fresh = true;
    house.n = W.chart.dir(to.x, to.z);
    house.turn = yaw + s.ghostTurn * 0.2618f - turnAt(house.n, 0);
    float lo, hi;
    ground({ to.x, 0, to.z }, turnAt(house.n, house.turn), lo, hi);
    const bool stone = shape == S::B_FOUNDATION;
    house.y = float(hi + W.datum) - (stone ? 0.14f : 0.03f);
    p.house = (int)s.houses.size();
    fits = hi - lo < (stone ? 1.15f : 1.0f) && float(lo + W.datum) > -0.6f && std::hypot(to.x - eye.x, to.z - eye.z) < 6;
    if (hi - lo >= (stone ? 1.15f : 1.0f)) why = "Too steep here";
    else if (float(lo + W.datum) <= -0.6f) why = "The water is too deep";
    if (fits && treeIn(*this, { to.x, 0, to.z }, turnAt(house.n, house.turn), 1.5f, 1.5f))
      fits = false, why = "A tree is in the way: fell it with the axe";
    else if (fits) why = "";
    return p;
  }
  house = s.houses[best];
  p.house = best;
  const std::vector<int> rest = restAll(*this);
  Vec3 o;
  float turn, u, v;
  o = localOf(house.n, house.y);
  turn = turnAt(house.n, house.turn);
  inAxes(o, turn, to, u, v);
  const int level = std::max(0, (int)std::floor((eye.y - 1.0f - o.y) / S::HIGH));
  // upstairs a look past the edge of the floor still means the floor you stand on, not the ground below
  const Vec3 d = fwd();
  if (level > 0 && d.y < -0.05f) {
    const float t = (o.y + level * S::HIGH + S::SILL - eye.y) / d.y;
    if (t > 0 && to.y < eye.y + d.y * t - 0.5f) {
      to = add(eye, d, t);
      inAxes(o, turn, to, u, v);
    }
  }
  auto find = [&](int group, int i, int j, int k, int side = -1) -> const P* {
    for (const P& q : s.pieces)
      if (q.house == best && q.group() == group && q.i == i && q.j == j && q.k == k && (side < 0 || q.side == side)) return &q;
    return nullptr;
  };
  // the walls round a cell
  auto wallOf = [&](int i, int j, int k) -> const P* {
    const P* w = find(P::EDGES, i, j, k, 0);
    if (!w) w = find(P::EDGES, i, j, k, 1);
    if (!w) w = find(P::EDGES, i, j - 1, k, 0);
    if (!w) w = find(P::EDGES, i - 1, j, k, 1);
    if (!w) w = find(P::POSTS, i, j, k);
    if (!w) w = find(P::POSTS, i - 1, j - 1, k);
    if (!w) w = find(P::POSTS, i - 1, j, k);
    if (!w) w = find(P::POSTS, i, j - 1, k);
    return w;
  };
  // how many half storeys up it sits: as what it stands on does
  auto halfOf = [&](const P& q) {
    const P* under = nullptr;
    if (g == P::FLOORS && q.k > 0) under = wallOf(q.i, q.j, q.k - 1);
    else if (g == P::EDGES) {
      under = find(P::FLOORS, q.i, q.j, q.k);
      if (!under) under = find(P::FLOORS, q.i + (q.side == 1), q.j + (q.side == 0), q.k);
      if (!under) under = find(P::EDGES, q.i, q.j, q.k - 1, q.side);
    } else if (g == P::STAIRS) under = find(P::FLOORS, q.i, q.j, q.k);
    else if (g == P::POSTS) {
      for (int c = 0; c < 4 && !under; c++) under = find(P::FLOORS, q.i + (c & 1), q.j + (c >> 1), q.k);
      if (!under) under = find(P::POSTS, q.i, q.j, q.k - 1);
    } else if (g == P::ROOFS) {
      under = wallOf(q.i, q.j, q.k);
      for (int c = 0; c < 4 && !under; c++) under = find(P::ROOFS, q.i + (c < 2 ? c * 2 - 1 : 0), q.j + (c < 2 ? 0 : c * 2 - 5), q.k);
    } else if (g == P::GABLES) under = find(P::EDGES, q.i, q.j, q.k, q.side);
    if (under) return under->half;
    if (g != P::FLOORS || q.k > 0) return 0;
    // on the ground: as the floor beside it, a foundation a step up or down as the ground wants
    Vec3 c;
    float a, lo, hi;
    P flat = q;
    flat.half = 0;
    pieceAt(house, flat, c, a);
    ground(c, a, lo, hi);
    const int want = (int)std::ceil((hi - c.y - S::SILL - 0.06f) / (S::HIGH / 2));
    int got = 0, off = 1000;
    for (int n = 0; n < 4; n++)
      if (const P* f = find(P::FLOORS, q.i + (n < 2 ? n * 2 - 1 : 0), q.j + (n < 2 ? 0 : n * 2 - 5), 0)) {
        const int h = q.shape == S::B_FOUNDATION ? std::clamp(want, f->half - 1, f->half + 1) : f->half;
        if (std::abs(h - want) < off) off = std::abs(h - want), got = h;
      }
    return got;
  };
  // may it stand there? null: yes, else what is in the way
  auto may = [&](const P& q) -> const char* {
    if (std::find(s.pieces.begin(), s.pieces.end(), q) != s.pieces.end()) return "There is one already";
    if (g == P::FLOORS) {
      if (q.k > 0 && find(P::STAIRS, q.i, q.j, q.k - 1)) return "The stairs need room above";
      if (q.k == 0) {
        if (!find(P::FLOORS, q.i + 1, q.j, 0) && !find(P::FLOORS, q.i - 1, q.j, 0) && !find(P::FLOORS, q.i, q.j + 1, 0) &&
            !find(P::FLOORS, q.i, q.j - 1, 0))
          return "The floor has to touch the house";
        Vec3 c;
        float a, lo, hi;
        pieceAt(house, q, c, a);
        ground(c, a, lo, hi);
        if (hi > c.y + S::SILL + 0.08f) return q.shape == S::B_FOUNDATION ? "Too steep here" : "The ground comes through";
        if (q.shape == S::B_FOUNDATION && lo < c.y - 2.6f) return "Too high over the ground";  // courses() reaches down
        if (float(lo + W.datum) <= -0.6f) return "The water is too deep";
      }
    }
    if (g == P::ROOFS && find(P::FLOORS, q.i, q.j, q.k + 1)) return "There is a floor above";
    if (g == P::ROOFS && wallOf(q.i, q.j, q.k + 1) || g == P::GABLES && find(P::EDGES, q.i, q.j, q.k + 1, q.side))
      return "The walls go higher";
    if (g == P::STAIRS) {
      // the cell beside them upstairs, on the side they climb to, and no wall between
      static constexpr int TO[4][4] = { { 0, -1, 0, -1 }, { -1, 0, -1, 0 }, { 0, 1, 0, 0 }, { 1, 0, 0, 0 } };
      const int* to_ = TO[q.side];
      if (find(P::FLOORS, q.i, q.j, q.k + 1)) return "The stairs need room above";
      if (!find(P::FLOORS, q.i + to_[0], q.j + to_[1], q.k + 1)) return "Stairs need an upper floor to lead to (R turns them)";
      if (find(P::EDGES, q.i + to_[2], q.j + to_[3], q.k + 1, q.side & 1 ? 1 : 0)) return "A wall is at the head of the stairs";
    }
    if (g == P::EDGES && q.k > 0)
      for (const P& o : s.pieces) {
        // the edge that stairs below come up through
        if (o.house != best || o.shape != S::B_STAIRS || o.k != q.k - 1 || (o.side & 1) != q.side) continue;
        if (q.i == o.i - (o.side == 1) && q.j == o.j - (o.side == 0)) return "The stairs come up here";
      }
    if (g == P::FLOORS && q.k == 0) {
      Vec3 c;
      float a;
      pieceAt(house, q, c, a);
      if (treeIn(*this, c, a, 1.5f, 1.5f)) return "A tree is in the way: fell it with the axe";
    }
    if (restOf(*this, q, rest) >= 0) return nullptr;
    static constexpr const char* WANTS[] = { "The upper floor needs walls under it", "A wall stands on the edge of a floor",
                                             "A roof needs a wall under it", "A gable closes the wall under a roof",
                                             "Stairs stand on a floor", "A post stands on a corner of a floor" };
    return g == P::FLOORS && q.k == 0 ? "Too far out from the ground" : WANTS[g];
  };
  // the roof turns as its neighbour does, stairs as you face; R turns both
  int turned = s.ghostTurn;
  if (g == P::STAIRS) turned += 2 + (int)std::lround(std::remainder(yaw - turn, 6.2831853f) / 1.5707963f);
  if (g == P::ROOFS)
    for (const P& q : s.pieces)
      if (q.house == best && q.group() == P::ROOFS) {
        turned += q.side;
        break;
      }
  const bool edge = g == P::EDGES || g == P::GABLES, cell = !edge && g != P::POSTS;
  // the cell, edge or corner nearest to what you look at, where it may stand
  const float mid = g == P::POSTS ? S::WIDE / 2 : 0;
  const int i0 = (int)std::floor((u - mid) / S::WIDE + 0.5f), j0 = (int)std::floor((v - mid) / S::WIDE + 0.5f);
  int first = level, last = level;
  if (g == P::FLOORS) first = last = level + (pitch > 0.3f);
  else if (g == P::ROOFS || g == P::GABLES) first = 0, last = level + 2;
  else first = last = level + (pitch > 0.45f);
  float nearest = 1e9f, bad = 1e9f;
  P aim = p;
  aim.i = i0, aim.j = j0, aim.k = first;
  const char* reason = nullptr;
  for (int k = first; k <= last; k++)
    for (int i = i0 - 2; i <= i0 + 2; i++)
      for (int j = j0 - 2; j <= j0 + 2; j++)
        for (int side = 0; side < (edge ? 2 : 1); side++) {
          P q = p;
          q.i = i, q.j = j, q.k = k;
          q.side = edge ? side : g == P::ROOFS || g == P::STAIRS ? turned & 3 : 0;
          const float du = u - i * S::WIDE - mid - (edge && side ? S::WIDE / 2 : 0),
                      dv = v - j * S::WIDE - mid - (edge && !side ? S::WIDE / 2 : 0);
          float l = std::hypot(du, dv);
          if (l > 3.2f) continue;
          q.half = halfOf(q);
          const char* no = may(q);
          // a roof belongs over a floor, unless you point well past it; of several storeys the one nearest to yours
          if (g == P::ROOFS && !find(P::FLOORS, i, j, k)) l += 2;
          if (g == P::ROOFS || g == P::GABLES) l += 0.05f * std::abs(k - level);
          // what you point right at does not jump far away
          if (no) {
            if (cell ? l < bad && k == std::max(first, level) : l < bad) bad = l, aim = q, reason = no;
          } else if (l < nearest) {
            nearest = l;
            p = q;
            fits = true;
          }
        }
  if (fits && std::hypot(to.x - eye.x, to.z - eye.z) > 6.4f) fits = false;
  if (fits) {
    why = "";
    return p;
  }
  why = reason ? reason : "Too far from the house";
  return aim;
}

// where a free thing would go
Survival::Thing Game::placed(int shape, bool& fits, const char*& why) {
  using S = Survival;
  S& s = *surv;
  S::Thing t;
  t.shape = shape;
  fits = false;
  why = "";
  const Vec3 to = aimPoint();
  const BuildBox b = boxOf(shape);
  Vec3 at = to;
  float turn = yaw + 3.14159265f + s.ghostTurn * 0.2618f;  // its front towards you
  const float top = std::max(groundAt(to.x, to.z), standing(to.x, to.z, to.y + 0.25f));
  at.y = top;
  auto done = [&](const char* no) {
    t.n = W.chart.dir(at.x, at.z);
    t.y = float(at.y + W.datum);
    t.turn = turn - turnAt(t.n, 0);
    why = no;
    fits = !*no;
    return t;
  };
  if (const S::Home_* h = S::homeOf(shape); h && h->where != S::ON_FLOOR) return homePlaced(*h, fits, why);
  if (shape == S::B_WALLTORCH) {
    int piece, thing;
    if (!lookedAt(piece, thing, 5) || piece < 0 || s.pieces[piece].group() != S::Piece::EDGES ||
        s.pieces[piece].shape == S::B_FENCE || s.pieces[piece].shape == S::B_HALFWALL)
      return done("Look at a wall");
    Vec3 c;
    float a, u, v, eu, ev;
    pieceAt(s.houses[s.pieces[piece].house], s.pieces[piece], c, a);
    const Vec3 d = fwd();
    inAxes(c, a, eye, eu, ev);
    inAxes(c, a, add(c, d, 1), u, v);  // v: how much you look through the wall
    const int wall = s.pieces[piece].shape;  // stone stands out further than boards and wattle
    const float face = wall >= S::B_STONEWALL && wall <= S::B_STONEDOOR ? 0.16f : 0.09f;
    const float side = ev > 0 ? 1.f : -1.f, along = std::fabs(v) > 0.05f ? -ev / v : 0;
    inAxes(c, a, add(eye, d, std::clamp(along, 0.f, 6.f)), u, v);
    at = fromAxes(c, a, std::clamp(u, -1.3f, 1.3f), 0, side * face);  // its origin is at the foot of the wall
    turn = a + (side > 0 ? 0 : 3.14159265f);
    return done("");
  }
  if (shape == S::B_FENCE) {  // on from the end of a fence
    turn = yaw + s.ghostTurn * 0.2618f;
    float close = 1.6f;
    Vec3 next = at;
    float nextTurn = turn;
    for (const S::Thing& o : s.things) {
      if (o.shape != S::B_FENCE) continue;
      Vec3 c;
      float a;
      thingAt(o, c, a);
      for (float end : { -1.f, 1.f }) {
        const Vec3 e = fromAxes(c, a, 1.5f * end, 0, 0);
        const float l = std::hypot(e.x - to.x, e.z - to.z);
        if (l >= close) continue;
        close = l;
        nextTurn = a + s.ghostTurn * 0.2618f;
        next = fromAxes(e, nextTurn, 1.5f * end, 0, 0);
      }
    }
    at = next;
    turn = nextTurn;
    at.y = std::max(groundAt(at.x, at.z), standing(at.x, at.z, to.y + 0.25f));
  }
  if (std::hypot(at.x - eye.x, at.z - eye.z) > 6) return done("Too far");
  if (at.y > eye.y + 0.6f) return done("Look at the ground or a floor");
  if (planet::height(W.chart.dir(at.x, at.z)) < 0.05) return done("Not in the water");
  if (treeIn(*this, at, turn, b.hx * 0.8f, b.hz * 0.8f)) return done("A tree is in the way");
  // level enough: its corners on the ground or a floor
  if (shape != S::B_FENCE && shape != S::B_POST) {
    const float u = b.hx * 0.8f, v = b.hz * 0.8f;
    for (int k = 0; k < 4; k++) {
      const Vec3 c = fromAxes(at, turn, k & 1 ? u : -u, 0, k & 2 ? v : -v);
      const float ground = groundAt(c.x, c.z);  // (what stands beside it is looked at below)
      if (ground > at.y + 0.45f || std::max(ground, standing(c.x, c.z, at.y + 0.2f)) < at.y - 0.45f) return done("The ground is too uneven");
    }
  }
  for (const S::Thing& o : s.things) {
    if (o.shape == S::B_WALLTORCH || shape == S::B_FENCE && o.shape == S::B_FENCE) continue;
    // rugs lie under everything; what hangs is in nobody's way
    auto rug = [](int k) { return k == S::H_MAT || k == S::H_HIDERUG; };
    const S::Home_* home = S::homeOf(o.shape);
    if (rug(shape) != rug(o.shape) || home && home->where != S::ON_FLOOR && home->where != S::ON_TOP) continue;
    Vec3 c;
    float a;
    thingAt(o, c, a);
    const BuildBox q = boxOf(o.shape);
    // two round footprints, a little smaller than the boxes so that things may stand close
    const float l = std::hypot(c.x - at.x, c.z - at.z), r = std::min(b.hx, b.hz) + std::min(q.hx, q.hz);
    if (l < r && std::fabs(c.y - at.y) < (home && home->where == S::ON_TOP ? 0.3f : 1.f)) return done("Something stands there");
  }
  for (int k = -1; k <= 1; k++) {
    const bool wide = b.hx >= b.hz;
    const Vec3 c = fromAxes(at, turn, wide ? k * b.hx * 0.8f : 0, 0.3f, wide ? 0 : k * b.hz * 0.8f);
    if (shape != S::B_FENCE && shape != S::H_MAT && shape != S::H_HIDERUG && inSolid(solids, c)) return done("A wall is in the way");
  }
  return done("");
}

// ---- looked at, taken down, raised

// the piece or the thing you look at
bool Game::lookedAt(int& piece, int& thing, float reach) {
  const Survival& s = *surv;
  piece = thing = -1;
  struct Seen {
    Vec3 c;
    float turn;
    BuildBox b;
    int piece, thing;
    bool stairs;
  };
  std::vector<Seen> around;
  auto take = [&](Vec3 c, float turn, int shape, int p, int t) {
    if (const Survival::Home_* h = Survival::homeOf(shape); t >= 0 && h && h->where == Survival::ON_WALL) {  // not through its wall
      float u, v;
      inAxes(c, turn, eye, u, v);
      if (v < 0) return;
    }
    if (std::hypot(c.x - eye.x, c.z - eye.z) < reach + 2.5f)
      around.push_back({ c, turn, boxOf(shape), p, t, shape == Survival::B_STAIRS });
  };
  for (size_t i = 0; i < s.pieces.size(); i++) {
    Vec3 c;
    float turn;
    pieceAt(s.houses[s.pieces[i].house], s.pieces[i], c, turn);
    take(c, turn, s.pieces[i].shape, (int)i, -1);
  }
  for (size_t i = 0; i < s.things.size(); i++) {
    Vec3 c;
    float turn;
    thingAt(s.things[i], c, turn);
    take(c, turn, s.things[i].shape, -1, (int)i);
  }
  const Vec3 d = fwd();
  // the first on the way; of several that begin close together the smallest: the jug and not the table, the pane and not the wall
  float least = 1e9f, till = reach;
  for (float t = 0.2f; t < till; t += 0.05f) {
    const Vec3 q = add(eye, d, t);
    for (const Seen& o : around) {
      const float size = o.b.hx * o.b.hy * o.b.hz;
      if (size >= least) continue;
      float u, v;
      inAxes(o.c, o.turn, q, u, v);
      const float y = q.y - o.c.y;
      if (std::fabs(u) > o.b.hx || std::fabs(v) > o.b.hz || std::fabs(y - o.b.mid) > o.b.hy) continue;
      if (o.stairs && y > 2.7f * (1.5f - v) / 3 + 0.2f) continue;
      if (least > 1e8f) till = std::min(till, t + 0.32f);
      least = size;
      piece = o.piece;
      thing = o.thing;
    }
    if (q.y < groundAt(q.x, q.z)) break;
  }
  return least < 1e8f;
}

// give back a part of what a thing cost; words: what came back
static std::string giveBack(Survival& s, int shape, float part) {
  std::string got;
  const int i = planOf(shape);
  if (i < 0) return got;
  for (const Survival::Need& n : PIECES[i].of) {
    const int back = n.n ? std::max(part > 0.6f ? 1 : 0, (int)(n.n * part + 0.5f)) : 0;
    if (!back) continue;
    s.have[n.item] += back;
    got += (got.empty() ? "+" : ", +") + std::to_string(back) + " " + Survival::NAME[n.item];
  }
  return got;
}

// splinters and dust where something came apart
static void dust(Survival& s, Vec3 at) {
  for (int i = 0; i < 16; i++) {
    Survival::Chip c;
    c.seed = float(rand() % 997);
    c.p = Game::add(at, { Game::any(-0.8f, 0.8f), Game::any(-0.4f, 0.6f), Game::any(-0.8f, 0.8f) });
    c.v = { Game::any(-1.5f, 1.5f), Game::any(0.2f, 2.2f), Game::any(-1.5f, 1.5f) };
    c.spin = Game::any(5, 20);
    c.age = 228;  // gone after a few seconds
    s.chips.push_back(c);
  }
}

// one comes down by your hand; what hung on it alone follows, one after another
void Game::takeDown(int piece, int thing) {
  using S = Survival;
  S& s = *surv;
  const std::vector<int> before = restAll(*this);
  std::vector<bool> stood;
  for (const S::Thing& t : s.things) stood.push_back(thingHolds(*this, t, before));
  Vec3 at;
  float turn;
  std::string got;
  S::Thing gone;
  if (piece >= 0) {
    pieceAt(s.houses[s.pieces[piece].house], s.pieces[piece], at, turn);
    got = giveBack(s, s.pieces[piece].shape, 0.75f);
    s.pieces.erase(s.pieces.begin() + piece);
  } else {
    if (seat >= 0) getUp();
    thingAt(s.things[thing], at, turn);
    gone = s.things[thing];
    got = giveBack(s, gone.shape, 0.75f);
    s.things.erase(s.things.begin() + thing);
    stood.erase(stood.begin() + thing);
  }
  tell(("Taken down   " + got).c_str(), 2.5f);
  if (piece < 0) spill(gone);
  dust(s, add(at, { 0, 0.8f, 0 }));
  sound.chop = 0.8f * loud();
  jerk(0.05f);
  eWaits = false;
  if (seat >= 0) getUp();  // the numbers of the things change
  const std::vector<int> after = restAll(*this);
  std::vector<S::Fall> down;
  size_t n = 0;
  for (size_t i = 0; piece >= 0 && i < before.size(); i++) {
    if ((int)i == piece) continue;
    if (before[i] >= 0 && after[n] < 0) down.push_back({ false, s.pieces[n], {}, 0 });
    n++;
  }
  // things, and what stood on them, and so on
  std::vector<S::Thing> lost;
  for (bool more = true; more;) {
    more = false;
    for (size_t i = 0; i < s.things.size(); i++) {
      if (!stood[i] || thingHolds(*this, s.things[i], after)) continue;
      lost.push_back(s.things[i]);
      s.things.erase(s.things.begin() + i);
      stood.erase(stood.begin() + i);
      more = true;
      break;
    }
  }
  for (const S::Thing& t : lost) down.push_back({ true, {}, t, 0 });
  // lower ones first
  std::stable_sort(down.begin(), down.end(), [](const S::Fall& a, const S::Fall& b) {
    return (a.thing ? 9 : a.p.k) < (b.thing ? 9 : b.p.k);
  });
  for (size_t i = 0; i < down.size(); i++) {
    down[i].in = std::min(2.f, 0.2f + 0.14f * i);
    if (down[i].thing) spill(down[i].t);
    if (!down[i].thing) std::erase(s.pieces, down[i].p);
    s.falls.push_back(down[i]);
  }
}

// what has not come down yet does so now
void Game::settleFalls() {
  if (!surv) return;
  for (const Survival::Fall& f : surv->falls) giveBack(*surv, f.thing ? f.t.shape : f.p.shape, 0.5f);
  surv->falls.clear();
}

// the next material of a piece, -1: it is as good as it gets
static int raised(const Survival::Piece& p) {
  using S = Survival;
  static constexpr int LADDER[][2] = {
    { S::B_WATTLE, S::S_LOGWALL },          { S::S_LOGWALL, S::B_PLANKWALL },
    { S::B_PLANKWALL, S::B_STONEWALL },     { S::B_WATTLEDOOR, S::S_DOOR },
    { S::S_DOOR, S::B_PLANKDOOR },          { S::B_PLANKDOOR, S::B_STONEDOOR },
    { S::B_LOGWINDOW, S::B_PLANKWINDOW },   { S::B_PLANKWINDOW, S::B_STONEWINDOW },
    { S::B_THATCH, S::B_SHINGLES },         { S::S_ROOF, S::B_SHINGLES },
    { S::S_FLOOR, S::B_PLANKFLOOR },        { S::B_PLANKFLOOR, S::B_FOUNDATION }
  };
  for (const auto& l : LADDER)
    if (l[0] == p.shape) return l[1] == S::B_FOUNDATION && p.k > 0 ? -1 : l[1];
  return -1;
}

static std::string costOf(const BuildPlan& p) {
  std::string t;
  for (const Survival::Need& n : p.of)
    if (n.n) t += (t.empty() ? "" : ", ") + std::to_string(n.n) + " " + Survival::NAME[n.item];
  return t;
}

// what is missing for it, empty: nothing
static std::string missing(const Survival& s, const BuildPlan& p) {
  std::string t;
  for (const Survival::Need& n : p.of)
    if (n.n && s.have[n.item] < n.n)
      t += (t.empty() ? "You need " : ", ") + std::to_string(n.n - s.have[n.item]) + " more " + Survival::NAME[n.item];
  return t;
}

static void payFor(Survival& s, const BuildPlan& p) {
  for (const Survival::Need& n : p.of)
    if (n.n) s.have[n.item] -= n.n;
}

// the hammer in your hand: LMB raises what you look at, with E held it takes it down. False: nothing of yours there
bool Game::hammerWork(const Input& mine, bool press) {
  Survival& s = *surv;
  int piece, thing;
  // at a station it is the smith's hammer, unless E is held
  Station smithy;
  if (!mine.key['E'] && stationSeen(smithy, 0)) return false;
  if (s.inCave || !lookedAt(piece, thing, 4.5f)) return false;
  if (!press) return true;
  s.swing = 1;
  s.struck = true;
  if (mine.key['E']) {
    takeDown(piece, thing);
    return true;
  }
  const int next = piece >= 0 ? raised(s.pieces[piece]) : -1;
  if (next < 0) {
    tell(piece >= 0 ? "It is as good as it gets." : "Hold E to take it down.", 2);
    return true;
  }
  const BuildPlan& p = PIECES[planOf(next)];
  const std::string no = missing(s, p);
  if (!no.empty()) {
    tell(no.c_str(), 2.5f);
    return true;
  }
  payFor(s, p);
  s.pieces[piece].shape = next;
  Vec3 at;
  float turn;
  pieceAt(s.houses[s.pieces[piece].house], s.pieces[piece], at, turn);
  dust(s, add(at, { 0, 1, 0 }));
  sound.chop = 0.7f * loud();
  sound.thud = 0.6f * loud();
  jerk(0.05f);
  tell((std::string("Now: ") + p.name).c_str(), 2);
  return true;
}

// E on a door, and the words of the hammer
bool Game::buildUse(bool doIt, std::string& words) {
  Survival& s = *surv;
  int piece, thing;
  if (s.building >= 0 || !lookedAt(piece, thing, 3.2f)) return false;
  const bool door_ = piece >= 0 && Survival::Piece::door(s.pieces[piece].shape);
  if (s.hand == Survival::HAMMER && !door_) {
    if (thing >= 0 && s.things[thing].shape == Survival::H_TOOLRACK) return false;  // the hammer hangs there too
    Station smithy;  // at a station E still works it, hammer in hand
    if (stationSeen(smithy, 0)) return false;
    const int next = piece >= 0 ? raised(s.pieces[piece]) : -1;
    words = next < 0 ? "Hold E + LMB  take down"
                     : "LMB  raise to " + std::string(PIECES[planOf(next)].name) + " (" + costOf(PIECES[planOf(next)]) +
                           ")     hold E + LMB  take down";
    return true;
  }
  if (!door_) return false;
  const bool cloth = s.pieces[piece].shape == Survival::H_CURTAIN;
  words = s.pieces[piece].open ? (cloth ? "E  draw the curtain" : "E  shut the door") : cloth ? "E  draw the curtain aside" : "E  open the door";
  if (doIt) {
    s.pieces[piece].open = !s.pieces[piece].open;
    sound.creak = 0.5f * loud();
  }
  return true;
}

// ---- choosing and placing

void Game::buildPick(int shape) {
  Survival& s = *surv;
  const int i = planOf(shape);
  if (i < 0) return;
  s.building = s.lastPiece = i;
  s.hand = -1;
  s.ghostTurn = 0;
  ghostOn = false;
}

// B opens the strip and closes it, 1 to 5 choose a group and go through it
void Game::buildKeys(const Input& mine) {
  Survival& s = *surv;
  if (mine.hit['B']) {
    if (s.building >= 0) s.building = -1;
    else if (s.inCave) tell("Not in here.", 2);
    else buildPick(PIECES[s.lastPiece].shape);
    return;
  }
  if (s.building < 0) return;
  if (mine.hit['Q'] || mine.hit['0']) {
    s.building = -1;
    return;
  }
  const int tab = PIECES[s.building].tab;
  // the next one of the same group
  auto step = [&](int by) {
    int i = s.building;
    do i = (i + by + PIECE_KINDS) % PIECE_KINDS;
    while (PIECES[i].tab != PIECES[s.building].tab);
    buildPick(PIECES[i].shape);
  };
  for (int t = 0; t < BUILD_TABS; t++) {
    if (!mine.hit['1' + t]) continue;
    if (t == tab) step(mine.key[VK_SHIFT] ? -1 : 1);
    else
      for (const BuildPlan& p : PIECES)
        if (p.tab == t) {
          buildPick(p.shape);
          break;
        }
  }
  const int shape = PIECES[s.building].shape, way = mine.wheel > 0.5f ? 1 : mine.wheel < -0.5f ? -1 : 0;
  // the wheel turns what can be turned and else goes through the group
  const bool turns = standsFree(shape) || shape == Survival::S_FIRE || shape == Survival::B_STAIRS ||
                     Survival::Piece::groupOf(shape) == Survival::Piece::ROOFS;
  if (mine.hit['R']) s.ghostTurn++;
  if (way && turns) s.ghostTurn += way;
  else if (way) step(-way);
}

void Game::buildMode(float dt, const Input& mine, bool press, bool pressR) {
  using S = Survival;
  S& s = *surv;
  ghostOn = false;
  ghostWhy.clear();
  prompt.clear();
  if (pressR || s.inCave) {
    s.building = -1;
    return;
  }
  const BuildPlan& plan = PIECES[s.building];
  const std::string no = missing(s, plan);
  if (plan.shape == S::S_FIRE) {
    const float* h = beach.stateAt(18);
    ghostWhy = no.empty() ? (h[3] == 1 ? "" : "Look at dry ground") : no;
    if (press && no.empty() && h[3] == 1 && beach.stateAt(22)[0] < 6) {
      const planet::D3 q = W.chart.dir(h[0], h[2]);
      payFor(s, plan);
      use(CAMPFIRE, true, dt);
      s.fires.push_back({ q, float(h[1] + W.datum), 600 });
      s.building = -1;
    } else if (press) tell(no.empty() ? "Look at dry ground near you." : no.c_str(), 2);
    return;
  }
  // a fence or a post by a house takes its grid, else it stands free
  bool free_ = standsFree(plan.shape);
  if (plan.shape == S::B_FENCE || plan.shape == S::B_POST) {
    const Vec3 to = aimPoint();
    free_ = true;
    for (const S::Piece& q : s.pieces) {
      Vec3 c;
      float turn;
      pieceAt(s.houses[q.house], q, c, turn);
      if (q.group() == S::Piece::FLOORS && std::hypot(c.x - to.x, c.z - to.z) < 2.4f) free_ = false;
    }
  }
  ghostOn = true;
  ghostThing.shape = 0;
  const char* why = "";
  if (free_) ghostThing = placed(plan.shape, ghostFits, why);
  else ghost = snapped(plan.shape, ghostHouse, ghostNew, ghostFits, why);
  ghostWhy = why;
  if (!no.empty()) {
    ghostFits = false;
    if (ghostWhy.empty()) ghostWhy = no;
  }
  if (!press) return;
  if (!ghostFits) {
    tell(ghostWhy.c_str(), 2);
    return;
  }
  if (free_) {
    s.things.push_back(ghostThing);
    if (lampOf(plan.shape)) s.things.back().how = 1;
  }
  else {
    if (ghostNew) s.houses.push_back(ghostHouse);
    s.pieces.push_back(ghost);
  }
  payFor(s, plan);
  sound.chop = 0.7f * loud();
  sound.thud = 0.6f * loud();
  jerk(0.05f);
  ghostOn = false;  // the next one is looked for in the next frame
}

// everything built that is to be seen: pieces, things, what is coming down, and the ghost
std::vector<Game::Shown> Game::buildShown() {
  using S = Survival;
  const S& s = *surv;
  std::vector<Shown> out;
  auto piece = [&](const S::House& h, const S::Piece& p, float glow) {
    Vec3 c;
    float turn;
    pieceAt(h, p, c, turn);
    out.push_back({ c, upright({ 0, 1, 0 }, { std::sin(turn), 0, std::cos(turn) }), p.shape,
                    float(p.i * 7 + p.j * 13 + p.k * 5 + p.side * 3 + 40), p.open ? 1.f : 0.f, glow });
  };
  auto thing = [&](const S::Thing& t, float glow) {
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    float pose = t.shape == S::B_CHEST && s.openChest == thingKey(t) ? 1.f : t.shape >= S::H_CHAIR ? homePose(t) : 0.f;  // its lid
    if (t.shape == S::B_RACK)  // how dry the hide is
      if (const auto r = s.racks.find(thingKey(t)); r != s.racks.end())
        pose = r->second.hides ? std::min(1.f, r->second.t / RACK_TIME) : r->second.leather ? 1.f : 0.f;
    out.push_back({ c, upright({ 0, 1, 0 }, { std::sin(turn), 0, std::cos(turn) }), t.shape,
                    float(std::fmod(std::fabs(t.n.x) * 9137.0, 97.0)), pose,
                    glow < 0                     ? glow
                    : t.shape == S::B_WALLTORCH ? 1.f
                    : t.shape == S::B_FURNACE   ? stationGlow(c)
                    : t.shape >= S::H_CHAIR     ? homeGlow(t)
                                                 : 0.f,
                    t.shape == S::H_COOKPOT ? 0.68f : 1.f });
  };
  for (const S::Piece& p : s.pieces) {
    piece(s.houses[p.house], p, 0);
    const Shown top = out.back();
    for (int n = courses(*this, p); n > 0; n--) {
      out.push_back(top);
      out.back().p.y -= 1.15f * n;
    }
  }
  for (const S::Thing& t : s.things) {
    // small things only near you: farther off they are less than a dot
    const S::Home_* h = S::homeOf(t.shape);
    if (h && h->hx * h->hy * h->hz < 0.03f && leng(add(localOf(t.n, t.y), eye, -1)) > 45) continue;
    thing(t, 0);
  }
  homeShown(out);
  for (const S::Fall& f : s.falls)
    if (f.thing) thing(f.t, 0);
    else piece(s.houses[f.p.house], f.p, 0);
  if (ghostOn && s.building >= 0) {
    const float glow = ghostFits ? -1.f : -2.f;
    if (ghostThing.shape) thing(ghostThing, glow);
    else piece(ghostHouse, ghost, glow);
  }
  return out;
}

// ---- shelter, warmth

bool Game::nearThing(int shape, float r) const {
  for (const Survival::Thing& t : surv->things) {
    if (t.shape != shape) continue;
    Vec3 c;
    float turn;
    thingAt(t, c, turn);
    if (std::hypot(c.x - eye.x, c.y + 0.5f - eye.y, c.z - eye.z) < r) return true;
  }
  return false;
}

float Game::shelterHere() {
  using S = Survival;
  if (!surv) return 0;
  const S& s = *surv;
  if (s.inCave) return 0.8f;
  const float feet = eye.y - 1.6f;
  float roof = 0;
  for (const S::Piece& p : s.pieces) {
    if (p.group() != S::Piece::ROOFS && p.group() != S::Piece::FLOORS) continue;
    Vec3 c;
    float turn, u, v;
    pieceAt(s.houses[p.house], p, c, turn);
    inAxes(c, turn, eye, u, v);
    if (std::fabs(u) < 1.55f && std::fabs(v) < 1.55f && c.y > feet + 1.5f && c.y < feet + 9) roof = 0.6f;
  }
  for (const S::Thing& t : s.things) {
    const float much = t.shape == S::B_DEBRIS ? 0.85f : t.shape == S::B_LEANTO ? 0.7f : t.shape == S::B_TARP ? 0.6f : 0;
    if (much <= roof) continue;
    Vec3 c;
    float turn, u, v;
    thingAt(t, c, turn);
    inAxes(c, turn, eye, u, v);
    const BuildBox b = boxOf(t.shape);
    if (std::fabs(u) < b.hx + 0.2f && std::fabs(v) < b.hz + 0.2f && std::fabs(c.y - feet) < 1) roof = much;
  }
  // walls round you, felt along four ways at the height of the chest
  int walls = 0;
  for (int k = 0; k < 4 && !solids.empty(); k++) {
    const Vec3 d{ std::sin(yaw + k * 1.5708f), 0, std::cos(yaw + k * 1.5708f) };
    for (float l = 0.3f; l < 6; l += 0.15f)
      if (inSolid(solids, { eye.x + d.x * l, feet + 0.8f, eye.z + d.z * l })) {
        walls++;
        break;
      }
  }
  return roof > 0 ? std::min(1.f, roof + 0.1f * walls) : 0.08f * walls;
}

void Game::buildTick(float dt) {
  using S = Survival;
  S& s = *surv;
  for (S::Fall& f : s.falls) {
    if ((f.in -= dt) > 0) continue;
    Vec3 at;
    float turn;
    if (f.thing) thingAt(f.t, at, turn);
    else pieceAt(s.houses[f.p.house], f.p, at, turn);
    dust(s, add(at, { 0, 0.8f, 0 }));
    const std::string got = giveBack(s, f.thing ? f.t.shape : f.p.shape, 0.5f);
    if (!got.empty()) tell(("It comes down   " + got).c_str(), 2);
    sound.thud = 0.8f * loud();
    jerk(0.1f);
  }
  std::erase_if(s.falls, [](const S::Fall& f) { return f.in <= 0; });
  // warmth: nights and rain outside take it slowly; fire, torch and a roof give it back
  const float shelter = shelterHere();
  beach.indoors = shelter > 0.7f && !s.inCave;
  bool fire = false;
  for (const S::Fire& f : s.fires) {
    const Vec3 p = localOf(f.n, f.y);
    fire = fire || f.left > 0 && std::hypot(p.x - eye.x, p.y - eye.y + 1, p.z - eye.z) < 4;
  }
  fire = fire || homeWarm;
  const bool night = std::sin(sunAngle) < 0.02f, rain = sky.rain > 0.1f, dry = shelter >= 0.5f;
  const float was = s.warmth, cold = (night ? dt / 600 * (1 - shelter) : 0) + (rain && !dry ? dt / 480 : 0);
  if (fire) s.warmth += dt / 45;
  else if (dry) s.warmth += dt / 120 * (night && !s.inCave && openWindows() ? 0.25f : 1.f);  // the cold comes in by an open window
  else if (cold > 0) s.warmth -= (s.lit() ? 0.3f * cold : cold) * (s.rested > 0 ? 0.5f : 1.f);
  else s.warmth += dt / 200;
  s.warmth = std::clamp(s.warmth, 0.f, 1.f);
  if (was >= 0.5f && s.warmth < 0.5f) tell("You are getting cold. A fire, a torch or a roof will help.", 5);
  // chilled through you get hungry sooner; under a roof you rest, on a bed's side better
  if (s.warmth < 0.15f) s.food = std::max(0.f, s.food - dt / 1500);
  else if (dry && !s.inCave && s.food > 0.2f && s.drink > 0.2f)
    s.health = std::min(1.f, s.health + dt / (seat >= 0 || nearThing(S::H_PLANKBED, 2.5f) ? 60 : nearThing(S::B_BED, 2.5f) ? 90 : 220));
}

// ---- on the screen: warmth when it is not full, and the strip of what can be built

void Game::buildHud(int w, int h) {
  const Survival& s = *surv;
  if (s.warmth < 0.98f) {
    const float x = 16, y = h - 104.f;
    ui.chip(x - 8, y - 5, 228, 22, 0.5f);
    ui.text(x, y - 2, "Warmth", 0.86f, 0.88f, 0.86f, 0.9f);
    ui.rect(x + 58, y + 4, 150, 6, 0, 0, 0, 0.5f);
    ui.rect(x + 58, y + 4, 150 * s.warmth, 6, 0.90f, 0.52f, 0.22f, 0.95f);
  }
  if (s.rested > 0) {
    const std::string t = "Rested   " + std::to_string(int(s.rested / 60) + 1) + " min";
    const float y = h - (s.warmth < 0.98f ? 134.f : 104.f);
    ui.chip(8, y - 5, ui.textW(t.c_str()) + 20.f, 22, 0.5f);
    ui.text(16, y - 2, t.c_str(), 1, 0.86f, 0.55f, 0.95f);
  }
  if (s.building < 0) return;
  const BuildPlan& now = PIECES[s.building];
  const float tall = ui.lineH + 8.f, gap = 5;
  // a row of chips in the middle of the screen; on: which of them is chosen
  auto row = [&](const std::vector<std::string>& words, int on, float y) {
    float all = -gap;
    for (const std::string& t : words) all += ui.textW(t.c_str()) + 16.f + gap;
    float x = (w - all) / 2;
    for (size_t i = 0; i < words.size(); i++) {
      const float l = ui.textW(words[i].c_str()) + 16.f;
      const bool here = (int)i == on;
      ui.chip(x, y, l, tall, here ? 0.9f : 0.45f);
      ui.text(x + 8, y + 4, words[i].c_str(), 1, here ? 0.90f : 0.96f, here ? 0.62f : 0.96f, here ? 1.f : 0.75f);
      x += l + gap;
    }
  };
  const float y0 = h - 4 * (tall + gap) - 82;
  std::vector<std::string> tabs, names;
  for (int t = 0; t < BUILD_TABS; t++) tabs.push_back(std::to_string(t + 1) + "  " + BUILD_TAB[t]);
  row(tabs, now.tab, y0);
  // of a long group only those round the chosen one
  int of = 0, at = 0;
  for (int i = 0; i < PIECE_KINDS; i++)
    if (PIECES[i].tab == now.tab) {
      if (i == s.building) at = of;
      of++;
    }
  const int shown = std::max(3, std::min(of, w / 150)), from = std::clamp(at - shown / 2, 0, std::max(0, of - shown));
  int n = 0;
  for (const BuildPlan& p : PIECES)
    if (p.tab == now.tab && n++ >= from && n <= from + shown) names.push_back(p.name);
  row(names, at - from, y0 + tall + gap);
  // the cost, what is missing in red
  std::vector<std::string> need;
  for (const Survival::Need& q : now.of)
    if (q.n) need.push_back(std::to_string(q.n) + " " + Survival::NAME[q.item] + "  (" + std::to_string(s.have[q.item]) + ")");
  float all = 0;
  for (const std::string& t : need) all += ui.textW(t.c_str()) + 18.f;
  all += ui.textW(now.what) + 12.f;
  float x = (w - all) / 2;
  const float y2 = y0 + 2 * (tall + gap);
  ui.chip(x - 8, y2, all + 16, tall, 0.55f);
  int k = 0;
  for (const Survival::Need& q : now.of) {
    if (!q.n) continue;
    const bool have = s.have[q.item] >= q.n;
    ui.text(x, y2 + 4, need[k].c_str(), 1, have ? 1.f : 0.42f, have ? 1.f : 0.36f);
    x += ui.textW(need[k++].c_str()) + 18.f;
  }
  ui.text(x + 4, y2 + 4, now.what, 0.72f, 0.76f, 0.74f);
  // why not, or what to do
  const bool good = ghostWhy.empty() && (ghostFits || now.shape == Survival::S_FIRE);
  const std::string line = good ? "LMB build    R or wheel turn    B or RMB done" : ghostWhy;
  const float y3 = y0 + 3 * (tall + gap), l = (float)ui.textW(line.c_str());
  ui.chip((w - l) / 2 - 10, y3, l + 20, tall, 0.55f);
  ui.text((w - l) / 2, y3 + 4, line.c_str(), good ? 0.62f : 1.f, good ? 0.95f : 0.55f, good ? 0.55f : 0.42f);
}
