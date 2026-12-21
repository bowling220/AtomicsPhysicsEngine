// Rigid bodies. A shape is one function, the gauge f(x): 1 on the surface, less inside, more outside, and it grows in
// proportion along every ray from the centre. That one function gives the mesh (x = d / f(d)), the normal (its gradient),
// the collision test and the ray hit, for a ball, a crate and any number of different rocks.
// bodies, vec4 per body, places for bodies with the rocks outside the planet's window
const int NB = 224, BV = 5, ROCKS = 608;
// a clump: earth or water you took out of the world. What it is made of stands where a rock keeps its faces
const int ROCK = 1, BALL = 2, CRATE = 3, CAN = 4, SHOVEL = 5, DISC = 6, CLUMP = 7;
// a piece of a palm's trunk, or its crown (palm.glsl). Pieces that still hang together move as one: body.comp, k = 9
const int LOG = 11;
// hollow: grains, water and clumps that fall in stay in, and run out again over the lowest edge
const int BUCKET = 8, CUP = 9, STICK = 10;

bool isBin(int t) { return t == BUCKET || t == CUP; }

const int DISC_SLOT = 97;

// position, orientation, velocity, spin, half sizes, mass (kg)
struct Body {
  vec3 p;
  int type;
  vec4 q;
  vec3 v;
  float wet;
  vec3 w;
  float seed;
  vec3 r;
  float m;
  int id;
};

Body getBody(V4 b, int i) {
  i *= BV;
  vec4 a0 = b.d[i], a1 = b.d[i + 1], a2 = b.d[i + 2], a3 = b.d[i + 3], a4 = b.d[i + 4];
  return Body(a0.xyz, int(a0.w), a1, a2.xyz, a2.w, a3.xyz, a3.w, a4.xyz, a4.w, i / BV);
}

void putBody(V4 b, int i, Body a) {
  i *= BV;
  b.d[i] = vec4(a.p, float(a.type));
  b.d[i + 1] = a.q;
  b.d[i + 2] = vec4(a.v, a.wet);
  b.d[i + 3] = vec4(a.w, a.seed);
  b.d[i + 4] = vec4(a.r, a.m);
}

mat3 rot(vec4 q) {
  vec3 a = q.xyz * 2.0, b = a * q.x, c = a * q.y, d = a * q.z, e = a * q.w;
  return mat3(1.0 - c.y - d.z, b.y + e.z, b.z - e.y, b.y - e.z, 1.0 - b.x - d.z, c.z + e.x, b.z + e.y, c.z - e.x,
              1.0 - b.x - c.y);
}

vec4 turn(vec4 q, vec3 a) {
  vec4 d = 0.5 * vec4(a, 0.0);
  return normalize(q + vec4(d.xyz * q.w + cross(d.xyz, q.xyz), -dot(d.xyz, q.xyz)));
}

// noise in space, and the weathered surface of a boulder: how far it stands off the plain shape, in metres. y: metres in the
// body's own frame
float n3(vec3 p) {
  ivec3 i = ivec3(floor(p));
  vec3 f = p - vec3(i);
  f = f * f * (3.0 - 2.0 * f);
  uvec3 a = uvec3(i) * 1664525u + 1013904223u, b = a + 1664525u;
  return mix(
      mix(mix(pcgOne(a.x, a.y, a.z), pcgOne(b.x, a.y, a.z), f.x), mix(pcgOne(a.x, b.y, a.z), pcgOne(b.x, b.y, a.z), f.x), f.y),
      mix(mix(pcgOne(a.x, a.y, b.z), pcgOne(b.x, a.y, b.z), f.x), mix(pcgOne(a.x, b.y, b.z), pcgOne(b.x, b.y, b.z), f.x), f.y),
      f.z);
}

// what a loose rock is made of
const int LIMESTONE = 0, SANDSTONE = 1, BASALT = 2;

int stoneOf(float seed) {
  float h = hash3(ivec2(int(seed), 5), 6).x;
  return h < 0.40 ? LIMESTONE : h < 0.70 ? SANDSTONE : BASALT;
}

// a seed near this one that gives this kind: for the pieces of a broken rock
float sameStone(float seed, int kind) {
  for (int k = 0; k < 24; k++)
    if (stoneOf(seed + float(k)) == kind) return seed + float(k);
  return seed;
}

// half a number added to the seed: this is a piece of a broken rock, flat faces and sharp edges. RK[1..3].w say which side of it
// is still the old skin
bool isFresh(float seed) { return fract(seed) > 0.25; }

vec3 bedAxis(float seed) {
  vec3 h = hash3(ivec2(int(seed), 8), 6) - 0.5;
  return normalize(vec3(0.9 * h.x, 1.0, 0.9 * h.z));
}

vec3 cellHash(ivec3 c) { return vec3(pcg(uvec3(c + 4096)) >> 8u) / 16777216.0; }

// round holes, at most one in a cell of size 1, in `many` of the cells. xyz: which way is out of the hole, times how steep; w:
// how deep, 0 to 1
vec4 pitsAt(vec3 p, float many) {
  vec4 best = vec4(0.0);
  ivec3 b = ivec3(floor(p - 0.5));
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    vec3 h = cellHash(c);
    if (h.x > many) continue;
    float r = mix(0.22, 0.50, h.y);
    vec3 d = p - vec3(c) - 0.5 - (vec3(h.y, h.z, fract(h.x * 57.0)) - 0.5) * 0.5;
    float l = length(d) / r;
    if (l < 1.0) {
      float w = (1.0 - l * l);
      if (w * r * 2.0 > best.w) best = vec4(d / r * 4.0 * w, w * r * 2.0);
    }
  }
  return best;
}

// the space cut into cells. u: from the middle of the nearest cell, e: its random numbers; gives the distance to the cell's edge
float cellsAt(vec3 p, out vec3 u, out vec3 e) {
  ivec3 b = ivec3(floor(p - 0.5));
  float d1 = 9.0, d2 = 9.0;
  u = vec3(0.0);
  e = vec3(0.5);
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    vec3 h = cellHash(c + 91), d = p - vec3(c) - 0.5 - (h - 0.5) * 0.7;
    float l = dot(d, d);
    if (l < d1) {
      d2 = d1;
      d1 = l;
      u = d;
      e = h;
    } else d2 = min(d2, l);
  }
  return sqrt(d2) - sqrt(d1);
}

float crag(vec3 y, float size, float seed) {
  vec3 q = y / size + vec3(1.7, 3.1, 0.9) * mod(seed, 97.0);
  float a = n3(q * 1.6), r = 1.0 - abs(2.0 * n3(q * 3.1 + 9.0) - 1.0), c = n3(q * 7.3 + 4.0),
        h = 0.24 * (a - 0.58) + 0.10 * (r * r - 0.62) + 0.045 * (c - 0.5);
  int kind = stoneOf(seed);
  if (kind == SANDSTONE) {  // beds of harder and softer stone stand out and fall back in ledges
    float k = dot(q, bedAxis(seed)) * 5.0 + 0.7 * n3(q * 1.1 + 21.0), id = floor(k), f = k - id;
    h = 0.75 * h +
        0.125 * (mix(hash3(ivec2(int(id), 77), 5).x, hash3(ivec2(int(id) + 1, 77), 5).x, smoothstep(0.72, 1.0, f)) - 0.5);
  } else if (kind == LIMESTONE) h -= 0.075 * pitsAt(q * 3.4, 0.45).w;
  else {
    // basalt breaks along planes: every cell of it is cut off at its own slant
    vec3 u, e;
    float edge = cellsAt(q * 1.25, u, e);
    h = 0.75 * h + 0.15 * dot(u, normalize(e - 0.5)) * smoothstep(0.0, 0.22, edge);
  }
  // split: planes and shallow shells, nothing worn
  if (isFresh(seed)) {
    vec3 u, e;
    cellsAt(q * 0.9 + 5.0, u, e);
    float bowl = n3(q * 2.3 + 3.0);
    h = 0.16 * h + 0.10 * dot(u, normalize(e - 0.5)) + 0.05 * (bowl - 0.5) + 0.018 * (n3(q * 11.0) - 0.5);
  }
  return size * h;
}

bool isShelf(int t) { return t == ROCK || t == CRATE; }  // earth stays lying on these

#ifndef FACE
#define FACE(id, k) pc.g.RK.d[(id) * 12 + (k)].xyz
#endif
void cutRock(int id, float seed) {  // choose the 12 faces once, when the rock is made
  for (int k = 0; k < 12; k++) {
    vec3 h = hash3(ivec2(k, int(seed)), 41);
    float y = 1.0 - (float(k) + 0.5) / 6.0, a = float(k) * 2.39996 + (h.x - 0.5) * 0.9, c = sqrt(1.0 - y * y);
    pc.g.RK.d[id * 12 + k] = vec4(normalize(vec3(c * cos(a), y + (h.y - 0.5) * 0.35, c * sin(a))) / (0.72 + 0.28 * h.z), 0.0);
  }
}

void cutShard(int id, float seed) {
  // the faces of a splinter: less even than those of a rock that rolled about
  for (int k = 0; k < 12; k++) {
    vec3 h = hash3(ivec2(k, int(seed)), 43);
    float y = 1.0 - (float(k) + 0.5) / 6.0, a = float(k) * 2.39996 + (h.x - 0.5) * 1.7, c = sqrt(1.0 - y * y);
    pc.g.RK.d[id * 12 + k] = vec4(normalize(vec3(c * cos(a), y + (h.y - 0.5) * 0.7, c * sin(a))) / (0.52 + 0.48 * h.z), 0.0);
  }
}

// xyz: gradient, w: value. x: in the body's own frame, divided by its half sizes
vec4 gauge(Body b, vec3 x) {
  if (b.type == BALL || b.type == CLUMP) {
    float l = max(length(x), 1e-6);
    return vec4(x / l, l);
  }
  if (b.type == STICK || b.type == LOG) {  // rounded rod in local X: (x^8 + (y^2+z^2)^4)^(1/8)
    float x2 = x.x * x.x, q = dot(x.yz, x.yz), a = x2 * x2, c = q * q;
    float s = max(a * a + c * c, 1e-24), f = sqrt(sqrt(sqrt(s)));
    return vec4(vec3(x.x * a * x2, x.yz * c * q) * f / s, f);
  }
  if (b.type == DISC) {  // rounded cylinder, with a wide flight plate and a shallow rim
    float r2 = dot(x.xz, x.xz), y2 = x.y * x.y, r4 = r2 * r2, y4 = y2 * y2;
    float a = r4 * r4, c = y4 * y4, s = max(a + c, 1e-24), f = sqrt(sqrt(sqrt(s)));
    return vec4(vec3(x.x * r4 * r2, x.y * y4 * y2, x.z * r4 * r2) * f / s, f);
  }
  // (r^12 + y^12)^(1/12): an upright tin with a rounded rim
  if (b.type == CAN || isBin(b.type)) {
    float q = max(dot(x.xz, x.xz), 1e-12), y2 = x.y * x.y, a = q * q * q * q * q * q, c = y2 * y2 * y2 * y2 * y2 * y2,
          s = max(a + c, 1e-30), f = pow(s, 1.0 / 12.0);
    return vec4(vec3(x.x / q, 0.0, x.z / q) * a * f / s + vec3(0.0, x.y / max(y2, 1e-12) * c * f / s, 0.0), f);
  }
  // (x^16 + y^16 + z^16)^(1/16): a box with worn edges. A shovel touches things as a thin plank; solidAt cuts its outline out of
  // it
  if (b.type == CRATE || b.type == SHOVEL) {
    vec3 a = x * x;
    a *= a;
    a *= a;
    a *= a;
    float s = max(a.x + a.y + a.z, 1e-30), f = pow(s, 1.0 / 16.0);
    return vec4(a / max(abs(x), 1e-6) * sign(x) * f / s, f);
  }
  if (isFresh(b.seed)) {  // the same with much sharper edges
    float t[12], m = 1e-6, s = 0.0;
    vec3 g = vec3(0.0);
    for (int k = 0; k < 12; k++) {
      t[k] = max(dot(x, FACE(b.id, k)), 0.0);
      m = max(m, t[k]);
    }
    for (int k = 0; k < 12; k++) {
      float q = t[k] / m, q2 = q * q, q4 = q2 * q2, q8 = q4 * q4, q16 = q8 * q8, q31 = q16 * q8 * q4 * q2 * q;
      s += q31 * q;
      g += q31 * FACE(b.id, k);
    }
    float f = sqrt(sqrt(sqrt(sqrt(sqrt(s)))));
    return vec4(g * f / s, f * m);
  }
  // a rock: the smooth largest of 12 flat faces, so it is convex with rounded edges
  float s = 1e-30;
  vec3 g = vec3(0.0);
  for (int k = 0; k < 12; k++) {
    vec3 n = FACE(b.id, k);
    float t = max(dot(x, n), 0.0), t2 = t * t, t4 = t2 * t2, t8 = t4 * t4;
    s += t8;
    g += t4 * t2 * t * n;
  }
  float f = sqrt(sqrt(sqrt(s)));
  return vec4(g * f / s, f);
}

// no point of it is further out
float reach(Body b) {
  if (b.type == LOG) return length(b.r.xy) * 1.03;
  return max(b.r.x, max(b.r.y, b.r.z)) * (b.type == BALL                                                           ? 1.0
                                          : b.type == CLUMP                                                        ? 1.2
                                          : b.type == CRATE                                                        ? 1.66
                                          : b.type == CAN || b.type == SHOVEL || b.type == DISC || b.type == STICK ? 1.10
                                          : isBin(b.type)                                                          ? 1.36
                                                                                                                   : 1.35);
}

vec3 near(vec3 p, vec3 to) { return p; }  // the copy of p nearest to `to` along the repeating shore

// Physics and the water grid still wrap. Rendering shows only one image of each body.
vec3 drawPosition(Body b) { return near(b.p, pc.g.cam); }

float slack = 0.0;  // how far beside a thin handle still counts (picking things up)

bool solidAt(Body b, vec3 x) {
  return b.type != SHOVEL ||
         x.x < -0.32 && length(max(abs(x.xz - vec2(-0.5, 0.0)) - vec2(0.1, 0.5), 0.0) * vec2(1.0, 0.8)) < 0.42 + slack ||
         x.x > 0.5 && (slack > 0.0 || abs(x.x - 0.74) > 0.1 || abs(x.z) > 0.6) || abs(x.z) < 0.24 + slack && x.x < 0.5;
}

// first hit of a ray with a body; the gauge is convex along the ray, so Newton steps from outside never overshoot
bool rayBodyAt(Body b, vec3 centre, vec3 o, vec3 d, out float t, out vec3 x) {
  vec3 c = centre - o;
  float rb = reach(b), m = dot(c, d);
  t = 0.0;
  x = vec3(0.0);
  if (dot(c, c) - m * m > rb * rb || m < -rb) return false;
  mat3 R = rot(b.q);
  vec3 a = (-c * R) / b.r, e = (d * R) / b.r;
  t = max(0.0, m - rb);
  for (int i = 0; i < 8; i++) {
    x = a + e * t;
    vec4 g = gauge(b, x);
    if (g.w < 1.004) return solidAt(b, x);
    float s = dot(g.xyz, e);
    if (s > -1e-3) return false;
    t += (1.0 - g.w) / s;
    if (t > m + rb) return false;
  }
  return true;
}

bool rayBody(Body b, vec3 o, vec3 d, out float t, out vec3 x) { return rayBodyAt(b, near(b.p, o), o, d, t, x); }

bool rayDrawnBody(Body b, vec3 o, vec3 d, out float t, out vec3 x) { return rayBodyAt(b, drawPosition(b), o, d, t, x); }

float surfaceArea(Body b) { return 4.0 * PI * pow(b.r.x * b.r.y * b.r.z, 2.0 / 3.0) * (b.type == CRATE ? 1.8 : 1.0); }

float volume(Body b) {
  return b.r.x * b.r.y * b.r.z *
         (b.type == CRATE                                                      ? 7.2
          : b.type == BALL || b.type == CLUMP                                  ? 4.19
          : b.type == CAN || isBin(b.type) || b.type == STICK || b.type == LOG ? 6.1
          : b.type == SHOVEL                                                   ? 0.45
          : b.type == DISC                                                     ? 1.20
                                                                               : 4.0);
}

// a bucket or cup stands along its own y axis. 0 at the bottom, 1 at the rim: how wide it is inside, as a share of r.x
float binWide(float y) { return mix(0.72, 0.93, y); }

// how much goes in, level with the rim
float binFull(Body b) { return 6.2832 * b.r.x * b.r.x * b.r.y * 0.685 / (DX * DX) * 1048576.0; }

// how wide it is inside as it is drawn (things.glsl)
float binDrawn(int type, float y) { return type == BUCKET ? mix(0.745, 0.945, y) : mix(0.845, 0.885, y); }

float binKg(int type) { return type == BUCKET ? 0.9 : 0.16; }

void binEmpty(int id) {
  for (int k = 0; k < 8; k++) pc.g.BIN.d[8 * id + k] = 0u;
  pc.g.RK.d[id * 12] = pc.g.RK.d[id * 12 + 1] = vec4(0.0);
}

Body makeBody(int id, int type, vec3 p, vec3 v, float size, float seed) {
  vec3 h = hash3(ivec2(int(seed), type), 77);
  Body b;
  b.id = id;
  b.type = type;
  if (type == ROCK) {
    cutRock(id, seed);
  } else
    for (int k = 5; k < 8; k++) pc.g.RK.d[id * 12 + k].w = 0.0;
  b.p = p;
  b.v = v;
  b.seed = seed;
  b.wet = 0.0;
  b.q = normalize(vec4(h - 0.5, 0.4));
  b.w = (h.yzx - 0.5) * 3.0;
  b.r = type == ROCK     ? size * vec3(0.85 + 0.35 * h.x, 0.6 + 0.3 * h.y, 0.8 + 0.4 * h.z)
        : type == CRATE  ? size * vec3(1.0, 0.8, 1.2)
        : type == CAN    ? size * vec3(0.4196, 1.0, 0.4294)
        : type == SHOVEL ? size * vec3(1.0, 0.1014, 0.3297)
        : type == STICK  ? size * vec3(1.0, 0.075, 0.075)
                         : vec3(size);
  if (isBin(type)) {
    binEmpty(id);
    b.r = type == BUCKET ? size * vec3(1.0, 0.93, 1.0) : size * vec3(1.0, 1.25, 1.0);
    b.m = binKg(type);
    b.q = vec4(0, 0, 0, 1);
    b.w = vec3(0);
    return b;
  }
  if (type == DISC) {
    b.r = size * vec3(1.0, 0.0874, 1.0);
    b.m = 0.175;
    b.q = vec4(0, 0, 0, 1);
    b.w = vec3(0);
    return b;
  }
  b.m = volume(b) * (type == ROCK     ? 2600.0
                     : type == BALL   ? 30.0
                     : type == CAN    ? 955.0
                     : type == SHOVEL ? 930.0
                     : type == STICK  ? 620.0
                                      : 420.0);
  return b;
}

// a clump: (dirt, gravel, moss, 1 = water), (its volume in steps of 2^-20 m over one cell, which is exact in a float)
vec4 clumpOf(int id) { return pc.g.RK.d[id * 12]; }

// what goes round a floating ball: drops or crumbs, some of which dip into it and come out again. xyz: where, in half sizes of
// the ball; w: how big
const int MOONS = 18;

vec4 moonOf(int k, float seed, bool water, float spread) {
  vec3 h = hash3(ivec2(k, int(seed)), 1301), g = hash3(ivec2(k, int(seed)), 1302);
  float t = pc.g.time * (water ? 0.55 : 0.32) * (0.6 + 0.8 * h.x) * (g.y < 0.5 ? 1.0 : -1.0) + 6.2832 * h.y,
        tip = (h.z - 0.5) * 2.2,
        far_ = (water ? 1.16 + 0.34 * sin(pc.g.time * (0.5 + 0.7 * g.x) + 6.28 * g.z)
                      : 1.28 + 0.16 * sin(pc.g.time * 0.6 + 6.28 * g.z) + 0.25 * g.x) *
               spread;
  vec3 p = vec3(cos(t), 0.0, sin(t));
  p = vec3(p.x * cos(tip), p.x * sin(tip), p.z);
  float turn_ = 6.2832 * g.x;
  return vec4(p.x * cos(turn_) - p.z * sin(turn_), p.y, p.x * sin(turn_) + p.z * cos(turn_), 1.0) *
         vec4(vec3(far_), (water ? 0.045 + 0.10 * g.y * g.y : 0.020 + 0.065 * g.y * g.y * g.y));
}

// a floating ball's shape: its outline in direction d, before it is stretched; e: the same place in metres over its mean size, so
// lumps do not stretch with it. is: what it is made of
float clod(vec3 d, vec3 e, float seed, vec4 is) {
  if (is.w > 0.5) {
    float t = pc.g.time, r = 1.0 + 0.050 * sin(2.6 * d.x + 2.0 * d.y + 2.3 * t) + 0.045 * sin(3.4 * d.y - 2.9 * t + 2.0 * d.z) +
                             0.035 * sin(4.6 * d.z + 3.0 * d.x + 3.7 * t) +
                             0.010 * sin(11.0 * d.x - 8.0 * d.z + 6.1 * t) * sin(9.0 * d.y + 4.3 * t);
    // the skin reaches out to a drop that comes near
    for (int k = 0; k < MOONS; k++) {
      vec4 m = moonOf(k, seed, true, 1.0);
      float l = length(m.xyz), a = dot(d, m.xyz / l), w = 0.06 + m.w;
      r += 1.5 * m.w * exp(-max(1.0 - a, 0.0) / (w * w * 1.4)) * smoothstep(1.34, 1.02, l);
    }
    return r;
  }
  vec3 q = e * 1.7 + seed * 3.7;
  float a = n3(q), b = n3(q * 2.7 + 9.0), c = n3(q * 5.2 + 21.0), tiny = n3(q * 14.0 + 33.0),
        sand = max(0.0, 1.0 - is.x - is.y - is.z);
  float soft = 0.80 + 0.34 * a + 0.10 * b,
        clods = 0.70 + 0.40 * a + 0.22 * abs(2.0 * b - 1.0) + 0.15 * abs(2.0 * c - 1.0) + 0.04 * tiny,
        tufts = 0.80 + 0.26 * a + 0.12 * b + 0.08 * c + 0.03 * tiny, stones = 0.74 + 0.30 * a;
  {
    vec3 u, g;
    float edge = cellsAt(q * 3.4, u, g);
    stones += 0.20 * smoothstep(0.0, 0.40, edge) + 0.10 * (g.x - 0.5);
  }
  return soft * sand + clods * is.x + tufts * is.z + stones * is.y;
}

// how wide it is along its length when it is pulled out: two heads with a neck between them. long_: length by width
float neck(float y, float long_, vec4 is, float seed) {
  float thin = smoothstep(1.3, 4.5, long_);
  if (thin <= 0.0) return 1.0;
  float y2 = min(y * y, 1.0), w = mix(1.0, (0.62 + 1.25 * y2 * y2), thin);
  // water gathers into beads, earth pulls apart unevenly
  if (is.w > 0.5) {
    float f = min(long_ * 0.7, 20.0);
    return w * (1.0 + 0.16 * thin * sin(y * f + 1.7 * pc.g.time) * (1.0 - y2));
  }
  return w * (1.0 + 0.45 * thin * (n3(vec3(y * long_ * 1.3 + seed, seed, 3.0)) - 0.5));
}

// the body map: which body is on top over each cell, and between which heights. Rebuilt once a frame.
int bodyAt(int i, out float top, out float bottom) {
  uint m = pc.g.MT.d[i];
  top = float(m >> 8) / 65536.0 - 8.0;
  bottom = uintBitsToFloat(pc.g.MB.d[i]);
  return int(m & 255u) - 1;
}
