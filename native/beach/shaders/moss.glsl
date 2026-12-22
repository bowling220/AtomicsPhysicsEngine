// Moss, from numbers only. Three things make it read as moss: cushions that swell out of the surface, shoots that stand on them,
// and the way light gets lost between the shoots. The cushions are noise in space, folded into creases, so they sit on any
// surface without seams or stretching. Each shoot is a small leafy rod; a ray from the eye walks through them, as it does in
// grit.glsl. Included by grit.glsl, used for the ground, boulders, rock faces and bark.
#extension GL_EXT_control_flow_attributes : require

// colour; which way it faces; how much of the surface it hides; how much sky it sees; how far the cushion stands out, 0 to 1; how
// much sun gets past the cushions beside it
struct Moss {
  vec3 alb, n;
  float cover, open, high, sun;
};

const float MOSS_SHOOT = 0.0046;  // metres between shoots

// How far the moss swells out, 0 to 1. Noise folded at its middle: round backs with narrow creases between them, in three sizes,
// on turned axes. a: the place on the first pair of axes, bent a little
float mossSwell(vec3 a, float fine) {
  vec3 b = GRIT_TURN * a;
  float big = abs(2.0 * n3(a * 6.5) - 1.0), mid = abs(2.0 * n3(b * 17.0 + 5.0) - 1.0),
        small_ = fine > 0.0 ? abs(2.0 * n3(a * 43.0 + 11.0) - 1.0) : 0.4;
  return 0.42 * smoothstep(-0.25, 0.75, big) + 0.36 * smoothstep(-0.12, 0.70, mid) + 0.22 * mix(0.63, sqrt(small_), fine);
}

// The colours of moss here, at the tips and deep between the shoots: dark green in the wet hollows, yellow green where it grows,
// a little gold where it dries. They run into each other over hand widths
void mossTint(vec3 P, float swell, out vec3 tip, out vec3 deep) {
  vec3 q = GRIT_TURN * P;
  float age = n3(q * 1.7 + 3.0) * 0.6 + n3(q * 6.0 + 8.0) * 0.4,
        dry = smoothstep(0.60, 0.80, n3(q * 2.9 + 30.0) * 0.7 + n3(q * 13.0) * 0.3);
  tip = mix(vec3(0.052, 0.082, 0.020), vec3(0.118, 0.146, 0.030), smoothstep(0.28, 0.72, age + 0.35 * (swell - 0.55)));
  tip = mix(tip, vec3(0.136, 0.124, 0.042), 0.60 * dry);
  deep = tip * vec3(0.25, 0.23, 0.28);
}

// The first shoot a ray meets. How far up the shoot it was hit (0 foot, 1 tip), its normal and a random number; -1: none
float mossShoot(vec3 P, vec3 V, vec3 n, out vec3 sn, out float pick) {
  // the lattice is bent, so its rows do not show
  const float TALL = 1.9;
  float nv = max(dot(V, n), 0.22);
  vec3 a = GRIT_TURN * n, d = GRIT_TURN * -V, x = GRIT_TURN * (P / MOSS_SHOOT);
  x += 1.5 * (vec3(n3(x * 0.31), n3(x * 0.31 + 17.0), n3(x * 0.31 + 41.0)) - 0.5);
  vec3 o = x - d * (1.0 / nv);
  ivec3 c = ivec3(floor(o)), s = ivec3(sign(d));
  vec3 inv = 1.0 / max(abs(d), 1e-4), tn = mix(o - vec3(c), vec3(c) + 1.0 - o, greaterThan(d, vec3(0.0))) * inv;
  float t = 0.0, end = 3.2 / nv;
  sn = n;
  pick = 0.5;
  vec3 ds = d - a * dot(d, a) * (1.0 - 1.0 / TALL);
  float A = dot(ds, ds);
  [[dont_unroll]] for (int k = 0; k < 14 && t < end; k++) {
    uvec3 u = gritHash(c, 0x6d0u);
    vec3 h = unit3(u), e = unit3(pcg(u + 3u));
    vec3 q = o - (vec3(c) + 0.5 + (h - 0.5) * 0.72);
    vec3 qs = q - a * dot(q, a) * (1.0 - 1.0 / TALL);
    float r = 0.27 + 0.23 * e.x, B = dot(qs, ds), D = B * B - A * (dot(qs, qs) - r * r);
    if (D > 0.0) {
      float th = (-B - sqrt(D)) / A;
      vec3 p = q + d * th;
      float along = dot(p, a);
      vec3 side = normalize(cross(a, vec3(0.31, 0.17, 0.93))), other = cross(a, side), out_ = p - a * along;
      // small leaves in a spiral round the stem: gaps between them let the ray pass
      float leaf = cos(5.0 * bearing(dot(out_, side), dot(out_, other)) + 9.0 * along + 6.2832 * e.y);
      if (th > 0.0 && leaf > -0.72) {
        sn = normalize(transpose(GRIT_TURN) * (normalize(out_ + a * 0.02) * (0.75 + 0.25 * leaf) + a * (0.55 + 0.6 * along)));
        pick = e.z;
        float under = dot(o + d * th - x, a);
        return clamp(0.62 + 0.36 * under, 0.0, 1.0) * (0.80 + 0.20 * leaf);
      }
    }
    t = min(tn.x, min(tn.y, tn.z));
    if (tn.x <= t) {
      c.x += s.x;
      tn.x += inv.x;
    } else if (tn.y <= t) {
      c.y += s.y;
      tn.y += inv.y;
    } else {
      c.z += s.z;
      tn.z += inv.z;
    }
  }
  return -1.0;
}

// The moss at P. want: how well it grows here, 0 to 1: where it thins out its edge is ragged, not a pale wash of green. wet: 0 to
// 1
Moss mossAt(vec3 P, vec3 V, vec3 N, float want, float wet) {
  Moss o;
  o.alb = MOSS;
  o.n = N;
  o.cover = 0.0;
  o.open = o.sun = 1.0;
  o.high = 0.5;
  if (want <= 0.01) return o;
  float mid = clamp(1.7 - px * 22.0, 0.0, 1.0), fine = clamp(1.7 - px * 70.0, 0.0, 1.0),
        near = clamp(1.7 - px / MOSS_SHOOT * 3.0, 0.0, 1.0), far = smoothstep(0.30, 0.70, want);
  if (mid <= 0.0) {
    o.cover = far;
    return o;
  }
  const float e = 0.007, TALL = 0.030;
  vec3 a = GRIT_TURN * P;
  a += 0.035 * (n3(GRIT_TURN * a * 7.0) - 0.5);
  float deepen = clamp(1.7 - px / 0.0045, 0.0, 1.0) * smoothstep(0.35, 0.80, want);
  if (deepen > 0.0) {  // the ray goes in between the cushions
    vec3 at, go = GRIT_TURN * slideOf(N, V), sunny = GRIT_TURN * slideOf(N, gritSun);
    float down, tall = TALL * deepen;
    RELIEF(8, go, tall, mossSwell(a + at, 0.0))
    if (dot(N, gritSun) > 0.05) {
      RELIEFSUN(3, at, sunny, tall, mossSwell(a + at, 0.0)) o.sun = mix(1.0, reliefSun, 0.85 * deepen);
      reliefSun = 1.0;
    }
    a += at;
    P += transpose(GRIT_TURN) * at;
  }
  float ragged = want + (want < 0.98 ? 0.42 * (n3(P * 27.0) - 0.5) + 0.26 * (n3(P * 95.0) - 0.5) * fine : 0.0);
  o.cover = mix(far, smoothstep(0.42, 0.54, ragged), mid);
  if (o.cover <= 0.0) return o;
  float swell = mossSwell(a, fine);
  vec3 g =
      transpose(GRIT_TURN) *
      (vec3(mossSwell(a + vec3(e, 0, 0), fine), mossSwell(a + vec3(0, e, 0), fine), mossSwell(a + vec3(0, 0, e), fine)) - swell);
  g *= 0.024 / e;
  g -= N * dot(g, N);
  float rim = smoothstep(0.42, 0.75, ragged);
  o.n = normalize(N - mid * min(1.0, 1.6 / max(length(g), 1e-4)) * g);
  o.high = mix(0.5, swell, mid);
  // less light reaches the creases
  vec3 tip, deep;
  mossTint(P, swell, tip, deep);
  float fold = smoothstep(0.10, 0.72, swell) * (0.6 + 0.4 * rim);
  o.open = mix(1.0, 0.60 + 0.40 * fold, mid);
  float mottle = fine * (1.0 - near) * (n3(P * 150.0) - 0.5);
  o.alb = mix(MOSS, mix(deep, tip, clamp(0.40 + 0.35 * fold + 0.9 * mottle, 0.0, 1.0)), mid);
  if (near > 0.0) {
    vec3 sn;
    float pick, up = mossShoot(P, V, o.n, sn, pick);
    vec3 c = deep * 0.8;
    float see = 0.35;
    // now and then a rusty capsule
    if (up >= 0.0) {
      c = mix(deep, tip * (0.85 + 0.50 * pick), up * up * (1.5 - 0.5 * up));
      see = 0.35 + 0.65 * up;
      if (pick > 0.985) c = mix(c, vec3(0.200, 0.085, 0.030), up);
    }
    o.alb = mix(o.alb, c * 1.30, near);
    o.n = normalize(mix(o.n, up >= 0.0 ? normalize(sn + 1.3 * o.n) : o.n, near));
    o.open *= mix(1.0, see, 0.7 * near);
  }
  // seen flat along the shoots only the bright tips show
  float edge = raised(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
  o.alb *= (1.0 + 0.45 * edge) * mix(1.0, 0.62, wet);
  return o;
}

// Where moss is at home, 0 to 1: shade and damp air, level places more than steep ones. up: the normal's upward part; damp: from
// mossDamp
float mossWant(vec3 x, float up, float damp) {
  return damp <= 0.0 ? 0.0
                     : clamp(damp * (0.30 + 0.95 * smoothstep(-0.35, 0.75, up)) + 0.75 * (n3(x * 2.3 + 20.0) - 0.5) +
                                 0.35 * (n3(x * 7.0) - 0.5),
                             0.0, 1.0) *
                           smoothstep(0.02, 0.15, damp);
}
