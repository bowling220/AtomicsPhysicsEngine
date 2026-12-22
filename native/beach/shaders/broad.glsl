// Trees with a branching crown, grown from numbers like the palms: no mesh, no picture. A trunk splits into limbs, each limb into
// branches, each branch into twigs, and cards of leaves or blossoms sit along the twigs. Metres in the tree's own frame, its foot
// at 0. kinds: 26 cherry in blossom, 27 red maple, 28 green broadleaf, 29 giant of the jungle, 30 birch, 31 bush; 32 to 34 are
// further down height where the trunk splits, limb length, how steep limbs start, how they bend (up or down), trunk radius, size
// of a card; mid, r: the ball its crown fills
struct Broad {
  float fork, limb, lift, bend, thick, size, card, flat_;
  float low, hang;  // where on the trunk the limbs begin; how far twigs hang down
  int key, style, breed;
  bool tall;  // a redwood
  vec3 mid, r;
};

const int LIMBS = 6, SUBS = 5, TWIGS = 4, TWIGN = LIMBS * SUBS * TWIGS;

Broad broadOf(int kind, vec3 h, float size) {
  Broad b;
  b.style = kind - 26;
  b.tall = redwood(kind, h);
  b.breed = breedOf(h);
  b.low = 0.74;
  b.hang = kind == 29 ? 0.0 : 0.35;
  b.size = size;
  b.key = int(h.x * 65521.0) + 7 * int(h.z * 8191.0);
  float a = size * (0.88 + 0.24 * h.y);
  if (b.style == 0) {
    b.fork = 1.5 + 0.5 * h.z;
    b.limb = 3.2;
    b.lift = 0.62;
    b.bend = -0.10;
    b.thick = 0.19;
    b.card = 0.115;
  } else if (b.style == 1) {
    b.fork = 1.6 + 0.7 * h.z;
    b.limb = 2.8;
    b.lift = 0.74;
    b.bend = -0.12;
    b.thick = 0.14;
    b.card = 0.120;
  } else if (b.style == 2) {
    b.fork = 2.4 + 0.9 * h.z;
    b.limb = 3.9;
    b.lift = 0.86;
    b.bend = 0.16;
    b.thick = 0.25;
    b.card = 0.150;
    if (b.breed == 1) {  // willow: twigs like curtains
      b.fork = 2.0 + 0.6 * h.z;
      b.limb = 3.7;
      b.lift = 1.05;
      b.bend = -0.42;
      b.thick = 0.31;
      b.card = 0.170;
      b.hang = 2.9;
    } else if (b.breed == 2) {  // poplar: a narrow column, its limbs all the way up
      b.fork = 9.0 + 2.0 * h.z;
      b.limb = 2.3;
      b.lift = 1.22;
      b.bend = 0.12;
      b.thick = 0.21;
      b.card = 0.170;
      b.low = 0.16;
      b.hang = 0.0;
    } else if (b.breed == 3) {  // acacia: a flat roof
      b.fork = 2.7 + 1.0 * h.z;
      b.limb = 3.9;
      b.lift = 0.92;
      b.bend = -0.44;
      b.thick = 0.20;
      b.card = 0.120;
      b.hang = -0.1;
    } else if (b.breed == 4) b.fork = 3.0 + 1.0 * h.z;
    else if (b.breed == 6) {  // baobab: a barrel with a few short limbs
      b.fork = 5.2 + 1.4 * h.z;
      b.limb = 2.9;
      b.lift = 0.55;
      b.bend = 0.42;
      b.thick = 1.15;
      b.card = 0.120;
    } else if (b.breed == 7) {  // olive: low and gnarled
      b.fork = 1.1 + 0.5 * h.z;
      b.limb = 2.5;
      b.lift = 0.80;
      b.bend = 0.05;
      b.card = 0.115;
    }
  } else if (b.style == 3) {
    b.fork = 7.5 + 2.5 * h.z;
    b.limb = 4.6;
    b.lift = 0.52;
    b.bend = 0.30;
    b.thick = 0.36;
    b.card = 0.200;
  } else if (b.style == 5) {
    b.fork = 0.10;
    b.limb = 0.85;
    b.lift = 0.80;
    b.bend = -0.05;
    b.thick = 0.035;
    b.card = 0.085;
  } else if (b.style == 6) {
    b.fork = 8.5 + 4.5 * h.z;
    b.thick = 0.17;
    b.card = 0.34;
    if (redwood(kind, h)) {
      b.fork = 44.0 + 18.0 * h.z;
      b.thick = 1.12;
      b.card = 1.10;
    }
  } else if (b.style == 7) {
    b.fork = 7.0 + 2.6 * h.z;
    b.thick = 0.048;
    b.card = 0.17;
  } else if (b.style == 8) {
    b.fork = 2.6 + 2.6 * h.z;
    b.thick = 0.22;
    b.card = 0.1;
  } else if (b.style == 9) {
    b.fork = 1.0;
    b.thick = 0.1;
    b.card = 0.1;
  } else {
    b.fork = 3.6 + 1.2 * h.z;
    b.limb = 2.5;
    b.lift = 1.02;
    b.bend = -0.25;
    b.thick = 0.12;
    b.card = 0.095;
  }
  b.fork *= a;
  b.limb *= a;
  b.thick *= a;
  b.card *= sqrt(size);
  if (b.style > 5) {
    b.limb = b.fork * 0.30;
    b.mid = vec3(0.0, b.fork * (b.style == 7 ? 0.72 : 0.52), 0.0);
    if (b.tall) {
      b.mid.y = b.fork * 0.70;
      b.r = b.fork * vec3(0.12, 0.33, 0.12);
      return b;
    }
    if (b.style == 6 && b.breed == 2) {
      b.mid.y = b.fork * 0.76;
      b.r = b.fork * vec3(0.25, 0.22, 0.25);
      return b;
    }
    if (b.style == 6 && b.breed == 3) {
      b.r = b.fork * vec3(0.085, 0.50, 0.085);
      return b;
    }
    b.r = b.fork * (b.style == 6 ? vec3(0.24, 0.54, 0.24) : b.style == 7 ? vec3(0.30, 0.38, 0.30) : vec3(0.02));
    return b;
  }
  float up = b.limb * (sin(b.lift) + 0.4 * b.bend);
  b.mid = vec3(0.0, b.fork + 0.62 * up + 0.22 * b.limb, 0.0);
  b.r = vec3(1.30, 0.80, 1.30) * b.limb;
  if (b.style == 4) b.r = vec3(0.95, 1.20, 0.95) * b.limb;
  if (b.style == 2) {
    if (b.breed == 2) {
      b.mid.y = 0.60 * b.fork + 0.4 * b.limb;
      b.r = vec3(0.62 * b.limb, 0.48 * b.fork + 0.5 * b.limb, 0.62 * b.limb);
    } else if (b.breed == 3) b.r.y = 0.42 * b.limb;
  }
  return b;
}

const vec4 REDWOOD_BOX = vec4(0.0, 0.0, 70.0, 9.0);

// height and radius that hold any tree of this kind
vec4 broadBox(int kind) {
  int s = kind - 26;
  if (s > 4)
    return s == 5   ? vec4(0.0, 0.0, 1.5, 1.5)
           : s == 6 ? vec4(0.0, 0.0, 14.5, 3.9)
           : s == 7 ? vec4(0.0, 0.0, 10.8, 5.5)
                    : vec4(0.0, 0.0, 5.8, 1.3);
  return vec4(0.0, 0.0,
              s == 0   ? 6.6
              : s == 1 ? 7.0
              : s == 2 ? 9.6
              : s == 3 ? 17.0
                       : 9.6,
              s == 0   ? 5.2
              : s == 1 ? 4.6
              : s == 2 ? 6.2
              : s == 3 ? 7.4
                       : 4.0);
}

// the same for a tree whose breed is known
vec4 treeBox(int kind, vec3 h) {
  int b = breedOf(h);
  if (kind == 28)
    return b == 2   ? vec4(0.0, 0.0, 15.0, 2.6)
           : b == 3 ? vec4(0.0, 0.0, 7.2, 6.8)
           : b == 6 ? vec4(0.0, 0.0, 10.5, 5.4)
                    : broadBox(kind);
  if (kind == 32) return b == 1 ? REDWOOD_BOX : b == 3 ? vec4(0.0, 0.0, 14.5, 1.6) : broadBox(kind);
  return broadBox(kind);
}

// a point of it: a + len (d t + c t t / 2); radius at its foot and its end
struct Bough {
  vec3 a, d, c;
  float len, r0, r1;
};

vec3 boughAt(Bough b, float t) { return b.a + b.len * t * (b.d + 0.5 * t * b.c); }

vec3 boughDir(Bough b, float t) { return normalize(b.d + t * b.c); }

float boughThick(Bough b, float t) { return mix(b.r0, b.r1, t); }

Bough boleOf(Broad t) {
  vec3 h = hash3(ivec2(1, t.key), 921) - 0.5;
  Bough b;
  b.a = vec3(0.0, -0.10, 0.0);
  float wild = t.style == 2 && t.breed == 7                     ? 0.9
               : t.style == 2 && (t.breed == 2 || t.breed == 6) ? 0.06
               : t.style < 2                                    ? 0.75
               : t.style == 4                                   ? 0.12
                                                                : 0.30;
  b.d = vec3(h.x * wild, 1.0, h.y * wild);
  b.c = vec3(-h.x, 0.0, -h.y) * wild * 1.3;
  b.len = t.fork + 0.10;
  b.r0 = t.thick * 1.10;
  b.r1 = t.thick * (t.style == 2 && t.breed == 2 ? 0.30 : t.style == 2 && t.breed == 6 ? 0.62 : 0.80);
  return b;
}

Bough limbOf(Broad t, int i) {
  vec3 h = hash3(ivec2(i, t.key), 922), e = hash3(ivec2(i, t.key), 923);
  Bough p = boleOf(t), b;
  bool lead = i == LIMBS - 1;
  float az = float(i) * 2.39996 + (h.x - 0.5) * 0.9, up = lead ? 1.25 : t.lift + (h.y - 0.5) * 0.45;
  vec3 o = vec3(cos(az), 0.0, sin(az));
  b.a = boughAt(p, lead ? 0.995 : t.low + (0.99 - t.low) * float(i) / float(LIMBS));
  b.d = o * cos(up) + vec3(0.0, sin(up), 0.0);
  b.c = vec3(0.0, t.bend * 2.0, 0.0) + (e - 0.5) * vec3(0.9, 0.3, 0.9);
  b.len = t.limb * (lead ? 0.95 : 0.82 + 0.36 * h.z);
  b.r0 = p.r1 * (lead ? 0.78 : 0.62) * (t.style == 2 && t.breed == 6 ? 0.55 : 1.0);
  b.r1 = b.r0 * 0.30;
  return b;
}

// a smaller branch that leaves p at t. turn: which way round it
Bough forkOf(Bough p, float t, float turn, float open, float len, vec3 h) {
  vec3 d = boughDir(p, t), s = normalize(cross(d, vec3(0.13, 1.0, 0.07))), u = cross(s, d);
  Bough b;
  b.a = boughAt(p, t);
  b.d = normalize(d * cos(open) + (s * cos(turn) + u * sin(turn)) * sin(open));
  b.c = p.c * 0.6 + (h - 0.5) * 0.8;
  b.len = len;
  b.r0 = boughThick(p, t) * 0.72;
  b.r1 = b.r0 * 0.28;
  return b;
}

Bough subOf(Broad t, int i, int j) {
  vec3 h = hash3(ivec2(i * 8 + j, t.key), 924);
  Bough l = limbOf(t, i);
  float u = j == SUBS - 1 ? 0.98 : 0.30 + 0.66 * (float(j) + 0.35 + 0.5 * h.x) / float(SUBS);
  return forkOf(l, u, (j & 1) == 0 ? 0.25 + (h.y - 0.5) * 1.5 : 2.9 + (h.y - 0.5) * 1.5,
                j == SUBS - 1 ? 0.15 : 0.80 + 0.35 * (h.z - 0.5), l.len * (0.62 - 0.22 * u), h);
}

Bough twigOf(Broad t, int n) {
  int s = n / TWIGS, k = n % TWIGS;
  vec3 h = hash3(ivec2(n, t.key), 925);
  Bough b = subOf(t, s / SUBS, s % SUBS);
  float u = k == TWIGS - 1 ? 0.97 : 0.28 + 0.66 * (float(k) + 0.3 + 0.6 * h.x) / float(TWIGS);
  Bough w = forkOf(b, u, (k & 1) == 0 ? 0.4 + (h.y - 0.5) * 2.2 : 2.8 + (h.y - 0.5) * 2.2, k == TWIGS - 1 ? 0.12 : 0.85,
                   b.len * (0.66 - 0.22 * u), h);
  w.c.y -= t.hang;
  if (t.hang > 1.0) w.len *= 1.7;
  return w;
}

// how many corners. d: 0 near, 1 and 2 farther: fewer and larger cards
ivec2 boughGrid(int level, int d) {
  return level == 0   ? (d == 0   ? ivec2(12, 14)
                         : d == 1 ? ivec2(5, 7)
                                  : ivec2(2, 4))
         : level == 1 ? (d == 0   ? ivec2(8, 8)
                         : d == 1 ? ivec2(4, 4)
                                  : ivec2(2, 3))
         : level == 2 ? (d == 0   ? ivec2(5, 5)
                         : d == 1 ? ivec2(2, 3)
                                  : ivec2(0))
         : d == 0     ? ivec2(3, 3)
                      : ivec2(0);
}

int cardsOf(int style, int d) { return style == 5 ? (d == 0 ? 1100 : d == 1 ? 300 : 80) : d == 0 ? 5400 : d == 1 ? 1300 : 330; }

float cardGrow(int d) { return d == 0 ? 1.0 : d == 1 ? 1.95 : 3.5; }

int broadCorners(int style, int d) {
  return corners(boughGrid(0, d)) + LIMBS * corners(boughGrid(1, d)) + LIMBS * SUBS * corners(boughGrid(2, d)) +
         TWIGN * corners(boughGrid(3, d)) + 6 * cardsOf(style, d);
}

// how much sun gets to x through the tree's own crown
float broadSun(Broad t, vec3 x, vec3 S) {
  vec3 o = (x - t.mid) / t.r, D = S / t.r;
  float a = dot(D, D), b = dot(o, D), q = b * b - a * (dot(o, o) - 1.0);
  if (q <= 0.0) return 1.0;
  q = sqrt(q);
  return exp(-(t.style < 2 ? 1.6 : 2.2) * max(0.0, (q - b) / a - max(0.0, (-b - q) / a)) / t.limb);
}

// ---- plants of another build, drawn by the same code: 32 fir, 33 bamboo (one clump), 34 cactus. Tubes i with u from foot to
// tip, then cards on them
int tubesOf(int style) { return style == 6 ? 57 : style == 7 ? 9 : 4; }

ivec2 tubeGrid(int style, int i, int d) {
  if (style == 6)
    return i == 0 ? (d == 0 ? ivec2(12, 24) : d == 1 ? ivec2(6, 12) : ivec2(3, 6)) : d == 0 ? ivec2(4, 3) : ivec2(0);
  if (style == 7) return d == 0 ? ivec2(26, 7) : d == 1 ? ivec2(8, 4) : ivec2(3, 3);
  return d == 0 ? ivec2(18, 28) : d == 1 ? ivec2(8, 10) : ivec2(4, 5);
}

int stalkCards(int style, int d) {
  return style == 6 ? (d == 0 ? 3000 : d == 1 ? 800 : 200) : style == 7 ? (d == 0 ? 2600 : d == 1 ? 700 : 170) : 0;
}

int stalkCorners(int style, int d) {
  return corners(tubeGrid(style, 0, d)) + (tubesOf(style) - 1) * corners(tubeGrid(style, 1, d)) + 6 * stalkCards(style, d);
}

vec3 stalk(Broad b, int i, float u, out float r) {  // b.fork: height, b.thick: radius
  vec3 h = hash3(ivec2(i, b.key), 961), e = hash3(ivec2(i, b.key), 962);
  float H = b.fork;
  if (b.style == 6) {
    if (i == 0) {
      // the foot of a redwood spreads
      r = b.thick * (1.02 - u) * (b.tall ? 1.0 + 0.55 * exp(-u * 42.0) + 0.25 * exp(-u * 160.0) : 1.0 + 0.5 * exp(-u * 22.0));
      return vec3(0.02 * H * sin(u * 3.0), H * u - 0.08, 0.0);
    }
    float s = (float(i) - 0.5) / 56.0, y = 0.10 + 0.87 * raised(s, 0.92),
          L = H * 0.27 * raised(1.0 - y, 0.72) * (0.75 + 0.45 * h.x) * smoothstep(0.02, 0.16, y), az = float(i) * 2.39996 + h.y;
    if (b.tall) {
      y = 0.36 + 0.61 * s;
      L = H * 0.125 * raised(1.0 - y, 0.45) * (0.70 + 0.55 * h.x);
    } else if (b.breed == 2) {  // pine: a bare trunk and a rounded, broken crown
      y = 0.56 + 0.40 * s;
      L = H * 0.24 * sqrt(max(1.0 - 1.25 * s * s, 0.0) + 0.02) * (0.55 + 0.70 * h.x);
    } else if (b.breed == 3) {  // cypress: every branch stands close to the trunk and points up
      y = 0.03 + 0.93 * s;
      L = H * 0.075 * raised(1.0 - y, 0.42) * smoothstep(-0.10, 0.14, y) * (0.85 + 0.3 * h.x);
    }
    r = b.thick * (b.tall ? 0.10 : 0.20) * (1.0 - 0.8 * u) * (1.1 - y);
    return vec3(0.02 * H * sin(y * 3.0), H * y - 0.08, 0.0) + vec3(cos(az), 0.0, sin(az)) * L * u +
           vec3(0.0,
                L * ((mix(-0.10, 0.45, y) + (b.breed == 3 ? 1.9 : 0.0)) * u - 0.50 * (1.0 - 0.6 * y) * u * u + 0.26 * u * u * u),
                0.0);
  }
  if (b.style == 7) {
    float a = h.x * 6.2832, tall = H * (0.68 + 0.42 * h.y), lean = 0.22 + 0.5 * e.x;
    vec3 o = vec3(cos(a), 0.0, sin(a));
    r = b.thick * (0.75 + 0.5 * h.z) * (1.0 - 0.80 * u);
    float k = fract(u * 22.0);
    r *= 1.0 + 0.16 * smoothstep(0.10, 0.0, min(k, 1.0 - k));
    return o * (0.25 + 0.85 * sqrt(e.y)) * b.size + vec3(0.0, tall * u * (1.0 - 0.14 * lean * u * u * u) - 0.05, 0.0) +
           o * lean * 0.36 * H * u * u * u;
  }
  float tip = u > 0.90 ? sqrt(max(1.0 - (u - 0.90) * (u - 0.90) / 0.01, 0.0)) : 1.0;
  if (i == 0) {
    r = b.thick * tip * (0.90 + 0.14 * sin(u * 2.6));
    return vec3(0.0, H * u - 0.08, 0.0);
  }
  if (h.x < 0.30 && i > 1) {
    r = 0.0;
    return vec3(0.0, 0.4 * H, 0.0);
  }
  float a = float(i) * 2.2 + e.x * 1.4, y0 = H * (0.34 + 0.28 * h.y), up = H * (0.20 + 0.26 * h.z), q = b.thick * 2.3;
  vec3 o = vec3(cos(a), 0.0, sin(a));
  r = b.thick * 0.62 * tip;
  float s = u * (1.5708 * q + up), t = min(s / q, 1.5708);
  return vec3(0.0, y0, 0.0) + o * (b.thick * 0.5 + q * sin(t)) + vec3(0.0, q * (1.0 - cos(t)) + max(s - 1.5708 * q, 0.0), 0.0);
}

// ---- icicles: on the branches of every tree of the cold land, and in rows under a lip of ice on steep rock (kind 35). They grow
// for a minute or more, snap, fall freely and break; a blast shakes down those near it
const ivec2 ROD = ivec2(6, 7), LIP = ivec2(20, 12);

int iciclesOf(int style, int d) {
  return PL.clime.w < 0.35 || d > 1               ? 0
         : style == 9                             ? (d == 0 ? 34 : 24)
         : style == 5 || style == 7 || style == 8 ? 0
         : d == 0                                 ? 90
                                                  : 40;
}

int ownCorners(int style, int d) {
  return style == 9 ? corners(LIP) : style > 5 ? stalkCorners(style, d) : broadCorners(style, d);
}

// Corners that fall on the same place are worked out once: the index list names the first of them. The draw list (TDR) holds the
// commands, and from word INDEX_AT on the indices: first EVERY in plain order for the plants that share nothing, then one list
// for each kind and detail here
const int INDEX_AT = 1024, EVERY = 131072, LISTS = 10 * 3;

int oneOf(int v, ivec2 g) {
  // the first corner of a sheet that lies where corner v does: cornerOf in tree.vert, the other way round
  int q = v / 6, k = v % 6;
  ivec2 c = ivec2(q % g.x, q / g.x) + ivec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5), e = min(c, g - 1);
  return 6 * (e.y * g.x + e.x) + (c.x > e.x ? (c.y > e.y ? 2 : 1) : c.y > e.y ? 5 : 0);
}

int oneOfMany(int v, ivec2 g) {
  int n = corners(g);
  return v / n * n + oneOf(v % n, g);
}

// with room for the icicles of the coldest land
int listSize(int style, int d) { return ownCorners(style, d) + (d > 1 ? 0 : 90 * corners(ROD)); }

int sharedCorner(int style, int d, int v) {
  int own = ownCorners(style, d), at = 0;
  if (v >= own) return own + oneOfMany(v - own, ROD);
  if (style == 9) return oneOf(v, LIP);
  for (int l = 0; l < (style > 5 ? 2 : 4); l++) {
    ivec2 g = style > 5 ? tubeGrid(style, l, d) : boughGrid(l, d);
    int n = corners(g) * (l == 0 ? 1 : style > 5 ? tubesOf(style) - 1 : l == 1 ? LIMBS : l == 2 ? LIMBS * SUBS : TWIGN);
    if (v - at < n) return at + oneOfMany(v - at, g);
    at += n;
  }
  int k = (v - at) % 6;
  return v - (k == 3 ? 3 : k == 4 ? 2 : 0);  // a card: two triangles, four corners
}

int allCorners(int style, int d) { return ownCorners(style, d) + iciclesOf(style, d) * corners(ROD); }
