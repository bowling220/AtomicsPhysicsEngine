// Raycast against the sandbox ground surface on the round planet.
// All positions and distances are metric and double precision. Nothing here uses chunks or integer cell coordinates.
#pragma once

#include "adapter.h"

namespace sandbox {

// A point this far along the surface normal from the hit: adjacent probe point (metres).
constexpr double AdjacentStep = 0.5;

struct RayHit {
  bool hit = false;
  PlanetAnchor anchor;      // ground point: unit direction from the globe middle + ground height over sea
  double point[3] = {};     // the hit point in planet space, metres from the globe middle
  double normal[3] = {};    // unit outward surface normal: radial direction plus the ground slope
  double distance = 0;      // metres from the ray start along the ray
  double adjacent[3] = {};  // point + normal * AdjacentStep: just outside the hit surface
};

// Walks a ray in metres through planet space from origin's planetPoint along dir (normalized inside).
// origin.height must be above the ground. maxDistance is in metres.
// Returns hit = false if the ray does not reach the ground or starts on or below it.
RayHit raycastGround(const WorldAdapter& world, const PlanetAnchor& origin, const double dir[3],
                     double maxDistance = 32.0);

}  // namespace sandbox
