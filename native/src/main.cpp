#include <cstdarg>
// AtomicsVoxelEngine native â€” Win32 + OpenGL 4.5 entry point: window, input, room, scene, player,
// pick/grab/throw, GPU props, editor UI (Delete), HUD, screenshots, benchmark (--bench).
#include <deque>
#include "glload.h"
#include "mathx.h"
#include "voxelgrid.h"
#include "surfacenets.h"
#include "physics.h"
#include "bodies.h"
#include "renderer.h"
#include "grass.h"
#include "terrain.h"
#include "clouds.h"
#include "gpuprops.h"
#include "ui.h"
#include "worldgen.h"
#include "features.h"
#include "scale.h"
#include "props.h"
#include "modeller.h"
#include "voxelwater.h"
#include "fluid.h"
#include "seawater.h"
#include "../beach/beachmap.h"
#include "../beach/sound.h"
#include <commdlg.h>
#include <shellapi.h>
#include <chrono>
#include <cstdio>
#include <string>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

static double now() { using namespace std::chrono; return duration<double>(steady_clock::now().time_since_epoch()).count(); }

static const double REACH = 3.0;

// ======================================================================= globals
static HWND hwnd; static HDC hdc; static int winW = 1600, winH = 900;
static bool keys[256] = {}, captured = false, editor = false, running = true, vsync = false;
static double mouseDX = 0, mouseDY = 0;
static UI ui; static Renderer R;
static std::unique_ptr<VoxelGrid> grid;
static std::unique_ptr<World> world;
static std::unordered_map<int, DrawItem> staticDraw;
static std::vector<PropType> propTypes;
static std::unique_ptr<GPUProps> gpu;
static double propPS = 0.04;
static GpuVoxelWater vwater; static bool vwaterInit = false; static std::unique_ptr<GPUFluid> fluid;
static double vwT[4] = {}; static int waterMode = 0; static double waterSize = 0.4, vwaterMs = 0;
static double blastScale = 1.0, carveR = 0.16, impactDv = 4.5; static bool blastCarve = true, impactTrigger = true; static int explosions = 0;
struct Spark { V3 p, v; double life, max; int kind; }; static std::vector<Spark> sparks; static double flashT = 0; static V3 flashP;
static std::string msg; static double msgT = 0;
static std::string sayLog; static void say(const std::string& s) { msg = s; msgT = 3; sayLog += s; sayLog += '\n'; }
static int brushMat = 17; static double fovDeg = 70, renderScale = 1.0, timeScale = 1.0;
static bool showParticles = false, showHud = true;
static RigidBody* lamp = nullptr;
static int gheld = -1; static double gheldDist = 1.2;
static double fps = 0, frameMs = 0;
static const double ROOM_SUN[3] = { -0.34, 0.74, 0.26 };   // room daylight direction
static double waterTime = 0; static bool soundOn = true;
enum MapKind { MAP_NONE, MAP_WORLD, MAP_ROOM };
static MapKind mapKind = MAP_NONE; static bool inMenu = true, enterPlanet = false;
static terrain::System terr;   // the world you see: mesh terrain (the voxel grid is hidden, physics only)
static bool voxShow = false;
static sea::System seaSys;   // the world's sea and lakes: GPU shallow-water sim round the player (I: on/off)
static clouds::System cloudSys;   // volumetric clouds over the world    // draw the voxel grid of the world (debug); off: meshing is skipped entirely
static wg::Params wgp; static double worldVS = 0.04, viewDist = 56; static uint32_t nextSeed = 0;
static bool sunShadows = true;
static int treeChoice = 1; static const double TREE_LEVELS[4] = { 0.0, 0.08, 1.0, 1.8 };
static V3 renderOrigin;
struct StreamStats { int resident = 0, backlog = 0, meshBacklog = 0; double genMsPerCol = 0, meshMsPerChunk = 0; int genThisFrame = 0, meshThisFrame = 0, lodBacklog = 0; double lodMs = 0; } sstat;
static const float SKY_ZEN[3] = { 0.05f, 0.14f, 0.40f }, SKY_HOR[3] = { 0.42f, 0.52f, 0.66f };
static const float SUN_COL[3] = { 1.7f, 1.52f, 1.20f };
static const float WATER_DEEP[3] = { 0.010f, 0.065f, 0.090f }, WATER_SHALLOW[3] = { 0.05f, 0.26f, 0.26f };
static const float FOG_K = 0.048f;
static std::wstring exeDir();

// ======================================================================= player
struct Player {
  V3 pos = { 6.0, 1.8, 6.0 }, vel; double yaw = 0.75, pitch = -0.18; bool fly = false, onGround = false; double hw = 0.2, hgt = 1.7, eyeH = 1.6;
  V3 eye() const { return pos + v3(0, eyeH, 0); }
  bool hits(V3 p) const { const double S = PS; return grid->anyOcc2Box((int)std::floor((p.x - hw) / S), (int)std::floor(p.y / S), (int)std::floor((p.z - hw) / S), (int)std::floor((p.x + hw - 1e-6) / S), (int)std::floor((p.y + hgt - 1e-6) / S), (int)std::floor((p.z + hw - 1e-6) / S)); }
  bool move(int a, double d) {
    if (d == 0) return false; int n = std::max(1, (int)std::ceil(std::fabs(d) / std::min(0.04, 0.4 * PS))); double st = d / n;
    for (int i = 0; i < n; i++) { double* c = a == 0 ? &pos.x : a == 1 ? &pos.y : &pos.z; *c += st; if (hits(pos)) { *c -= st; return true; } }
    return false;
  }
  void update(double dt, bool active) {
    double sy = std::sin(yaw), cy = std::cos(yaw); V3 fw = { -sy, 0, -cy }, rt = { cy, 0, -sy }, wish;
    if (active) { if (keys['W']) wish = wish + fw; if (keys['S']) wish = wish - fw; if (keys['D']) wish = wish + rt; if (keys['A']) wish = wish - rt; }
    double l = len(wish); if (l > 0) wish = wish * (1 / l);
    double speed = keys[VK_SHIFT] ? 5.0 : 2.6;
    if (fly) { vel.x = wish.x * speed; vel.z = wish.z * speed; vel.y = active ? ((keys[VK_SPACE] || (editor && keys['E']) ? speed : 0) - (keys['C'] || (editor && keys['Q']) ? speed : 0)) : 0; }
    else {
      double k = std::min(1.0, (onGround ? 14 : 3) * dt); vel.x += (wish.x * speed - vel.x) * k; vel.z += (wish.z * speed - vel.z) * k; vel.y -= 9.81 * dt;
      if (active && keys[VK_SPACE] && onGround) { vel.y = 4.0; onGround = false; }
    }
    if (grid->streaming && !grid->columnResident((int)std::floor(pos.x / (CS * VS)), (int)std::floor(pos.z / (CS * VS)))) { vel = {}; return; }   // world not generated here yet
    if (move(1, vel.y * dt)) { if (vel.y < 0) onGround = true; vel.y = 0; } else if (!fly) onGround = hits(pos - v3(0, std::max(0.01, VS), 0));
    for (int a : { 0, 2 }) {
      double d = (a == 0 ? vel.x : vel.z) * dt; if (!move(a, d)) continue;
      if (onGround && !fly) { double y0 = pos.y; pos.y += 0.05; if (!hits(pos) && !move(a, d)) continue; pos.y = y0; }
      (a == 0 ? vel.x : vel.z) = 0;
    }
  }
} player;

static void rebuildGPU(double ps);
static bool testRun = false;   // a --...-shot run: the owner's mouse and keys must not move its camera
static void saveEdits(); static void loadEdits(); static bool applyEdits(int cx, int cz); static void wfieldStale();
static bool testKeeps = false;   // a test starts from untouched ground unless it says so
static void release(bool throwIt);
static void spawnScene();
static V3 prevEye;
static bool kinDirty = true;
// ======================================================================= island + village
// the original 8 x 8 m room (1 cm voxels): 26 x 10 x 26 chunks, 16 cm walls
struct RoomPane { bool xWall; double n, c0, c1, y0, y1; int probe[3]; };
static std::vector<RoomPane> roomPanes;
static void buildRoomGrid() {
  grid = std::make_unique<VoxelGrid>(26, 10, 26, true);
  grid->beginEdit();
  grid->fillBox(0, 0, 0, grid->nx, grid->ny, grid->nz, 1);
  grid->fillBox(16, 16, 16, 816, 304, 816, 0);
  grid->fillBoxFn(16, 8, 16, 816, 16, 816, [](int x, int, int z) -> uint8_t { int row = (z - 16) >> 4, seg = ((x - 16) + ((row * 53) % 128)) >> 7; return ((row * 7 + seg * 3) % 5) < 2 ? 2 : 3; });
  grid->fillBox(16, 304, 16, 816, 312, 816, 4);
  grid->fillBox(16, 16, 16, 816, 26, 18, 5); grid->fillBox(16, 16, 814, 816, 26, 816, 5); grid->fillBox(16, 16, 16, 18, 26, 816, 5); grid->fillBox(814, 16, 16, 816, 26, 816, 5);
  grid->fillBoxFn(300, 16, 300, 540, 18, 520, [](int x, int, int z) -> uint8_t { return (x < 308 || x >= 532 || z < 308 || z >= 512) ? 22 : 18; });
  // windows: an opening through the 16 cm wall, white casing, deep sill, a cross mullion and a 1 cm glass layer (solid
  // for physics, hidden from the mesher, drawn as a translucent pane); through it the renderer paints the outside view
  roomPanes.clear(); sn::hideBoxes.clear();
  auto win = [&](bool xWall, int n0, int inward, int c0, int c1, int y0, int y1) {
    // n: wall-normal voxel coord, local depth d = 0 (outside) .. 15 (room side); t: along the wall
    auto box = [&](int d0, int d1, int t0, int t1, int ya, int yb, uint8_t m) {
      int na = inward > 0 ? n0 + d0 : n0 + 15 - d1 + 1, nb = inward > 0 ? n0 + d1 : n0 + 16 - d0;
      if (xWall) grid->fillBox(na, ya, t0, nb, yb, t1, m); else grid->fillBox(t0, ya, na, t1, yb, nb, m);
    };
    box(16, 18, c0 - 6, c1 + 6, y0 - 6, y1 + 6, 5);        // casing proud of the wall
    box(0, 16, c0, c1, y0, y1, 5);                         // lining
    box(0, 18, c0 + 1, c1 - 1, y0 + 1, y1 - 1, 0);         // opening
    box(10, 22, c0 - 9, c1 + 9, y0 - 3, y0 + 1, 5);        // sill
    int cm = (c0 + c1) / 2, ym = y0 + (y1 - y0) * 62 / 100;
    box(6, 10, cm - 2, cm + 2, y0, y1, 5); box(6, 10, c0, c1, ym - 2, ym + 2, 5);   // mullions
    box(7, 8, c0 + 1, c1 - 1, y0 + 1, y1 - 1, 63);         // glass (fillBox overwrites the mullion: redo it)
    box(6, 10, cm - 2, cm + 2, y0, y1, 5); box(6, 10, c0, c1, ym - 2, ym + 2, 5);
    int gn = inward > 0 ? n0 + 7 : n0 + 8;
    if (xWall) sn::hideBoxes.push_back({ gn, y0, c0, gn + 1, y1, c1 }); else sn::hideBoxes.push_back({ c0, y0, gn, c1, y1, gn + 1 });
    RoomPane p; p.xWall = xWall; p.n = (gn + 0.5) * 0.01; p.c0 = (c0 + 1) * 0.01; p.c1 = (c1 - 1) * 0.01; p.y0 = (y0 + 1) * 0.01; p.y1 = (y1 - 1) * 0.01;
    p.probe[0] = xWall ? gn : (c0 + 6); p.probe[1] = y0 + 6; p.probe[2] = xWall ? (c0 + 6) : gn; roomPanes.push_back(p);
  };
  win(false, 0, 1, 336, 496, 100, 250);      // north wall, over the table
  win(true, 816, -1, 230, 370, 100, 250);    // east wall
  win(true, 816, -1, 470, 610, 100, 250);
  grid->endEdit();
}
static bool needsMesh(int cx, int cy, int cz) {
  uint8_t s = grid->chunkState(cx, cy, cz); if (s == EMPTY) return false;
  if (s == MIXED) return true;
  for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (grid->chunkState(cx + dx, cy + dy, cz + dz) != s) return true;
  return false;
}
// dropped meshes leave the draw list at once; their GL buffers are freed a few per frame (freeDeadMeshes)
static std::vector<GpuMesh*> deadMeshes;
static void freeDeadMeshes(double budgetMs) { double t = now(); while (!deadMeshes.empty() && (budgetMs < 0 || (now() - t) * 1000 < budgetMs)) { R.destroy(deadMeshes.back()); deadMeshes.pop_back(); } }
static void dropStatic(int slot) { auto it = staticDraw.find(slot); if (it != staticDraw.end()) { deadMeshes.push_back(it->second.gm); staticDraw.erase(it); } }
static void remeshStatic(const std::vector<int>& list) {
  std::vector<MeshData> md(list.size()); std::vector<char> ok(list.size(), 0);
  jobs().parallel_for((int)list.size(), [&](int i, int) {   // mesh on every thread, upload on the GL thread
    int cx, cy, cz; grid->slotChunk(list[i], cx, cy, cz);
    if (needsMesh(cx, cy, cz)) ok[i] = sn::meshChunk(*grid, cx, cy, cz, md[i]);
  });
  for (size_t i = 0; i < list.size(); i++) {
    int ci = list[i]; dropStatic(ci);
    if (!ok[i]) continue;
    int cx, cy, cz; grid->slotChunk(ci, cx, cy, cz);
    DrawItem d{}; d.gm = R.upload(md[i]);
    float m[16] = { (float)VS, 0, 0, 0, 0, (float)VS, 0, 0, 0, 0, (float)VS, 0, 0, 0, 0, 1 };
    memcpy(d.model, m, sizeof m); float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(d.nrm, I, sizeof I);
    d.org[0] = cx * CS * VS; d.org[1] = cy * CS * VS; d.org[2] = cz * CS * VS; d.r = float(CS * VS * 0.9);
    staticDraw[ci] = d;
  }
}
static void meshShape(BodyShape& s) {
  auto& g = *s.grid; std::vector<int> cs;
  for (int c = 0; c < g.nchunks; c++) cs.push_back(c);
  std::vector<MeshData> md(cs.size()); std::vector<char> ok(cs.size(), 0);
  jobs().parallel_for((int)cs.size(), [&](int i, int) { int c = cs[i]; ok[i] = sn::meshChunk(g, c % g.ncx, (c / g.ncx) % g.ncy, c / (g.ncx * g.ncy), md[i]); });
  for (size_t i = 0; i < cs.size(); i++) if (ok[i]) { int c = cs[i]; s.meshes.push_back(R.upload(md[i])); s.meshOff.push_back({ (c % g.ncx) * CS, ((c / g.ncx) % g.ncy) * CS, (c / (g.ncx * g.ncy)) * CS }); }
}

// ======================================================================= scene
static std::map<std::string, std::shared_ptr<BodyShape>> shapeCache;
static std::shared_ptr<BodyShape> shape(const std::string& key, const std::function<Def()>& mk) {
  auto it = shapeCache.find(key); if (it != shapeCache.end()) return it->second;
  auto s = buildBody(mk()); meshShape(*s); shapeCache[key] = s; return s;
}
static Q qy(double a) { return qaxis(0, 1, 0, a); }
static void placeBottom(RigidBody* b, double x, double yb, double z, Q q) {
  b->q = q; b->R = qmat(q); V3 c = (b->s->lmin + b->s->lmax) * 0.5, e = (b->s->lmax - b->s->lmin) * 0.5, Rc = mul(b->R, c);
  double ey = std::fabs(b->R[3]) * e.x + std::fabs(b->R[4]) * e.y + std::fabs(b->R[5]) * e.z;
  b->pos = { x - Rc.x, yb + ey - Rc.y + 0.002, z - Rc.z }; b->updateDerived();
}
static void placeCenter(RigidBody* b, V3 W, Q q) { b->q = q; b->R = qmat(q); V3 c = (b->s->lmin + b->s->lmax) * 0.5; b->pos = W - mul(b->R, c); b->updateDerived(); }
static V3 worldOfCm(RigidBody* b, V3 cm) { return b->toWorld(v3((cm.x - b->s->origin[0]) * 0.01, (cm.y - b->s->origin[1]) * 0.01, (cm.z - b->s->origin[2]) * 0.01) - b->s->com); }
static RigidBody* add(std::shared_ptr<BodyShape> s) { return world->add(std::make_unique<RigidBody>(s)); }

// the original room's furniture: detailed props from the catalogue atlas (assets/props/props.atri)
static std::shared_ptr<BodyShape> propShape(int i);
static RigidBody* addProp(const std::string& name) { int i = props::find(name); if (i < 0) return nullptr; RigidBody* b = add(propShape(i)); b->armT = 1.0; return b; }
static V3 worldOfMesh(RigidBody* b, V3 p) { return b->toWorld(p + b->s->meshLocal); }
static void spawnRoomScene() {
  world->clear(); lamp = nullptr;
  const double FLOOR = 0.16, RUG = 0.18;
  if (!props::cat().ok) { say("assets/props/props.atri missing"); return; }
  auto table = addProp("table"); placeBottom(table, 4.2, RUG, 4.16, qy(0));
  double cp[4][3] = { {3.88, 3.37, 3.14159}, {4.52, 3.37, 3.14159}, {3.88, 4.95, 0}, {4.52, 4.95, 0} };
  for (auto& c : cp) { auto b = addProp("chair"); placeBottom(b, c[0], RUG, c[1], qy(c[2])); }
  auto shelf = addProp("bookshelf"); placeBottom(shelf, 0.315, FLOOR, 2.0, qy(3.14159265 / 2));
  const char* bk[4] = { "hardcover (blue)", "hardcover (red)", "hardcover (green)", "hardcover (yellow)" };
  for (double top : { 0.46, 0.86, 1.26 }) for (int k = 0; k < 7; k++) {
    auto b = addProp(bk[(k + (int)(top * 10)) % 4]); placeCenter(b, worldOfMesh(shelf, v3(-0.33 + k * 0.047, top + 0.132, 0.035)), shelf->q);
  }
  for (int i = 0; i < 3; i++) { auto b = addProp("cardboard box 40"); placeBottom(b, 6.6, FLOOR + i * 0.405, 6.6, qy(0)); b->tag = "stack" + std::to_string(i); }
  auto b30 = addProp("cardboard box 30"); placeBottom(b30, 5.85, FLOOR, 6.75, qy(0.35));
  auto b20 = addProp("cardboard box 20"); placeBottom(b20, 5.85, FLOOR + 0.305, 6.75, qy(0.1));
  auto b20b = addProp("cardboard box 20"); placeBottom(b20b, 6.3, FLOOR, 7.45, qy(-0.4));
  lamp = addProp("floor lamp"); placeBottom(lamp, 7.55, FLOOR, 0.95, qy(0));
  if (auto pp = addProp("potted plant")) placeBottom(pp, 7.75, FLOOR, 4.2, qy(0.4));
  if (auto pp = addProp("potted plant")) placeBottom(pp, 3.0, FLOOR, 0.45, qy(2.0));
  auto ball = addProp("beach ball"); placeBottom(ball, 2.4, FLOOR, 2.7, qy(0));
  double top = RUG + 0.76;
  auto m1 = addProp("mug"); placeBottom(m1, 3.85, top, 4.0, qy(0.4));
  auto m2 = addProp("teacup"); placeBottom(m2, 4.6, top, 4.35, qy(2.2));
  auto sc = addProp("saucer"); placeBottom(sc, 4.62, top, 4.0, qy(0));
  auto pl = addProp("plate"); placeBottom(pl, 4.25, top, 4.45, qy(0));
  auto fk = addProp("fork"); placeBottom(fk, 4.25, top, 4.62, qy(0.1));
  auto bt = addProp("bottle"); placeBottom(bt, 4.0, top, 3.9, qy(0));
  auto ob = addProp("open book"); placeBottom(ob, 4.45, top, 3.85, qy(0.3));
  auto kt = addProp("kettle"); placeBottom(kt, 3.7, top, 4.35, qy(1.0));
  auto td = addProp("teddy bear"); placeBottom(td, 2.9, FLOOR, 3.2, qy(0.6));
  auto dk = addProp("toy car"); placeBottom(dk, 3.1, FLOOR, 2.7, qy(-0.4));
  auto ab = addProp("ABC block"); placeBottom(ab, 5.1, FLOOR, 2.3, qy(0.3));
  auto ab2 = addProp("ABC block"); placeBottom(ab2, 5.2, FLOOR, 2.42, qy(1.1));
  auto ab3 = addProp("ABC block"); placeBottom(ab3, 5.15, FLOOR + 0.052, 2.35, qy(0.7));
}
// a few crates beside the spawn point of a generated world
static void spawnWorldScene() {
  world->clear(); lamp = nullptr;
  V3 p = player.pos; double a = player.yaw;
  V3 fw = v3(-std::sin(a), 0, -std::cos(a)), rt = v3(std::cos(a), 0, -std::sin(a));
  auto putAt = [&](const std::string& key, const std::function<Def()>& mk, double f, double r, double yOff, double yaw) {
    V3 q = p + fw * f + rt * r; double g = ft::heightAt(wgp, q.x, q.z);
    auto b = add(shape(key, mk)); placeBottom(b, q.x, std::ceil(g / VS) * VS + yOff, q.z, qy(yaw)); return b;
  };
  for (int i = 0; i < 3; i++) putAt("box40", [] { return defs::box(40); }, 3.0, -1.0, i * 0.41, 0)->tag = "stack" + std::to_string(i);
  putAt("box30", [] { return defs::box(30); }, 3.2, 0.2, 0, 0.4);
  putAt("box20", [] { return defs::box(20); }, 2.6, 0.9, 0, -0.3);
  putAt("ball", [] { return defs::ball(); }, 2.4, -0.2, 0.05, 0);
}
static void spawnMapScene() { if (mapKind == MAP_ROOM) spawnRoomScene(); else if (mapKind == MAP_WORLD) spawnWorldScene(); }

// ======================================================================= streaming (procedural world)
static double streamMsLast = 0, swapMsLast = 0, crossMsLast = 0, preMsLast = 0, selMsLast = 0, terrMsLast = 0, renderMsLast = 0, uiMsLast = 0;
static std::vector<std::pair<int, int>> genTodo, nodeScan;   // nodeScan: LOD nodes still to check after a crossing          // missing columns, farthest first
static int lastCCX = INT_MIN, lastCCZ = INT_MIN;
static std::unordered_set<int> meshPending;               // slots waiting for a mesh
static int streamRadius() { return grid->ncx / 2 - 2; }
static void queueColumnMeshes(int cx, int cz) {
  if (!voxShow) return;
  if (!grid->columnResident(cx, cz)) return;
  int lo = INT_MAX, hi = INT_MIN;
  for (int cy = 0; cy < grid->ncy; cy++) { uint8_t st = grid->chunkState(cx, cy, cz); if (st == MIXED) { lo = std::min(lo, cy); hi = std::max(hi, cy); } }
  if (lo == INT_MAX) return;
  for (int cy = std::max(0, lo - 1); cy <= std::min(grid->ncy - 1, hi + 1); cy++) { int c = grid->slotOf(cx, cy, cz); if (c >= 0) meshPending.insert(c); }
}
static bool meshReady(int slot) {
  int cx, cy, cz; grid->slotChunk(slot, cx, cy, cz);
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (!grid->columnResident(cx + dx, cz + dz)) return false;
  return true;
}
// ---- LOD: 2x2x2-chunk super-chunks meshed at half resolution beyond lodNear chunks from the camera
struct LodItem { DrawItem d; int nx, ny, nz; };
static std::unordered_map<uint64_t, LodItem> lodDraw;
static std::unordered_set<uint64_t> lodPending;
static bool lodOn = true; static double lodNearM = 30;
static int lodNear() { return std::max(3, (int)std::ceil(lodNearM / (CS * VS) / 2)); }   // in super-chunks
static uint64_t lodKey(int nx, int ny, int nz) { return (uint64_t)(uint32_t)(nx & 0xFFFFF) | ((uint64_t)(uint32_t)(ny & 0xFFF) << 20) | ((uint64_t)(uint32_t)(nz & 0xFFFFF) << 32); }
static void lodDecode(uint64_t k, int& nx, int& ny, int& nz) { auto sx = [](int v, int bits) { return v >= (1 << (bits - 1)) ? v - (1 << bits) : v; }; nx = sx((int)(k & 0xFFFFF), 20); ny = (int)((k >> 20) & 0xFFF); nz = sx((int)((k >> 32) & 0xFFFFF), 20); }
static bool nodeNear(int nx, int nz, int ccx, int ccz) { int dx = 2 * nx + 1 - ccx, dz = 2 * nz + 1 - ccz, n = 2 * lodNear(); return !lodOn || dx * dx + dz * dz <= n * n; }
static void dropLod(uint64_t k) { auto it = lodDraw.find(k); if (it != lodDraw.end()) { deadMeshes.push_back(it->second.d.gm); lodDraw.erase(it); } }
static void queueNodeColumn(int nx, int nz) {
  if (!voxShow) return;
  for (int ny = 0; ny * 2 < grid->ncy; ny++) {
    bool want = false;
    for (int k = 0; k < 8 && !want; k++) want = needsMesh(2 * nx + (k & 1), 2 * ny + ((k >> 1) & 1), 2 * nz + (k >> 2));
    uint64_t key = lodKey(nx, ny, nz);
    if (want) lodPending.insert(key); else dropLod(key);
  }
}
static void remeshAll() {   // after a look change (cubeness): every resident chunk and LOD node is meshed again
  if (mapKind == MAP_WORLD && voxShow) { for (int c = 0; c < grid->nchunks; c++) meshPending.insert(c); for (auto& [k, it] : lodDraw) lodPending.insert(k); }
  else { std::vector<int> all; for (int c = 0; c < grid->nchunks; c++) all.push_back(c); remeshStatic(all); }
}
static bool lodReady(int nx, int nz) {
  for (int dz = -1; dz <= 2; dz++) for (int dx = -1; dx <= 2; dx++) if (!grid->columnResident(2 * nx + dx, 2 * nz + dz)) return false;
  return true;
}
// ---- background streaming: generate + mesh on a low-priority pool while the frame renders.
// The frame thread only commits finished columns and uploads finished meshes, under a small time budget.
struct BgGen { int cx, cz; double ms = 0; std::vector<ChunkBuild> b; std::unique_ptr<grass::ColSurf> surf; };
static uint64_t colKeyOf(int cx, int cz);
static void colOfKey(uint64_t k, int& cx, int& cz) { cx = (int)(int32_t)(k >> 32); cz = (int)(int32_t)(k & 0xFFFFFFFFu); }
static grass::System grassSys; static std::unordered_set<uint64_t> grassDirtyCols;   // columns whose grass surface must be re-read from the grid
struct BgMesh { int slot, cx, cy, cz; bool ok = false; double ms = 0; MeshData md; };
struct BgLod { uint64_t key; bool ok = false; double ms = 0; MeshData md; };
static std::vector<BgGen> bgGen; static std::vector<BgMesh> bgMesh; static std::vector<BgLod> bgLod;
static std::deque<BgMesh> upQ; static std::deque<BgLod> upLodQ; static std::deque<BgGen> commitQ;

static bool bgLaunched = false; static double uploadBudgetMs = 2.5;
static void bgWait() { if (bgLaunched) bgTask().wait(); }
static void bgReset() { bgWait(); bgLaunched = false; bgGen.clear(); bgMesh.clear(); bgLod.clear(); upQ.clear(); upLodQ.clear(); commitQ.clear(); }
static void placeStatic(int ci, int cx, int cy, int cz, const MeshData& md) {
  DrawItem d{}; d.gm = R.upload(md);
  float m[16] = { (float)VS, 0, 0, 0, 0, (float)VS, 0, 0, 0, 0, (float)VS, 0, 0, 0, 0, 1 };
  memcpy(d.model, m, sizeof m); float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(d.nrm, I, sizeof I);
  d.org[0] = cx * CS * VS; d.org[1] = cy * CS * VS; d.org[2] = cz * CS * VS; d.r = float(CS * VS * 0.9);
  staticDraw[ci] = d;
}
static void placeLod(uint64_t k, const MeshData& md) {
  int nx, ny, nz; lodDecode(k, nx, ny, nz);
  LodItem it{}; it.nx = nx; it.ny = ny; it.nz = nz; DrawItem& d = it.d; d.gm = ::R.upload(md);
  float s2 = float(VS * 2); float m[16] = { s2, 0, 0, 0, 0, s2, 0, 0, 0, 0, s2, 0, 0, 0, 0, 1 }; memcpy(d.model, m, sizeof m);
  float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(d.nrm, I, sizeof I);
  d.org[0] = nx * 2 * CS * VS; d.org[1] = ny * 2 * CS * VS; d.org[2] = nz * 2 * CS * VS; d.r = float(2 * CS * VS * 0.9);
  lodDraw[k] = it;
}
static void streamAsync(V3 E, int ccx, int ccz) {
  double cm = CS * VS; auto ema = [](double& a, double x) { a = a > 0 ? a * 0.8 + 0.2 * x : x; };
  // 1. collect a finished batch: meshes go to the upload queues first, then the new columns commit (evicting old slots)
  if (bgLaunched && bgTask().done()) {
    bgLaunched = false;
    double gs = 0, ms = 0, ls = 0; int gn = 0, mn = 0, ln = 0;
    for (auto& m : bgMesh) { ms += m.ms; mn++; upQ.push_back(std::move(m)); }
    for (auto& l : bgLod) { ls += l.ms; ln++; upLodQ.push_back(std::move(l)); }
    if (mn) ema(sstat.meshMsPerChunk, ms / mn); if (ln) ema(sstat.lodMs, ls / ln);
    for (auto& g : bgGen) { gs += g.ms; gn++; commitQ.push_back(std::move(g)); }
    if (gn) ema(sstat.genMsPerCol, gs / gn);
    bgGen.clear(); bgMesh.clear(); bgLod.clear();
  }
  // 1b. commit generated columns in batch order, under a budget so one batch never lands in one frame
  // only while the pool is idle: a commit is a grid write and would otherwise wait on the running batch
  if (!bgLaunched) { double tc = now(); std::vector<int> evicted; std::unordered_set<uint64_t> touched; sstat.genThisFrame = 0;
    while (!commitQ.empty() && (now() - tc) * 1000 < 1.5) {
      BgGen g = std::move(commitQ.front()); commitQ.pop_front();
      if (g.b.empty() || grid->columnResident(g.cx, g.cz)) continue;
      evicted.clear(); grid->commitColumn(g.cx, g.cz, g.b, evicted); bool edited = applyEdits(g.cx, g.cz);
      for (int c : evicted) { dropStatic(c); meshPending.erase(c); }
      if (g.surf && !edited) grassSys.setColumn(g.cx, g.cz, *g.surf, grid->ncz); else grassDirtyCols.insert(colKeyOf(g.cx, g.cz));
      sstat.genThisFrame++;
      for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) touched.insert(((uint64_t)(uint32_t)(g.cx + dx) << 32) | (uint32_t)(g.cz + dz));
    }
    // neighbours shared by several new columns are queued once; LOD nodes once per node, not once per column
    std::unordered_set<uint64_t> nodes;
    for (uint64_t k : touched) {
      int cx = (int)(int32_t)(k >> 32), cz = (int)(int32_t)(k & 0xFFFFFFFFu), nx = floorDiv(cx, 2), nz = floorDiv(cz, 2);
      if (nodeNear(nx, nz, ccx, ccz)) queueColumnMeshes(cx, cz);
      else nodes.insert(((uint64_t)(uint32_t)nx << 32) | (uint32_t)nz);
    }
    for (uint64_t k : nodes) { int nx = (int)(int32_t)(k >> 32), nz = (int)(int32_t)(k & 0xFFFFFFFFu); if (lodReady(nx, nz)) queueNodeColumn(nx, nz); }
  }
  // 2. upload finished meshes, nearest-first order is already in the queues; stop at the budget
  double t0 = now(); sstat.meshThisFrame = 0;
  while (!upQ.empty() && (now() - t0) * 1000 < uploadBudgetMs) {
    BgMesh m = std::move(upQ.front()); upQ.pop_front();
    if (grid->slotOf(m.cx, m.cy, m.cz) != m.slot) continue;                       // column was evicted while queued
    if (!nodeNear(floorDiv(m.cx, 2), floorDiv(m.cz, 2), ccx, ccz)) continue;     // now covered by LOD
    dropStatic(m.slot); if (m.ok) placeStatic(m.slot, m.cx, m.cy, m.cz, m.md);
    sstat.meshThisFrame++;
  }
  while (!upLodQ.empty() && (now() - t0) * 1000 < uploadBudgetMs) {
    BgLod l = std::move(upLodQ.front()); upLodQ.pop_front();
    int nx, ny, nz; lodDecode(l.key, nx, ny, nz);
    if (!lodReady(nx, nz) || nodeNear(nx, nz, ccx, ccz)) continue;
    dropLod(l.key); if (l.ok) placeLod(l.key, l.md);
  }
  for (int c : grid->dirty) { if (voxShow) meshPending.insert(c); int cx, cy, cz; grid->slotChunk(c, cx, cy, cz); grassDirtyCols.insert(colKeyOf(cx, cz)); }
  grid->dirty.clear();
  { double tg = now(); grass::ColSurf cs;   // edited columns: re-read the top surface for the grass
    for (auto it = grassDirtyCols.begin(); it != grassDirtyCols.end() && (now() - tg) * 1000 < 1.0;) {
      int cx, cz; colOfKey(*it, cx, cz); if (grid->columnResident(cx, cz)) { grass::surfaceOfGrid(*grid, cx, cz, cs); grassSys.setColumn(cx, cz, cs, grid->ncz); }
      it = grassDirtyCols.erase(it);
    } }
  // 3. launch the next batch when the pool is idle; batches aim at ~12 ms of pool wall time
  if (bgLaunched) return;
  int nt = bgTask().pool.nthreads; const double target = 12.0;
  int K = commitQ.size() > 96 ? 0 : std::min({ (int)genTodo.size(), 256, std::max(nt, (int)(target / std::max(0.05, sstat.genMsPerCol) * nt)) });
  for (int i = 0; i < K; i++) { auto c = genTodo.back(); genTodo.pop_back(); bgGen.push_back({ c.first, c.second }); }
  if (upQ.size() < 512) {
    std::vector<std::pair<double, int>> ready; std::vector<int> farDrop;
    for (int c : meshPending) if (meshReady(c)) {
      int cx, cy, cz; grid->slotChunk(c, cx, cy, cz);
      if (!nodeNear(floorDiv(cx, 2), floorDiv(cz, 2), ccx, ccz)) { farDrop.push_back(c); continue; }
      double dx = (cx + 0.5) * cm - E.x, dy = (cy + 0.5) * cm - E.y, dz = (cz + 0.5) * cm - E.z;
      ready.push_back({ dx * dx + dy * dy + dz * dz, c });
    }
    for (int c : farDrop) meshPending.erase(c);
    int M = std::min((int)ready.size(), std::max(nt, (int)(target / std::max(0.05, sstat.meshMsPerChunk) * nt)));
    std::partial_sort(ready.begin(), ready.begin() + M, ready.end());
    for (int i = 0; i < M; i++) { int c = ready[i].second; meshPending.erase(c); BgMesh m; m.slot = c; grid->slotChunk(c, m.cx, m.cy, m.cz); bgMesh.push_back(std::move(m)); }
  }
  if (lodOn && !lodPending.empty() && upLodQ.size() < 256) {
    std::vector<std::pair<double, uint64_t>> lr;
    for (uint64_t k : lodPending) { int nx, ny, nz; lodDecode(k, nx, ny, nz); if (!lodReady(nx, nz) || nodeNear(nx, nz, ccx, ccz)) continue;
      double dx = (nx + 0.5) * 2 * cm - E.x, dz = (nz + 0.5) * 2 * cm - E.z; lr.push_back({ dx * dx + dz * dz, k }); }
    int L = std::min((int)lr.size(), std::max(nt, (int)(target * 0.6 / std::max(0.2, sstat.lodMs) * nt)));
    std::partial_sort(lr.begin(), lr.begin() + L, lr.end());
    for (int i = 0; i < L; i++) { lodPending.erase(lr[i].second); BgLod l; l.key = lr[i].second; bgLod.push_back(std::move(l)); }
  }
  if (bgGen.empty() && bgMesh.empty() && bgLod.empty()) return;
  int nG = (int)bgGen.size(), nM = (int)bgMesh.size(), nL = (int)bgLod.size(), ncy = grid->ncy; wg::Params wp = wgp; VoxelGrid* g = grid.get();
  bgLaunched = true;
  bgTask().launch([=] {
    bgTask().pool.parallel_for(nG + nM + nL, [&](int i, int) {
      double a = now();
      if (i < nG) { auto& j = bgGen[i]; wg::generateColumn(wp, ncy, j.cx, j.cz, j.b); if (!j.b.empty()) { j.surf = std::make_unique<grass::ColSurf>(); grass::surfaceOfBuilds(j.b, *j.surf); } j.ms = (now() - a) * 1000; }
      else if (i < nG + nM) { auto& m = bgMesh[i - nG]; if (needsMesh(m.cx, m.cy, m.cz)) m.ok = sn::meshChunk(*g, m.cx, m.cy, m.cz, m.md); m.ms = (now() - a) * 1000; }
      else { auto& l = bgLod[i - nG - nM]; int nx, ny, nz; lodDecode(l.key, nx, ny, nz); l.ok = sn::meshChunk(*g, 2 * nx, 2 * ny, 2 * nz, l.md, 2); l.ms = (now() - a) * 1000; }
    });
  });
}
static void streamUpdate(V3 E, double genBudgetMs, double meshBudgetMs, bool sync = false) {
  double cm = CS * VS; int ccx = (int)std::floor(E.x / cm), ccz = (int)std::floor(E.z / cm), R = streamRadius();
  if (ccx != lastCCX || ccz != lastCCZ) {
    double tcross = now(); struct CrossT { double* o; double t; ~CrossT() { *o = (now() - t) * 1000; } } crossT{ &crossMsLast, tcross };
    lastCCX = ccx; lastCCZ = ccz; genTodo.clear();
    for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) if (dx * dx + dz * dz <= R * R && !grid->columnResident(ccx + dx, ccz + dz)) genTodo.push_back({ ccx + dx, ccz + dz });
    std::sort(genTodo.begin(), genTodo.end(), [&](auto& a, auto& b) { int da = (a.first - ccx) * (a.first - ccx) + (a.second - ccz) * (a.second - ccz), db = (b.first - ccx) * (b.first - ccx) + (b.second - ccz) * (b.second - ccz); return da > db; });
    if (lodOn) {
      std::vector<int> drop;
      for (auto& [slot, d] : staticDraw) { int cx, cy, cz; grid->slotChunk(slot, cx, cy, cz); if (!nodeNear(floorDiv(cx, 2), floorDiv(cz, 2), ccx, ccz)) drop.push_back(slot); }
      for (int sl : drop) dropStatic(sl);
      std::vector<uint64_t> ldrop;
      for (auto& [k, it] : lodDraw) { int dx = 2 * it.nx + 1 - ccx, dz = 2 * it.nz + 1 - ccz; if (nodeNear(it.nx, it.nz, ccx, ccz) || dx * dx + dz * dz > R * R) ldrop.push_back(k); }
      for (auto k : ldrop) dropLod(k);
      int NR = R / 2 + 1; nodeScan.clear();
      for (int nz = floorDiv(ccz, 2) - NR; nz <= floorDiv(ccz, 2) + NR; nz++) for (int nx = floorDiv(ccx, 2) - NR; nx <= floorDiv(ccx, 2) + NR; nx++) nodeScan.push_back({ nx, nz });
      int hx = floorDiv(ccx, 2), hz = floorDiv(ccz, 2);   // farthest first: the scan pops from the back
      std::sort(nodeScan.begin(), nodeScan.end(), [&](auto& a, auto& b) { return (a.first - hx) * (a.first - hx) + (a.second - hz) * (a.second - hz) > (b.first - hx) * (b.first - hx) + (b.second - hz) * (b.second - hz); });
    }
  }
  // the node scan after a crossing runs under a budget, nearest nodes first, so a teleport never stalls a frame
  if (lodOn && !nodeScan.empty()) {
    double tn = now();
    while (!nodeScan.empty() && (sync || (now() - tn) * 1000 < 1.5)) {
      int nx = nodeScan.back().first, nz = nodeScan.back().second; nodeScan.pop_back();
      {
        bool nearN = nodeNear(nx, nz, ccx, ccz);
        if (nearN) { for (int k = 0; k < 4; k++) { int cx = 2 * nx + (k & 1), cz = 2 * nz + (k >> 1); bool has = false; for (int cy = 0; cy < grid->ncy && !has; cy++) { int sl = grid->slotOf(cx, cy, cz); has = sl >= 0 && staticDraw.count(sl); } if (!has) queueColumnMeshes(cx, cz); } }
        else if (lodReady(nx, nz)) { bool any = false; for (int ny = 0; ny * 2 < grid->ncy && !any; ny++) any = lodDraw.count(lodKey(nx, ny, nz)) > 0; if (!any) queueNodeColumn(nx, nz); }
      }
    }
  }
  if (!sync) { streamAsync(E, ccx, ccz); sstat.backlog = (int)genTodo.size() + (int)bgGen.size() + (int)commitQ.size(); sstat.meshBacklog = (int)meshPending.size() + (int)upQ.size(); sstat.lodBacklog = (int)lodPending.size() + (int)upLodQ.size(); return; }
  bgReset();
  int nt = jobs().nthreads;
  // ---- generate the nearest missing columns on every thread
  int K = sync ? (int)genTodo.size() : std::max(nt, (int)(genBudgetMs / std::max(0.02, sstat.genMsPerCol) * nt));
  K = std::min({ K, (int)genTodo.size(), sync ? 1 << 30 : 512 });
  sstat.genThisFrame = 0;
  if (K > 0) {
    std::vector<std::pair<int, int>> cols(genTodo.end() - K, genTodo.end()); genTodo.resize(genTodo.size() - K);
    std::vector<std::vector<ChunkBuild>> builds(K);
    double t0 = now();
    int ncy = grid->ncy;
    jobs().parallel_for(K, [&](int i, int) { if (!grid->columnResident(cols[i].first, cols[i].second)) wg::generateColumn(wgp, ncy, cols[i].first, cols[i].second, builds[i]); });
    double ms = (now() - t0) * 1000;
    sstat.genMsPerCol = sstat.genMsPerCol > 0 ? sstat.genMsPerCol * 0.8 + 0.2 * ms * nt / K : ms * nt / K;
    std::vector<int> evicted;
    for (int i = 0; i < K; i++) {
      if (builds[i].empty()) continue;
      grass::ColSurf gsurf; grass::surfaceOfBuilds(builds[i], gsurf);
      evicted.clear(); grid->commitColumn(cols[i].first, cols[i].second, builds[i], evicted);
      if (applyEdits(cols[i].first, cols[i].second)) grassDirtyCols.insert(colKeyOf(cols[i].first, cols[i].second)); else grassSys.setColumn(cols[i].first, cols[i].second, gsurf, grid->ncz);
      for (int c : evicted) { dropStatic(c); meshPending.erase(c); }
      sstat.genThisFrame++;
    }
    for (int i = 0; i < K; i++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
      int cx = cols[i].first + dx, cz = cols[i].second + dz, nx = floorDiv(cx, 2), nz = floorDiv(cz, 2);
      if (nodeNear(nx, nz, ccx, ccz)) queueColumnMeshes(cx, cz);
      else if (lodReady(nx, nz)) queueNodeColumn(nx, nz);
    }
  }
  for (int c : grid->dirty) if (voxShow) meshPending.insert(c);
  grid->dirty.clear();
  // ---- mesh the nearest ready chunks on every thread
  std::vector<std::pair<double, int>> ready;
  std::vector<int> farDrop;
  for (int c : meshPending) if (meshReady(c)) {
    int cx, cy, cz; grid->slotChunk(c, cx, cy, cz);
    if (!nodeNear(floorDiv(cx, 2), floorDiv(cz, 2), ccx, ccz)) { farDrop.push_back(c); continue; }
    double dx = (cx + 0.5) * cm - E.x, dy = (cy + 0.5) * cm - E.y, dz = (cz + 0.5) * cm - E.z;
    ready.push_back({ dx * dx + dy * dy + dz * dz, c });
  }
  int M = sync ? (int)ready.size() : std::max(nt, (int)(meshBudgetMs / std::max(0.05, sstat.meshMsPerChunk) * nt));
  M = std::min(M, (int)ready.size());
  sstat.meshThisFrame = 0;
  if (M > 0) {
    std::partial_sort(ready.begin(), ready.begin() + M, ready.end());
    std::vector<int> list; for (int i = 0; i < M; i++) { list.push_back(ready[i].second); meshPending.erase(ready[i].second); }
    double t0 = now(); remeshStatic(list); double ms = (now() - t0) * 1000;
    sstat.meshMsPerChunk = sstat.meshMsPerChunk > 0 ? sstat.meshMsPerChunk * 0.8 + 0.2 * ms * nt / M : ms * nt / M;
    sstat.meshThisFrame = M;
  }
  for (int c : farDrop) meshPending.erase(c);
  // ---- LOD super-chunks, nearest first
  if (lodOn && !lodPending.empty()) {
    std::vector<std::pair<double, uint64_t>> lr;
    for (uint64_t k : lodPending) { int nx, ny, nz; lodDecode(k, nx, ny, nz); if (!lodReady(nx, nz) || nodeNear(nx, nz, ccx, ccz)) continue;
      double dx = (nx + 0.5) * 2 * cm - E.x, dz = (nz + 0.5) * 2 * cm - E.z; lr.push_back({ dx * dx + dz * dz, k }); }
    int L = sync ? (int)lr.size() : std::min((int)lr.size(), std::max(nt, (int)(meshBudgetMs * 0.6 / std::max(0.2, sstat.lodMs) * nt)));
    if (L > 0) {
      std::partial_sort(lr.begin(), lr.begin() + L, lr.end());
      std::vector<MeshData> md(L); std::vector<char> ok(L, 0);
      double t0 = now();
      jobs().parallel_for(L, [&](int i, int) { int nx, ny, nz; lodDecode(lr[i].second, nx, ny, nz); ok[i] = sn::meshChunk(*grid, 2 * nx, 2 * ny, 2 * nz, md[i], 2); });
      double ms = (now() - t0) * 1000; sstat.lodMs = sstat.lodMs > 0 ? sstat.lodMs * 0.8 + 0.2 * ms * nt / L : ms * nt / L;
      for (int i = 0; i < L; i++) {
        uint64_t k = lr[i].second; lodPending.erase(k); dropLod(k);
        if (!ok[i]) continue;
        int nx, ny, nz; lodDecode(k, nx, ny, nz);
        LodItem it{}; it.nx = nx; it.ny = ny; it.nz = nz; DrawItem& d = it.d; d.gm = ::R.upload(md[i]);
        float s2 = float(VS * 2); float m[16] = { s2, 0, 0, 0, 0, s2, 0, 0, 0, 0, s2, 0, 0, 0, 0, 1 }; memcpy(d.model, m, sizeof m);
        float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(d.nrm, I, sizeof I);
        d.org[0] = nx * 2 * CS * VS; d.org[1] = ny * 2 * CS * VS; d.org[2] = nz * 2 * CS * VS; d.r = float(2 * CS * VS * 0.9);
        lodDraw[k] = it;
      }
    }
  }
  sstat.backlog = (int)genTodo.size(); sstat.meshBacklog = (int)meshPending.size(); sstat.lodBacklog = (int)lodPending.size();
}
// find dry, gentle land near the origin for the spawn
static V3 findSpawn() {
  for (int r = 0; r < 400; r++) for (int k = 0; k < std::max(1, r * 6); k++) {
    double a = k * 6.2831853 / std::max(1, r * 6), x = std::cos(a) * r * 12.0, z = std::sin(a) * r * 12.0;
    double h = ft::heightAt(wgp, x, z);
    if (h < wgp.seaY + 1.2 * wgp.amp + 0.3 || h > wgp.seaY + 14 * wgp.amp) continue;
    double s = std::fabs(ft::heightAt(wgp, x + 2, z) - h) + std::fabs(ft::heightAt(wgp, x, z + 2) - h);
    if (s > 0.6) continue;
    return v3(x, h, z);
  }
  return v3(0, wgp.seaY + 2, 0);
}

static void teardownMap() {
  bgReset(); freeDeadMeshes(-1);
  saveEdits();
  if (world && world->held.body) release(false);
  gheld = -1;
  if (fluid) { fluid->release(); fluid.reset(); }
  vwater.release(); vwaterInit = false; sparks.clear(); flashT = 0;
  gpu.reset();
  for (auto& [k, d] : staticDraw) R.destroy(d.gm);
  staticDraw.clear(); meshPending.clear(); genTodo.clear(); nodeScan.clear(); lastCCX = lastCCZ = INT_MIN;
  for (auto& [k, it] : lodDraw) R.destroy(it.d.gm);
  lodDraw.clear(); lodPending.clear();
  if (world) world->clear();
  world.reset();
  for (auto& [k, sh] : shapeCache) for (auto* m : sh->meshes) R.destroy(m);
  shapeCache.clear();
  grid.reset(); lamp = nullptr;
}
static double lastLoadMs = 0, libMs = 0;
static void ensureVoxelWater(); static void wfieldReset(); static bool ensureFluid();
static void loadMap(MapKind k) {
  teardownMap();
  mapKind = k; double t0 = now();
  if (k == MAP_ROOM) { setVoxelSize(0.01); buildRoomGrid(); }
  else {
    setVoxelSize(worldVS);
    wgp = wg::Params(); wgp.seed = nextSeed; wgp.trees = TREE_LEVELS[treeChoice]; wgp.heightM = std::min(96.0, VS * CS * 96); wgp.derive(); loadEdits();
    { double tl = now(); ft::buildLibrary(exeDir() + L"\\..\\..\\assets\\prefabs", wgp.seed); libMs = (now() - tl) * 1000; }
    int ncy = (int)std::ceil(wgp.heightM / (CS * VS));
    int W = std::clamp((int)std::ceil(2 * viewDist / (CS * VS)) + 4, 12, 200);
    grid = std::make_unique<VoxelGrid>(W, ncy, W, false, true);
    grid->beforeWrite = [] { bgWait(); };
    grassSys.reset(*grid); grassDirtyCols.clear();
    terr.clear(); terr.P = wgp;
    wfieldReset();
  }
  world = std::make_unique<World>(grid.get());
  player.fly = false; player.vel = {};
  if (k == MAP_WORLD) {
    V3 sp = findSpawn(); player.pos = v3(sp.x, std::ceil(sp.y / VS) * VS + 0.05, sp.z); player.yaw = 0.6; player.pitch = -0.08;
    streamUpdate(player.eye(), 0, 0, true);   // the whole view radius, synchronously, before the first frame
    { float all[6][4] = {}; for (auto& p : all) p[3] = 1; V3 e = player.eye(); double t0 = now();   // terrain around the spawn before the first frame
      do { terr.update(e.x, e.y, e.z, all); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } while ((terr.pendingTiles > 0 || terr.drawnTiles == 0) && now() - t0 < 6); }
    spawnWorldScene();
  } else {
    std::vector<int> all; for (int c = 0; c < grid->nchunks; c++) all.push_back(c);
    grid->dirty.clear(); remeshStatic(all);
    player.pos = v3(2.0, 0.17, 6.9); player.yaw = 0.75; player.pitch = -0.18; spawnRoomScene();
    rebuildGPU(propPS);
  }
  if (k == MAP_ROOM) ensureVoxelWater();   // allocate the water grid at load, not on the first pour
  if (k == MAP_WORLD) {                     // both waters ready round the spawn at load, so the first pour never hitches
    V3 c = player.pos; int W = 256, H = 96;
    vwater.initWindow(*grid, W, H, W, (int)std::floor(c.x / PS) - W / 2, (int)std::floor(c.y / PS) - H / 3, (int)std::floor(c.z / PS) - W / 2); vwaterInit = true;
    ensureFluid(); rebuildGPU(propPS);
    seaSys.seaY = wgp.seaY; seaSys.reset(player.pos.x, player.pos.z);   // sea ground round the spawn, still water
  }
  kinDirty = true; inMenu = false; prevEye = player.eye();
  lastLoadMs = (now() - t0) * 1000;
  char buf[200];
  if (k == MAP_WORLD) snprintf(buf, sizeof buf, "world seed %u, %.1f cm voxels, %.0f m view: generated + meshed in %.0f ms", wgp.seed, VS * 100, viewDist, lastLoadMs);
  else snprintf(buf, sizeof buf, "%s loaded in %.0f ms", "room", lastLoadMs);
  say(buf);
}

// ======================================================================= GPU props
static void buildPropTypes() {
  std::function<Def()> mk[4] = { defs::pblock, defs::pbrick, defs::pball, defs::pcan };
  for (auto& f : mk) {
    PropType t; t.body = buildBody(f());
    MeshData md; sn::meshChunk(*t.body->grid, 0, 0, 0, md); GpuMesh* gm = R.upload(md);
    t.vao = gm->vao; t.indexCount = gm->count; t.body->meshes.push_back(gm); propTypes.push_back(t);
  }
}
static void rebuildGPU(double ps) {
  propPS = ps; gheld = -1; if (fluid && mapKind != MAP_WORLD) fluid->release(); gpu.reset();
  auto g = std::make_unique<GPUProps>(&propTypes, ps);
  g->worldMap = mapKind == MAP_WORLD;
  if (!g->init(*grid)) { { GLint mb = 0; glGetIntegerv(0x90DB, &mb); say("GPU props failed (max compute SSBOs " + std::to_string(mb) + "): " + g->error); } OutputDebugStringA(g->error.c_str()); return; }
  gpu = std::move(g);
  if (mapKind == MAP_WORLD) { gpu->spawn(1, v3(0, 0, 0), v3(1, 1, 1)); gpu->step(1); gpu->clear(); }   // driver compiles the kernels now, not on the first spawn
  if (fluid && mapKind != MAP_WORLD) fluid->buf[11] = gpu->buf[12];
}
static void spawnProps(int n) {
  if (!gpu) { say("GPU props failed to start"); return; }
  if (mapKind == MAP_WORLD) {   // in front of the player, above ground and water
    Basis B = camBasis(player.yaw, 0); V3 c = player.eye() + B.f * 4; double g = std::max(wg::heightAt(wgp, c.x, c.z), wgp.seaY);
    int k = gpu->spawn(n, v3(c.x - 1.5, g + 0.8, c.z - 1.5), v3(c.x + 1.5, g + 2.2, c.z + 1.5));
    kinDirty = true; say("+" + std::to_string(k) + " GPU props (" + std::to_string(gpu->n) + ")"); return;
  }
  V3 c = v3(4.16, 0, 4.16);
  int k = gpu->spawn(n, v3(c.x - 1.1, 1.4, c.z - 1.1), v3(c.x + 1.1, 2.6, c.z + 1.1));
  kinDirty = true; say("+" + std::to_string(k) + " GPU props (" + std::to_string(gpu->n) + ")");
}

// ======================================================================= picking / interaction
struct Pick { double t = 1e9; bool hit = false; RayHit h{}; RigidBody* body = nullptr; int gpuIdx = -1; };
static Pick pick(V3 E, V3 d, double reach = REACH) {
  Pick best; RayHit h;
  if (grid->raycast(E.x / VS, E.y / VS, E.z / VS, d.x, d.y, d.z, reach / VS, h)) { best.hit = true; best.t = h.t * VS; best.h = h; }
  for (auto& up : world->bodies) {
    RigidBody* b = up.get(); const double* a = b->aabb; double t0 = 0, t1 = best.hit ? best.t : reach; bool ok = true;
    double e[3] = { E.x, E.y, E.z }, dd[3] = { d.x, d.y, d.z };
    for (int k = 0; k < 3 && ok; k++) {
      if (std::fabs(dd[k]) < 1e-9) { if (e[k] < a[k] || e[k] > a[k + 3]) ok = false; continue; }
      double ta = (a[k] - e[k]) / dd[k], tb = (a[k + 3] - e[k]) / dd[k]; if (ta > tb) std::swap(ta, tb); t0 = std::max(t0, ta); t1 = std::min(t1, tb); if (t0 > t1) ok = false;
    }
    if (!ok) continue;
    V3 l = b->toLocal(E) + b->s->com, dl = tmul(b->R, d);
    if (b->s->grid->raycast(l.x / VS, l.y / VS, l.z / VS, dl.x, dl.y, dl.z, (best.hit ? best.t : reach) / VS, h) && (!best.hit || h.t * VS < best.t)) { best.hit = true; best.t = h.t * VS; best.h = h; best.body = b; }
  }
  if (gpu && gpu->latestN) {
    int N = std::min(gpu->latestN, gpu->n); const float* L = gpu->latest.data();
    for (int i = 0; i < N; i++) {
      V3 c = v3(L[i * 4], L[i * 4 + 1], L[i * 4 + 2]) - E; double t = dot(c, d); if (t < 0 || t > (best.hit ? best.t : reach)) continue;
      int ty = (int)(L[i * 4 + 3] / 16); if (ty < 0 || ty >= (int)propTypes.size()) continue;
      double r = propTypes[ty].radius * 0.8, d2 = dot(c, c) - t * t; if (d2 > r * r) continue;
      double th = t - std::sqrt(r * r - d2); if (!best.hit || th < best.t) { best.hit = true; best.t = th; best.body = nullptr; best.gpuIdx = i; }
    }
  }
  return best;
}
static void grab() {
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye(); Pick p = pick(E, B.f); if (!p.hit) return;
  if (p.gpuIdx >= 0) { gheld = p.gpuIdx; gheldDist = std::clamp(p.t, 0.6, 2.0); say("grabbed GPU prop #" + std::to_string(gheld)); return; }
  if (!p.body) return;
  auto& h = world->held; RigidBody* b = p.body; h.body = b; h.lp = b->toLocal(E + B.f * p.t); h.dist = std::clamp(p.t, 0.6, 2.0);
  h.relQ = qmul(qconj(qy(player.yaw)), b->q); h.camYawQ = qy(player.yaw); h.hasTarget = false; b->held = true; world->wake(b);
  char buf[128]; snprintf(buf, sizeof buf, "grabbed %s (%.2f kg)", b->s->name.c_str(), b->s->mass); say(buf);
}
static void release(bool throwIt) {
  V3 f = camBasis(player.yaw, player.pitch).f;
  if (gheld >= 0) { if (throwIt && gpu) gpu->throwProp(gheld, f * 9); gheld = -1; return; }
  RigidBody* b = world->held.body; if (!b) return; b->held = false; world->held.body = nullptr;
  if (throwIt) { double dv = std::min(10.0, 30 / b->s->mass); b->v = b->v + f * dv; }
  b->lastV = b->v;   // a throw is not an impact
}
static void worldDab(groundedit::Tool tool, V3 c, double radius, double strength, double level);
static void worldTouch(bool add) {   // the world has no loose voxels: B and Q pile up and dig a little where you look
  Basis B = camBasis(player.yaw, player.pitch); Pick p = pick(player.eye(), B.f); if (!p.hit || p.body || p.gpuIdx >= 0) return;
  V3 c = player.eye() + B.f * p.t; worldDab(add ? groundedit::RAISE : groundedit::DIG, c, 0.5, 1, 0);
}
static void placeVoxel(int size) {
  if (mapKind == MAP_WORLD) { worldTouch(true); return; }
  Basis B = camBasis(player.yaw, player.pitch); Pick p = pick(player.eye(), B.f); if (!p.hit || p.body || p.gpuIdx >= 0) return;
  int x = p.h.x + p.h.nx, y = p.h.y + p.h.ny, z = p.h.z + p.h.nz, o = size / 2;
  grid->beginEdit();
  for (int k = 0; k < size; k++) for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) {
    int X = size == 1 ? x : x + (p.h.nx ? p.h.nx * i : i - o), Y = size == 1 ? y : y + (p.h.ny ? p.h.ny * j : j - o), Z = size == 1 ? z : z + (p.h.nz ? p.h.nz * k : k - o);
    grid->setVoxel(X, Y, Z, (uint8_t)brushMat);
  }
  grid->endEdit();
  char buf[128]; snprintf(buf, sizeof buf, "placed %dcm at (%d,%d,%d) occ=%d", size, x, y, z, grid->isOcc(x, y, z)); say(buf);
  for (auto& b : world->bodies) world->wake(b.get()); if (gpu) gpu->uploadStatic(*grid);
}
static void removeVoxel() {
  if (mapKind == MAP_WORLD) { worldTouch(false); return; }
  Basis B = camBasis(player.yaw, player.pitch); Pick p = pick(player.eye(), B.f); if (!p.hit || p.body || p.gpuIdx >= 0) return;
  grid->setVoxel(p.h.x, p.h.y, p.h.z, 0); for (auto& b : world->bodies) world->wake(b.get()); if (gpu) gpu->uploadStatic(*grid);
}

// ======================================================================= terraforming (all maps)
static bool terraform = false; static int tfMode = 0; static double tfRadius = 0.25, tfStrength = 0.6, tfLast = 0; static bool tfL = false, tfR = false;
// the streamed world keeps what was dug as a height offset (groundedit.h), saved per seed; the room changes its voxels
static double editsSaveT = 0;
static uint64_t colKeyOf(int cx, int cz) { return ((uint64_t)(uint32_t)cx << 32) | (uint32_t)cz; }
static std::wstring editsPath() { wchar_t b[96]; swprintf(b, 96, L"\\..\\..\\saves\\world_%u%s.ground", wgp.seed, testRun ? L"_test" : L""); return exeDir() + b; }
static void saveEdits() {
  auto& E = groundedit::edits(); if (!E.dirty || mapKind != MAP_WORLD) return;
  CreateDirectoryW((exeDir() + L"\\..\\..\\saves").c_str(), nullptr); if (E.save(editsPath().c_str())) E.dirty = false; else say("could not save the dug ground");
}
static void loadEdits() { if (testRun && !testKeeps) { groundedit::edits().clear(); return; } groundedit::edits().load(editsPath().c_str()); }
// make the hidden voxels of one column match the height function, inside a box of voxels. Same sums as wg::generateColumn
static void refitVoxels(int x0, int z0, int x1, int z1) {
  const int st = std::clamp((int)std::lround(0.16 / VS), 1, 16); int gx0 = floorDiv(x0, st), gz0 = floorDiv(z0, st), GW = floorDiv(x1, st) + 2 - gx0, GH = floorDiv(z1, st) + 2 - gz0;
  std::vector<double> H((size_t)GW * GH); for (int k = 0; k < GH; k++) for (int i = 0; i < GW; i++) H[(size_t)k * GW + i] = wg::baseAt(wgp, (gx0 + i) * st * VS, (gz0 + k) * st * VS);
  grid->beginEdit();
  for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
    if (!grid->columnResident(floorDiv(x, 32), floorDiv(z, 32))) continue;
    double fx = (x + 0.5) / st - gx0, fz = (z + 0.5) / st - gz0; int ix = std::min(GW - 2, (int)fx), iz = std::min(GH - 2, (int)fz); double u = fx - ix, w = fz - iz; const double* r = &H[(size_t)iz * GW + ix];
    double h = (r[0] * (1 - u) + r[1] * u) * (1 - w) + (r[GW] * (1 - u) + r[GW + 1] * u) * w, X = (x + 0.5) * VS, Z = (z + 0.5) * VS;
    int base = (int)std::floor(h / VS), top = std::clamp((int)std::floor((h + groundedit::edits().at(X, Z)) / VS), 1, grid->ny - 3);
    uint8_t soil = h - wgp.seaY < 0.9 ? wg::M_SAND : wg::M_DIRT;
    for (int y = top + 1; y < grid->ny - 1 && grid->isOcc(x, y, z); y++) grid->setVoxel(x, y, z, 0);
    for (int y = top; y > 0 && !grid->isOcc(x, y, z); y--) grid->setVoxel(x, y, z, soil);
    if (top != base) { uint8_t m = grid->getMat(x, top, z); if (grass::kindOf(m)) grid->setVoxel(x, top, z, soil); }   // no turf on ground that was moved
  }
  grid->endEdit();
}
static bool applyEdits(int cx, int cz) {   // a column that was generated before the last dab catches up
  double s = CS * VS; if (!groundedit::edits().touches(cx * s, cz * s, (cx + 1) * s, (cz + 1) * s)) return false;
  refitVoxels(cx * CS, cz * CS, cx * CS + CS - 1, cz * CS + CS - 1); return true;
}
// after any terrain edit: GPU props' static field, voxel water solids (water flows into holes), sleeping bodies
static void syncAfterEdit(V3 c, double rr) {
  if (gpu) gpu->uploadStatic(*grid);
  if (vwaterInit) {
    int r2 = (int)std::ceil(rr / PS) + 2, X = (int)(c.x / PS) - vwater.ox, Y = (int)(c.y / PS) - vwater.oy, Z = (int)(c.z / PS) - vwater.oz;
    vwater.refreshBox(*grid, X - r2, Y - r2, Z - r2, X + r2, Y + r2, Z + r2);
  }
  for (auto& up : world->bodies) { const double* a = up->aabb; V3 q = v3(std::clamp(c.x, a[0], a[3]), std::clamp(c.y, a[1], a[4]), std::clamp(c.z, a[2], a[5])); if (len(q - c) < rr + 0.3) world->wake(up.get()); }
  kinDirty = true;
}
// dig or pile up the streamed world: everything that stands on, flows over or draws the ground is told
static void worldDab(groundedit::Tool tool, V3 c, double radius, double strength, double level) {
  auto land = [](double x, double z, double& h, double& slope) { wg::Sample s = wg::sample(wgp, x, z); h = s.h; slope = s.cont < 0.12 && s.h - wgp.seaY < 0.9 ? 0.65 : 1.5; };   // dry sand rests at 33 degrees, soil holds together
  groundedit::Box b = groundedit::dab(tool, c.x, c.z, std::max(radius, 0.35), strength, level, 1.0, wgp.heightM - 4.0, land); if (!b.changed) return;
  refitVoxels((int)std::floor(b.x0 / VS), (int)std::floor(b.z0 / VS), (int)std::ceil(b.x1 / VS), (int)std::ceil(b.z1 / VS));
  terr.invalidate(b.x0, b.z0, b.x1, b.z1); seaSys.groundChanged(b.x0, b.z0, b.x1, b.z1); wfieldStale();
  syncAfterEdit(c, std::max(b.x1 - b.x0, b.z1 - b.z0) * 0.5);
}
static void terraformApply(bool add) {
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye(); RayHit h;
  if (!grid->raycast(E.x / VS, E.y / VS, E.z / VS, B.f.x, B.f.y, B.f.z, 10.0 / VS, h)) return;
  if (mapKind == MAP_WORLD) { V3 c = E + B.f * (h.t * VS); worldDab(tfMode == 1 ? groundedit::SMOOTH : tfMode == 2 ? groundedit::LEVEL : add ? groundedit::RAISE : groundedit::DIG, c, tfRadius, 0.4 + 0.6 * tfStrength, c.y); return; }
  double Rv = std::clamp(tfRadius / VS, 1.5, 48.0); int R0 = (int)std::ceil(Rv) + 1;
  double off = (tfMode == 0 ? (add ? 0.35 : -0.15) : 0) * Rv;
  int cx = h.x + (int)std::lround(h.nx * off), cy = h.y + (int)std::lround(h.ny * off), cz = h.z + (int)std::lround(h.nz * off);
  uint8_t mat = (uint8_t)brushMat; int minY = 1, maxY = grid->ny - 2;
  struct Ch { int x, y, z; uint8_t m; }; std::vector<Ch> ch;
  auto ok = [&](int x, int y, int z) { return y >= minY && y <= maxY && (grid->streaming || (x >= 1 && z >= 1 && x < grid->nx - 1 && z < grid->nz - 1)); };
  double reach = Rv * (0.55 + 0.45 * tfStrength);
  for (int z = cz - R0; z <= cz + R0; z++) for (int y = cy - R0; y <= cy + R0; y++) for (int x = cx - R0; x <= cx + R0; x++) {
    if (!ok(x, y, z)) continue; double dx = x - cx, dy = y - cy, dz = z - cz, d = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (tfMode == 0) {
      if (d > reach) continue; bool occ = grid->isOcc(x, y, z);
      if (add && !occ) ch.push_back({ x, y, z, mat }); else if (!add && occ) ch.push_back({ x, y, z, 0 });
    } else if (tfMode == 1) {   // smooth: majority of the 3x3x3 neighbourhood decides
      if (d > Rv) continue; int n = 0; uint8_t nm = 0; for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (grid->isOcc(x + i, y + j, z + k)) { n++; if (!nm) nm = grid->getMat(x + i, y + j, z + k); }
      bool occ = grid->isOcc(x, y, z); double thr = 4 + 5 * (1 - tfStrength);
      if (occ && n <= 13 - thr * 0.5) ch.push_back({ x, y, z, 0 }); else if (!occ && n >= 14 + thr * 0.5 - 4) ch.push_back({ x, y, z, nm ? nm : mat });
    } else {   // flatten to the height of the clicked voxel
      if (std::sqrt(dx * dx + dz * dz) > Rv || std::fabs(dy) > Rv * 1.2) continue; bool occ = grid->isOcc(x, y, z);
      if (y > h.y && occ) ch.push_back({ x, y, z, 0 }); else if (y <= h.y && !occ && add == false) ch.push_back({ x, y, z, grid->getMat(h.x, h.y, h.z) ? grid->getMat(h.x, h.y, h.z) : mat });
    }
  }
  if (tfMode == 2 && add) { for (auto& c : ch) if (c.m == 0) c.m = 0; }   // RMB flatten: cut only
  if (ch.empty()) return;
  grid->beginEdit(); for (auto& c : ch) grid->setVoxel(c.x, c.y, c.z, c.m); grid->endEdit();
  syncAfterEdit(v3((cx + 0.5) * VS, (cy + 0.5) * VS, (cz + 0.5) * VS), Rv * VS);
}

// ======================================================================= prop catalogue, water, explosives (room)
static bool propsLoaded = false;
static void scanModels();
static void loadPropsCatalogue() { if (!propsLoaded) { propsLoaded = props::load(exeDir() + L"\\..\\..\\assets\\props\\props.atri"); scanModels(); } }
static std::shared_ptr<BodyShape> propShape(int i) {
  auto& e = props::cat().e[i]; std::string key = "prop:" + e.name;
  auto it = shapeCache.find(key); if (it != shapeCache.end()) return it->second;
  std::vector<MeshData> md; auto s = props::build(i, md);
  for (auto& m : md) if (m.nv) { s->meshes.push_back(R.upload(m)); s->meshOff.push_back({ 0, 0, 0 }); }
  shapeCache[key] = s; return s;
}
static V3 aimPoint(double ahead = 1.5) {
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye(); Pick p = pick(E, B.f, 6.0);
  return E + B.f * (p.hit ? p.t : ahead);
}
static RigidBody* spawnCatalogue(int i, bool silent) {
  if (!world || !props::cat().ok) return nullptr;
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye();
  auto s = propShape(i); RigidBody* b = add(s);
  double ext = len(s->lmax - s->lmin) * 0.5; Pick p = pick(E, B.f, 5.0);
  double t = p.hit ? std::max(0.35 + ext, p.t - ext - 0.05) : std::max(1.2, ext + 0.7);
  placeCenter(b, E + B.f * t, qy(player.yaw + (rand() % 628) / 100.0));
  b->armT = 1.0; world->wake(b); kinDirty = true;
  if (!silent) { char buf[160]; snprintf(buf, sizeof buf, "spawned %s (%.2f kg, %zu particles)", s->name.c_str(), s->mass, s->particles.size() / 3); say(buf); }
  return b;
}
// ---- in-house modeller: assets/models/*.mdl text models join the catalogue and hot-reload when the file changes
struct ModelFile { std::wstring path; std::string file; long long mtime = 0; mdl::Model m; std::map<std::string, double> ov; int entry = -1; };
static std::vector<ModelFile> models; static int modelSel = 0; static RigidBody* modelPreview = nullptr; static bool modelAutoPreview = true;
static std::wstring modelsDir() { return exeDir() + L"\\..\\..\\assets\\models"; }
static long long fileTime(const std::wstring& p) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) return 0; return ((long long)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime; }
static std::string readText(const std::wstring& p) { FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return {}; std::string s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); return s; }
static void compileModel(ModelFile& mf) {
  mf.mtime = fileTime(mf.path);
  mf.m = mdl::build(readText(mf.path), &mf.ov);
  if (!mf.m.err.empty()) return;
  mf.entry = props::addTris(mf.m.name, mf.m.cat, mf.m.flags, mf.m.pos, mf.m.mat);
  shapeCache.erase("prop:" + mf.m.name);
}
static void scanModels() {
  std::vector<ModelFile> found; WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((modelsDir() + L"\\*.mdl").c_str(), &fd);
  if (h != INVALID_HANDLE_VALUE) { do { ModelFile mf; mf.path = modelsDir() + L"\\" + fd.cFileName; std::wstring w = fd.cFileName; mf.file.assign(w.begin(), w.end());
    for (auto& o : models) if (o.path == mf.path) mf.ov = o.ov; found.push_back(mf); } while (FindNextFileW(h, &fd)); FindClose(h); }
  std::sort(found.begin(), found.end(), [](const ModelFile& a, const ModelFile& b) { return a.file < b.file; });
  models = found; for (auto& mf : models) compileModel(mf);
  modelSel = std::clamp(modelSel, 0, std::max(0, (int)models.size() - 1));
}
static RigidBody* spawnCatalogue(int i, bool silent);
static void previewModel(ModelFile& mf) {   // replace the preview body with the current build, at the same place
  if (!world || mf.entry < 0) return;
  V3 p; Q q; bool had = false;
  if (modelPreview) { for (auto& up : world->bodies) if (up.get() == modelPreview) { p = modelPreview->pos; q = modelPreview->q; had = true; } if (had) { if (world->held.body == modelPreview) world->held.body = nullptr; if (world->selected == modelPreview) world->selected = nullptr; world->removeBody(modelPreview); } modelPreview = nullptr; }
  RigidBody* b = spawnCatalogue(mf.entry, true); if (!b) return;
  if (had) { placeCenter(b, p + v3(0, 0.02, 0), q); }
  modelPreview = b; world->selected = b; kinDirty = true;
}
static void modelsTick() {   // hot reload: an agent saves the .mdl, the engine rebuilds it within half a second
  static double last = 0; double t = now(); if (t - last < 0.5) return; last = t;
  for (int i = 0; i < (int)models.size(); i++) { auto& mf = models[i]; if (fileTime(mf.path) == mf.mtime) continue;
    compileModel(mf);
    if (mf.m.err.empty()) { say("model reloaded: " + mf.m.name); if (modelAutoPreview && i == modelSel && modelPreview) previewModel(mf); } else say(mf.file + ": " + mf.m.err); }
}
static void saveModelParams(ModelFile& mf) {   // write slider values back as the params' defaults
  std::string s = readText(mf.path), out; size_t a = 0;
  while (a < s.size()) { size_t b = s.find('\n', a); if (b == std::string::npos) b = s.size(); std::string l = s.substr(a, b - a);
    std::vector<mdl::Tok> t; std::string e;
    if (mdl::tokenize(l, t, e) && t.size() == 5 && t[0].s == "param") { auto it = mf.ov.find(t[1].s); if (it != mf.ov.end()) { char nb[64]; snprintf(nb, sizeof nb, "%.4g", it->second);
      size_t p = l.find(t[2].s, l.find(t[1].s) + t[1].s.size()); if (p != std::string::npos) l = l.substr(0, p) + nb + l.substr(p + t[2].s.size()); } }
    out += l; if (b < s.size()) out += '\n'; a = b + 1; }
  FILE* f = _wfopen(mf.path.c_str(), L"wb"); if (f) { fwrite(out.data(), 1, out.size(), f); fclose(f); }
  mf.ov.clear(); compileModel(mf); say("saved " + mf.file);
}
static void newModelFile() {
  CreateDirectoryW(modelsDir().c_str(), nullptr);
  std::wstring p; for (int k = 1; k < 1000; k++) { p = modelsDir() + L"\\new_model_" + std::to_wstring(k) + L".mdl"; if (!fileTime(p)) break; }
  std::string name(p.begin() + p.rfind(L'\\') + 1, p.end() - 4);
  std::string s = "model \"" + name + "\"\ncategory models\nparam size 0.3 0.1 1.0\nmat oak\nbox size size*0.1 size round 0.01 at 0 size*0.05 0\nmat red fabric\nsphere size*0.3 at 0 size*0.1+size*0.3 0\n";
  FILE* f = _wfopen(p.c_str(), L"wb"); if (f) { fwrite(s.data(), 1, s.size(), f); fclose(f); }
  scanModels(); for (int i = 0; i < (int)models.size(); i++) if (models[i].path == p) modelSel = i;
  ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
// ---- water
static void ensureVoxelWater() { if (!vwaterInit && grid) { vwater.init(*grid); vwaterInit = true; } }
static std::wstring docsDir();
// World map: the GPU water collides with a fine 2 cm box (8.3 x 3.2 x 8.3 m) placed where you pour, and outside it with
// a coarse terrain height grid (0.25 m, 128 m square). Both are built on a background thread from the height function,
// so pouring and walking never hitch; the box follows the pours, the grid follows the player.
struct WaterField {
  static constexpr int HN = 512; static constexpr double HC = 0.25;
  std::thread th; std::atomic<bool> busy{ false }, ready{ false };
  double hx0 = 0, hz0 = 0, fx = 0, fy = 0, fz = 0;    // job result: grid origin, fine box origin
  bool stale = false; double curHx = 1e18, curHz = 1e18, curFx = 1e18, curFy = 0, curFz = 1e18; bool have = false;
  std::vector<float> hg; std::vector<uint32_t> bits; GLuint bitsBuf = 0;
  void join() { if (th.joinable()) th.join(); }
  ~WaterField() { join(); }
  // start a job: coarse grid centred on (cx, cz), fine box with its low corner at (bx, by, bz)
  bool request(double cx, double cz, double bx, double by, double bz) {
    if (busy) return false; join(); busy = true; ready = false;
    wg::Params P = wgp; hx0 = std::floor((cx - HN * HC / 2) / HC) * HC; hz0 = std::floor((cz - HN * HC / 2) / HC) * HC; fx = bx; fy = by; fz = bz;
    th = std::thread([this, P] {
      hg.resize((size_t)HN * HN);
      bgTask().pool.parallel_for(HN, [&](int z, int) { for (int x = 0; x < HN; x++) hg[(size_t)z * HN + x] = (float)wg::heightAt(P, hx0 + x * HC, hz0 + z * HC); });
      const int SX = 416, SY = 160, SZ = 416; bits.assign(((size_t)SX * SY * SZ + 31) / 32, 0);
      for (int z = 0; z < SZ; z++) for (int x = 0; x < SX; x++) {
        double wx = fx + (x + 0.5) * 0.02, wz = fz + (z + 0.5) * 0.02, gx = (wx - hx0) / HC, gz = (wz - hz0) / HC;
        int ix = std::clamp((int)std::floor(gx), 0, HN - 2), iz = std::clamp((int)std::floor(gz), 0, HN - 2); double ax = gx - ix, az = gz - iz;
        const float* r = &hg[(size_t)iz * HN + ix];
        double h = (r[0] * (1 - ax) + r[1] * ax) * (1 - az) + (r[HN] * (1 - ax) + r[HN + 1] * ax) * az;
        int top = std::min(SY, (int)std::ceil((h - fy) / 0.02 - 0.5));
        for (int y = 0; y < top; y++) { size_t i = (size_t)x + SX * ((size_t)y + (size_t)SY * z); bits[i >> 5] |= 1u << (i & 31); }
      }
      ready = true;
    });
    return true;
  }
  // frame thread: publish a finished job to the fluid
  void publish(GPUFluid* f) {
    if (!ready) return;
    join(); ready = false; busy = false;
    if (!bitsBuf) { glGenBuffers(1, &bitsBuf); glBindBuffer(GL_SHADER_STORAGE_BUFFER, bitsBuf); glBufferData(GL_SHADER_STORAGE_BUFFER, bits.size() * 4, nullptr, GL_DYNAMIC_DRAW); }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, bitsBuf); glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, bits.size() * 4, bits.data());
    curHx = hx0; curHz = hz0; curFx = fx; curFy = fy; curFz = fz; have = !stale; stale = false;
    if (f) { f->buf[11] = bitsBuf; f->setHeightGrid(hg, hx0, hz0, HC, HN); f->org[0] = (float)fx; f->org[1] = (float)fy; f->org[2] = (float)fz; }
  }
  bool gridCovers(double x, double z, double m) const { return have && x > curHx + m && z > curHz + m && x < curHx + HN * HC - m && z < curHz + HN * HC - m; }
  bool boxCovers(V3 lo, V3 hi) const { return have && lo.x > curFx + 0.3 && lo.z > curFz + 0.3 && hi.x < curFx + 8.0 && hi.z < curFz + 8.0 && lo.y > curFy + 0.3 && hi.y < curFy + 3.0; }
};
static WaterField wfield;
static void wfieldStale() { wfield.have = false; if (wfield.busy) wfield.stale = true; }   // the ground changed: read it again before it is next needed
static void wfieldReset() { wfield.stale = false; wfield.join(); wfield.busy = wfield.ready = false; wfield.have = false; }
static void wfieldAround(V3 at, bool wait) {   // fine box round `at` (ground a metre above its floor), grid round the player
  double g = wg::heightAt(wgp, at.x, at.z); V3 e = player.pos;
  if (wfield.busy) { if (!wait) return; wfield.join(); wfield.publish(fluid.get()); }   // finish the job in flight first
  wfield.request(e.x, e.z, at.x - 4.16, std::min(g, at.y) - 1.0, at.z - 4.16);
  if (wait) { wfield.join(); wfield.publish(fluid.get()); }
}
static bool ensureFluid() {
  if (fluid) return true;
  if (!gpu && mapKind != MAP_WORLD) { say("real water needs the GPU"); return false; }
  auto f = std::make_unique<GPUFluid>();
  if (mapKind == MAP_WORLD && !wfield.bitsBuf) wfieldAround(player.pos, true);
  if (!f->init(mapKind == MAP_WORLD ? wfield.bitsBuf : gpu->buf[12])) { say("fluid failed: " + f->error); OutputDebugStringA(f->error.c_str());
    if (FILE* ef = _wfopen((docsDir() + L"\\room_fluid_error.txt").c_str(), L"wb")) { fwrite(f->error.data(), 1, f->error.size(), ef); fclose(ef); } f->release(); return false; }
  if (mapKind == MAP_WORLD) { f->setHeightGrid(wfield.hg, wfield.curHx, wfield.curHz, WaterField::HC, WaterField::HN); f->org[0] = (float)wfield.curFx; f->org[1] = (float)wfield.curFy; f->org[2] = (float)wfield.curFz; }
  fluid = std::move(f); return true;
}
static void pourWater(V3 at, double size, int mode) {
  if (mapKind == MAP_NONE) return;
  V3 lo = v3(at.x - size / 2, at.y + 0.04, at.z - size / 2), hi = lo + v3(size, size, size);
  if (mapKind == MAP_ROOM) { lo.x = std::max(lo.x, 0.18); lo.z = std::max(lo.z, 0.18); hi.x = std::min(hi.x, 8.14); hi.z = std::min(hi.z, 8.14); hi.y = std::min(hi.y, 3.0); lo.y = std::max(lo.y, 0.17); }
  else {   // streamed world: voxel water lives in a window round the pour (256 x 96 x 256 cells); pouring outside it moves the window
    V3 c = (lo + hi) * 0.5;
    if (mode == 1) {   // GPU water: make sure the fine collision box and the height grid cover this pour
      if (!ensureFluid()) return;
      if (!wfield.boxCovers(lo, hi) || !wfield.gridCovers(c.x, c.z, 10)) { wfield.join(); wfield.publish(fluid.get()); if (!wfield.boxCovers(lo, hi) || !wfield.gridCovers(c.x, c.z, 10)) wfieldAround(c, true); }
      int k = fluid->spawn(lo, hi); char b2[160]; snprintf(b2, sizeof b2, "+%d fluid particles (%d, %.0f L)", k, fluid->n, fluid->n * fluid->mass); say(b2); return;
    }
    if (!vwaterInit || !vwater.contains(lo) || !vwater.contains(hi)) {
      int W = 256, H = 96; vwater.initWindow(*grid, W, H, W, (int)std::floor(c.x / PS) - W / 2, (int)std::floor(c.y / PS) - H / 3, (int)std::floor(c.z / PS) - W / 2); vwaterInit = true;
      say("voxel water window moved"); }
  }
  if (hi.y <= lo.y) return;
  char buf[160];
  if (mode == 0) { ensureVoxelWater(); int c = vwater.add(lo, hi); snprintf(buf, sizeof buf, "+%d water cells (%.0f L voxel water)", c, vwater.litres()); }
  else { if (!ensureFluid()) return; int k = fluid->spawn(lo, hi); snprintf(buf, sizeof buf, "+%d fluid particles (%d, %.0f L)", k, fluid->n, fluid->n * fluid->mass); }
  say(buf);
}
static void clearWater() { if (vwaterInit) vwater.clear(); if (fluid) fluid->clear(); }
// ---- explosives
static double blastOf(const BodyShape& s) {
  if (s.name.find("TNT") != std::string::npos) return 650; if (s.name.find("bomb") != std::string::npos) return 450;
  if (s.name.find("gas") != std::string::npos) return 280; return 320;
}
static void explode(V3 c, double I0) {
  explosions++; flashT = 0.4; flashP = c;
  const double PI = 3.14159265, reach = 3.0;
  // rigid bodies: every particle takes impulse * its cross-section / (4 pi r^2), applied at the particle (spin)
  for (auto& up : world->bodies) {
    RigidBody* b = up.get(); const double* a = b->aabb;
    V3 q = v3(std::clamp(c.x, a[0], a[3]), std::clamp(c.y, a[1], a[4]), std::clamp(c.z, a[2], a[5])); if (len(q - c) > reach) continue;
    const float* W = world->worldParticles(b); size_t np = b->wpos.size() / 3; V3 P, L;
    for (size_t k = 0; k < np; k++) {
      V3 p = v3(W[k * 3], W[k * 3 + 1], W[k * 3 + 2]), d = p - c; double r = std::max(len(d), 0.12); if (r > reach) continue;
      V3 J = d * (I0 * PS * PS / (16 * PI * r * r) / std::max(len(d), 1e-6)); P = P + J; L = L + cross(p - b->pos, J);
    }
    if (len(P) < 1e-5) continue;
    world->wake(b); b->v = b->v + P * b->s->invMass; b->w = b->w + mul(b->invIw, L); b->lastV = b->v;   // chain reactions come from the next step's jolt
  }
  if (gpu) gpu->explode(c, I0);
  if (fluid) fluid->explode(c, I0);
  if (vwaterInit) vwater.removeSphere(c, 0.12 + 0.0004 * I0);
  // crater: voxels inside a ragged sphere
  if (blastCarve && grid && mapKind == MAP_WORLD) {   // a bowl as deep as the blast reaches into the ground
    double rr = carveR * std::cbrt(I0 / 320.0), g = wg::heightAt(wgp, c.x, c.z), in = g - (c.y - rr);
    if (in > 0.02 && c.y - g > -2 * rr) worldDab(groundedit::DIG, c, std::max(0.35, rr * 1.6), in / std::min(0.22, std::max(0.35, rr * 1.6) * 0.35), 0);
  } else if (blastCarve && grid) {
    double rr = carveR * std::cbrt(I0 / 320.0); int R0 = (int)std::ceil(rr / VS) + 1, cx = (int)(c.x / VS), cy = (int)(c.y / VS), cz = (int)(c.z / VS); int removed = 0;
    grid->beginEdit();
    for (int z = cz - R0; z <= cz + R0; z++) for (int y = cy - R0; y <= cy + R0; y++) for (int x = cx - R0; x <= cx + R0; x++) {
      if (y < 1 || y >= grid->ny - 1 || (!grid->streaming && (x < 1 || z < 1 || x >= grid->nx - 1 || z >= grid->nz - 1))) continue;
      double d = std::sqrt(double((x - cx) * (x - cx) + (y - cy) * (y - cy) + (z - cz) * (z - cz))) * VS;
      uint32_t hsh = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663) ^ (uint32_t)(z * 83492791); hsh = (hsh ^ (hsh >> 13)) * 0x5bd1e995u;
      if (d > rr * (0.8 + 0.3 * ((hsh >> 8) & 255) / 255.0)) continue;
      if (grid->isOcc(x, y, z)) { grid->setVoxel(x, y, z, 0); removed++; }
    }
    grid->endEdit();
    if (removed) {
      if (gpu) gpu->uploadStatic(*grid);
      if (vwaterInit) { int r2 = (int)std::ceil(rr / PS) + 2, X = (int)(c.x / PS) - vwater.ox, Y = (int)(c.y / PS) - vwater.oy, Z = (int)(c.z / PS) - vwater.oz;
        vwater.refreshBox(*grid, X - r2, Y - r2, Z - r2, X + r2, Y + r2, Z + r2); }
      for (auto& up : world->bodies) { const double* a = up->aabb; V3 q = v3(std::clamp(c.x, a[0], a[3]), std::clamp(c.y, a[1], a[4]), std::clamp(c.z, a[2], a[5])); if (len(q - c) < rr + 0.6) world->wake(up.get()); }
      kinDirty = true;
    }
  }
  // sparks, fire and smoke (visual only)
  auto rnd = [] { return rand() / (double)RAND_MAX; };
  for (int i = 0; i < 420; i++) {
    double u = rnd() * 2 - 1, ph = rnd() * 6.2831853, sq = std::sqrt(1 - u * u); V3 d = v3(sq * std::cos(ph), std::abs(u) * 0.8 + 0.2 * u, sq * std::sin(ph));
    int kind = i < 260 ? 0 : i < 360 ? 1 : 2;
    double sp = kind == 0 ? 3 + rnd() * 9 : kind == 1 ? 0.6 + rnd() * 2.2 : 0.3 + rnd() * 0.9, life = kind == 0 ? 0.3 + rnd() * 0.9 : kind == 1 ? 0.25 + rnd() * 0.35 : 1.2 + rnd() * 1.6;
    sparks.push_back({ c + d * (kind == 2 ? 0.1 : 0.02), d * sp, life, life, kind });
  }
  char buf[120]; snprintf(buf, sizeof buf, "BOOM (%.0f N s)", I0); say(buf);
}
static bool detonate(RigidBody* b) {
  if (!b || !(b->s->flags & props::EXPLOSIVE)) return false;
  V3 c = b->toWorld((b->s->lmin + b->s->lmax) * 0.5); double I0 = blastOf(*b->s) * blastScale;
  if (world->held.body == b) release(false);
  world->removeBody(b); kinDirty = true; explode(c, I0); return true;
}
static void checkExplosives(double dt) {
  std::vector<RigidBody*> boom;
  for (auto& up : world->bodies) {
    RigidBody* b = up.get(); if (!(b->s->flags & props::EXPLOSIVE)) continue;
    b->armT -= dt; bool go = false;
    if (b->fuse > 0) { b->fuse -= dt; if (b->fuse <= 0) go = true; }
    if (impactTrigger && b->armT <= 0 && !b->held && len(b->v - b->lastV) > impactDv) go = true;
    b->lastV = b->v;
    if (go) boom.push_back(b);
  }
  for (RigidBody* b : boom) { bool alive = false; for (auto& up : world->bodies) if (up.get() == b) alive = true; if (alive) detonate(b); }
}
static RigidBody* aimedExplosive() {
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye(); Pick p = pick(E, B.f, 8.0);
  if (p.body && (p.body->s->flags & props::EXPLOSIVE)) return p.body;
  RigidBody* best = nullptr; double bd = 4.0;
  for (auto& up : world->bodies) if (up->s->flags & props::EXPLOSIVE) { double d = len(up->pos - E); if (d < bd) { bd = d; best = up.get(); } }
  return best;
}
static void detonateAll() { std::vector<RigidBody*> l; for (auto& up : world->bodies) if (up->s->flags & props::EXPLOSIVE) l.push_back(up.get()); for (auto* b : l) { bool alive = false; for (auto& u : world->bodies) if (u.get() == b) alive = true; if (alive) detonate(b); } }
static void updateSparks(double dt) {
  for (auto& s : sparks) {
    s.life -= dt;
    if (s.kind == 0) { s.v.y -= 9.81 * dt; s.v = s.v * (1 - 0.8 * dt); }
    else if (s.kind == 1) s.v = s.v * (1 - 4 * dt);
    else { s.v = s.v * (1 - 1.5 * dt); s.v.y += 0.6 * dt; }
    s.p = s.p + s.v * dt;
    if (s.kind == 0 && grid && grid->isOcc((int)(s.p.x / VS), (int)(s.p.y / VS), (int)(s.p.z / VS))) { s.v = s.v * -0.3; s.p = s.p + s.v * dt; }
  }
  sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s) { return s.life <= 0; }), sparks.end());
  // a lit fuse sputters
  for (auto& up : world->bodies) if (up->fuse > 0 && rand() % 2 == 0) {
    V3 t = up->toWorld(v3(0, up->s->lmax.y, 0));
    sparks.push_back({ t, v3((rand() % 200 - 100) / 60.0, 1.0 + (rand() % 100) / 50.0, (rand() % 200 - 100) / 60.0), 0.25, 0.25, 0 });
  }
  flashT = std::max(0.0, flashT - dt);
}

// ======================================================================= model import
static std::string importModel(const std::wstring& path, double sizeCm, int mat, bool bake) {
  TriMesh tm; std::string err; if (!loadModel(path, tm, err)) return "import failed: " + err;
  std::vector<uint8_t> vox; int n[3], solid; voxelizeMesh(tm, sizeCm, vox, n, solid);
  if (!solid) return "import failed: nothing solid";
  Basis B = camBasis(player.yaw, player.pitch); V3 E = player.eye();
  if (bake) {
    int ox = (int)std::lround((E.x + B.f.x * 1.2) * 100 - n[0] / 2), oz = (int)std::lround((E.z + B.f.z * 1.2) * 100 - n[2] / 2);
    grid->beginEdit();
    for (int z = 0; z < n[2]; z++) for (int y = 0; y < n[1]; y++) for (int x = 0; x < n[0]; x++) if (vox[x + (size_t)n[0] * (y + (size_t)n[1] * z)]) grid->setVoxel(ox + x, 16 + y, oz + z, (uint8_t)mat);
    grid->endEdit(); if (gpu) gpu->uploadStatic(*grid);
    return "baked " + std::to_string(solid) + " voxels into the terrain";
  }
  Def d; d.name = "import"; Prim p{ Prim::VOX }; p.vox = &vox; p.vn[0] = n[0]; p.vn[1] = n[1]; p.vn[2] = n[2]; p.m = (uint8_t)mat; d.prims.push_back(p);
  auto s = buildBody(d); meshShape(*s);
  RigidBody* b = add(s); double ext = std::max({ n[0], n[1], n[2] }) * VS;
  placeCenter(b, v3(E.x + B.f.x * (0.6 + ext), std::max(E.y + B.f.y * (0.6 + ext), 0.2 + ext / 2), E.z + B.f.z * (0.6 + ext)), qy(player.yaw));
  world->selected = b; kinDirty = true;
  char buf[256]; snprintf(buf, sizeof buf, "imported: %zu tris -> %dx%dx%d cm, %d voxels, %zu particles, %.2f kg", tm.idx.size() / 3, n[0], n[1], n[2], solid, s->particles.size() / 3, s->mass);
  return buf;
}
static std::wstring openFileDialog() {
  wchar_t file[MAX_PATH] = L""; OPENFILENAMEW of{}; of.lStructSize = sizeof of; of.hwndOwner = hwnd; of.lpstrFilter = L"3D models (*.obj;*.stl)\0*.obj;*.stl\0All files\0*.*\0";
  of.lpstrFile = file; of.nMaxFile = MAX_PATH; of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&of)) return file; return L"";
}

// ======================================================================= screenshot (PNG, stored deflate)
static uint32_t crc32b(const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFF) { static uint32_t T[256]; static bool init = false; if (!init) { for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320 ^ (k >> 1) : k >> 1; T[i] = k; } init = true; } for (size_t i = 0; i < n; i++) c = T[(c ^ d[i]) & 255] ^ (c >> 8); return c; }
static void writePNG(const std::wstring& path, int W, int H, const std::vector<uint8_t>& rgba) {
  std::vector<uint8_t> raw; for (int y = H - 1; y >= 0; y--) { raw.push_back(0); for (int x = 0; x < W; x++) { const uint8_t* p = &rgba[((size_t)y * W + x) * 4]; raw.insert(raw.end(), p, p + 3); } }
  std::vector<uint8_t> z = { 0x78, 0x01 }; size_t pos = 0; uint32_t a = 1, b = 0;
  for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  while (pos < raw.size()) { size_t n = std::min<size_t>(65535, raw.size() - pos); z.push_back(pos + n == raw.size() ? 1 : 0); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255); z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n; }
  uint32_t ad = (b << 16) | a; for (int i = 3; i >= 0; i--) z.push_back((ad >> (i * 8)) & 255);
  FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return;
  auto be = [&](uint32_t v) { uint8_t q[4] = { uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) }; fwrite(q, 1, 4, f); };
  auto chunk = [&](const char* t, const std::vector<uint8_t>& d) { be((uint32_t)d.size()); std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end()); fwrite(td.data(), 1, td.size(), f); be(crc32b(td.data(), td.size()) ^ 0xFFFFFFFF); };
  const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 }; fwrite(sig, 1, 8, f);
  std::vector<uint8_t> ih = { uint8_t(W >> 24), uint8_t(W >> 16), uint8_t(W >> 8), uint8_t(W), uint8_t(H >> 24), uint8_t(H >> 16), uint8_t(H >> 8), uint8_t(H), 8, 2, 0, 0, 0 };
  chunk("IHDR", ih); chunk("IDAT", z); chunk("IEND", {}); fclose(f);
}
static std::wstring exeDir() { wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); std::wstring s = p; return s.substr(0, s.find_last_of(L"\\/")); }
static std::wstring docsDir() { std::wstring d = exeDir() + L"\\..\\..\\docs"; CreateDirectoryW(d.c_str(), nullptr); return d; }
static void pump(); static void frame(); static void screenshot(const std::wstring& name);
// --range-shot : load the shooting range, shoot targets at 25, 50 and 100 m, report and photograph it
// --sandbox-shot : load the mesh sandbox, check collisions and water, photograph it, measure fps
// --model-shot path\to\file.mdl : build one model, report it (docs/model_<name>.txt) and photograph it from four
// sides in the room (docs/model_<name>_front|side|back|top.png). The loop an agent uses to check its own work.
static void runModelShot(const wchar_t* cmd) {
  std::wstring c = cmd; size_t k = c.find(L"--model-shot"); std::wstring path = c.substr(k + 12);
  while (!path.empty() && (path[0] == L' ' || path[0] == L'"')) path.erase(0, 1);
  size_t e = path.find(L'"'); if (e != std::wstring::npos) path = path.substr(0, e);
  while (!path.empty() && path.back() == L' ') path.pop_back();
  std::string log; char b[512];
  ModelFile mf; mf.path = path; mf.file = std::string(path.begin(), path.end());
  loadMap(MAP_ROOM); compileModel(mf);
  std::string nm = mf.m.name.empty() ? "unnamed" : mf.m.name; for (auto& ch : nm) if (!isalnum((unsigned char)ch)) ch = '_';
  std::wstring wn(nm.begin(), nm.end());
  if (!mf.m.err.empty()) log += "ERROR " + mf.m.err + "\n";
  else {
    auto run = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); } };
    double ex[3]; mdl::extent(mf.m, ex);
    for (auto& up : world->bodies) world->selected = nullptr;
    world->clear(); lamp = nullptr;
    auto s = propShape(mf.entry); RigidBody* body = add(s); body->armT = 1.0;
    const double X = 5.6, Z = 2.2, FL = 0.16; placeBottom(body, X, FL, Z, qy(0)); world->wake(body); kinDirty = true;
    showHud = false; editor = false; run(90);
    snprintf(b, sizeof b, "model %s\ncategory %s\ntriangles %zu\nsize %.3f x %.3f x %.3f m (x y z)\nmass %.2f kg\nparticles %zu\n", mf.m.name.c_str(), mf.m.cat.c_str(), mf.m.tris(), ex[0], ex[1], ex[2], s->mass, s->particles.size() / 3); log += b;
    for (auto& p : mf.m.params) { snprintf(b, sizeof b, "param %s = %.4g (%.4g .. %.4g)\n", p.name.c_str(), p.value, p.mn, p.mx); log += b; }
    double big = std::max({ ex[0], ex[1], ex[2] }), d = big * 1.6 + 0.35; V3 tg = v3(X, FL + ex[1] * 0.5, Z);
    auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 dd = tgt - eye; player.yaw = std::atan2(-dd.x, -dd.z); player.pitch = std::atan2(dd.y, std::hypot(dd.x, dd.z)); };
    struct Vw { const wchar_t* n; double ax, ay, az; } vws[4] = { { L"front", 0.35, 0.45, 1 }, { L"side", 1, 0.35, 0.15 }, { L"back", -0.4, 0.5, -1 }, { L"top", 0.2, 1.6, 0.35 } };
    for (auto& v : vws) { V3 dir = v3(v.ax, v.ay, v.az); dir = dir * (1 / len(dir)); lookAt(tg + dir * d, tg); run(4); screenshot(L"model_" + wn + L"_" + v.n); }
    double upY = 1 - 2 * (body->q.x * body->q.x + body->q.z * body->q.z), tilt = std::acos(std::clamp(upY, -1.0, 1.0)) * 180 / 3.14159265;
    snprintf(b, sizeof b, "after 1.5 s of physics on the floor: tilted %.0f degrees (%s)\nshots docs/model_%s_front|side|back|top.png\n", tilt, tilt < 10 ? "stands upright" : "fell over or rests on its side", nm.c_str()); log += b;
  }
  FILE* f = _wfopen((docsDir() + L"\\model_" + wn + L".txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
static void screenshot(const std::wstring& name) {
  std::vector<uint8_t> px((size_t)winW * winH * 4); glBindFramebuffer(GL_READ_FRAMEBUFFER, 0); glReadPixels(0, 0, winW, winH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  writePNG(docsDir() + L"\\" + name + L".png", winW, winH, px);
}

// ======================================================================= window
static void setCapture(bool on) {
  captured = on; ShowCursor(!on);
  if (on) { RECT r; GetClientRect(hwnd, &r); POINT a{ r.left, r.top }, b{ r.right, r.bottom }; ClientToScreen(hwnd, &a); ClientToScreen(hwnd, &b); RECT c{ a.x, a.y, b.x, b.y }; ClipCursor(&c); }
  else ClipCursor(nullptr);
}
static bool rmbDrag = false, edGrab = false;
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (testRun && (m == WM_KILLFOCUS || m == WM_INPUT || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST))) return DefWindowProcW(h, m, w, l);
  switch (m) {
  case WM_CLOSE: running = false; return 0;
  case WM_SIZE: winW = std::max(1, (int)LOWORD(l)); winH = std::max(1, (int)HIWORD(l)); beachmap::resize(); return 0;
  case WM_KILLFOCUS: memset(keys, 0, sizeof keys); if (captured) setCapture(false); return 0;
  case WM_INPUT: {
    RAWINPUT ri; UINT sz = sizeof ri;
    if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE) { mouseDX += ri.data.mouse.lLastX; mouseDY += ri.data.mouse.lLastY; }
    return 0;
  }
  case WM_MOUSEMOVE: ui.mx = (short)LOWORD(l); ui.my = (short)HIWORD(l); return 0;
  case WM_MOUSEWHEEL: if (terraform && captured) { tfRadius = std::clamp(tfRadius * (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1.12 : 1 / 1.12), 0.04, 1.5); return 0; } ui.wheel += GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1; if (world && world->held.body) world->held.dist = std::clamp(world->held.dist + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 0.1 : -0.1), 0.5, 2.5); return 0;
  case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
    SetCapture(h);
    if (m == WM_LBUTTONDOWN) { ui.mDown = true; ui.mPressed = true; }
    if (captured && terraform && m != WM_MBUTTONDOWN) { if (m == WM_LBUTTONDOWN) tfL = true; else tfR = true; ui.mPressed = false; }
    else if (captured) {
      bool holding = world->held.body || gheld >= 0;
      if (m == WM_LBUTTONDOWN) { if (holding) release(false); else grab(); }
      else if (m == WM_RBUTTONDOWN) { if (holding) release(true); else placeVoxel(1); }
      else removeVoxel();
      ui.mPressed = false;
    } else if (!editor && !inMenu && m == WM_LBUTTONDOWN) { setCapture(true); ui.mPressed = false; }
    else if (editor && m == WM_RBUTTONDOWN) rmbDrag = true;
    return 0;
  }
  case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
    ReleaseCapture(); if (m == WM_LBUTTONUP) tfL = false; if (m == WM_RBUTTONUP) tfR = false; if (m == WM_LBUTTONUP) { ui.mDown = false; ui.mReleased = true; } if (m == WM_RBUTTONUP) { rmbDrag = false; } return 0;
  case WM_KEYDOWN: case WM_SYSKEYDOWN: {
    int k = (int)w; if (k < 256) keys[k] = true;
    if (l & (1 << 30)) return 0;   // auto-repeat
    if (k == VK_ESCAPE) { if (captured) setCapture(false); else if (editor) { editor = false; } else if (mapKind != MAP_NONE) inMenu = !inMenu; }
    if (inMenu && k == VK_RETURN) enterPlanet = true;   // Enter plays the planet, as clicking its card does
    if (inMenu) return 0;
    if (k == 'M') { if (captured) setCapture(false); inMenu = true; return 0; }
    if (k == VK_DELETE) { editor = !editor; if (editor && captured) setCapture(false); say(editor ? "editor (Delete = back to game)" : "game"); }
    if (k == 'F') { player.fly = !player.fly; say(player.fly ? "fly" : "walk"); }
    if (k == 'G') showHud = !showHud;
    if (k == 'P') showParticles = !showParticles;
    if (k == 'O') R.ssao = !R.ssao;
    if (k == 'H') { sunShadows = !sunShadows; say(sunShadows ? "sun shadows on" : "sun shadows off"); }
    if (k == 'L') R.contactShadows = !R.contactShadows;
    if (k == 'V') { vsync = !vsync; say(vsync ? "vsync on" : "vsync off"); }
    if (k == 'T') { terraform = !terraform; tfL = tfR = false; say(terraform ? "terraform ON: LMB dig, RMB add, wheel radius" : "terraform off"); }
    if (k == 'R') { spawnMapScene(); kinDirty = true; }
    if (k == 'Q' && !editor) removeVoxel();
    if (k == 'B') placeVoxel(4);
    if (k == 'K') screenshot(L"native_screenshot");
    if (k == '2') spawnProps(1000);
    if (k == '3') spawnProps(5000);
    if (k == '4' && gpu) { gpu->clear(); gheld = -1; }
    if (k == '5' && props::cat().ok && mapKind != MAP_NONE) spawnCatalogue(rand() % (int)props::cat().e.size(), false);
    if (k == 'X' && world) { if (!detonate(aimedExplosive())) say("no explosive in sight"); }
    if (k == 'Z' && world) { RigidBody* b = aimedExplosive(); if (b) { b->fuse = 3.0; say("fuse lit: 3 s"); } else say("no explosive in sight"); }
    if (k == 'J' && world) detonateAll();
    if (k == 'N' && world) pourWater(aimPoint(), waterSize, waterMode);
    if (k == 'U') { clearWater(); say("water cleared"); }
    if (k == 'I' && mapKind == MAP_WORLD) { seaSys.on = !seaSys.on; if (seaSys.on) seaSys.reset(player.pos.x, player.pos.z); say(seaSys.on ? "sea: simulated (GPU compute water)" : "sea: static plane"); }
    if (k == 'C') { soundOn = !soundOn; say(soundOn ? "sound on" : "sound off"); }
    if (k == 'Y') { waterMode ^= 1; say(waterMode ? "water mode: real (GPU particles)" : "water mode: voxel (cellular)"); }
    return 0;
  }
  case WM_KEYUP: case WM_SYSKEYUP: if (w < 256) keys[w] = false; return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
typedef HGLRC(WINAPI* PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFNWGLSWAPINTERVALEXTPROC)(int);
static PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT_ = nullptr;
static bool createWindow(HINSTANCE inst) {
  WNDCLASSEXW wc{ sizeof wc }; wc.style = CS_OWNDC; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = L"AVE"; wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  RegisterClassExW(&wc);
  RECT r{ 0, 0, winW, winH }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  hwnd = CreateWindowExW(0, L"AVE", L"AtomicsVoxelEngine (native)", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  hdc = GetDC(hwnd);
  PIXELFORMATDESCRIPTOR pfd{ sizeof pfd, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 }; pfd.cDepthBits = 24; pfd.cStencilBits = 8;
  SetPixelFormat(hdc, ChoosePixelFormat(hdc, &pfd), &pfd);
  HGLRC tmp = wglCreateContext(hdc); wglMakeCurrent(hdc, tmp);
  auto create = (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
  if (!create) return false;
  int attr[] = { WGL_CONTEXT_MAJOR_VERSION_ARB, 4, WGL_CONTEXT_MINOR_VERSION_ARB, 5, WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0 };
  HGLRC ctx = create(hdc, nullptr, attr); if (!ctx) return false;
  wglMakeCurrent(hdc, ctx); wglDeleteContext(tmp);
  wglSwapIntervalEXT_ = (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT");
  RAWINPUTDEVICE rid{ 0x01, 0x02, 0, hwnd }; RegisterRawInputDevices(&rid, 1, sizeof rid);
  return glLoadAll();
}

// ======================================================================= frame
static void hushWorld();
static double accum = 0, lastT = 0;
static bool beachOn = false;   // Day at the Beach is being played: it covers this window with its own (beach/beachmap.cpp)
static void openBeach(bool test = false, int map = 0) {
  if (mapKind != MAP_NONE) { if (captured) setCapture(false); if (mapKind == MAP_WORLD) saveEdits(); teardownMap(); mapKind = MAP_NONE; }   // the graphics memory goes to the beach
  hushWorld(); inMenu = true; std::string e; SetCursor(LoadCursor(nullptr, IDC_WAIT));
  if (beachmap::enter(hwnd, docsDir(), test, e, map)) { beachOn = true; memset(keys, 0, sizeof keys); } else say(e);
}
static void closeBeach() { beachmap::leave(); beachOn = false; lastT = now(); SetWindowTextW(hwnd, L"AtomicsVoxelEngine (native)"); }
static bool openCat = true, openWater = true, openBoom = true; static int catTab = 0, catScroll = 0;
static bool openTerra = true; static bool openImp = false, openGPU = false, openPhys = false, openRender = false, openScene = false, openInsp = true;
static double impSize = 40; static int impMat = 6; static bool impBake = false; static std::string impInfo = "OBJ / STL -> 1 cm voxels -> 2 cm particle body";
static int spawnN = 2000, psChoice = 0;

// the main menu: one card in the middle. Low windows get a smaller picture
struct LaunchLayout {
  static constexpr int in = 34;   // from the outer frame to what is in it
  int w, h, x, y, pw, ph;
  LaunchLayout(int W,int H):w(std::clamp(H*7/10,std::min(400,W-16),std::max(400,std::min(620,W-16)))),pw(w-2*in) { ph=std::clamp(pw/2,60,std::max(60,H-48-REST)); h=ph+REST; x=(W-w)/2; y=std::max(4,(H-h)/2-10); }
  static constexpr int REST = 388, HEAD = 180;   // height of everything but the picture, and of what stands above it
  int cardX() const {return x+in;}
  int cardY() const {return y+HEAD;}
};
static void drawUI(int vpX, int vpY, int vpW, int vpH) {
  ui.begin(winW, winH);
  char hudBuf[2048]; hudBuf[0] = 0;
  if (mapKind != MAP_NONE) {
  // memoryStats() walks every chunk (634k in the world) and staticDraw can be large: refresh the HUD figures twice a second, not per frame
  static decltype(grid->memoryStats()) ms{}; static size_t sv = 0; static double hudStatT = -1; static VoxelGrid* hudGrid = nullptr;
  if (now() >= hudStatT || hudGrid != grid.get()) { ms = grid->memoryStats(); sv = 0; for (auto& [k, d] : staticDraw) sv += d.gm->nv; hudStatT = now() + 0.5; hudGrid = grid.get(); }
  auto& st = world->stats;
  snprintf(hudBuf, sizeof hudBuf,
    "AtomicsVoxelEngine native   %.0f fps (%.2f ms)  vsync %s   threads %d\n"
    "prop physics %.2f ms/step (narrow %.2f, solve %.2f)  bodies %zu awake %d  contacts %d pairs %d\n"
    "chunks %d | %d MIXED %d EMPTY | %.1f MB | static %.2fM verts in %zu chunks | draws %d, %.2fM tris\n"
    "GPU props %d x %.0f cm particles | %d substeps/step | GPU physics %.2f ms (%d substeps, %.2f ms each, budget %.1f) | kinematic %d\n"
    "%s",
    fps, frameMs, vsync ? "on" : "off", jobs().nthreads, st.stepMs, st.narrowMs, st.solveMs, world->bodies.size(), st.awake, st.contacts, st.pairs,
    grid->nchunks, ms.mixed, ms.empty, ms.bytes / 1048576.0, sv / 1e6, staticDraw.size(), R.draws, R.tris / 1e6,
    gpu ? gpu->n : 0, propPS * 100, gpu ? gpu->substeps : 0, gpu ? gpu->passMs : 0, gpu ? gpu->lastSubs : 0, gpu ? gpu->subMs : 0, gpu ? gpu->budgetMs : 0, gpu ? gpu->nKin : 0,
    msgT > 0 ? ("> " + msg).c_str() : "");
  }
  if (mapKind == MAP_WORLD) {
    char sb[256]; snprintf(sb, sizeof sb, "\nworld seed %u | voxel %.1f cm | window %dx%dx%d chunks | gen backlog %d (%.2f ms/col) | mesh backlog %d (%.2f ms/chunk) | +%d cols +%d meshes | LOD %zu cells, backlog %d",
      wgp.seed, VS * 100, grid->ncx, grid->ncy, grid->ncz, sstat.backlog, sstat.genMsPerCol, sstat.meshBacklog, sstat.meshMsPerChunk, sstat.genThisFrame, sstat.meshThisFrame, lodDraw.size(), sstat.lodBacklog);
    strncat(hudBuf, sb, sizeof hudBuf - strlen(hudBuf) - 1);
    { auto& G = gpuprof::P(); snprintf(sb, sizeof sb, "\nGPU %.2f ms: gbuffer %.2f terrain %.2f (%d tiles, %d behind hills) grass %.2f light+water %.2f clouds %.2f post %.2f", G.total, G.ms[1], G.ms[2], terr.drawnTiles, terr.hiddenTiles, G.ms[3], G.ms[4], G.ms[5], G.ms[6]); strncat(hudBuf, sb, sizeof hudBuf - strlen(hudBuf) - 1); }
    snprintf(sb, sizeof sb, "\ngrass %s | tiles: %d drawn, %d frustum-culled, %d behind horizon (of %d) | %.2fM blades",
      grassSys.on ? (grassSys.horizonOn ? "on" : "on, horizon culling off") : "off", grassSys.tilesDrawn, grassSys.tilesFrustum, grassSys.tilesHorizon, grassSys.tilesConsidered, grassSys.bladesDrawn / 1e6);
    strncat(hudBuf, sb, sizeof hudBuf - strlen(hudBuf) - 1);
    snprintf(sb, sizeof sb, "\nsea %s (I) | %d steps this frame | %d bodies pushing water, %d floating | GPU %.2f ms", seaSys.ok ? (seaSys.on ? "simulated 128 m" : "static plane") : "unavailable", seaSys.stepsLast, seaSys.bodiesLast, seaSys.floatingLast, seaSys.gpuMs);
    strncat(hudBuf, sb, sizeof hudBuf - strlen(hudBuf) - 1);
  }
  if (inMenu) {
    if (mapKind == MAP_NONE) { ui.backdrop(winW, winH); ui.rect(0, 0, (float)winW, (float)winH, 0.01f, 0.02f, 0.03f, 0.25f); } else ui.rect(0, 0, (float)winW, (float)winH, 0.02f, 0.03f, 0.05f, 0.72f);
    const LaunchLayout m(winW,winH); const float mid=m.x+m.w*0.5f; const auto A=UI::ACCENT, S=UI::SOFT, T=UI::WHITE;
    ui.glass(m.x,m.y,m.w,m.h,0.90f,9); ui.wantsMouse=true;
    ui.text(mid-ui.textW("ATOMICS",3,2)*0.5f,m.y+22,"ATOMICS",T.r,T.g,T.b,1,3,2);
    ui.text(mid-ui.textW("PHYSICS SANDBOX",1.2f,3)*0.5f,m.y+93,"PHYSICS SANDBOX",A.r,A.g,A.b,1,1.2f,3);
    ui.divider(m.cardX(),m.y+132,m.pw);
    ui.text(m.cardX(),m.y+150,"One world, one moon",T.r,T.g,T.b,1,1.2f);
    // The planet is the one map to play. Day at the Beach and Mossbrook are off the menu: their code is the planet's too, and the tests still open them
    const bool planetHover=ui.over(m.cardX(),m.cardY(),m.pw,m.ph);
    if(enterPlanet || ui.sceneCard(m.cardX(),m.cardY(),m.pw,m.ph,2)) { enterPlanet=false; openBeach(testRun,2); }
    const int under=m.cardY()+m.ph;
    ui.text(m.cardX(),under+14,beachmap::loaded(2)?"Return to the Planet":"The Planet",T.r,T.g,T.b,1,2);
    ui.text(m.cardX(),under+51,"Beaches, dunes, fields, storms and waterfalls:\nwalk, dig, build, or fly to the moon",S.r,S.g,S.b);
    const bool open=mapKind!=MAP_NONE; const int bw=(m.pw-(open?2:1)*14)/(open?3:2); ui.cx=m.cardX(); ui.cy=under+106;
    if (open) { if (ui.button("Resume",true,bw,54,UI::BACK)) inMenu=false; ui.cx+=8; }
    if (ui.button(bw<166?"Room":"Original Room",!open,bw,54,UI::CUBE)) { hushWorld(); loadMap(MAP_ROOM); }
    ui.cx+=8; if (ui.button("Quit",false,bw,54,UI::DOOR)) running=false;
    const char* tip = planetHover ? "Hold LMB pick up sand   Space twice take off, F land   K weather   U picture quality   Delete editor" : "Enter or click the picture to play   WASD move   M menu   Delete editor";
    { const char* t=msgT > 0 ? msg.c_str() : tip; const char* credit = "NVIDIA DLSS by NVIDIA"; const float fy=winH-ui.lineH-8.f;   // the credit NVIDIA's DLSS licence asks for in a game's credits
      if (fy>m.y+m.h) ui.text(14,fy,t,S.r,S.g,S.b);
      ui.text(m.x+m.w*0.5f-ui.textW(credit)*0.5f,m.y+m.h-9-ui.lineH-6.f,credit,S.r*0.85f,S.g*0.85f,S.b*0.85f); }
    ui.end(); return;
  }
  if (!editor) {
    if (showHud) { ui.chip(6, 6, 980, 6.0f * ui.lineH + 12, 0.74f); ui.text(12, 10, hudBuf); }
    { ui.rect(winW / 2.f - 1, winH / 2.f - 6, 2, 12, 1, 1, 1, 0.8f); ui.rect(winW / 2.f - 6, winH / 2.f - 1, 12, 2, 1, 1, 1, 0.8f); }
    if (!captured) { const char* s = "Click to play   (Delete = editor, Esc = release mouse)"; ui.chip(winW / 2.f - ui.textW(s) / 2.f - 10, winH / 2.f + 25, ui.textW(s) + 20.f, ui.lineH + 9.f, 0.7f); ui.text(winW / 2.f - ui.textW(s) / 2.f, winH / 2.f + 30, s, 1, 1, 1); }
    ui.chip(6, winH - 3.0f * ui.lineH - 14, std::min(880.f, winW - 12.f), 3.0f * ui.lineH + 8, 0.74f);
    ui.text(14, winH - 3.0f * ui.lineH - 9, "M / Esc menu  WASD Shift Space  F fly  LMB grab  RMB throw/place  B block  Q remove  2/3 spawn 1k/5k GPU props  4 clear\nP particles  O SSAO  L contact shadows  V vsync  K screenshot  R reset  T terraform  Delete editor\n5 random prop  N pour water  Y water mode  U clear water  X detonate  Z light fuse (3 s)  J detonate all", 0.8f, 0.85f, 0.9f);
    ui.end(); return;
  }
  // ---- editor layout: toolbar, right panel, bottom stats
  const UI::Workbench pane{winW,winH}; static int page=0, offsets[4]={};
  ui.editorShell(pane,mapKind==MAP_WORLD?"WORLD EDITOR":"ROOM EDITOR","Viewport tools  /  RMB-drag to look",page);
  ui.cy=9; ui.cx=winW-244;
  if(ui.button("Screenshot",false,94)) screenshot(L"native_editor");
  if(ui.button("Play (Delete)",true,134)) editor=false;
  static const char* titles[]={"INSPECTOR","PROP LIBRARY","TERRAIN & WATER","ENGINE SETTINGS"};
  ui.editorDock(pane,titles[page],offsets[page]);
  if (page==1 && ui.header("Prop catalogue", openCat)) {
    auto& C = props::cat();
    if (!C.ok) ui.label("assets/props/props.atri missing");
    else {
      for (size_t t = 0; t < C.cats.size(); t++) {
        if (ui.cx + ui.textW(C.cats[t].c_str()) + 20 > ui.cx0() + ui.cw) ui.newline();
        if (ui.button(C.cats[t].c_str(), (int)t == catTab)) { catTab = (int)t; catScroll = 0; }
      }
      ui.newline();
      std::vector<int> items; for (size_t i = 0; i < C.e.size(); i++) if (C.e[i].cat == C.cats[catTab]) items.push_back((int)i);
      const int rows = 7, rowH = ui.lineH + 10; int y0 = ui.cy, x0 = ui.cx0();
      if (ui.over((float)x0 - 10, (float)y0, (float)ui.cw + 20, (float)rows * rowH) && (int)items.size()>rows && ui.wheel) { const int next=std::clamp(catScroll-ui.wheel,0,(int)items.size()-rows); if(next!=catScroll) ui.wheel=0; catScroll=next; }
      catScroll = std::clamp(catScroll, 0, std::max(0, (int)items.size() - rows));
      ui.rect((float)x0 - 4, (float)y0 - 2, (float)ui.cw + 8, (float)rows * rowH + 2, 0.05f, 0.075f, 0.105f);
      for (int r = 0; r < rows && catScroll + r < (int)items.size(); r++) {
        int i = items[catScroll + r]; auto& e = C.e[i]; ui.cy = y0 + r * rowH; ui.cx = x0;
        auto it = shapeCache.find("prop:" + e.name);
        char lb[96]; if (it != shapeCache.end()) snprintf(lb, sizeof lb, "%s  %.2f kg", e.name.c_str(), it->second->mass); else snprintf(lb, sizeof lb, "%s", e.name.c_str());
        ui.text((float)x0, (float)ui.cy + 4, lb, e.flags & props::EXPLOSIVE ? 1.0f : 0.86f, e.flags & props::EXPLOSIVE ? 0.55f : 0.89f, e.flags & props::EXPLOSIVE ? 0.45f : 0.93f);
        ui.cx = x0 + ui.cw - 66; if (ui.button("Spawn", true, 62)) spawnCatalogue(i, false);
      }
      if ((int)items.size() > rows) {   // scrollbar
        float th = (float)rows * rowH, bh = th * rows / items.size(), by = y0 + (th - bh) * catScroll / std::max(1, (int)items.size() - rows);
        ui.rect((float)(x0 + ui.cw + 2), (float)y0, 3, th, UI::LINE.r, UI::LINE.g, UI::LINE.b); ui.rect((float)(x0 + ui.cw + 1), by, 5, bh, UI::ACCENT.r, UI::ACCENT.g, UI::ACCENT.b);
      }
      ui.cy = y0 + rows * rowH + 4; ui.cx = x0;
      ui.labelf("%zu %s  (wheel scrolls)   5 = random prop", items.size(), C.cats[catTab].c_str());
    }
  }
  static bool openModel = true;
  if (page==1 && ui.header("Modeller (assets/models/*.mdl)", openModel)) {
    if (models.empty()) ui.label("no .mdl files yet");
    for (int i = 0; i < (int)models.size(); i++) {
      auto& mf = models[i]; std::string lb = mf.file.substr(0, mf.file.size() - 4);
      if (ui.cx + ui.textW(lb.c_str()) + 20 > ui.cx0() + ui.cw) ui.newline();
      if (ui.button(lb.c_str(), i == modelSel)) modelSel = i;
    }
    ui.newline();
    if (!models.empty()) {
      auto& mf = models[modelSel];
      if (!mf.m.err.empty()) {   // wrap the error over several lines
        std::string e = mf.m.err; while (!e.empty()) { size_t n = std::min<size_t>(46, e.size()); ui.label(e.substr(0, n).c_str(), 1.0f, 0.45f, 0.4f); e.erase(0, n); }
      } else {
        double ex[3]; mdl::extent(mf.m, ex);
        ui.labelf("%s: %zu tris, %.2f x %.2f x %.2f m", mf.m.name.c_str(), mf.m.tris(), ex[0], ex[1], ex[2]);
      }
      bool changed = false;
      for (auto& p : mf.m.params) {
        double v = mf.ov.count(p.name) ? mf.ov[p.name] : p.value;
        if (ui.sliderD(p.name.c_str(), v, p.mn, p.mx, "%.3f")) { mf.ov[p.name] = v; changed = true; }
      }
      if (changed) { compileModel(mf); if (mf.m.err.empty() && modelAutoPreview && modelPreview) previewModel(mf); }
      if (ui.button("Spawn")) { if (mf.entry >= 0) previewModel(mf); }
      if (ui.button("Save sliders", false)) saveModelParams(mf);
      if (ui.button("Edit file", false)) ShellExecuteW(nullptr, L"open", mf.path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
      ui.newline();
    }
    if (ui.button("New model")) newModelFile();
    if (ui.button("Rescan", false)) scanModels();
    if (ui.button("Folder", false)) { CreateDirectoryW(modelsDir().c_str(), nullptr); ShellExecuteW(nullptr, L"open", modelsDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
    ui.newline();
    ui.checkbox("Live preview (rebuild on save / slider)", modelAutoPreview);
  }
  if (page==2 && ui.header("Water", openWater)) {
    std::vector<std::string> wm = { "Voxel (cellular, 2 cm)", "Real (GPU particles)" }; ui.choice("Mode (Y)", waterMode, wm);
    ui.sliderD("Pour size (m)", waterSize, 0.1, 0.8, "%.2f");
    double cube = waterSize * waterSize * waterSize;
    if (waterMode) ui.labelf("one pour: %.0f L = %d particles of 2 cm", cube * 1000, (int)std::pow(waterSize / 0.02, 3)); else ui.labelf("one pour: %.0f L = %d cells of 2 cm", cube * 1000, (int)std::pow(waterSize / 0.02, 3));
    if (ui.button("Pour at crosshair (N)")) pourWater(aimPoint(), waterSize, waterMode);
    if (ui.button("Clear (U)", false)) clearWater();
    ui.newline();
    if (vwaterInit) ui.labelf("voxel: %.0f L in %zu cells, GPU %.2f ms, CPU %.2f ms", vwater.litres(), vwater.cells(), vwater.gpuMs, vwaterMs);
    if (fluid) {
      ui.labelf("real: %d particles (%.0f L), %d boundary, GPU %.2f ms / %d substeps", fluid->n, fluid->n * fluid->mass, fluid->nb, fluid->gpuMs, fluid->lastSubs);
      ui.sliderI("Solver iterations", fluid->iterations, 1, 8); ui.sliderI("Substeps / step", fluid->substeps, 1, 8);
      ui.sliderD("Viscosity (XSPH)", fluid->xsph, 0, 0.2, "%.3f"); ui.sliderD("Body drag (XSPH)", fluid->xsphB, 0, 1, "%.2f"); ui.sliderD("Fluid budget ms", fluid->budgetMs, 1, 14, "%.1f");
    }
    if (vwaterInit) { ui.sliderD("Voxel drag lin", vwater.dragLin, 0, 30, "%.1f"); }
  }
  if (page==3 && ui.header("Explosives", openBoom)) {
    ui.label("X     detonate the explosive in sight (or nearest)", 0.9f, 0.8f, 0.6f);
    ui.label("Z     light its fuse: goes off after 3 s", 0.9f, 0.8f, 0.6f);
    ui.label("J     detonate every explosive", 0.9f, 0.8f, 0.6f);
    ui.label("impact: armed 1 s after spawn, then any", 0.9f, 0.8f, 0.6f);
    ui.label("      jolt above the threshold sets it off", 0.9f, 0.8f, 0.6f);
    ui.checkbox("Impact trigger", impactTrigger); ui.sliderD("Impact jolt (m/s)", impactDv, 1, 12, "%.1f");
    ui.sliderD("Blast strength x", blastScale, 0.1, 4, "%.2f"); ui.checkbox("Carve voxels (crater)", blastCarve); ui.sliderD("Crater radius (m)", carveR, 0.04, 0.4, "%.2f");
    int shown = 0;
    for (auto& up : world->bodies) if ((up->s->flags & props::EXPLOSIVE) && shown < 6) {
      shown++; char lb[96]; snprintf(lb, sizeof lb, "%s%s", up->s->name.c_str(), up->fuse > 0 ? "  (lit)" : ""); ui.text((float)ui.cx, (float)ui.cy + 4, lb, 1, 0.6f, 0.5f);
      ui.cx = ui.cx0() + ui.cw - 124; if (ui.button("Fuse", false, 54)) up->fuse = 3.0; if (ui.button("Boom", true, 58)) { detonate(up.get()); break; } ui.newline();
    }
    if (ui.button("Detonate all (J)")) detonateAll();
    ui.newline(); ui.labelf("%d explosions so far", explosions);
  }
  if (page==1 && ui.header("Import model", openImp)) {
    ui.sliderD("Longest side (cm)", impSize, 4, 160, "%.0f");
    std::vector<std::string> mats; for (size_t i = 1; i < MATS().size(); i++) mats.push_back(MATS()[i].name);
    int mi = impMat - 1; if (ui.choice("Material", mi, mats)) impMat = mi + 1;
    ui.checkbox("Bake into terrain (static voxels)", impBake);
    if (ui.button("Open .obj / .stl ...")) { std::wstring f = openFileDialog(); if (!f.empty()) impInfo = importModel(f, impSize, impMat, impBake); }
    ui.newline(); ui.labelf("%s", impInfo.c_str());
  }
  if (page==3 && ui.header("GPU props (compute)", openGPU)) {
    std::vector<std::string> ps = { "4 cm particles (fast)", "2 cm particles (fine)" };
    if (ui.choice("Particle size", psChoice, ps)) rebuildGPU(psChoice ? 0.02 : 0.04);
    ui.sliderI("Spawn count", spawnN, 100, 20000);
    if (ui.button("Spawn")) spawnProps(spawnN);
    if (ui.button("Clear", false) && gpu) gpu->clear();
    ui.newline();
    if (gpu) {
      ui.sliderI("Substeps / step", gpu->substeps, 1, 8); ui.sliderD("Stiffness w", gpu->omega, 40, 250, "%.0f"); ui.sliderD("Damping zeta", gpu->zeta, 0.05, 1);
      ui.sliderD("Friction mu", gpu->mu, 0, 1.2); ui.sliderD("GPU budget ms", gpu->budgetMs, 1, 14, "%.1f");
      ui.labelf("%d props, %.2f ms/substep, dropped %lld", gpu->n, gpu->subMs, gpu->dropped);
    } else ui.label("GPU props unavailable");
  }
  if (page==3 && ui.header("Prop physics (CPU)", openPhys)) {
    ui.sliderI("Velocity iterations", world->iterations, 1, 30); ui.sliderI("Position iterations", world->posIterations, 0, 12);
    ui.sliderI("Shock passes", world->shockPasses, 0, 6); ui.sliderD("Gravity", world->gravity, -20, 0); ui.sliderD("Time scale", timeScale, 0.05, 2);
    ui.checkbox("Sleeping", world->allowSleep);
    if (ui.button("Wake all", false)) for (auto& b : world->bodies) world->wake(b.get());
    ui.newline();
  }
  if (page==3 && ui.header("Rendering", openRender)) {
    ui.checkbox("Sun shadows", sunShadows); ui.checkbox("LOD (half-res far terrain)", lodOn); ui.checkbox("Grass", grassSys.on); ui.checkbox("Clouds", cloudSys.on); ui.sliderD("Cloud cover", cloudSys.cover, 0, 1, "%.2f"); ui.checkbox("Grass horizon culling", grassSys.horizonOn); ui.sliderD("LOD distance (m)", lodNearM, 10, 120, "%.0f"); ui.checkbox("SSAO", R.ssao); ui.checkbox("Contact shadows", R.contactShadows); ui.checkbox("Show 2 cm particles", showParticles); ui.checkbox("VSync", vsync);
    ui.sliderD("Field of view", fovDeg, 40, 110, "%.0f"); ui.sliderD("Render scale", renderScale, 0.4, 1.5);
    { double cb = sn::cubeness; ui.sliderD("Voxel cubeness", cb, 0, 1, "%.2f"); if (std::fabs(cb - sn::cubeness) > 0.004) { sn::cubeness = (float)cb; remeshAll(); } }
  }
  if (page==2 && ui.header("Terraform  (T)", openTerra)) {
    ui.checkbox("Terraform tool (LMB dig / RMB add, wheel = radius)", terraform);
    { std::vector<std::string> tm = { "Dig / raise", "Smooth", "Flatten" }; ui.choice("Brush", tfMode, tm); }
    ui.sliderD("Radius (m)", tfRadius, 0.04, 1.5, "%.2f"); ui.sliderD("Strength", tfStrength, 0.1, 1.0, "%.2f");
    { std::vector<std::string> mats; for (auto& m : MATS()) mats.push_back(m.name); int mi = brushMat - 1; if (ui.choice("Material", mi, mats)) brushMat = mi + 1; }
    ui.label("Smooth: LMB. Flatten: LMB cuts and fills to the clicked height, RMB cuts only.", 0.7f, 0.75f, 0.85f);
    ui.label(mapKind == MAP_WORLD ? "World edits are saved per seed (saves/)." : "Edits last until the map is reloaded.", 0.7f, 0.75f, 0.85f);
  }
  if (page==0 && ui.header("Scene", openScene)) {
    std::vector<std::string> mats; for (size_t i = 1; i < MATS().size(); i++) mats.push_back(MATS()[i].name);
    int mi = brushMat - 1; if (ui.choice("Voxel brush", mi, mats)) brushMat = mi + 1;
    if (ui.button("Reset props", false)) { spawnMapScene(); kinDirty = true; }
    ui.newline();
  }
  if (page==0 && ui.header("Selected object", openInsp)) {
    RigidBody* b = world->selected;
    if (!b) ui.label("LMB an object in the viewport to select it.");
    else {
      ui.labelf("%s  %.3f kg  %zu particles (%s)", b->s->name.c_str(), b->s->mass, b->s->particles.size() / 3, b->s->particleMode.c_str());
      ui.labelf("pos %.2f %.2f %.2f  %s", b->pos.x, b->pos.y, b->pos.z, b->sleeping ? "asleep" : "awake");
      ui.sliderF("Friction", b->friction, 0, 1.5); ui.sliderF("Restitution", b->restitution, 0, 1); ui.sliderF("Grab stiffness", b->grabStiffness, 0.2f, 3);
      if (ui.button("Wake", false)) world->wake(b);
      if (ui.button("Lift 1 m", false)) { b->pos.y += 1; world->wake(b); b->updateDerived(); }
      if (ui.button("Delete")) { world->removeBody(b); kinDirty = true; }
      ui.newline();
    }
  }
  ui.editorDockEnd(pane,offsets[page]);
  char timing[128]; snprintf(timing,sizeof timing,"FRAME  %.1f ms   |   RENDER CPU  %.1f ms   |   %.0f FPS",frameMs,renderMsLast,fps);
  ui.editorFooter(pane,timing,"WASD move   Q/E height   RMB look   LMB grab");
  ui.end();
}

// the sound of the world: the surf (levels from the sea's compute shader), things falling in, your steps (beach/sound.h)
static Sound worldSound; static bool soundUp = false;
static void hearWorld(double dt) {
  if (testRun) return; if (!soundUp) { worldSound.start(); soundUp = true; }
  const float on = soundOn && !inMenu ? 1.f : 0.f, *a = seaSys.levels; auto lev = [&](float v, float k) { return on * (1 - std::exp(-v * k)); };
  worldSound.crashL = lev(a[0], 1.2f); worldSound.crashR = lev(a[1], 1.2f); worldSound.fizzL = lev(a[2], 1.0f); worldSound.fizzR = lev(a[3], 1.0f); worldSound.hissL = lev(a[4], 1.5f); worldSound.hissR = lev(a[5], 1.5f);
  worldSound.under = seaSys.under ? 1.f : 0.f; worldSound.dig = on * (terraform && (tfL || tfR) ? 0.5f : 0.f);
  if (seaSys.splash > 0.05f) { worldSound.splash = on * seaSys.splash; seaSys.splash = 0; }
  static V3 last = player.pos; static double walked = 0; double m = std::hypot(player.pos.x - last.x, player.pos.z - last.z); last = player.pos; if (player.fly || m > 1 || std::fabs(player.vel.y) > 0.5) walked = 0; else walked += m;
  if (walked > 0.75) { walked = 0; double top, d; worldSound.stepWet = seaSys.surfaceAt(player.pos.x, player.pos.z, top, d); worldSound.step = on * 0.5f; }
  (void)dt;
}
static void hushWorld() { if (soundUp) { worldSound.stop(); soundUp = false; } }

static void frame() {
  double t = now(), dt = std::min(0.05, t - lastT); lastT = t;
  if (mapKind == MAP_NONE) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, winW, winH); glClearColor(0.04f, 0.05f, 0.07f, 1); glClear(GL_COLOR_BUFFER_BIT);
    drawUI(0, 0, winW, winH); SwapBuffers(hdc); return;
  }
  static double fpsAcc = 0; static int fpsN = 0; fpsAcc += dt; fpsN++; if (fpsAcc > 0.5) { fps = fpsN / fpsAcc; frameMs = fpsAcc * 1000 / fpsN; fpsAcc = 0; fpsN = 0; }
  msgT -= dt; modelsTick();
  waterTime += dt;
  // camera look
  if (captured || (editor && rmbDrag)) { double s = editor ? 0.004 : 0.0022; player.yaw -= mouseDX * s; player.pitch = std::clamp(player.pitch - mouseDY * s, -1.55, 1.55); }
  mouseDX = mouseDY = 0;
  // editor viewport geometry
  int vpX = 0, vpY = 0, vpW = winW, vpH = winH;
  if (editor) { UI::Workbench pane{winW,winH}; vpX = pane.rail; vpY = pane.bottom; vpW = pane.viewW(); vpH = pane.viewH(); player.fly = true; }
  const int vpTop=winH-vpY-vpH;
  if (!inMenu) player.update(dt, captured || (editor && GetForegroundWindow() == hwnd));
  V3 E = player.eye(); Basis B = camBasis(player.yaw, player.pitch);
  V3 camVel = (E - prevEye) * (1 / std::max(dt, 1e-4)); prevEye = E;
  auto& h = world->held;
  auto mouseDir = [&]() {   // editor: ray through the mouse cursor in the viewport
    double x = (ui.mx - vpX) / (double)vpW * 2 - 1, y = 1 - (ui.my - vpTop) / (double)vpH * 2;
    double th = std::tan(fovDeg * 3.14159265 / 360), asp = vpW / (double)vpH;
    V3 d = B.f + B.r * (x * th * asp) + B.u * (y * th); return d * (1 / len(d));
  };
  if (edGrab && (!editor || !ui.mDown)) { edGrab = false; release(false); }
  if (h.body) { h.target = E + (edGrab ? mouseDir() : B.f) * h.dist; h.camVel = camVel; h.camYawQ = qy(player.yaw); h.hasTarget = true; if (!edGrab && len(h.body->toWorld(h.lp) - h.target) > 1.5) { release(false); say("lost grip"); } }
  if (terraform && captured && !inMenu && (tfL || tfR) && now() - tfLast > 0.06) { tfLast = now(); terraformApply(tfR && !tfL); }
  if (groundedit::edits().dirty && now() - editsSaveT > 8) { editsSaveT = now(); saveEdits(); }
  accum += dt * timeScale; int n = 0;
  double tw0 = now();
  { int ns = std::min(4, (int)(accum / world->dt));   // bodies feel the water once per frame, for every substep this frame runs
    double t1 = now(); if (ns > 0 && vwaterInit && vwater.live) vwater.couple(*world, world->dt * ns); vwT[0] += (now() - t1) * 1000;
    if (ns > 0 && mapKind == MAP_WORLD) seaSys.couple(*world, world->dt * ns); }
  while (accum >= world->dt && n < 4) {
    world->step(); checkExplosives(world->dt);
    accum -= world->dt; n++;
  }
  // voxel water: 60 steps per simulated second, in compute shaders; nothing waits for it
  { static double wacc = 0; wacc = std::min(wacc + dt * timeScale, 2.0 / 60);
    if (vwaterInit && vwater.live) { double t1 = now(); int k = (int)(wacc * 60); wacc -= k / 60.0; vwater.run(k); vwT[1] += (now() - t1) * 1000; vwT[3] += 1; } }
  vwaterMs = (now() - tw0) * 1000 - world->stats.stepMs * n;
  updateSparks(dt);
  if (mapKind == MAP_WORLD) {   // GPU water field: publish finished jobs; keep the height grid round the player
    wfield.publish(fluid.get());
    if (((fluid && fluid->n) || (gpu && gpu->n)) && wfield.have && !wfield.busy && !wfield.gridCovers(player.pos.x, player.pos.z, 30))
      wfield.request(player.pos.x, player.pos.z, wfield.curFx, wfield.curFy, wfield.curFz);
  }
  if (fluid && fluid->n) {
    if (mapKind == MAP_WORLD) { seaSys.sampler(fluid->sea, fluid->seaC, fluid->seaB, fluid->seaH); fluid->seaDep = seaSys.buf[sea::System::RCV]; } else fluid->sea[3] = 0;
    fluid->couple(*world); fluid->step(n);
    if (mapKind == MAP_WORLD && seaSys.on && fluid->n && fluid->atSea) seaSys.recvVol = fluid->mass / 1000;
  }
  if (n == 4) accum = 0;
  if (gpu) {
    if (gheld >= gpu->n) gheld = -1;
    gpu->held = gheld; if (gheld >= 0) { gpu->holdT = E + B.f * gheldDist; gpu->camV = camVel; }
    if (gpu->n && (world->stats.awake > 0 || kinDirty)) { gpu->setKinematic(*world); kinDirty = false; }
    if (mapKind == MAP_WORLD) {   // ground from the water field, buoyancy from the sea sim
      gpu->extBits = wfield.bitsBuf; gpu->hgBuf = fluid ? fluid->hgBuf : 0;
      if (fluid) { memcpy(gpu->org, fluid->org, 16); memcpy(gpu->hgo, fluid->hgo, 16); }
      seaSys.sampler(gpu->sea, gpu->seaC, gpu->seaB, gpu->seaH);
    }
    if (gpu->n || mapKind != MAP_WORLD) gpu->step(n);
  }
  preMsLast = (now() - t) * 1000;
  if (mapKind == MAP_WORLD) { double ts = now(); crossMsLast = 0; streamUpdate(E, 4.0, 5.0); streamMsLast = (now() - ts) * 1000; }
  else if (!grid->dirty.empty()) { std::vector<int> l(grid->dirty.begin(), grid->dirty.end()); grid->dirty.clear(); remeshStatic(l); }
  freeDeadMeshes(0.5);   // every map: edits on fixed grids drop meshes too
  // editor click-select
  if (editor && !inMenu && ui.mPressed && ui.mx >= vpX && ui.mx < vpX+vpW && ui.my >= vpTop && ui.my < vpTop+vpH) {
    double x = (ui.mx - vpX) / (double)vpW * 2 - 1, y = 1 - (ui.my - vpTop) / (double)vpH * 2;
    double th = std::tan(fovDeg * 3.14159265 / 360), asp = vpW / (double)vpH;
    V3 d = B.f + B.r * (x * th * asp) + B.u * (y * th); d = d * (1 / len(d));
    Pick p = pick(E, d, 30); world->selected = p.body;
    if (p.body && !h.body) {   // pick it up: it follows the mouse until the button is released (wheel = distance)
      RigidBody* b2 = p.body; h.body = b2; h.lp = b2->toLocal(E + d * p.t); h.dist = p.t; h.relQ = qmul(qconj(qy(player.yaw)), b2->q); h.camYawQ = qy(player.yaw);
      h.hasTarget = false; b2->held = true; world->wake(b2); edGrab = true;
    }
  }
  // render
  int rw = std::max(16, (int)(vpW * renderScale)), rh = std::max(16, (int)(vpH * renderScale));
  R.resize(rw, rh);
  Renderer::Frame f;
  // camera-relative: every position below is world - E, so floats stay exact far from the origin
  renderOrigin = E;
  double zn = mapKind == MAP_WORLD ? std::max(0.02, 0.5 * VS) : 0.01, zf = mapKind == MAP_WORLD ? terr.viewRadius * 1.2 : 30;
  f.proj = perspective(fovDeg * 3.14159265 / 180, rw / (double)rh, zn, zf); f.view = viewMatrix(v3(0, 0, 0), B); f.vp = mul4(f.proj, f.view); f.invProj = inv4(f.proj);
  float ivr[9] = { (float)B.r.x, (float)B.r.y, (float)B.r.z, (float)B.u.x, (float)B.u.y, (float)B.u.z, (float)-B.f.x, (float)-B.f.y, (float)-B.f.z }; memcpy(f.invViewRot, ivr, sizeof ivr);
  Renderer::planesFrom(f.vp, f.planes);
  static std::vector<DrawItem> statics, dyn; statics.clear(); dyn.clear();
  for (auto& [k, it] : lodDraw) {
    DrawItem q = it.d; double hc = CS * VS;
    q.model[12] = float(it.d.org[0] - E.x); q.model[13] = float(it.d.org[1] - E.y); q.model[14] = float(it.d.org[2] - E.z);
    q.c[0] = float(it.d.org[0] + hc - E.x); q.c[1] = float(it.d.org[1] + hc - E.y); q.c[2] = float(it.d.org[2] + hc - E.z);
    statics.push_back(q);
  }
  for (auto& [k, d] : staticDraw) {
    DrawItem q = d; double hc = CS * VS * 0.5;
    q.model[12] = float(d.org[0] - E.x); q.model[13] = float(d.org[1] - E.y); q.model[14] = float(d.org[2] - E.z);
    q.c[0] = float(d.org[0] + hc - E.x); q.c[1] = float(d.org[1] + hc - E.y); q.c[2] = float(d.org[2] + hc - E.z);
    statics.push_back(q);
  }
  for (auto& up : world->bodies) {
    RigidBody* b = up.get(); const M3& Rm = b->R;
    if (b->s->triMesh) {
      V3 tt = b->toWorld(b->s->com * -1.0), cc = b->toWorld(b->s->meshC) - E; float s = float(VS * b->s->meshS);
      for (auto* gm : b->s->meshes) {
        DrawItem d{}; d.gm = gm;
        float m[16] = { float(Rm[0] * s), float(Rm[3] * s), float(Rm[6] * s), 0, float(Rm[1] * s), float(Rm[4] * s), float(Rm[7] * s), 0, float(Rm[2] * s), float(Rm[5] * s), float(Rm[8] * s), 0, float(tt.x - E.x), float(tt.y - E.y), float(tt.z - E.z), 1 };
        memcpy(d.model, m, sizeof m); float nr[9] = { (float)Rm[0], (float)Rm[3], (float)Rm[6], (float)Rm[1], (float)Rm[4], (float)Rm[7], (float)Rm[2], (float)Rm[5], (float)Rm[8] }; memcpy(d.nrm, nr, sizeof nr);
        d.c[0] = (float)cc.x; d.c[1] = (float)cc.y; d.c[2] = (float)cc.z; d.r = (float)b->s->meshR; d.tint = b == h.body || b == world->selected; dyn.push_back(d);
      }
      continue;
    }
    for (size_t i = 0; i < b->s->meshes.size(); i++) {
      auto& o = b->s->meshOff[i]; V3 l = v3(o[0] * VS, o[1] * VS, o[2] * VS) - b->s->com, tt = b->toWorld(l);
      DrawItem d{}; d.gm = b->s->meshes[i]; float s = (float)VS;
      float m[16] = { float(Rm[0] * s), float(Rm[3] * s), float(Rm[6] * s), 0, float(Rm[1] * s), float(Rm[4] * s), float(Rm[7] * s), 0, float(Rm[2] * s), float(Rm[5] * s), float(Rm[8] * s), 0, float(tt.x - E.x), float(tt.y - E.y), float(tt.z - E.z), 1 };
      memcpy(d.model, m, sizeof m); float nr[9] = { (float)Rm[0], (float)Rm[3], (float)Rm[6], (float)Rm[1], (float)Rm[4], (float)Rm[7], (float)Rm[2], (float)Rm[5], (float)Rm[8] }; memcpy(d.nrm, nr, sizeof nr);
      double hc = CS * VS * 0.5; V3 c = b->toWorld(l + v3(hc, hc, hc)) - E; d.c[0] = (float)c.x; d.c[1] = (float)c.y; d.c[2] = (float)c.z; d.r = float(hc * 1.8);
      d.tint = b == h.body || b == world->selected; dyn.push_back(d);
    }
  }
  f.statics = &statics; f.dyn = &dyn;
  if (gpu && gpu->n) for (size_t t2 = 0; t2 < propTypes.size(); t2++) {
    Renderer::Frame::Inst in; in.gm = propTypes[t2].body->meshes[0]; V3 c = propTypes[t2].body->com; in.com[0] = (float)c.x; in.com[1] = (float)c.y; in.com[2] = (float)c.z;
    in.cmdBuf = gpu->buf[15]; in.type = (int)t2; in.listBase = (unsigned)(t2 * GP_MAX_BODIES); f.inst.push_back(in);
  }
  float L0[6] = { 0, -1000, 0, 0, 0, 0 }, L1[6] = { 0, -1000, 0, 0, 0, 0 }, L2[6] = { 0, -1000, 0, 0, 0, 0 };
  auto rel = [&](float* L, V3 p) { L[0] = float(p.x - E.x); L[1] = float(p.y - E.y); L[2] = float(p.z - E.z); };
  if (mapKind == MAP_ROOM) { float a[6] = { 0, 0, 0, 2.4f, 2.25f, 2.0f }, b2[6] = { 0, 0, 0, 0.5f, 0.55f, 0.7f }; memcpy(L0, a, 24); memcpy(L1, b2, 24); rel(L0, v3(4.16, 2.75, 4.16)); rel(L1, v3(1.2, 2.6, 7.2)); }
  if (lamp) { float l2[6] = { 0, 0, 0, 1.6f, 1.3f, 0.85f }; memcpy(L2, l2, 24); rel(L2, lamp->s->triMesh ? worldOfMesh(lamp, v3(0, 1.40, 0)) : worldOfCm(lamp, v3(18, 140, 18))); }
  if (flashT > 0) { float k = float(flashT / 0.4); k *= k; float fl[6] = { 0, 0, 0, 14 * k, 8 * k, 3 * k }; memcpy(L1, fl, 24); rel(L1, flashP + v3(0, 0.15, 0)); }
  memcpy(f.lights[0], L0, 24); memcpy(f.lights[1], L1, 24); memcpy(f.lights[2], L2, 24);
  static const double WSUN[3] = { -0.42, 0.62, 0.34 };
  static const double RSUN[3] = { 0.12, 0.32, -0.94 };   // matches the sky panorama: low sun downrange
  const double* sun = mapKind == MAP_WORLD ? WSUN : ROOM_SUN;
  double sl = std::sqrt(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
  for (int i = 0; i < 3; i++) f.sun[i] = float(sun[i] / sl);
  memcpy(f.sunCol, SUN_COL, sizeof f.sunCol);
  if (mapKind == MAP_ROOM) { f.sunCol[0] = f.sunCol[1] = f.sunCol[2] = 0; }
  memcpy(f.skyZen, SKY_ZEN, sizeof f.skyZen); memcpy(f.skyHor, SKY_HOR, sizeof f.skyHor);
  f.fogK = mapKind == MAP_WORLD ? float(1.25 / 1400.0) : mapKind == MAP_ROOM ? 0.0f : FOG_K;
  f.water = mapKind != MAP_ROOM;
  f.waterY = float((mapKind == MAP_WORLD ? wgp.seaY : -100.0) - E.y); f.waterTime = (float)waterTime;
  f.thickScale = mapKind == MAP_WORLD ? 0.35f / 3.0f : 1.0f; f.voxM = (float)VS;
  f.shadowR = !sunShadows || mapKind == MAP_ROOM ? 0.0f : mapKind == MAP_WORLD ? (float)std::min(48.0, viewDist * 0.85) : 5.5f;
  f.camWorld[0] = E.x; f.camWorld[1] = E.y; f.camWorld[2] = E.z;
  f.origin[0] = (float)E.x; f.origin[1] = (float)E.y; f.origin[2] = (float)E.z;
  f.camPos[0] = f.camPos[1] = f.camPos[2] = 0;
  memcpy(f.waterDeep, WATER_DEEP, sizeof f.waterDeep); memcpy(f.waterShallow, WATER_SHALLOW, sizeof f.waterShallow);
  if (!h.body && gheld < 0 && (captured || editor)) {
    Pick p = pick(E, B.f);
    if (p.hit && p.gpuIdx < 0) {
      LineSet ls; ls.color[0] = ls.color[1] = ls.color[2] = 1; ls.color[3] = 0.9f; V3 C[8];
      for (int i = 0; i < 8; i++) { V3 lc = v3((p.h.x + (i & 1)) * VS, (p.h.y + ((i >> 1) & 1)) * VS, (p.h.z + ((i >> 2) & 1)) * VS); C[i] = p.body ? p.body->toWorld(lc - p.body->s->com) : lc; }
      int E2[24] = { 0,1,2,3,4,5,6,7,0,2,1,3,4,6,5,7,0,4,1,5,2,6,3,7 };
      for (int i = 0; i < 24; i++) { ls.pts.push_back(float(C[E2[i]].x - E.x)); ls.pts.push_back(float(C[E2[i]].y - E.y)); ls.pts.push_back(float(C[E2[i]].z - E.z)); }
      f.lines.push_back(ls);
    }
  }
  if (vwaterInit && vwater.live) {
    auto& W = f.vw; W.cells = vwater.buf[0]; W.solid = vwater.buf[1]; W.surf = vwater.buf[7]; W.faces = vwater.buf[9]; W.cmd = vwater.buf[10]; W.n[0] = vwater.NX; W.n[1] = vwater.NY; W.n[2] = vwater.NZ;
    W.org[0] = (float)vwater.O.x; W.org[1] = (float)vwater.O.y; W.org[2] = (float)vwater.O.z; W.cell = (float)PS;
  }
  static std::vector<float> glassV; glassV.clear();
  f.scenery = mapKind == MAP_ROOM ? 1.0f : 0.0f;
  if (mapKind == MAP_ROOM) for (auto& p : roomPanes) {
    if (grid->getMat(p.probe[0], p.probe[1], p.probe[2]) != 63) continue;   // blown out
    auto P = [&](double c, double y) { return p.xWall ? v3(p.n, y, c) : v3(c, y, p.n); };
    V3 q[6] = { P(p.c0, p.y0), P(p.c1, p.y0), P(p.c1, p.y1), P(p.c0, p.y0), P(p.c1, p.y1), P(p.c0, p.y1) };
    for (auto& v : q) { float a[6] = { (float)v.x, (float)v.y, (float)v.z, p.xWall ? 1.f : 0.f, 0, p.xWall ? 0.f : 1.f }; glassV.insert(glassV.end(), a, a + 6); }
  }
  if (!glassV.empty()) f.glass = &glassV;
  if (fluid && fluid->n) { f.fluidBuf = fluid->buf[0]; f.fluidN = fluid->n; f.fluidR = float(fluid->d * 0.75); }
  if (!sparks.empty()) {
    LineSet g[4]; float cols[4][4] = { { 1.0f, 0.95f, 0.6f, 1 }, { 1.0f, 0.55f, 0.12f, 1 }, { 0.85f, 0.25f, 0.05f, 0.9f }, { 0.25f, 0.24f, 0.23f, 0.55f } };
    for (int k = 0; k < 4; k++) { g[k].points = true; g[k].depth = true; g[k].size = k == 3 ? 0.07f : k == 0 ? 0.018f : 0.03f; memcpy(g[k].color, cols[k], 16); }
    for (auto& sp : sparks) {
      double fr = sp.life / sp.max; int k = sp.kind == 2 ? 3 : sp.kind == 1 ? (fr > 0.5 ? 0 : 1) : (fr > 0.6 ? 0 : fr > 0.3 ? 1 : 2);
      g[k].pts.push_back(float(sp.p.x - E.x)); g[k].pts.push_back(float(sp.p.y - E.y)); g[k].pts.push_back(float(sp.p.z - E.z));
    }
    for (int k = 3; k >= 0; k--) f.lines.push_back(g[k]);
  }
  if (showParticles) for (auto& up : world->bodies) { LineSet ls; ls.points = true; const float* W = world->worldParticles(up.get()); ls.pts.resize(up->wpos.size()); for (size_t q = 0; q < up->wpos.size(); q += 3) { ls.pts[q] = float(W[q] - E.x); ls.pts[q + 1] = float(W[q + 1] - E.y); ls.pts[q + 2] = float(W[q + 2] - E.z); } ls.color[0] = up->sleeping ? 0.3f : 1; ls.color[1] = up->sleeping ? 0.5f : 0.7f; ls.color[2] = up->sleeping ? 1 : 0.2f; ls.color[3] = 1; f.lines.push_back(ls); }
  if (mapKind == MAP_WORLD) {   // sea sim steps (compute) before the frame binds its own storage buffers
    seaSys.update(E.x, E.y, E.z, B.r.x, B.r.z, dt * timeScale, world.get()); hearWorld(dt); f.refraction = true;
    f.simOn = seaSys.planeRect(E.x, E.z, f.simRect);
    if (f.simOn) f.seaDraw = [&f, E](GLuint dtx, GLuint rtx, GLuint, int w, int h) { seaSys.render(f, E.x, E.y, E.z, dtx, rtx, w, h, terr.viewRadius); };
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, winW, winH); glClearColor(0.08f, 0.09f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  if (gpu) { for (int i = 0; i < 17; i++) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, gpu->buf[i]); }
  double tSel = now();
  if (mapKind == MAP_WORLD) {
    terr.update(E.x, E.y, E.z, f.planes); terrMsLast = (now() - tSel) * 1000;
    if (grassSys.on) grassSys.select(E.x, E.y, E.z, f.planes, grid->ncz, VS);
    f.postScene = [&f](GLuint fb, GLuint dt, int w, int h) { cloudSys.render(fb, dt, w, h, f.vp.m, f.invProj.m, f.invViewRot, f.camWorld, f.sun, f.sunCol, f.skyHor, f.skyZen, waterTime); };
    if (seaSys.under) f.postScene = nullptr;   // no clouds over what is seen through the water
    terr.ground = [&f, E](GLuint p) { seaSys.groundUniforms(p, E.x, E.y, E.z, f.sun); };
    f.gExtra = [&f, E] { terr.draw(f.view.m, f.proj.m, E.x, E.z); gpuprof::mark(gpuprof::P_TERRAIN); if (grassSys.on) grassSys.draw(f.view.m, f.proj.m, f.origin, f.planes, VS, waterTime, player.pos.x, player.pos.y, player.pos.z); gpuprof::mark(gpuprof::P_GRASS);
      if (gpu && gpu->n) gpu->bindAll(); };   // terrain and grass bind their own buffers; the instanced props come next
  }
  double tRen = now(); selMsLast = (tRen - tSel) * 1000;
  R.render(f, vpX, vpY); gpuprof::P().endFrame(); renderMsLast = (now() - tRen) * 1000;
  if (renderScale != 1.0) { glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fbOut); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); glBlitFramebuffer(0, 0, rw, rh, vpX, vpY, vpX + vpW, vpY + vpH, GL_COLOR_BUFFER_BIT, GL_LINEAR); }
  { double tu = now(); drawUI(vpX, vpY, vpW, vpH); uiMsLast = (now() - tu) * 1000; }
  static bool lastVsync = true; if (lastVsync != vsync && wglSwapIntervalEXT_) { wglSwapIntervalEXT_(vsync ? 1 : 0); lastVsync = vsync; }
  { double tw = now(); SwapBuffers(hdc); swapMsLast = (now() - tw) * 1000; }
}

static void pump() { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }

// ======================================================================= benchmark
struct FStats { int frames; double avg, fps, p99, max; int over16, over33; };
static FStats measure(double seconds) {
  std::vector<double> ft; double t0 = now(), last = t0;
  while (now() - t0 < seconds && running) { pump(); frame(); double t = now(); ft.push_back((t - last) * 1000); last = t; }
  std::vector<double> s = ft; std::sort(s.begin(), s.end()); double sum = 0; for (double x : ft) sum += x;
  FStats r{ (int)ft.size(), sum / ft.size(), 1000.0 * ft.size() / sum, s[(size_t)(s.size() * 0.99)], s.back(), 0, 0 };
  for (double x : ft) { if (x > 16.7) r.over16++; if (x > 33.4) r.over33++; } return r;
}
static std::string fjson(const FStats& f) { char b[256]; snprintf(b, sizeof b, "{\"frames\":%d,\"avgMs\":%.2f,\"fps\":%.1f,\"p99Ms\":%.2f,\"maxMs\":%.2f,\"over16ms\":%d,\"over33ms\":%d}", f.frames, f.avg, f.fps, f.p99, f.max, f.over16, f.over33); return b; }
// ======================================================================= world test loop (--world-shot [--seed N] [--vs M] [--view M])
static double argNum(const wchar_t* cmd, const wchar_t* key, double def) { const wchar_t* p = wcsstr(cmd, key); return p ? _wtof(p + wcslen(key)) : def; }
static void runWorldShots(const wchar_t* cmd) {
  if (wcsstr(cmd, L"--grass-nohor")) grassSys.horizonOn = false;
  std::string gcLog; auto fmt = [](const char* f, ...) { char b[300]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return std::string(b) + "\n"; };
  auto grassCheck = [&](const char* when) {   // grass surface mirror vs the grid around the camera
    if (!grid) return; V3 E = player.eye(); int bad = 0, tot = 0; grass::ColSurf cs; double tm = CS * VS;
    int ecx = (int)std::floor(E.x / tm), ecz = (int)std::floor(E.z / tm);
    for (int dz = -6; dz <= 6; dz++) for (int dx = -6; dx <= 6; dx++) {
      int cx = ecx + dx, cz = ecz + dz, sc; if (!grid->columnResident(cx, cz) || !grassSys.held(cx, cz, grid->ncz, sc)) continue;
      grass::surfaceOfGrid(*grid, cx, cz, cs);
      int sx = ((cx % grid->ncx) + grid->ncx) % grid->ncx, sz = ((cz % grid->ncz) + grid->ncz) % grid->ncz;
      for (int k = 0; k < 1024; k++) { uint16_t m = grassSys.mirror[(size_t)(sz * CS + k / 32) * grassSys.texW + sx * CS + k % 32]; tot++;
        if (m != cs.s[k]) { if (bad < 6) gcLog += fmt("grasscheck %s col %d,%d k %d mirror top %d kind %d grid top %d kind %d", when, cx, cz, k, m >> 4, m & 15, cs.s[k] >> 4, cs.s[k] & 15); bad++; } }
    }
    gcLog += fmt("grasscheck %s: %d of %d texels differ", when, bad, tot);
  };
  nextSeed = (uint32_t)argNum(cmd, L"--seed ", 1234); worldVS = argNum(cmd, L"--vs ", 0.04); viewDist = argNum(cmd, L"--view ", 56); treeChoice = std::clamp((int)argNum(cmd, L"--trees ", 1), 0, 3); sn::cubeness = (float)argNum(cmd, L"--cube ", 0);
  std::wstring tag = L"native_world"; lodOn = !wcsstr(cmd, L"--nolod"); if (wcsstr(cmd, L"--tag ")) { const wchar_t* p = wcsstr(cmd, L"--tag ") + 6; tag = L"native_world_"; while (*p && *p != L' ') tag += *p++; }
  loadMap(MAP_WORLD);
  double loadMs = lastLoadMs;
  captured = true; showHud = true;
  auto settle = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); if (sstat.meshBacklog == 0 && sstat.backlog == 0 && i > 8) break; } };
  V3 sp = player.pos; player.fly = true;
  // coast direction: march outward until the ground drops below the sea
  double coastYaw = 0;
  for (int k = 0; k < 16; k++) { double a = k * 6.2831853 / 16; for (double r = 10; r < 400; r += 10) if (ft::heightAt(wgp, sp.x - std::sin(a) * r, sp.z - std::cos(a) * r) < wgp.seaY) { coastYaw = a; k = 99; break; } }
  struct View { const wchar_t* name; double up, back, yaw, pitch; } views[] = {
    { L"_ground", 0.0, 0.0, 0.6, -0.05 }, { L"_low", 6.0, 0.0, coastYaw, -0.18 }, { L"_high", 28.0, 0.0, coastYaw + 0.5, -0.35 }, { L"_top", 60.0, 0.0, 1.9, -0.55 },
  };
  for (auto& v : views) {
    double g = ft::heightAt(wgp, sp.x, sp.z);
    player.pos = v3(sp.x, std::max(g, wgp.seaY) + v.up + 0.05, sp.z); player.yaw = v.yaw; player.pitch = v.pitch;
    settle(400); for (int i = 0; i < 3; i++) { pump(); frame(); }
    screenshot(tag + v.name);
    { for (int i = 0; i < 40; i++) { pump(); frame(); } auto& G = gpuprof::P(); char pb[300]; double t0 = now(); for (int i = 0; i < 30; i++) { pump(); frame(); } double fms = (now() - t0) * 1000 / 30;
      snprintf(pb, sizeof pb, "view %ls: frame %.2f ms | GPU %.2f: gbuffer %.2f terrain %.2f (%d tiles) grass %.2f (%.2fM blades) light+water %.2f clouds %.2f post %.2f\n", v.name, fms, G.total, G.ms[1], G.ms[2], terr.drawnTiles, G.ms[3], grassSys.bladesDrawn / 1e6, G.ms[4], G.ms[5], G.ms[6]); gcLog += pb; }
  }
  // clouds: from the ground looking up, inside the layer, above it
  for (auto [alt, pitch, name] : { std::tuple<double, double, const wchar_t*>{ 2.0, 0.45, L"_sky" }, { 300.0, 0.05, L"_incloud" }, { 520.0, -0.25, L"_abovecloud" } }) {
    double g = ft::heightAt(wgp, sp.x, sp.z); player.pos = v3(sp.x, std::max(g, wgp.seaY) + alt, sp.z); player.yaw = coastYaw; player.pitch = pitch;
    settle(200); for (int i = 0; i < 3; i++) { pump(); frame(); } screenshot(tag + name);
    { for (int i = 0; i < 40; i++) { pump(); frame(); } auto& G = gpuprof::P(); char pb[300]; double t0 = now(); for (int i = 0; i < 30; i++) { pump(); frame(); } double fms = (now() - t0) * 1000 / 30;
      snprintf(pb, sizeof pb, "view %ls: frame %.2f ms | GPU %.2f: gbuffer %.2f terrain %.2f (%d tiles) grass %.2f (%.2fM blades) light+water %.2f clouds %.2f post %.2f\n", name, fms, G.total, G.ms[1], G.ms[2], terr.drawnTiles, G.ms[3], grassSys.bladesDrawn / 1e6, G.ms[4], G.ms[5], G.ms[6]); gcLog += pb; }
  }
  // the nearest village and its boat
  ft::Village vil;
  if (ft::nearestVillage(wgp, sp.x, sp.z, vil)) {
    auto lookAt = [&](V3 eye, V3 tgt, const std::wstring& name) {
      player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z));
      lastCCX = INT_MIN; settle(600); for (int i = 0; i < 3; i++) { pump(); frame(); } screenshot(tag + name);
    };
    double vl = vil.level;
    lookAt(v3(vil.cx + 26, vl + 9, vil.cz + 20), v3(vil.cx, vl + 2, vil.cz), L"_village");
    if (!vil.plots.empty()) { auto& p = vil.plots.back(); lookAt(v3(p.x + 9, p.level + 2.2, p.z + 8), v3(p.x, p.level + 2.5, p.z), L"_house"); }
    for (auto& p : vil.plots) if (p.pre == ft::lib().longhouse) { lookAt(v3(p.x + 7, p.level + 1.65, p.z - 6), v3(p.x, p.level + 3.0, p.z), L"_thatch"); break; }
    if (vil.hasBoat) lookAt(v3(vil.boat.x + 12, wgp.seaY + 4, vil.boat.z + 10), v3(vil.boat.x, wgp.seaY + 1.5, vil.boat.z), L"_boat");
  }
  // flight: 18 m/s for 12 s at 20 m above the ground, frame times + streaming backlog
  player.pos = v3(sp.x, std::max(ft::heightAt(wgp, sp.x, sp.z), wgp.seaY) + 20, sp.z); player.yaw = coastYaw + 1.2; player.pitch = -0.2;
  std::string spikeLog; std::vector<double> ft; int maxBack = 0, maxMeshBack = 0; double t0 = now(), last = t0;
  while (now() - t0 < 12 && running) {
    double dtf = now() - last; V3 fw = v3(-std::sin(player.yaw), 0, -std::cos(player.yaw));
    player.pos = player.pos + fw * (18 * std::max(dtf, 0.0));
    double g = ft::heightAt(wgp, player.pos.x, player.pos.z); player.pos.y += ((std::max(g, wgp.seaY) + 20) - player.pos.y) * 0.05;
    pump(); frame(); double t = now(); ft.push_back((t - last) * 1000); last = t;
    if (ft.back() > 8.0) { char sb[400]; snprintf(sb, sizeof sb, "spike %.1f ms (frame %zu): pre %.2f stream %.2f (cross %.2f) select %.2f (terrain %.2f, grass hor %.2f horUp %.2f tiles %.2f up %.2f) render %.2f ui %.2f swap %.2f\n", ft.back(), ft.size() - 1, preMsLast, streamMsLast, crossMsLast, selMsLast, terrMsLast, grassSys.msHorizon, grassSys.msHorUpload, grassSys.msTiles, grassSys.msUpload, renderMsLast, uiMsLast, swapMsLast); crossMsLast = 0; spikeLog += sb; }
    maxBack = std::max(maxBack, sstat.backlog); maxMeshBack = std::max(maxMeshBack, sstat.meshBacklog);
  }
  screenshot(tag + L"_flight");
  std::vector<double> s2 = ft; std::sort(s2.begin(), s2.end()); double sum = 0; for (double x : ft) sum += x;
  size_t verts = 0, lodVerts = 0; for (auto& [k, d] : staticDraw) verts += d.gm->nv; for (auto& [k, it] : lodDraw) lodVerts += it.d.gm->nv;
  auto ms = grid->memoryStats();
  char b[1024];
  snprintf(b, sizeof b, "seed %u\nvoxel %.3f m\nview %.0f m\nwindow %dx%dx%d chunks\nprefab library %.0f ms\nload (generate + mesh view radius) %.0f ms\ngen %.3f ms/column (one thread)\nmesh %.3f ms/chunk (one thread)\n"
    "meshed chunks %zu, %.2fM verts; LOD cells %zu, %.2fM verts\nmixed chunks %d, grid memory %.0f MB\nflight 18 m/s: %zu frames, avg %.2f ms (%.0f fps), p99 %.2f ms, max %.2f ms\nmax gen backlog %d columns, max mesh backlog %d chunks\n",
    wgp.seed, VS, viewDist, grid->ncx, grid->ncy, grid->ncz, libMs, loadMs, sstat.genMsPerCol, sstat.meshMsPerChunk, staticDraw.size(), verts / 1e6, lodDraw.size(), lodVerts / 1e6, ms.mixed, ms.bytes / 1048576.0,
    ft.size(), sum / std::max<size_t>(1, ft.size()), 1000.0 * ft.size() / std::max(1.0, sum), s2.empty() ? 0 : s2[(size_t)(s2.size() * 0.99)], s2.empty() ? 0 : s2.back(), maxBack, maxMeshBack);
  // top-surface material histogram within 40 m of the spawn (what the ground is actually made of)
  std::map<int, int> hist; std::string hs = "top materials near spawn:";
  for (int i = 0; i < 4000; i++) {
    double x = sp.x + (wg::rnd01(wg::hash32(i * 2 + 1)) - 0.5) * 80, z = sp.z + (wg::rnd01(wg::hash32(i * 2 + 2)) - 0.5) * 80;
    int ix = (int)std::floor(x / VS), iz = (int)std::floor(z / VS), top = -1;
    for (int y = grid->ny - 1; y >= 0; y--) if (grid->isOcc(ix, y, iz)) { top = y; break; }
    if (top >= 0) hist[grid->getMat(ix, top, iz)]++;
  }
  for (auto& [m, n] : hist) { char t[80]; snprintf(t, sizeof t, " %s=%d", MATS()[m].name.c_str(), n); hs += t; }
  strncat(b, (hs + "\n").c_str(), sizeof b - strlen(b) - 1);
  FILE* f = _wfopen((docsDir() + L"\\" + tag + L".txt").c_str(), L"wb"); if (f) { fwrite(b, 1, strlen(b), f); fwrite(spikeLog.data(), 1, spikeLog.size(), f); fwrite(gcLog.data(), 1, gcLog.size(), f); fclose(f); }
}


// ======================================================================= room test loop (--room-shot): props, both waters, an explosion
static void runRoomShots(const wchar_t* cmd) {
  loadMap(MAP_ROOM); captured = true; showHud = true; player.fly = true;
  const double FLOOR = 0.16;
  std::string log; char b[512];
  auto run = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); } };
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  auto timed = [&](int frames, const char* what) {
    double t0 = now(), mx = 0, phys = 0; for (int i = 0; i < frames && running; i++) { double a = now(); pump(); frame(); mx = std::max(mx, now() - a); phys += world->stats.stepMs; }
    double avg = (now() - t0) / frames * 1000;
    snprintf(b, sizeof b, "%-34s %6.2f ms/frame (%5.1f fps), worst %.1f ms | bodies %zu, CPU step %.2f ms | voxel water %zu cells %.2f ms | fluid %d p, GPU %.2f ms, %d boundary\n",
      what, avg, 1000 / avg, mx * 1000, world->bodies.size(), phys / std::max(1, frames), vwaterInit ? vwater.cells() : 0, vwaterMs, fluid ? fluid->n : 0, fluid ? fluid->gpuMs : 0, fluid ? fluid->nb : 0);
    log += b;
  };
  double tl = now(); auto& C = props::cat(); size_t nprops = C.e.size();
  // 1. the remodelled room
  lookAt(v3(1.6, 1.55, 6.6), v3(4.2, 0.6, 3.4)); run(40); timed(60, "room idle"); screenshot(L"native_room_overview");
  lookAt(v3(5.6, 1.35, 4.6), v3(8.2, 1.6, 3.2)); run(3); screenshot(L"native_room_window");
  lookAt(v3(4.0, 1.5, 2.2), v3(4.2, 1.5, 0.0)); run(3); screenshot(L"native_room_window_n");
  lookAt(v3(2.6, 1.35, 4.9), v3(4.2, 0.85, 4.1)); run(5); screenshot(L"native_room_table");
  lookAt(v3(1.55, 1.3, 2.0), v3(0.3, 0.9, 2.0)); run(5); screenshot(L"native_room_shelf");
  // 2. every catalogue prop on a grid on the floor (furniture excluded)
  int k = 0; double t0 = now();
  for (size_t i = 0; i < nprops; i++) {
    if (C.e[i].cat == "furniture") continue;
    RigidBody* p = add(propShape((int)i)); int col = k % 8, row = k / 8; k++;
    placeBottom(p, 1.3 + col * 0.42, FLOOR + 0.01, 4.9 + row * 0.42, qy(0.4 + k * 0.7)); p->armT = 1e9;   // explosives stay safe for the photo
    world->wake(p);
  }
  snprintf(b, sizeof b, "catalogue: %zu props, %d spawned (built + voxelized + uploaded in %.0f ms)\n", nprops, k, (now() - t0) * 1000); log += b;
  run(120); timed(60, "catalogue props settled");
  lookAt(v3(2.9, 1.25, 8.0), v3(2.75, 0.2, 5.7)); run(5); screenshot(L"native_room_props");
  lookAt(v3(2.2, 0.7, 6.85), v3(2.0, 0.2, 5.6)); run(5); screenshot(L"native_room_props_close");
  // 3. voxel water poured over a duck, a ball and a box near the north wall
  auto put = [&](const char* n, double x, double z, double yoff = 0) { RigidBody* p = addProp(n); if (p) { placeBottom(p, x, FLOOR + yoff, z, qy(0.3)); world->wake(p); } return p; };
  put("rubber duck", 6.0, 1.3); put("beach ball", 6.6, 1.0); put("cardboard box 30", 7.2, 1.4); put("plate", 6.3, 1.7);
  for (int i = 0; i < 3; i++) pourWater(v3(6.6, FLOOR + 0.25 + i * 0.32, 1.25), 0.6, 0);
  run(60); lookAt(v3(5.4, 1.2, 2.9), v3(6.6, 0.2, 1.25)); run(5); screenshot(L"native_room_voxelwater_pour");
  run(1800); timed(60, "voxel water settled"); screenshot(L"native_room_voxelwater");
  // 4. real water: a 0.5 m block dropped next to the box stack, with props to float
  put("rubber duck", 1.4, 1.3); put("toy car", 1.9, 1.0); put("bottle", 1.2, 1.8); put("teddy bear", 2.2, 1.7);
  pourWater(v3(1.6, FLOOR + 0.3, 1.4), 0.5, 1);
  log += fluid ? "fluid ok\n" : "fluid FAILED (see room_fluid_error.txt)\n";
  run(25); lookAt(v3(2.9, 1.15, 2.95), v3(1.6, 0.25, 1.35)); run(5); screenshot(L"native_room_fluid_splash");
  run(240); timed(90, "fluid + voxel water running"); screenshot(L"native_room_fluid");
  // 5. explosion: a TNT crate in front of the box stack
  RigidBody* tnt = put("TNT crate", 6.05, 6.2); run(30);
  lookAt(v3(4.4, 1.35, 7.7), v3(6.3, 0.4, 6.4)); run(3); screenshot(L"native_room_before_blast");
  if (tnt) detonate(tnt);
  run(4); screenshot(L"native_room_explosion");
  run(150); timed(60, "after the explosion"); screenshot(L"native_room_crater");
  snprintf(b, sizeof b, "total test %.1f s\n", now() - tl); log += b; snprintf(b, sizeof b, "voxel water totals ms: couple %.0f step %.0f mesh %.0f (%.0f builds)\n", vwT[0], vwT[1], vwT[2], vwT[3]); log += b; log += "--- messages\n" + sayLog;
  FILE* f = _wfopen((docsDir() + L"\\native_room.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
  (void)cmd;
}

// ======================================================================= flood test (--flood-shot): keep pouring both waters into the room, log frame spikes
static void runFloodShots(const wchar_t* cmd) {
  (void)cmd; loadMap(MAP_ROOM); captured = true; showHud = true; player.fly = true;
  std::string log; char b[256];
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  lookAt(v3(1.2, 2.2, 7.4), v3(4.2, 0.3, 3.6));
  for (int i = 0; i < 30; i++) { pump(); frame(); }
  auto phase = [&](const char* name, double seconds, int mode, double every) {
    std::vector<double> ft; double t0 = now(), last = t0, nextPour = t0; int pours = 0, spikes = 0; double vw0[4]; memcpy(vw0, vwT, sizeof vw0);
    uint32_t r = 12345;
    while (now() - t0 < seconds && running) {
      if (every > 0 && now() >= nextPour) { r = r * 1664525u + 1013904223u; double x = 1.0 + (r >> 8) % 6200 / 1000.0; r = r * 1664525u + 1013904223u; double z = 1.0 + (r >> 8) % 6200 / 1000.0;
        double tp = now(); pourWater(v3(x, 1.6, z), 0.5, mode); double pms = (now() - tp) * 1000; pours++; nextPour += every;
        if (pms > 4) { snprintf(b, sizeof b, "  pour itself %.1f ms\n", pms); log += b; } }
      double a = now(); pump(); frame(); double t = now(); ft.push_back((t - last) * 1000); last = t;
      if (ft.back() > 16.7 && spikes++ < 12) { snprintf(b, sizeof b, "  spike %.1f ms (frame body %.1f) vwater %.2f, fluid GPU %.2f, phys %.2f\n", ft.back(), (t - a) * 1000, vwaterMs, fluid ? fluid->gpuMs : 0, world->stats.stepMs); log += b; }
    }
    std::vector<double> s2 = ft; std::sort(s2.begin(), s2.end()); double sum = 0; for (double x : ft) sum += x; int o16 = 0; for (double x : ft) o16 += x > 16.7;
    snprintf(b, sizeof b, "%-26s %d pours, %zu frames, avg %.2f ms, p99 %.2f, max %.2f, >16.7ms %d | voxel cells %zu, fluid %d | couple %.0f step %.0f mesh %.0f ms / %.0f builds | GPU %.2f ms\n", name, pours, ft.size(), sum / ft.size(), s2[(size_t)(s2.size() * 0.99)], s2.back(), o16,
      vwaterInit ? vwater.cells() : 0, fluid ? fluid->n : 0, vwT[0] - vw0[0], vwT[1] - vw0[1], vwT[2] - vw0[2], vwT[3] - vw0[3], vwaterInit ? vwater.gpuMs : 0.0);
    log += b;
  };
  phase("voxel water flood", 15, 0, 0.2);
  screenshot(L"native_flood_voxel");
  phase("voxel water settling", 5, 0, 0);
  phase("real water flood", 10, 1, 0.5);
  screenshot(L"native_flood_real");
  phase("both settling", 5, 0, 0);
  FILE* f = _wfopen((docsDir() + L"\\native_flood.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
// world water test (--wwater-shot): pour GPU water and voxel water on the mesh terrain, screenshots + frame times
static void runWorldWaterShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[256];
  nextSeed = 1234; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = true; showHud = true; player.fly = true;
  V3 sp = findSpawn(); double g = wg::heightAt(wgp, sp.x, sp.z);
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  V3 tgt = v3(sp.x + 3.0, wg::heightAt(wgp, sp.x + 3.0, sp.z - 2.5), sp.z - 2.5);   // beside the spawn props, not on them
  lookAt(tgt + v3(3.5, 2.2, 3.5), tgt);
  for (int i = 0; i < 60; i++) { pump(); frame(); }
  auto phase = [&](const char* name, double seconds, int mode, double every, V3 at) {
    std::vector<double> ft; double t0 = now(), last = t0, nextPour = t0; int pours = 0;
    while (now() - t0 < seconds && running) {
      if (every > 0 && now() >= nextPour) { double tp = now(); pourWater(at, 0.4, mode); double pms = (now() - tp) * 1000; pours++; nextPour += every;
        if (pms > 4) { snprintf(b, sizeof b, "  pour itself %.1f ms\n", pms); log += b; } }
      pump(); frame(); double t = now(); ft.push_back((t - last) * 1000); last = t;
    }
    std::vector<double> s2 = ft; std::sort(s2.begin(), s2.end()); double sum = 0; for (double x : ft) sum += x; int o16 = 0; for (double x : ft) o16 += x > 16.7;
    snprintf(b, sizeof b, "%-22s %d pours, %zu frames, avg %.2f ms, p99 %.2f, max %.2f, >16.7ms %d | voxel cells %zu, fluid %d (GPU %.2f ms)\n", name, pours, ft.size(), sum / std::max<size_t>(1, ft.size()),
      s2.empty() ? 0 : s2[s2.size() * 99 / 100], s2.empty() ? 0 : s2.back(), o16, vwaterInit ? vwater.cells() : 0, fluid ? fluid->n : 0, fluid ? fluid->gpuMs : 0);
    log += b;
  };
  phase("GPU water pour", 6, 1, 0.4, tgt + v3(0, 1.2, 0));
  screenshot(L"native_wwater_gpu");
  phase("GPU water settle", 4, 1, 0, tgt);
  screenshot(L"native_wwater_gpu_settled");
  if (fluid) { snprintf(b, sizeof b, "fluid bbox %.2f %.2f %.2f .. %.2f %.2f %.2f, ground %.2f, box %.2f %.2f %.2f\n", fluid->bboxLo[0], fluid->bboxLo[1], fluid->bboxLo[2], fluid->bboxHi[0], fluid->bboxHi[1], fluid->bboxHi[2], g, wfield.curFx, wfield.curFy, wfield.curFz); log += b; }
  phase("GPU water settle more", 6, 1, 0, tgt);
  if (fluid) { snprintf(b, sizeof b, "fluid bbox after 10 s %.2f %.2f %.2f .. %.2f %.2f %.2f\n", fluid->bboxLo[0], fluid->bboxLo[1], fluid->bboxLo[2], fluid->bboxHi[0], fluid->bboxHi[1], fluid->bboxHi[2]); log += b; }
  phase("voxel water pour", 6, 0, 0.3, tgt + v3(-1.5, 1.0, -1.0));
  screenshot(L"native_wwater_both");
  FILE* f = _wfopen((docsDir() + L"\\native_wwater.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
// sea test (--sea-shot): props dropped into the simulated sea from the shore; screenshots, frame times, do they float
static void runSeaShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[400];
  nextSeed = 1234; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = false; showHud = true; player.fly = true;   // not captured: the real mouse must not turn the camera
  V3 sp = findSpawn();
  // nearest shore: walk out from the spawn until the sea floor is 1.5 m deep
  V3 shore = sp, deep = sp; bool found = false;
  for (double r = 5; r < 600 && !found; r += 2) for (int k = 0; k < 32 && !found; k++) { double a = k * 6.2831853 / 32;
    double x = sp.x + std::cos(a) * r, z = sp.z + std::sin(a) * r;
    if (wg::heightAt(wgp, x, z) < wgp.seaY - 1.5) { found = true; deep = v3(x, wgp.seaY, z); double x2 = sp.x + std::cos(a) * (r - 14), z2 = sp.z + std::sin(a) * (r - 14); shore = v3(x2, wg::heightAt(wgp, x2, z2), z2); } }
  snprintf(b, sizeof b, "sea level %.2f, shore %s at %.1f %.1f (ground %.2f), water at %.1f %.1f (floor %.2f)\n", wgp.seaY, found ? "found" : "NOT found", shore.x, shore.z, shore.y, deep.x, deep.z, wg::heightAt(wgp, deep.x, deep.z)); log += b;
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  V3 eye = v3(shore.x, std::max(shore.y, wgp.seaY) + 3.0, shore.z);
  lookAt(eye, deep);
  snprintf(b, sizeof b, "camera set: pos %.2f %.2f %.2f yaw %.3f pitch %.3f\n", player.pos.x, player.pos.y, player.pos.z, player.yaw, player.pitch); log += b;
  for (int i = 0; i < 90; i++) { pump(); frame(); if (i == 0 || i == 89) { snprintf(b, sizeof b, "  after frame %d: pos %.2f %.2f %.2f yaw %.3f pitch %.3f\n", i, player.pos.x, player.pos.y, player.pos.z, player.yaw, player.pitch); log += b; } }
  screenshot(L"native_sea_calm");
  auto run = [&](const char* name, double seconds) {
    std::vector<double> ft; double t0 = now(), last = t0;
    while (now() - t0 < seconds && running) { pump(); frame(); double t = now(); ft.push_back((t - last) * 1000); last = t; }
    std::vector<double> s2 = ft; std::sort(s2.begin(), s2.end()); double sum = 0; for (double x : ft) sum += x;
    snprintf(b, sizeof b, "%-14s %zu frames, avg %.2f ms, p99 %.2f, max %.2f | sea steps %d, GPU %.2f ms, bodies pushing %d, floating %d, %d blocks %d triangles\n", name, ft.size(), sum / std::max<size_t>(1, ft.size()),
      s2.empty() ? 0 : s2[s2.size() * 99 / 100], s2.empty() ? 0 : s2.back(), seaSys.stepsLast, seaSys.gpuMs, seaSys.bodiesLast, seaSys.floatingLast, seaSys.blocksDrawn, seaSys.trisDrawn); log += b;
  };
  run("calm", 3);
  // drop props over the water, 6-12 m out from the shore
  srand(7); std::vector<RigidBody*> dropped; V3 dir = deep - shore; dir.y = 0; dir = dir * (1 / len(dir)); V3 side = v3(-dir.z, 0, dir.x);
  for (int i = 0; i < 8 && props::cat().ok; i++) {
    RigidBody* p = spawnCatalogue(rand() % (int)props::cat().e.size(), true); if (!p) break;
    V3 at = v3(shore.x, wgp.seaY + 2.5 + (i % 3), shore.z) + dir * (7.0 + (i / 2) * 1.6) + side * ((i % 2) * 3.0 - 1.5);
    placeCenter(p, at, qy(i * 0.7)); p->v = v3(0, -2, 0); world->wake(p); dropped.push_back(p);
  }
  kinDirty = true;
  { double t0 = now(); while (now() - t0 < 0.55 && running) { pump(); frame(); } } screenshot(L"native_sea_splash");
  run("drop", 3);
  screenshot(L"native_sea_float");
  run("float", 5);
  for (auto* p : dropped) { double top, d; bool w = seaSys.surfaceAt(p->pos.x, p->pos.z, top, d);
    snprintf(b, sizeof b, "  %-22s mass %6.1f kg  y %.2f  surface %s %.2f  depth %.2f  speed %.2f\n", p->s->name.c_str(), p->s->mass, p->pos.y, w ? "yes" : "no", w ? top : 0.0, w ? d : 0.0, len(p->v)); log += b; }
  screenshot(L"native_sea_settled");
  // particle water poured over the sea must join it: the particles go, the sea level under the pour rises by their volume
  { V3 c = v3(shore.x, wgp.seaY + 1.2, shore.z) + dir * 9.0; pourWater(c, 0.4, 1); int n0 = fluid ? fluid->n : 0; double up = 0, gone = -1, t0 = now();
    auto level = [&] { double s = 0; int k = 0; for (double dx = -1; dx <= 1; dx += 0.25) for (double dz = -1; dz <= 1; dz += 0.25) { double top, d; if (seaSys.surfaceAt(c.x + dx, c.z + dz, top, d)) { s += top; k++; } } return k ? s / k - wgp.seaY : 0.0; };
    bool shot = false;
    while (now() - t0 < 4 && running) { pump(); frame(); up = std::max(up, level()); if (!shot && now() - t0 > 0.75) { shot = true; screenshot(L"native_sea_pour"); } if (gone < 0 && fluid && fluid->n == 0) gone = now() - t0; }
    snprintf(b, sizeof b, "poured %d particles (%.0f L): %d left, all joined after %.2f s, sea under the pour rose %.3f m at most\n", n0, n0 * 0.008, fluid ? fluid->n : 0, gone, up); log += b; }
  // GPU props dropped into the sea must come to rest at the surface
  { V3 c = v3(shore.x, 0, shore.z) + dir * 10.0; int k = gpu ? gpu->spawn(300, v3(c.x - 1.5, wgp.seaY + 0.8, c.z - 1.5), v3(c.x + 1.5, wgp.seaY + 2.0, c.z + 1.5)) : 0; kinDirty = true;
    run("gpu props", 8); screenshot(L"native_sea_gpuprops");
    int at = 0, under = 0, above = 0; double lo = 1e9, hi = -1e9;
    if (gpu) for (int i = 0; i < gpu->latestN; i++) { double x = gpu->latest[i * 4], y = gpu->latest[i * 4 + 1], z = gpu->latest[i * 4 + 2], top, d; if (!seaSys.surfaceAt(x, z, top, d)) continue;
      double e = y - top; lo = std::min(lo, e); hi = std::max(hi, e); if (e < -0.15) under++; else if (e > 0.6) above++; else at++; }
    for (auto& T : propTypes) { snprintf(b, sizeof b, "  type density %.0f kg/m3\n", T.body->mass / T.body->volume); log += b; }
    snprintf(b, sizeof b, "gpu props: %d dropped, %d at the surface, %d below, %d above, height off surface %.2f .. %.2f, pass %.2f ms\n", k, at, under, above, lo, hi, gpu ? gpu->passMs : 0); log += b; if (gpu) gpu->clear(); }
  lookAt(eye + v3(0, 40, 0) - dir * 30, deep + dir * 20); { double t0 = now(); while (now() - t0 < 1.0 && running) { pump(); frame(); } }
  screenshot(L"native_sea_wide"); run("wide", 3);
  seaSys.on = false; lookAt(eye, deep); { double t0 = now(); while (now() - t0 < 1.0 && running) { pump(); frame(); } }
  screenshot(L"native_sea_static"); run("static plane", 3);
  FILE* f = _wfopen((docsDir() + L"\\native_sea.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
// shoreline foam test (--foam-shot): the waterline from close by, at three moments, plus a wider view and the frame cost
static void runFoamShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[300]; nextSeed = 1234; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = false; showHud = false; player.fly = true;
  V3 sp = findSpawn(), line = sp, dir = v3(1, 0, 0); bool found = false; const double Y = wgp.seaY;
  for (double r = 5; r < 600 && !found; r += 2) for (int k = 0; k < 32 && !found; k++) { double a = k * 6.2831853 / 32; V3 d = v3(std::cos(a), 0, std::sin(a));
    if (wg::heightAt(wgp, sp.x + d.x * r, sp.z + d.z * r) < Y - 1.0) { found = true; dir = d; while (r > 0 && wg::heightAt(wgp, sp.x + d.x * r, sp.z + d.z * r) < Y) r -= 0.1; line = v3(sp.x + d.x * r, Y, sp.z + d.z * r); } }
  V3 side = v3(-dir.z, 0, dir.x);
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  auto sec = [&](double q) { double t0 = now(), worst = 0, l = t0; int k = 0; while (now() - t0 < q && running) { pump(); frame(); double t = now(); if (k) worst = std::max(worst, t - l); l = t; k++; } snprintf(b, sizeof b, "%.2f ms/frame, worst %.2f, sea sim GPU %.2f ms\n", (now() - t0) * 1000 / std::max(1, k), worst * 1000, seaSys.gpuMs); };
  V3 c = line + dir * 0.6; lookAt(line - dir * 0.7 - side * 0.9 + v3(0, 1.1, 0), c);
  sec(12); log += std::string("close:  ") + b; screenshot(L"native_foam_a"); sec(1.5); screenshot(L"native_foam_b"); sec(1.5); screenshot(L"native_foam_c");
  lookAt(line - dir * 0.25 - side * 0.5 + v3(0, 0.6, 0), line + dir * 0.25 + v3(0, 0, 0)); sec(2); screenshot(L"native_foam_crouch");
  { V3 e = line - dir * 2.5; e.y = std::max(Y, wg::heightAt(wgp, e.x, e.z)) + 1.7; lookAt(e, line + dir * 2.5 + side * 2.5); } sec(3); log += std::string("stand:  ") + b; screenshot(L"native_foam_stand");
  lookAt(line - dir * 12 + v3(0, 9, 0), line + dir * 14 + side * 10); sec(3); log += std::string("high:   ") + b; screenshot(L"native_foam_high");
  seaSys.on = false; sec(3); log += std::string("plane:  ") + b;
  FILE* f = _wfopen((docsDir() + L"\\native_foam.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
// voxel water test (--vwater-shot): is water conserved to the last unit, does it come to rest, do props float, how fast is it
static void runVoxelWaterShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[512]; loadMap(MAP_ROOM); captured = false; showHud = true; player.fly = true;
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  auto sec = [&](double q) { double t0 = now(); int k = 0; while (now() - t0 < q && running) { pump(); frame(); k++; } return (now() - t0) * 1000 / std::max(1, k); };
  auto state = [&](const char* name, double ms) { size_t wet = 0; long long t = vwater.N ? vwater.countNow(&wet) : 0; snprintf(b, sizeof b, "%-30s %.2f ms/frame, GPU %.2f ms, physics %.2f ms/step, %d awake | %lld units in %zu cells (%.2f L), read-back says %lld\n", name, ms, vwater.gpuMs, world->stats.stepMs, world->stats.awake, t, wet, t / 255.0 * PS * PS * PS * 1000, vwater.total); log += b; return t; };
  if (!vwater.ok) { log += "FAILED: " + vwater.error + "\n"; }
  sec(1); lookAt(v3(4.6, 1.5, 3.6), v3(6.6, 0.2, 1.25));
  std::vector<RigidBody*> P; for (auto* n : { "rubber duck", "beach ball", "cardboard box 30", "bucket", "TNT crate" }) { RigidBody* p = addProp(n); if (!p) continue; placeBottom(p, 5.4 + 0.5 * P.size(), 0.17, 1.2, qy(0.3)); p->armT = 1e9; world->wake(p); P.push_back(p); }
  sec(1);
  pourWater(v3(6.6, 0.5, 1.4), 0.6, 0); pourWater(v3(6.0, 0.5, 2.2), 0.6, 0); pourWater(v3(4.0, 1.2, 4.2), 0.6, 0);
  long long start = state("poured", 0);
  sec(0.25); screenshot(L"native_vwater_fall"); state("0.25 s", 0);
  double ms = sec(3); state("3 s", ms); screenshot(L"native_vwater_3s"); ms = sec(12); long long e = state("15 s", ms); screenshot(L"native_vwater_rest");
  snprintf(b, sizeof b, "conservation: %lld of %lld units left (%+lld)\n", e, start, e - start); log += b;
  for (int i = 0; i < 12; i++) pourWater(v3(1.5 + (i % 4) * 1.6, 1.0, 1.5 + (i / 4) * 2.2), 0.8, 0);
  sec(0.3); screenshot(L"native_vwater_flood_fall"); ms = sec(20); long long s0 = state("flood, 20 s", ms); ms = sec(5); long long s1 = state("flood, 25 s", ms); screenshot(L"native_vwater_flood");
  snprintf(b, sizeof b, "conservation over the last 5 s with floating props: %+lld units\n", s1 - s0); log += b;
  { double lo = 1e9, hi = -1e9, mean = 0; int k = 0; for (int z = 60; z < vwater.NZ - 60; z += 8) for (int x = 60; x < vwater.NX - 60; x += 8) { uint32_t q = vwater.top[x + (size_t)vwater.NX * z] & 0xFFFF; if (q == 0xFFFF || ((vwater.top[x + (size_t)vwater.NX * z] >> 16) & 255) > 12) continue; double h = q / 256.0 * PS; lo = std::min(lo, h); hi = std::max(hi, h); mean += h; k++; }
    snprintf(b, sizeof b, "surface over the floor: %.3f .. %.3f m, mean %.3f (%d columns)\n", lo, hi, k ? mean / k : 0.0, k); log += b; }
  for (auto* p : P) { snprintf(b, sizeof b, "  %-18s mass %5.1f kg, density %5.0f, bottom %.2f centre %.2f speed %.3f, water %.2f\n", p->s->name.c_str(), p->s->mass, p->s->mass / p->s->volume, p->aabb[1], p->pos.y, len(p->v), [&] { uint32_t q = vwater.top[std::clamp((int)(p->pos.x / PS), 0, vwater.NX - 1) + (size_t)vwater.NX * std::clamp((int)(p->pos.z / PS), 0, vwater.NZ - 1)] & 0xFFFF; return q == 0xFFFF ? 0.0 : q / 256.0 * PS; }()); log += b; }
  ms = sec(45); state("flood, 70 s", ms); screenshot(L"native_vwater_settled");
  { double lo = 1e9, hi = -1e9; for (int z = 60; z < vwater.NZ - 60; z += 8) for (int x = 60; x < vwater.NX - 60; x += 8) { uint32_t q = vwater.top[x + (size_t)vwater.NX * z]; if ((q & 0xFFFF) == 0xFFFF || ((q >> 16) & 255) > 12) continue; double h = (q & 0xFFFF) / 256.0 * PS; lo = std::min(lo, h); hi = std::max(hi, h); } snprintf(b, sizeof b, "surface after 70 s: %.3f .. %.3f m\n", lo, hi); log += b; }
  vwater.traceLog.clear(); vwater.trace = true; frame(); for (int q = 0; q < 20 && vwater.traceLog.empty(); q++) frame(); vwater.trace = false; log += vwater.traceLog.substr(0, 8000);
  clearWater(); ms = sec(1); state("cleared", ms);
  FILE* f = _wfopen((docsDir() + L"\\native_vwater.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
// terrain occlusion: the same still views with and without it must give the same depth buffer (--occl-shot)
static void runOcclShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[400];
  nextSeed = 1234; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = false; showHud = false; player.fly = true; grassSys.on = false;
  V3 sp = findSpawn(); std::vector<float> A, B; long long bad = 0; double sumOn = 0, sumOff = 0, gOn = 0, gOff = 0; int views = 0;
  auto settle = [&](double s) { double t0 = now(); while (now() - t0 < s && running) { pump(); frame(); } };
  auto grab = [&](std::vector<float>& D) { D.resize((size_t)R.w * R.h); glBindTexture(GL_TEXTURE_2D, R.tDepth); glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, D.data()); };
  auto timed = [&](double& g) { double t0 = now(); int k = 0; g = 0; while (k < 120 && running) { pump(); frame(); k++; g += gpuprof::P().ms[2]; } g /= k; return (now() - t0) * 1000 / k; };
  for (int i = 0; i < 12 && running; i++) {
    double a = i * 2.4, r = 40 + i * 70, x = sp.x + std::cos(a) * r, z = sp.z + std::sin(a) * r, y = std::max(wg::heightAt(wgp, x, z), wgp.seaY) + (i % 3 == 0 ? 1.7 : i % 3 == 1 ? 6 : 25);
    player.pos = v3(x, y - player.eyeH, z); player.yaw = a * 1.7; player.pitch = -0.05;
    terr.occlude = false; seaSys.on = false; settle(3.0); while (terr.pendingTiles > 0 && running) settle(0.2); settle(0.3); grab(A); int full = terr.drawnTiles; double g0, g1; double t0 = timed(g0);
    terr.occlude = true; settle(0.5); grab(B); double t1 = timed(g1); long long d = 0, solidPx = 0; double worst = 0;
    for (size_t k = 0; k < A.size(); k++) { solidPx += A[k] < 1.f; double e = std::fabs(A[k] - B[k]); if (e > 1e-6) { d++; worst = std::max(worst, e); } }
    snprintf(b, sizeof b, "view %2d: %3d tiles, %3d with occlusion (%d branches behind hills), %lld of %lld ground pixels differ (worst %.2g), terrain GPU %.2f to %.2f ms, frame %.2f to %.2f ms\n", i, full, terr.drawnTiles, terr.hiddenTiles, d, solidPx, worst, g0, g1, t0, t1); log += b;
    bad += d; sumOff += full; sumOn += terr.drawnTiles; gOff += g0; gOn += g1; views++;
  }
  snprintf(b, sizeof b, "%s: %lld differing pixels over %d views; tiles %.0f to %.0f, terrain GPU %.2f to %.2f ms on average\n", bad ? "DIFFERENT" : "IDENTICAL", bad, views, sumOff / views, sumOn / views, gOff / views, gOn / views); log += b;
  FILE* f = _wfopen((docsDir() + L"\\native_occl.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}
static void runTerraShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[256];
  auto run = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); } };
  auto lookAt = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  auto avg = [&](int n) { double t = now(); run(n); return (now() - t) * 1000 / n; };
  loadMap(MAP_ROOM); captured = true; showHud = true; player.fly = true; terraform = true; tfRadius = 0.2;
  lookAt(v3(4.2, 1.2, 6.0), v3(4.2, 0.1, 5.0)); run(10); screenshot(L"native_terra_0_before");
  tfMode = 0; for (int i = 0; i < 6; i++) { terraformApply(false); run(2); }          // dig a hole
  pourWater(v3(4.2, 0.4, 4.6), 0.3, 0); run(240);
  snprintf(b, sizeof b, "dig + voxel water: %.2f ms/frame\n", avg(60)); log += b; screenshot(L"native_terra_1_dug");
  lookAt(v3(3.0, 1.0, 6.2), v3(2.4, 0.1, 5.0)); run(5); tfRadius = 0.3; brushMat = 17;
  for (int i = 0; i < 6; i++) { terraformApply(true); run(2); }                        // raise a mound
  run(10); screenshot(L"native_terra_2_raised");
  tfMode = 1; for (int i = 0; i < 6; i++) { terraformApply(false); run(2); } run(10); screenshot(L"native_terra_3_smoothed");
  tfMode = 2; for (int i = 0; i < 3; i++) { terraformApply(false); run(2); } run(10); screenshot(L"native_terra_4_flat");
  snprintf(b, sizeof b, "room after terraform: %.2f ms/frame, %zu bodies\n", avg(60), world->bodies.size()); log += b;
  // streamed world: dig, leave, come back, edit must persist
  nextSeed = 777; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = true; terraform = true; tfMode = 0; tfRadius = 0.6; tfStrength = 1;
  V3 sp = findSpawn(); player.fly = true; player.pos = v3(sp.x, sp.y + 1.2, sp.z); player.pitch = -1.0; player.yaw = 0.3; run(60); screenshot(L"native_terra_5_world_before");
  for (int i = 0; i < 8; i++) { terraformApply(false); run(3); } run(30); screenshot(L"native_terra_6_world_dug");
  double L0 = groundedit::edits().litres(); snprintf(b, sizeof b, "world: %.0f litres dug, %.2f ms/frame\n", -L0, avg(60)); log += b; saveEdits(); testKeeps = true;
  loadMap(MAP_WORLD); captured = true; player.fly = true; player.pos = v3(sp.x, sp.y + 1.2, sp.z); player.pitch = -1.0; player.yaw = 0.3; run(90); screenshot(L"native_terra_7_world_reloaded");
  testKeeps = false; snprintf(b, sizeof b, "after reload: %.0f litres dug, %s\n", -groundedit::edits().litres(), std::fabs(groundedit::edits().litres() - L0) < 0.01 ? "same, ok" : "NOT THE SAME"); log += b;
  // a trench from the dry beach into the sea: the water has to come in
  nextSeed = 1234; loadMap(MAP_WORLD); captured = true; player.fly = true; showHud = false; terraform = false; V3 s2 = findSpawn(), line = s2, dir = v3(1, 0, 0); bool found = false; const double Y = wgp.seaY;
  for (double q = 5; q < 600 && !found; q += 2) for (int k = 0; k < 32 && !found; k++) { double a = k * 6.2831853 / 32; V3 d = v3(std::cos(a), 0, std::sin(a));
    if (wg::heightAt(wgp, s2.x + d.x * q, s2.z + d.z * q) < Y - 1.0) { found = true; dir = d; while (q > 0 && wg::heightAt(wgp, s2.x + d.x * q, s2.z + d.z * q) < Y) q -= 0.1; line = v3(s2.x + d.x * q, Y, s2.z + d.z * q); } }
  V3 side = v3(-dir.z, 0, dir.x), hole = line - dir * 3.0; hole.y = wg::heightAt(wgp, hole.x, hole.z); lookAt(line - dir * 6.5 - side * 3.0 + v3(0, 2.6, 0), line - dir * 1.5); run(900); screenshot(L"native_terra_8_shore");
  double g0 = hole.y, worst = 0; int dabs = 0;
  for (int i = 0; i < 10; i++) for (double q = 3.2; q > -1.0; q -= 0.4) { V3 c = line - dir * q; c.y = wg::heightAt(wgp, c.x, c.z); double t0 = now(); worldDab(groundedit::DIG, c, 0.55, 0.5, 0); worst = std::max(worst, (now() - t0) * 1000); dabs++; run(2); }
  run(120); double g1 = wg::heightAt(wgp, hole.x, hole.z); RayHit hh; double gv = grid->raycast(hole.x / VS, (g0 + 1) / VS, hole.z / VS, 0, -1, 0, 5 / VS, hh) ? g0 + 1 - hh.t * VS : -99;
  snprintf(b, sizeof b, "shore: ground at the hole %.2f, dug to %.2f, hidden voxels say %.2f %s, sea level %.2f | %d dabs, worst %.2f ms | %.2f ms/frame\n", g0, g1, gv, std::fabs(gv - g1) < 0.07 ? "ok" : "WRONG", Y, dabs, worst, avg(60)); log += b;
  screenshot(L"native_terra_9_trench"); run(600); screenshot(L"native_terra_10_flooded"); lookAt(hole - dir * 1.2 + v3(0, 1.3, 0), hole + dir * 1.0); run(30); screenshot(L"native_terra_11_close");
  { V3 c = line - dir * 5.0 + side * 2.0; c.y = wg::heightAt(wgp, c.x, c.z); for (int i = 0; i < 12; i++) { worldDab(groundedit::RAISE, c, 0.8, 1, 0); run(2); } double steep = 0; for (int k = 0; k < 24; k++) for (double q = 0.25; q < 3; q += 0.25) { double a = k * 0.2618, x = c.x + std::cos(a) * q, z = c.z + std::sin(a) * q; steep = std::max(steep, std::fabs(wg::heightAt(wgp, x, z) - wg::heightAt(wgp, x + std::cos(a) * 0.25, z + std::sin(a) * 0.25)) / 0.25); }
    snprintf(b, sizeof b, "pile: %.2f m high, steepest side %.0f degrees %s\n", wg::heightAt(wgp, c.x, c.z) - c.y, std::atan(steep) * 57.3, steep < 1.0 ? "ok" : "TOO STEEP"); log += b; lookAt(c - dir * 2.5 - side * 2 + v3(0, 1.8, 0), c); run(30); screenshot(L"native_terra_12_pile"); }
  FILE* f = _wfopen((docsDir() + L"\\native_terra.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}

static void runWorldPlayShots(const wchar_t* cmd) {
  (void)cmd; std::string log; char b[256];
  auto run = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); } };
  auto avg = [&](int n) { double t = now(); run(n); return (now() - t) * 1000 / n; };
  nextSeed = 777; worldVS = 0.04; viewDist = 56; treeChoice = 1; loadMap(MAP_WORLD); captured = true; showHud = true; player.fly = true;
  groundedit::edits().clear();
  V3 sp = findSpawn(); double gy = sp.y;
  auto look = [&](V3 eye, V3 tgt) { player.pos = eye - v3(0, player.eyeH, 0); V3 d = tgt - eye; player.yaw = std::atan2(-d.x, -d.z); player.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  V3 P = v3(sp.x + 2.0, gy, sp.z + 2.0);
  // dig a pond with the terraform tool, from above
  terraform = true; tfMode = 0; tfRadius = 0.7; tfStrength = 1;
  look(v3(P.x, gy + 2.0, P.z + 0.01), P); run(30);
  for (int i = 0; i < 10; i++) { terraformApply(false); run(2); }
  terraform = false;
  // props from the catalogue round the pond, then water
  auto C = props::cat(); int k = 0;
  for (size_t i = 0; i < C.e.size() && k < 12; i++) { if (C.e[i].cat == "furniture") continue; RigidBody* p = add(propShape((int)i)); placeBottom(p, P.x - 1.2 + (k % 4) * 0.8, gy + 0.6 + (k / 4) * 0.5, P.z - 1.6, qy(k * 0.7)); p->armT = 1e9; world->wake(p); k++; }
  pourWater(v3(P.x, gy + 0.3, P.z), 1.0, 0);
  RigidBody* duck = addProp("beach ball"); if (duck) { placeBottom(duck, P.x, gy + 1.4, P.z, qy(0)); world->wake(duck); }
  run(600); snprintf(b, sizeof b, "world: props + voxel water pond: %.2f ms/frame, %zu bodies, %.0f L, %zu cells\n", avg(60), world->bodies.size(), vwater.litres(), vwater.cells()); log += b;
  look(v3(P.x + 2.6, gy + 1.7, P.z + 2.6), v3(P.x, gy, P.z - 0.5)); run(5); screenshot(L"native_worldplay_1_pond");
  // TNT next to the props
  RigidBody* tnt = addProp("TNT crate"); if (tnt) { placeBottom(tnt, P.x - 0.4, gy + 0.3, P.z - 1.0, qy(0)); world->wake(tnt); } run(60);
  if (tnt) detonate(tnt); run(4); screenshot(L"native_worldplay_2_blast");
  run(180); snprintf(b, sizeof b, "after blast: %.2f ms/frame\n", avg(60)); log += b; screenshot(L"native_worldplay_3_after");
  editor = true; run(10); screenshot(L"native_worldplay_4_editor"); editor = false;
  log += "--- messages\n" + sayLog;
  FILE* f = _wfopen((docsDir() + L"\\native_worldplay.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}

static void runEditorGrabShot() {
  auto run = [&](int frames) { for (int i = 0; i < frames && running; i++) { pump(); frame(); } };
  loadMap(MAP_ROOM); editor = true; run(30);
  // Put the camera on a clear sightline to the test ball, then use the real editor pointer path.
  RigidBody* t = nullptr; for (auto& up : world->bodies) if (up->s->name == "beach ball") { t = up.get(); break; }
  std::string log;
  if (t) {
    for(V3 offset : {v3(0.5,0.95,1.4),v3(0.0,1.3,-1.1),v3(1.2,1.2,0.0)}) {
      V3 E0=t->pos+offset, toward=t->pos-E0; Pick q=pick(E0,toward*(1/len(toward)),5); if(q.body!=t)continue;
      player.pos=E0-v3(0,player.eyeH,0); player.yaw=atan2(-toward.x,-toward.z)+0.08; player.pitch=atan2(toward.y,hypot(toward.x,toward.z)); break;
    }
    run(5);
    V3 E = player.eye(); Basis B = camBasis(player.yaw, player.pitch); V3 c = t->pos - E;
    UI::Workbench pane{winW,winH}; int vpW=pane.viewW(), vpH=pane.viewH();
    double th = std::tan(fovDeg * 3.14159265 / 360), asp = vpW / (double)vpH, z = dot(c, B.f);
    int mx = pane.rail + (int)((dot(c, B.r) / z / (th * asp) + 1) * 0.5 * vpW), my = pane.top + (int)((1 - dot(c, B.u) / z / th) * 0.5 * vpH);
    V3 p0 = t->pos; screenshot(L"native_editgrab_0");
    ui.mx = mx; ui.my = my; ui.mDown = true; ui.mPressed = true; run(2);
    bool heldBall = edGrab && world->held.body==t;
    for (int i = 0; i < 30; i++) { ui.mx = mx + i * 5; ui.my = my - i * 2; run(1); }
    run(20); screenshot(L"native_editgrab_1_held");
    ui.mDown = false; run(60);
    const double move=len(t->pos-p0); bool released=world->held.body==nullptr;
    char b[200]; snprintf(b, sizeof b, "Room editor selects and drags the ball: %s (moved %.2f m; released=%d)\n", heldBall && released && move>0.10 ? "ok" : "FAILED",move,released); log += b;
  } else log += "Room editor test ball missing FAILED\n";
  FILE* f = _wfopen((docsDir() + L"\\native_editgrab.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}

// --beach-shot: the beach out of the menu, back to the menu, into it again, and then the world, all in one run
static void runBeachShots() {
  std::string log; char b[200]; auto put = [&](const char* n, double ms) { snprintf(b, sizeof b, "%-22s %.2f ms/frame (%.0f fps)\n", n, ms, 1000 / ms); log += b; };
  auto frames = [&](int n) { for (int i = 0; i < n && running; i++) { pump(); frame(); } };
  auto clickScene = [&](int card) { if (card != 2) { openBeach(testRun, card); frames(1); return; } LaunchLayout m(winW,winH); ui.mx=m.cardX()+m.pw/2; ui.my=m.cardY()+m.ph/2; ui.mDown=true; ui.mPressed=true; frames(1); ui.mDown=false; ui.mReleased=true; frames(1); };
  frames(3); screenshot(L"native_ui_launcher"); double t0 = now(); const bool moss = wcsstr(GetCommandLineW(), L"moss");
  if (wcsstr(GetCommandLineW(), L" trace")) {
    clickScene(moss ? 1 : 0);
    log = beachOn ? beachmap::testTrace(pump) : "Trace test could not open map: " + msg;
    if (beachOn && wcsstr(GetCommandLineW(), L" regress")) {
      if (!moss) log += beachmap::testPlay(pump);
      log += beachmap::testGround(pump);
    }
    if (beachOn) closeBeach();
    FILE* f = _wfopen((docsDir() + (moss ? L"\\moss_trace.txt" : L"\\beach_trace.txt")).c_str(), L"wb");
    if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return;
  }
  if (const wchar_t* w = wcsstr(GetCommandLineW(), L" trailer")) { const std::wstring only = std::wstring(w + 8) + L" "; const wchar_t* list = only.find_first_of(L"0123456789") == std::wstring::npos ? L"" : only.c_str(); for (int m = 0; m < 3; m++) { clickScene(m); if (beachOn) { log += beachmap::filmTrailer(pump, m, list); closeBeach(); frames(3); } else log += "map did not open FAILED: " + msg; } FILE* f = _wfopen((docsDir() + L"\\trailer.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" loop")) { for (int m = 0; m < 3; m++) { const wchar_t* only[3] = { L" sea", L" moss", L" planet" }; bool some = false; for (auto* o : only) some = some || wcsstr(GetCommandLineW(), o); if (some ? !wcsstr(GetCommandLineW(), only[m]) : m != 2) continue; clickScene(m); if (beachOn) { log += beachmap::testLoop(pump, 12); closeBeach(); frames(3); } else log += "map did not open FAILED: " + msg; } FILE* f = _wfopen((docsDir() + L"\\loop.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" picture")) { clickScene(2); log = beachOn ? beachmap::testPicture(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\picture.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" screens")) {   // a picture of every screen
    auto look = [&](const wchar_t* n) { frames(2); screenshot(n); }; frames(3); look(L"screen_main"); { LaunchLayout m(winW,winH); ui.mx = m.cardX() + 40; ui.my = m.cardY() + m.ph + 130; } look(L"screen_main_over_button"); ui.mx = ui.my = 0;
    clickScene(2); log = beachOn ? beachmap::testWeather(pump, L" art") : "The planet FAILED: " + msg; if (beachOn) closeBeach(); hushWorld(); loadMap(MAP_ROOM); inMenu = false; frames(30); look(L"screen_room"); editor = true; for (int p = 0; p < 4; p++) { const UI::Workbench pane{winW,winH}; ui.mx = 40; ui.my = pane.top + 12 + p * 38 + 8; ui.mDown = ui.mPressed = true; frames(1); ui.mDown = false; ui.mReleased = true; frames(1); look((L"screen_room_editor" + std::to_wstring(p)).c_str()); } editor = false; inMenu = true; ui.mx = ui.my = 0; look(L"screen_main_resume");
    FILE* f = _wfopen((docsDir() + L"\\screens.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" weather")) { clickScene(2); log = beachOn ? beachmap::testWeather(pump, wcsstr(GetCommandLineW(), L" weather") + 8) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\weather.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (const wchar_t* w = wcsstr(GetCommandLineW(), L" powers")) { clickScene(2); log = beachOn ? beachmap::testPowers(pump, w + 7) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\powers.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" rocks")) { clickScene(2); log = beachOn ? beachmap::testRocks(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\rocks.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" falls")) { clickScene(2); log = beachOn ? beachmap::testFalls(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\falls.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" look")) { clickScene(2); log = beachOn ? beachmap::testLook(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\look.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" peaks")) { clickScene(2); log = beachOn ? beachmap::testPeaks(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\peaks.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" force")) { clickScene(2); log = beachOn ? beachmap::testForce(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\force.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" terrain")) { clickScene(2); log = beachOn ? beachmap::testTerrain(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\terrain.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" speed")) { clickScene(2); log = beachOn ? beachmap::testSpeed(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\speed.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" menu")) { clickScene(2); log = beachOn ? beachmap::testMenu(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\menu.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" scenery")) { clickScene(2); log = beachOn ? beachmap::testScenery(pump) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); FILE* f = _wfopen((docsDir() + L"\\scenery.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" planet")) { clickScene(2); log = beachOn ? beachmap::testPlanet(pump, !wcsstr(GetCommandLineW(), L" tools")) : "The planet FAILED: " + msg; if (beachOn) closeBeach(); frames(3); screenshot(L"planet_menu"); FILE* f = _wfopen((docsDir() + L"\\planet.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (wcsstr(GetCommandLineW(), L" surf")) { clickScene(0); if (beachOn) { log = beachmap::testSurf(pump); closeBeach(); } FILE* f = _wfopen((docsDir() + L"\\surf.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  if (moss) { clickScene(1); if (!beachOn) log = "Mossbrook FAILED: " + msg; else { log = "Mossbrook\n"; log += beachmap::testLand(pump); if (wcsstr(GetCommandLineW(), L"ground")) log += beachmap::testGround(pump); put("Mossbrook", beachmap::test(10, L"beach_moss_0", pump)); closeBeach(); } FILE* f = _wfopen((docsDir() + L"\\mossbrook.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); } return; }
  clickScene(0);
  if (!beachOn) { log = "Launcher opens the beach FAILED: " + msg; } else {
    log += ui.cardTex ? "Launcher artwork loaded ok\n" : "Launcher artwork loaded FAILED\n";
    log += "Launcher opens the beach ok\n";
    beachmap::test(0.02, nullptr, pump); snprintf(b, sizeof b, "first picture after %.0f ms\n", (now() - t0) * 1000); log += b;
    put("beach, waves", beachmap::test(20, L"beach_map_1", pump)); if (!wcsstr(GetCommandLineW(), L"ground")) log += beachmap::testPlay(pump); log += beachmap::testGround(pump); closeBeach(); frames(5); screenshot(L"beach_map_2_menu");
    t0 = now(); clickScene(0); if (!beachOn) log += "Launcher resumes the beach FAILED\n";
    else { snprintf(b, sizeof b, "back in after %.0f ms\n", (now() - t0) * 1000); log += b; put("beach, again", beachmap::test(5, L"beach_map_3", pump)); closeBeach(); }
  }
  FILE* f = _wfopen((docsDir() + L"\\beach_map.txt").c_str(), L"wb"); if (f) { fwrite(log.data(), 1, log.size(), f); fclose(f); }
}

// something is broken at the start: say so; a test run writes it to docs\\error.txt instead of waiting for a click
static void complain(const char* text, const char* title, UINT icon) {
  if (!testRun) { MessageBoxA(nullptr, text, title, icon); return; }
  FILE* f = _wfopen((docsDir() + L"\\error.txt").c_str(), L"ab"); if (f) { fprintf(f, "%s\n%s\n", title, text); fclose(f); }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
  bool bench = cmd && wcsstr(cmd, L"--bench"); testRun = cmd && wcsstr(cmd, L"-shot");
  bool shots = cmd && wcsstr(cmd, L"--shot");

  if (!createWindow(inst)) { complain( "OpenGL 4.5 core context not available.", "AtomicsVoxelEngine", MB_ICONERROR); return 1; }
  if (!R.init()) { complain( R.err.c_str(), "Shader error", MB_ICONERROR); return 1; }
  { std::string ce; if (!cloudSys.init(ce)) { complain( ce.c_str(), "Cloud shader error", MB_ICONERROR); return 1; } }
  { std::string se; if (!seaSys.init(se)) complain( se.c_str(), "Sea shader error (static sea used)", MB_ICONERROR);
    seaSys.ground = [](double x, double z) { return terr.height(x, z); }; terr.water = sea::SEA_GRID; }
  { std::string te; if (!terr.init(te)) { complain( te.c_str(), "Terrain shader error", MB_ICONERROR); return 1; } }
  { std::string ge; if (!grassSys.init(ge)) { complain( ge.c_str(), "Grass shader error", MB_ICONERROR); return 1; } }
  if (!ui.init(hdc)) { complain("The native UI shader could not initialize.", "AtomicsVoxelEngine", MB_ICONERROR); return 1; }
  ui.loadCardStrip(exeDir() + L"\\..\\..\\assets\\ui\\planet_card.rgb");
  setVoxelSize(0.01);
  loadPropsCatalogue();
  buildPropTypes();                 // GPU prop shapes are 1 cm (room / island maps)
  nextSeed = (uint32_t)GetTickCount() * 2654435761u;
  bool worldShot = cmd && wcsstr(cmd, L"--world-shot");
  if (wglSwapIntervalEXT_) wglSwapIntervalEXT_(0);
  lastT = now(); prevEye = player.eye();
  if (worldShot) { runWorldShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--beach-shot")) { runBeachShots(); return 0; }
  if (cmd && wcsstr(cmd, L"--room-shot")) { runRoomShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--terra-shot")) { runTerraShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--flood-shot")) { runFloodShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--wwater-shot")) { runWorldWaterShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--foam-shot")) { runFoamShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--vwater-shot")) { runVoxelWaterShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--occl-shot")) { runOcclShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--sea-shot")) { runSeaShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--world-play-shot")) { runWorldPlayShots(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--editgrab-shot")) { runEditorGrabShot(); return 0; }
  if (cmd && wcsstr(cmd, L"--model-shot")) { runModelShot(cmd); return 0; }
  if (cmd && wcsstr(cmd, L"--menu-shot")) { for (int i = 0; i < 5; i++) { pump(); frame(); } screenshot(L"native_menu"); return 0; }
  while (running) { pump(); if (!running) break; if (!beachOn) frame(); else if (!beachmap::frame()) closeBeach(); }
  if (beachOn) closeBeach();
  return 0;
}
