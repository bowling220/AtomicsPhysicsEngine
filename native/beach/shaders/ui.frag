#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "craft.glsl"
layout(location = 0) in vec2 vT;
layout(location = 1) in vec4 vC;
layout(location = 0) out vec4 o;

// a picture of the crafting screen: the smaller one whose dots are still finer than those of the screen, four looks into it. The
// pictures lie side by side, two widths of the letters' sheet from one to the next
vec4 picture(vec2 t, vec2 one) {
  int which = clamp(int(floor(t.x / 4096.0)) - 1, 0, CRAFT_MANY - 1);
  vec2 at = vec2(t.x - 4096.0 * float(which + 1), t.y * 2.0) / 2048.0 * float(CRAFT_SIDE);
  float many = max(one.x, one.y);  // dots of the largest picture in one of the screen
  int m = many < 2.0 ? 0 : many < 4.0 ? 1 : many < 8.0 ? 2 : 3, side = CRAFT_SIDE >> m,
      from = CRAFT_AT + which * CRAFT_ONE + craftLevel(m);
  at /= float(1 << m);
  one *= 0.25 / float(1 << m);
  vec4 sum = vec4(0.0);
  for (int i = 0; i < 4; i++) {
    vec2 p = at + one * vec2(i & 1, i >> 1) * 2.0 - one - 0.5;
    ivec2 c = ivec2(floor(p));
    vec2 f = p - vec2(c);
    for (int j = 0; j < 4; j++) {
      ivec2 q = c + ivec2(j & 1, j >> 1);
      if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, ivec2(side)))) continue;
      vec4 v = unpackUnorm4x8(pc.g.CAVE.d[from + q.x + side * q.y]);
      sum += vec4(v.rgb * v.a, v.a) * ((j & 1) == 1 ? f.x : 1.0 - f.x) * (j > 1 ? f.y : 1.0 - f.y);
    }
  }
  return vec4(sum.rgb / max(sum.a, 1e-4), 0.25 * sum.a);
}

void main() {
  vec2 step_ = vec2(abs(dFdx(vT.x)), abs(dFdy(vT.y)) * 2.0) / 2048.0 * float(CRAFT_SIDE);
  if (vT.x < 0.0) {  // the board, dot for dot
    int wide = int(pc.g.CAVE.d[CRAFT_BOARD]);
    ivec2 a = ivec2(floor(vec2(-1.0 - vT.x, vT.y)));
    vec4 v = unpackUnorm4x8(pc.g.CAVE.d[CRAFT_BOARD + 1 + clamp(a.x, 0, wide - 1) + wide * max(a.y, 0)]);
    o = vec4(min(v.rgb * vC.rgb, vec3(1.0)), v.a * vC.a);
    return;
  }
  if (vT.x >= 4096.0) {
    vec4 v = picture(vT, step_);
    // less than no red: without its colours
    o = vC.r < 0.0 ? vec4(vec3(dot(v.rgb, vec3(0.3, 0.59, 0.11))) * -vC.r, v.a * vC.a) : vec4(min(v.rgb * vC.rgb, vec3(1.0)), v.a * vC.a);
    return;
  }
  ivec2 t = clamp(ivec2(floor(vT)), ivec2(0), ivec2(2047, 1023));
  int i = t.y * 2048 + t.x;
  o = vec4(vC.rgb, vC.a * float(pc.g.FONT.d[i >> 2] >> (8 * (i & 3)) & 255u) / 255.0);
}
