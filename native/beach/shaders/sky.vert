#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) out vec3 vD;

void main() {
  vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2)) * 2.0 - 1.0;
  vec2 q = p - pc.g.jit.xy * 2.0 / pc.g.res.xy;
  vD = pc.g.fwd + pc.g.right * q.x / pc.g.fx - pc.g.up * q.y / pc.g.fy;
  gl_Position = vec4(p, 0.0, 1.0);
}
