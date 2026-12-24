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
    // for the house, and what is dried in it
    SAND,
    GLASS,
    CANVAS,
    SCRAP,
    JERKY,
    HERBS,
    ITEMS
  };

  static bool held(int item) { return item >= KNIFE && item <= ROD || item >= CLUB && item <= LANTERN; }

  static constexpr const char* NAME[ITEMS] = { "Stick",      "Stone",         "Flint",       "Fibre",        "Log",
                                               "Feather",    "Coal",          "Iron ore",      "Crystal",      "Raw meat",
                                               "Roast meat", "Arrow",         "Flint knife", "Carved spear", "Bow",
                                               "Stone axe",  "Stone pickaxe", "Torch",       "Fishing rod",
                                               "Clay",       "Copper ore",    "Charcoal",    "Copper bar",   "Iron bar",
                                               "Hide",       "Leather",       "Bone",        "Plank",        "Rope",
                                               "Nails",      "Club",          "Hammer",      "Copper axe",   "Copper pickaxe",
                                               "Iron knife", "Iron axe",      "Iron pickaxe", "Iron sword",  "Iron spear",
                                               "Crossbow",   "Lantern",       "Sand",        "Glass",       "Canvas",
                                               "Scrap metal", "Dried meat",   "Herbs" };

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
    S_CHIP,
    S_SPARK  // off the anvil. pose: under 1 a spark, 2 a puff of steam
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

  // what makes a house a home (shaders/home.glsl)
  enum Home {
    H_CHAIR = 400,
    H_BENCH,
    H_SHELF,
    H_TOOLRACK,
    H_CRATE,
    H_BARREL,
    H_SACK,
    H_BASKET,
    H_PLANKBED,
    H_HEARTH,
    H_CHIMNEY,
    H_HANGLAMP,
    H_CANDLE,
    H_COOKPOT,
    H_DRYLINE,
    H_SHUTTERS,
    H_GLASS,
    H_BEAM,
    H_MAT,
    H_HIDERUG,
    H_JUG,
    H_BOWL,
    H_CUPS,
    H_POT,
    H_CURTAIN,
    H_PANEL,
    H_FIGURE,
    H_FLOWERS,
    H_BUNDLE,
    H_DESK,
    H_MAPTABLE,
    H_SURVEYLAMP,
    H_CANVAS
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

  // where a thing is made. A JOB is carving that is asked for by the thing you do, not from the page
  enum Where { HANDS, BENCH, FURNACE, ANVIL, JOB };

  // needs a knife: it is carved. seconds: how long your hands are busy
  struct Recipe {
    int makes, n;
    Need of[4];
    bool carved;
    float seconds;
    const char* what;
    int where = HANDS;
  };

  // makes from PIECE on: a piece to be placed, PIECE and its shape
  static constexpr int FIREPLACE = 100, FLOOR = 101, WALL = 102, DOOR = 103, ROOF = 104, HANDLE = 300, NOTCH = 301, PIECE = 1000;

  // ---- the furnishings: one line for each, for the strip, the book, and where it may stand
  enum Where_ {
    ON_FLOOR,
    ON_WALL,
    ON_TOP,     // of a table or a shelf, or on the floor
    ON_CEILING,
    IN_WINDOW,
    AS_BEAM,    // under the ceiling, from wall to wall
    ON_HEARTH,  // a chimney goes on over the hearth
    IN_HEARTH,
    ON_EDGE     // a piece of the grid like a wall
  };

  struct Home_ {
    int shape, tab, where;  // tab: of the strip (survival_build.inc)
    float mid, hx, hy, hz;  // its box: the middle over its origin and half the sizes
    const char* name;
    Need of[3];
    const char* what;
  };

  static constexpr Home_ HOMES[] = {
    { H_CHAIR, 5, ON_FLOOR, 0.52f, 0.27f, 0.52f, 0.28f, "Chair", { { PLANK, 3 }, { STICK, 4 } }, "E: sit down and rest" },
    { H_BENCH, 5, ON_FLOOR, 0.23f, 0.74f, 0.23f, 0.22f, "Bench", { { LOG, 1 }, { STICK, 4 } }, "Half a trunk to sit on" },
    { H_PLANKBED, 5, ON_FLOOR, 0.35f, 0.64f, 0.35f, 1.08f, "Plank bed", { { PLANK, 6 }, { FIBRE, 10 }, { HIDE, 1 } },
      "With a blanket. You sleep and heal better" },
    { H_DESK, 5, ON_FLOOR, 0.50f, 0.66f, 0.50f, 0.34f, "Journal desk", { { PLANK, 6 }, { STICK, 4 } }, "Read the pages you found" },
    { H_MAPTABLE, 5, ON_FLOOR, 0.42f, 0.82f, 0.42f, 0.56f, "Map table", { { PLANK, 5 }, { LOG, 1 }, { FIBRE, 4 } },
      "The Survey's map: caves, camps and ruins near you" },
    { H_SHELF, 6, ON_WALL, -0.10f, 0.60f, 0.18f, 0.30f, "Shelf", { { PLANK, 2 }, { STICK, 4 } }, "On a wall. Shows what lies on it" },
    { H_TOOLRACK, 6, ON_WALL, 0, 0.70f, 0.32f, 0.16f, "Tool rack", { { PLANK, 2 }, { STICK, 4 } }, "Hang up to four tools" },
    { H_CRATE, 6, ON_FLOOR, 0.28f, 0.36f, 0.28f, 0.28f, "Open crate", { { PLANK, 4 } }, "A store you can see into" },
    { H_BARREL, 6, ON_FLOOR, 0.44f, 0.34f, 0.44f, 0.34f, "Barrel", { { PLANK, 5 }, { ROPE, 2 } }, "A store you can see into" },
    { H_SACK, 6, ON_FLOOR, 0.34f, 0.27f, 0.34f, 0.27f, "Sack", { { FIBRE, 8 } }, "A small store of woven fibre" },
    { H_BASKET, 6, ON_FLOOR, 0.27f, 0.27f, 0.27f, 0.27f, "Basket", { { FIBRE, 6 }, { STICK, 2 } }, "A small store you can see into" },
    { S_DRUM, 6, ON_FLOOR, 0.45f, 0.27f, 0.45f, 0.27f, "Survey drum", { { SCRAP, 2 } }, "Brought home from a ruin. A store" },
    { S_CRATE, 6, ON_FLOOR, 0.42f, 0.41f, 0.42f, 0.41f, "Survey crate", { { PLANK, 3 }, { SCRAP, 1 } }, "Brought home from a camp. A store" },
    { H_HEARTH, 7, ON_FLOOR, 0.70f, 0.78f, 0.70f, 0.36f, "Hearth", { { STONE, 16 }, { CLAY, 6 }, { LOG, 1 } },
      "A fire indoors. E lays logs on. Cooks and warms" },
    { H_CHIMNEY, 7, ON_HEARTH, 0.75f, 0.37f, 0.75f, 0.29f, "Chimney", { { STONE, 6 }, { CLAY, 2 } }, "On the hearth, length on length, out of the roof" },
    { H_COOKPOT, 7, IN_HEARTH, 0.20f, 0.17f, 0.20f, 0.17f, "Cooking pot", { { IRON_BAR, 2 } }, "Hangs in the hearth. Stew feeds more than roast meat" },
    { H_DRYLINE, 7, ON_WALL, -0.20f, 1.00f, 0.28f, 0.32f, "Drying line", { { STICK, 2 }, { ROPE, 1 } }, "On a wall. Meat and herbs dry on it" },
    { H_HANGLAMP, 7, ON_CEILING, -0.40f, 0.14f, 0.40f, 0.14f, "Hanging lantern", { { IRON_BAR, 1 }, { ROPE, 1 } }, "From a beam or an upper floor" },
    { H_CANDLE, 7, ON_TOP, 0.13f, 0.11f, 0.13f, 0.11f, "Candle", { { CLAY, 1 }, { FIBRE, 1 } }, "For a table, a shelf or the mantel" },
    { H_SURVEYLAMP, 7, ON_FLOOR, 0.80f, 0.30f, 0.80f, 0.30f, "Survey lamp", { { SCRAP, 3 }, { COPPER, 2 }, { GLASS, 1 } },
      "Their old lamp, mended with copper. The best light" },
    { H_SHUTTERS, 4, IN_WINDOW, 0, 0.60f, 0.50f, 0.14f, "Shutters", { { PLANK, 4 }, { NAILS, 2 } }, "On a window. E shuts them, the warmth stays in" },
    { H_GLASS, 4, IN_WINDOW, 0, 0.52f, 0.48f, 0.05f, "Glass window", { { GLASS, 4 }, { PLANK, 1 } }, "In a window. Glass is sand from the furnace" },
    { H_BEAM, 4, AS_BEAM, -0.12f, 1.50f, 0.12f, 0.12f, "Ceiling beam", { { LOG, 1 } }, "From wall to wall. Lanterns hang from it. R turns it" },
    { H_CURTAIN, 4, ON_EDGE, 1.15f, 1.50f, 1.15f, 0.14f, "Curtain", { { FIBRE, 14 }, { STICK, 3 } }, "Divides a room. E draws it" },
    { H_MAT, 8, ON_FLOOR, 0.02f, 0.90f, 0.04f, 0.60f, "Woven mat", { { FIBRE, 10 } }, "For the floor" },
    { H_HIDERUG, 8, ON_FLOOR, 0.02f, 0.62f, 0.05f, 0.80f, "Hide rug", { { HIDE, 2 } }, "Soft underfoot" },
    { H_JUG, 8, ON_TOP, 0.17f, 0.13f, 0.17f, 0.13f, "Jug", { { CLAY, 2 }, { CHARCOAL, 1 } }, "Clay, fired with charcoal" },
    { H_BOWL, 8, ON_TOP, 0.06f, 0.15f, 0.06f, 0.15f, "Bowl", { { CLAY, 1 }, { CHARCOAL, 1 } }, "Clay, fired with charcoal" },
    { H_CUPS, 8, ON_TOP, 0.07f, 0.16f, 0.07f, 0.12f, "Cups", { { CLAY, 1 }, { CHARCOAL, 1 } }, "Two of them" },
    { H_POT, 8, ON_FLOOR, 0.30f, 0.27f, 0.30f, 0.27f, "Big pot", { { CLAY, 4 }, { CHARCOAL, 1 } }, "Stands in a corner" },
    { H_PANEL, 8, ON_WALL, 0, 0.48f, 0.35f, 0.09f, "Carved panel", { { PLANK, 3 } }, "Hang it, take a knife, hold LMB and carve it" },
    { H_FIGURE, 8, ON_TOP, 0.17f, 0.10f, 0.17f, 0.10f, "Carved figure", { { LOG, 1 } }, "Set it down, take a knife, hold LMB and carve it" },
    { H_FLOWERS, 8, ON_TOP, 0.22f, 0.11f, 0.22f, 0.11f, "Dried flowers", { { CLAY, 1 }, { HERBS, 2 } }, "In a jar. Herbs grow among the ferns" },
    { H_BUNDLE, 8, ON_WALL, -0.18f, 0.17f, 0.26f, 0.16f, "Herb bundle", { { HERBS, 3 }, { FIBRE, 1 } }, "Hung up on a wall" },
    { H_CANVAS, 8, ON_WALL, 0, 0.68f, 0.50f, 0.07f, "Survey canvas", { { CANVAS, 1 }, { STICK, 4 } }, "Tent cloth with their sign, framed" }
  };

  static constexpr int HOME_KINDS = sizeof(HOMES) / sizeof(HOMES[0]);

  static const Home_* homeOf(int shape) {
    for (const Home_& h : HOMES)
      if (h.shape == shape) return &h;
    return nullptr;
  }

  // things with a shelf or a lid that are opened with E
  static bool stores(int shape) {
    return shape == B_CHEST || shape == H_SHELF || shape >= H_CRATE && shape <= H_BASKET || shape == S_DRUM || shape == S_CRATE;
  }

  static constexpr int OWN = 34, RECIPES = OWN + HOME_KINDS;
  static constexpr Recipe OWN_BOOK[OWN] = {
    { KNIFE, 1, { { FLINT, 1 }, { STICK, 1 }, { FIBRE, 1 } }, false, 3, "Cuts reeds and game, carves wood" },
    { SPEAR, 1, { { STICK, 2 } }, true, 5, "Carved from a stick. LMB thrust, RMB throw" },
    { AXE, 1, { { STICK, 1 }, { STONE, 2 }, { FIBRE, 2 } }, false, 4, "Fells trees and splits logs" },
    { PICK, 1, { { STICK, 2 }, { STONE, 3 }, { FIBRE, 3 } }, false, 4, "Breaks rock, copper ore and coal" },
    { BOW, 1, { { STICK, 2 }, { FIBRE, 3 } }, true, 6, "Hold LMB to draw, let go to shoot" },
    { ARROW, 4, { { STICK, 2 }, { FLINT, 1 }, { FEATHER, 1 } }, true, 4, "Four of them" },
    { TORCH, 1, { { STICK, 1 }, { FIBRE, 2 } }, false, 2, "Light for the caves. Burns five minutes" },
    { TORCH, 3, { { STICK, 3 }, { COAL, 1 } }, false, 3, "Three, with coal" },
    { ROD, 1, { { STICK, 2 }, { FIBRE, 3 } }, true, 4, "LMB casts at the water, LMB again when it bites" },
    { FIREPLACE, 1, { { STICK, 4 }, { STONE, 4 } }, false, 0, "Roasts meat, gives light, turns logs into charcoal" },
    { FLOOR, 1, { { LOG, 3 } }, false, 0, "3 x 3 m. The first one sets the grid of the house" },
    { WALL, 1, { { LOG, 4 }, { FIBRE, 1 } }, false, 0, "Snaps to the edge of a floor" },
    { DOOR, 1, { { LOG, 3 }, { FIBRE, 1 } }, false, 0, "A wall with a way through" },
    { ROOF, 1, { { LOG, 2 }, { STICK, 4 }, { FIBRE, 2 } }, false, 0, "Snaps on top of walls" },
    // by hand
    { CLUB, 1, { { LOG, 1 } }, true, 6, "Carved from a log. Slow, and it hits hard" },
    { ROPE, 1, { { FIBRE, 3 } }, false, 3, "Twisted fibre: binds better tools" },
    { ARROW, 4, { { STICK, 2 }, { BONE, 1 }, { FEATHER, 1 } }, true, 4, "Four, with points of bone" },
    // the workbench
    { PLANK, 4, { { LOG, 1 } }, false, 3, "Split with an axe", BENCH },
    { HAMMER, 1, { { COPPER, 1 }, { STICK, 1 }, { ROPE, 1 } }, false, 5, "For the anvil, where iron is shaped", BENCH },
    { COPPER_AXE, 1, { { COPPER, 2 }, { STICK, 1 }, { ROPE, 1 } }, false, 6, "Fells faster than stone", BENCH },
    { COPPER_PICK, 1, { { COPPER, 2 }, { STICK, 2 }, { ROPE, 1 } }, false, 6, "Hard enough for iron ore", BENCH },
    { CROSSBOW, 1, { { PLANK, 3 }, { IRON_BAR, 1 }, { ROPE, 2 } }, false, 8, "Hold LMB to span, let go to shoot. Arrows", BENCH },
    // the furnace: these are not made here, you feed it by hand
    { COPPER, 1, { { COPPER_ORE, 2 }, { CHARCOAL, 1 } }, false, 18, "Green ore of the first chambers", FURNACE },
    { IRON_BAR, 1, { { IRON, 2 }, { CHARCOAL, 2 } }, false, 25, "Ore of the deep", FURNACE },
    { GLASS, 1, { { SAND, 2 }, { CHARCOAL, 1 } }, false, 18, "Sand of the shore, melted. For windows", FURNACE },
    // the anvil: the order is that of FORGE
    { IRON_KNIFE, 1, { { IRON_BAR, 1 } }, false, 0, "A quick blade that carves and cuts", ANVIL },
    { IRON_AXE, 1, { { IRON_BAR, 2 } }, false, 0, "The best for wood", ANVIL },
    { IRON_PICK, 1, { { IRON_BAR, 2 } }, false, 0, "Breaks any rock, fast", ANVIL },
    { SWORD, 1, { { IRON_BAR, 3 } }, false, 0, "Long reach and a heavy edge. Grip of leather", ANVIL },
    { IRON_SPEAR, 1, { { IRON_BAR, 1 } }, false, 0, "The longest reach. Thrust or throw", ANVIL },
    { NAILS, 8, { { IRON_BAR, 1 } }, false, 0, "For building", ANVIL },
    { LANTERN, 1, { { IRON_BAR, 1 }, { COPPER, 1 } }, false, 0, "A steady light that burns charcoal", ANVIL },
    // carved when the moment has come
    { HANDLE, 1, {}, true, 0, "A handle for what you forged", JOB },
    { NOTCH, 1, {}, true, 0, "Notches in the grip", JOB }
  };

  // all of them, the furnishings last
  struct Book {
    Recipe r[RECIPES];
    constexpr const Recipe& operator[](int i) const { return r[i]; }
    const Recipe* begin() const { return r; }
    const Recipe* end() const { return r + RECIPES; }
  };

  static const Book BOOK;

  // what the furnace makes of it
  static int smelted(int ore) { return ore == IRON ? IRON_BAR : ore == SAND ? GLASS : COPPER; }

  // what the anvil shapes: the bar that lies on it is M_HOTBAR, shape its number here. fit: what the handle wants
  struct Forged {
    int item, blows;
    Need fit[2];
  };

  static constexpr int SHAPES = 7;
  static constexpr Forged FORGE[SHAPES] = {
    { IRON_KNIFE, 10, { { STICK, 1 }, { FIBRE, 1 } } }, { IRON_AXE, 14, { { STICK, 1 }, { ROPE, 1 } } },
    { IRON_PICK, 14, { { STICK, 2 }, { ROPE, 1 } } },    { SWORD, 22, { { STICK, 1 }, { LEATHER, 1 } } },
    { IRON_SPEAR, 12, { { STICK, 2 }, { ROPE, 1 } } },   { NAILS, 8, {} },
    { LANTERN, 16, {} }
  };

  static int forgedShape(int item) {
    for (int i = 0; i < SHAPES; i++)
      if (FORGE[i].item == item) return i;
    return -1;
  }

  // what a thing does in the hand. damage: in points, a deer has about 100. time: of one blow. mine: what rock it opens,
  // 1 copper and coal, 2 iron. chop: how much one blow of it counts in wood
  struct Tool {
    int item;
    float damage, reach, time;
    int mine;
    float chop;
  };

  static Tool tool(int item) {
    static constexpr Tool T[] = {
      { KNIFE, 12, 1.7f, 0.38f, 0, 0 },      { SPEAR, 30, 2.9f, 0.55f, 0, 0 },       { AXE, 20, 2.2f, 0.62f, 0, 1 },
      { PICK, 16, 2.2f, 0.65f, 1, 0 },       { ROD, 2, 2.0f, 0.55f, 0, 0 },          { CLUB, 18, 2.1f, 0.65f, 0, 0 },
      { HAMMER, 16, 2.2f, 0.60f, 0, 0 },     { COPPER_AXE, 28, 2.2f, 0.56f, 0, 1.5f }, { COPPER_PICK, 22, 2.2f, 0.58f, 2, 0 },
      { IRON_KNIFE, 22, 1.8f, 0.32f, 0, 0 }, { IRON_AXE, 40, 2.3f, 0.50f, 0, 2.2f }, { IRON_PICK, 30, 2.3f, 0.50f, 3, 0 },
      { SWORD, 45, 2.5f, 0.48f, 0, 0 },      { IRON_SPEAR, 48, 3.1f, 0.52f, 0, 0 }
    };
    for (const Tool& t : T)
      if (t.item == item) return t;
    return { item, 4, 2.0f, 0.55f, 0, 0 };  // a bare fist, a torch, a bow held near
  }

  static const char* nameOf(int item) {
    if (item >= PIECE) {
      const Home_* h = homeOf(item - PIECE);
      return h ? h->name : "";
    }
    return item == HANDLE ? "handle" : item == NOTCH ? "notches" : NAME[item];
  }

  // the thing that shows an item in the hands or on the ground
  static int shapeOf(int item) {
    static constexpr int FIRST[ROD + 1] = { S_STICK, S_ROCK, S_FLINT, S_FIBRE, S_LOG, S_FEATHER, M_COAL, M_IRON_ORE, S_ROCK,
                                            S_MEAT,  S_MEAT, S_ARROW, M_KNIFE, S_SPEAR, S_BOW,   M_AXE,  M_PICK,     S_TORCH,
                                            S_ROD };
    if (item <= ROD) return FIRST[item];
    if (item >= SAND) {
      static constexpr int LAST[ITEMS - SAND] = { H_SACK, H_GLASS, H_CANVAS, S_DRUM, H_DRYLINE, H_BUNDLE };
      return LAST[item - SAND];
    }
    if (item >= CLUB) return M_CLUB + item - CLUB;
    static constexpr int THEN[CLUB - ROD - 1] = { M_CLAY,       M_COPPER_ORE, M_CHARCOAL, M_COPPER_BAR, M_IRON_BAR, A_HIDE,
                                                  M_LEATHER,    M_BONE,       M_PLANK,    M_ROPE,       M_NAILS };
    return THEN[item - ROD - 1];
  }

  int have[ITEMS] = {};
  int hand = -1;  // what you hold, -1: nothing
  bool creative = false;  // the cheat: have is full, and what is your own waits in bag
  int bag[ITEMS] = {};
  float safeFor = 0;  // nothing hurts for so long after it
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
      // a way in wants a hillside to open out of
      double score = good;
      if (want == CAVE) {
        float to[2], h;
        slope(n, to, h);
        score = good * (0.15 + std::min(1.0, std::hypot(to[0], to[1]) / 0.28));
        if (score <= best) continue;
      }
      best = score;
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
      for (int k = 0; k < 7; k++)
        add(S_ROCK, (k & 1 ? 1 : -1) * (3.0 + 3.2 * r(k)), 2.4 + 4.0 * r(k + 10), 6.28 * r(k + 20), 0.8 + 1.6 * r(k + 30), 0.06);
      for (int k = 0; k < 6; k++)
        add(S_FERN, (k & 1 ? 1 : -1) * (3.2 + 3.0 * r(k + 40)), 0.6 + 4.2 * r(k + 50), 6.28 * r(k + 60), 0.7 + 0.7 * r(k + 70),
            0.03);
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
      const double q = planet::dot(d, d) * planet::R * planet::R, r = s.what == RUIN ? 6.5 : s.what == CAVE ? 8.0 : 5.0;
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

    // it carries nothing
    static bool weak(int shape) { return shape == B_FENCE || shape == B_HALFWALL || shape == H_CURTAIN; }

    static bool door(int shape) {
      return shape == S_DOOR || shape == B_WATTLEDOOR || shape == B_PLANKDOOR || shape == B_STONEDOOR || shape == H_CURTAIN;
    }
  };

  // what stands free of any grid, where you put it: shelters, stations, furniture, fences in the open
  struct Thing {
    int shape = 0;
    planet::D3 n;
    float y = 0, turn = 0;
    // of furnishings. how: shutters open, a lamp lit, how far the knife has come. a, b, t: pattern; logs; what hangs or cooks
    // there, how much of it, for how long. hold: the tools on a rack
    float how = 0;
    int a = 0, b = 0;
    float t = 0;
    int hold[4] = { -1, -1, -1, -1 };
    float eased = -1;  // how, as it is drawn: it swings there

    bool marked() const { return how != 0 || a || b || t != 0 || hold[0] >= 0 || hold[1] >= 0 || hold[2] >= 0 || hold[3] >= 0; }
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
  float rested = 0;  // seconds the good of an evening by your own hearth still lasts
  float restT = 0;   // how long you have been sitting there
  float warmth = 1;  // night and rain outside take it, fire, torch and a roof give it back

  // ---- fires you made: where, and for how long they burn
  struct Fire {
    planet::D3 n;
    float y = 0, left = 0;
    int logs = 0, coal = 0;  // logs turning into charcoal, and the charcoal that waits
    float cook = 0;
  };

  std::vector<Fire> fires;

  // ---- what goes on at the stations (survival_forge.inc). A station is a piece you built; its key is where it stands
  struct Furnace {
    int ore = -1, ores = 0, fuel = 0, out = -1, outs = 0;
    float burn = 0, heat = 0, done = 0;  // burn: seconds left of the coal in the fire. heat, done: 0 to 1
  };

  struct Rack {
    int hides = 0, leather = 0;
    float t = 0;
  };

  struct Work {  // what lies on the anvil, or waits for its handle
    int shape = -1;  // in FORGE, -1: nothing
    float progress = 0, heat = 0;
    uint64_t anvil = 0, fire = 0;  // fire: the furnace it is heating in
    float fireT = 0, quench = 0;
  };

  struct Spark {
    Vec3 p, v;
    float age = 0, life = 0.5f;
    bool steam = false;
  };

  static constexpr float ANVIL_TOP = 0.751f, HEARTH = 0.45f;  // how high the bar lies over the floor, at anvil and furnace

  std::map<uint64_t, Furnace> furnaces;
  std::map<uint64_t, Rack> racks;
  std::map<uint64_t, std::array<int, ITEMS>> chests;
  Work work;
  std::vector<Spark> sparks;
  uint64_t openChest = 0;
  int pages = 0, goal = 0, forged = 0;
  int notch[ITEMS] = {}, notching = -1;
  float lanternLeft = 0, clayIn = 0;
  planet::D3 bed{ 0, 0, 0 };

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

  bool freeLeft() const { return inCave && hand != BOW && hand != CROSSBOW && making < 0; }

  // the lantern is taken before the torch: in your hand, or by itself in a cave
  bool lantern() const {
    return have[LANTERN] > 0 && (lanternLeft > 0 || have[CHARCOAL] > 0) && (hand == LANTERN || freeLeft() && hand != TORCH);
  }

  // a torch burns in your left hand: when you chose it, and in a cave beside any tool that needs only the right one
  bool lit() const { return !lantern() && have[TORCH] > 0 && (hand == TORCH || freeLeft()); }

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
  static constexpr int CAVES = 2;  // raised when caves are made differently

  bool knife() const { return have[KNIFE] > 0 || have[IRON_KNIFE] > 0; }

  bool anyAxe() const { return have[AXE] > 0 || have[COPPER_AXE] > 0 || have[IRON_AXE] > 0; }

  bool has(const Need* of, int count) const {
    for (int i = 0; i < count; i++)
      if (of[i].n && have[of[i].item] < of[i].n) return false;
    return true;
  }

  bool can(const Recipe& r) const {
    if (!has(r.of, 4)) return false;
    if (r.makes == PLANK && !anyAxe()) return false;
    if (r.where == ANVIL && !have[HAMMER]) return false;
    return !r.carved || knife();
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
      if (const int own = creative ? bag[i] : have[i]) fprintf(h, "have %d %d\n", i, own);
    for (const House& o : houses) fprintf(h, "house %.12g %.12g %.12g %g %g\n", o.n.x, o.n.y, o.n.z, o.y, o.turn);
    for (const Piece& p : pieces) fprintf(h, "piece %d %d %d %d %d %d\n", p.house, p.shape, p.i, p.j, p.k, p.side);
    for (const Fire& f : fires) fprintf(h, "fire %.12g %.12g %.12g %g %g\n", f.n.x, f.n.y, f.n.z, f.y, f.left);
    for (auto& [id, when] : taken) fprintf(h, "taken %llu %.0f\n", (unsigned long long)id, when);
    for (auto& [id, e] : digs) {
      fprintf(h, "dig %llu %d", (unsigned long long)id, (int)e.size());
      for (uint32_t v : e) fprintf(h, " %u", v);
      fprintf(h, "\n");
    }
    // newer keys come after all the old ones: an older game stops reading there and keeps the rest
    fprintf(h, "forge %g %d %d %d\n", lanternLeft, pages, goal, forged);
    if (planet::dot(bed, bed) > 0.5) fprintf(h, "bed %.12g %.12g %.12g\n", bed.x, bed.y, bed.z);
    for (int i = 0; i < ITEMS; i++)
      if (notch[i]) fprintf(h, "notch %d %d\n", i, notch[i]);
    for (size_t i = 0; i < fires.size(); i++)
      if (fires[i].logs || fires[i].coal)
        fprintf(h, "kiln %d %d %d %g\n", (int)i, fires[i].logs, fires[i].coal, fires[i].cook);
    for (auto& [id, o] : furnaces)
      fprintf(h, "furnace %llu %d %d %d %d %d %g %g %g\n", (unsigned long long)id, o.ore, o.ores, o.fuel, o.out, o.outs, o.burn,
              o.heat, o.done);
    for (auto& [id, o] : racks) fprintf(h, "rack %llu %d %d %g\n", (unsigned long long)id, o.hides, o.leather, o.t);
    for (auto& [id, o] : chests)
      for (int i = 0; i < ITEMS; i++)
        if (o[i]) fprintf(h, "chest %llu %d %d\n", (unsigned long long)id, i, o[i]);
    if (work.shape >= 0)
      fprintf(h, "work %d %g %g %llu\n", work.shape, work.progress, work.heat, (unsigned long long)work.anvil);
    for (const Thing& o : things)
      fprintf(h, "thing %d %.15g %.15g %.15g %.9g %.9g\n", o.shape, o.n.x, o.n.y, o.n.z, o.y, o.turn);
    for (size_t i = 0; i < pieces.size(); i++)
      if (pieces[i].half || pieces[i].open) fprintf(h, "state %d %d %d\n", (int)i, pieces[i].half, (int)pieces[i].open);
    fprintf(h, "warm %g\n", warmth);
    fprintf(h, "caves %d\n", CAVES);
    for (size_t i = 0; i < things.size(); i++)
      if (const Thing& o = things[i]; o.marked())
        fprintf(h, "home %d %g %d %d %g %d %d %d %d\n", (int)i, o.how, o.a, o.b, o.t, o.hold[0], o.hold[1], o.hold[2], o.hold[3]);
    if (rested > 0) fprintf(h, "rested %g\n", rested);
    if (fclose(h) == 0) MoveFileExW(t.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
  }

  bool load(const std::wstring& file) {
    FILE* h = _wfopen(file.c_str(), L"r");
    if (!h) return false;
    char k[32];
    int version = 0;
    bool good = fscanf(h, "%31s %d", k, &version) == 2 && !strcmp(k, "survival") && version == 1;
    int caves = 1;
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
      } else if (!strcmp(k, "caves")) {
        good = fscanf(h, "%d", &caves) == 1;
      } else if (!strcmp(k, "dig")) {
        good = fscanf(h, "%llu %d", &id, &n) == 2 && n >= 0 && n < 2000000;
        for (int i = 0; good && i < n; i++) {
          uint32_t e;
          good = fscanf(h, "%u", &e) == 1;
          if (good) digs[id].push_back(e);
        }
      } else if (!strcmp(k, "forge")) {
        good = fscanf(h, "%f %d %d %d", &lanternLeft, &pages, &goal, &forged) == 4;
      } else if (!strcmp(k, "bed")) {
        good = fscanf(h, "%lf %lf %lf", &bed.x, &bed.y, &bed.z) == 3;
      } else if (!strcmp(k, "notch")) {
        good = fscanf(h, "%d %d", &n, &v) == 2;
        if (good && n >= 0 && n < ITEMS) notch[n] = std::clamp(v, 0, 3);
      } else if (!strcmp(k, "kiln")) {
        Fire f;
        good = fscanf(h, "%d %d %d %f", &n, &f.logs, &f.coal, &f.cook) == 4;
        if (good && n >= 0 && n < (int)fires.size()) fires[n].logs = f.logs, fires[n].coal = f.coal, fires[n].cook = f.cook;
      } else if (!strcmp(k, "furnace")) {
        Furnace o;
        good = fscanf(h, "%llu %d %d %d %d %d %f %f %f", &id, &o.ore, &o.ores, &o.fuel, &o.out, &o.outs, &o.burn, &o.heat,
                      &o.done) == 9;
        if (good && o.ore >= -1 && o.ore < ITEMS && o.out >= -1 && o.out < ITEMS) furnaces[id] = o;
      } else if (!strcmp(k, "rack")) {
        Rack o;
        good = fscanf(h, "%llu %d %d %f", &id, &o.hides, &o.leather, &o.t) == 4;
        if (good) racks[id] = o;
      } else if (!strcmp(k, "chest")) {
        good = fscanf(h, "%llu %d %d", &id, &n, &v) == 3;
        if (good && n >= 0 && n < ITEMS) chests[id][n] = std::clamp(v, 0, 9999);
      } else if (!strcmp(k, "work")) {
        good = fscanf(h, "%d %f %f %llu", &work.shape, &work.progress, &work.heat, &id) == 4;
        work.anvil = id;
        if (!good || work.shape >= SHAPES) work = {};
      } else if (!strcmp(k, "thing")) {
        Thing o;
        good = fscanf(h, "%d %lf %lf %lf %f %f", &o.shape, &o.n.x, &o.n.y, &o.n.z, &o.y, &o.turn) == 6;
        if (good) things.push_back(o);
      } else if (!strcmp(k, "state")) {
        int half, open;
        good = fscanf(h, "%d %d %d", &n, &half, &open) == 3;
        if (good && n >= 0 && n < (int)pieces.size()) pieces[n].half = half, pieces[n].open = open != 0;
      } else if (!strcmp(k, "home")) {
        Thing o;
        good = fscanf(h, "%d %f %d %d %f %d %d %d %d", &n, &o.how, &o.a, &o.b, &o.t, &o.hold[0], &o.hold[1], &o.hold[2],
                      &o.hold[3]) == 9;
        if (good && n >= 0 && n < (int)things.size()) {
          Thing& t = things[n];
          t.how = std::clamp(o.how, 0.f, 1.f), t.a = std::clamp(o.a, 0, 99), t.b = std::clamp(o.b, 0, 99), t.t = o.t;
          for (int i = 0; i < 4; i++) t.hold[i] = o.hold[i] >= 0 && held(o.hold[i]) ? o.hold[i] : -1;
        }
      } else if (!strcmp(k, "rested")) good = fscanf(h, "%f", &rested) == 1;
      else if (!strcmp(k, "warm")) good = fscanf(h, "%f", &warmth) == 1;
      else break;
    }
    fclose(h);
    warmth = std::clamp(warmth, 0.f, 1.f);
    if (caves != CAVES) digs.clear();  // the caves have another shape now: what was dug in them would not fit
    health = std::clamp(health, 0.05f, 1.f);
    food = std::clamp(food, 0.f, 1.f);
    drink = std::clamp(drink, 0.f, 1.f);
    if (hand < 0 || !held(hand) || !have[hand]) hand = -1;
    return good;
  }
};

constexpr Survival::Book bookOf() {
  Survival::Book b{};
  for (int i = 0; i < Survival::OWN; i++) b.r[i] = Survival::OWN_BOOK[i];
  for (int i = 0; i < Survival::HOME_KINDS; i++) {
    const Survival::Home_& h = Survival::HOMES[i];
    Survival::Recipe& r = b.r[Survival::OWN + i];
    r = { Survival::PIECE + h.shape, 1, { h.of[0], h.of[1], h.of[2], {} }, false, 0, h.what, Survival::HANDS };
  }
  return b;
}

inline constexpr Survival::Book Survival::BOOK = bookOf();
