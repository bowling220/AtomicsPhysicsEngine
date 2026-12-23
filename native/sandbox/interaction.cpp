#include "interaction.h"

#include <cmath>

namespace sandbox {
namespace {

bool finite3(const double v[3]) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }

bool finiteAnchor(const PlanetAnchor& a) {
  return std::isfinite(a.nx) && std::isfinite(a.ny) && std::isfinite(a.nz) && std::isfinite(a.height) &&
         (a.nx * a.nx + a.ny * a.ny + a.nz * a.nz) > 1e-12;
}

bool unit3(double v[3]) {
  const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (!(l > 1e-12) || !std::isfinite(l)) return false;
  v[0] /= l;
  v[1] /= l;
  v[2] /= l;
  return true;
}

double pointSegmentDistance(const double p[3], const double a[3], const double b[3]) {
  const double vx = b[0] - a[0], vy = b[1] - a[1], vz = b[2] - a[2];
  const double wx = p[0] - a[0], wy = p[1] - a[1], wz = p[2] - a[2];
  const double vv = vx * vx + vy * vy + vz * vz;
  double t = vv > 0 ? (wx * vx + wy * vy + wz * vz) / vv : 0.0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const double dx = wx - vx * t, dy = wy - vy * t, dz = wz - vz * t;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

}  // namespace

bool overlapsPlayer(const WorldAdapter& world, const PlayerCapsule& player, const double point[3], double margin) {
  if (!finite3(point)) return false;
  const double radius = player.radius > 0 ? player.radius : 0;
  const double height = player.height > 0 ? player.height : 0;
  const double extra = margin > 0 ? margin : 0;

  double base[3] = {};
  world.planetPoint(player.feet, base[0], base[1], base[2]);
  double up[3] = { player.feet.nx, player.feet.ny, player.feet.nz };
  if (!unit3(up)) return false;
  const double top[3] = { base[0] + up[0] * height, base[1] + up[1] * height, base[2] + up[2] * height };
  return pointSegmentDistance(point, base, top) <= radius + extra;
}

PlaceResult placeBulk(const WorldAdapter& world, EditStore& store, const RayHit& hit, Material material, double amount,
                      const PlayerCapsule& player) {
  PlaceResult r;
  if (!hit.hit || !finiteAnchor(hit.anchor) || !finite3(hit.point) || !finite3(hit.adjacent)) {
    r.error = PlaceError::NoHit;
    return r;
  }
  if (!isBulk(material)) {
    r.error = PlaceError::NotBulkMaterial;
    return r;
  }
  if (!(amount > 0) || !std::isfinite(amount)) {
    r.error = PlaceError::BadAmount;
    return r;
  }
  if (overlapsPlayer(world, player, hit.point, PlaceRadius) ||
      overlapsPlayer(world, player, hit.adjacent, PlaceRadius)) {
    r.error = PlaceError::PlayerOverlap;
    return r;
  }
  if (store.findBulkNear(world, hit.anchor, DuplicateTolerance) != nullptr) {
    r.error = PlaceError::Occupied;
    return r;
  }

  BulkEdit edit;
  edit.anchor = hit.anchor;
  edit.material = material;
  edit.amount = amount;
  edit.kind = EditKind::Deposited;
  if (!store.addBulk(world, edit)) {
    r.error = PlaceError::Occupied;
    return r;
  }
  r.ok = true;
  r.error = PlaceError::None;
  r.edit = edit;
  return r;
}

HarvestResult harvestBulk(const WorldAdapter& world, EditStore& store, const RayHit& hit, Material groundMaterial,
                          double groundAmount) {
  HarvestResult r;
  if (!hit.hit || !finiteAnchor(hit.anchor)) return r;
  r.at = hit.anchor;

  if (const BulkEdit* found = store.findBulkNear(world, hit.anchor, HarvestTolerance)) {
    if (found->kind != EditKind::Deposited) return r;  // already harvested ground
    const BulkEdit edit = *found;
    if (!store.removeBulk(edit.id)) return r;
    r.ok = true;
    r.fromGround = false;
    r.at = edit.anchor;
    r.drops.push_back(Drop{ edit.material, edit.amount });
    return r;
  }

  if (!isBulk(groundMaterial) || !(groundAmount > 0) || !std::isfinite(groundAmount)) return r;
  BulkEdit removed;
  removed.anchor = hit.anchor;
  removed.material = groundMaterial;
  removed.amount = groundAmount;
  removed.kind = EditKind::Removed;
  if (!store.addBulk(world, removed)) return r;
  r.ok = true;
  r.fromGround = true;
  r.drops.push_back(Drop{ groundMaterial, groundAmount });
  return r;
}

}  // namespace sandbox
