#version 460
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) in flat int vKind;
layout(location = 2) in flat float vA;
layout(location = 0) out vec4 o;

void main() {
  // thin, leaning out, with a spike in the middle
  float a = vA, q = dot(vQ, vQ);
  if (vKind == 0) a *= (1.0 - vQ.x * vQ.x) * (1.0 - vQ.y * vQ.y);
  else if (vKind == 1) a *= smoothstep(1.0, 0.3, q);
  else {
    float lean = abs(vQ.x) - 0.35 - 0.45 * max(vQ.y, 0.0) * 0.8;
    a *= max(smoothstep(0.22, 0.0, abs(lean)), 0.6 * smoothstep(0.2, 0.0, abs(vQ.x))) * smoothstep(1.0, 0.2, abs(vQ.y));
  }
  if (a < 0.004) {
    discard;
    return;
  }
  vec3 col = (vKind == 1 ? 0.95 : 0.80) / PI * (ambient() + 0.5 * sunlight() * max(pc.g.sun.y, 0.0)) * (vKind == 0 ? 1.25 : 1.0);
  if (PL.falls.w == 3) col *= vec3(0.30, 0.26, 0.24);  // ash
  o = vec4(display(col, gl_FragCoord.xy), a);
}
