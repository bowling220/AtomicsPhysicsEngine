#version 460
#extension GL_GOOGLE_include_directive : require
// Flames, sparks and smoke. A flame is a tongue with a torn edge: hottest low in the middle, redder and thinner towards the tip,
// a little blue at its foot.
#include "shade.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) in vec3 vP;
layout(location = 2) in flat vec4 vA;
layout(location = 0) out vec4 o;

vec3 glowOf(float t) {
  return vec3(2.9 * smoothstep(0.0, 0.50, t), 1.15 * smoothstep(0.12, 1.0, t) * smoothstep(0.0, 0.6, t),
              0.26 * smoothstep(0.55, 1.15, t));
}

void main() {
  cloudy = 1.0;
  px = 0.05;
  float t = mod(pc.g.time, 600.0);
  if (vA.x > 1.5) {
    float l = dot(vQ, vQ);
    if (l > 1.0) discard;
    vec2 u = vQ * (1.2 + 0.9 * vA.z) + vA.y * 19.0;
    float n = 0.55 * vnoise(u * 1.5 + vec2(0.0, -0.35 * t)) + 0.30 * vnoise(u * 3.4 + vec2(0.0, -0.5 * t)) +
              0.15 * vnoise(u * 7.7),
          a = smoothstep(0.30, 0.75, n + 0.30 * (1.0 - l) - 0.18) * (1.0 - l) * (1.0 - l) * smoothstep(0.0, 0.10, vA.z) *
              pow(1.0 - vA.z, 1.4) * vA.w;
    if (a < 0.004) discard;
    float mu = max(dot(normalize(vP - pc.g.cam), pc.g.sun), 0.0);
    vec3 c = mix(vec3(0.10, 0.095, 0.09), vec3(0.34, 0.34, 0.35), smoothstep(0.05, 0.5, vA.z)) / PI *
             (sunlight() * (0.45 + 1.1 * mu * mu * mu) + ambient() * 1.3);
    c += vec3(0.75, 0.22, 0.05) * exp(-7.0 * vA.z) * 0.8;
    o = vec4(finish(c, vP), min(a, 0.8));
    return;
  }
  if (vA.x > 0.5) {
    float l = length(vQ);
    o = vec4(finish(mix(vec3(9.0, 4.2, 1.0), vec3(5.0, 1.0, 0.12), vA.z), vP),
             smoothstep(1.0, 0.35, l) * smoothstep(1.0, 0.7, vA.z));
    if (o.a < 0.01) discard;
    return;
  }
  float y = vQ.y, s = vA.y, big = clamp(vA.w, 0.15, 2.5), n1 = vnoise(vec2(vQ.x * 1.3 + s * 17.0, y * 1.9 - t * 2.3 + s * 5.0)),
        n2 = vnoise(vec2(vQ.x * 2.9 + s * 7.0, y * 4.3 - t * 4.6)), n3_ = vnoise(vec2(vQ.x * 6.5 + s * 3.0, y * 9.5 - t * 8.2));
  float x = vQ.x + (n1 - 0.5) * 1.15 * y, w = 0.60 * pow(max(1.0 - y, 0.0), 0.75) * smoothstep(-0.10, 0.22, y) + 0.03,
        d = abs(x) / w + (n2 - 0.5) * 1.25 * smoothstep(0.1, 0.7, y) + (n3_ - 0.5) * 0.55 * smoothstep(0.1, 0.9, y);
  float a = smoothstep(1.05, 0.15, d), hot = a * (1.10 - 0.80 * y) + 0.22 * (n2 - 0.5) * a;
  a *= smoothstep(1.0, 0.70, y) * smoothstep(0.0, 0.06, y) * smoothstep(1.0, 0.8, abs(vQ.x)) *
       (1.0 - 0.6 * smoothstep(0.6, 1.0, vA.z));
  if (a < 0.01) discard;
  vec3 c = glowOf(hot) * (1.0 + 0.7 * hot * hot) + vec3(0.05, 0.18, 0.9) * smoothstep(0.16, 0.02, y) * a * 0.5;
  o = vec4(finish(c, vP), a * (0.22 + 0.55 * smoothstep(0.10, 0.80, hot)));
}
