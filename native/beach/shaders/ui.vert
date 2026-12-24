#version 460
#extension GL_GOOGLE_include_directive : require
// The editor's panels and letters: corners made by ui.h, already in clip space: (x, y, u, v), colour.
#include "common.glsl"
layout(location = 0) out vec2 vT;
layout(location = 1) out vec4 vC;

void main() {
  vec4 a = pc.g.UIV.d[2 * gl_VertexIndex];
  vC = pc.g.UIV.d[2 * gl_VertexIndex + 1];
  vT = a.zw * vec2(2048.0, 1024.0);
  gl_Position = vec4(a.xy, 1.0, 1.0);
}
