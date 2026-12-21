// The other body blown up, worked out from the seconds since (pc.g.gone.x) and a seed (pc.g.gone.y), so it also runs backwards.
// Lengths are in radii of the ball. Until SPLIT glowing cracks run over it and it swells. Then it bursts: a rolling ball of fire,
// a flat ring of gas, streaks of melt, CHIPS pieces that show crust, mantle and glowing inside, a core of melt that boils and
// cools, and in the end a ring of rubble. The first FALLING pieces come down behind the horizon (the same times and places in
// powers.inc, which adds the flash and the shaking). Included by sky.frag.
const int CHIPS = 22, FALLING = 5;
const float SPLIT = 1.6, CORE = 0.46;

int doomSeed() { return int(pc.g.gone.y * 100.0); }

vec3 chip(int i) {
  float y = 1.0 - (float(i) + 0.5) * 2.0 / float(CHIPS), a = float(i) * 2.39996 + pc.g.gone.y, c = sqrt(1.0 - y * y);
  vec3 h = hash3(ivec2(i, doomSeed()), 77) - 0.5;
  return normalize(vec3(c * cos(a), y, c * sin(a)) + 0.75 * h);
}

mat3 spun(vec3 u, float a) {
  float c = cos(a), s = sin(a);
  vec3 k = u * (1.0 - c);
  return mat3(k.x * u + vec3(c, s * u.z, -s * u.y), k.y * u + vec3(-s * u.z, c, s * u.x), k.z * u + vec3(s * u.y, -s * u.x, c));
}

// t: 1 = fresh from inside
vec3 melt(float t) {
  t = max(t, 0.0);
  return vec3(7.5 * t * t, 2.6 * t * t * t, 0.75 * t * t * t * t * t) * 1.3;
}

float puff(vec3 p) { return 0.53 * n3(p) + 0.27 * n3(p * 2.1 + 7.0) + 0.13 * n3(p * 4.4 + 15.0) + 0.07 * n3(p * 9.1 + 23.0); }

// how much a glowing crack shows at n, a place on the whole ball. They start at one spot and run round it
float doomCracks(vec3 n, float edge, float age) {
  vec3 from = chip(3);
  float run = 3.4 * smoothstep(0.0, SPLIT * 0.9, age) - distance(n, from) * 1.2;
  if (run <= 0.0) return 0.0;
  vec3 w = n + 0.10 * (vec3(n3(n * 6.0), n3(n * 6.0 + 5.0), n3(n * 6.0 + 11.0)) - 0.5), u, e;
  float a = cellsAt(w * 4.6, u, e), b = cellsAt(w * 12.0 + 3.0, u, e), wide = 0.02 + 0.05 * smoothstep(0.4, SPLIT, age);
  return min(run, 1.0) * max(exp(-edge / (0.35 * wide)), max(0.75 * smoothstep(wide * 2.2, 0.0, a),
                                                             0.45 * smoothstep(wide * 2.0, 0.0, b) * smoothstep(0.6, 1.2, run)));
}

vec4 brokenBall(vec3 d, vec3 M, float wide, out vec3 glow) {
  float angle = 2.0 / (pc.g.fy * pc.g.res.y), D = 1.0 / wide, age = pc.g.gone.x, after = max(0.0, age - SPLIT),
        out_ = 2.1 * (1.0 - exp(-after / 8.0)) + 0.20 * after * exp(-after / 30.0), near_ = 1e9, cover = 0.0,
        off = length(cross(d, M)) * D, red = smoothstep(0.0, SPLIT, age) * exp(-after / 45.0);
  vec3 S = pc.g.day.xyz, col = vec3(0.0), C0 = M * D;
  glow = vec3(0.0);
  bool ahead = dot(d, M) > 0.0;
  float soft = angle * D;
  // the pieces
  for (int i = 0; i < CHIPS; i++) {
    vec3 ci = chip(i), h = hash3(ivec2(i, doomSeed()), 78);
    vec3 C = C0 + ci * (out_ * (0.45 + 1.0 * h.x) + 0.03 * smoothstep(0.5, SPLIT, age));
    float size = 1.0, s = 0.0;
    if (i < FALLING) {
      float t0 = 5.0 + 2.0 * float(i), l = 17.0 + 3.0 * float(i);
      s = (age - t0) / l;
      if (s >= 1.0) continue;
      s = clamp(s, 0.0, 1.0);
      s *= s;
      float az = pc.g.gone.y * 6.2832 + 2.4 * float(i);
      vec3 to = vec3(cos(az), -0.12, sin(az)) * 2.2;
      C = mix(C, to, s);
      size = mix(1.0, 0.42, smoothstep(0.3, 1.0, s));
    }
    vec3 mid = C + ci * 0.6 * size;
    float along = dot(mid, d), gap = length(mid - d * along), rb = 0.66 * size;
    if (along <= 0.0) continue;
    if (i < FALLING && s > 0.25) {
      float hot = smoothstep(0.25, 0.8, s);
      vec3 tail = normalize(C0 - C), q = d * along - mid;
      float back = dot(q, tail), side = length(q - tail * back),
            rag = 0.6 + 0.8 * n3(q / size * 2.5 - tail * pc.g.time * 3.0 + float(i) * 9.0);
      glow += vec3(1.0, 0.38, 0.10) * hot * rag *
              (2.6 * exp(-pow(gap / (0.75 * size), 2.0)) + 2.2 * exp(-back / (4.5 * size)) * smoothstep(-0.3, 0.2, back) *
                                                               exp(-pow(side / (0.30 * size + 0.09 * back), 2.0)));
    }
    if (after > 0.0) glow += melt(0.55 * red) * 0.05 * exp(-pow(max(gap - 0.35 * size, 0.0) / (0.30 * size), 2.0));
    // the ray in the frame of this piece, where the ball is whole and of radius one
    if (gap > rb + 2.0 * angle * along) continue;
    mat3 Q = spun(normalize(h * 2.0 - 1.0), after * (0.04 + 0.13 * h.y) * (i < FALLING ? 3.0 : 1.0));
    vec3 o = ((ci * 0.6 * size - mid) * Q) / size + ci * 0.6, v = (d * Q) / size;
    float A = dot(v, v), b = dot(o, v), o2 = dot(o, o), q = b * b - A * (o2 - 1.0);
    if (q <= 0.0) continue;
    q = sqrt(q);
    float lo = (-b - q) / A, hi = (-b + q) / A, edge = 1e9;
    vec3 n = vec3(0.0);
    bool in_ = false;
    // broken faces are not flat
    float rough = after > 0.0 ? 0.10 * (n3((o + v * max(lo, 0.0)) * 4.0 + h * 30.0) - 0.5) +
                                    0.05 * (n3((o + v * max(lo, 0.0)) * 11.0 + h * 30.0) - 0.5)
                              : 0.0;
    for (int j = 0; j < CHIPS && lo < hi; j++) {
      if (j == i) continue;
      vec3 m = chip(j) - ci;
      float k = dot(m, v), c = -dot(m, o) + rough * length(m);
      m = normalize(m);
      if (k > 0.0) hi = min(hi, c / k);
      else if (c / k > lo) {
        lo = c / k;
        n = m;
        in_ = true;
      }
    }
    // the inside is hollow: that was the core
    if (lo >= hi || lo <= 0.0) continue;
    bool bowl = false;
    if (after > 0.0) {
      float r2 = b * b - A * (o2 - CORE * CORE);
      if (r2 > 0.0) {
        r2 = sqrt(r2);
        float l0 = (-b - r2) / A, l1 = (-b + r2) / A;
        if (lo > l0 && lo < l1) {
          lo = l1;
          bowl = true;
          if (lo >= hi) continue;
        }
      }
    }
    if (lo >= near_) continue;
    near_ = lo;
    cover = clamp((hi - lo) * 6.0 / max(angle * lo * 40.0, 0.02), 0.0, 1.0);
    vec3 p = o + v * lo, Sl = S * Q, dl = normalize(v);
    float l = length(p);
    // how far from where it broke
    for (int j = 0; j < CHIPS; j++)
      if (j != i) {
        vec3 m = chip(j) - ci;
        edge = min(edge, -dot(p, m) / length(m));
      }
    if (in_ || bowl) {
      // the broken face: dark crust, mantle in layers, hotter the deeper; a skin of cooled rock creeps over it
      if (bowl) n = -p / l;
      float e = 0.02, c = puff(p * 7.0 + 20.0);
      vec3 g = vec3(n3((p + vec3(e, 0, 0)) * 14.0), n3((p + vec3(0, e, 0)) * 14.0), n3((p + vec3(0, 0, e)) * 14.0)) -
               n3(p * 14.0);
      n = normalize(n - 0.9 * (g - n * dot(g, n)) / (e * 14.0) * 0.5);
      float lay = l + 0.035 * (c - 0.5), band = 0.5 + 0.5 * sin(lay * 70.0 + 5.0 * n3(p * 3.0)),
            crust = smoothstep(0.925, 0.94, lay), deep = clamp((0.98 - lay) / 0.52, 0.0, 1.0);
      vec3 alb = mix(mix(vec3(0.17, 0.10, 0.065), vec3(0.115, 0.095, 0.085), band),
                     LUNA ? vec3(0.21, 0.17, 0.13) : vec3(0.24, 0.235, 0.225), crust);
      float cool = after / (14.0 + 34.0 * deep), skin = smoothstep(0.30, 0.62, c + 0.55 * cool - 0.12),
            heat = (0.42 + 0.62 * deep) * exp(-0.8 * cool) * (1.0 - 0.86 * skin) * (1.0 - 0.93 * crust);
      vec3 u_, e_;
      float vein = smoothstep(0.10, 0.0, cellsAt(p * 9.0, u_, e_)) * exp(-0.35 * cool) * (1.0 - crust);
      heat = max(heat, 0.75 * vein * deep);
      col = alb * (0.45 + c) / PI * (18.0 * max(dot(n, Sl), 0.0) + 0.25) + melt(heat) * (0.75 + 0.5 * c);
    } else {
      // scorched, the sea boiled away
      vec3 w = normalize(p);
      float got = doomCracks(w, max(edge, 0.0), age);
      col = ballLook(w, Sl, dl, lo, angle);
      float burnt = smoothstep(0.35, 0.0, edge + 0.20 * (n3(w * 7.0) - 0.5)) * smoothstep(0.0, 2.5, after) +
                    0.45 * smoothstep(0.0, 6.0, after);
      col =
          mix(col, vec3(0.045, 0.040, 0.038) * (0.5 + n3(w * 15.0)) / PI * (18.0 * max(dot(w, Sl), 0.0) + 0.2), min(burnt, 0.92));
      col += melt(1.05 * got * sqrt(red)) * (after > 0.0 ? exp(-after / 16.0) : 1.0);
    }
    if (i < FALLING) col += vec3(6.0, 1.8, 0.3) * smoothstep(0.35, 0.9, s) * (0.4 + 0.8 * n3(p * 5.0 + 20.0));
  }
  if (!ahead) return vec4(col, cover);
  // the core: a drop of melt that boils, sheds sparks, shrinks and darkens
  if (after > 0.0) {
    float r = CORE * (0.92 + 0.10 * sin(after * 1.9) * exp(-after / 9.0)) * mix(1.0, 0.62, 1.0 - exp(-after / 40.0)),
          b = dot(C0, d), q = r * r - (dot(C0, C0) - b * b);
    if (q > 0.0) {
      float t = b - sqrt(q);
      if (t < near_) {
        near_ = t;
        vec3 n = (d * t - C0) / r;
        float boil = puff(n * 3.2 + vec3(0.0, 0.22 * after, 0.10 * after)), cool = after / 55.0;
        vec3 u, e;
        float web = smoothstep(0.30, 0.0, cellsAt(n * 4.0 + 0.6 * vec3(boil), u, e));
        float heat = mix(0.70 + 0.65 * boil, 0.95 * web, smoothstep(0.1, 0.8, cool + 0.4 * (boil - 0.5))) * exp(-0.8 * cool) *
                     (0.70 + 0.30 * max(-dot(n, d), 0.0));
        col = melt(heat) + vec3(0.05) / PI * 18.0 * max(dot(n, S), 0.0) * smoothstep(0.3, 1.0, cool);
        cover = 1.0;
      }
    }
    glow += melt(0.8) * 0.16 * exp(-after / 22.0) * exp(-max(off - r, 0.0) * 3.2);
  }
  vec3 u = normalize(cross(M, normalize(vec3(0.3, 1.0, 0.2)))), w = cross(u, M), axis = normalize(M * 0.38 + w * 0.90 + u * 0.22);
  int sd = doomSeed();
  // the flash, and the light that leaks out before it
  if (after > 0.0)
    glow += vec3(1.0, 0.88, 0.70) *
            (30.0 * exp(-after * 3.2) * exp(-off * off / (1.2 + 6.0 * after)) +
             5.0 * exp(-after * 1.6) * exp(-abs(dot(d, w)) * D * 9.0 / (1.0 + after)) * exp(-off / (3.0 + 6.0 * after)));
  else glow += vec3(1.0, 0.55, 0.25) * 0.9 * smoothstep(0.5, SPLIT, age) * exp(-off * 1.3);
  // the ring of gas: a thin disc seen in perspective, its front torn into threads
  if (after > 0.0) {
    float k = dot(d, axis);
    if (abs(k) > 1e-3) {
      float t = dot(C0, axis) / k;
      vec3 p = d * t - C0;
      float r = length(p), R = 1.0 + 9.0 * (1.0 - exp(-after / 5.0)) + 0.5 * after;
      if (t > 0.0 && t < near_ && r < R * 1.15) {
        vec3 a = p / max(r, 1e-3);
        float x = (r - R) / (0.06 + 0.035 * R), th = puff(a * 16.0 + vec3(0.0, 0.0, 0.15 * r)),
              f = exp(-x * x) * 1.6 + (x < 0.0 ? 0.55 * exp(x * 0.35) * smoothstep(0.38, 0.75, th) : 0.0);
        glow += mix(vec3(1.0, 0.62, 0.35), vec3(0.45, 0.62, 1.15), smoothstep(-5.0, 0.3, x)) * f * (0.55 + 0.9 * th) * 2.1 *
                exp(-after / 3.8) * min(1.0, 0.25 / max(abs(k), 0.08));
      }
    }
  }
  // a shell of light in front of everything
  if (after > 0.0) {
    float R = 1.0 + 5.2 * after, x = (off - R) / (0.05 + 0.025 * R);
    glow += vec3(0.75, 0.85, 1.1) * 0.35 * exp(-x * x) * exp(-after / 1.6);
  }
  // streaks of melt
  if (after > 0.0 && off < 5.0 + 3.0 * after) {
    vec2 at = vec2(dot(d, u), dot(d, w)) * D;
    for (int k = 0; k < 76; k++) {
      vec3 h = hash3(ivec2(k, sd), 79);
      float a = h.x * 6.2832, v = 0.35 + 2.9 * h.y * h.y, t1 = 2.8 * (1.0 - exp(-after / 5.0)) + 0.10 * after,
            ago = max(after - 0.55 - 0.5 * h.z, 0.0), t0 = 2.8 * (1.0 - exp(-ago / 5.0)) + 0.10 * ago;
      vec2 e = vec2(cos(a), sin(a));
      float x = dot(at, e), y = length(at - e * x), g1 = v * t1, g0 = v * t0, q = clamp((x - g0) / max(g1 - g0, 1e-3), 0.0, 1.0),
            l = length(vec2(x - clamp(x, g0, g1), y)), r0 = (0.012 + 0.040 * h.z * h.z) * (0.25 + 0.75 * q),
            r = max(r0, 1.1 * soft), z = l / r;
      if (z < 2.5)
        glow += melt(0.95 * exp(-after / (7.0 + 14.0 * h.z)) * (0.45 + 0.55 * q)) * exp(-z * z) * min(1.0, r0 / r) +
                vec3(0.14) * exp(-z * z) * min(1.0, r0 * r0 / (r * r)) * step(0.9, q);
    }
  }
  // the ball of fire: gas that rolls, bright where it is thin and young, then dark smoke lit by the sun
  if (after > 0.0 && after < 26.0) {
    float R = 1.15 + 3.3 * (1.0 - exp(-after / 2.8)) + 0.05 * after, b = dot(C0, d), q = R * R - (dot(C0, C0) - b * b);
    if (q > 0.0) {
      q = sqrt(q);
      const int N = 22;
      float lo = max(b - q, 0.0), hi = min(b + q, near_), dt = (hi - lo) / float(N), T = 1.0,
            dither = fract(dot(gl_FragCoord.xy, vec2(0.7548, 0.5698)));
      vec3 sum = vec3(0.0);
      if (dt > 0.0)
        for (int k = 0; k < N && T > 0.03; k++) {
          vec3 p = d * (lo + (float(k) + dither) * dt) - C0;
          float r = length(p) / R;
          vec3 a = p / R;
          float n = puff(a * 4.2 - a * 1.6 * log(1.0 + after) + float(sd)), fist = n + 0.42 * (1.0 - r) - 0.16,
                gone = 0.012 * min(after, 20.0),
                den = smoothstep(0.42 + gone, 0.72 + gone, fist) * smoothstep(0.86, 0.48, r - 0.75 * (n - 0.5)) *
                      smoothstep(1.0, 0.90, r) * smoothstep(0.02, 0.35, r + 0.25 / (1.0 + after));
          if (den <= 0.0) continue;
          den *= 3.4 / (1.0 + 0.42 * after) * exp(-after / 9.0);
          float heat = (1.35 - 0.50 * r - 0.55 * smoothstep(0.45, 0.85, fist)) * exp(-after / 5.5),
                da = 1.0 - exp(-den * dt * 1.5);
          vec3 smoke = vec3(0.20, 0.175, 0.155) / PI * (9.0 * (0.35 + 0.65 * max(dot(a, S), 0.0)) + 0.3);
          sum += T * da * (melt(heat) * 1.25 + smoke * smoothstep(0.5, 5.0, after));
          T *= 1.0 - da;
        }
      col = col * cover * T + sum;
      cover = 1.0 - (1.0 - cover) * T;
      if (cover > 1e-3) col /= cover;
    }
  }
  // what stays: rubble and dust that draw out into a ring
  float ring = smoothstep(9.0, 42.0, after);
  if (ring > 0.0) {
    float k = dot(d, axis);
    if (abs(k) > 1e-3) {
      float t = dot(C0, axis) / k;
      vec3 p = d * t - C0;
      float r = length(p);
      if (t > 0.0 && t < near_ && r > 0.9 && r < 5.2) {
        vec3 a = spun(axis, -0.35 * after / (r * sqrt(r))) * p;
        float gr = puff(a * 2.4), lanes = 0.5 + 0.5 * n3(vec3(r * 9.0, 1.0, 5.0)), far_ = clamp(0.10 / soft, 0.0, 1.0);
        vec3 u_, e_;
        float rock = smoothstep(0.17, 0.10, length((cellsAt(a * 11.0, u_, e_), u_))) * step(0.72, e_.x) * far_,
              den = ring * smoothstep(0.9, 1.7, r) * smoothstep(5.2, 3.0, r) * lanes * smoothstep(0.25, 0.7, gr);
        float shade_ = 1.0 - smoothstep(1.0, 0.7, length(p - S * dot(p, S))) * step(dot(p, S), 0.0) * 0.6;
        vec3 c = vec3(0.30, 0.26, 0.22) / PI * 13.0 * shade_;
        float a1 = clamp(0.42 * den + 0.9 * rock * den, 0.0, 1.0);
        col = mix(c, col, cover * (1.0 - a1) / max(cover + a1 * (1.0 - cover), 1e-3));
        cover = cover + a1 * (1.0 - cover);
      }
    }
  }
  return vec4(col, cover);
}
