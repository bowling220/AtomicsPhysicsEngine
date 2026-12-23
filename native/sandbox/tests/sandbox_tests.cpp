// Standalone console tests for the headless sandbox module (PR 1, PR 2 and PR 3).
// No engine, GPU, window or file access. Exit code 0 means all checks passed.
#include <cmath>
#include <cstdio>

#include "adapter.h"
#include "edit_store.h"
#include "interaction.h"
#include "inventory.h"
#include "material.h"
#include "raycast.h"
#include "recipes.h"

namespace {

int checks = 0;
int failures = 0;

void check(bool ok, const char* what) {
  checks++;
  if (!ok) {
    failures++;
    std::printf("FAIL: %s\n", what);
  }
}

bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }

sandbox::PlanetAnchor makeAnchor(double x, double y, double z, double height) {
  const double l = std::sqrt(x * x + y * y + z * z);
  return sandbox::PlanetAnchor{ x / l, y / l, z / l, height };
}

double len3(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

double dot3(const double a[3], const double b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void unitDir(double v[3]) {
  const double l = len3(v);
  if (l > 0) {
    v[0] /= l;
    v[1] /= l;
    v[2] /= l;
  }
}

sandbox::PlanetAnchor anchorOfPoint(const sandbox::WorldAdapter& world, const double p[3]) {
  const double r = len3(p);
  sandbox::PlanetAnchor a;
  a.nx = p[0] / r;
  a.ny = p[1] / r;
  a.nz = p[2] / r;
  a.height = r - world.radius();
  return a;
}

sandbox::PlanetAnchor offsetGround(const sandbox::WorldAdapter& world, const sandbox::PlanetAnchor& base, double dx,
                                   double dz) {
  const sandbox::ChartFrame chart = world.chartOf(base);
  const sandbox::LocalPoint local = world.toLocal(base);
  sandbox::PlanetAnchor a = world.anchorAt(chart, local.x + dx, local.z + dz, 0);
  a.height = world.groundHeight(a);
  return a;
}

uint32_t itemCount(const std::vector<sandbox::RecipeItem>& items, sandbox::Material material) {
  uint32_t total = 0;
  for (const sandbox::RecipeItem& item : items) {
    if (item.material == material) total += item.count;
  }
  return total;
}

struct Probe {
  sandbox::PlanetAnchor origin;
  double dir[3] = {};
  sandbox::RayHit hit;
};

bool shootAt(const sandbox::WorldAdapter& world, double x, double y, double z, Probe& out) {
  sandbox::PlanetAnchor base = makeAnchor(x, y, z, 0);
  base.height = world.groundHeight(base);
  out.origin = base;
  out.origin.height = base.height + 2.5;
  double cx[3] = {}, cz[3] = {};
  world.axesAt(base, cx, cz);
  double dir[3] = { -base.nx * 0.85 + cx[0] * 0.45 + cz[0] * 0.25, -base.ny * 0.85 + cx[1] * 0.45 + cz[1] * 0.25,
                    -base.nz * 0.85 + cx[2] * 0.45 + cz[2] * 0.25 };
  unitDir(dir);
  for (int i = 0; i < 3; i++) out.dir[i] = dir[i];
  out.hit = sandbox::raycastGround(world, out.origin, out.dir, 16.0);
  return out.hit.hit;
}

Probe findGoodHit(const sandbox::WorldAdapter& world) {
  static const double probes[][3] = { { 0.9, 0.35, -0.25 },  { 0.35, 0.9, 0.2 },  { -0.5, 0.6, 0.4 }, { 0.2, -0.8, 0.5 },
                                      { 0.7, 0.2, 0.65 },   { -0.85, 0.25, 0.3 }, { 0.1, 0.55, -0.82 }, { -0.3, -0.4, -0.85 } };
  Probe best;
  bool have = false;
  double bestRadial = -2.0;
  for (const auto& p : probes) {
    Probe c;
    if (!shootAt(world, p[0], p[1], p[2], c)) continue;
    const double radial[3] = { c.hit.anchor.nx, c.hit.anchor.ny, c.hit.anchor.nz };
    const double d = dot3(c.hit.normal, radial);
    if (!have || d > bestRadial) {
      best = c;
      bestRadial = d;
      have = true;
    }
    if (d > 0.995 && c.hit.anchor.height > 0.5) break;
  }
  return best;
}

void testMaterials() {
  using sandbox::Material;
  check(sandbox::isBulk(Material::Sand), "sand is bulk material");
  check(sandbox::isBulk(Material::Dirt), "dirt is bulk material");
  check(sandbox::isBulk(Material::Gravel), "gravel is bulk material");
  check(sandbox::isBulk(Material::StoneShard), "stone shards are bulk material");
  check(sandbox::isBulk(Material::Water), "water is bulk material");
  check(!sandbox::isBulk(Material::Wood), "wood is not bulk material");
  check(!sandbox::isBulk(Material::None), "none is not bulk material");
  check(sandbox::LookupStep == 0.25, "hash key step is 0.25 m");
  check(sandbox::DuplicateTolerance > 0 && sandbox::DuplicateTolerance < sandbox::LookupStep,
        "duplicate tolerance is separate from the hash key step");
}

void testAdapterPlanet() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  check(world.body() == 0, "planet adapter has body 0");
  check(world.radius() > 0, "planet radius comes from the world adapter");

  const PlanetAnchor probe = makeAnchor(0.9, 0.35, -0.25, 0);
  const ChartFrame chart = world.chartOf(probe);
  check(chart.id != 0, "chart id is set");
  check(near(len3(chart.N), 1.0, 1e-12), "chart N is a unit vector");

  const PlanetAnchor base = world.anchorAt(chart, 0, 0, 0);
  const LocalPoint baseLocal = world.toLocal(base);
  check(baseLocal.chartId == chart.id, "chart origin maps back to the same chart");
  check(baseLocal.body == 0, "local point reports the body");
  check(near(baseLocal.x, 0, 1e-6) && near(baseLocal.z, 0, 1e-6), "chart origin maps to x=0, z=0");
  check(near(baseLocal.y, 0, 0), "height over sea is kept");

  const PlanetAnchor off = world.anchorAt(chart, 120.0, -80.0, 12.5);
  const LocalPoint offLocal = world.toLocal(off);
  check(offLocal.chartId == chart.id, "offset point stays on the same chart");
  check(near(offLocal.x, 120.0, 1e-6) && near(offLocal.z, -80.0, 1e-6), "chart coordinates round-trip in metres");
  check(near(offLocal.y, 12.5, 0), "height over sea round-trips exactly");

  const double up[3] = { off.nx, off.ny, off.nz };
  const double step = std::hypot(120.0, -80.0) / world.radius();
  const double expectedDot = 1.0 / std::sqrt(1.0 + step * step);
  check(dot3(up, chart.N) < 1.0 && near(dot3(up, chart.N), expectedDot, 1e-12),
        "up vector turns away from the chart normal on the round planet");

  double cx[3], cz[3];
  world.axesAt(off, cx, cz);
  check(near(len3(cx), 1.0, 1e-9) && near(len3(cz), 1.0, 1e-9), "local axes have unit length");
  check(near(dot3(cx, up), 0.0, 1e-9) && near(dot3(cz, up), 0.0, 1e-9), "local axes are level at the point");
  check(near(dot3(cx, cz), 0.0, 1e-9), "local axes are square to each other");
  const double crossXZ[3] = { cx[1] * cz[2] - cx[2] * cz[1], cx[2] * cz[0] - cx[0] * cz[2],
                              cx[0] * cz[1] - cx[1] * cz[0] };
  check(near(dot3(crossXZ, up), -1.0, 1e-9), "local axes follow the planet normal");

  const double surface = world.distanceMeters(base, off);
  check(near(surface, std::hypot(120.0, -80.0), 1e-3), "surface distance matches chart metres for a short step");

  double px = 0, py = 0, pz = 0;
  world.planetPoint(off, px, py, pz);
  check(near(std::sqrt(px * px + py * py + pz * pz), world.radius() + 12.5, 1e-6),
        "planet point lies at radius plus height over sea");

  const double ground = world.groundHeight(off);
  check(std::isfinite(ground), "untouched ground height is finite");
}

void testAdapterMoon() {
  using namespace sandbox;
  AnalyticAdapter moon(1);
  check(moon.body() == 1, "moon adapter has body 1");
  check(moon.radius() > 0, "moon radius comes from the world adapter");

  const PlanetAnchor probe = makeAnchor(0.2, 0.8, 0.55, 0);
  const ChartFrame chart = moon.chartOf(probe);
  const PlanetAnchor a = moon.anchorAt(chart, 30.0, -25.0, 7.25);
  const LocalPoint local = moon.toLocal(a);
  check(local.chartId == chart.id, "moon point stays on the same chart");
  check(local.body == 1, "moon local point reports body 1");
  check(near(local.x, 30.0, 1e-6) && near(local.z, -25.0, 1e-6), "moon chart coordinates round-trip");
  check(near(local.y, 7.25, 0), "moon height over sea round-trips exactly");

  double px = 0, py = 0, pz = 0;
  moon.planetPoint(a, px, py, pz);
  check(near(std::sqrt(px * px + py * py + pz * pz), moon.radius() + 7.25, 1e-6),
        "moon point lies at moon radius plus height");

  const double moonGround = moon.groundHeight(a);
  check(std::isfinite(moonGround), "moon untouched ground height is finite");

  // Switching back to the planet must restore the planet formulas and their radius.
  AnalyticAdapter planet(0);
  check(planet.radius() > moon.radius(), "planet radius returns after the moon and is larger");
  const PlanetAnchor back = planet.anchorAt(planet.chartOf(probe), 10.0, 20.0, 1.0);
  const LocalPoint bl = planet.toLocal(back);
  check(near(bl.x, 10.0, 1e-6) && near(bl.z, 20.0, 1e-6), "planet coordinates work after the moon");
}

void testRecordsAcrossChartChange() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const PlanetAnchor start = makeAnchor(0.9, 0.35, -0.25, 0);
  double cx[3], cz[3];
  world.axesAt(start, cx, cz);
  const ChartFrame first = world.chartOf(start);
  const double R = world.radius();
  PlanetAnchor away = start;
  ChartFrame second = first;
  bool changed = false;
  for (double d = 32.0; d <= 4096.0 && !changed; d *= 2.0) {
    double dir[3] = { start.nx + cx[0] * (d / R), start.ny + cx[1] * (d / R), start.nz + cx[2] * (d / R) };
    const double l = len3(dir);
    dir[0] /= l;
    dir[1] /= l;
    dir[2] /= l;
    away.nx = dir[0];
    away.ny = dir[1];
    away.nz = dir[2];
    away.height = world.groundHeight(away);
    second = world.chartOf(away);
    if (second.id != first.id) changed = true;
  }
  check(changed, "walking far enough reaches a second chart");
  if (!changed) return;

  EditStore store;
  BulkEdit edit;
  edit.anchor = away;
  edit.material = Material::Sand;
  edit.amount = 0.5;
  edit.kind = EditKind::Deposited;
  check(store.addBulk(world, edit), "place a record across a chart boundary");
  const LocalPoint local = world.toLocal(away);
  check(local.chartId == second.id, "record lies on the second chart");
  const PlanetAnchor back = world.anchorAt(second, local.x, local.z, local.y);
  const BulkEdit* found = store.findBulkNear(world, back, 0.001);
  check(found != nullptr && found->id == edit.id, "record survives the chart id change");
  check(found != nullptr && found->anchor.nx == away.nx && found->anchor.ny == away.ny &&
            found->anchor.nz == away.nz && found->anchor.height == away.height,
        "record keeps its full double anchor across the chart change");
  check(store.removeBulk(edit.id) && store.bulkCount() == 0, "record can be removed after the chart change");
  (void)cz;
}

void testRaycastGround() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hits ground on the curved planet");
  if (!p.hit.hit) return;
  check(p.hit.distance > 0 && p.hit.distance <= 16.0, "hit distance lies along the ray");

  double originPoint[3] = {};
  world.planetPoint(p.origin, originPoint[0], originPoint[1], originPoint[2]);
  const double onRay[3] = { originPoint[0] + p.dir[0] * p.hit.distance, originPoint[1] + p.dir[1] * p.hit.distance,
                            originPoint[2] + p.dir[2] * p.hit.distance };
  check(near(p.hit.point[0], onRay[0], 1e-6) && near(p.hit.point[1], onRay[1], 1e-6) &&
            near(p.hit.point[2], onRay[2], 1e-6),
        "hit point lies on the ray");
  check(near(len3(p.hit.point), world.radius() + p.hit.anchor.height, 1e-3),
        "hit point lies at radius plus ground height on the curved planet");
  const PlanetAnchor at = anchorOfPoint(world, p.hit.point);
  PlanetAnchor flat = at;
  flat.height = 0;
  check(near(p.hit.anchor.height, world.groundHeight(flat), 1e-6), "hit anchor height matches the ground height");
  const double originRadial[3] = { p.origin.nx, p.origin.ny, p.origin.nz };
  const double hitRadial[3] = { p.hit.anchor.nx, p.hit.anchor.ny, p.hit.anchor.nz };
  check(dot3(originRadial, hitRadial) < 1.0, "hit direction turns on the curved planet");

  const double upDir[3] = { p.origin.nx, p.origin.ny, p.origin.nz };
  check(!raycastGround(world, p.origin, upDir, 32.0).hit, "ray that points away from the planet misses");
}

void testRaycastNormalAndAdjacent() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the normal check");
  if (!p.hit.hit) return;

  check(near(len3(p.hit.normal), 1.0, 1e-9), "surface normal is unit length");
  const double radial[3] = { p.hit.anchor.nx, p.hit.anchor.ny, p.hit.anchor.nz };
  check(dot3(p.hit.normal, radial) > 0.0, "surface normal points outward");

  // Expected normal from the ground slope along the local level axes: radial - slope.
  const double R = world.radius();
  double cx[3] = {}, cz[3] = {};
  world.axesAt(p.hit.anchor, cx, cz);
  const double probe = 0.25;
  auto groundAt = [&](double ax, double az) {
    double q[3] = { radial[0] + (cx[0] * ax + cz[0] * az) / R, radial[1] + (cx[1] * ax + cz[1] * az) / R,
                    radial[2] + (cx[2] * ax + cz[2] * az) / R };
    unitDir(q);
    return world.groundHeight(PlanetAnchor{ q[0], q[1], q[2], 0 });
  };
  const double sx = (groundAt(probe, 0) - groundAt(-probe, 0)) / (2 * probe);
  const double sz = (groundAt(0, probe) - groundAt(0, -probe)) / (2 * probe);
  double expected[3] = { radial[0] - cx[0] * sx - cz[0] * sz, radial[1] - cx[1] * sx - cz[1] * sz,
                         radial[2] - cx[2] * sx - cz[2] * sz };
  unitDir(expected);
  check(dot3(p.hit.normal, expected) > 1.0 - 1e-9, "normal is the radial direction plus the ground slope");
  const double k = dot3(p.hit.normal, radial);
  check(near(dot3(p.hit.normal, cx), -sx * k, 1e-9) && near(dot3(p.hit.normal, cz), -sz * k, 1e-9),
        "normal tilts against the ground slope");

  const double delta[3] = { p.hit.adjacent[0] - p.hit.point[0], p.hit.adjacent[1] - p.hit.point[1],
                            p.hit.adjacent[2] - p.hit.point[2] };
  check(near(len3(delta), AdjacentStep, 1e-9) && near(dot3(delta, p.hit.normal), AdjacentStep, 1e-9),
        "adjacent point is AdjacentStep along the normal");
  const PlanetAnchor adj = anchorOfPoint(world, p.hit.adjacent);
  PlanetAnchor adjFlat = adj;
  adjFlat.height = 0;
  check(adj.height > world.groundHeight(adjFlat) + 0.05, "adjacent point sits outside the hit surface");
}

void testHarvestGround() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the ground harvest");
  if (!p.hit.hit) return;

  const Material mats[] = { Material::Sand, Material::Dirt, Material::Gravel, Material::StoneShard, Material::Water };
  for (Material m : mats) {
    EditStore store;
    const HarvestResult h = harvestBulk(world, store, p.hit, m, 0.25);
    check(h.ok && h.fromGround, "harvest of untouched ground succeeds");
    check(!h.drops.empty(), "harvest returns drops");
    bool matches = !h.drops.empty();
    double total = 0;
    for (const Drop& d : h.drops) {
      if (d.material != m) matches = false;
      total += d.amount;
    }
    check(matches, "harvest drops match the ground material");
    check(near(total, 0.25, 1e-9), "harvest drops keep the requested amount");
    check(store.bulkCount() == 1, "harvest leaves a removed bulk record");
  }
  {
    EditStore store;
    const HarvestResult wood = harvestBulk(world, store, p.hit, Material::Wood, 0.25);
    check(!wood.ok && wood.drops.empty(), "harvest rejects non-bulk wood as ground material");
  }
}

void testPlaceAndHarvest() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the place and harvest checks");
  if (!p.hit.hit) return;
  EditStore store;

  const PlayerCapsule here{ p.hit.anchor, 0.35, 1.8 };
  const PlaceResult blocked = placeBulk(world, store, p.hit, Material::Sand, 0.4, here);
  check(!blocked.ok && blocked.error == PlaceError::PlayerOverlap, "placing into the player capsule is rejected");
  check(store.bulkCount() == 0, "rejected placement stores nothing");

  const PlanetAnchor away = offsetGround(world, p.hit.anchor, 4.0, 0.0);
  const PlayerCapsule elsewhere{ away, 0.35, 1.8 };
  const PlaceResult wood = placeBulk(world, store, p.hit, Material::Wood, 0.4, elsewhere);
  check(!wood.ok && wood.error == PlaceError::NotBulkMaterial, "place rejects wood as bulk material");
  const PlaceResult zero = placeBulk(world, store, p.hit, Material::Sand, 0.0, elsewhere);
  check(!zero.ok && zero.error == PlaceError::BadAmount, "place rejects a zero amount");

  const double volume = 0.4;
  const PlaceResult placed = placeBulk(world, store, p.hit, Material::Gravel, volume, elsewhere);
  check(placed.ok && placed.error == PlaceError::None, "place outside the player capsule succeeds");
  check(placed.edit.anchor.nx == p.hit.anchor.nx && placed.edit.anchor.ny == p.hit.anchor.ny &&
            placed.edit.anchor.nz == p.hit.anchor.nz && placed.edit.anchor.height == p.hit.anchor.height,
        "placed record keeps the full double ground anchor");
  check(placed.edit.material == Material::Gravel && placed.edit.amount == volume &&
            placed.edit.kind == EditKind::Deposited,
        "placed record keeps material, volume and kind");
  check(placed.edit.id != 0 && store.bulkCount() == 1, "placed record is stored");
  const BulkEdit* stored = store.findBulkNear(world, p.hit.anchor, 0.001);
  check(stored != nullptr && stored->id == placed.edit.id, "placed record is found at the hit anchor");

  const PlaceResult again = placeBulk(world, store, p.hit, Material::Sand, volume, elsewhere);
  check(!again.ok && again.error == PlaceError::Occupied, "placing again at an occupied point is rejected");
  check(store.bulkCount() == 1, "rejected occupied placement changes nothing");

  const HarvestResult back = harvestBulk(world, store, p.hit, Material::Sand, 0.1);
  check(back.ok && !back.fromGround, "harvest takes the placed bulk record");
  check(back.drops.size() == 1 && back.drops[0].material == Material::Gravel && near(back.drops[0].amount, volume, 0),
        "place and harvest round-trip returns drops that match material and amount");
  check(store.bulkCount() == 0, "harvest removes the placed record from the store");
}

void testInventoryStacks() {
  using namespace sandbox;
  Inventory inv;
  check(inv.slotCount() == InventorySlots && InventorySlots == 36, "inventory has 36 slots");
  check(inv.selected() == 0, "first hotbar slot is selected by default");
  bool allEmpty = true;
  for (int i = 0; i < inv.slotCount(); i++) allEmpty = allEmpty && inv.stack(i).empty();
  check(allEmpty, "new inventory is empty");

  check(inv.add(Material::Sand, 10) == 0, "add sand with no leftover");
  check(inv.stack(0).material == Material::Sand && inv.stack(0).count == 10, "sand goes into the first slot");
  check(inv.add(Material::Sand, 50) == 0 && inv.stack(0).count == 60, "sand merges into the existing stack");
  check(inv.add(Material::Sand, 10) == 0, "add sand past the stack limit");
  check(inv.stack(0).count == MaxStack && inv.stack(1).material == Material::Sand && inv.stack(1).count == 6,
        "stack stops at the limit and the rest starts a new stack");
  check(inv.count(Material::Sand) == 70, "count sums all sand stacks");
  check(inv.add(Material::Dirt, 3) == 0 && inv.stack(2).material == Material::Dirt && inv.stack(2).count == 3,
        "a new material does not merge with sand");
  check(inv.add(Material::None, 5) == 5, "none material is not added");
  check(inv.add(Material::Sand, 0) == 0 && inv.count(Material::Sand) == 70, "zero count adds nothing");

  Inventory limit;
  check(limit.add(Material::Gravel, MaxStack * 2 + 2) == 0, "add more than two stacks");
  check(limit.stack(0).count == MaxStack && limit.stack(1).count == MaxStack && limit.stack(2).count == 2,
        "stacks fill up to the limit in order");
  Inventory full;
  const uint32_t cap = static_cast<uint32_t>(MaxStack) * static_cast<uint32_t>(InventorySlots);
  check(full.add(Material::Dirt, cap + 5) == 5, "extra items are returned when the inventory is full");
  check(full.count(Material::Dirt) == cap, "full inventory keeps exactly the capacity");
  check(full.add(Material::Sand, 1) == 1, "no room for another material in a full inventory");

  Inventory split;
  split.add(Material::Dirt, 30);
  check(split.split(0, 10) == 1, "split puts the new stack in the first empty slot");
  check(split.stack(0).count == 20 && split.stack(1).material == Material::Dirt && split.stack(1).count == 10,
        "split keeps part in the first stack and puts the rest in the new stack");
  check(split.split(0, 0) == -1, "split with zero count is rejected");
  check(split.split(0, 20) == -1, "split of the whole stack is rejected");
  check(split.split(0, 25) == -1, "split above the stack count is rejected");
  check(split.split(3, 1) == -1, "split from an empty slot is rejected");
  check(split.split(-1, 1) == -1, "split from a bad slot is rejected");
  check(split.split(0, 5) == 2, "second split uses the next empty slot");
  check(split.count(Material::Dirt) == 30, "split keeps the total count");
  Inventory splitFull;
  splitFull.add(Material::Dirt, cap);
  check(splitFull.split(0, 1) == -1, "split fails when there is no empty slot");

  Inventory rem;
  rem.add(Material::Gravel, 80);
  check(rem.stack(0).count == MaxStack && rem.stack(1).count == 16, "gravel fills two stacks");
  check(!rem.remove(Material::Gravel, 81) && rem.count(Material::Gravel) == 80 && rem.stack(0).count == MaxStack,
        "remove of more than held is rejected and changes nothing");
  check(!rem.remove(Material::Sand, 1) && rem.count(Material::Sand) == 0, "remove of another material is rejected");
  check(rem.remove(Material::Gravel, 20) && rem.stack(0).count == 44 && rem.stack(1).count == 16,
        "remove takes items from the first stack first");
  check(rem.remove(Material::Gravel, 44) && rem.stack(0).empty() && rem.stack(1).count == 16,
        "remove empties a stack when it takes all items");
  check(rem.remove(Material::Gravel, 16) && rem.count(Material::Gravel) == 0, "remove takes items from later stacks");
  check(!rem.remove(Material::None, 1), "remove of none material is rejected");
}

void testHotbarSelection() {
  using namespace sandbox;
  Inventory inv;
  check(inv.selected() == 0 && inv.selectedStack().empty(), "hotbar starts on an empty slot 0");
  check(inv.hotbarStack(HotbarSlots - 1).empty() && inv.hotbarStack(HotbarSlots).empty(), "hotbar has 9 slots");

  inv.add(Material::Sand, MaxStack);           // slot 0
  inv.add(Material::Dirt, MaxStack);           // slot 1
  inv.add(Material::Gravel, MaxStack);         // slot 2
  inv.add(Material::StoneShard, MaxStack);     // slot 3
  inv.add(Material::Water, MaxStack);          // slot 4
  inv.add(Material::Wood, MaxStack);           // slot 5
  inv.add(Material::Sand, 1);                  // slot 6
  inv.add(Material::Dirt, 1);                  // slot 7
  inv.add(Material::Gravel, 1);                // slot 8
  inv.add(Material::StoneShard, 1);            // slot 9

  check(inv.select(0) && inv.selectedStack().material == Material::Sand, "selected stack follows slot 0");
  check(inv.select(4) && inv.selected() == 4 && inv.selectedStack().material == Material::Water,
        "selecting a hotbar slot shows its stack");
  check(inv.select(8) && inv.selectedStack().material == Material::Gravel && inv.selectedStack().count == 1,
        "last hotbar slot 8 can be selected");
  check(!inv.select(HotbarSlots) && inv.selected() == 8, "slot 9 is outside the hotbar and changes nothing");
  check(!inv.select(-1) && inv.selected() == 8, "negative hotbar index changes nothing");
  check(inv.hotbarStack(HotbarSlots).empty(), "hotbarStack rejects a slot outside the hotbar");
  check(inv.stack(InventorySlots).empty(), "stack rejects a slot outside the inventory");
}

void testRecipes() {
  using namespace sandbox;
  const Material mats[] = { Material::Sand, Material::Dirt, Material::Gravel, Material::StoneShard, Material::Water,
                            Material::Wood };

  RecipeBook book;
  std::string err;
  check(book.loadFromFile("recipes.txt", &err), "recipes.txt loads");
  if (book.all().empty()) {
    std::printf("recipe load error: %s\n", err.c_str());
    return;
  }
  check(book.find("gravel_from_stone") != nullptr, "gravel_from_stone is in recipes.txt");
  check(book.find("sand_from_gravel") != nullptr, "sand_from_gravel is in recipes.txt");
  check(book.find("dirt_mix") != nullptr, "dirt_mix is in recipes.txt");
  check(book.all().size() >= 3, "recipes.txt has the planned recipes");

  bool allValid = true;
  for (const Recipe& r : book.all()) {
    if (r.id.empty() || r.inputs.empty() || r.outputs.empty()) allValid = false;
    for (const RecipeItem& it : r.inputs) {
      if (it.material == Material::None || it.count == 0) allValid = false;
    }
    for (const RecipeItem& it : r.outputs) {
      if (it.material == Material::None || it.count == 0) allValid = false;
    }
  }
  check(allValid, "every recipe has valid inputs and outputs");

  // Every recipe in recipes.txt crafts from stocked inputs, consumes them and adds the outputs.
  for (const Recipe& r : book.all()) {
    Inventory inv;
    bool stocked = true;
    for (const RecipeItem& it : r.inputs) {
      if (inv.add(it.material, it.count * 3) != 0) stocked = false;
    }
    check(stocked, "stock the inputs for a recipe");
    uint32_t before[6] = {};
    for (int i = 0; i < 6; i++) before[i] = inv.count(mats[i]);
    const CraftResult cr = book.craft(r.id, inv);
    check(cr.ok && cr.error == CraftError::None, "recipe crafts from stocked inputs");
    bool countsOk = true;
    for (int i = 0; i < 6; i++) {
      const uint32_t expect = before[i] - itemCount(r.inputs, mats[i]) + itemCount(r.outputs, mats[i]);
      if (inv.count(mats[i]) != expect) countsOk = false;
    }
    check(countsOk, "craft consumes the inputs and adds the outputs");
  }

  // Every recipe with exact input counts leaves nothing of the inputs and adds the outputs.
  for (const Recipe& r : book.all()) {
    Inventory inv;
    for (const RecipeItem& it : r.inputs) inv.add(it.material, it.count);
    check(book.canCraft(r.id, inv), "canCraft is true with exact inputs");
    const CraftResult cr = book.craft(r.id, inv);
    check(cr.ok, "recipe crafts with exact inputs");
    bool consumed = true, made = true;
    for (const RecipeItem& it : r.inputs) {
      if (inv.count(it.material) != itemCount(r.outputs, it.material)) consumed = false;
    }
    for (const RecipeItem& it : r.outputs) {
      if (inv.count(it.material) < it.count) made = false;
    }
    check(consumed, "exact inputs are consumed");
    check(made, "outputs are added");
  }

  {
    Inventory inv;
    inv.add(Material::Dirt, 5);
    const CraftResult cr = book.craft("gravel_from_stone", inv);
    check(!cr.ok && cr.error == CraftError::MissingInputs, "craft without inputs fails cleanly");
    check(inv.count(Material::Dirt) == 5 && inv.count(Material::Gravel) == 0 && inv.count(Material::StoneShard) == 0,
          "failed craft changes nothing");
    check(!book.canCraft("gravel_from_stone", inv), "canCraft is false without inputs");
  }

  {
    Inventory inv;
    const uint32_t fill = static_cast<uint32_t>((InventorySlots - 2) * MaxStack);
    check(inv.add(Material::Sand, MaxStack) == 0 && inv.add(Material::Gravel, MaxStack) == 0 &&
              inv.add(Material::Water, fill) == 0,
          "inventory for the full-output check is ready");
    check(book.canCraft("dirt_mix", inv), "canCraft is true when the inputs exist but there is no room");
    const CraftResult cr = book.craft("dirt_mix", inv);
    check(!cr.ok && cr.error == CraftError::OutputFull, "craft fails cleanly when outputs do not fit");
    check(inv.count(Material::Sand) == MaxStack && inv.count(Material::Gravel) == MaxStack &&
              inv.count(Material::Dirt) == 0 && inv.count(Material::Water) == fill,
          "craft with no room changes nothing");
  }

  {
    Inventory inv;
    inv.add(Material::Sand, 7);
    const CraftResult cr = book.craft("no_such_recipe", inv);
    check(!cr.ok && cr.error == CraftError::UnknownRecipe, "unknown recipe fails cleanly");
    check(inv.count(Material::Sand) == 7 && inv.count(Material::Dirt) == 0, "unknown recipe changes nothing");
    check(!book.canCraft("no_such_recipe", inv), "unknown recipe cannot be crafted");
    check(!book.craft("", inv).ok, "empty recipe id fails cleanly");
    check(book.find("no_such_recipe") == nullptr, "unknown recipe is not found");
  }

  {
    RecipeBook small;
    check(small.loadFromText("# comment\r\n  mix :  1 sand + 2 dirt -> 3 gravel  # tail\r\n", &err) &&
              small.all().size() == 1 && small.all()[0].id == "mix" && small.all()[0].inputs.size() == 2 &&
              small.all()[0].outputs.size() == 1 && small.all()[0].outputs[0].material == Material::Gravel &&
              small.all()[0].outputs[0].count == 3,
          "parser handles comments, CRLF and extra spaces");
    check(!small.loadFromText("broken: 1 sand 2 gravel", &err) && !err.empty(), "parser rejects a line without '->'");
    check(!small.loadFromText("broken 1 sand -> 2 gravel", &err) && !err.empty(),
          "parser rejects a line without ':'");
    check(!small.loadFromText("bad: 1 mud -> 2 gravel", &err) && !err.empty(), "parser rejects an unknown material");
    check(!small.loadFromText("bad: 0 sand -> 2 gravel", &err) && !err.empty(), "parser rejects a zero count");
    check(!small.loadFromText("bad: 1 sand -> 0 gravel", &err) && !err.empty(), "parser rejects a zero output count");
    check(!small.loadFromText("bad: -> 2 gravel", &err) && !err.empty(), "parser rejects missing inputs");
    check(!small.loadFromText("bad: 1 sand ->", &err) && !err.empty(), "parser rejects missing outputs");
    check(!small.loadFromText("mix: 1 sand -> 2 gravel\nmix: 1 dirt -> 2 sand\n", &err) && !err.empty(),
          "parser rejects a duplicate recipe id");
    check(!small.loadFromText("# only comments\n", &err) && !err.empty(), "parser rejects a text with no recipes");
    check(small.all().size() == 1 && small.all()[0].id == "mix", "failed load keeps the old recipes");
    check(!small.loadFromFile("no_such_recipes_file.txt", &err) && !err.empty(), "missing recipe file fails cleanly");
  }
}

void testBulkStore() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const ChartFrame chart = world.chartOf(makeAnchor(0.9, 0.35, -0.25, 0));
  EditStore store;

  BulkEdit sand;
  sand.anchor = world.anchorAt(chart, 12.5, -3.25, 2.0);
  sand.material = Material::Sand;
  sand.amount = 0.05;
  sand.kind = EditKind::Deposited;
  check(store.addBulk(world, sand), "add a sand bulk edit");
  check(sand.id != 0 && sand.revision != 0, "bulk edit gets id and revision");
  check(sand.body == 0, "bulk edit takes the adapter body");
  check(store.bulkCount() == 1, "one bulk record is stored");

  const BulkEdit* found = store.findBulkNear(world, sand.anchor);
  check(found != nullptr && found->id == sand.id, "find bulk record by its anchor");
  check(found != nullptr && found->material == Material::Sand && found->amount == 0.05, "bulk fields are stored");
  check(found != nullptr && found->anchor.height == 2.0 && found->anchor.nx == sand.anchor.nx &&
            found->anchor.ny == sand.anchor.ny && found->anchor.nz == sand.anchor.nz,
        "record keeps full double coordinates");

  BulkEdit duplicate;
  duplicate.anchor = world.anchorAt(chart, 12.5 + 0.01, -3.25, 2.0);
  duplicate.material = Material::Dirt;
  duplicate.amount = 0.01;
  check(!store.addBulk(world, duplicate), "duplicate within 2 cm is rejected");
  check(store.bulkCount() == 1, "rejected duplicate is not stored");

  // Two edits 0.10 m apart both stay. The 0.25 m hash step does not snap or merge records.
  BulkEdit other;
  other.anchor = world.anchorAt(chart, 12.5 + 0.10, -3.25, 2.0);
  other.material = Material::Gravel;
  other.amount = 0.03;
  check(store.addBulk(world, other), "edit 0.10 m away is accepted");
  check(store.bulkCount() == 2, "two close bulk records are stored");
  check(other.anchor.nx != sand.anchor.nx || other.anchor.ny != sand.anchor.ny ||
            other.anchor.nz != sand.anchor.nz,
        "close records keep different full double anchors");
  const BulkEdit* nearOther = store.findBulkNear(world, other.anchor, 0.01);
  check(nearOther != nullptr && nearOther->id == other.id, "find returns the record near the anchor");
  check(nearOther != nullptr && nearOther->anchor.nx == other.anchor.nx &&
            nearOther->anchor.ny == other.anchor.ny && nearOther->anchor.nz == other.anchor.nz &&
            nearOther->anchor.height == other.anchor.height,
        "stored record keeps full double anchor values");
  check(store.findBulkNear(world, world.anchorAt(chart, 12.5 + 0.055, -3.25, 2.0), 0.01) == nullptr,
        "no record is found in the gap between two edits");

  BulkEdit water;
  water.anchor = world.anchorAt(chart, 40.0, 10.0, 3.123456789012345);
  water.material = Material::Water;
  water.amount = 1.25;
  check(store.addBulk(world, water), "add a water edit");
  const BulkEdit* foundWater = store.findBulkNear(world, water.anchor, 0.001);
  check(foundWater != nullptr && foundWater->anchor.height == 3.123456789012345 &&
            foundWater->material == Material::Water && foundWater->amount == 1.25,
        "water record keeps exact double height and volume");

  BulkEdit stone;
  stone.anchor = world.anchorAt(chart, -30.0, 22.0, 1.5);
  stone.material = Material::StoneShard;
  stone.amount = 0.2;
  check(store.addBulk(world, stone), "stone shards use the bulk store");

  BulkEdit wood;
  wood.anchor = world.anchorAt(chart, -50.0, 22.0, 1.5);
  wood.material = Material::Wood;
  wood.amount = 1.0;
  check(!store.addBulk(world, wood), "wood is rejected by the bulk store");

  BulkEdit badAmount;
  badAmount.anchor = world.anchorAt(chart, -55.0, 22.0, 1.5);
  badAmount.material = Material::Sand;
  badAmount.amount = 0;
  check(!store.addBulk(world, badAmount), "zero amount is rejected");

  BulkEdit badAnchor;
  badAnchor.anchor = PlanetAnchor{ 0, 0, 0, 1 };
  badAnchor.material = Material::Sand;
  badAnchor.amount = 0.1;
  check(!store.addBulk(world, badAnchor), "zero anchor is rejected");
  check(store.bulkCount() == 4, "invalid edits are not stored");

  check(store.removeBulk(water.id), "remove a bulk record");
  check(store.findBulkNear(world, water.anchor, 0.001) == nullptr, "removed record is gone");
  check(!store.removeBulk(water.id), "removing the same record twice returns false");
  check(store.bulkCount() == 3, "bulk count drops after remove");

  BulkEdit again;
  again.anchor = water.anchor;
  again.material = Material::Dirt;
  again.amount = 0.01;
  check(store.addBulk(world, again), "the same place can be edited again after remove");
  check(again.id != water.id, "a new record gets a new id");
  check(store.bulkCount() == 4, "bulk count after re-adding");
}

void testLogStore() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const ChartFrame chart = world.chartOf(makeAnchor(0.9, 0.35, -0.25, 0));
  EditStore store;

  const PlanetAnchor a = world.anchorAt(chart, 10.0, 5.0, 3.3);
  const PlanetAnchor b = world.anchorAt(chart, 14.0, 5.0, 3.3);
  LogRecord log;
  log.a = a;
  log.b = b;
  log.length = 4.0;
  log.radius = 0.15;
  log.state = LogState::Static;
  check(store.addLog(world, log), "add a static log");
  check(log.id != 0 && log.revision != 0 && log.body == 0, "log gets id, revision and body");
  check(store.logCount() == 1, "one log record is stored");

  const PlanetAnchor mid = world.anchorAt(chart, 12.0, 5.0, 3.3);
  const LogRecord* found = store.findLogNear(world, mid);
  check(found != nullptr && found->id == log.id, "find log near its middle");
  check(found != nullptr && found->state == LogState::Static, "static log keeps its state");
  check(found != nullptr && found->a.height == 3.3 && found->b.height == 3.3 && found->a.nx == log.a.nx &&
            found->b.nx == log.b.nx,
        "log keeps full double endpoints");
  check(found != nullptr && found->length == 4.0 && found->radius == 0.15, "log keeps its length and radius");

  const double along = store.distanceToLog(world, log, mid);
  check(along >= 0.0 && along < 0.01, "point at log middle lies on the log");

  const PlanetAnchor beside = world.anchorAt(chart, 12.0, 6.0, 3.3);
  const double side = store.distanceToLog(world, log, beside);
  check(near(side, 1.0, 0.01), "point 1 m to the side is 1 m from the log");

  LogRecord dup = log;
  dup.id = 0;
  check(!store.addLog(world, dup), "duplicate log with the same middle is rejected");
  check(store.logCount() == 1, "rejected duplicate log is not stored");

  LogRecord loose;
  loose.a = world.anchorAt(chart, 20.0, 5.0, 3.4);
  loose.b = world.anchorAt(chart, 22.5, 5.0, 3.4);
  loose.length = 2.5;
  loose.radius = 0.12;
  loose.state = LogState::Loose;
  check(store.addLog(world, loose), "add a loose log");
  check(loose.id != 0 && loose.id != log.id, "loose log gets a new id");
  check(store.logCount() == 2, "two log records are stored");
  const LogRecord* foundLoose = store.findLogNear(world, world.anchorAt(chart, 21.25, 5.0, 3.4));
  check(foundLoose != nullptr && foundLoose->state == LogState::Loose, "loose log is found and keeps its state");

  LogRecord bad;
  bad.a = a;
  bad.b = a;
  bad.length = 1.0;
  bad.radius = 0.1;
  check(!store.addLog(world, bad), "log with equal endpoints is rejected");
  bad.a = a;
  bad.b = b;
  bad.length = 0;
  bad.radius = 0.1;
  check(!store.addLog(world, bad), "log with zero length is rejected");
  bad.length = 4.0;
  bad.radius = 0;
  check(!store.addLog(world, bad), "log with zero radius is rejected");

  check(store.removeLog(log.id), "remove a log record");
  check(store.findLogNear(world, mid) == nullptr, "removed log is gone");
  check(store.logCount() == 1, "log count drops after remove");
  check(!store.removeLog(log.id), "removing the same log twice returns false");
}

}  // namespace

int main() {
  testMaterials();
  testAdapterPlanet();
  testAdapterMoon();
  testRecordsAcrossChartChange();
  testRaycastGround();
  testRaycastNormalAndAdjacent();
  testHarvestGround();
  testPlaceAndHarvest();
  testInventoryStacks();
  testHotbarSelection();
  testRecipes();
  testBulkStore();
  testLogStore();
  std::printf("sandbox tests: %d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
