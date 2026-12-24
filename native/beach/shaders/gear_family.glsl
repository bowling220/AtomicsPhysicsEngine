// Whose formulas gearwalk.glsl walks: every FAMILY is a pipeline of its own, so that the card has to carry only these. Kinds are
// numbered by family: 0 to 99 gear.glsl and life.glsl, 100 to 199 build.glsl, 200 to 299 metal.glsl, 300 to 399 beast.glsl, 400 to 499 home.glsl.
int kindFamily(int kind) { return kind / 100; }

#include "gear.glsl"  // GearLook, gearAdd, gearPart, gearFine and the like serve all families
#if FAMILY == 0
#include "life.glsl"

void kindBounds(int kind, float pose, out vec3 low, out vec3 high) {
  if (kind < LIFE_KNIFE) {
    vec3 b = gearHalf(kind);
    low = vec3(-b.x, 0.0, -b.z);
    high = vec3(b.x, 2.0 * b.y, b.z);
  } else lifeBounds(kind, pose, low, high);
}

#ifndef GEAR_BOXES
bool kindCentred(int kind) { return kind >= LIFE_KNIFE && lifeCentred(kind); }

void kindBegin(int kind, float glow) { lifeGlow = kind == LIFE_TORCH ? clamp(glow, 0.0, 1.0) : 1.0; }

bool kindThin(int kind) { return kind == LIFE_REEDS; }  // thin stems in a wide box

bool kindFlame(int made) { return made == LIFE_FLAME; }

float kindDist(int kind, vec3 p, float seed, float pose) {
  return kind < LIFE_KNIFE ? gearDist(kind, p, seed) : lifeDist(kind, p, seed, pose);
}

GearLook kindLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
  if (kind < LIFE_KNIFE) return gearLook(kind, p, n, seed, foot);
  return lifeLook(kind, p, n, seed, foot, pose);
}

vec3 kindFlat(int made, int kind, float seed) { return lifeFlat(made, kind, seed); }

// embers die with the fire; meat hot from it glows a little
void kindGlow(int kind, float glow, inout GearLook g) {
  if (kind == LIFE_FIRE) g.glow *= clamp(glow, 0.0, 1.0);
  if (kind == LIFE_MEAT) g.glow += g.alb * vec3(1.4, 0.5, 0.12) * clamp(glow, 0.0, 1.0);
}
#endif
#elif FAMILY == 1
#include "build.glsl"
#elif FAMILY == 2
#include "metal.glsl"
#elif FAMILY == 3
#include "beast.glsl"
#else
#include "home.glsl"
#endif
