#version 460
#extension GL_GOOGLE_include_directive : require
// Fire, shock waves, beams, black holes, tornadoes and the skins of gravity fields, out of noise and geometry. The kinds are
// numbered as in powers.inc.
#include "shade.glsl"
#include "gas.glsl"
#include "blast.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) in vec3 vP;
layout(location = 2) in flat int vI;
layout(location = 0) out vec4 o;

float puff(vec3 p) { return 0.58 * n3(p + 40.0) + 0.28 * n3(p * 2.3 + 45.0) + 0.14 * n3(p * 5.1 + 49.0); }

bool buried(vec3 p) { return inWin(p.xz) && p.y < floorAt(p.xz).x; }

vec3 fire(float t) {
  return vec3(5.0 * smoothstep(0.0, 0.35, t), 3.2 * smoothstep(0.15, 0.75, t), 2.0 * smoothstep(0.55, 1.0, t));
}

// what the effect looks like at this pixel, and where it is. The haze and the display curve come at the end, once for all kinds
vec4 seen_ = vec4(0.0);
vec3 seenAt;

void show(vec3 c, float a, vec3 P) {
  seen_ = vec4(c, a);
  seenAt = P;
}

// ---- the gas of a blast
// One place in it. f: how deep inside (metres, below 0 outside); b: the billows there; heat: see glowing(); earth: how much of it
// is dirt thrown up instead of soot
struct Gas {
  float f, b, heat, earth;
};

// the ring that a rising ball of hot gas rolls itself into: up in the middle, out over the top and down outside. v: from the
// ring's middle, outwards and up; turns it back to where the gas came from
vec2 rolled(vec2 v, float a) {
  float c = cos(a), s = sin(a);
  return vec2(c * v.x - s * v.y, s * v.x + c * v.y);
}

Gas ballGas(vec3 q, float wide, vec4 B, float seed, int n) {
  float r = length(q.xz), k = B.z / B.w, cool = B.z / (0.30 + 0.34 * sqrt(B.x));
  vec2 out_ = q.xz / max(r, 1e-4), v = vec2(r - 0.55, q.y);
  v = rolled(v, 2.6 * (1.0 - exp(-0.8 * B.z)) * exp(-2.0 * dot(v, v)));
  vec3 p = vec3(out_ * (v.x + 0.55), v.y).xzy;
  Gas g;
  g.b = billow(p * 2.15 + seed * 7.0, n, 0.35 * B.z);
  g.f = (0.60 + 0.62 * g.b - length(q) - 0.60 * k * k) * wide;
  // the heads cool first, the creases still show the fire inside
  g.heat = 1.65 * exp(-0.75 * cool) * (1.12 - 0.85 * smoothstep(0.10, 0.75, g.b) * smoothstep(0.0, 0.35, cool)) - 0.10 * cool;
  g.earth = 0.06 + 0.45 * smoothstep(-0.2, -0.8, q.y);
  return g;
}

Gas cloudGas(vec3 e, vec4 B, float seed, int n) {
  float age = B.z, k = age / B.w, grown = 1.0 - exp(-0.55 * age), r = length(e.xz), up = 0.12 + 1.62 * grown,
        ring = 0.44 * grown + 0.02, thick = 0.36 * grown + 0.10;
  vec2 out_ = e.xz / max(r, 1e-4), v = vec2(r - ring, e.y - up);
  // cap, stem, and the wall of dust that runs outwards over the ground: how far from the middle of each, 1 at its edge
  float cap = length(vec2(max(v.x, 0.0), v.y * (v.y < 0.0 ? 1.35 : 1.0))) / thick,
        stem = r / (0.13 + 0.12 * smoothstep(0.45, 0.0, e.y) + 0.10 * smoothstep(0.55 * up, up, e.y)) +
               20.0 * max(0.0, max(e.y - up, -0.15 - e.y)),
        low = 0.17 + 0.13 * grown, wall = length(vec2(r - 1.22 * (1.0 - exp(-0.8 * age)), e.y * 1.5)) / low;
  vec2 w = rolled(v, 0.95 * age * exp(-1.1 * dot(v, v) / (thick * thick)));
  vec3 p = vec3(out_ * (w.x + ring), w.y + up - 0.30 * age * smoothstep(1.4, 0.6, stem) * smoothstep(up, 0.4 * up, e.y)).xzy;
  Gas g;
  g.b = billow(p * 4.3 + seed * 7.0, n, 0.12 * age);
  float grow = 0.60 + 0.62 * g.b - 0.55 * k * k, a = (grow - cap) * thick, b = (grow - stem) * 0.18,
        c = (grow - 0.08 - wall) * low;
  g.f = max(max(a, b), c) * B.x;
  g.earth = smoothstep(-0.03, 0.03, c - max(a, b));
  g.earth = max(g.earth, 0.65 * smoothstep(0.03, -0.03, a - b));
  g.heat = (1.70 * exp(-0.36 * age) * (1.15 - 0.85 * smoothstep(0.10, 0.75, g.b) * smoothstep(0.2, 1.5, age)) - 0.03 * age) *
           (1.0 - smoothstep(-0.02, 0.05, c - max(a, b)));
  return g;
}

void blast(vec4 A, vec4 B, float seed, vec3 d, float room) {
  bool big = int(A.w) == 25;
  vec4 c = blastBall(A, B);
  float t0, t1;
  if (!ball(c.xyz, c.w, d, t0, t1)) {
    discard;
    return;
  }
  t1 = min(t1, room);
  if (t1 <= t0) {
    discard;
    return;
  }
  // size: what the gas is measured by. A step is a part of it, and longer where there is nothing near
  float wide = blastWide(B), size = big ? 0.55 * B.x : wide, k = B.z / B.w, st = (big ? 0.085 : 0.060) * size,
        soft = mix(0.07, 0.40, smoothstep(0.05, 0.8, k)) * size,
        thick = mix(24.0, 5.0, smoothstep(0.0, 0.7, k)) / size * (1.0 - k * k), t = t0 + stagger() * st, left = 1.0,
        mu = dot(d, pc.g.sun), first = -1.0;
  vec3 sum = vec3(0.0), sun = sunlight(), sky = ambient(), S = pc.g.sun,
       soot = mix(vec3(0.030, 0.027, 0.025), vec3(0.200, 0.190, 0.182), smoothstep(0.10, 0.80, k)),
       earth = vec3(0.33, 0.265, 0.195), centre = big ? A.xyz : c.xyz;
  float shine = exp(-(big ? 0.36 : 0.75 / (0.30 + 0.34 * sqrt(B.x))) * B.z);
  for (int i = 0; i < 72 && t < t1 && left > 0.02; i++) {
    vec3 P = pc.g.cam + d * t, q = P - centre;
    Gas g = big ? cloudGas(q / B.x, B, seed, 4) : ballGas(q / wide, wide, B, seed, 4);
    if (g.f <= 0.0) {
      t += max(st, -0.55 * g.f);
      continue;
    }
    if (first < 0.0) first = t;
    float x = smoothstep(0.0, soft, g.f) * thick, take = left * (1.0 - exp(-x * min(st, t1 - t)));
    // what is between here and the sun
    float od = 0.0, s = 0.10 * size;
    for (int m = 0; m < 3; m++) {
      vec3 u = q + S * s;
      Gas h = big ? cloudGas(u / B.x, B, seed, 2) : ballGas(u / wide, wide, B, seed, 2);
      od += smoothstep(0.0, soft, h.f) * thick * s * 0.30;
      s *= 2.1;
    }
    float open = clamp(0.30 + 0.95 * g.b, 0.0, 1.0) * (0.62 + 0.38 * clamp(q.y / size, -1.0, 1.0));
    vec3 alb = mix(soot, earth, g.earth);
    sum += take *
           (glowing(g.heat) +
            alb / PI * (sun * smokeSun(od, mu) + sky * 1.15 * open + vec3(5.0, 1.7, 0.4) * 2.2 * shine * (1.0 - 0.8 * g.b)));
    left -= take;
    t += st;
  }
  if (first < 0.0) {
    discard;
    return;
  }
  float a = 1.0 - left;
  show(sum / max(a, 0.01), a * smoothstep(1.0, 0.85, k), pc.g.cam + d * first);
}

void effect() {
  vec4 A = pc.g.powA[vI], B = pc.g.powB[vI], C = pc.g.powC[vI];
  int kind = int(A.w);
  float R = B.x, age = B.z, life = B.w, t0, t1, j = stagger();
  vec3 d = normalize(vP - pc.g.cam);
  float room = roomAlong(d);
  px = 0.05;
  cloudy = 1.0;
  vec3 lit = sunlight() * 0.35 + ambient() * 0.8;
  float fade = smoothstep(0.0, min(0.5, 0.2 * life), age) * smoothstep(life, life - min(0.6, 0.25 * life), age);
  if (kind == 22) {
    float x = abs(vQ.x);
    bool red = B.y < 0.5;
    float core = smoothstep(0.30, 0.12, x), halo = raised(max(0.0, 1.0 - x), 2.5) * (0.85 + 0.15 * sin(pc.g.time * 90.0));
    show(red ? vec3(9.0, 0.25, 0.10) * halo + vec3(9.0, 1.9, 1.2) * core : vec3(2.5, 4.5, 9.0) * halo + vec3(12.0) * core,
         (core + 0.75 * halo) * (red ? 1.0 : fade), vP);
    return;
  }
  if (kind == 23) {  // a stroke of lightning with two weaker branches
    float y = 0.5 * vQ.y + 0.5, sum = 0.0;
    for (int b = 0; b < 3; b++) {
      float to = 0.0, amp = 0.30, f = 4.0;
      for (int i = 0; i < 5; i++) {
        float q = y * f + C.w * 3.1 + float(b) * 17.0, k = floor(q);
        to +=
            amp *
            (mix(hash3(ivec2(int(k), i + 9 * b), 91).x, hash3(ivec2(int(k) + 1, i + 9 * b), 91).x, smoothstep(0.0, 1.0, q - k)) -
             0.5) *
            min(1.0, 5.0 * (1.0 - y));
        amp *= 0.62;
        f *= 2.2;
      }
      float l = abs(vQ.x - to * 1.6) * R;
      sum += (b == 0 ? 1.0 : 0.35 * step(y, 0.7)) * 0.10 / (l + 0.05) * smoothstep(1.0, 0.7, abs(vQ.x));
    }
    show(vec3(4.0, 5.0, 9.0) * sum, sum * exp(-age * 7.0) * (0.6 + 0.4 * sin(age * 120.0)), vP);
    return;
  }
  if (kind == 24) {
    // something burning on its way down: a head and a tail of fire and smoke
    vec3 ax = C.xyz - A.xyz;
    float L = length(ax);
    ax /= L;
    if (ball(A.xyz, R, d, t0, t1)) {
      vec3 P = pc.g.cam + d * t0, n = (P - A.xyz) / R;
      float q = puff(n * 2.2 + C.w), hot = smoothstep(0.35, 0.65, q) * (0.55 - 0.45 * dot(n, ax));
      show(mix(vec3(0.05, 0.045, 0.04) * lit, fire(0.5 + 0.5 * hot) * 1.5, clamp(hot * 1.6, 0.0, 1.0)), 1.0, P);
      return;
    }
    float y = dot(vP - A.xyz, ax) / L, q = puff(vec3(vQ.x * 2.0, y * 14.0 - pc.g.time * 7.0, C.w)),
          wide = y < 0.0 ? 0.48 * sqrt(max(0.0, 1.0 + y * L / (2.2 * R))) : mix(0.48, 0.95, sqrt(min(y, 1.0))),
          a = smoothstep(wide, 0.15 * wide, abs(vQ.x) + 0.5 * (q - 0.5)) * raised(clamp(1.0 - y, 0.0, 1.0), 1.4);
    y = max(y, 0.0);
    show(mix(fire(0.95 - 1.1 * y + 0.3 * q), vec3(0.16) * lit, smoothstep(0.25, 0.65, y)), a, vP);
    return;
  }
  if (kind == 26) {
    float l = length(vQ), an = bearing(vQ.y, vQ.x),
          ray = raised(abs(sin(an * 3.0 + pc.g.time * 31.0)), 6.0) * square(abs(sin(an * 2.0 - pc.g.time * 43.0))),
          a = exp(-7.0 * l) + ray * exp(-3.5 * l) * 0.7;
    show(vec3(9.0, 5.0, 1.6), a * smoothstep(1.0, 0.6, l), vP);
    return;
  }
  if (kind >= 4 && kind <= 6) {
    if (!ball(A.xyz, R, d, t0, t1)) {
      discard;
      return;
    }
    vec3 col = kind == 4 ? vec3(0.45, 0.75, 1.0) : kind == 5 ? vec3(0.8, 0.45, 1.0) : vec3(0.35, 1.0, 0.75);
    float sum = 0.0;
    bool inside = t0 <= 0.0;
    for (int i = inside ? 1 : 0; i < 2; i++) {
      vec3 P = pc.g.cam + d * (i == 0 ? t0 : t1), n = (P - A.xyz) / R;
      if ((i == 0 ? t0 : t1) > room || buried(P)) {
        if (i == 0) {
          discard;
          return;
        }
        continue;
      }
      float rim = raised(1.0 - abs(dot(n, d)), 3.0), y = n.y + (kind == 5 ? 0.10 : -0.05) * pc.g.time,
            w = kind == 6 ? n3(n * 5.0 + 40.0 + 0.4 * pc.g.time) * 2.0 : y * 5.0 + 0.6 * n3(n * 3.0 + 40.0),
            band = smoothstep(0.75, 1.0, abs(fract(w) - 0.5) * 2.0),
            edge = inWin(P.xz) ? exp(-12.0 * max(0.0, P.y - floorAt(P.xz).x)) : 0.0;
      sum += (inside ? 0.35 : 1.0) * (0.04 + 0.55 * rim + 0.10 * band + 0.6 * edge);
    }
    show(col * 2.2 * mix(0.35, 1.0, clamp(dot(lit, vec3(0.3)), 0.0, 1.0)), sum * fade, pc.g.cam + d * max(t0, 0.5));
    return;
  }
  if (kind == 1) {
    // light bends round it: the ray is followed in steps through the disc of glowing matter
    float H = 0.42 * R * max(fade, 0.02), a = 0.0;
    vec3 p = pc.g.cam - A.xyz, v = d, sum = vec3(0.0), N = normalize(vec3(0.42, 1.0, 0.30));
    p += v * max(0.0, length(p) - 5.0 * R);
    bool fell = false;
    for (int i = 0; i < 64; i++) {
      float r = length(p);
      if (r < H) {
        fell = true;
        break;
      }
      if (r > 5.2 * R && dot(p, v) > 0.0) break;
      float st = clamp(0.16 * r, 0.03 * R, 0.5 * R);
      vec3 q = p + v * st;
      v = normalize(v - p / r * st * 1.72 * H / (r * r));
      float s0 = dot(p, N), s1 = dot(q, N);
      if (s0 * s1 < 0.0) {
        vec3 x = mix(p, q, s0 / (s0 - s1));
        float rr = length(x);
        if (rr > 1.9 * H && rr < 3.4 * R) {
          float an = bearing(x.z, x.x) + 5.0 * pc.g.time / raised(rr / R + 0.3, 1.5),
                n = puff(vec3(cos(an) * 2.2, sin(an) * 2.2, rr / R * 5.0)),
                b = smoothstep(1.9 * H, 2.5 * H, rr) * raised(smoothstep(3.4 * R, H, rr), 1.6) * (0.35 + 1.1 * n),
                dop = 1.0 + 0.55 * dot(normalize(cross(N, x)), v);
          float cov = min(0.96, b * 2.2);
          sum += (1.0 - a) * mix(vec3(0.55, 0.06, 0.01), vec3(2.6, 1.25, 0.42), smoothstep(0.1, 0.9, b)) * (0.5 + 0.9 * n) * cov *
                 dop;
          a += (1.0 - a) * cov;
        }
      }
      p = q;
    }
    float c = length(cross(pc.g.cam - A.xyz, d)), ring = fell ? 0.0 : exp(-9.0 * max(0.0, c - 2.55 * H) / R) * fade * 0.35;
    sum += vec3(2.6, 1.7, 0.8) * ring;
    float cover = fell ? 1.0 : clamp(max(a, 0.9 * ring) + 0.55 * exp(-3.0 * max(0.0, c / H - 1.5)) * (1.0 - a), 0.0, 1.0);
    show(fell ? sum : sum / max(cover, 0.05), cover * smoothstep(5.0, 3.6, c / R), A.xyz);
    return;
  }
  if (kind == 2) {
    float H = 4.5 * R;
    vec3 q = pc.g.cam - A.xyz;
    float a = dot(d.xz, d.xz), b = dot(q.xz, d.xz), c = dot(q.xz, q.xz) - R * R * 0.9, h = b * b - a * c, sum = 0.0, sh = 0.0;
    if (h <= 0.0) {
      discard;
      return;
    }
    h = sqrt(h);
    t0 = max(0.0, (-b - h) / a);
    t1 = (-b + h) / a;
    if (t1 < 0.0) {
      discard;
      return;
    }
    if (d.y > 1e-3) t1 = min(t1, (H - q.y) / d.y);
    else if (d.y < -1e-3) t0 = max(t0, (H - q.y) / d.y);
    t1 = min(t1, room);
    if (t1 <= t0) {
      discard;
      return;
    }
    float st = (t1 - t0) / 26.0;
    vec3 first = pc.g.cam + d * t0;
    for (int i = 0; i < 26 && sum < 0.97; i++) {
      vec3 P = pc.g.cam + d * (t0 + (float(i) + j) * st), e = P - A.xyz;
      if (e.y > H) continue;
      float y = max(e.y, 0.0) / H;
      vec2 bend = vec2(sin(3.0 * y + 1.3 * pc.g.time), cos(2.3 * y + 1.1 * pc.g.time)) * R * 0.16 * y, g = e.xz - bend;
      float l = length(g), core = R * (0.13 + 0.55 * y * y + 0.10 * exp(-9.0 * y)),
            w = bearing(g.y, g.x) + 7.0 * mod(pc.g.time, 628.3) / (0.6 + l / R) - 9.0 * y,
            n = puff(vec3(cos(w) * 2.4, sin(w) * 2.4, y * 7.0 - 1.6 * mod(pc.g.time, 25.0)));
      float den = smoothstep(1.0, 0.55, l / core + 0.75 * (n - 0.5)) * smoothstep(1.0, 0.72, y) +
                  0.5 * smoothstep(0.9 * R, 0.1 * R, l) * exp(-14.0 * y) * n,
            da = (1.0 - sum) * (1.0 - exp(-den * st * 12.0 / R));
      sh += da * (0.45 + 0.75 * n + 0.2 * dot(normalize(e.xz + 1e-3), pc.g.sun.xz));
      sum += da;
    }
    show((sunlight() * 0.11 + ambient() * 0.34) * vec3(0.56, 0.47, 0.37) * sh / max(sum, 0.01), sum * fade, first);
    return;
  }
  if (kind == 21) {  // a shell of squeezed air: a pale rim that runs outwards
    float r = R * (1.0 + 8.0 * age / life);
    if (!ball(A.xyz, r, d, t0, t1)) {
      discard;
      return;
    }
    vec3 P = pc.g.cam + d * (t0 > 0.0 ? t0 : t1);
    if (buried(P)) {
      P = pc.g.cam + d * t1;
      if (buried(P)) {
        discard;
        return;
      }
    }
    float rim = raised(1.0 - abs(dot((P - A.xyz) / r, d)), 4.0);
    show(vec3(1.1, 1.0, 0.9) * (lit + 0.3), rim * 0.55 * raised(1.0 - age / life, 1.5), P);
    return;
  }
  blast(A, B, C.w, d, room);
}

void main() {
  effect();
  // softly into what stands behind it
  vec3 to = seenAt - pc.g.cam;
  float far_ = length(to);
  seen_.a *= smoothstep(-0.02, 0.10, roomAlong(to / max(far_, 1e-3)) - far_);
  if (seen_.a < 0.004) {
    discard;
    return;
  }
  o = veiled(vec4(finish(seen_.rgb, seenAt), min(seen_.a, 1.0)));
}
