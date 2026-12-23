// Placeholder: a box for every kind. See gear_family.glsl for what every family must have.
void kindBounds(int kind, float pose, out vec3 low, out vec3 high) {
  low = vec3(-0.3, 0.0, -0.3);
  high = vec3(0.3, 0.6, 0.3);
}

#ifndef GEAR_BOXES
bool kindCentred(int kind) { return false; }

void kindBegin(int kind, float glow) {}

bool kindThin(int kind) { return false; }

bool kindFlame(int made) { return false; }

float kindDist(int kind, vec3 p, float seed, float pose) {
  gearNear = 1e3;
  gearAdd(boxTo(p - vec3(0.0, 0.3, 0.0), vec3(0.28), 0.02), GEAR_CLOTH);
  return gearNear;
}

GearLook kindLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
  GearLook g = GearLook(vec3(0.3), 0.8, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
  return g;
}

vec3 kindFlat(int made, int kind, float seed) { return vec3(0.3); }

void kindGlow(int kind, float glow, inout GearLook g) {}
#endif
