#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vT;
layout(location = 1) in vec4 vC;
layout(location = 0) out vec4 o;

void main() {
  ivec2 t = clamp(ivec2(floor(vT)), ivec2(0), ivec2(2047, 1023));
  int i = t.y * 2048 + t.x;
  o = vec4(vC.rgb, vC.a * float(pc.g.FONT.d[i >> 2] >> (8 * (i & 3)) & 255u) / 255.0);
}
