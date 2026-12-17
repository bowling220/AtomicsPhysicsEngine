#version 460
#extension GL_GOOGLE_include_directive : require
#include "shade.glsl"
layout(location = 0) in vec3 vD; layout(location = 0) out vec4 o;
void main() {
  vec3 d = normalize(vD); if (isUnder()) { px = 1.0; o = vec4(finish(vec3(0.0), pc.g.cam + d * 60.0), 1.0); return; }
  if (MAP == 2) {
    float lit, m = dot(d, pc.g.day.xyz); vec4 k = cloudsSeen(d, 1e7, lit); vec3 T, c = airAlong(d, 1e7, 14, T); float open = 1.0 - k.a;
    vec3 w = PL.cx * d.x + PL.cn * d.y + PL.cz * d.z, g = w * 260.0; ivec3 i = ivec3(floor(g)); vec3 h = hash3(i.xy, i.z + 4000), f = fract(g) - 0.5 - (h.yzx - 0.5) * 0.5; if (h.x > 0.988) c += T * vec3(0.9 + 0.2 * h.y, 1.0, 1.1 - 0.2 * h.y) * 0.9 * pow(h.z, 3.0) * smoothstep(0.22, 0.05, length(f)) * smoothstep(0.35, 0.0, dot(c, vec3(0.4)));
    c += 20.0 * T * (smoothstep(0.99996, 0.99999, m) * 40.0 + 0.02 * pow(max(m, 0.0), 900.0)) * open;
    vec3 M = pc.g.moon.xyz; float mm = dot(d, M); if (mm > 0.9990) {   // the moon: a lit ball with darker plains, larger than life as it looks near the horizon
      vec3 a = normalize(cross(vec3(0.0, 1.0, 0.0), M)), b = cross(M, a); vec2 q = vec2(dot(d, a), dot(d, b)) / 0.0150; float r = dot(q, q), e = fwidth(q.x) * 2.0; if (r < 1.0 + e) { vec3 n = normalize(a * q.x + b * q.y - M * sqrt(max(1.0 - r, 0.0))); float plains = smoothstep(0.35, 0.7, 0.6 * vnoise(q * 1.9 + 3.0) + 0.4 * vnoise(q * 5.1)), in_ = smoothstep(1.0 + e, 1.0 - e, r); c = mix(c, c + T * vec3(0.95, 0.96, 1.0) * (1.0 - 0.45 * plains) * (0.85 + 0.15 * vnoise(q * 17.0)) * (0.55 + 0.45 * max(dot(n, pc.g.day.xyz), 0.0)) * 0.9, in_ * open); } }
    c += T * vec3(0.5, 0.6, 0.8) * 0.10 * pow(max(mm, 0.0), 700.0) * smoothstep(0.1, -0.1, pc.g.day.y);
    c = c * (1.0 - k.a) + k.rgb; vec4 fog = mist(d, 1e7); o = vec4(display(mix(c, fog.rgb, fog.a), gl_FragCoord.xy), 1.0); return;
  }
  float m = dot(d, pc.g.sun), l, open = 1.0 - cloudCover(d, l);
  vec3 c = skyFull(d) + sunlight() * (smoothstep(0.99996, 0.99999, m) * 40.0 + 0.02 * pow(max(m, 0.0), 900.0)) * open;
  o = vec4(display(c, gl_FragCoord.xy), 1.0);
}
