#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_control_flow_attributes : require
#include "shade.glsl"
#include "voxball.glsl"
layout(location = 0) in vec3 vD;
layout(location = 0) out vec4 o;

// the other body: a ball in the sky with the same ground as when you stand on it. wide: sine of half its width
vec3 toWorld(vec3 v) { return PL.cx * v.x + PL.cn * v.y + PL.cz * v.z; }

// n: the place on it, as a direction from its middle; S: the sun and d: the way you look, t: how far, in widths of the ball, all
// in its own frame
// which: the body it is
vec3 bodyLook(int which, vec3 n, vec3 S, vec3 d, float t, float angle) {
  float facing = max(-dot(n, d), 0.12), mu = dot(n, S);
  vec3 w = normalize(toWorld(n)), Sw = toWorld(S);
  if (which >= 2) {
    vec3 alb, N, glow;
    voxBall(which, w, Sw, t * angle * VOXR / facing, alb, N, glow);
    float day = smoothstep(-0.15, 0.12, mu), haze = raised(1.0 - facing, 2.5);
    vec3 air = which == 2 ? vec3(0.55, 0.85, 1.25) : vec3(1.10, 0.42, 0.16);
    return mix(alb / PI * (19.0 * max(dot(N, Sw), 0.0) * smoothstep(-0.05, 0.05, mu) + 1.0 * day) + glow, air * 1.8 * day, 0.08 + 0.72 * haze);
  }
  if (which == 1) {  // the moon
    Earth e = moonAt(true, w, t * angle * RMOON / facing);
    vec3 g = e.g / RMOON;
    g -= w * dot(w, g);
    vec3 N = normalize(w - g), Vw = -toWorld(d);
    float mu0 = dot(N, Sw), home = max(dot(N, Vw), 0.0);
    // on its night side the light the planet throws back, strongest at new moon
    return moonColour(0.0) / PI *
           (vec3(20.0, 19.4, 18.4) * max(mu0, 0.0) * dustShine(mu0, dot(N, Vw), dot(Sw, Vw)) * smoothstep(-0.03, 0.02, mu) +
            vec3(0.16, 0.24, 0.36) * (0.25 + 0.75 * home) * smoothstep(-0.2, 0.9, dot(Sw, -Vw)) + 0.02) *
           mix(0.45, 1.0, PL.dark);
  }
  // the planet: land, sea, snow and clouds out of the same noise as its ground
  // the same frequencies as FPLANET in planet.h: 0-3 by ATOMICS_MACRO_GROWTH, 4-6 by ATOMICS_DETAIL_GROWTH
  const float F[7] = float[](3.0 * ATOMICS_MACRO_GROWTH, 6.0 * ATOMICS_MACRO_GROWTH, 12.0 * ATOMICS_MACRO_GROWTH,
                             24.0 * ATOMICS_MACRO_GROWTH, 118.0 * ATOMICS_DETAIL_GROWTH, 257.0 * ATOMICS_DETAIL_GROWTH,
                             598.0 * ATOMICS_DETAIL_GROWTH),
              A[7] = float[](170.667, 85.333, 42.667, 21.333, 28.0, 10.0, 3.0);
  float foot = t * angle / facing, y = 0.0, o[7];
  for (int k = 0; k < 7; k++) {
    float s = clamp(1.0 / (F[k] * 3.0 * foot) - 0.6, 0.0, 1.0);
    o[k] = s > 0.0 ? latNoise(ivec3(0), w * F[k], F[k], OSEED[k]).x * s : 0.0;
    y += A[k] * o[k];
  }
  float high = smoothstep(-0.06, 0.50, 0.85 * o[3] + 0.35 * o[2]) * smoothstep(12.0, 60.0, y),
        cold = smoothstep(0.80, 0.95, abs(w.y) + 0.10 * o[3]);
  vec3 land = mix(mix(vec3(0.46, 0.38, 0.25), vec3(0.075, 0.125, 0.040), smoothstep(2.0, 14.0, y)), vec3(0.22, 0.20, 0.17), high);
  land = mix(land, vec3(0.80), smoothstep(0.55, 0.85, high));
  vec3 sea = mix(vec3(0.010, 0.040, 0.085), vec3(0.030, 0.150, 0.170), smoothstep(-18.0, 0.0, y)),
       alb = mix(sea, land, smoothstep(-1.0, 1.0, y));
  alb = mix(alb, vec3(0.80), cold);
  const float CF[3] = float[](14.0 * ATOMICS_DETAIL_GROWTH, 80.0 * ATOMICS_DETAIL_GROWTH, 161.0 * ATOMICS_DETAIL_GROWTH);
  vec3 c = w + pc.g.drift.xyz;
  float n0 = 0.5 + 0.42 * latNoise(ivec3(0), c * CF[0], CF[0], OSEED[15]).x +
             0.36 * latNoise(ivec3(0), c * CF[1], CF[1], OSEED[16]).x * clamp(1.0 / (3.0 * CF[1] * foot) - 0.6, 0.0, 1.0) +
             0.187 * latNoise(ivec3(0), c * CF[2], CF[2], OSEED[17]).x * clamp(1.0 / (3.0 * CF[2] * foot) - 0.6, 0.0, 1.0);
  alb = mix(alb, vec3(0.78), 0.9 * smoothstep(0.55, 0.85, n0 + 0.35 * pc.g.opt[3].y));
  float day = smoothstep(-0.12, 0.15, mu);
  vec3 sun = 19.0 * vec3(1.0, 0.93 - 0.35 * (1.0 - smoothstep(0.0, 0.35, mu)), 0.85 - 0.6 * (1.0 - smoothstep(0.0, 0.35, mu))) *
             max(mu, 0.0),
       H = normalize(S - d);
  float glint = raised(max(dot(n, H), 0.0), 90.0) * smoothstep(0.0, -2.0, y) * (1.0 - smoothstep(0.55, 0.85, n0));
  vec3 col = alb / PI * (sun + 1.2 * day) + vec3(1.0, 0.85, 0.65) * 2.5 * glint * day;
  float haze = raised(1.0 - facing, 2.5);
  return mix(col, vec3(0.30, 0.62, 1.35) * 2.2 * day, 0.12 + 0.75 * haze);
}

vec3 ballLook(vec3 n, vec3 S, vec3 d, float t, float angle) { return bodyLook(LUNA ? 0 : 1, n, S, d, t, angle); }

#include "doom.glsl"

vec4 otherBall(int which, vec3 d, vec3 M, float wide) {
  float angle = 2.0 / (pc.g.fy * pc.g.res.y), away = length(cross(d, M));
  if (dot(d, M) <= 0.0 || away > wide + 2.0 * angle) return vec4(0.0);
  float D = 1.0 / wide, b = dot(d, M) * D, q = max(1.0 - away * away * D * D, 0.0), t = b - sqrt(q),
        edge = smoothstep(wide + angle, wide - angle, away);
  return vec4(bodyLook(which, normalize(d * t - M * D), pc.g.day.xyz, d, t, angle), edge);
}

vec3 blueRim(vec3 d, vec3 M, float wide) {
  float over = length(cross(d, M)) / wide - 1.0;
  if (over < 0.0 || dot(d, M) < 0.0) return vec3(0.0);
  vec3 side = normalize(d - M * dot(d, M));
  return vec3(0.25, 0.55, 1.30) * 1.6 * exp(-over * 22.0) * smoothstep(-0.5, 0.4, dot(side, pc.g.day.xyz));
}

// a stroke of lightning: a line from the clouds to the ground that turns at random at every size, with branches, and the light it
// throws on the clouds
float bent(float y, float seed) {
  float r = 0.0, a = 1.0, f = 3.0;
  for (int i = 0; i < 6; i++) {
    float q = y * f + 7.3 * seed, k = floor(q);
    r += a * (mix(hash3(ivec2(int(k), int(seed) * 8 + i), 91).x, hash3(ivec2(int(k) + 1, int(seed) * 8 + i), 91).x, q - k) - 0.5);
    a *= 0.52;
    f *= 2.1;
  }
  return r;
}

vec3 lightning(vec3 d, float cloud) {
  float flash = pc.g.weather.w, away = pc.g.bolt.w;
  if (flash <= 0.002 || away <= 0.0) return vec3(0.0);
  vec2 f = normalize(pc.g.bolt.xy);
  float ahead = dot(d.xz, f);
  vec3 glow = vec3(0.65, 0.75, 1.0) * flash * cloud * 0.9 * exp(-2.5 * (1.0 - ahead)) * 0.7;
  if (ahead < 0.2) return glow;
  float x = dot(d.xz, vec2(-f.y, f.x)) / ahead * away, y = d.y / ahead * away + PL.alt, top = 1550.0, h = y / top;
  if (h < -0.05 || h > 1.0) return glow;
  float seed = pc.g.bolt.z, thin = 1.6 + away * 1.2 / (pc.g.fy * pc.g.res.y), sum = 0.0;
  float at = 420.0 * (bent(h, seed) - bent(1.0, seed)), l = abs(x - at);
  sum += thin / (l + 0.25 * thin) * smoothstep(60.0 * thin, 0.0, l);
  for (int i = 1; i < 5; i++) {
    vec3 r = hash3(ivec2(i, int(seed)), 93);
    float h0 = 0.35 + 0.55 * r.x, len = 0.15 + 0.25 * r.y, u = (h0 - h) / len;
    if (u < 0.0 || u > 1.0) continue;
    float b = 420.0 * (bent(h0, seed) - bent(1.0, seed)) + (r.z < 0.5 ? -1.0 : 1.0) * u * len * 900.0 +
              160.0 * (bent(h, seed + float(i) * 13.0) - bent(h0, seed + float(i) * 13.0)),
          k = abs(x - b);
    sum += 0.45 * (1.0 - u) * thin / (k + 0.25 * thin) * smoothstep(40.0 * thin, 0.0, k);
  }
  return glow + vec3(0.75, 0.82, 1.0) * min(flash * 1.6, 2.0) * sum * 2.2;
}

void main() {
  vec3 d = normalize(vD);
  if (isUnder()) {
    px = 1.0;
    o = vec4(finish(vec3(0.0), pc.g.cam + d * 60.0), 1.0);
    return;
  }
  {
    float lit, m = dot(d, pc.g.day.xyz);
    vec4 k = cloudsSeen(d, 1e7, lit);
    vec3 T, c = airAlong(d, 1e7, 14, T);
    float open = 1.0 - k.a;
    vec3 w = PL.cx * d.x + PL.cn * d.y + PL.cz * d.z, g = w * 260.0;
    ivec3 i = ivec3(floor(g));
    vec3 h = hash3(i.xy, i.z + 4000), f = fract(g) - 0.5 - (h.yzx - 0.5) * 0.5;
    float space = AIRLESS ? 1.0 : smoothstep(8000.0, 50000.0, PL.alt);
    if (h.x > mix(0.988, 0.965, space))
      c += (1.0 + 7.0 * space) * T * vec3(0.9 + 0.2 * h.y, 1.0, 1.1 - 0.2 * h.y) * 0.9 * raised(h.z, 3.0) *
           smoothstep(0.22, 0.05, length(f)) * smoothstep(0.35, 0.0, dot(c, vec3(0.4)));
    c += 20.0 * T * (smoothstep(0.99996, 0.99999, m) * 40.0 + 0.02 * raised(max(m, 0.0), 900.0)) * open;
    vec3 M = pc.g.moon.xyz;
    float mm = dot(d, M), wide = pc.g.moon.w;
    {
      vec3 glow = vec3(0.0);
      bool broken = pc.g.gone.x > 0.0;
      vec4 b = broken ? brokenBall(d, M, wide, glow) : vec4(0.0);
      if (b.a > 0.0) c = mix(c, (AIRLESS || PL.alt > 12000.0 ? vec3(0.0) : airAlong(d, 1e7, 8, T)) + T * b.rgb, b.a);
      if (LUNA && !broken) c += blueRim(d, M, wide);
      if (broken) c += T * glow + vec3(1.0, 0.9, 0.75) * pc.g.gone.z * (0.25 + 1.2 * raised(max(mm, 0.0), 6.0));
    }
    // the moon or the planet, and the other worlds
    [[dont_unroll]] for (int i = pc.g.gone.x > 0.0 ? 1 : 0; i < 3; i++) {
      vec4 q = i == 0 ? vec4(M, wide) : PL.worlds[i - 1];
      if (dot(d, q.xyz) <= 0.0) continue;
      vec4 b = otherBall(i == 0 ? (LUNA ? 0 : 1) : PL.voxOn[i], d, q.xyz, q.w);
      if (b.a > 0.0) c = mix(c, (AIRLESS || PL.alt > 12000.0 ? vec3(0.0) : airAlong(d, 1e7, 8, T)) + T * b.rgb, b.a);
    }
    if (PL.falls.w == 2) {
      // northern lights over Rime: curtains that wander, green below and violet above
      float night = smoothstep(0.05, -0.12, pc.g.day.y) * smoothstep(0.02, 0.22, d.y) * smoothstep(9000.0, 5000.0, PL.alt);
      if (night > 0.0) {
        vec2 q = d.xz / (d.y + 0.12);
        float s = pc.g.time * 0.03, sum = 0.0, hue = 0.0;
        for (int i = 0; i < 3; i++) {
          vec2 u = q * (0.55 + 0.25 * float(i)) + vec2(3.0 * float(i), s);
          float bend_ = 1.6 * vnoise(u * 0.8 + s) + 0.6 * vnoise(u * 2.3 - s), l = abs(fract(u.x * 0.45 + 0.35 * bend_) - 0.5),
                rays_ = 0.55 + 0.45 * vnoise(vec2(u.x * 14.0 + bend_ * 9.0, u.y * 0.6 + 4.0 * s)), a = smoothstep(0.16, 0.0, l) * rays_;
          sum += a * smoothstep(0.35, 0.65, vnoise(u * 0.5 + 9.0));
          hue += a * l * 6.0;
        }
        c += night * T * sum * mix(vec3(0.05, 0.62, 0.28), vec3(0.34, 0.12, 0.52), clamp(hue + 0.5 * d.y, 0.0, 1.0)) * 0.75;
      }
    }
    c += (LUNA ? 0.0 : 1.0) * T * vec3(0.5, 0.6, 0.8) * 0.10 * raised(max(mm, 0.0), 700.0) * (pc.g.gone.x > 0.0 ? 0.0 : 1.0) *
         smoothstep(0.1, -0.1, pc.g.day.y);
    c = c * (1.0 - k.a) + k.rgb;
    vec4 fog = mist(d, 1e7);
    c += lightning(d, k.a) * (1.0 - 0.6 * fog.a);
    fog.a *= 1.0 - 0.5 * min(pc.g.weather.w, 1.0);
    o = vec4(display(mix(c, fog.rgb, fog.a), gl_FragCoord.xy), 1.0);
    return;
  }
}
