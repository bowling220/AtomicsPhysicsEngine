#version 460
#extension GL_GOOGLE_include_directive : require
#include "shade.glsl"
layout(location = 0) in vec3 vD; layout(location = 0) out vec4 o;
// the other body: a ball in the sky with the same ground as when you stand on it. wide: sine of half its width
vec3 toWorld(vec3 v) { return PL.cx * v.x + PL.cn * v.y + PL.cz * v.z; }
// n: the place on it, as a direction from its middle; S: the sun and d: the way you look, t: how far, in widths of the ball, all in its own frame
vec3 ballLook(vec3 n, vec3 S, vec3 d, float t, float angle) {
  float facing = max(-dot(n, d), 0.12), mu = dot(n, S); vec3 w = normalize(toWorld(n)), Sw = toWorld(S);
  if (!LUNA) {                         // the moon
    Earth e = moonAt(true, w, t * angle * RMOON / facing); vec3 g = e.g / RMOON; g -= w * dot(w, g); vec3 N = normalize(w - g); return moonColour(0.0) / PI * (vec3(20.0, 19.4, 18.4) * max(dot(N, Sw), 0.0) * smoothstep(-0.03, 0.02, mu) + 0.10) * mix(0.45, 1.0, PL.dark);
  }
  // the planet: land, sea, snow and clouds out of the same noise as its ground
  const float F[7] = float[](3.0, 6.0, 12.0, 24.0, 118.0, 257.0, 598.0), A[7] = float[](170.667, 85.333, 42.667, 21.333, 28.0, 10.0, 3.0); float foot = t * angle / facing, y = 0.0, o[7];
  for (int k = 0; k < 7; k++) { float s = clamp(1.0 / (F[k] * 3.0 * foot) - 0.6, 0.0, 1.0); o[k] = s > 0.0 ? latNoise(ivec3(0), w * F[k], F[k], OSEED[k]).x * s : 0.0; y += A[k] * o[k]; }
  float high = smoothstep(-0.06, 0.50, 0.85 * o[3] + 0.35 * o[2]) * smoothstep(12.0, 60.0, y), cold = smoothstep(0.80, 0.95, abs(w.y) + 0.10 * o[3]); vec3 land = mix(mix(vec3(0.46, 0.38, 0.25), vec3(0.075, 0.125, 0.040), smoothstep(2.0, 14.0, y)), vec3(0.22, 0.20, 0.17), high); land = mix(land, vec3(0.80), smoothstep(0.55, 0.85, high));
  vec3 sea = mix(vec3(0.010, 0.040, 0.085), vec3(0.030, 0.150, 0.170), smoothstep(-18.0, 0.0, y)), alb = mix(sea, land, smoothstep(-1.0, 1.0, y)); alb = mix(alb, vec3(0.80), cold);
  vec3 c = w + pc.g.drift.xyz; float n0 = 0.5 + 0.42 * latNoise(ivec3(0), c * 14.0, 14.0, OSEED[15]).x + 0.36 * latNoise(ivec3(0), c * 80.0, 80.0, OSEED[16]).x * clamp(1.0 / (240.0 * foot) - 0.6, 0.0, 1.0) + 0.187 * latNoise(ivec3(0), c * 161.0, 161.0, OSEED[17]).x * clamp(1.0 / (480.0 * foot) - 0.6, 0.0, 1.0); alb = mix(alb, vec3(0.78), 0.9 * smoothstep(0.55, 0.85, n0 + 0.35 * pc.g.opt[3].y));
  float day = smoothstep(-0.12, 0.15, mu); vec3 sun = 19.0 * vec3(1.0, 0.93 - 0.35 * (1.0 - smoothstep(0.0, 0.35, mu)), 0.85 - 0.6 * (1.0 - smoothstep(0.0, 0.35, mu))) * max(mu, 0.0), H = normalize(S - d); float glint = pow(max(dot(n, H), 0.0), 90.0) * smoothstep(0.0, -2.0, y) * (1.0 - smoothstep(0.55, 0.85, n0));
  vec3 col = alb / PI * (sun + 1.2 * day) + vec3(1.0, 0.85, 0.65) * 2.5 * glint * day; float haze = pow(1.0 - facing, 2.5); return mix(col, vec3(0.30, 0.62, 1.35) * 2.2 * day, 0.12 + 0.75 * haze);
}
// the other body after it was blown up: CHIPS pieces, each a wedge of the ball, drifting apart and turning, hot inside. The first FALLING of them come down
// behind the horizon (the same times and places in powers.inc, which adds the flash and the shaking)
const int CHIPS = 18, FALLING = 5; const float SPLIT = 1.6;
vec3 chip(int i) { float y = 1.0 - (float(i) + 0.5) * 2.0 / float(CHIPS), a = float(i) * 2.39996 + pc.g.gone.y, c = sqrt(1.0 - y * y); vec3 h = hash3(ivec2(i, int(pc.g.gone.y * 100.0)), 77) - 0.5; return normalize(vec3(c * cos(a), y, c * sin(a)) + 0.55 * h); }
mat3 spun(vec3 u, float a) { float c = cos(a), s = sin(a); vec3 k = u * (1.0 - c); return mat3(k.x * u + vec3(c, s * u.z, -s * u.y), k.y * u + vec3(-s * u.z, c, s * u.x), k.z * u + vec3(s * u.y, -s * u.x, c)); }
vec4 brokenBall(vec3 d, vec3 M, float wide, out vec3 glow) {
  float angle = 2.0 / (pc.g.fy * pc.g.res.y), D = 1.0 / wide, age = pc.g.gone.x, after = max(0.0, age - SPLIT), out_ = 1.9 * (1.0 - exp(-after / 9.0)) + 0.22 * after * exp(-after / 30.0), near_ = 1e9, cover = 0.0, off = length(cross(d, M)) * D; vec3 S = pc.g.day.xyz, col = vec3(0.0); glow = vec3(0.0); bool ahead = dot(d, M) > 0.0;
  float red = smoothstep(0.0, SPLIT, age) * exp(-after / 40.0);
  for (int i = 0; i < CHIPS; i++) {
    vec3 ci = chip(i), h = hash3(ivec2(i, int(pc.g.gone.y * 100.0)), 78); vec3 C = M * D + ci * out_ * (0.5 + 0.9 * h.x); float size = 1.0, s = 0.0;
    if (i < FALLING) { float t0 = 5.0 + 2.0 * float(i), l = 17.0 + 3.0 * float(i); s = (age - t0) / l; if (s >= 1.0) continue; s = clamp(s, 0.0, 1.0); s *= s; float az = pc.g.gone.y * 6.2832 + 2.4 * float(i); vec3 to = vec3(cos(az), -0.12, sin(az)) * 2.2; C = mix(C, to, s); size = mix(1.0, 0.42, smoothstep(0.3, 1.0, s)); }
    vec3 mid = C + ci * 0.6 * size; float along = dot(mid, d), gap = length(mid - d * along), rb = 0.62 * size; if (along <= 0.0) continue;
    if (i < FALLING && s > 0.25) { float hot = smoothstep(0.25, 0.8, s); vec3 tail = normalize(M * D - C); float back = dot(d * along - mid, tail), side = length((d * along - mid) - tail * back); glow += vec3(1.0, 0.38, 0.10) * hot * (2.2 * exp(-pow(gap / (0.8 * size), 2.0)) + 1.6 * exp(-back / (3.5 * size)) * smoothstep(-0.3, 0.2, back) * exp(-pow(side / (0.35 * size + 0.10 * back), 2.0))); }
    if (gap > rb + 2.0 * angle * along) continue; mat3 Q = spun(normalize(h * 2.0 - 1.0), after * (0.03 + 0.10 * h.y) * (i < FALLING ? 3.0 : 1.0)); vec3 o = ((ci * 0.6 * size - mid) * Q) / size + ci * 0.6, v = (d * Q) / size;   // the ray in the frame of this piece, where the ball is whole and of radius one
    float A = dot(v, v), b = dot(o, v), q = b * b - A * (dot(o, o) - 1.0); if (q <= 0.0) continue; q = sqrt(q); float lo = (-b - q) / A, hi = (-b + q) / A, edge = 1e9; vec3 n = vec3(0.0); bool in_ = false;
    for (int j = 0; j < CHIPS && lo < hi; j++) { if (j == i) continue; vec3 m = chip(j) - ci; float k = dot(m, v), c = -dot(m, o); m = normalize(m); if (k > 0.0) hi = min(hi, c / k); else if (c / k > lo) { lo = c / k; n = m; in_ = true; } }
    if (lo >= hi || lo <= 0.0 || lo >= near_) continue; near_ = lo; cover = clamp((hi - lo) * 6.0 / max(angle * lo * 40.0, 0.02), 0.0, 1.0); vec3 p = o + v * lo, Sl = S * Q, dl = normalize(v); float l = length(p);
    for (int j = 0; j < CHIPS; j++) if (j != i) { vec3 m = chip(j) - ci; edge = min(edge, -dot(p, m) / length(m)); }   // how far from where it broke
    if (in_) { float c = 0.6 * n3(p * 6.0 + 20.0) + 0.4 * n3(p * 17.0 + 30.0), heat = red * (1.35 - l) * smoothstep(0.75, 0.35, c + 0.35 * l - 0.25 * red); col = vec3(0.16, 0.13, 0.11) * (0.5 + c) / PI * (18.0 * max(dot(n, Sl), 0.0) + 0.3) + vec3(7.0, 1.9, 0.32) * max(heat, 0.0) * 1.5; }
    else { col = ballLook(normalize(p), Sl, dl, lo, angle); float w = 0.6 * n3(p * 9.0 + 20.0) * 0.06; col += vec3(8.0, 2.3, 0.4) * red * exp(-max(edge - w * 0.2, 0.0) / (0.012 + 0.02 * smoothstep(0.3, SPLIT, age))); }
    if (i < FALLING) col += vec3(6.0, 1.8, 0.3) * smoothstep(0.35, 0.9, s) * (0.4 + 0.8 * n3(p * 5.0 + 20.0));
  }
  if (!ahead) return vec4(col, cover); float burst = after > 0.0 ? exp(-after * 0.9) : 0.0;
  glow += vec3(1.0, 0.85, 0.65) * (burst * 14.0 * exp(-off * off / (1.0 + 10.0 * after)) + (after > 0.0 ? 0.35 * exp(-after / 6.0) * exp(-off / (1.5 + 1.2 * after)) : 0.6 * smoothstep(0.8, SPLIT, age) * exp(-off * 0.8)));
  vec3 u = normalize(cross(M, normalize(vec3(0.3, 1.0, 0.2)))), w = cross(u, M); for (int k = 0; k < 2; k++) { vec2 e = vec2(dot(d, u), dot(d, w)) * D * (k == 0 ? vec2(1.0, 2.6) : vec2(1.0)); float r = length(e), R = k == 0 ? 1.0 + 3.4 * after : 1.0 + 6.0 * after, x = (r - R) / (0.10 + 0.07 * R); if (after > 0.0) glow += (k == 0 ? vec3(0.8, 0.9, 1.2) * 2.4 : vec3(1.0, 0.8, 0.6) * 0.5) * exp(-x * x) * exp(-after / 3.5) * (x < 0.0 ? 1.0 : 0.6); }
  if (after > 0.0 && off < 4.0 + 3.0 * after) for (int k = 0; k < 46; k++) { vec3 h = hash3(ivec2(k, int(pc.g.gone.y * 100.0)), 79); float a = h.x * 6.2832, go = (0.35 + 2.6 * h.y * h.y) * (2.6 * (1.0 - exp(-after / 5.0)) + 0.10 * after); vec2 e = vec2(dot(d, u), dot(d, w)) * D - vec2(cos(a), sin(a)) * go; float r = max(0.02 + 0.06 * h.z * h.z, 1.3 * angle * D), x = dot(e, e) / (r * r); if (x < 6.0) glow += mix(vec3(0.5), vec3(3.0, 1.1, 0.3), exp(-after / 12.0)) * exp(-x) * min(1.0, pow((0.02 + 0.06 * h.z * h.z) / r, 2.0) + 0.15); }
  float haze = 0.30 * (1.0 - exp(-after)) * exp(-after / 60.0) * exp(-off * off / pow(1.2 + out_ * 1.3, 2.0)); col = mix(vec3(0.55, 0.50, 0.45) * haze, col, cover); return vec4(col, max(cover, haze));
}
vec4 otherBall(vec3 d, vec3 M, float wide) {
  float angle = 2.0 / (pc.g.fy * pc.g.res.y), away = length(cross(d, M)); if (dot(d, M) <= 0.0 || away > wide + 2.0 * angle) return vec4(0.0);
  float D = 1.0 / wide, b = dot(d, M) * D, q = max(1.0 - away * away * D * D, 0.0), t = b - sqrt(q), edge = smoothstep(wide + angle, wide - angle, away); return vec4(ballLook(normalize(d * t - M * D), pc.g.day.xyz, d, t, angle), edge);
}
vec3 blueRim(vec3 d, vec3 M, float wide) { float over = length(cross(d, M)) / wide - 1.0; if (over < 0.0 || dot(d, M) < 0.0) return vec3(0.0); vec3 side = normalize(d - M * dot(d, M)); return vec3(0.25, 0.55, 1.30) * 1.6 * exp(-over * 22.0) * smoothstep(-0.5, 0.4, dot(side, pc.g.day.xyz)); }
// a stroke of lightning: a line from the clouds to the ground that turns at random at every size, with branches, and the light it throws on the clouds
float bent(float y, float seed) { float r = 0.0, a = 1.0, f = 3.0; for (int i = 0; i < 6; i++) { float q = y * f + 7.3 * seed, k = floor(q); r += a * (mix(hash3(ivec2(int(k), int(seed) * 8 + i), 91).x, hash3(ivec2(int(k) + 1, int(seed) * 8 + i), 91).x, q - k) - 0.5); a *= 0.52; f *= 2.1; } return r; }
vec3 lightning(vec3 d, float cloud) {
  float flash = pc.g.weather.w, away = pc.g.bolt.w; if (flash <= 0.002 || away <= 0.0) return vec3(0.0); vec2 f = normalize(pc.g.bolt.xy); float ahead = dot(d.xz, f); vec3 glow = vec3(0.65, 0.75, 1.0) * flash * cloud * 0.9 * exp(-2.5 * (1.0 - ahead)) * 0.7; if (ahead < 0.2) return glow;
  float x = dot(d.xz, vec2(-f.y, f.x)) / ahead * away, y = d.y / ahead * away + PL.alt, top = 1550.0, h = y / top; if (h < -0.05 || h > 1.0) return glow;
  float seed = pc.g.bolt.z, thin = 1.6 + away * 1.2 / (pc.g.fy * pc.g.res.y), sum = 0.0; float at = 420.0 * (bent(h, seed) - bent(1.0, seed)), l = abs(x - at); sum += thin / (l + 0.25 * thin) * smoothstep(60.0 * thin, 0.0, l);
  for (int i = 1; i < 5; i++) { vec3 r = hash3(ivec2(i, int(seed)), 93); float h0 = 0.35 + 0.55 * r.x, len = 0.15 + 0.25 * r.y, u = (h0 - h) / len; if (u < 0.0 || u > 1.0) continue; float b = 420.0 * (bent(h0, seed) - bent(1.0, seed)) + (r.z < 0.5 ? -1.0 : 1.0) * u * len * 900.0 + 160.0 * (bent(h, seed + float(i) * 13.0) - bent(h0, seed + float(i) * 13.0)), k = abs(x - b); sum += 0.45 * (1.0 - u) * thin / (k + 0.25 * thin) * smoothstep(40.0 * thin, 0.0, k); }
  return glow + vec3(0.75, 0.82, 1.0) * min(flash * 1.6, 2.0) * sum * 2.2;
}
void main() {
  vec3 d = normalize(vD); if (isUnder()) { px = 1.0; o = vec4(finish(vec3(0.0), pc.g.cam + d * 60.0), 1.0); return; }
  if (MAP == 2) {
    float lit, m = dot(d, pc.g.day.xyz); vec4 k = cloudsSeen(d, 1e7, lit); vec3 T, c = airAlong(d, 1e7, 14, T); float open = 1.0 - k.a;
    vec3 w = PL.cx * d.x + PL.cn * d.y + PL.cz * d.z, g = w * 260.0; ivec3 i = ivec3(floor(g)); vec3 h = hash3(i.xy, i.z + 4000), f = fract(g) - 0.5 - (h.yzx - 0.5) * 0.5; float space = LUNA ? 1.0 : smoothstep(8000.0, 50000.0, PL.alt); if (h.x > mix(0.988, 0.965, space)) c += (1.0 + 7.0 * space) * T * vec3(0.9 + 0.2 * h.y, 1.0, 1.1 - 0.2 * h.y) * 0.9 * pow(h.z, 3.0) * smoothstep(0.22, 0.05, length(f)) * smoothstep(0.35, 0.0, dot(c, vec3(0.4)));
    c += 20.0 * T * (smoothstep(0.99996, 0.99999, m) * 40.0 + 0.02 * pow(max(m, 0.0), 900.0)) * open;
    vec3 M = pc.g.moon.xyz; float mm = dot(d, M), wide = pc.g.moon.w; { vec3 glow = vec3(0.0); bool broken = pc.g.gone.x > 0.0; vec4 b = broken ? brokenBall(d, M, wide, glow) : otherBall(d, M, wide); if (b.a > 0.0) c = mix(c, (LUNA || PL.alt > 12000.0 ? vec3(0.0) : airAlong(d, 1e7, 8, T)) + T * b.rgb, b.a); if (LUNA && !broken) c += blueRim(d, M, wide); if (broken) c += T * glow + vec3(1.0, 0.9, 0.75) * pc.g.gone.z * (0.25 + 1.2 * pow(max(mm, 0.0), 6.0)); }
    c += (LUNA ? 0.0 : 1.0) * T * vec3(0.5, 0.6, 0.8) * 0.10 * pow(max(mm, 0.0), 700.0) * (pc.g.gone.x > 0.0 ? 0.0 : 1.0) * smoothstep(0.1, -0.1, pc.g.day.y);
    c = c * (1.0 - k.a) + k.rgb; vec4 fog = mist(d, 1e7); c += lightning(d, k.a) * (1.0 - 0.6 * fog.a); fog.a *= 1.0 - 0.5 * min(pc.g.weather.w, 1.0); o = vec4(display(mix(c, fog.rgb, fog.a), gl_FragCoord.xy), 1.0); return;
  }
  float m = dot(d, pc.g.sun), l, open = 1.0 - cloudCover(d, l);
  vec3 c = skyFull(d) + sunlight() * (smoothstep(0.99996, 0.99999, m) * 40.0 + 0.02 * pow(max(m, 0.0), 900.0)) * open;
  o = vec4(display(c, gl_FragCoord.xy), 1.0);
}
