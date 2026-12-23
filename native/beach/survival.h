// What the survival game knows: what you carry and need, what lies about, what you built, the animals, what flies, the cave.
// The rules that use the player and the world are in survival.inc.
#pragma once
#include "cave.h"

struct Survival {
  // ---- what you can carry. The numbers are in the saves: new ones go to the end. held() says what is taken into the hand
  enum Item {
    STICK,
    STONE,
    FLINT,
    FIBRE,
    LOG,
    FEATHER,
    COAL,
    IRON,
    CRYSTAL,
    MEAT,
    ROAST,
    ARROW,
    KNIFE,
    SPEAR,
    BOW,
    AXE,
    PICK,
    TORCH,
    ROD,
    // out of the ground and the caves, and what the fire makes of it
    CLAY,
    COPPER_ORE,
    CHARCOAL,
    COPPER,
    IRON_BAR,
    // from animals
    HIDE,
    LEATHER,
    BONE,
    // for building
    PLANK,
    ROPE,
    NAILS,
    // better tools
    CLUB,
    HAMMER,
    COPPER_AXE,
    COPPER_PICK,
    IRON_KNIFE,
    IRON_AXE,
    IRON_PICK,
    SWORD,
    IRON_SPEAR,
    CROSSBOW,
    LANTERN,
    ITEMS
  };

  static bool held(int item) { return item >= KNIFE && item <= ROD || item >= CLUB && item < ITEMS; }

  static constexpr const char* NAME[ITEMS] = { "Stick",      "Stone",         "Flint",       "Fibre",        "Log",
                                               "Feather",    "Coal",          "Iron ore",      "Crystal",      "Raw meat",
                                               "Roast meat", "Arrow",         "Flint knife", "Carved spear", "Bow",
                                               "Stone axe",  "Stone pickaxe", "Torch",       "Fishing rod",
                                               "Clay",       "Copper ore",    "Charcoal",    "Copper bar",   "Iron bar",
                                               "Hide",       "Leather",       "Bone",        "Plank",        "Rope",
                                               "Nails",      "Club",          "Hammer",      "Copper axe",   "Copper pickaxe",
                                               "Iron knife", "Iron axe",      "Iron pickaxe", "Iron sword",  "Iron spear",
                                               "Crossbow",   "Lantern" };

  // the numbers of shaders/gear.glsl and life.glsl
  enum Shape {
    S_WALL,
    S_RUBBLE,
    S_DRUM,
    S_CRATE,
    S_TENT,
    S_PACK,
    S_RIFLE,
    S_STICK,
    S_LOGWALL,
    S_FLOOR,
    S_ROOF,
    S_DOOR,
    S_KNIFE,
    S_SPEAR,
    S_BOW,
    S_ARROW,
    S_AXE,
    S_PICK,
    S_TORCH,
    S_ROD,
    S_SONGBIRD,
    S_CROW,
    S_DUCK,
    S_TROUT,
    S_CARP,
    S_FEATHER,
    S_FLINT,
    S_FIBRE,
    S_MEAT,
    S_FIRE,
    S_ROCK,
    S_REEDS,
    S_FERN,
    S_LOG,
    S_STUMP,
    S_MOUTH,
    S_BLANK,
    S_CHIP
  };

  // construction (shaders/build.glsl): shelters, pieces of a house by what they are made of, things that stand in it
  enum Build {
    B_LEANTO = 100,  // sticks and fern against a pole, open to the front
    B_DEBRIS,        // a low hut under a heap of leaves
    B_TARP,          // a canvas over a rope
    B_FOUNDATION = 110,  // stone, 3 x 3
    B_PLANKFLOOR,
    B_WATTLE,       // wall of woven sticks
    B_WATTLEDOOR,
    B_PLANKWALL,
    B_PLANKWINDOW,
    B_PLANKDOOR,
    B_STONEWALL,
    B_STONEWINDOW,
    B_STONEDOOR,
    B_HALFWALL,
    B_STAIRS,
    B_THATCH,    // roof
    B_SHINGLES,  // roof
    B_GABLE,     // the triangle under a roof
    B_POST,
    B_FENCE,
    B_LOGWINDOW,
    B_WORKBENCH = 140,
    B_FURNACE,
    B_ANVIL,
    B_CHEST,
    B_BED,
    B_RACK,     // hides dry on it
    B_WALLTORCH,
    B_TABLE,
    B_STOOL
  };

  // the forge and what comes out of it (shaders/metal.glsl)
  enum Metal {
    M_CLUB = 200,
    M_HAMMER,
    M_COPPER_AXE,
    M_COPPER_PICK,
    M_IRON_KNIFE,
    M_IRON_AXE,
    M_IRON_PICK,
    M_SWORD,
    M_IRON_SPEAR,
    M_CROSSBOW,
    M_LANTERN,
    M_KNIFE,  // the flint and stone tools, made anew: they take the place of S_KNIFE, S_AXE, S_PICK
    M_AXE,
    M_PICK,
    M_TONGS = 220,
    M_HOTBAR,    // a bar on the anvil. pose: how far it has been hammered into its shape, plus 2 x what it becomes; glow: heat
    M_COPPER_ORE,
    M_IRON_ORE,
    M_COAL,
    M_CLAY,
    M_CHARCOAL,
    M_COPPER_BAR,
    M_IRON_BAR,
    M_NAILS,
    M_ROPE,
    M_PLANK,
    M_LEATHER,
    M_BONE,
    M_BOLT,
    M_PAGE  // a page of the survey's journal, under a stone
  };

  // animals of the land (shaders/beast.glsl). pose: the step, 0 to 1 a whole stride; 2 + it: a run; 4: grazing; 5: lies dead
  enum Beast { A_DEER = 300, A_STAG, A_HARE, A_BOAR, A_FOX, A_HIDE };

  struct Need {
    int item, n;
  };

  // needs a knife: it is carved. seconds: how long your hands are busy
  struct Recipe {
    int makes, n;
    Need of[4];
    bool carved;
    float seconds;
    const char* what;
  };

  static constexpr int FIREPLACE = 100, FLOOR = 101, WALL = 102, DOOR = 103, ROOF = 104;
  static constexpr int RECIPES = 14;
  static constexpr Recipe BOOK[RECIPES] = {
    { KNIFE, 1, { { FLINT, 1 }, { STICK, 1 }, { FIBRE, 1 } }, false, 3, "Cuts reeds and game, carves wood" },
    { SPEAR, 1, { { STICK, 2 } }, true, 5, "Carved from a stick. LMB thrust, RMB throw" },
    { AXE, 1, { { STICK, 1 }, { STONE, 2 }, { FIBRE, 2 } }, false, 4, "Fells trees and splits logs" },
    { PICK, 1, { { STICK, 2 }, { STONE, 3 }, { FIBRE, 3 } }, false, 4, "Breaks rock: dig in the caves" },
    { BOW, 1, { { STICK, 2 }, { FIBRE, 3 } }, true, 6, "Hold LMB to draw, let go to shoot" },
    { ARROW, 4, { { STICK, 2 }, { FLINT, 1 }, { FEATHER, 1 } }, true, 4, "Four of them" },
    { TORCH, 1, { { STICK, 1 }, { FIBRE, 2 } }, false, 2, "Light for the caves. Burns five minutes" },
    { TORCH, 3, { { STICK, 3 }, { COAL, 1 } }, false, 3, "Three, with coal" },
    { ROD, 1, { { STICK, 2 }, { FIBRE, 3 } }, true, 4, "LMB casts at the water, LMB again when it bites" },
    { FIREPLACE, 1, { { STICK, 4 }, { STONE, 4 } }, false, 0, "Look at dry ground. Roasts meat, gives light" },
    { FLOOR, 1, { { LOG, 3 } }, false, 0, "3 x 3 m. The first one sets the grid of the house" },
    { WALL, 1, { { LOG, 4 }, { FIBRE, 1 } }, false, 0, "Snaps to the edge of a floor" },
    { DOOR, 1, { { LOG, 3 }, { FIBRE, 1 } }, false, 0, "A wall with a way through" },
    { ROOF, 1, { { LOG, 2 }, { STICK, 4 }, { FIBRE, 2 } }, false, 0, "Snaps on top of walls" }
  };

  int have[ITEMS] = {};
  int hand = -1;  // what you hold, -1: nothing
  float health = 1, food = 1, drink = 1, torchLeft = 300;
  double lived = 0;
  // where you were, for the next time
  planet::D3 at{ 0, 0, 0 };
  float atYaw = 0;

  // ---- what lies about: formulas say where, so only what you took has to be kept
  struct Find {
    int shape = -1;  // -1: nothing here
    planet::D3 n;
    float y = 0, turn = 0, size = 1, seed = 0;
    float lean[2] = {};  // slope of the ground
    uint64_t id = 0;
  };

  // squares of 3.1 m: sticks, stones, flint, reeds, ferns, logs, stumps
  static constexpr int SMALL = 1500;
  // squares of 131 m: old concrete, camps, the ways into caves
  static constexpr int LARGE = 36;

  enum Place { NOTHING, RUIN, CAMP, CAVE };

  struct Site {
    int what = NOTHING;
    planet::D3 n;
    float y = 0, turn = 0;
    uint32_t seed = 0;
    uint64_t id = 0;
    std::vector<Find> parts;
  };

  std::unordered_map<uint64_t, Find> finds;
  std::unordered_map<uint64_t, Site> sites;
  std::unordered_map<uint64_t, double> taken;  // when: plants grow again
  int budget = 0;  // squares that may still be worked out in this frame

  static double rnd(uint64_t id, uint32_t k) {
    uint32_t h = uint32_t(id) * 0x9e3779b9u + uint32_t(id >> 32) * 0x85ebca6bu + k * 0x27d4eb2fu + 77;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h / 4294967296.0;
  }

  static planet::D3 onFace(int face, double a, double b, int M) {
    const int ax = face >> 1;
    double c[3];
    c[ax] = face & 1 ? -1 : 1;
    c[(ax + 1) % 3] = std::tan((a / M * 2 - 1) * planet::PI / 4);
    c[(ax + 2) % 3] = std::tan((b / M * 2 - 1) * planet::PI / 4);
    return planet::unit({ c[0], c[1], c[2] });
  }

  // f(face, i, j) for all squares of such a grid within r metres of n
  template <class F>
  static void squares(planet::D3 n, int M, double r, F f) {
    const double v[3] = { n.x, n.y, n.z }, most = std::max({ std::fabs(n.x), std::fabs(n.y), std::fabs(n.z) }),
                 cell = planet::R * planet::PI / 2 / M;
    const int q = (int)std::ceil(r / cell * 1.25);
    for (int face = 0; face < 6; face++) {
      const int ax = face >> 1;
      const double w = face & 1 ? -v[ax] : v[ax];
      if (w < 0.97 * most) continue;
      auto at = [&](double x) { return (int)std::floor((std::atan(x / w) / (planet::PI / 4) * 0.5 + 0.5) * M); };
      const int ci = at(v[(ax + 1) % 3]), cj = at(v[(ax + 2) % 3]);
      for (int j = std::max(0, cj - q); j <= std::min(M - 1, cj + q); j++)
        for (int i = std::max(0, ci - q); i <= std::min(M - 1, ci + q); i++) f(face, i, j);
    }
  }

  static uint64_t name(int face, int i, int j, int kind) {
    return uint64_t(kind) << 48 | uint64_t(face) << 40 | uint64_t(i) << 20 | uint64_t(j);
  }

  static void slope(planet::D3 n, float to[2], float& y) {  // along the axes north and east of n
    const planet::D3 h = std::fabs(n.x) < 0.75 ? planet::D3{ 1, 0, 0 } : planet::D3{ 0, 0, 1 },
                     x = planet::unit(h - n * planet::dot(h, n)), z = planet::cross(x, n);
    const double e = 0.35;
    y = (float)planet::height(n);
    to[0] = float((planet::height(planet::unit(n + x * (e / planet::R))) - y) / e);
    to[1] = float((planet::height(planet::unit(n + z * (e / planet::R))) - y) / e);
  }

  static Find look(int face, int i, int j) {
    Find o;
    o.id = name(face, i, j, 1);
    const double a = rnd(o.id, 1), b = rnd(o.id, 2), q = rnd(o.id, 3);
    if (q > 0.62) return o;
    const planet::D3 n = onFace(face, i + 0.1 + 0.8 * a, j + 0.1 + 0.8 * b, SMALL);
    const double y = planet::height(n, true);
    if (y < -0.35 || y > 90) return o;
    const planet::Clime c = planet::clime(n);
    const double wood = planet::Wood::density(n, y), wet = planet::swamp(n, 99), k = rnd(o.id, 4);
    int s = -1;
    if (y < 0.55)
      s = wet > 0.4                                ? (k < 0.75 ? S_REEDS : -1)
          : planet::riverGate(n) > 0.5 && k < 0.30 ? S_REEDS
          : k > 0.90                               ? S_FLINT
          : k > 0.80                               ? S_ROCK
                                                   : -1;
    else if (c.cold > 0.6) s = k < 0.10 ? S_ROCK : k < 0.16 ? S_STICK : -1;
    else if (wood > 0.08)
      s = k < 0.17    ? S_STICK
          : k < 0.52  ? S_FERN
          : k < 0.565 ? S_LOG
          : k < 0.60  ? S_STUMP
          : k < 0.68  ? S_ROCK
          : k < 0.705 ? S_FLINT
                      : -1;
    else s = k < 0.05 ? S_STICK : k < 0.13 ? S_ROCK : k < 0.18 ? S_FLINT : k < 0.24 ? S_FERN : -1;
    if (s < 0) return o;
    slope(n, o.lean, o.y);
    if (std::hypot(o.lean[0], o.lean[1]) > (s == S_LOG || s == S_STUMP ? 0.45f : 0.8f)) return o;
    o.shape = s;
    o.n = n;
    o.turn = float(6.2831853 * rnd(o.id, 5));
    o.seed = float(1000 * rnd(o.id, 6));
    o.size = float(s == S_ROCK                   ? 0.55 + 0.6 * rnd(o.id, 7)
                   : s == S_REEDS || s == S_FERN ? 0.7 + 0.6 * rnd(o.id, 7)
                   : s == S_STICK                ? 0.85 + 0.3 * rnd(o.id, 7)
                                                 : 0.8 + 0.4 * rnd(o.id, 7));
    return o;
  }

  static Site plan(int face, int i, int j) {
    Site o;
    o.id = name(face, i, j, 2);
    o.seed = uint32_t(rnd(o.id, 90) * 1e6) + 1;
    const double q = rnd(o.id, 1);
    const int want = q < 0.42 ? CAVE : q < 0.66 ? RUIN : q < 0.84 ? CAMP : NOTHING;
    if (want == NOTHING) return o;
    double best = -1;
    for (int k = 0; k < 14; k++) {
      const planet::D3 n = onFace(face, i + 0.1 + 0.8 * rnd(o.id, 10 + k), j + 0.1 + 0.8 * rnd(o.id, 40 + k), LARGE);
      const double y = planet::height(n, true);
      if (y < (want == CAVE ? 2.2 : 1.6) || y > 90) continue;
      if (planet::swamp(n, 99) > 0.3) continue;
      const double g = planet::grade(n), good = want == CAVE ? (g < 0.10 || g > 0.9 ? 0 : 1 - std::fabs(g - 0.35)) : 1 - 6 * g;
      if (good <= std::max(best, 0.05)) continue;
      best = good;
      o.what = want;
      o.n = n;
    }
    if (o.what == NOTHING) return o;
    float lean[2];
    slope(o.n, lean, o.y);
    // a way in looks down the hill
    o.turn = want == CAVE ? std::atan2(-lean[0], -lean[1]) : float(6.2831853 * rnd(o.id, 91));
    const planet::D3 h = std::fabs(o.n.x) < 0.75 ? planet::D3{ 1, 0, 0 } : planet::D3{ 0, 0, 1 },
                     x = planet::unit(h - o.n * planet::dot(h, o.n)), z = planet::cross(x, o.n);
    int count = 0;
    auto add = [&](int shape, double a, double b, double turn, double size = 1, double sink = 0) {
      Find f;
      const double s = std::sin(o.turn), c = std::cos(o.turn), u = a * c + b * s, v = b * c - a * s;
      f.n = planet::unit(o.n + x * (u / planet::R) + z * (v / planet::R));
      slope(f.n, f.lean, f.y);
      f.y -= (float)sink;
      f.shape = shape;
      f.turn = float(o.turn + turn);
      f.size = (float)size;
      f.seed = float(1000 * rnd(o.id, 200 + count));
      f.id = o.id | uint64_t(++count) << 56;
      o.parts.push_back(f);
    };
    auto r = [&](int k) { return rnd(o.id, 100 + k); };
    if (o.what == CAVE) {
      add(S_MOUTH, 0, 0, 0, 1, 0.12);
      for (int k = 0; k < 5; k++)
        add(S_ROCK, (k & 1 ? 1 : -1) * (2.7 + 1.5 * r(k)), 1.2 + 2.4 * r(k + 10), 6.28 * r(k + 20), 1.4 + 1.8 * r(k + 30), 0.05);
    } else if (o.what == RUIN) {
      // what is left of a small hall, its rubble and what stood in it
      const int L = 2 + int(2.99 * r(0)), W = 2 + int(1.99 * r(1));
      for (int k = 0; k < 2 * (L + W); k++) {
        if (r(k + 2) < 0.38) continue;
        const bool side = k < 2 * L;
        const int m = side ? k / 2 : (k - 2 * L) / 2;
        const double s_ = k & 1 ? 1 : -1;
        if (side) add(S_WALL, (m - (L - 1) / 2.0) * 3.05, s_ * W * 1.52, 0, 1, 0.15);
        else add(S_WALL, s_ * L * 1.52, (m - (W - 1) / 2.0) * 3.05, 1.5708, 1, 0.15);
      }
      for (int k = 0; k < 4; k++)
        add(S_RUBBLE, (r(k + 30) - 0.5) * (L * 3 + 3), (r(k + 40) - 0.5) * (W * 3 + 3), 6.28 * r(k + 50), 0.7 + 0.5 * r(k + 60),
            0.05);
      for (int k = 0; k < 3; k++)
        add(S_DRUM, (r(k + 70) - 0.5) * L * 2.4, (r(k + 75) - 0.5) * W * 2.4, 6.28 * r(k + 80), 1, 0.02);
      add(S_CRATE, (r(85) - 0.5) * L * 2, (r(86) - 0.5) * W * 2, 6.28 * r(87), 1, 0.02);
    } else {
      add(S_TENT, 0, 0, 0, 1, 0.02);
      add(S_CRATE, 2.1, -0.6, 0.4, 1, 0.02);
      add(S_PACK, -1.9, 0.8, 2.2);
      add(S_RIFLE, 2.0, 1.3, 1.1);
      add(S_FIRE, 0.2, 3.4, 0);
      add(S_LOG, 1.9, 4.6, 0.3, 0.8);
      add(S_STICK, -1.0, 3.0, 1.0);
    }
    return o;
  }

  // the square, from the store; null: not yet, there are only so many new ones a frame
  const Find* findAt(int face, int i, int j) {
    const uint64_t id = name(face, i, j, 1);
    auto it = finds.find(id);
    if (it == finds.end()) {
      if (--budget < 0) return nullptr;
      if (finds.size() > 60000) finds.clear();
      it = finds.emplace(id, look(face, i, j)).first;
    }
    return it->second.shape < 0 ? nullptr : &it->second;
  }

  const Site& siteAt(int face, int i, int j) {
    const uint64_t id = name(face, i, j, 2);
    auto it = sites.find(id);
    if (it == sites.end()) it = sites.emplace(id, plan(face, i, j)).first;
    return it->second;
  }

  // no tree may stand where a ruin, a camp or the way into a cave is
  bool cleared(planet::D3 n) {
    bool in_ = false;
    squares(n, LARGE, 12, [&](int f, int i, int j) {
      const Site& s = siteAt(f, i, j);
      if (s.what == NOTHING) return;
      const planet::D3 d = n - s.n;
      const double q = planet::dot(d, d) * planet::R * planet::R, r = s.what == RUIN ? 6.5 : s.what == CAVE ? 5.5 : 5.0;
      in_ = in_ || q < r * r;
    });
    return in_;
  }

  // ---- what you built. A house has a grid: its first floor. Cells of 3 m, storeys of 2.7 m
  struct House {
    planet::D3 n;
    float y = 0, turn = 0;
  };

  // a piece on the grid of a house. group: what of a cell it takes, and so what excludes what
  struct Piece {
    int house = 0, shape = S_FLOOR, i = 0, j = 0, k = 0, side = 0;  // side: which edge; for roofs and stairs how it is turned
    int half = 0;       // half storeys up or down: foundations step along a slope, and what stands on them goes along
    bool open = false;  // a door

    enum { FLOORS, EDGES, ROOFS, GABLES, STAIRS, POSTS };

    bool operator==(const Piece& o) const {
      return house == o.house && i == o.i && j == o.j && k == o.k && group() == o.group() &&
             (group() != EDGES && group() != GABLES || side == o.side);
    }

    static int groupOf(int shape) {
      return shape == S_FLOOR || shape == B_FOUNDATION || shape == B_PLANKFLOOR ? FLOORS
             : shape == S_ROOF || shape == B_THATCH || shape == B_SHINGLES      ? ROOFS
             : shape == B_GABLE                                                 ? GABLES
             : shape == B_STAIRS                                                ? STAIRS
             : shape == B_POST                                                  ? POSTS
                                                                                : EDGES;
    }

    int group() const { return groupOf(shape); }

    static bool door(int shape) {
      return shape == S_DOOR || shape == B_WATTLEDOOR || shape == B_PLANKDOOR || shape == B_STONEDOOR;
    }
  };

  // what stands free of any grid, where you put it: shelters, stations, furniture, fences in the open
  struct Thing {
    int shape = 0;
    planet::D3 n;
    float y = 0, turn = 0;
  };

  // what has lost its hold comes down a little later
  struct Fall {
    bool thing = false;
    Piece p;
    Thing t;
    float in = 0;
  };

  static constexpr float WIDE = 3.0f, HIGH = 2.7f, SILL = 0.2f;  // SILL: the top of a floor, where walls stand
  std::vector<House> houses;
  std::vector<Piece> pieces;
  std::vector<Thing> things;
  std::vector<Fall> falls;
  int building = -1;  // index in PIECES (survival_build.inc), -1: not building
  int ghostTurn = 0, lastPiece = 1;
  float warmth = 1;  // night and rain outside take it, fire, torch and a roof give it back

  // ---- fires you made: where, and for how long they burn
  struct Fire {
    planet::D3 n;
    float y = 0, left = 0;
  };

  std::vector<Fire> fires;

  // ---- animals. Places in the chart, like the camera's
  struct Bird {
    Vec3 p, v, goal;
    int shape = S_CROW;

    enum { FLIES, SITS, FALLS, LIES } does = FLIES;

    float beat = 0, seed = 0, t = 0, spin = 0, yaw = 0, roll = 0;
  };

  struct Fish {
    Vec3 p, goal;
    int shape = S_TROUT;
    float yaw = 0, seed = 0, t = 0, speed = 0.3f, beat = 0, fear = 0;
    bool dead = false;
  };

  std::vector<Bird> birds;
  std::vector<Fish> fish;
  float birdIn = 0, fishIn = 0;

  // ---- what flies: spears and arrows, stuck where they hit; bits of rock in the cave; the float of the rod
  struct Shot {
    Vec3 p, v;
    int item = ARROW;
    bool stuck = false, cave = false;
    int bird = -1;
    float age = 0, seed = 0;
  };

  struct Lump {
    Vec3 p, v;
    int item = STONE;
    float size = 0.3f, seed = 0, age = 0, turn = 0, spin = 0;
    bool rests = false;
  };

  // carving: strokes of the knife, each takes one face off the stick (shaders/carve.glsl)
  static constexpr int STROKES = 18;
  static constexpr float STROKE = 0.42f, REACH = 0.38f;  // seconds, and the part of them that passes before the edge bites

  struct Chip {  // a shaving
    Vec3 p, v;
    float seed = 0, age = 0, turn = 0, spin = 0;
    bool rests = false;
  };

  std::vector<Chip> chips;
  std::vector<Shot> shots;
  std::vector<Lump> lumps;
  bool cast = false, bites = false;
  Vec3 bob, bobV;
  float biteIn = 0, biteFor = 0;

  // ---- the hands
  uint64_t chart = 0;  // the map of the ground all these places are on
  planet::Chart on;
  float swing = 0;  // 1 when a blow begins, falls to 0
  bool struck = false;
  float draw = 0;  // the bow

  // a torch burns in your left hand: when you chose it, and in a cave beside any tool that needs only the right one
  bool lit() const { return have[TORCH] > 0 && (hand == TORCH || inCave && hand != BOW && making < 0); }

  Vec3 chipAt, chipV;  // where the edge is, and which way it cuts
  int making = -1;  // index in BOOK
  float makeT = 0;
  bool wasL = false, wasR = false;
  float bob_ = 0;  // walking moves what you hold

  // ---- the cave
  cave::Cave cave_;
  std::thread digger;
  std::atomic<int> caveReady{ 0 };  // 0 none, 1 being made, 2 there
  uint64_t caveIs = 0;  // whose cave that is
  bool inCave = false;
  Vec3 caveEye;
  float caveFall = 0, dark = 0;  // dark: the change from one to the other
  std::map<uint64_t, std::vector<uint32_t>> digs;

  bool can(const Recipe& r) const {
    for (const Need& n : r.of)
      if (n.n && have[n.item] < n.n) return false;
    return !r.carved || have[KNIFE] > 0;
  }

  void pay(const Recipe& r) {
    for (const Need& n : r.of)
      if (n.n) have[n.item] -= n.n;
  }

  ~Survival() {
    if (digger.joinable()) digger.join();
  }

  // ---- kept as text: "key numbers"
  void save(const std::wstring& file) const {
    if (file.empty()) return;
    const std::wstring t = file + L".new";
    FILE* h = _wfopen(t.c_str(), L"w");
    if (!h) return;
    fprintf(h, "survival 1\nbody %g %g %g %g %.0f\nhand %d\n", health, food, drink, torchLeft, lived, hand);
    fprintf(h, "at %.12g %.12g %.12g %g\n", at.x, at.y, at.z, atYaw);
    for (int i = 0; i < ITEMS; i++)
      if (have[i]) fprintf(h, "have %d %d\n", i, have[i]);
    for (const House& o : houses) fprintf(h, "house %.12g %.12g %.12g %g %g\n", o.n.x, o.n.y, o.n.z, o.y, o.turn);
    for (const Piece& p : pieces) fprintf(h, "piece %d %d %d %d %d %d\n", p.house, p.shape, p.i, p.j, p.k, p.side);
    for (const Fire& f : fires) fprintf(h, "fire %.12g %.12g %.12g %g %g\n", f.n.x, f.n.y, f.n.z, f.y, f.left);
    for (auto& [id, when] : taken) fprintf(h, "taken %llu %.0f\n", (unsigned long long)id, when);
    for (auto& [id, e] : digs) {
      fprintf(h, "dig %llu %d", (unsigned long long)id, (int)e.size());
      for (uint32_t v : e) fprintf(h, " %u", v);
      fprintf(h, "\n");
    }
    // newer keys: after all the old ones
    for (const Thing& o : things)
      fprintf(h, "thing %d %.12g %.12g %.12g %g %g\n", o.shape, o.n.x, o.n.y, o.n.z, o.y, o.turn);
    for (size_t i = 0; i < pieces.size(); i++)
      if (pieces[i].half || pieces[i].open) fprintf(h, "state %d %d %d\n", (int)i, pieces[i].half, (int)pieces[i].open);
    fprintf(h, "warm %g\n", warmth);
    if (fclose(h) == 0) MoveFileExW(t.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
  }

  bool load(const std::wstring& file) {
    FILE* h = _wfopen(file.c_str(), L"r");
    if (!h) return false;
    char k[32];
    int version = 0;
    bool good = fscanf(h, "%31s %d", k, &version) == 2 && !strcmp(k, "survival") && version == 1;
    while (good && fscanf(h, "%31s", k) == 1) {
      unsigned long long id;
      int n, v;
      if (!strcmp(k, "body")) good = fscanf(h, "%f %f %f %f %lf", &health, &food, &drink, &torchLeft, &lived) == 5;
      else if (!strcmp(k, "at")) good = fscanf(h, "%lf %lf %lf %f", &at.x, &at.y, &at.z, &atYaw) == 4;
      else if (!strcmp(k, "hand")) good = fscanf(h, "%d", &hand) == 1;
      else if (!strcmp(k, "have")) {
        good = fscanf(h, "%d %d", &n, &v) == 2;
        if (good && n >= 0 && n < ITEMS) have[n] = std::clamp(v, 0, 9999);
      } else if (!strcmp(k, "house")) {
        House o;
        good = fscanf(h, "%lf %lf %lf %f %f", &o.n.x, &o.n.y, &o.n.z, &o.y, &o.turn) == 5;
        houses.push_back(o);
      } else if (!strcmp(k, "piece")) {
        Piece p;
        good = fscanf(h, "%d %d %d %d %d %d", &p.house, &p.shape, &p.i, &p.j, &p.k, &p.side) == 6;
        if (good && p.house >= 0 && p.house < (int)houses.size()) pieces.push_back(p);
      } else if (!strcmp(k, "fire")) {
        Fire f;
        good = fscanf(h, "%lf %lf %lf %f %f", &f.n.x, &f.n.y, &f.n.z, &f.y, &f.left) == 5;
        fires.push_back(f);
      } else if (!strcmp(k, "taken")) {
        double when;
        good = fscanf(h, "%llu %lf", &id, &when) == 2;
        taken[id] = when;
      } else if (!strcmp(k, "dig")) {
        good = fscanf(h, "%llu %d", &id, &n) == 2 && n >= 0 && n < 2000000;
        for (int i = 0; good && i < n; i++) {
          uint32_t e;
          good = fscanf(h, "%u", &e) == 1;
          if (good) digs[id].push_back(e);
        }
      } else if (!strcmp(k, "thing")) {
        Thing o;
        good = fscanf(h, "%d %lf %lf %lf %f %f", &o.shape, &o.n.x, &o.n.y, &o.n.z, &o.y, &o.turn) == 6;
        if (good) things.push_back(o);
      } else if (!strcmp(k, "state")) {
        int half, open;
        good = fscanf(h, "%d %d %d", &n, &half, &open) == 3;
        if (good && n >= 0 && n < (int)pieces.size()) pieces[n].half = half, pieces[n].open = open != 0;
      } else if (!strcmp(k, "warm")) good = fscanf(h, "%f", &warmth) == 1;
      else break;
    }
    fclose(h);
    warmth = std::clamp(warmth, 0.f, 1.f);
    health = std::clamp(health, 0.05f, 1.f);
    food = std::clamp(food, 0.f, 1.f);
    drink = std::clamp(drink, 0.f, 1.f);
    if (hand < 0 || !held(hand) || !have[hand]) hand = -1;
    return good;
  }
};
