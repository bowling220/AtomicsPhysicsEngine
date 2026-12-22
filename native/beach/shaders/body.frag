#version 460
#extension GL_GOOGLE_include_directive : require
#define SOIL_PIECES true  // the pieces that earth is made of, also where it lies on things
#define LAND(p)  // asked for once, in main
#include "shade.glsl"
layout(location = 0) in vec3 vX;
layout(location = 1) in vec3 vP;
layout(location = 2) in flat int vI;
layout(location = 3) in vec3 vN;
layout(location = 4) in vec2 vT;
layout(location = 5) in flat int vM;
layout(location = 0) out vec4 o;

void main() {
  px = max(length(dFdx(vP)), length(dFdy(vP))) * pc.g.jit.z;
  Body b = getBody(pc.g.B[pc.b], vI);
  vec3 x = vX / gauge(b, vX).w;
  if (vM > 0) {
    x = vX;
    propOn = vM;
    propN = vN;
    propT = vT;
  }
  float rim = edgeOf(vP.xz);
  if (rim < 1.6 || vP.y - PL.sea > 2.4) {
    eFine = rim < 1.6;  // far enough inside the window only what grows there is wanted, not the height
    earthHere(vP.xz);
  }
  float depth = 0.0;
  if (isUnder()) {
    vec4 s = sandAt(vP.xz);
    depth = max(0.0, s.x + waterAt(vP.xz, s.x).x - vP.y);
  }
  // chosen in the editor
  cloudy = cloudLight(vP);
  vec3 c = bodyLit(b, vI, x, vP, normalize(pc.g.cam - vP), depth);
  if (pc.g.ctl.w > 0.5 && vI == int(pc.g.ST.d[2].z) - 1) c = c * 0.8 + ambient() * vec3(0.02, 0.10, 0.20);
  o = vec4(finish(c, vP), vI == int(pc.g.ST.d[2].x) - 1 ? 0.5 : 1.0);
}
