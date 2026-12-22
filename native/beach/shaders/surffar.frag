#version 460
#extension GL_GOOGLE_include_directive : require
// The land and the sea farther away than surface.frag looks closely at anything. It draws the far rings of the mesh, and all of
// them while the driver is still working on surface.frag, which takes it minutes after an update.
#define LAND(p)  // asked for once, in main
#include "shade.glsl"
layout(location = 0) in vec2 vP;
layout(location = 1) in vec2 vR;
layout(location = 0) out vec4 o;
#include "planetfar.glsl"

void main() {
  vec2 ax = dFdx(vR), ay = dFdy(vR);
  px = max(sqrt(abs(ax.x * ay.y - ax.y * ay.x)), 0.35 * max(length(ax), length(ay))) * pc.g.jit.z;
  footG = max(px, DX);
  earthHere(vP);
  iceClear = -1.0;
  vec3 at, c = planetFar(vP, at);
  o = vec4(finish(c, at), 1.0 - 0.07 * max(iceClear, 0.0));  // how clear the ice is, for what it mirrors (upscale.comp)
}
