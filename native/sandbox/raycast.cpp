#include "raycast.h"

#include <algorithm>
#include <cmath>

namespace sandbox {
namespace {

constexpr double MinRayStep = 0.02;   // metres
constexpr double MaxRayStep = 2.0;    // metres
constexpr int MaxRaySteps = 4096;
constexpr int RefineSteps = 48;
constexpr double NormalProbe = 0.25;  // metres each side of the hit for the ground slope

double len3(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

bool unit3(double v[3]) {
  const double l = len3(v);
  if (!(l > 1e-12) || !std::isfinite(l)) return false;
  v[0] /= l;
  v[1] /= l;
  v[2] /= l;
  return true;
}

PlanetAnchor anchorOf(double radius, const double p[3]) {
  const double r = len3(p);
  PlanetAnchor a;
  if (!(r > 1e-12) || !std::isfinite(r)) return a;
  a.nx = p[0] / r;
  a.ny = p[1] / r;
  a.nz = p[2] / r;
  a.height = r - radius;
  return a;
}

}  // namespace

RayHit raycastGround(const WorldAdapter& world, const PlanetAnchor& origin, const double dir[3],
                     double maxDistance) {
  RayHit hit;
  const double radius = world.radius();
  if (!(radius > 0) || !std::isfinite(radius) || !(maxDistance > 0) || !std::isfinite(maxDistance)) return hit;

  double d[3] = { dir[0], dir[1], dir[2] };
  if (!unit3(d)) return hit;

  double o[3] = {};
  world.planetPoint(origin, o[0], o[1], o[2]);

  // Height of the ray point over the ground at distance t along the ray (positive = above ground).
  auto clearance = [&](double t) {
    double p[3] = { o[0] + d[0] * t, o[1] + d[1] * t, o[2] + d[2] * t };
    const PlanetAnchor a = anchorOf(radius, p);
    if (!std::isfinite(a.height)) return -1e300;
    const double h = world.groundHeight(PlanetAnchor{ a.nx, a.ny, a.nz, 0 });
    return a.height - h;
  };

  double c = clearance(0);
  if (!(c > 0) || !std::isfinite(c)) return hit;  // start on or below the ground

  double tLo = 0, tHi = 0, t = 0;
  bool bracketed = false;
  for (int i = 0; i < MaxRaySteps && t < maxDistance; i++) {
    const double step = std::clamp(0.5 * c, MinRayStep, MaxRayStep);
    const double next = std::min(t + step, maxDistance);
    const double cn = clearance(next);
    if (!std::isfinite(cn)) return hit;
    if (cn <= 0) {
      tLo = t;
      tHi = next;
      bracketed = true;
      break;
    }
    t = next;
    c = cn;
  }
  if (!bracketed) return hit;

  for (int i = 0; i < RefineSteps; i++) {
    const double mid = 0.5 * (tLo + tHi);
    if (clearance(mid) > 0)
      tLo = mid;
    else
      tHi = mid;
  }
  const double th = 0.5 * (tLo + tHi);
  double p[3] = { o[0] + d[0] * th, o[1] + d[1] * th, o[2] + d[2] * th };
  const PlanetAnchor a = anchorOf(radius, p);
  const double ground = world.groundHeight(PlanetAnchor{ a.nx, a.ny, a.nz, 0 });

  hit.hit = true;
  hit.distance = th;
  hit.point[0] = p[0];
  hit.point[1] = p[1];
  hit.point[2] = p[2];
  hit.anchor = PlanetAnchor{ a.nx, a.ny, a.nz, ground };

  // Surface normal: radial direction plus the ground slope along the two level axes.
  double cx[3] = {}, cz[3] = {};
  world.axesAt(hit.anchor, cx, cz);
  auto groundAt = [&](double ax, double az) {
    double q[3] = { a.nx + (cx[0] * ax + cz[0] * az) / radius, a.ny + (cx[1] * ax + cz[1] * az) / radius,
                    a.nz + (cx[2] * ax + cz[2] * az) / radius };
    unit3(q);
    return world.groundHeight(PlanetAnchor{ q[0], q[1], q[2], 0 });
  };
  const double sx = (groundAt(NormalProbe, 0) - groundAt(-NormalProbe, 0)) / (2 * NormalProbe);
  const double sz = (groundAt(0, NormalProbe) - groundAt(0, -NormalProbe)) / (2 * NormalProbe);
  double n[3] = { a.nx - cx[0] * sx - cz[0] * sz, a.ny - cx[1] * sx - cz[1] * sz, a.nz - cx[2] * sx - cz[2] * sz };
  unit3(n);
  hit.normal[0] = n[0];
  hit.normal[1] = n[1];
  hit.normal[2] = n[2];
  hit.adjacent[0] = p[0] + n[0] * AdjacentStep;
  hit.adjacent[1] = p[1] + n[1] * AdjacentStep;
  hit.adjacent[2] = p[2] + n[2] * AdjacentStep;
  return hit;
}

}  // namespace sandbox
