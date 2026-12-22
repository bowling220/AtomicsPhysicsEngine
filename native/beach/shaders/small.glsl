// The small plants: ferns, seedlings, clover, flowers and dead leaves. Each is a handful of leaves, and a leaf is a strip that
// bends evenly from its root to its tip. tree.vert puts the strips in place; smalllook.glsl cuts the outline out of them and
// colours it.
const int FROND = 0, STEM = 1, LEAF = 2, CLOVER = 3, DAISY = 4, DANDELION = 5, SEEDS = 6, TOOTHED = 7, PETAL = 8, FALLEN = 9,
          CORN = 10, BUTTER = 11, SPIKE = 12;

// 12 a spreading fern, 13 an upright one, 14 seedling, 19 clover, 20 daisies, 21 dandelion, 22 a tall flower of the meadow, 23
// dead leaves sorts of kind 22, kept in the whole part of the plant's third number
const int POPPY = 0, CORNFLOWER = 1, BUTTERCUP = 2, OXEYE = 3, LUPIN = 4;

bool small_(int kind) { return kind >= 12 && kind <= 14 || kind >= 19 && kind <= 23; }

int smallLeaves(int kind, int detail) {
  switch (kind) {
    case 12: return 15;
    case 13: return 10;
    case 14: return 10;
    case 19: return detail == 0 ? 44 : 22;  // far off without their stalks
    case 20: return 26;
    case 21: return 15;
    case 22: return 16;
  }
  return 12;
}

int smallSegments(int kind, int detail) {
  if (kind < 14) return detail == 0 ? 8 : 3;
  return kind == 19 ? 1 : detail > 0 ? 1 : kind == 14 || kind == 22 ? 3 : 2;
}

int smallVertices(int kind, int detail) { return 6 * smallLeaves(kind, detail) * smallSegments(kind, detail); }

// z height, w radius that hold any plant of this kind, for size 1
vec4 smallBox(int kind) {
  vec2 b = kind == 12   ? vec2(0.55, 0.62)
           : kind == 13 ? vec2(0.68, 0.45)
           : kind == 14 ? vec2(0.55, 0.24)
           : kind == 19 ? vec2(0.10, 0.27)
           : kind == 20 ? vec2(0.11, 0.33)
           : kind == 21 ? vec2(0.26, 0.15)
           : kind == 22 ? vec2(0.54, 0.19)
                        : vec2(0.04, 0.36);
  return vec4(0.0, 0.0, b);
}

struct Strip {
  vec3 at;  // where it begins
  vec2 to;  // the way it points, seen from above
  float a0, a1;  // how steeply it rises at its root and at its tip
  float len, wide;
  int what;
};

vec2 headingOf(float turn) { return vec2(cos(6.2831853 * turn), sin(6.2831853 * turn)); }

// a flower or a clover leaf seen from above: a strip as wide as it is long, its middle at c, a little hollow
Strip disc(vec3 c, vec2 to, float r, float tilt, int what) {
  return Strip(c - vec3(to.x, 0.0, to.y) * r * cos(tilt) - vec3(0.0, r * sin(tilt), 0.0), to, tilt - 0.35, tilt + 0.35, 2.0 * r,
               r, what);
}

// a stalk from the ground to c, turned so that its flat side looks at you
Strip stalk(vec3 foot, vec3 c, vec2 eye, float wide) { return Strip(foot, eye, 1.55, 1.59, max(c.y - foot.y, 0.01), wide, STEM); }

// leaf i of a plant; key: the plant's own number, eye: the way to you
Strip leafOf(int kind, int sort_, int i, ivec2 key, vec2 eye) {
  vec3 h = hash3(key, 1201 + i), g = hash3(key, 1301 + i);
  float turn = 0.381966 * float(i) + 0.10 * (h.x - 0.5) + g.x * 0.05;
  if (kind == 12 || kind == 13) {
    bool wide = kind == 12;
    float young = float(i) / float(smallLeaves(kind, 0));  // the youngest stand in the middle, the oldest hang down outside
    vec2 to = headingOf(turn);
    float a0 = (wide ? mix(0.95, 1.42, young) : mix(1.22, 1.50, young)) + 0.12 * (h.y - 0.5);
    return Strip(vec3(to.x, 0.0, to.y) * 0.02, to, a0, a0 - (wide ? mix(1.75, 1.35, young) : mix(1.15, 0.75, young)) - 0.25 * h.z,
                 (wide ? 0.72 : 0.66) * (0.70 + 0.35 * g.y), wide ? 0.115 : 0.080, FROND);
  }
  if (kind == 14) {
    if (i == 0) return stalk(vec3(0.0), vec3(0.0, 0.46, 0.0), eye, 0.0035);
    float up = float(i) / 9.0;
    vec2 to = headingOf(turn);
    return Strip(vec3(0.0, 0.10 + 0.35 * up, 0.0), to, 0.35 + 0.75 * up, -0.35 + 0.8 * up * h.y,
                 mix(0.20, 0.11, up) * (0.8 + 0.4 * h.z), mix(0.046, 0.026, up), LEAF);
  }
  if (kind == 19) {
    int j = i % 22;
    vec3 a = hash3(key, 1201 + j), b = hash3(key, 1301 + j);
    vec3 c = vec3(headingOf(a.x) * 0.25 * sqrt(a.y), 0.035 + 0.055 * a.z).xzy;
    if (i >= 22) return stalk(vec3(c.x, 0.0, c.z), c, eye, 0.0009);
    return disc(c, headingOf(b.x), 0.015 + 0.007 * b.y, 0.45 * (b.z - 0.3), CLOVER);
  }
  if (kind == 20) {
    int j = i < 16 ? i % 8 : (i - 16) % 8;
    vec3 a = hash3(key, 1201 + j), b = hash3(key, 1301 + j);
    vec2 p = headingOf(a.x) * 0.29 * sqrt(a.y);
    vec3 c = vec3(p.x, 0.065 + 0.045 * a.z, p.y);
    if (i < 8) return disc(c, headingOf(b.x), 0.0115 + 0.004 * b.y, 0.5 * b.z, DAISY);
    if (i < 16) return stalk(vec3(p.x, 0.0, p.y), c, eye, 0.0009);
    return Strip(vec3(p.x, 0.002, p.y), headingOf(h.x), 0.60, 0.05, 0.035 + 0.02 * h.y, 0.0075, LEAF);
  }
  if (kind == 21) {
    if (i < 6) {
      int j = i % 3;
      vec3 a = hash3(key, 1201 + j), b = hash3(key, 1301 + j);
      vec2 p = headingOf(a.x) * 0.045 * a.y;
      vec3 c = vec3(p.x, 0.10 + 0.13 * a.z, p.y);
      bool gone = b.x > 0.68;
      if (i < 3)
        return disc(c, gone ? eye : headingOf(b.y), gone ? 0.022 : 0.019, gone ? 1.1 : 0.45 * b.z, gone ? SEEDS : DANDELION);
      return stalk(vec3(p.x, 0.0, p.y), c, eye, 0.0018);
    }
    return Strip(vec3(0.0, 0.004, 0.0), headingOf(turn), 0.75 - 0.4 * h.y, -0.15, 0.10 + 0.05 * h.z, 0.017, TOOTHED);
  }
  if (kind == 22 && sort_ == LUPIN) {
    if (i < 4) {
      int j = i % 2;
      vec3 a = hash3(key, 1201 + j);
      vec3 c = vec3(headingOf(a.x) * 0.055 * float(j), 0.15 + 0.06 * a.y).xzy;
      if (i >= 2) return stalk(vec3(c.x, 0.0, c.z), c, eye, 0.0026);
      return Strip(c, eye, 1.50, 1.62, 0.20 + 0.12 * a.z, 0.021, SPIKE);
    }
    return Strip(vec3(0.0, 0.012 * float(i - 3), 0.0), headingOf(turn), 0.95 - 0.3 * h.y, -0.10, 0.10 + 0.04 * h.z, 0.011, LEAF);
  }
  if (kind == 22 && sort_ != POPPY) {
    if (i < 6) {
      vec3 a = hash3(key, 1201 + i % 3), b = hash3(key, 1301 + i % 3);
      vec2 p = headingOf(a.x) * 0.09 * sqrt(a.y);
      vec3 c = vec3(p.x, (sort_ == BUTTERCUP ? 0.20 : 0.31) + 0.14 * a.z, p.y);
      if (i >= 3) return stalk(vec3(0.6 * p.x, 0.0, 0.6 * p.y), c, eye, 0.0013);
      return disc(c, headingOf(b.x),
                  (sort_ == BUTTERCUP ? 0.0135
                   : sort_ == OXEYE   ? 0.024
                                      : 0.020) *
                      (0.85 + 0.3 * b.y),
                  0.15 + 0.6 * b.z,
                  sort_ == BUTTERCUP ? BUTTER
                  : sort_ == OXEYE   ? DAISY
                                     : CORN);
    }
    return Strip(vec3(0.0, 0.004, 0.0), headingOf(turn), 1.35 - 0.4 * h.y, 0.45, 0.13 + 0.09 * h.z, 0.0055, LEAF);
  }
  if (kind == 22) {
    if (i < 10) {
      int j = i % 2, petal = i / 2 - 1;
      vec3 a = hash3(key, 1201 + j), b = hash3(key, 1301 + j);
      vec2 p = headingOf(a.x) * 0.06;
      vec3 c = vec3(p.x, 0.33 + 0.12 * a.z, p.y);
      if (petal < 0) return stalk(vec3(p.x, 0.0, p.y), c, eye, 0.0016);
      return Strip(c, headingOf(b.x + 0.25 * float(petal) + 0.03 * h.x), 0.25 + 0.35 * b.y, 1.15 + 0.25 * float(petal & 1), 0.043,
                   0.034, PETAL);
    }
    return Strip(vec3(0.0, 0.004, 0.0), headingOf(turn), 1.15 - 0.4 * h.y, 0.15, 0.13 + 0.05 * h.z, 0.032, FROND);
  }
  vec2 p = headingOf(h.x) * 0.31 * sqrt(h.y);
  return Strip(vec3(p.x, 0.006 + 0.016 * h.z, p.y), headingOf(g.x), 0.55 * (g.y - 0.3), -0.55 * (g.z - 0.3), 0.055 + 0.035 * g.y,
               0.021, FALLEN);
}

// a point of the leaf: s from root to tip, side -1 to 1. n: its upper side, across: the way side points
vec3 leafPoint(Strip l, float s, float side, out vec3 n, out vec3 across) {
  float turn = l.a1 - l.a0, a = l.a0 + turn * s;
  if (abs(turn) < 1e-3) turn = 1e-3;
  float out_ = (sin(l.a0 + turn * s) - sin(l.a0)) / turn, up = (cos(l.a0) - cos(l.a0 + turn * s)) / turn;
  across = vec3(-l.to.y, 0.0, l.to.x);
  n = vec3(-sin(a) * l.to.x, cos(a), -sin(a) * l.to.y);
  return l.at + vec3(l.to.x * out_, up, l.to.y * out_) * l.len + across * side * l.wide;
}
