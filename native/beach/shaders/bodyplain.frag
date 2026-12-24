#version 460
#extension GL_GOOGLE_include_directive : require
// The loose bodies in one colour each: what they look like for as long as the driver is still working on body.frag.
#define LAND(p)  // nothing here asks what grows
#include "shade.glsl"
layout(location = 0) in vec3 vX;
layout(location = 1) in vec3 vP;
layout(location = 2) in flat int vI;
layout(location = 0) out vec4 o;

void main() {
  px = max(length(dFdx(vP)), length(dFdy(vP))) * pc.g.jit.z;
  Body b = getBody(pc.g.B[pc.b], vI);
  vec3 V = normalize(pc.g.cam - vP), N = normalize(cross(dFdx(vP), dFdy(vP))), alb = vec3(0.30, 0.30, 0.31);
  if (dot(N, V) < 0.0) N = -N;
  if (b.type == ROCK) alb = mix(vec3(0.20, 0.19, 0.18), vec3(0.34, 0.32, 0.29), n3(vX * 3.0 + b.seed));
  else if (b.type == LOG || b.type == STICK || b.type == CRATE) alb = vec3(0.24, 0.17, 0.11);
  else if (b.type == CLUMP) {
    vec4 is = pc.g.RK.d[vI * 12];
    alb = is.w > 0.5 ? vec3(0.05, 0.16, 0.18) : flatColour(is.xyz);
  }
  alb *= 1.0 - 0.45 * clamp(b.wet, 0.0, 1.0);
  float sun = max(dot(N, pc.g.sun), 0.0);
  if (sun > 0.0) sun *= sunVisible(vP.xz, vP.y, vI);
  packLit(N, sun);
  cloudy = cloudLight(vP);
  o = vec4(finish(alb / PI * (sunlight() * sun + ambient() * (0.6 + 0.4 * N.y)), vP), 1.0);
}
