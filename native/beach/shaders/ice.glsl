// Snow and ice up close, worked out per pixel. Snow: light goes into it and comes out again beside, so edges are soft and dents
// are blue, and single crystals flash. Ice: clear and dark over deep water, with cracks that stand upright in it, strings of
// frozen bubbles, milky places, and snow blown over it.
#include "icecrack.glsl"
float iceClear = 0.0;  // how much of this pixel is bare ice: what it mirrors (surface.frag)

vec3 snowCol(vec3 alb, vec3 N, vec3 V, vec3 S, vec2 p, vec3 sunC, float vis, vec3 amb) {
  // vis: how much sun reaches it, 0 to 1. amb: daylight times how open it is
  float d = dot(N, S), wrap = max((d + 0.22) / 1.22, 0.0);
  vec3 c = alb / PI *
           (sunC * vis * mix(max(d, 0.0), wrap, 0.6) + amb * vec3(0.90, 0.99, 1.10) * (0.60 + 0.40 * N.y) +
            sunC * max(S.y, 0.0) * vec3(0.030, 0.050, 0.085) * (1.0 - vis));
  if (px < 0.02 && vis > 0.02) {
    vec3 H = normalize(S + V);
    float g = max(0.0016, exp2(ceil(log2(px * 1.3))));
    for (int k = 0; k < 2; k++) {
      vec3 h = hash3(ivec2(floor(p / g)) + k * 77, 971), e = hash3(ivec2(floor(p / g)) + k * 77, 972);
      if (e.x > 0.16) continue;
      vec3 n = normalize(N + (h - 0.5) * 1.5);
      c += sunC * vis * 2.6 * raised(max(dot(n, H), 0.0), 500.0) * (0.3 + e.y) * smoothstep(0.02, 0.006, px);
      g *= 2.0;
    }
  }
  return c;
}

vec2 driftSlope(vec2 p) {
  // what the wind makes of snow: long low ridges along it, steep on the far side
  vec2 d = vec2(0.80, 0.60), q = vec2(dot(p, d), dot(p, vec2(-d.y, d.x)));
  const float e = 0.04;
  vec2 s = vec2(0.0);
  for (int k = 0; k < 2; k++) {
    float f = k == 0 ? 0.55 : 2.3, a = k == 0 ? 0.11 : 0.022;
    vec2 w = q * vec2(f, f * 2.6) + float(k) * 17.0;
    w.x += 1.1 * vnoise(q * f * 0.7 + 5.0);
    float h = vnoise(w);
    s += a * vec2(vnoise(w + vec2(e * f, 0.0)) - h, vnoise(w + vec2(0.0, e * f * 2.6)) - h) / e *
         clamp(1.6 - px * f * 6.0, 0.0, 1.0);
  }
  return d * s.x + vec2(-d.y, d.x) * s.y;
}

// the nearest crack in a web of them: how far (first) and which way. q in cells
vec3 crackWeb(vec2 q, int salt) {
  ivec2 c = ivec2(floor(q));
  vec2 f = fract(q), best = vec2(8.0);
  ivec2 bc = ivec2(0);
  float bd = 9.0;
  for (int z = -1; z <= 1; z++)
    for (int x = -1; x <= 1; x++) {
      ivec2 o = ivec2(x, z);
      vec2 r = vec2(o) + hash3(c + o, salt).xy * 0.86 + 0.07 - f;
      float d = dot(r, r);
      if (d < bd) {
        bd = d;
        best = r;
        bc = o;
      }
    }
  vec3 w = vec3(9.0, 1.0, 0.0);
  // The eight cells round it first, then the sixteen round those. A crack runs half way between two points, so it is no nearer
  // than half of how much farther away the other point is. By then that rules out nearly all of the sixteen without asking for
  // their points: they lie between 0.07 and 0.93 in their cells
  float near = sqrt(bd);
  for (int ring = 1; ring <= 2; ring++)
    for (int z = -ring; z <= ring; z++)
      for (int x = -ring; x <= ring; x++) {
        if (max(abs(x), abs(z)) != ring) continue;
        ivec2 o = bc + ivec2(x, z);
        vec2 lo = vec2(o) + 0.07 - f;
        if (ring == 2 && 0.5 * (length(clamp(vec2(0.0), lo, lo + 0.86)) - near) > w.x) continue;
        vec2 r = vec2(o) + hash3(c + o, salt).xy * 0.86 + 0.07 - f, n = normalize(r - best);
        float d = dot(0.5 * (best + r), n);
        if (d < w.x) w = vec3(d, n);
      }
  return w;
}

// what blows have done to the ice: cracks that stand in it, the shards between them a little out of level. white: how much of the
// pixel is broken ice, lean: which way the shard leans
void blowCracks(vec2 p, vec2 par, out float white, out vec2 lean) {
  white = 0.0;
  lean = vec2(0.0);
  if (px > 0.12) return;
  float aa = max(px, 0.0012), close = clamp(1.4 - px * 40.0, 0.0, 1.0);
  for (int k = 0; k < PL.ices.x; k++) {
    vec4 A = PL.ice[2 * k], B = PL.ice[2 * k + 1];
    vec2 q = p - A.xy;
    float r = length(q);
    if (r > 1.25 * A.w) continue;
    float heal = exp(-B.y / 160.0);
    vec2 w = q + 0.011 * close * (vec2(vnoise(p * 21.0), vnoise(p * 21.0 + 9.0)) - 0.5) +
             0.05 * (vec2(vnoise(p * 3.0), vnoise(p * 3.0 + 9.0)) - 0.5) * smoothstep(0.0, 0.6, r);
    Shard h = shardAt(w, B.x);
    float got = 0.0;
    for (int e = 0; e < (h.j == 0 ? 3 : 4); e++) {
      vec3 s = h.side[e];
      float d = max(s.z - dot(w, s.xy), 0.0),
            run = e < 2 ? A.w * (0.55 + 0.65 * iceHash(int(abs(s.x) * 700.0), int(abs(s.y) * 700.0), B.x))
                        : 0.62 * A.w * (0.45 + 0.8 * iceHash(h.j - (e == 3 ? 1 : 0), int((abs(s.x) + abs(s.y)) * 700.0), B.x)),
            on = smoothstep(run, run * 0.85 - 0.05, r);
      if (on <= 0.0) continue;
      float wide = (e < 2 ? 0.0022 : 0.0014) + 0.0060 * exp(-2.2 * r / max(A.w * 0.4, 0.3)),
            line = smoothstep(wide + aa, 0.25 * wide, d) * min(1.0, wide / aa + 0.15), go = max(dot(par, s.xy), 0.0),
            t = go > 1e-3 ? d / go : 9.0, sheet = 0.0;
      // the face of the crack, with the ribs it leaves as it runs
      if (t < 0.32)
        sheet = exp(-8.0 * t) * min(1.0, go * 2.6) *
                (0.20 + 0.80 * smoothstep(0.25, 0.75,
                                          vnoise(vec2(dot(q, vec2(-s.y, s.x)) * 16.0 + 30.0 * t, t * 34.0 + float(e) * 7.0)))) *
                (0.35 + 0.65 * close);
      got = max(got, on * max(0.95 * line, 0.75 * sheet));
    }
    float crush = A.w > 0.2 ? smoothstep(0.17, 0.02, r + 0.10 * (vnoise(p * 34.0) - 0.5) + 0.05 * (vnoise(p * 90.0) - 0.5)) : 0.0;
    got = max(got, 0.92 * crush);
    white = max(white, got * heal);
    lean += (vec2(iceHash(h.s, 130 + h.j, B.x), iceHash(h.s, 140 + h.j, B.x)) - 0.5) * 0.075 *
            smoothstep(0.75 * A.w, 0.15 * A.w, r) * heal;
  }
}

// U: straight up, bed: how deep the water was, under: colour of its floor, lift: how far the surface has been cut down
vec3 iceCol(vec2 p, vec3 V, vec3 U, vec3 S, vec3 sunC, float vis, vec3 amb, float bed, vec3 under) {
  float blow = 0.50 * vnoise(p * 0.085) + 0.28 * vnoise(p * 0.31 + 7.0) +
               0.22 * vnoise(vec2(dot(p, vec2(0.80, 0.60)) * 0.35, dot(p, vec2(-0.60, 0.80)) * 1.5) + 3.0),
        thin = blow + 0.06 * (vnoise(p * 3.1) - 0.5) + 0.05 * (vnoise(p * 17.0) - 0.5) * clamp(1.5 - px * 20.0, 0.0, 1.0);
  float snow = max(smoothstep(0.50, 0.57, thin), smoothstep(0.22, 0.05, bed));
  float fine = clamp(1.5 - px * 9.0, 0.0, 1.0), up = max(dot(U, S), 0.0), broke = 0.0;
  vec2 lean = vec2(0.0);
  if (PL.ices.x > 0) {
    vec3 T0 = refract(-V, U, 0.763);
    blowCracks(p, T0.xz / max(-dot(T0, U), 0.35), broke, lean);
  }
  vec3 light = sunC * vis * up + amb, c = vec3(0.0);
  if (snow < 1.0) {
    vec2 w = 0.010 * vec2(vnoise(p * 0.9) - 0.5, vnoise(p * 0.9 + 31.0) - 0.5) +
             0.008 * fine * vec2(vnoise(p * 6.0) - 0.5, vnoise(p * 6.0 + 31.0) - 0.5);
    w += lean;
    vec3 N = normalize(U + vec3(w.x, 0.0, w.y)), T = refract(-V, N, 0.763);
    float nv = max(dot(N, V), 0.02), F = 0.018 + 0.982 * raised(1.0 - nv, 5.0);
    vec2 par = T.xz / max(-dot(T, U), 0.35);
    float down = bed * (1.0 + 1.0 / max(-dot(T, U), 0.35)),
          milk = smoothstep(0.45, 0.80, vnoise(p * 0.19 + 40.0) * 0.7 + 0.3 * vnoise(p * 0.9 + 11.0));
    c = under / PI * light * exp(-ABSORB * 1.3 * down) * exp(-0.45 * bed) +
        vec3(0.010, 0.060, 0.085) / PI * 2.2 * light * (1.0 - exp(-1.1 * down));
    c = mix(c, vec3(0.30, 0.46, 0.54) / PI * light, 0.10 + 0.45 * milk);
    if (fine > 0.0) {
      vec2 q = p + 0.35 * vec2(vnoise(p * 0.7 + 3.0), vnoise(p * 0.7 + 23.0)) +
               0.05 * vec2(vnoise(p * 4.0), vnoise(p * 4.0 + 9.0));
      float white = 0.0;
      for (int k = 0; k < 2; k++) {
        // a crack is a sheet that stands in the ice: the ray through the ice crosses it at some depth
        float s = k == 0 ? 3.1 : 0.83, deep = k == 0 ? 0.42 : 0.14,
              some = k == 0 ? 1.0 : smoothstep(0.42, 0.62, vnoise(p * 0.45 + 60.0));
        if (some <= 0.0) continue;
        vec3 e = crackWeb(q / s, 981 + k);
        float d = e.x * s, go = max(dot(par, e.yz), 0.0), t = go > 1e-3 ? d / go : 9.0, edge = max(px, 0.0015);
        float sheet =
            t < deep ? exp(-3.0 * t / deep) * (0.35 + 0.65 * vnoise(vec2(dot(q, vec2(-e.z, e.y)) * 9.0, t * 30.0) + 5.0)) : 0.0;
        white += some *
                 (0.55 * sheet * min(1.0, go * 2.5) + 0.9 * smoothstep(0.004 + edge, 0.0, d) * min(1.0, 0.004 / edge + 0.2));
      }
      float many = smoothstep(0.50, 0.72, vnoise(p * 0.55 + 90.0)) * clamp(1.5 - px * 70.0, 0.0, 1.0);
      if (many > 0.0)
        for (int k = 0; k < 5; k++) {
          // bubbles, caught one above the other as the ice grew down
          float z = 0.03 + 0.055 * float(k);
          vec2 u = (mat2(0.82, 0.57, -0.57, 0.82) * (p + par * z) + 0.16 * vec2(vnoise(p * 3.0), vnoise(p * 3.0 + 40.0))) / 0.13;
          ivec2 i = ivec2(floor(u));
          vec3 h = hash3(i, 985);
          if (h.z > many * 0.42) continue;
          float r = (0.05 + 0.20 * square(hash3(i, 986 + k).x)) * (0.6 + 1.6 * h.x * h.y),
                l = length(fract(u) - 0.24 - 0.52 * h.xy), aa = px / 0.13 + 0.012;
          white += (0.45 * smoothstep(r + aa, r - aa, l) + 0.35 * smoothstep(0.03 + aa, 0.0, abs(l - r))) * exp(-5.0 * z);
        }
      c = mix(c, vec3(0.72, 0.84, 0.90) / PI * light, min(white, 0.92) * fine);
    }
    c = mix(c, vec3(0.80, 0.90, 0.95) / PI * light * 1.05, broke);
    vec3 R = reflect(-V, N);
    R += U * max(0.0, 0.02 - dot(R, U));
    vec3 H = normalize(S + V);
    c = mix(c, skyR(normalize(vec3(R.x, abs(R.y), R.z))), F) +
        sunC * vis * raised(max(dot(N, H), 0.0), 900.0) * 900.0 * 0.011 * F;
  }
  iceClear = 1.0 - snow;
  if (snow > 0.0) {
    vec2 g = 0.7 * driftSlope(p);
    vec3 N = normalize(U - vec3(g.x, 0.0, g.y));
    c = mix(c, snowCol(SNOWC * 1.18, N, V, S, p, sunC, vis, amb), snow);
    c = mix(c, vec3(0.13, 0.32, 0.40) / PI * light, 0.75 * broke * snow);
    iceClear *= 1.0 - broke;
  }
  return c;
}

// a slab that has broken off and floats or lies about. x: the point in half sizes, y in metres, n: the face's own normal in the
// body's frame, edge: 1 where two faces meet
vec3 iceSlab(vec3 x, vec3 y, vec3 half_, vec3 n, float edge, vec3 N, vec3 V, vec3 S, vec3 sunC, float vis, vec3 amb, float seed) {
  float fine = clamp(1.5 - px * 60.0, 0.0, 1.0), flat_ = smoothstep(0.75, 0.95, abs(n.y));
  vec3 o = y + seed * vec3(0.31, 0.17, 0.23);
  vec3 rough = vec3(n3(o * 26.0), n3(o * 26.0 + 7.0), n3(o * 26.0 + 15.0)) - 0.5;
  N = normalize(N + (0.10 + 0.05 * (1.0 - flat_)) * fine * rough);
  // it froze from the top down, layer on layer
  if (dot(N, V) < 0.0) N = normalize(N - 1.02 * dot(N, V) * V);
  float nv = max(dot(N, V), 0.0), F = 0.02 + 0.98 * raised(1.0 - nv, 5.0),
        milk = smoothstep(0.35, 0.75, 0.6 * n3(o * 5.0) + 0.4 * n3(o * 17.0)),
        bands = 0.5 + 0.5 * sin(y.y * 420.0 + 5.0 * n3(o * 7.0)), deep = 0.5 - 0.5 * x.y;
  vec3 light = sunC * vis * (0.35 + 0.65 * max(dot(N, S), 0.0)) + amb * (0.65 + 0.35 * N.y),
       through = sunC * vis * raised(max(dot(-V, S), 0.0), 3.0) * 0.5;
  vec3 c = mix(vec3(0.10, 0.36, 0.45), vec3(0.46, 0.68, 0.77),
               0.25 + 0.55 * milk + 0.12 * bands * (1.0 - flat_) - 0.25 * deep * (1.0 - flat_)) /
           PI * (light + through);
  float white = 0.0;
  {
    vec3 u, g;
    float e = cellsAt(o / 0.11 + 0.5 * rough, u, g);
    white = 0.7 * smoothstep(0.05, 0.0, e) * smoothstep(0.35, 0.6, n3(o * 4.0 + 3.0));
    vec3 h;
    e = cellsAt(o / 0.016, u, h);
    white = max(white, 0.35 * fine * smoothstep(0.26, 0.18, length(u)) * step(h.x, 0.05));
  }
  white = max(white, 0.85 * edge * (0.5 + 0.5 * n3(o * 40.0)));
  c = mix(c, vec3(0.78, 0.89, 0.94) / PI * light, min(white, 1.0));
  if (n.y > 0.8)
    c = mix(c, SNOWC * 1.1 / PI * light, smoothstep(0.48, 0.60, n3(o * 2.2) + 0.12 * (n3(o * 30.0) - 0.5)) * (1.0 - edge));
  vec3 R = reflect(-V, N), H = normalize(S + V);
  return mix(c, skyR(vec3(R.x, abs(R.y), R.z)), F) +
         sunC * vis * (raised(max(dot(N, H), 0.0), 240.0) * 3.0 + 0.25 * raised(max(dot(N, H), 0.0), 20.0) * edge);
}

// solid ice with air round it: an icicle. thick: metres of ice behind the surface
vec3 iceRod(vec3 N, vec3 V, vec3 S, vec3 x, float thick, vec3 sunC, float vis, vec3 amb) {
  if (dot(N, V) < 0.0) N = normalize(N - 1.02 * dot(N, V) * V);
  float nv = max(dot(N, V), 0.0), F = 0.02 + 0.98 * raised(1.0 - nv, 5.0);
  vec3 T = refract(-V, N, 0.763), R = reflect(-V, N);
  vec3 ground = SNOWC / PI * (sunC * max(S.y, 0.0) * 0.7 + amb) * 0.8;
  vec3 far = mix(ground, skyR(vec3(T.x, abs(T.y), T.z)), smoothstep(-0.15, 0.15, T.y)),
       mirror = mix(ground, skyR(vec3(R.x, abs(R.y), R.z)), smoothstep(-0.1, 0.1, R.y));
  float milk = 0.22 + 0.38 * smoothstep(0.35, 0.75, n3(x * vec3(70.0, 22.0, 70.0)));
  vec3 c = mix(far * exp(-vec3(5.0, 1.6, 1.0) * thick) * 0.82,
               vec3(0.74, 0.86, 0.93) / PI * (sunC * vis * (0.30 + 0.45 * square(max(dot(-V, S), 0.0))) + amb), milk);
  vec3 H = normalize(S + V);
  return mix(c, mirror, F) + sunC * vis * raised(max(dot(N, H), 0.0), 180.0) * 1.6;
}
