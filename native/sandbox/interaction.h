// Harvest and place bulk terrain materials and water in the headless sandbox.
// There are no cubes. Placing stores a bulk edit at the hit anchor; harvesting a placed edit returns its material.
// If no placed edit is present, harvesting untouched ground returns drops of the chosen ground material and leaves a
// removed bulk record.
#pragma once

#include <cstdint>
#include <vector>

#include "adapter.h"
#include "edit_store.h"
#include "material.h"
#include "raycast.h"

namespace sandbox {

constexpr double PlaceRadius = 0.25;       // metres; placed bulk clump size checked against the player capsule
constexpr double HarvestTolerance = 0.05;  // metres; how near the hit a placed bulk record is found

// A vertical capsule around the player, measured along the radial planet up direction.
struct PlayerCapsule {
  PlanetAnchor feet;      // bottom centre: unit direction + height over sea
  double radius = 0.35;   // metres
  double height = 1.8;    // metres along the planet up direction
};

struct Drop {
  Material material = Material::None;
  double amount = 0;  // cubic metres for bulk materials
};

enum class PlaceError : uint8_t {
  None = 0,
  NoHit,
  NotBulkMaterial,
  BadAmount,
  PlayerOverlap,
  Occupied,
};

struct PlaceResult {
  bool ok = false;
  PlaceError error = PlaceError::NoHit;
  BulkEdit edit;
};

struct HarvestResult {
  bool ok = false;
  bool fromGround = false;  // true: untouched ground; false: removed a placed bulk record
  PlanetAnchor at;
  std::vector<Drop> drops;
};

// True if point lies inside or within margin of the player capsule.
bool overlapsPlayer(const WorldAdapter& world, const PlayerCapsule& player, const double point[3], double margin = 0.0);

// Places bulk material at the hit ground anchor. Rejects a point in or near the player capsule (checked at the hit point
// and the adjacent point) and an occupied anchor. On success edit is stored and returned in the result.
PlaceResult placeBulk(const WorldAdapter& world, EditStore& store, const RayHit& hit, Material material, double amount,
                      const PlayerCapsule& player);

// Harvests at the hit ground anchor. A placed (deposited) bulk record near the hit is removed and returned as one drop
// of its material and amount. Otherwise, if groundMaterial is bulk and groundAmount is positive, one drop of the ground
// material is returned and a removed record is kept at the hit. Returns ok = false if there is nothing to harvest.
HarvestResult harvestBulk(const WorldAdapter& world, EditStore& store, const RayHit& hit, Material groundMaterial,
                          double groundAmount = 0.25);

}  // namespace sandbox
