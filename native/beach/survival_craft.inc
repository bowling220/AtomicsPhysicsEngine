// The crafting screen of the survival game (Tab, or E at a workbench or an anvil), and the chest: a board of planks, sticks, scrap
// and canvas (shaders/board.comp) with pictures of the things on it (shaders/icon.glsl). It only shows and asks: craft() in
// survival_play.inc is what makes things. Part of struct Game (game.h).

// ---- the shelves of the recipe book. A new thing gets a line in SHELVED, else it stands under Materials. A shelf with nothing on
// it is not shown. sign: the item, or from 100 on the piece, whose picture stands on its tab
enum Shelf { ALL, TOOLS, MATERIALS, BUILDING, LIGHT, CAMP, FURNITURE, STORAGE, DECOR, SHELVES };

static constexpr struct {
  const char* name;
  int sign;
} SHELF[SHELVES] = { { "Everything", Survival::HAMMER },
                     { "Tools and weapons", Survival::AXE },
                     { "Materials", Survival::ROPE },
                     { "Building", Survival::S_LOGWALL + 1000 },
                     { "Light and warmth", Survival::TORCH },
                     { "Food and camp", Survival::ROAST },
                     { "Furniture", Survival::H_CHAIR + 1000 },
                     { "Storage", Survival::B_CHEST },
                     { "Decor", Survival::H_JUG + 1000 } };

static constexpr struct {
  int makes, shelf;
} SHELVED[] = {
  { Survival::KNIFE, TOOLS },          { Survival::SPEAR, TOOLS },       { Survival::AXE, TOOLS },
  { Survival::PICK, TOOLS },           { Survival::BOW, TOOLS },         { Survival::ARROW, TOOLS },
  { Survival::CLUB, TOOLS },           { Survival::HAMMER, TOOLS },      { Survival::COPPER_AXE, TOOLS },
  { Survival::COPPER_PICK, TOOLS },    { Survival::CROSSBOW, TOOLS },    { Survival::IRON_KNIFE, TOOLS },
  { Survival::IRON_AXE, TOOLS },       { Survival::IRON_PICK, TOOLS },   { Survival::SWORD, TOOLS },
  { Survival::IRON_SPEAR, TOOLS },     { Survival::ROD, CAMP },          { Survival::TORCH, LIGHT },
  { Survival::LANTERN, LIGHT },        { Survival::FIREPLACE, LIGHT },   { Survival::FLOOR, BUILDING },
  { Survival::WALL, BUILDING },        { Survival::DOOR, BUILDING },     { Survival::ROOF, BUILDING },
};

static int shelfOf(int makes) {
  if (makes >= Survival::PIECE) {  // the furnishings: their group in the strip says it
    const int shape = makes - Survival::PIECE, i = planOf(shape);
    if (shape == Survival::H_COOKPOT || shape == Survival::H_DRYLINE) return CAMP;
    static constexpr int ON[BUILD_TABS] = { CAMP, BUILDING, BUILDING, BUILDING, BUILDING, FURNITURE, STORAGE, LIGHT, DECOR };
    return i < 0 ? DECOR : ON[PIECES[i].tab];
  }
  for (const auto& s : SHELVED)
    if (s.makes == makes) return s.shelf;
  return MATERIALS;
}

static const char* craftName(int makes) {
  static constexpr const char* BIG[] = { "Campfire", "Floor", "Wall", "Wall with a door", "Roof" };
  return makes >= Survival::FIREPLACE && makes <= Survival::ROOF ? BIG[makes - Survival::FIREPLACE] : Survival::nameOf(makes);
}

// ---- pictures

// how a thing is held for its picture. style: 0 as it seems best, 1 from corner to corner, 2 as it stands, 3 from high above.
// near: how close; along: which part of its length; turn: radians; thick: a long thin thing is drawn thicker than it is, below 0
// also the other way round; lift: for black things
struct Posed {
  int kind;
  float style, near_, along, turn, thick, lift;
};

static constexpr Posed POSED[] = {
  { Survival::S_STICK, 1, 1.35f, 0, 0.3f, 1.7f, 0 },
  { Survival::S_ROCK, 0, 1.2f, 0, 0, 1, 0 },
  { Survival::S_FLINT, 0, 1.25f, 0, 0, 1, 0.6f },
  { Survival::S_LOG, 1, 1.1f, 0, 0.3f, 1.4f, 0 },
  { Survival::M_NAILS, 0, 1.35f, 0, 0.35f, 1, 0.6f },
  { Survival::S_SPEAR, 1, 2.0f, 0.25f, 0.4f, 1.7f, 0 },
  { Survival::S_BOW, 1, 1.0f, 0, 0.35f, 1.8f, 0 },
  { Survival::S_ARROW, 1, 1.1f, 0, 0.4f, 2.0f, 0 },
  { Survival::S_TORCH, 1, 1.45f, 0.08f, 0.3f, 1.3f, 0 },
  { Survival::S_ROD, 1, 1.45f, 0, 0.4f, 2.6f, 0 },
  { Survival::S_FEATHER, 1, 1.0f, 0, 0.6f, 1.2f, 0 },
  { Survival::M_IRON_SPEAR, 1, 2.0f, 0.25f, 0.4f, 1.6f, 0 },
  { Survival::M_COAL, 2, 1.15f, 0, 0, 1, 0.25f },
  { Survival::M_CHARCOAL, 2, 1.2f, 0, 0, 1, 0.25f },
};

int Game::pictureOf(int kind, float seed, float pose, float glow) {
  auto& all = beach.crafting.things;
  for (int i = 0; i < (int)all.size(); i++)
    if (all[i][0] == float(kind) && all[i][1] == seed && all[i][2] == pose) return i;
  Posed p{ kind, 0, 1, 0, 0.35f, 1, 0 };
  if (kind < 200 && kind >= 100 || kind < Survival::S_KNIFE) p.turn = 0;
  for (const Posed& q : POSED)
    if (q.kind == kind) p = q;
  if ((int)all.size() >= Beach::Crafting::MANY) return 0;
  all.push_back({ float(kind), seed, pose, glow, p.style, p.near_, p.along, p.turn, std::fabs(p.thick), p.thick < 0 ? -1.f : 1.f, 0,
                  p.lift });
  return (int)all.size() - 1;
}

int Game::pictureOfItem(int item) {
  if (item == Sv::JERKY) return pictureOf(Sv::H_DRYLINE, 7, 36);
  if (item == Sv::CRYSTAL) return pictureOf(Sv::S_ROCK, 7, 5);
  if (item == Sv::MEAT || item == Sv::ROAST) return pictureOf(Sv::S_MEAT, 3, item == Sv::ROAST ? 1.f : 0.f);
  const int shape = Sv::shapeOf(item);
  return pictureOf(shape, 7, 0, shape == Sv::S_TORCH || shape == Sv::M_LANTERN ? 1.f : 0.f);
}

// a furnishing as it looks when it is in use
int Game::pictureOfPiece(int shape) {
  using S = Survival;
  const float pose = shape == S::H_PANEL || shape == S::H_FIGURE ? 0.99f
                     : shape == S::H_CRATE                       ? 1.7f
                     : shape == S::H_BASKET                      ? 5.6f
                     : shape == S::H_CHIMNEY                     ? 1.f
                     : shape == S::H_COOKPOT                     ? 0.7f
                     : shape == S::H_DRYLINE                     ? 14.f
                                                                 : 0.f;
  return pictureOf(shape, 7, pose, lampOf(shape) || shape == S::H_HEARTH ? 1.f : 0.f);
}

int Game::pictureOfRecipe(int i) {
  static constexpr int SHAPES[5] = { Sv::S_FIRE, Sv::S_FLOOR, Sv::S_LOGWALL, Sv::S_DOOR, Sv::S_ROOF };
  const int m = Sv::BOOK[i].makes;
  if (m >= Sv::PIECE) return pictureOfPiece(m - Sv::PIECE);
  if (m >= Sv::HANDLE) return 0;
  return m >= Sv::FIREPLACE ? pictureOf(SHAPES[m - Sv::FIREPLACE], 7, 0, 1) : pictureOfItem(m);
}

static int signOf(Game& g, int sign) {
  return sign >= 1000 + Survival::H_CHAIR ? g.pictureOfPiece(sign - 1000) : sign >= 1000 ? g.pictureOf(sign - 1000, 7, 0, 1) : sign >= 100 ? g.pictureOf(sign) : g.pictureOfItem(sign);
}

// all of them are asked for when the game begins, and made one after the other while you play
void Game::craftPictures() {
  auto& o = beach.crafting;
  o.hurry = menuOpen && menuPage == Settings::POWERPAGE;
  if (!o.things.empty()) return;
  for (int i = 0; i < Sv::ITEMS; i++) pictureOfItem(i);
  for (int i = 0; i < Sv::RECIPES; i++) pictureOfRecipe(i);
  for (int s : { Sv::B_WORKBENCH, Sv::B_FURNACE, Sv::B_ANVIL, Sv::B_CHEST }) pictureOf(s);
}

// size: units. grey: without its colours
void Game::drawPicture(int which, float x, float y, float size, float bright, float alpha, bool grey) {
  if (which < 0 || which >= beach.crafting.made) return;
  const float s = ui.scale, X = std::round(x * s), Y = std::round(y * s), n = std::round(size * s), u = 2.f + 2 * which,
              off = std::max(1.f, std::round(0.035f * n));
  const float dark[4] = { 0, 0, 0, 0.42f * alpha }, c[4] = { grey ? -bright : bright, bright, bright, alpha };
  ui.quad(X + off, Y + 1.6f * off, X + n + off, Y + n + 1.6f * off, u, 0, u + 1, 1, dark);
  ui.quad(X, Y, X + n, Y + n, u, 0, u + 1, 1, c);
}

// ---- what can be made

static bool craftNeeds(int i, Survival::Need out[4]) {  // of a recipe, with what the handle of a forged thing wants
  using Sv = Survival;
  const Sv::Recipe& r = Sv::BOOK[i];
  int n = 0;
  for (int k = 0; k < 4; k++) out[k] = {};
  auto add = [&](const Sv::Need& q) {
    if (!q.n) return;
    for (int k = 0; k < n; k++)
      if (out[k].item == q.item) {
        out[k].n += q.n;
        return;
      }
    if (n < 4) out[n++] = q;
  };
  for (const Sv::Need& q : r.of) add(q);
  if (r.where == Sv::ANVIL)
    for (const Sv::Need& q : Sv::FORGE[Sv::forgedShape(r.makes)].fit) add(q);
  return n > 0;
}

// the tool it takes, which stays yours; -1: only hands
static int craftTool(const Survival& s, const Survival::Recipe& r) {
  using Sv = Survival;
  if (r.carved) return s.have[Sv::IRON_KNIFE] ? Sv::IRON_KNIFE : Sv::KNIFE;
  if (r.makes == Sv::PLANK) return s.have[Sv::IRON_AXE] ? Sv::IRON_AXE : s.have[Sv::COPPER_AXE] ? Sv::COPPER_AXE : Sv::AXE;
  return r.where == Sv::ANVIL ? Sv::HAMMER : -1;
}

static int stationOf(int where) {
  using Sv = Survival;
  return where == Sv::BENCH ? Sv::B_WORKBENCH : where == Sv::FURNACE ? Sv::B_FURNACE : where == Sv::ANVIL ? Sv::B_ANVIL : 0;
}

// does all that you have laid down belong to it?
bool Game::craftFits(int i) const {
  Sv::Need n[4];
  craftNeeds(i, n);
  for (int l : craft_.laid)
    if (l >= 0 && std::none_of(n, n + 4, [&](const Sv::Need& q) { return q.n && q.item == l; })) return false;
  return true;
}

// how many could be made one after the other
int Game::craftMany(int i) const {
  const Sv& s = *surv;
  const Sv::Recipe& r = Sv::BOOK[i];
  if (!s.can(r) || r.where == Sv::FURNACE || r.where && !stationNear(stationOf(r.where), 3.5f)) return 0;
  if (r.where == Sv::ANVIL || r.makes >= Sv::FIREPLACE) return 1;
  int n = 99;
  for (const Sv::Need& q : r.of)
    if (q.n) n = std::min(n, s.have[q.item] / q.n);
  return n;
}

void Game::craftGo(int i, int n) {
  Sv& s = *surv;
  if (i < 0) return;
  const int most = craftMany(i);
  if (!most) {
    sound.thud = 0.08f * loud();
    if (Sv::BOOK[i].where == Sv::ANVIL && s.can(Sv::BOOK[i])) tell("Stand by an anvil for that.", 2.5f);
    else craft(i);  // it says what is missing, and makes nothing
    return;
  }
  sound.creak = 0.10f * loud();
  if (s.making == i) {  // one more of the same
    craft_.more = std::min(craft_.more + n, most - 1);
    return;
  }
  craft(i);
  craft_.last = i;
  craft_.more = std::min(n, most) - 1;
  // carving, hammering and building are done with your own hands
  if (s.making < 0 || Sv::BOOK[i].carved) setMenu(false);
}

// what the hands do while the screen is open, and the next one of many
void Game::craftTick(float dt) {
  Sv& s = *surv;
  if (menuOpen && menuPage == Settings::POWERPAGE && s.making >= 0 && !Sv::BOOK[s.making].carved) {
    const float a = s.makeT;
    s.makeT += dt;
    if (std::floor(a * 2.2f) != std::floor(s.makeT * 2.2f)) sound.thud = 0.16f * loud();
    if (s.makeT >= Sv::BOOK[s.making].seconds) {
      craftDone();
      craft_.doneAt = now();
      sound.chop = 0.14f * loud();
    }
  }
  if (s.making >= 0 || craft_.more <= 0) return;
  if (craft_.last >= 0 && craftMany(craft_.last) && s.building < 0) {
    craft_.more--;
    craft(craft_.last);
  } else craft_.more = 0;
}

// ---- the board

// its parts (shaders/board.comp), in units from its upper left corner
struct CraftBoard {
  enum Kind { PLANKS = 1, SHEET, STICK, LASH, LATTICE, CANVAS, PATCHES, LEATHER, ARROW, HOLLOW, PLATE };
  enum Iron { PAINTED, SOOTY, WORKED };

  static constexpr float EDGE = 34;  // room for its shadow
  std::vector<float>& to;
  float ox, oy;
  int count = 0;

  void add(Kind k, float x, float y, float w, float h, float a = 0, float b = 0, UI::Col c = {}, float seed = -1) {
    const float v[12] = { x - ox, y - oy, w, h, (float)k, seed < 0 ? float(++count) * 1.37f : seed, a, b, c.r, c.g, c.b, 0 };
    to.insert(to.end(), v, v + 12);
  }

  // a frame of four sticks round x, y, w, h, tied where they cross
  void frame(float x, float y, float w, float h, float r, float out) {
    add(STICK, x - r, y - out, 2 * r, h + 2 * out);
    add(STICK, x + w - r, y - out, 2 * r, h + 2 * out);
    add(STICK, x - out, y - r, w + 2 * out, 2 * r);
    add(STICK, x - out, y + h - r, w + 2 * out, 2 * r);
    for (int i = 0; i < 4; i++) tie(x + (i & 1 ? w : 0), y + (i & 2 ? h : 0), r);
  }

  // how: 0 over a crossing, 1 round a stick that lies, 2 round one that stands
  void tie(float x, float y, float r, int how = 0) { add(LASH, x - 1.5f * r, y - 1.5f * r, 3 * r, 3 * r, (float)how); }
};

// one place on the screen that can be pressed
struct CraftPress {
  bool here, down, hit;
};

// what both screens share: the board they stand on and what is written on it
struct CraftDraw {
  Game& g;
  UI& u;
  float ox, oy;  // of the board's picture, in dots

  // a piece of the board once more, brighter or darker, moved down by some dots
  void again(float x, float y, float w, float h, float r, float gg, float b, float a = 1, float down = 0) {
    const float s = u.scale, X = std::round(x * s), Y = std::round(y * s), X1 = std::round((x + w) * s), Y1 = std::round((y + h) * s),
                c[4] = { r, gg, b, a };
    u.quad(X, Y + down, X1, Y1 + down, -(X - ox + 1) / u.atlasW, (Y - oy) / u.atlasH, -(X1 - ox + 1) / u.atlasW, (Y1 - oy) / u.atlasH, c);
  }

  void words(float x, float y, const char* t, UI::Col c, float big = 1, float dark = 0.85f) {
    if (dark > 0) {
      const float d = std::max(1.f, std::round(u.scale)) / u.scale;
      u.text(x + d, y + d, t, 0, 0, 0, dark, big);
      u.text(x - d, y + d, t, 0, 0, 0, 0.4f * dark, big);
    }
    u.text(x, y, t, c, 1, big);
  }

  // shortened with two dots when there is no room for it
  std::string fit(std::string t, float w, float big = 1) const {
    if (u.textW(t.c_str(), big) <= w) return t;
    while (t.size() > 1 && u.textW((t + "..").c_str(), big) > w) t.pop_back();
    return t + "..";
  }

  void outline(float x, float y, float w, float h, UI::Col c, float a, float thick = 2) {
    const float t = std::max(1.f, std::round(thick * u.scale)) / u.scale;
    u.rect(x, y, w, t, c, a);
    u.rect(x, y + h - t, w, t, c, a);
    u.rect(x, y + t, t, h - 2 * t, c, a);
    u.rect(x + w - t, y + t, t, h - 2 * t, c, a);
  }

  CraftPress press(int what, int which, float x, float y, float w, float h) {
    g.craft_.hot.push_back({ what, which, x, y, w, h });
    const bool in_ = u.over(x, y, w, h) && !g.craft_.dragging;
    return { in_, in_ && u.mDown, in_ && u.mPressed };
  }

  // a number in the lower right corner of a place
  void count(float x, float y, float size, const std::string& t, UI::Col c) {
    words(x + size - u.textW(t.c_str()) - 3, y + size - u.lineH + 1, t.c_str(), c, 1, 1);
  }

  // the hint beside the mouse
  void hint(const std::string& title, const std::string& line, const std::string& more, UI::Col moreCol) {
    float w = (float)u.textW(title.c_str(), 1.1f);
    for (const std::string* t : { &line, &more }) w = std::max(w, (float)u.textW(t->c_str()));
    w += 24;
    const float h = 40.f + (line.empty() ? 0 : u.lineH + 2) + (more.empty() ? 0 : u.lineH + 2);
    float x = std::min(u.mx + 18.f, u.wide() - w - 6), y = u.my + 20.f;
    if (y + h > u.tall() - 6) y = u.my - h - 10.f;
    x = std::max(6.f, x);
    u.rect(x + 3, y + 4, w, h, 0, 0, 0, 0.45f);
    u.rect(x, y, w, h, 0.055f, 0.040f, 0.030f, 0.97f);
    outline(x, y, w, h, { 0.52f, 0.38f, 0.23f }, 1, 1);
    u.text(x + 12, y + 8, title.c_str(), UI::WHITE, 1, 1.1f);
    float at = y + 36;
    for (const std::string* t : { &line, &more }) {
      if (t->empty()) continue;
      u.text(x + 12, at, t->c_str(), t == &line ? UI::Col{ 0.80f, 0.74f, 0.64f } : moreCol);
      at += u.lineH + 2;
    }
  }
};

namespace craftlook {
constexpr UI::Col SAND{ 1.0f, 0.80f, 0.42f }, PALE{ 0.93f, 0.89f, 0.80f }, DIM{ 0.70f, 0.64f, 0.55f }, INK{ 0.125f, 0.075f, 0.040f },
    GOOD{ 0.70f, 0.92f, 0.42f }, BAD{ 1.0f, 0.55f, 0.42f };
}

// the board for this size of window, made anew only when something about it changes. fill: adds the parts
template <class F>
static void craftBoard(Game& g, UI& ui, float x, float y, float w, float h, int look, float& ox, float& oy, F fill) {
  auto& o = g.beach.crafting;
  const float s = ui.scale, key[8] = { x, y, w, h, s, (float)look, (float)ui.screenW, (float)ui.screenH };
  ox = std::round((x - CraftBoard::EDGE) * s);
  oy = std::round((y - CraftBoard::EDGE) * s);
  if (memcmp(key, g.craft_.board, sizeof key)) {
    memcpy(g.craft_.board, key, sizeof key);
    o.parts.clear();
    CraftBoard b{ o.parts, ox / s, oy / s };
    b.add(CraftBoard::PLANKS, x, y, w, h, h / std::round(h / 62), 0.62f);
    fill(b);
    // the frame last, over the ends of the planks
    b.frame(x + 4, y + 4, w - 8, h - 8, 8.5f, 17);
    b.tie(x + 0.36f * w, y + 4, 8.5f, 1);
    b.tie(x + 0.70f * w, y + h - 4, 8.5f, 1);
    o.scale = s;
    o.wide = (int)std::ceil((w + 2 * CraftBoard::EDGE) * s);
    o.high = (int)std::ceil((h + 2 * CraftBoard::EDGE) * s);
    if ((size_t)o.wide * o.high + 1 > Beach::Crafting::BOARD) o.high = Beach::Crafting::BOARD / o.wide - 1;
    o.fresh = true;
  }
  ui.rect(0, 0, (float)ui.wide() + 1, (float)ui.tall() + 1, 0.012f, 0.010f, 0.008f, 0.58f);
  if (!g.beach.boardC) return ui.glass(x, y, w, h, 0.97f);  // the driver is still working on it
  CraftDraw d{ g, ui, ox, oy };
  d.again(x - CraftBoard::EDGE, y - CraftBoard::EDGE, w + 2 * CraftBoard::EDGE, h + 2 * CraftBoard::EDGE, 1, 1, 1);
}

// what lies in the places of a lattice, from the row `from` on. The place that is pressed, or -1; over: what the mouse is on
static int craftGrid(CraftDraw& d, int what, float x, float y, float cell, int cols, int rows, const std::vector<std::pair<int, int>>& all,
                     int& from, int mark, int& over, bool free_) {
  UI& ui = d.u;
  const int lines = ((int)all.size() + cols - 1) / cols, most = std::max(0, lines - rows);
  if (ui.over(x, y, cols * cell, rows * cell)) from -= ui.wheel;
  from = std::clamp(from, 0, most);
  int hit = -1;
  for (int k = 0; k < cols * rows; k++) {
    const int i = k + from * cols;
    if (i >= (int)all.size()) break;
    const float X = x + (k % cols) * cell, Y = y + (k / cols) * cell, in_ = 4.5f, n = cell - 2 * in_;
    const auto [item, many] = all[i];
    const CraftPress p = d.press(what, item, X + 2, Y + 2, cell - 4, cell - 4);
    if (p.here) {
      over = i;
      d.again(X + 5, Y + 5, cell - 10, cell - 10, p.down ? 1.5f : 2.3f, p.down ? 1.4f : 2.1f, p.down ? 1.2f : 1.8f);
    }
    d.g.drawPicture(d.g.pictureOfItem(item), X + in_, Y + in_ + (p.down ? 1 : 0), n, p.here ? 1.35f : 1.18f);
    if (item == mark) d.outline(X + 5, Y + 5, cell - 10, cell - 10, craftlook::SAND, 0.95f);
    if (many > 1 && !(free_ && many > 900)) d.count(X + 3, Y + 1, cell - 6, std::to_string(many), UI::WHITE);
    if (p.hit) hit = i;
  }
  if (most) {  // how far down you are
    const float X = x + cols * cell + 6, h = rows * cell, bar = std::max(24.f, h * rows / lines);
    ui.round(X, y, 7, h, craftlook::INK, 0.75f);
    ui.round(X, y + (h - bar) * from / most, 7, bar, { 0.72f, 0.53f, 0.32f }, 1);
  }
  return hit;
}

// ---- the screen

void Game::craftScreen(int W, int H) {
  using namespace craftlook;
  Sv& s = *surv;
  auto& o = craft_;
  o.hot.clear();
  ui.wantsMouse = true;
  if (s.openChest) return chestScreen(W, H);
  const bool shift = testing ? o.shift : GetKeyState(VK_SHIFT) < 0;

  // where you stand
  static constexpr struct {
    int where, station;
    const char *title, *how, *none;
  } PLACE[4] = { { Sv::HANDS, 0, "By hand", "Choose from the book, or lay down what you have", "" },
                 { Sv::BENCH, Sv::B_WORKBENCH, "At the workbench", "Planks, a hammer, tools of copper", "No workbench near. Build one: B" },
                 { Sv::FURNACE, Sv::B_FURNACE, "At the furnace", "Look at it and press E: first the ore, then charcoal",
                   "No furnace near. Build one: B" },
                 { Sv::ANVIL, Sv::B_ANVIL, "At the anvil", "Choose, then hammer the glowing bar", "No anvil near. Build one: B" } };
  bool near_[4] = { true };
  for (int k = 1; k < 4; k++) near_[k] = stationNear(PLACE[k].station, 3.5f);
  Station seen;
  int at = near_[1] ? 1 : near_[3] ? 3 : near_[2] ? 2 : 0;
  if (stationSeen(seen, 0))
    for (int k = 1; k < 4; k++)
      if (PLACE[k].station == seen.shape && near_[k]) at = k;

  // the shelves that have something on them
  std::vector<int> shelves;
  for (int k = 0; k < SHELVES; k++) {
    bool any = k == ALL;
    for (int i = 0; i < Sv::RECIPES; i++) any = any || Sv::BOOK[i].where != Sv::JOB && shelfOf(Sv::BOOK[i].makes) == k;
    if (any) shelves.push_back(k);
  }

  // ---- how it is laid out: the book on the left, the work on the right, below it what you carry
  const float bw = std::min(W - 40.f, 1320.f), bh = std::min(H - 40.f, 790.f), bx = std::floor((W - bw) / 2), by = std::floor((H - bh) / 2);
  const float ix = bx + 24, iy = by + 22, iw = bw - 48, ih = bh - 44, headH = 52, ry = iy + headH + 10, rh = ih - headH - 10;
  const float kw = std::clamp(std::floor(iw * 0.40f), 300.f, 500.f), rx = ix + kw + 22, rw = ix + iw - rx;
  const float tabS = std::min(46.f, std::floor((kw - 28) / (float)shelves.size())), tabX = ix + 14, tabY = ry + 14;
  const int cols = std::max(4, int((kw - 40) / 62));
  const float cell = std::floor((kw - 40) / cols), gridX = ix + 14, gridY = tabY + tabS + 32, footH = 34;
  const int rows = std::max(1, int((ry + rh - 12 - footH - gridY) / cell));
  const float bagC = std::clamp(std::floor((rw - 26) / 11), 44.f, 64.f);
  const int bagCols = int((rw - 26) / bagC), bagRows = rh > 540 ? 4 : rh > 440 ? 3 : 2;
  const float bagH = bagRows * bagC, bagY = ry + rh - bagH - 10, bagX = rx + std::floor((rw - 14 - bagCols * bagC) / 2);
  const float workH = bagY - 32 - ry, pad = 16;
  const float needC = std::clamp(std::floor((workH - 134) / 2), 40.f, 84.f), needX = rx + pad + 9, needY = ry + 70;
  const float toolX = needX + 2 * needC + 14, toolC = std::min(needC, 60.f), toolY = needY + needC - toolC / 2;
  const float outS = std::min(2 * needC - 12, 156.f), arrowW = std::clamp(rw - 2 * needC - toolC - outS - 2 * pad - 40, 34.f, 92.f),
              arrowX = toolX + toolC + 12, outX = arrowX + arrowW + 14, outY = needY + needC - outS / 2;
  const float sayX = outX + outS + 20, sayW = rx + rw - pad - sayX, btnH = 36, btnY = ry + workH - btnH - 8;
  const bool side = sayW > 116;  // room for words beside the result
  const float btnW = 148;

  const float titleW = std::min(iw - 210, 480.f);  // of the tray for the words on the upper plate

  float ox, oy;
  const int look = at * 100 + (int)shelves.size();
  craftBoard(*this, ui, bx, by, bw, bh, look, ox, oy, [&](CraftBoard& b) {
    using K = CraftBoard;
    // the plate on top tells where you are: bare wood and canvas, planed planks, soot, steel
    const int iron = at == 2 ? K::SOOTY : at == 3 ? K::WORKED : K::PAINTED;
    if (at == 1) b.add(K::PLANKS, ix - 2, iy - 2, iw + 4, headH + 4, (headH + 4) / 2, 1.15f);
    b.add(at == 1 ? K::PLATE : K::SHEET, ix, iy, at == 1 ? titleW + 40 : iw, headH, (float)iron);
    // dark trays, so that words and pictures are easy to read on it
    const UI::Col black{ 0.020f, 0.014f, 0.010f };
    b.add(K::HOLLOW, ix + 20, iy + 5, titleW, headH - 10, 5, 0, black);
    if (iw - titleW > 240) b.add(K::HOLLOW, ix + iw - 176, iy + 5, 156, headH - 10, 5, 0, black);
    b.add(K::CANVAS, ix, ry, kw, rh, 0, 0, { 0.400f, 0.310f, 0.195f });
    b.add(K::PATCHES, tabX, tabY, tabS * shelves.size(), tabS, tabS, tabS - 4);
    b.add(K::PATCHES, gridX, gridY, cell * cols, cell * rows, cell, cell - 5);
    b.add(K::HOLLOW, ix + 14, ry + rh - 12 - 25, 26, 26, 6, 0, { 0.11f, 0.075f, 0.05f });
    b.add(K::STICK, ix + kw + 4, ry - 6, 14, rh + 10);
    b.tie(ix + kw + 11, ry + 0.5f * rh, 7, 2);
    b.add(K::LEATHER, rx, ry, rw, workH, 0, 0, { 0.070f, 0.043f, 0.027f });
    b.add(K::LATTICE, needX, needY, 2 * needC, 2 * needC, needC, 4.2f, { 1, 0, 0 });
    b.add(K::HOLLOW, toolX, toolY, toolC, toolC, 9, 0, { 0.062f, 0.041f, 0.027f });
    b.add(K::ARROW, arrowX, needY + needC - 24, arrowW, 48, (float)iron);
    b.add(K::SHEET, outX - 11, outY - 11, outS + 22, outS + 22, (float)iron);
    b.add(K::HOLLOW, outX + 6, outY + 6, outS - 12, outS - 12, 18, 0, { 0.068f, 0.045f, 0.030f });
    b.add(K::PLATE, rx + rw - pad - btnW, btnY, btnW, btnH, K::PAINTED);
    b.add(K::PLATE, rx + rw - 2 * pad - 2 * btnW + 6, btnY, btnW, btnH, K::PAINTED);
    b.add(K::LATTICE, bagX, bagY, bagC * bagCols, bagH, bagC, 3.4f);
  });
  CraftDraw d{ *this, ui, ox, oy };

  // ---- the plate on top
  drawPicture(at ? pictureOf(PLACE[at].station) : pictureOfItem(Sv::KNIFE), ix + 24, iy + 6, headH - 12, 1.15f);
  d.words(ix + 74, iy + 5, PLACE[at].title, PALE, 1.1f);
  d.words(ix + 74, iy + 27, d.fit(s.creative ? "Creative mode: everything is free" : PLACE[at].how, titleW - 62).c_str(),
          s.creative ? SAND : PALE);
  std::string tipT, tipL, tipM;
  UI::Col tipC = PALE;
  for (int k = 1; k < 4; k++) {
    const float n = 38, x = ix + iw - 22 - (4 - k) * (n + 12) + 6, y = iy + (headH - n) / 2;
    const CraftPress p = d.press('p', k, x, y, n, n);
    drawPicture(pictureOf(PLACE[k].station), x, y, n, near_[k] ? 1.2f : 0.75f, near_[k] ? 1.f : 0.6f, !near_[k]);
    if (near_[k]) ui.rect(x + 6, y + n - 1, n - 12, 2, GOOD, 0.95f);
    if (p.here) {
      tipT = near_[k] ? PLACE[k].title : std::string("The ") + (k == 1 ? "workbench" : k == 2 ? "furnace" : "anvil");
      tipL = near_[k] ? PLACE[k].how : PLACE[k].none;
    }
  }

  // ---- what is in the book
  enum State { CAN, LACKS, AWAY, FEED };

  auto stateOf = [&](int i) {
    const Sv::Recipe& r = Sv::BOOK[i];
    if (r.where && !near_[r.where]) return AWAY;
    return r.where == Sv::FURNACE ? FEED : s.can(r) ? CAN : LACKS;
  };
  const bool laying = std::any_of(o.laid, o.laid + 4, [](int l) { return l >= 0; });
  std::vector<int> list;
  int total = 0;
  for (int i = 0; i < Sv::RECIPES; i++) {
    if (Sv::BOOK[i].where == Sv::JOB || o.shelf && shelfOf(Sv::BOOK[i].makes) != o.shelf) continue;
    total++;
    const State q = stateOf(i);
    if (!o.only || q == CAN || q == FEED && s.can(Sv::BOOK[i])) list.push_back(i);
  }
  if (laying) std::stable_partition(list.begin(), list.end(), [&](int i) { return craftFits(i); });

  for (int k = 0; k < (int)shelves.size(); k++) {
    const float x = tabX + k * tabS, n = tabS - 4;
    const CraftPress p = d.press('t', shelves[k], x, tabY, tabS, tabS);
    const bool on = shelves[k] == o.shelf;
    if (on || p.here) d.again(x + 1, tabY + 1, tabS - 2, tabS - 2, on ? 1.75f : 1.35f, on ? 1.6f : 1.3f, on ? 1.35f : 1.2f);
    drawPicture(signOf(*this, SHELF[shelves[k]].sign), x + 6, tabY + 6, n - 8, on || p.here ? 1.1f : 0.85f);
    if (on) ui.rect(x + 5, tabY + tabS - 3, tabS - 10, 3, INK, 0.95f);
    if (p.here) tipT = SHELF[shelves[k]].name;
    if (p.hit) o.shelf = shelves[k], o.from = 0, sound.creak = 0.05f * loud();
  }
  char t[120];
  snprintf(t, sizeof t, "%d", (int)list.size());
  if ((int)list.size() < total) snprintf(t, sizeof t, "%d of %d", (int)list.size(), total);
  d.words(ix + 18, tabY + tabS + 3, SHELF[o.shelf].name, INK, 1.1f, 0);
  d.words(ix + kw - 26 - ui.textW(t), tabY + tabS + 7, t, INK, 1, 0);

  const int lines = ((int)list.size() + cols - 1) / cols, most = std::max(0, lines - rows);
  if (ui.over(ix, ry, kw, rh)) o.from -= ui.wheel;
  o.from = std::clamp(o.from, 0, most);
  int pointed = -1;
  for (int k = 0; k < cols * rows; k++) {
    const float x = gridX + (k % cols) * cell, y = gridY + (k / cols) * cell;
    const int n = k + o.from * cols;
    if (n >= (int)list.size()) {
      // an empty place on the canvas: the patch lies in the dark
      d.again(x + 1, y + 1, cell - 2, cell - 2, 0.5f, 0.5f, 0.5f, 0.55f);
      continue;
    }
    const int i = list[n];
    const State q = stateOf(i);
    const CraftPress p = d.press('r', i, x + 1, y + 1, cell - 3, cell - 3);
    const bool fits_ = laying && craftFits(i), off = laying && !fits_, lit = !off && (q == CAN || q == FEED && s.can(Sv::BOOK[i]) || fits_);
    const float b = (off ? 0.38f : lit ? 1.45f : 0.62f) * (p.down ? 0.85f : p.here ? 1.25f : 1);
    d.again(x + 1, y + 1, cell - 2, cell - 2, b * (fits_ ? 1.25f : 1), b * (fits_ ? 1.12f : 1), b * (fits_ ? 0.8f : 1), 1, p.down ? 1.f : 0.f);
    drawPicture(pictureOfRecipe(i), x + 6, y + 5 + (p.down ? 1 : 0), cell - 13, lit ? 1.12f : off ? 0.45f : 0.95f, off ? 0.5f : 1, !lit);
    if (q == AWAY && !off) {  // which place it wants
      const float m = std::floor(cell * 0.42f);
      ui.rect(x + 3, y + 3, m, m, 0.05f, 0.03f, 0.02f, 0.78f);
      drawPicture(pictureOf(stationOf(Sv::BOOK[i].where)), x + 4, y + 4, m - 2);
    }
    if (Sv::BOOK[i].n > 1 && !off) d.count(x, y, cell - 5, "x" + std::to_string(Sv::BOOK[i].n), lit ? UI::WHITE : DIM);
    if (o.chosen == i) d.outline(x + 1, y + 1, cell - 4, cell - 4, SAND, 1, 2.5f);
    else if (p.here) d.outline(x + 1, y + 1, cell - 4, cell - 4, PALE, 0.8f, 1);
    if (p.here) pointed = i;
    if (p.hit) {
      o.chosen = i;
      std::fill(o.laid, o.laid + 4, -1);
      sound.creak = 0.06f * loud();
    }
  }
  if (list.empty()) ui.paragraph(int(ix + 20), int(gridY + 8), int(kw - 50), "Nothing here can be made with what you carry.", PALE);
  if (most) {
    const float x = ix + kw - 21, h = rows * cell - 4, bar = std::max(30.f, h * rows / lines);
    ui.round(x, gridY, 8, h, INK, 0.55f);
    ui.round(x, gridY + (h - bar) * o.from / most, 8, bar, { 0.42f, 0.26f, 0.14f }, 1);
    const CraftPress p = d.press('s', 0, x - 4, gridY, 16, h);
    if (p.down) o.from = std::clamp((int)std::lround((ui.my - gridY - bar / 2) / (h - bar) * most), 0, most);
  }
  {  // only what can be made
    const float y = ry + rh - 12 - 25;
    const CraftPress p = d.press('o', 0, ix + 12, y - 2, kw - 30, 30);
    if (p.here) d.again(ix + 14, y, 26, 26, 1.8f, 1.7f, 1.5f);
    if (o.only) ui.sign(UI::TICK, ix + 15, y + 1, SAND);
    d.words(ix + 50, y + 4, "Only what I can make now", INK, 1, 0);
    if (p.hit) o.only = !o.only, o.from = 0, sound.creak = 0.05f * loud();
  }

  // ---- the work: what goes in, the tool, what comes of it
  auto settle = [&] {  // what you laid down is all of a recipe: that one is chosen
    o.chosen = -1;
    o.shelf = o.from = 0;
    int many = 0;
    for (int l : o.laid) many += l >= 0;
    for (int i = 0; many && i < Sv::RECIPES; i++) {
      if (Sv::BOOK[i].where == Sv::JOB || !craftFits(i)) continue;
      Sv::Need n[4];
      craftNeeds(i, n);
      if (std::count_if(n, n + 4, [](const Sv::Need& q) { return q.n > 0; }) != many) continue;
      if (o.chosen < 0 || stateOf(i) == CAN && stateOf(o.chosen) != CAN) o.chosen = i;
    }
  };
  auto lay = [&](int item) {
    if (!laying) std::fill(o.laid, o.laid + 4, -1);
    if (std::find(o.laid, o.laid + 4, item) != o.laid + 4) return;
    for (int& l : o.laid)
      if (l < 0) {
        l = item;
        break;
      }
    sound.thud = 0.07f * loud();
    settle();
  };
  const int c = o.chosen;
  const Sv::Recipe* r = c >= 0 ? &Sv::BOOK[c] : nullptr;
  Sv::Need need[4] = {};
  if (r) craftNeeds(c, need);
  else
    for (int k = 0; k < 4; k++)
      if (o.laid[k] >= 0) need[k] = { o.laid[k], 0 };
  for (int k = 0; k < 4; k++) {
    const float x = needX + (k & 1) * needC, y = needY + (k >> 1) * needC, in_ = 8;
    const CraftPress p = d.press('n', k, x + 3, y + 3, needC - 6, needC - 6);
    if (p.here || o.dragging && ui.over(x, y, needC, needC)) d.again(x + 5, y + 5, needC - 10, needC - 10, 1.9f, 1.8f, 1.6f);
    if (!r && o.laid[k] < 0) continue;
    if (r && !need[k].n) continue;
    const int item = need[k].item, have = s.have[item];
    const bool enough = have >= need[k].n;
    drawPicture(pictureOfItem(item), x + in_, y + in_ - 2, needC - 2 * in_, enough ? 1 : 0.8f, enough ? 1 : 0.42f, !enough);
    if (s.creative) d.count(x + 2, y, needC - 4, r ? "x" + std::to_string(need[k].n) : "", UI::WHITE);
    else {
      const std::string n = std::to_string(have) + (r ? "/" + std::to_string(need[k].n) : "");
      d.count(x + 2, y, needC - 4, n, !r ? UI::WHITE : enough ? GOOD : BAD);
    }
    if (p.here) {
      tipT = Sv::NAME[item];
      if (r && !s.creative) tipL = "You have " + std::to_string(have) + ", it takes " + std::to_string(need[k].n);
      if (laying) tipM = "Click: take it back", tipC = DIM;
    }
    if (p.hit) {
      if (laying) {
        for (int& l : o.laid)
          if (l == item) l = -1;
        settle();
      } else o.chosen = -1;
      sound.thud = 0.05f * loud();
    }
  }
  const int tool = r ? craftTool(s, *r) : -1;
  if (tool >= 0) {
    const bool got = s.have[tool] > 0;
    drawPicture(pictureOfItem(tool), toolX + 5, toolY + 5, toolC - 10, got ? 1 : 0.8f, got ? 1 : 0.42f, !got);
    if (d.press('w', 0, toolX, toolY, toolC, toolC).here)
      tipT = Sv::NAME[tool], tipL = "The tool for it. You keep it", tipM = got ? "" : "You have none yet", tipC = BAD;
    d.words(toolX + (toolC - ui.textW("Tool")) / 2, toolY - ui.lineH - 1, "Tool", got ? DIM : BAD);
  } else d.again(toolX, toolY, toolC, toolC, 0.55f, 0.55f, 0.55f, 0.6f);

  const State q = r ? stateOf(c) : LACKS;
  const int many = r ? craftMany(c) : 0;
  const bool busy = s.making >= 0 && s.making == c && r && !r->carved;
  const float warm_ = (float)std::exp(-3.5 * std::max(0.0, now() - o.doneAt));
  const CraftPress out = d.press('m', 0, outX, outY, outS, outS);
  if (many || warm_ > 0.02f) {
    const float b = (out.down ? 1.25f : out.here ? 2.1f : 1.6f) + 1.6f * warm_;
    d.again(outX + 7, outY + 7, outS - 14, outS - 14, b * 1.1f, b, b * 0.8f);
  }
  if (r) {
    drawPicture(pictureOfRecipe(c), outX + 12, outY + 10 + (out.down && many ? 2 : 0), outS - 24, many || q == FEED ? 1.08f : 0.62f, 1,
                !many && q != FEED);
    if (r->n > 1) d.words(outX + outS - 16 - ui.textW(("x" + std::to_string(r->n)).c_str(), 1.1f), outY + outS - 36,
                          ("x" + std::to_string(r->n)).c_str(), many ? UI::WHITE : DIM, 1.1f, 1);
    if (many) d.outline(outX + 6, outY + 6, outS - 12, outS - 12, out.here ? UI::WHITE : SAND, out.here ? 1 : 0.85f);
    if (busy) {
      const float k = std::min(1.f, s.makeT / std::max(0.1f, r->seconds));
      ui.rect(outX + 12, outY + outS - 18, outS - 24, 6, 0, 0, 0, 0.75f);
      ui.rect(outX + 12, outY + outS - 18, (outS - 24) * k, 6, SAND);
    }
  }

  // ---- in words
  std::string say = r ? craftName(r->makes) : laying ? "What could it be?" : "What will you make?", more;
  const char* what = r ? r->what : laying ? "Everything it goes into is lit in the book." : "Choose from the book, or lay down things you carry.";
  UI::Col colour = DIM;
  if (r) {
    if (busy) more = o.more ? "Making it, " + std::to_string(o.more) + " more after it" : "Making it...", colour = SAND;
    else if (q == AWAY) more = PLACE[r->where].none, colour = BAD;
    else if (q == FEED) more = "Look at the furnace and press E", colour = SAND;
    else if (q == CAN) {
      more = r->carved ? "Carved by your own hand" : r->where == Sv::ANVIL ? "Hammered by your own hand" : r->makes >= Sv::FIREPLACE ? "You choose its place" : "Ready to make";
      colour = GOOD;
    } else {
      more = tool >= 0 && !s.have[tool] ? std::string("You need a ") + (tool == Sv::AXE ? "axe" : tool == Sv::HAMMER ? "hammer" : "knife") : "Something is missing";
      if (tool == Sv::AXE && !s.have[tool]) more = "You need an axe";
      colour = BAD;
    }
  }
  if (toldFor > 0 && (!r || q != CAN)) more = told, colour = SAND;
  d.words(rx + pad + 2, ry + 9, d.fit(say, rw - 2 * pad, 1.1f).c_str(), r ? SAND : PALE, 1.1f);
  d.words(rx + pad + 2, ry + 34, d.fit(what, rw - 2 * pad).c_str(), PALE);
  if (side && r) {
    // what else there is to know of it
    float y = needY + 4;
    auto line = [&](const std::string& a, UI::Col col) {
      y += ui.paragraph((int)sayX, (int)y, (int)sayW, a.c_str(), col) + 3;
    };
    if (!r->carved && r->seconds > 0 && r->where != Sv::FURNACE) line("Takes " + std::to_string((int)r->seconds) + " s", DIM);
    if (r->makes < Sv::ITEMS && !s.creative) line("You have " + std::to_string(s.have[r->makes]), DIM);
    if (r->where) line(near_[r->where] ? PLACE[r->where].title : r->where == Sv::BENCH ? "Needs a workbench" : r->where == Sv::ANVIL ? "Needs an anvil" : "Needs a furnace", near_[r->where] ? GOOD : BAD);
    if (many > 1) line("Enough for " + std::to_string(many), GOOD);
  }
  const float b1 = rx + rw - pad - btnW, b0 = rx + rw - 2 * pad - 2 * btnW + 6;
  d.words(rx + pad + 2, btnY + 10, d.fit(more, b0 - rx - pad - 14).c_str(), colour);
  auto button = [&](int id, float x, const std::string& name, bool on) {
    const CraftPress p = d.press('b', id, x, btnY, btnW, btnH);
    const float b = !on ? 0.45f : p.down ? 1.0f : p.here ? 1.9f : 1.45f, down = on && p.down ? std::round(1.5f * ui.scale) : 0;
    d.again(x - 1, btnY - 1, btnW + 2, btnH + 2, b, b * (on ? 0.95f : 1), b * (on ? 0.75f : 1), 1, down);
    d.words(x + (btnW - ui.textW(name.c_str())) / 2, btnY + (btnH - ui.lineH + 4) / 2 + down / ui.scale, name.c_str(), on ? UI::WHITE : DIM);
    return on && p.hit;
  };
  int go = 0;
  if (button(0, b0, "Make (Enter)", many > 0)) go = 1;
  if (button(1, b1, many > 1 ? "Make all " + std::to_string(many) : "Make all", many > 1)) go = many;
  if (out.here && r) {
    tipT = craftName(r->makes);
    tipL = many ? "Click to make it" + std::string(many > 1 ? ", with Shift as many as you can" : "") : more;
  }
  if (r && out.hit) go = shift ? 999 : 1;
  if (r && o.enter) go = shift ? 999 : 1;
  o.enter = false;

  // ---- what you carry
  std::vector<std::pair<int, int>> bag;
  for (int i = 0; i < Sv::ITEMS; i++)
    if (s.have[i] > 0) bag.push_back({ i, s.have[i] });
  d.words(bagX + 2, bagY - 25, bag.empty() ? "You carry nothing yet. Look for flint, sticks and fibre" : "You carry", PALE);
  int over = -1;
  const int hit = craftGrid(d, 'i', bagX, bagY, bagC, bagCols, bagRows, bag, o.bagFrom[0], s.hand, over, s.creative);
  auto isPart = [&](int item) {
    for (int i = 0; i < Sv::RECIPES; i++) {
      Sv::Need n[4];
      craftNeeds(i, n);
      for (const Sv::Need& k : n)
        if (k.n && k.item == item) return true;
    }
    return false;
  };
  if (over >= 0) {
    const int item = bag[over].first;
    tipT = Sv::NAME[item];
    tipL = isPart(item) ? "Click: see what it is good for" : Sv::held(item) ? s.hand == item ? "In your hand. Click: put it away" : "Click: take it in your hand" : "";
  }
  if (hit >= 0) o.drag = bag[hit].first, o.downX = ui.px, o.downY = ui.py;
  if (o.drag >= 0) {
    if (std::hypot(ui.px - o.downX, ui.py - o.downY) > 7 * ui.scale) o.dragging = true;
    if (ui.mReleased || !ui.mDown) {
      const int item = o.drag;
      const bool onto = ui.over(rx, ry, rw, workH);
      if (!o.dragging || onto) {
        if (isPart(item)) lay(item);
        else if (Sv::held(item) && !o.dragging) s.hand = s.hand == item ? -1 : item, s.building = -1, sound.creak = 0.08f * loud();
      }
      o.drag = -1;
      o.dragging = false;
    } else if (o.dragging) drawPicture(pictureOfItem(o.drag), ui.mx - bagC / 2, ui.my - bagC / 2, bagC, 1.1f);
  }

  if (pointed >= 0) {
    const Sv::Recipe& e = Sv::BOOK[pointed];
    Sv::Need n[4];
    craftNeeds(pointed, n);
    tipT = craftName(e.makes);
    if (e.n > 1) tipT += " x" + std::to_string(e.n);
    for (const Sv::Need& k : n)
      if (k.n) tipL += (tipL.empty() ? "" : ", ") + std::to_string(k.n) + " " + Sv::NAME[k.item];
    const State w = stateOf(pointed);
    tipM = w == AWAY ? PLACE[e.where].none : w == CAN ? "You can make this" : w == FEED ? "Made in the furnace" : "Something is missing";
    tipC = w == CAN ? GOOD : w == FEED ? SAND : BAD;
  }
  if (!tipT.empty() && !o.dragging) d.hint(tipT, tipL, tipM, tipC);
  if (go) craftGo(c, go);
}

// your things on the left, the chest on the right. A click moves what lies in a place to the other side, with Shift everything
void Game::chestScreen(int W, int H) {
  using namespace craftlook;
  Sv& s = *surv;
  auto& o = craft_;
  auto& box = s.chests[s.openChest];
  const bool shift = testing ? o.shift : GetKeyState(VK_SHIFT) < 0;
  const float bw = std::min(W - 40.f, 1240.f), bh = std::min(H - 40.f, 730.f), bx = std::floor((W - bw) / 2), by = std::floor((H - bh) / 2);
  const float ix = bx + 24, iy = by + 22, iw = bw - 48, ih = bh - 44, headH = 52, ry = iy + headH + 10, rh = ih - headH - 10;
  const float half = std::floor((iw - 24) / 2), space = half - 92;
  const int cols = std::max(5, int(space / 60));
  const float cell = std::min(66.f, std::floor(space / cols));
  const int rows = std::max(2, int((rh - 78) / cell));
  const float gy = ry + 42 + std::floor((rh - 62 - rows * cell) / 2);
  auto left = [&](int k) { return ix + k * (half + 24); };
  auto gx = [&](int k) { return left(k) + std::floor((half - 12 - cols * cell) / 2); };
  float ox, oy;
  craftBoard(*this, ui, bx, by, bw, bh, 900, ox, oy, [&](CraftBoard& b) {
    using K = CraftBoard;
    b.add(K::SHEET, ix, iy, iw, headH, K::PAINTED);
    b.add(K::HOLLOW, ix + 20, iy + 5, 450, headH - 10, 5, 0, { 0.020f, 0.014f, 0.010f });
    b.add(K::CANVAS, ix, ry, half, rh, 0, 0, { 0.400f, 0.310f, 0.195f });
    b.add(K::PLANKS, left(1), ry, half, rh, rh / std::round(rh / 74), 1.1f);
    b.add(K::STICK, ix + half + 5, ry - 6, 14, rh + 10);
    b.tie(ix + half + 12, ry + 0.5f * rh, 7, 2);
    for (int i = 0; i < 2; i++) {  // the chest is bound with iron
      const float x = left(1) + (i ? half - 24.f : 0.f);
      b.add(K::PLATE, x, ry, 24, rh, K::SOOTY);
    }
    for (int k = 0; k < 2; k++) b.add(K::LATTICE, gx(k), gy, cols * cell, rows * cell, cell, 3.6f);
  });
  CraftDraw d{ *this, ui, ox, oy };
  drawPicture(pictureOf(Sv::B_CHEST), ix + 24, iy + 6, headH - 12, 1.15f);
  d.words(ix + 74, iy + 5, ("The " + storeName).c_str(), PALE, 1.1f);
  d.words(ix + 74, iy + 27, "Click: to the other side. With Shift: everything", PALE);
  for (int side = 0; side < 2; side++) {
    std::vector<std::pair<int, int>> all;
    for (int i = 0; i < Sv::ITEMS; i++)
      if (const int n = side ? box[i] : s.have[i]) all.push_back({ i, n });
    const float x = gx(side);
    const char* name = side ? all.empty() ? "Nothing in it" : "In it" : all.empty() ? "You carry nothing" : "You carry";
    if (side) d.words(x + 2, ry + 11, name, { 0.07f, 0.04f, 0.02f }, 1.1f, 0);
    else d.words(x + 2, ry + 11, name, INK, 1.1f, 0);
    int over = -1;
    const int hit = craftGrid(d, side ? 'c' : 'i', x, gy, cell, cols, rows, all, o.bagFrom[side], side ? -1 : s.hand, over, s.creative && !side);
    if (over >= 0) d.hint(Sv::NAME[all[over].first], side ? "Click: take it" : "Click: put it in", "", DIM);
    if (hit < 0) continue;
    for (int k = 0; k < (int)all.size(); k++) {
      if (!shift && k != hit) continue;
      const auto [i, n] = all[k];
      (side ? s.have[i] : box[i]) += n;
      if (side && s.creative) s.bag[i] += n;  // what you had put by is still yours afterwards
      (side ? box[i] : s.have[i]) = 0;
      if (!s.have[i] && s.hand == i) s.hand = -1;
    }
    sound.thud = 0.12f * loud();
    ui.mPressed = false;
  }
}
