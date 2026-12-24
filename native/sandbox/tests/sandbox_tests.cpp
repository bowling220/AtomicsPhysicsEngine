// Standalone console tests for the headless sandbox module (PR 1, PR 2 and PR 3).
// No engine, GPU, window or file access. Exit code 0 means all checks passed.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "adapter.h"
#include "edit_store.h"
#include "geology.h"
#include "interaction.h"
#include "inventory.h"
#include "material.h"
#include "prospect.h"
#include "raycast.h"
#include "recipes.h"
#include "../../beach/sandbox_sink.h"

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

// Planet adapter with a chosen radius for the geology tests. It only needs the methods the geology code uses.
class RadiusWorld final : public sandbox::WorldAdapter {
 public:
  RadiusWorld(double radius, int body) : radius_(radius), body_(body) {}
  int body() const override { return body_; }
  double radius() const override { return radius_; }
  sandbox::ChartFrame chartOf(const sandbox::PlanetAnchor&) const override { return sandbox::ChartFrame{}; }
  sandbox::PlanetAnchor anchorAt(const sandbox::ChartFrame&, double, double, double) const override {
    return sandbox::PlanetAnchor{};
  }
  sandbox::LocalPoint toLocal(const sandbox::PlanetAnchor&) const override { return sandbox::LocalPoint{}; }
  void axesAt(const sandbox::PlanetAnchor&, double cx[3], double cz[3]) const override {
    cx[0] = 0;
    cx[1] = 0;
    cx[2] = 0;
    cz[0] = 0;
    cz[1] = 0;
    cz[2] = 0;
  }
  double groundHeight(const sandbox::PlanetAnchor&) const override { return 0.0; }
  void planetPoint(const sandbox::PlanetAnchor& a, double& x, double& y, double& z) const override {
    const double r = radius_ + a.height;
    x = a.nx * r;
    y = a.ny * r;
    z = a.nz * r;
  }
  double distanceMeters(const sandbox::PlanetAnchor& a, const sandbox::PlanetAnchor& b) const override {
    const double d = std::clamp(a.nx * b.nx + a.ny * b.ny + a.nz * b.nz, -1.0, 1.0);
    return radius_ * std::acos(d);
  }

 private:
  double radius_;
  int body_;
};

sandbox::D3 dir3(double x, double y, double z) {
  const sandbox::D3 v = sandbox::normalized(sandbox::D3{ x, y, z });
  return v;
}

bool findDisc(const sandbox::WorldAdapter& world, sandbox::OreType want, sandbox::OreDisc& out) {
  static const double axes[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
  static const double t1s[6][3] = { { 0, 1, 0 }, { 0, 1, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 } };
  static const double t2s[6][3] = { { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 1, 0 } };
  const int n = 14;
  for (int f = 0; f < 6; f++) {
    for (int iy = 0; iy < n; iy++) {
      for (int ix = 0; ix < n; ix++) {
        const double u = -0.88 + 1.76 * ix / (n - 1);
        const double v = -0.88 + 1.76 * iy / (n - 1);
        const sandbox::D3 dir = dir3(axes[f][0] + t1s[f][0] * u + t2s[f][0] * v,
                                     axes[f][1] + t1s[f][1] * u + t2s[f][1] * v,
                                     axes[f][2] + t1s[f][2] * u + t2s[f][2] * v);
        sandbox::OreDisc disc;
        if (sandbox::discAtDirection(world, dir, disc) && disc.ore == want) {
          out = disc;
          return true;
        }
      }
    }
  }
  return false;
}

bool findEmptyDirection(const sandbox::WorldAdapter& world, sandbox::D3& out) {
  static const double axes[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
  static const double t1s[6][3] = { { 0, 1, 0 }, { 0, 1, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 } };
  static const double t2s[6][3] = { { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 1, 0 } };
  const int n = 14;
  for (int f = 0; f < 6; f++) {
    for (int iy = 0; iy < n; iy++) {
      for (int ix = 0; ix < n; ix++) {
        const double u = -0.88 + 1.76 * ix / (n - 1);
        const double v = -0.88 + 1.76 * iy / (n - 1);
        const sandbox::D3 dir = dir3(axes[f][0] + t1s[f][0] * u + t2s[f][0] * v,
                                     axes[f][1] + t1s[f][1] * u + t2s[f][1] * v,
                                     axes[f][2] + t1s[f][2] * u + t2s[f][2] * v);
        sandbox::OreDisc disc;
        if (!sandbox::discAtDirection(world, dir, disc)) {
          out = dir;
          return true;
        }
      }
    }
  }
  return false;
}

bool allNone(const sandbox::NodeReadings& r) {
  return r.copper == sandbox::ReadingTier::None && r.tin == sandbox::ReadingTier::None &&
         r.iron == sandbox::ReadingTier::None;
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

void testStrataDeterminism() {
  using namespace sandbox;
  RadiusWorld world(600000.0, 0);
  const D3 dirs[] = { dir3(0.9, 0.35, -0.25), dir3(-0.4, 0.8, 0.3), dir3(0.1, -0.7, 0.6) };
  bool deterministic = true, ordered = true;
  bool seen[4] = {};
  for (const D3& dir : dirs) {
    int prev = 0;
    for (double depth = 0; depth <= 600.0; depth += 2.0) {
      const RockType r = strataAt(world, dir, depth);
      deterministic = deterministic && r == strataAt(world, dir, depth);
      const int rank = static_cast<int>(r);
      if (rank < prev) ordered = false;
      prev = rank;
      seen[rank] = true;
    }
  }
  check(deterministic, "strata are deterministic at the same direction and depth");
  check(ordered, "strata stay in depth order and never cross");
  check(seen[0] && seen[1] && seen[2] && seen[3], "all four rock layers appear with depth");
}

void testOreHostRules() {
  using namespace sandbox;
  RadiusWorld world(600000.0, 0);
  const OreType ores[3] = { OreType::Copper, OreType::Tin, OreType::Iron };
  for (OreType ore : ores) {
    OreDisc disc;
    const bool found = findDisc(world, ore, disc);
    check(found, "an ore disc of each type is generated");
    if (!found) continue;
    const RockType host = strataAt(world, disc.center, disc.depth);
    check(hostSupports(host, disc.ore), "every generated disc sits in a compatible host rock");
    const GeologySample sample = sampleAt(world, disc.center, disc.depth);
    check(sample.ore == disc.ore, "a sample at the disc center returns its ore");
    check(sample.rock == host, "a sample at the disc center returns the host rock");
    check(sample.richness > 0.0 && sample.richness <= 1.0, "a sample at the disc center has positive richness");
    check(sampleAt(world, disc.center, disc.depth).ore == sample.ore, "sampleAt is deterministic");
  }

  bool hostOk = true;
  bool richnessOk = true;
  const D3 dirs[] = { dir3(0.9, 0.35, -0.25), dir3(-0.6, 0.2, 0.75), dir3(0.3, -0.8, -0.4) };
  for (const D3& dir : dirs) {
    for (double depth = 0; depth <= 520.0; depth += 3.0) {
      const GeologySample s = sampleAt(world, dir, depth);
      if (s.ore != OreType::None) {
        if (!hostSupports(s.rock, s.ore)) hostOk = false;
      }
      if (s.richness < 0.0 || s.richness > 1.0) richnessOk = false;
    }
  }
  check(hostOk, "no sample at any depth puts ore in an incompatible host rock");
  check(richnessOk, "sample richness stays within 0..1");
}

void testRadiusInvariance() {
  using namespace sandbox;
  RadiusWorld small(120000.0, 0), large(600000.0, 0), moon(31700.0, 1);
  const D3 dirs[] = { dir3(0.9, 0.35, -0.25), dir3(-0.4, 0.8, 0.3), dir3(0.1, -0.7, 0.6) };

  bool sameStrata = true;
  for (const D3& dir : dirs) {
    for (double depth = 0; depth <= 520.0; depth += 7.0) {
      const RockType rs = strataAt(small, dir, depth), rl = strataAt(large, dir, depth),
                      rm = strataAt(moon, dir, depth);
      if (rs != rl || rs != rm) sameStrata = false;
    }
  }
  check(sameStrata, "strata match at 120000 m, 600000 m and moon 31700 m");

  OreDisc disc;
  check(findDisc(large, OreType::Copper, disc), "a test disc is found at 600000 m");
  OreDisc ds;
  const bool hasSmall = discAtDirection(small, disc.center, ds);
  check(hasSmall && ds.ore == disc.ore && ds.depth == disc.depth && ds.radius == disc.radius &&
            ds.thickness == disc.thickness,
        "the same direction cell gives the same disc at 120000 m");

  // On the disc center direction the lateral offset is zero, so depth samples do not depend on the radius.
  bool sameSamples = true;
  for (double depth = 0; depth <= 520.0; depth += 7.0) {
    const GeologySample ss = sampleAt(small, disc.center, depth), sl = sampleAt(large, disc.center, depth);
    if (ss.rock != sl.rock || ss.ore != sl.ore || ss.richness != sl.richness) sameSamples = false;
    const RockType rs = strataAt(small, disc.center, depth), rl = strataAt(large, disc.center, depth);
    if (rs != rl) sameSamples = false;
  }
  check(sameSamples, "sampleAt matches at 120000 m and 600000 m");

  const GeologySample cs = sampleAt(small, disc.center, disc.depth);
  const GeologySample cl = sampleAt(large, disc.center, disc.depth);
  check(cs.ore == disc.ore && cl.ore == disc.ore && cs.richness == cl.richness,
        "sampleAt at the disc center matches at both planet radii");

  OreDisc dm;
  check(findDisc(moon, OreType::Copper, dm), "a test disc is found on the moon");
  const GeologySample cm = sampleAt(moon, dm.center, dm.depth);
  check(cm.ore == dm.ore && cm.richness > 0.0, "sampleAt works on the moon radius");

  const DensityResult dsm = densitySearch(small, disc.center);
  const DensityResult dlg = densitySearch(large, disc.center);
  check(near(dsm.copper, dlg.copper, 1e-12) && near(dsm.tin, dlg.tin, 1e-12) && near(dsm.iron, dlg.iron, 1e-12),
        "densitySearch matches at 120000 m and 600000 m");
  check(dsm.copper > 0.0 && dsm.copper <= 1.0, "density is positive at a copper disc center");
  const DensityResult dmu = densitySearch(moon, dm.center);
  check(dmu.copper > 0.0 && dmu.copper <= 1.0 && dmu.tin >= 0.0 && dmu.tin <= 1.0,
        "densitySearch gives a bounded copper probability at a moon disc");

  NodeReadings ns, nl;
  check(nodeSearch(small, disc.center, disc.depth, 10.0, ns), "node search works at 120000 m");
  check(nodeSearch(large, disc.center, disc.depth, 10.0, nl), "node search works at 600000 m");
  check(ns.get(disc.ore) == ReadingTier::Large && ns.get(disc.ore) == nl.get(disc.ore),
        "node search gives the same center reading at both planet radii");
}

void testDensityAndNodeSearch() {
  using namespace sandbox;
  RadiusWorld world(600000.0, 0);
  OreDisc cu;
  check(findDisc(world, OreType::Copper, cu), "a copper disc is found for prospecting");

  const DensityResult d1 = densitySearch(world, cu.center);
  const DensityResult d2 = densitySearch(world, cu.center);
  check(d1.copper == d2.copper && d1.tin == d2.tin && d1.iron == d2.iron, "densitySearch is deterministic");
  check(d1.copper > 0.0 && d1.copper <= 1.0 && d1.tin >= 0.0 && d1.tin <= 1.0 && d1.iron >= 0.0 &&
            d1.iron <= 1.0,
        "density probabilities stay within 0..1 and show copper at a copper disc");

  NodeReadings center;
  check(nodeSearch(world, cu.center, cu.depth, 10.0, center), "node search accepts a 10 m radius");
  check(center.get(cu.ore) == ReadingTier::Large, "node search at the disc center reads Large");
  check(center.get(OreType::Tin) == ReadingTier::None && center.get(OreType::Iron) == ReadingTier::None,
        "node search reports None for other ores at a single-ore disc");

  NodeReadings nearRim;
  check(nodeSearch(world, cu.center, cu.depth + 20.0, 10.0, nearRim), "node search accepts a deeper sample");
  check(static_cast<int>(nearRim.get(cu.ore)) < static_cast<int>(ReadingTier::Large),
        "node search reads lower away from the disc center");

  NodeReadings far;
  check(nodeSearch(world, cu.center, cu.depth + 40.0, 12.0, far), "node search accepts a 12 m radius");
  check(allNone(far), "node search reads None when the disc is beyond the search radius");

  D3 empty;
  check(findEmptyDirection(world, empty), "an empty direction cell is found");
  NodeReadings emptyRead;
  check(nodeSearch(world, empty, 200.0, 10.0, emptyRead), "node search works in an empty cell");
  check(allNone(emptyRead), "node search reads None in a cell with no disc");
  const DensityResult emptyDensity = densitySearch(world, empty);
  check(std::isfinite(emptyDensity.copper) && emptyDensity.copper >= 0.0 && emptyDensity.copper <= 1.0,
        "regional density is still a bounded probability in an empty cell");

  NodeReadings bad;
  check(!nodeSearch(world, cu.center, cu.depth, 5.0, bad), "node search rejects a radius below 6 m");
  check(allNone(bad), "rejected node search leaves the readings unchanged");
  check(!nodeSearch(world, cu.center, cu.depth, 13.0, bad), "node search rejects a radius above 12 m");
  check(!nodeSearch(world, cu.center, cu.depth, std::nan(""), bad), "node search rejects a non-finite radius");
}

void testExcavationStore() {
  using namespace sandbox;
  RadiusWorld world(600000.0, 0);
  EditStore store;
  const PlanetAnchor at = makeAnchor(0.9, 0.35, -0.25, 0);

  ExcavationRecord shaft;
  shaft.nx = at.nx;
  shaft.ny = at.ny;
  shaft.nz = at.nz;
  shaft.depth = 12.3456789012345;
  shaft.radius = 1.75;
  check(store.addExcavation(world, shaft), "add an excavation node");
  check(shaft.id != 0 && shaft.revision != 0 && shaft.body == 0, "excavation gets id, revision and body");
  check(store.excavationCount() == 1, "one excavation node is stored");

  ExcavationRecord probe = shaft;
  probe.id = 0;
  probe.radius = 0.0;  // ignored by find
  const ExcavationRecord* found = store.findExcavationNear(world, probe);
  check(found != nullptr && found->id == shaft.id, "find the excavation node near its direction and depth");
  check(found != nullptr && found->nx == shaft.nx && found->ny == shaft.ny && found->nz == shaft.nz &&
            found->depth == shaft.depth && found->radius == shaft.radius,
        "excavation keeps its full double direction, depth and radius");

  ExcavationRecord dup = shaft;
  dup.id = 0;
  dup.depth += 0.01;
  check(!store.addExcavation(world, dup), "a duplicate excavation within 2 cm is rejected");
  check(store.excavationCount() == 1, "rejected excavation is not stored");

  ExcavationRecord second = shaft;
  second.id = 0;
  second.depth += 2.0;
  check(store.addExcavation(world, second), "a second shaft at another depth on the same direction is stored");
  check(store.excavationCount() == 2, "two excavation nodes are stored");
  probe.depth = second.depth;
  const ExcavationRecord* foundSecond = store.findExcavationNear(world, probe);
  check(foundSecond != nullptr && foundSecond->id == second.id, "the deeper shaft is found at its own depth");
  probe.depth = shaft.depth + 1.0;
  check(store.findExcavationNear(world, probe) == nullptr, "no shaft is found between the two depths");

  ExcavationRecord bad = shaft;
  bad.id = 0;
  bad.nx = 0;
  bad.ny = 0;
  bad.nz = 0;
  check(!store.addExcavation(world, bad), "an excavation with a zero direction is rejected");
  bad = shaft;
  bad.id = 0;
  bad.radius = 0.0;
  check(!store.addExcavation(world, bad), "an excavation with zero radius is rejected");
  bad = shaft;
  bad.id = 0;
  bad.depth = -1.0;
  check(!store.addExcavation(world, bad), "an excavation with negative depth is rejected");
  check(store.excavationCount() == 2, "invalid excavation records are not stored");

  check(store.removeExcavation(shaft.id), "remove an excavation node");
  check(store.excavationCount() == 1, "excavation count drops after remove");
  probe.depth = shaft.depth;
  check(store.findExcavationNear(world, probe) == nullptr, "removed excavation is gone");
  check(!store.removeExcavation(shaft.id), "removing the same excavation twice returns false");
}

void testGeologyTerrainBridge() {
  using namespace sandbox;
  AnalyticAdapter world(0);

  check(materialForRock(RockType::Sedimentary) == Material::Sand, "sedimentary rock harvests as sand");
  check(materialForRock(RockType::Metamorphic) == Material::StoneShard, "metamorphic rock harvests as stone shards");
  check(materialForRock(RockType::Igneous) == Material::Gravel, "igneous rock harvests as gravel");
  check(materialForRock(RockType::DeepBasalt) == Material::StoneShard, "deep basalt harvests as stone shards");

  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the geology terrain bridge check");
  if (!p.hit.hit) return;
  const D3 n = normalized(d3FromAnchor(p.hit.anchor));
  PlanetAnchor flat = p.hit.anchor;
  flat.height = 0;
  const double surface = world.groundHeight(flat);
  const double depth = surface - p.hit.anchor.height > 0 ? surface - p.hit.anchor.height : 0.0;
  check(groundRockAt(world, p.hit.anchor) == strataAt(world, n, depth),
        "ground rock at a hit matches the strata at its depth below the surface");

  PlanetAnchor deep = p.hit.anchor;
  deep.height = surface - 500.0;
  check(groundRockAt(world, deep) == RockType::DeepBasalt, "ground 500 m below the surface is deep basalt");
  check(groundRockAt(world, deep) == strataAt(world, n, 500.0), "deep ground rock matches strataAt at 500 m");

  EditStore store;
  const double oneDig = 0.25 / (3.14159265358979323846 * DigRadius * DigRadius);
  const Material ground = materialForRock(groundRockAt(world, p.hit.anchor));
  const HarvestResult h = harvestBulk(world, store, p.hit, ground, 0.25);
  check(h.ok && h.fromGround, "harvest of ground rock succeeds");
  check(store.bulkCount() == 1, "harvest keeps one removed bulk record");
  check(store.excavationCount() == 1, "harvest of ground leaves one excavation record");
  const double firstDepth = dugDepthAt(world, store, p.hit.anchor, DigRadius);
  check(firstDepth >= oneDig - 1e-9, "one dig lowers the hole floor by at least one dig depth");
  check(groundRockAt(world, store, p.hit.anchor) == strataAt(world, n, firstDepth),
        "ground rock with the store counts the removed ground in the depth");
  ExcavationRecord probe;
  probe.nx = p.hit.anchor.nx;
  probe.ny = p.hit.anchor.ny;
  probe.nz = p.hit.anchor.nz;
  probe.depth = firstDepth;
  const ExcavationRecord* dug = store.findExcavationNear(world, probe);
  check(dug != nullptr, "excavation record is found at the dug direction and depth");
  check(dug != nullptr && dug->radius == DigRadius, "excavation record keeps the dig radius");
  check(dug != nullptr && dug->nx == p.hit.anchor.nx && dug->ny == p.hit.anchor.ny && dug->nz == p.hit.anchor.nz,
        "excavation record keeps the full double hit direction");
  check(!recordDig(world, store, p.hit), "a second dig at the same place does not add a duplicate excavation");
  check(store.excavationCount() == 1, "duplicate dig leaves the excavation count unchanged");

  // A second harvest at the same hit point digs below the first removed record.
  const HarvestResult again = harvestBulk(world, store, p.hit, ground, 0.25);
  check(again.ok && again.fromGround, "a second harvest at the same hit point succeeds");
  check(store.bulkCount() == 2 && store.excavationCount() == 2, "each dig adds a bulk record and an excavation");
  const double secondDepth = dugDepthAt(world, store, p.hit.anchor, DigRadius);
  check(near(secondDepth - firstDepth, oneDig, 1e-9), "a repeated dig adds one dig depth to the hole floor");
  check(secondDepth > firstDepth, "a repeated dig reaches deeper ground");
  check(groundRockAt(world, store, p.hit.anchor) == strataAt(world, n, secondDepth),
        "ground rock after a repeated dig matches strataAt at the deeper depth");
  probe.depth = secondDepth;
  const ExcavationRecord* deeper = store.findExcavationNear(world, probe);
  check(deeper != nullptr && deeper->id != dug->id, "the repeated dig leaves a deeper excavation record");
}

void testDeepStrataRubble() {
  using namespace sandbox;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the deep strata rubble check");
  if (!p.hit.hit) return;
  const D3 n = normalized(d3FromAnchor(p.hit.anchor));
  PlanetAnchor flat = p.hit.anchor;
  flat.height = 0;
  const double surface = world.groundHeight(flat);

  // Find the first depth where the rock becomes a deeper stone stratum.
  double boundary = 0;
  for (double d = 0.0; d < 300.0; d += 0.25) {
    if (strataAt(world, n, d) != RockType::Sedimentary) {
      boundary = d;
      break;
    }
  }
  check(boundary > 0.0, "a deeper stone stratum exists below the surface");
  if (!(boundary > 0.0)) return;

  const double oneDig = 0.25 / (3.14159265358979323846 * DigRadius * DigRadius);
  RayHit deepHit = p.hit;
  deepHit.anchor.nx = n.x;
  deepHit.anchor.ny = n.y;
  deepHit.anchor.nz = n.z;
  deepHit.anchor.height = surface - (boundary - 0.25);  // one dig crosses into the stone layer
  EditStore store;
  const Material ground = materialForRock(groundRockAt(world, store, deepHit.anchor));
  const HarvestResult dig = harvestBulk(world, store, deepHit, ground, 0.25);
  check(dig.ok && dig.fromGround, "a dig into deeper strata succeeds");
  check(dig.drops.empty(), "a dig into deeper strata gives no direct drop");
  check(dig.rubble == 4, "a deep stone dig fills the new floor with four shard records");
  check(dig.rubbleEdits.size() == 4, "the deep dig returns its shard records for the live terrain pile");
  bool shardRecordsOk = dig.rubbleEdits.size() == 4;
  for (const BulkEdit& e : dig.rubbleEdits) {
    if (!e.loose || e.kind != EditKind::Deposited || e.material != Material::StoneShard || !(e.amount > 0))
      shardRecordsOk = false;
  }
  check(shardRecordsOk, "each returned rubble record is loose deposited stone shard material");
  check(store.bulkCount() == 5, "one removed record and four deposited shard records are stored");
  check(store.excavationCount() == 1, "the deep stone dig leaves an excavation record");

  const double floorDepth = dugDepthAt(world, store, deepHit.anchor, DigRadius);
  check(strataAt(world, n, floorDepth) != RockType::Sedimentary, "the new hole floor is in the deeper stratum");
  RayHit nextHit = deepHit;
  nextHit.anchor.height = surface - floorDepth;
  const BulkEdit* shard = store.findDepositNear(world, nextHit.anchor, HarvestTolerance);
  check(shard != nullptr && shard->material == Material::StoneShard && shard->loose,
        "a loose cobblestone shard sits on the new floor");

  // The live terrain piles the shards above the floor. A grab on that raised pile still finds and takes one shard
  // instead of digging deeper, and adds no excavation record.
  RayHit pileHit = nextHit;
  pileHit.anchor.height = surface - floorDepth + DigRadius;
  check(store.findDepositNear(world, pileHit.anchor, HarvestTolerance) == nullptr,
        "a raised pile hit is out of the plain tolerance for findDepositNear");
  check(store.findDepositUnder(world, pileHit.anchor, HarvestTolerance) != nullptr,
        "a raised pile hit finds a shard in the column under it");
  const HarvestResult pileGrab = harvestBulk(world, store, pileHit, ground, 0.25);
  check(pileGrab.ok && !pileGrab.fromGround && pileGrab.loose, "a grab on the raised rubble pile takes a shard");
  check(pileGrab.drops.size() == 1 && pileGrab.drops[0].material == Material::StoneShard,
        "a grab on the raised pile returns stone shard material");
  check(store.excavationCount() == 1, "a grab on the raised pile adds no excavation record");

  // Each grab removes one shard instead of digging deeper. All four must go before the next dig.
  for (int i = 0; i < 3; i++) {
    const HarvestResult grab = harvestBulk(world, store, nextHit, ground, 0.25);
    check(grab.ok && !grab.fromGround && grab.loose, "grabbing rubble takes a shard instead of digging deeper");
    check(grab.drops.size() == 1 && grab.drops[0].material == Material::StoneShard,
          "a grabbed shard returns stone shard material");
    check(store.excavationCount() == 1, "grabbing rubble adds no excavation record");
  }
  check(store.bulkCount() == 1, "only the removed ground record remains after the rubble is cleared");
  check(store.findDepositNear(world, nextHit.anchor, HarvestTolerance) == nullptr, "no shard remains on the floor");

  const HarvestResult deeper = harvestBulk(world, store, nextHit, ground, 0.25);
  check(deeper.ok && deeper.fromGround, "after clearing the rubble the player can dig further");
  check(deeper.rubble == 4 && deeper.drops.empty(), "the next deep dig fills the new floor with shards again");
  check(store.excavationCount() == 2, "the next dig adds a deeper excavation record");
  const double deeperDepth = dugDepthAt(world, store, nextHit.anchor, DigRadius);
  check(near(deeperDepth - floorDepth, oneDig, 1e-9), "the next dig goes one dig deeper");
}

void testRubbleBridgeEdits() {
  using namespace sandbox;
  const float local[3] = { 12.5f, 3.0f, -7.25f };
  BulkEdit shard;
  shard.material = Material::StoneShard;
  shard.amount = 0.0625;
  shard.kind = EditKind::Deposited;
  shard.loose = true;
  const EngineEdit pile = toEngineEdit(shard, local);
  check(pile.useBrush && pile.brushMode == 2, "a loose shard record makes a terrain pile edit");
  check(near(pile.radius, ShardBrushRadius, 1e-6) && near(pile.amount, 0.0625, 1e-6) && pile.paint[1] == 1.f,
        "a loose shard pile spreads, keeps its volume and paints gravel");
  check(pile.at[0] == local[0] && pile.at[1] == local[1] && pile.at[2] == local[2],
        "a shard pile edit keeps the record anchor");
  BulkEdit grab = shard;
  grab.kind = EditKind::Removed;
  const EngineEdit clear = toEngineEdit(grab, local);
  check(clear.useBrush && clear.brushMode == 1, "a loose shard grab makes a terrain dig edit");
  check(clear.radius == pile.radius && near(clear.amount, pile.amount, 1e-9),
        "a grab removes exactly the pile brush it was given");
  BulkEdit floorDig;
  floorDig.material = Material::StoneShard;
  floorDig.amount = 0.25;
  floorDig.kind = EditKind::Removed;
  const EngineEdit dug = toEngineEdit(floorDig, local, static_cast<float>(DigRadius));
  check(dug.radius == static_cast<float>(DigRadius) && near(dug.amount, 0.25, 1e-9),
        "a ground dig keeps the dig radius even in stone ground");

  const double surface = 100.0, radius = DigRadius;
  const double oneDig = 0.25 / (3.14159265358979323846 * radius * radius);
  const double oldDepth = 2.0, floorDepth = oldDepth + oneDig;
  const double floorHit = surface - oldDepth;
  const float flat = digAmountForFloor(floorHit, surface, floorDepth, radius, 0.25);
  check(near(flat, 0.25, 1e-5), "a dig at the hole floor uses one dig of volume");
  const double sideHit = surface - 1.25;
  const float side = digAmountForFloor(sideHit, surface, floorDepth, radius, 0.9);
  check(side > 0.25f, "a dig part way up the side removes extra ground");
  check(near(sideHit - side / (3.14159265358979323846 * radius * radius), surface - floorDepth, 1e-5),
        "the dig leaves the visible floor at the recorded depth");
  check(digAmountForFloor(NAN, surface, floorDepth, radius, 0.25) == 0.25f,
        "a missing hit height falls back to the plain dig amount");
}

void testRubbleVolumeRoundTrip() {
  using namespace sandbox;
  constexpr double Pi = 3.14159265358979323846;
  check(near(itemVolume(Material::StoneShard), 0.0625, 1e-12), "one cobblestone shard item holds 0.0625 m3");
  check(near(itemVolume(Material::Sand), 0.25, 1e-12) && near(itemVolume(Material::Gravel), 0.25, 1e-12) &&
            near(itemVolume(Material::Water), 0.25, 1e-12),
        "a normal bulk item still holds one 0.25 m3 scoop");
  check(itemCountForVolume(Material::StoneShard, 0.0625) == 1, "a loose shard drop gives one shard item");
  check(itemCountForVolume(Material::StoneShard, 0.25) == 4, "a full stone dig worth of shards gives four items");
  check(itemCountForVolume(Material::Sand, 0.25) == 1 && itemCountForVolume(Material::Sand, 0.0) == 0 &&
            itemCountForVolume(Material::None, 0.25) == 0,
        "normal bulk item counts are unchanged");

  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the rubble volume round trip");
  if (!p.hit.hit) return;
  const D3 n = normalized(d3FromAnchor(p.hit.anchor));
  PlanetAnchor flat = p.hit.anchor;
  flat.height = 0;
  const double surface = world.groundHeight(flat);
  double boundary = 0;
  for (double d = 0.0; d < 300.0; d += 0.25) {
    if (strataAt(world, n, d) != RockType::Sedimentary) {
      boundary = d;
      break;
    }
  }
  check(boundary > 0.0, "a deeper stone stratum exists for the rubble volume check");
  if (!(boundary > 0.0)) return;

  // One deep stone dig: the loose shards it spawns total the volume of the dug hole.
  RayHit deepHit = p.hit;
  deepHit.anchor.nx = n.x;
  deepHit.anchor.ny = n.y;
  deepHit.anchor.nz = n.z;
  deepHit.anchor.height = surface - (boundary - 0.25);
  EditStore store;
  const Material ground = materialForRock(groundRockAt(world, store, deepHit.anchor));
  const double holeVolume = 0.25;
  const HarvestResult dig = harvestBulk(world, store, deepHit, ground, holeVolume);
  check(dig.ok && dig.fromGround && dig.rubble == 4, "the deep dig spawns four shards");
  double spawned = 0;
  for (const BulkEdit& shard : dig.rubbleEdits) spawned += shard.amount;
  check(near(spawned, holeVolume, 1e-9), "the spawned shard pile totals the volume of the dug hole");
  // The dig starts at the simulated hit depth; only the depth it adds is the volume this dig removed.
  const double preDepth = surface - deepHit.anchor.height;
  const double floorDepth = dugDepthAt(world, store, deepHit.anchor, DigRadius);
  check(near(Pi * DigRadius * DigRadius * (floorDepth - preDepth), holeVolume, 1e-9),
        "the hole depth gained and radius hold the same volume as the spawned pile");
  RayHit floorHit = deepHit;
  floorHit.anchor.height = surface - floorDepth;
  const BulkEdit* removed = store.findBulkNear(world, floorHit.anchor, 0.001);
  check(removed != nullptr && removed->kind == EditKind::Removed && near(removed->amount, spawned, 1e-9),
        "the removed ground record and the spawned pile keep the same volume");

  // Grab one shard and throw the item it gave back: both move 0.0625 m3, so the pile does not grow.
  const HarvestResult grab = harvestBulk(world, store, floorHit, ground, holeVolume);
  check(grab.ok && !grab.fromGround && grab.loose, "a grabbed loose shard leaves the hole floor");
  check(grab.drops.size() == 1 && grab.drops[0].material == Material::StoneShard &&
            near(grab.drops[0].amount, ShardItemVolume, 1e-12),
        "one grab returns 0.0625 m3 of stone shard");
  const uint32_t got = grab.drops.empty() ? 0 : itemCountForVolume(grab.drops[0].material, grab.drops[0].amount);
  check(got == 1, "one grabbed shard is one carried item");
  const double thrown = got * itemVolume(Material::StoneShard);
  check(near(thrown, 0.0625, 1e-12), "the shard item holds the 0.0625 m3 the grab returned");

  RayHit put = p.hit;
  put.anchor = offsetGround(world, p.hit.anchor, 4.0, 0.0);
  const PlanetAnchor away = offsetGround(world, p.hit.anchor, 8.0, 0.0);
  const PlayerCapsule elsewhere{ away, 0.35, 1.8 };
  const PlaceResult placed = placeBulk(world, store, put, Material::StoneShard, thrown, elsewhere);
  check(placed.ok && near(placed.edit.amount, 0.0625, 1e-12), "one thrown shard item places 0.0625 m3");
  const float local[3] = {};
  const EngineEdit pile = toEngineEdit(placed.edit, local);
  check(pile.useBrush && near(pile.amount, placed.edit.amount, 1e-6) && near(pile.radius, ShardBrushRadius, 1e-6),
        "the thrown shard pile uses the grabbed piece volume and shard radius");
  const HarvestResult pickUp = harvestBulk(world, store, put, ground, holeVolume);
  check(pickUp.ok && !pickUp.fromGround && !pickUp.loose && pickUp.drops.size() == 1 &&
            near(pickUp.drops[0].amount, 0.0625, 1e-12),
        "picking the thrown shard up returns the same 0.0625 m3");

  // Clear the rest of the rubble and count what the player can throw back.
  uint32_t shardItems = got;
  for (int i = 0; i < 3; i++) {
    const HarvestResult more = harvestBulk(world, store, floorHit, ground, holeVolume);
    check(more.ok && !more.fromGround && more.loose, "each grab takes one more loose shard");
    if (!more.drops.empty()) shardItems += itemCountForVolume(more.drops[0].material, more.drops[0].amount);
  }
  check(shardItems == 4 && store.bulkCount() == 1, "clearing the rubble gives four shard items");
  check(near(shardItems * itemVolume(Material::StoneShard), holeVolume, 1e-12),
        "the cleared shards can be thrown back as exactly the volume of the dug hole");
}

void testBrushDigRecords() {
  using namespace sandbox;
  constexpr double Pi = 3.14159265358979323846;
  AnalyticAdapter world(0);
  const Probe p = findGoodHit(world);
  check(p.hit.hit, "ray hit for the engine brush dig record check");
  if (!p.hit.hit) return;
  PlanetAnchor flat = p.hit.anchor;
  flat.height = 0;
  const double surface = world.groundHeight(flat);

  // Editor-like brush steps at one spot: one removed record follows the floor and keeps the summed volume.
  EditStore store;
  const double radius = DigRadius, lowering = 0.01;
  RayHit hit = p.hit;
  const double startHeight = hit.anchor.height;
  for (int i = 0; i < 6; i++) {
    check(brushDig(world, store, hit, radius, lowering, Material::Sand), "a brush dig step is recorded");
    hit.anchor.height -= lowering;  // the next frame looks at the lowered ground
  }
  check(store.bulkCount() == 1, "brush digs at one spot keep one removed record");
  const BulkEdit* rec = store.findBulkNear(world, hit.anchor, 0.05);
  check(rec != nullptr && rec->kind == EditKind::Removed && rec->material == Material::Sand,
        "the brush dig leaves a removed ground record at the new floor");
  check(near(rec ? rec->amount : 0.0, 6 * lowering * Pi * radius * radius, 1e-9),
        "the brush dig record keeps the removed volume of every step");
  check(near(rec ? rec->anchor.height : 0.0, startHeight - 6 * lowering, 1e-9),
        "the brush dig record floor follows the lowered ground");
  check(near(dugDepthAt(world, store, p.hit.anchor, DigRadius), surface - startHeight + 6 * lowering, 1e-9),
        "the brush dug depth is known from the original surface hit");
  check(store.excavationCount() == 1, "the brush dig also leaves an excavation record");

  // The later sandbox dig starts from the recorded floor, goes one dig deeper, and its brush amount is one dig.
  RayHit floorHit = hit;
  const double oneDig = 0.25 / (Pi * DigRadius * DigRadius);
  const double preDepth = dugDepthAt(world, store, floorHit.anchor, DigRadius);
  const HarvestResult dig = harvestBulk(world, store, floorHit, Material::Sand, 0.25);
  check(dig.ok && dig.fromGround, "a sandbox dig after an engine brush dig succeeds");
  const double floorDepth = dugDepthAt(world, store, floorHit.anchor, DigRadius);
  check(near(floorDepth, preDepth + oneDig, 1e-9), "the sandbox dig goes one dig below the brush-dug floor");
  check(near(digAmountForFloor(floorHit.anchor.height, surface, floorDepth, DigRadius, 0.25), 0.25, 1e-5),
        "the bridge dig amount from the brush-dug floor is one dig");
  PlanetAnchor want = floorHit.anchor;
  want.height -= oneDig;
  const BulkEdit* after = store.findBulkNear(world, want, 0.01);
  check(after != nullptr && after->kind == EditKind::Removed && near(after->anchor.height, want.height, 1e-9),
        "the sandbox dig record sits one dig below the visible brush-dug floor");

  // The brush digging through an older deeper removed record merges it instead of being blocked by the duplicate rule.
  EditStore mergeStore;
  RayHit m = p.hit;
  m.anchor.height = surface - 0.30;
  BulkEdit nearOld;
  nearOld.anchor = m.anchor;
  nearOld.anchor.height = surface - 0.31;
  nearOld.material = Material::Sand;
  nearOld.amount = 0.2;
  nearOld.kind = EditKind::Removed;
  check(mergeStore.addBulk(world, nearOld), "a floor record is stored for the merge check");
  BulkEdit deepOld;
  deepOld.anchor = m.anchor;
  deepOld.anchor.height = surface - 0.65;
  deepOld.material = Material::Sand;
  deepOld.amount = 0.7;
  deepOld.kind = EditKind::Removed;
  check(mergeStore.addBulk(world, deepOld), "an older deeper record is stored for the merge check");
  const double step = 0.33;
  check(brushDig(world, mergeStore, m, radius, step, Material::Sand), "the deep brush dig step is recorded");
  check(mergeStore.bulkCount() == 1, "the brush dig merges the older removed record it reaches");
  const BulkEdit* merged = mergeStore.findBulkNear(world, m.anchor, 0.40);
  check(merged != nullptr && near(merged->anchor.height, surface - 0.64, 1e-9),
        "the merged record holds the deepest brush-dug floor");
  check(merged != nullptr && near(merged->amount, 0.2 + 0.7 + step * Pi * radius * radius, 1e-9),
        "the merged record keeps the removed volume of all merged steps");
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
  testStrataDeterminism();
  testOreHostRules();
  testRadiusInvariance();
  testDensityAndNodeSearch();
  testExcavationStore();
  testGeologyTerrainBridge();
  testDeepStrataRubble();
  testRubbleBridgeEdits();
  testRubbleVolumeRoundTrip();
  testBrushDigRecords();
  std::printf("sandbox tests: %d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
