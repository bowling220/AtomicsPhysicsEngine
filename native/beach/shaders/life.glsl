// What survival mode holds, hunts and gathers: tools and weapons, birds, fish, food, the camp fire and the plants of wet places.
// Kinds 12 and up, the same ways as gear.glsl: each is one formula, walked by gear.frag with steps of 0.8. Metres. Held tools:
// the middle of the grip is 0, the tool points up (+y), its edge, point or front towards +z. Birds and fish: the middle of the
// body is 0, the head towards +z. All others stand on 0. Include after gear.glsl (which wants shade.glsl and props.glsl).
const int LIFE_KNIFE = 12, LIFE_SPEAR = 13, LIFE_BOW = 14, LIFE_ARROW = 15, LIFE_AXE = 16, LIFE_PICK = 17, LIFE_TORCH = 18,
          LIFE_ROD = 19, LIFE_SONGBIRD = 20, LIFE_CROW = 21, LIFE_DUCK = 22, LIFE_TROUT = 23, LIFE_CARP = 24,
          LIFE_FEATHER = 25, LIFE_FLINT = 26, LIFE_FIBRE = 27, LIFE_MEAT = 28, LIFE_FIRE = 29, LIFE_ROCK = 30,
          LIFE_REEDS = 31, LIFE_FERN = 32, LIFE_LOG = 33, LIFE_STUMP = 34, LIFE_MOUTH = 35,
          LIFE_BLANK = 36, LIFE_CHIP = 37, LIFE_SPARK = 38;

// is the box round its own 0 (held things, birds, fish), or standing on it?
bool lifeCentred(int kind) { return kind <= LIFE_CARP || kind >= LIFE_BLANK; }

// half the size of the box round it
vec3 lifeHalf(int kind) {
  if (kind == LIFE_KNIFE) return vec3(0.030, 0.180, 0.040);
  if (kind == LIFE_SPEAR) return vec3(0.045, 0.870, 0.045);
  if (kind == LIFE_BOW) return vec3(0.035, 0.710, 0.760);
  if (kind == LIFE_ARROW) return vec3(0.030, 0.390, 0.030);
  if (kind == LIFE_AXE) return vec3(0.055, 0.480, 0.135);
  if (kind == LIFE_PICK) return vec3(0.060, 0.560, 0.250);
  if (kind == LIFE_TORCH) return vec3(0.085, 0.540, 0.085);
  if (kind == LIFE_ROD) return vec3(0.050, 1.680, 0.060);
  if (kind == LIFE_SONGBIRD) return vec3(0.135, 0.090, 0.115);
  if (kind == LIFE_CROW) return vec3(0.510, 0.320, 0.320);
  if (kind == LIFE_DUCK) return vec3(0.490, 0.320, 0.360);
  if (kind == LIFE_TROUT) return vec3(0.075, 0.075, 0.200);
  if (kind == LIFE_CARP) return vec3(0.095, 0.125, 0.255);
  if (kind == LIFE_FEATHER) return vec3(0.030, 0.012, 0.105);
  if (kind == LIFE_FLINT) return vec3(0.085, 0.048, 0.075);
  if (kind == LIFE_FIBRE) return vec3(0.140, 0.040, 0.140);
  if (kind == LIFE_MEAT) return vec3(0.290, 0.060, 0.070);
  if (kind == LIFE_FIRE) return vec3(0.560, 0.160, 0.560);
  if (kind == LIFE_ROCK) return vec3(0.210, 0.140, 0.210);
  if (kind == LIFE_REEDS) return vec3(0.560, 0.970, 0.560);
  if (kind == LIFE_FERN) return vec3(0.650, 0.330, 0.650);
  if (kind == LIFE_LOG) return vec3(1.560, 0.290, 0.450);
  if (kind == LIFE_BLANK) return vec3(0.040, 0.622, 0.040);
  if (kind == LIFE_CHIP) return vec3(0.0135, 0.0135, 0.012);
  if (kind == LIFE_SPARK) return vec3(0.014);
  if (kind == LIFE_MOUTH) return vec3(7.200, 4.300, 7.000);  // (see lifeBounds: it reaches down too)
  return vec3(0.520, 0.330, 0.520);
}

// the part of that box the thing fills in its present pose: what is drawn and walked, so that no pixel is spent on empty air
void lifeBounds(int kind, float pose, out vec3 low, out vec3 high) {
  vec3 h = lifeHalf(kind);
  low = vec3(-h.x, lifeCentred(kind) ? 0.0 - h.y : 0.0, -h.z);
  high = vec3(h.x, lifeCentred(kind) ? h.y : 2.0 * h.y, h.z);
  if (kind == LIFE_MOUTH) {
    low = vec3(-7.2, -2.9, -7.0);
    high = vec3(7.2, 5.6, 5.0);
  } else if (kind == LIFE_BOW) {
    low.z = -0.165 - 0.61 * clamp(pose, 0.0, 1.0);
    high.z = 0.035;
  } else if (pose < -0.5 && kind == LIFE_SONGBIRD) {
    low = vec3(-0.036, -0.068, -0.090);
    high = vec3(0.036, 0.046, 0.062);
  } else if (pose < -0.5 && kind == LIFE_CROW) {
    low = vec3(-0.100, -0.180, -0.270);
    high = vec3(0.100, 0.140, 0.180);
  } else if (pose < -0.5 && kind == LIFE_DUCK) {
    low = vec3(-0.125, -0.182, -0.235);
    high = vec3(0.125, 0.170, 0.270);
  }
}

#ifndef GEAR_BOXES
// what a part is made of, after those of gear.glsl
const int LIFE_STONE_F = 16, LIFE_CORD = 17, LIFE_HAFT = 18, LIFE_PALE = 19, LIFE_CHAR = 20, LIFE_GROUND = 21, LIFE_SINEW = 22,
          LIFE_VANE = 23, LIFE_QUILL = 24, LIFE_WRAP = 25, LIFE_FLAME = 26, LIFE_PLUME = 27, LIFE_BEAK = 28, LIFE_LEG = 29,
          LIFE_EYE = 30, LIFE_SCALE = 31, LIFE_FIN = 32, LIFE_FLESH = 33, LIFE_ASH = 34, LIFE_HEARTH = 35, LIFE_LUMP = 36,
          LIFE_REED = 37, LIFE_HEAD = 38, LIFE_LEAF = 39, LIFE_CAP = 40, LIFE_GILL = 41, LIFE_RINGS = 42, LIFE_SNAG = 43,
          LIFE_TEXTILE = 44, LIFE_CLIFF = 45;

vec3 lifeU;            // where on the nearest part: along it, across it, which piece
float lifeGlow = 1.0;  // the torch: how high it burns (gear.frag sets it)

void lifeAdd(float d, int made, vec3 u) {
  if (d < gearNear) {
    gearNear = d;
    gearPart = made;
    lifeU = u;
  }
}

vec3 lifeRand(float seed, int i) { return hash3(ivec2(i, int(fract(seed * 0.1031) * 8191.0)), 1409); }

float lifeEgg(vec3 p, vec3 r) {  // an ellipsoid, near enough
  float k0 = length(p / r), k1 = length(p / (r * r));
  return k0 * (k0 - 1.0) / max(k1, 1e-5);
}

// from a to b, ra thick at a and rb at b
float lifeCone(vec3 p, vec3 a, vec3 b, float ra, float rb) {
  vec3 d = b - a;
  float k = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0);
  return length(p - a - d * k) - mix(ra, rb, k);
}

// the hollows left where flakes came off a flint: 0 on the ridges between them, about 1 in the middle
float lifeFlakes(vec2 p, float cell) {
  vec2 q = p / cell, i = vec2(floor(q.x), floor(q.y));
  float best = 4.0;
  [[dont_unroll]] for (int k = 0; k < 9; k++) {
    vec2 c = i + vec2(float(k % 3 - 1), float(k / 3 - 1));
    vec3 r = hash3(ivec2(int(c.x), int(c.y)), 1411);
    vec2 d = q - c - vec2(r.x, r.y);
    best = min(best, dot(d, d) + 0.25 * r.z);
  }
  return max(1.0 - best * 1.6, 0.0);
}

// cord wound tight round something of radius r along y: the turns lie side by side
float lifeWound(vec3 p, float r, float pitch) {
  float a = bearing(p.z, p.x) * 0.15915494, f = abs(fract(p.y / pitch + a) - 0.5);
  return length(p.xz) - r - 0.22 * pitch * sqrt(max(1.0 - 4.0 * f * f, 0.0));
}

// ---- tools and weapons

// a flint blade from y = a to b, w half wide, t half thick, the edge ragged where it was pressed off
float lifeBlade(vec3 p, float a, float b, float w, float t, float seed) {
  float u = clamp((p.y - a) / (b - a), 0.0, 1.0);
  // leaf shaped: full a third of the way up, a point at the end
  float half_ = w * (0.62 + 0.38 * smoothstep(0.0, 0.35, u)) * (1.0 - u * u * u);
  float chip = lifeFlakes(vec2(p.y + seed, p.z * 0.35), 0.011);
  float zz = p.z - 0.12 * w * sin(u * 3.0 + seed);
  float rim = abs(zz) - half_ + 0.0032 * chip;
  float thick = t * clamp(1.15 - square(zz / max(half_, 1e-3)), 0.12, 1.0) * (1.0 - 0.6 * u);
  float face = abs(p.x) - thick + 0.0028 * lifeFlakes(vec2(p.y, zz) + 7.0 * sign(p.x) + seed, 0.017) * thick / t;
  return max(max(face, rim * 0.6), max(a - p.y, p.y - b));
}

void lifeKnife(vec3 p, float seed) {
  lifeAdd(lifeBlade(p, 0.035, 0.172, 0.027, 0.0075, seed) * 0.8, LIFE_STONE_F, p);
  // grip: a flattened piece of branch, a little waisted, split at the top to take the blade
  float waist = 0.0135 - 0.0018 * sin(clamp((p.y + 0.065) / 0.12, 0.0, 1.0) * PI);
  float grip = length(p.xz * vec2(1.15, 0.85)) - waist + 0.0012 * (n3(p * 90.0 + seed) - 0.5);
  float cut = max(p.y - 0.062, -0.066 - p.y);
  float g = length(max(vec2(grip, cut), 0.0)) + min(max(grip, cut), 0.0) - 0.002;
  lifeAdd(g * 0.85, LIFE_HAFT, p);
  float wrap = max(lifeWound(p * vec3(1.1, 1.0, 0.82), 0.0141, 0.0042), abs(p.y - 0.047) - 0.022);
  lifeAdd(wrap * 0.8, LIFE_CORD, p);
  // two crossed turns round the root of the blade
  float x = max(length(p.xz * vec2(1.3, 0.62)) - 0.0145, min(abs(p.y - 0.068 - p.z * 0.7), abs(p.y - 0.068 + p.z * 0.7)) - 0.0028);
  lifeAdd(x * 0.6, LIFE_CORD, p);
}

void lifeSpear(vec3 p, float seed) {
  float y = p.y;
  // it grew a little crooked
  vec3 q = p - vec3(0.010 * sin(y * 3.1 + seed), 0.0, 0.008 * sin(y * 4.7 + 2.0 * seed)) * smoothstep(0.85, 0.5, y);
  float r = 0.0185 - 0.0030 * (y + 0.85) / 1.7;
  float knot = 0.0035 * max(1.0 - square((y + 0.31) / 0.025), 0.0) + 0.0028 * max(1.0 - square((y - 0.22) / 0.02), 0.0);
  float d = max(length(q.xz) - r - knot, abs(y) - 0.85);
  // where the knife ends the bark, ragged
  float barked = 0.50 + 0.035 * (n3(p * 70.0 + seed) - 0.5) + 0.02 * sin(bearing(q.z, q.x) * 3.0 + seed);
  if (y > barked - 0.05) {
    // the point: long flat strokes of the knife
    float cut = -1.0, rr = r * clamp((0.852 - y) / 0.26, 0.0, 1.0) + 0.0008;
    [[dont_unroll]] for (int i = 0; i < 6; i++) {
      float a = 1.0472 * float(i) + seed + 0.4 * sin(float(i) * 7.0);
      cut = max(cut, q.x * cos(a) + q.z * sin(a) - rr * (1.0 + 0.16 * sin(float(i) * 4.0 + seed)));
    }
    d = max(d, cut);
  }
  if (y < barked && d < 0.02) d += 0.0022 * (n3(p * vec3(260.0, 30.0, 260.0)) - 0.5) - 0.0012;
  int made = y < barked ? GEAR_BARK : y > 0.765 + 0.05 * (n3(p * 55.0) - 0.5) ? LIFE_CHAR : LIFE_PALE;
  if (y < -0.842) made = GEAR_ENDGRAIN;
  lifeAdd(d * 0.8, made, q);
}

void lifeBow(vec3 p, float seed, float pose) {
  float draw = clamp(pose, 0.0, 1.0), H = 0.668 * (1.0 - 0.07 * draw), bend = 0.140 + 0.170 * draw;
  float u = clamp(p.y / H, -1.0, 1.0), au = abs(u);
  float zc = -bend * u * u * (1.15 - 0.15 * u * u);
  float slope = bend * au * (2.3 - 0.6 * u * u) / H;
  float wide = 0.0175 * (1.0 - 0.55 * au * au), thick = 0.0125 * (1.0 - 0.45 * au);
  vec2 s = vec2(abs(p.x) - wide, abs(p.z - zc) / sqrt(1.0 + slope * slope) - thick) + 0.006;
  float limb = length(max(s, 0.0)) + min(max(s.x, s.y), 0.0) - 0.006;
  limb = max(limb, abs(p.y) - H - 0.014);
  // the back is rounded, the grain stands out a little
  if (limb < 0.01) limb += 0.0008 * (n3(p * vec3(300.0, 25.0, 300.0) + seed) - 0.5);
  lifeAdd(limb * 0.75, p.z > zc + 0.55 * thick && au > 0.14 ? LIFE_HAFT : LIFE_PALE, vec3(p.y, p.x, p.z - zc));
  float grip = max(lifeWound(p * vec3(0.85, 1.0, 1.15), 0.0188, 0.0052), abs(p.y) - 0.072);
  lifeAdd(grip * 0.8, LIFE_CORD, p);
  float m = abs(p.y);
  // the string is tied round both tips and runs through your fingers
  float tie = max(length(vec2(p.x, p.z + bend) * vec2(1.0, 0.8)) - 0.0105, abs(m - H + 0.006) - 0.009);
  lifeAdd(tie * 0.8, LIFE_SINEW, p);
  float line = rodTo(vec3(p.x, m, p.z), vec3(0.0, H, -bend - 0.004), vec3(0.0, 0.0, -0.140 - 0.600 * draw), 0.0019);
  lifeAdd(line, LIFE_SINEW, p);
}

// a flight feather standing out from a shaft: along y from a to a + len, out h wide
float lifeFletch(vec3 p, float a, float len, float wide, float seed) {
  float d = 1e3;
  [[dont_unroll]] for (int i = 0; i < 3; i++) {
    float t = 2.0944 * float(i) + 0.6;
    vec2 dir = vec2(cos(t), sin(t));
    float out_ = dot(p.xz, dir), side = dot(p.xz, vec2(-dir.y, dir.x)), u = (p.y - a) / len;
    float h = wide * smoothstep(-0.02, 0.45, u) * (1.0 - smoothstep(0.82, 1.02, u)) + 0.003;
    // barbs that have come apart
    h *= 1.0 - 0.45 * step(0.78, hash3(ivec2(int(floor((p.y - out_ * 0.8) * 150.0)), i), 1417).x);
    float k = max(max(abs(side) - 0.0007, out_ - h), max(-out_, max(a - p.y, p.y - a - len)));
    d = min(d, k);
  }
  return d;
}

void lifeArrow(vec3 p, float seed) {
  float r = 0.0048;
  lifeAdd(max(length(p.xz) - r, max(-0.374 - p.y, p.y - 0.325)), LIFE_PALE, p);
  lifeAdd(lifeBlade(p, 0.305, 0.376, 0.0135, 0.0036, seed) * 0.8, LIFE_STONE_F, p);
  lifeAdd(max(lifeWound(p, 0.0057, 0.0028), abs(p.y - 0.306) - 0.016) * 0.8, LIFE_SINEW, p);
  if (p.y < -0.19) {
    lifeAdd(lifeFletch(p, -0.345, 0.125, 0.022, seed) * 0.9, LIFE_VANE, p);
    lifeAdd(max(lifeWound(p, 0.0054, 0.0024), min(abs(p.y + 0.352), abs(p.y + 0.218)) - 0.006) * 0.8, LIFE_SINEW, p);
  }
  // the nock for the string
  gearNear = max(gearNear, -max(abs(p.x) - 0.0017, p.y + 0.362));
}

// a haft from y = a to b, slightly bent, a swelling at the end of the hand
float lifeHaft(vec3 p, float a, float b, float r, float seed) {
  p.z -= 0.012 * sin((p.y - a) * 4.2) - 0.004;
  float k = r * (1.0 + 0.28 * smoothstep(a + 0.09, a, p.y) + 0.20 * smoothstep(b - 0.16, b, p.y));
  float d = max(length(p.xz * vec2(1.12, 0.90)) - k, max(a - p.y, p.y - b));
  if (d < 0.012) d += 0.0022 * (n3(p * vec3(120.0, 14.0, 120.0) + seed) - 0.5);
  return d * 0.85;
}

// sinew crossed over the joint of head and haft: slanting turns both ways round the y axis of the haft
float lifeLash(vec3 p, float y, float r, float tall) {
  float a = bearing(p.z, p.x), s = p.y - y, slant = 1.3 * (p.x + p.z) + 0.003 * sin(a * 3.0);
  float band = min(abs(abs(s - slant) - 0.012), abs(abs(s + slant) - 0.012)) - 0.0045;
  float ring = min(abs(s - tall), abs(s + tall - 0.004 * sin(a))) - 0.008;
  // single strands, side by side
  float hug = length(p.xz * vec2(1.0, 0.72)) - r - 0.0022 * abs(sin((s + 0.4 * p.x) * 700.0 + a));
  return max(hug, max(min(band, ring), abs(s) - tall - 0.010));
}

void lifeAxe(vec3 p, float seed) {
  lifeAdd(lifeHaft(p, -0.105, 0.440, 0.0165, seed), LIFE_HAFT, p);
  // the head: a ground wedge through the split top, its edge to +z
  vec2 q = vec2(p.z, p.y - 0.372);
  float u = clamp((q.x + 0.065) / 0.185, 0.0, 1.0);
  float tall = 0.028 + 0.028 * u * u, edge = 0.118 - 14.0 * q.y * q.y;
  float thick = 0.031 * sqrt(max(1.0 - 0.9 * u * u, 0.02));
  float side = abs(p.x) - thick, up = abs(q.y + 0.006 * u) - tall, end = max(-0.064 - q.x, q.x - edge);
  float head = max(max(side, up), end * 0.8);
  vec3 c = vec3(side, up, end) + 0.010;
  head = max(head, length(max(c, 0.0)) - 0.010);
  if (head < 0.012) head += 0.0030 * (n3(p * 75.0 + seed) - 0.5) + 0.004 * lifeFlakes(p.zy + seed, 0.022) * (1.0 - u);
  lifeAdd(head * 0.85, LIFE_GROUND, p);
  lifeAdd(lifeLash(p, 0.372, 0.0345, 0.040) * 0.6, LIFE_SINEW, p);
}

void lifePick(vec3 p, float seed) {
  lifeAdd(lifeHaft(p, -0.125, 0.530, 0.0180, seed), LIFE_HAFT, p);
  float z = p.z, au = abs(z) / 0.238;
  vec2 q = vec2(p.x, p.y - 0.468 + 1.15 * z * z);
  // a long stone pecked to eight rough sides, to a point at both ends
  float r = 0.031 * (1.0 - au * au * 0.82) * (z < 0.0 ? 0.95 : 1.0);
  vec2 a = abs(q);
  float head = max(max(a.x * 1.12, a.y * 0.92), (a.x + a.y) * 0.74) - r;
  head = max(head, abs(z) - 0.238);
  if (head < 0.014) head += 0.0050 * (n3(p * 62.0 + seed) - 0.5) + 0.0045 * lifeFlakes(p.zy * vec2(1.0, 1.4) + seed + q.x, 0.024);
  lifeAdd(head * 0.7, LIFE_GROUND, p);
  lifeAdd(lifeLash(p, 0.466, 0.0355, 0.042) * 0.6, LIFE_SINEW, p);
}

void lifeTorch(vec3 p, float seed) {
  lifeAdd(lifeHaft(p, -0.130, 0.250, 0.0150, seed), LIFE_HAFT, p);
  // rags wound round and tied, stiff with pitch
  float u = clamp((p.y - 0.19) / 0.145, 0.0, 1.0);
  float r = 0.022 + 0.022 * sqrt(max(sin(u * 2.7 + 0.25), 0.0));
  float a = bearing(p.z, p.x), fold = abs(fract(p.y * 34.0 + a * 0.3183 + 0.5 * n3(p * 26.0 + seed)) - 0.5);
  float head = max(length(p.xz) - r - 0.010 * fold + 0.003, abs(p.y - 0.265) - 0.072);
  if (head < 0.012) head += 0.004 * (n3(p * 85.0 + seed) - 0.5);
  lifeAdd(head * 0.6, LIFE_WRAP, p);
  lifeAdd(max(lifeWound(p, 0.030, 0.0050), abs(p.y - 0.205) - 0.010) * 0.8, LIFE_CORD, p);
  if (lifeGlow > 0.0 && p.y > 0.24) {
    float t = pc.g.time;
    float v = clamp((p.y - 0.275) / (0.230 * (0.4 + 0.6 * lifeGlow)), 0.0, 1.0);
    vec3 w = p * vec3(30.0, 18.0, 30.0) + vec3(0.0, -t * 7.0, seed);
    float lick = n3(w) - 0.5 + 0.5 * (n3(w * 2.3 + vec3(0.0, -t * 9.0, 0.0)) - 0.5);
    float fr = 0.047 * sqrt(max(1.0 - v, 0.0)) * (0.45 + 0.55 * smoothstep(0.0, 0.22, v));
    vec2 sway = vec2(sin(t * 6.0 - p.y * 24.0), cos(t * 4.7 - p.y * 19.0)) * 0.016 * v;
    float fl = max(length(p.xz - sway) - fr - 0.040 * lick * (0.3 + v), max(0.268 - p.y, p.y - 0.515));
    lifeAdd(fl * 0.45, LIFE_FLAME, vec3(v, lick, 0.0));
  }
}

void lifeRod(vec3 p, float seed) {
  float y = p.y, u = clamp((y + 0.22) / 1.87, 0.0, 1.0);
  vec3 q = p - vec3(0.0, 0.0, -0.035 * u * u * u);  // the thin end hangs a little
  float r = mix(0.0150, 0.0030, u);
  float joint = 0.0016 * max(1.0 - square((fract(y * 3.1 + 0.3) - 0.5) * 0.32 / 0.012), 0.0);
  lifeAdd(max(length(q.xz) - r - joint, max(-0.23 - y, y - 1.65)) * 0.9, LIFE_HAFT, q);
  lifeAdd(max(lifeWound(q, 0.0150, 0.0046), abs(y) - 0.085) * 0.8, LIFE_CORD, q);
  // whippings along it, a ring for the line at each
  float i = clamp(floor((y - 0.34) / 0.40 + 0.5), 0.0, 3.0), at = 0.34 + 0.40 * i;
  float here = mix(0.0150, 0.0030, clamp((at + 0.22) / 1.87, 0.0, 1.0));
  lifeAdd(max(lifeWound(q, here + 0.0006, 0.0030), abs(y - at) - 0.013) * 0.8, LIFE_SINEW, q);
  vec3 g = q - vec3(0.0, at, here + 0.010);
  lifeAdd(length(vec2(length(g.xz) - 0.008, g.y)) - 0.0016, GEAR_IRON, q);
  // the line, from a few turns at the grip out through the rings to the tip and down
  float s = clamp((y - 0.34) / 1.31, 0.0, 1.0);
  float lz = mix(mix(0.0150, 0.0030, clamp((y + 0.22) / 1.87, 0.0, 1.0)) + 0.010, 0.004, s * s);
  lifeAdd(max(length(vec2(q.x, q.z - lz)) - 0.0012, max(0.11 - y, y - 1.652)), LIFE_SINEW, q);
  lifeAdd(max(lifeWound(q, 0.0138, 0.0022), abs(y - 0.125) - 0.015) * 0.8, LIFE_SINEW, q);
}

// ---- birds

// one wing, spread; q: out from the shoulder, up, forward. span, chord: its size. lifts: how the two halves stand
void lifeWing(vec3 q, float span, float chord, float a1, float a2, float fingers, float scale) {
  float mid = span * 0.45;
  q.xy = turned(q.xy, a1);
  if (q.x > mid) {
    vec2 t = turned(vec2(q.x - mid, q.y), a2);
    q = vec3(t.x + mid, t.y, q.z);
  }
  float u = q.x / span;
  float lead = chord * (0.36 - 0.10 * u - 0.55 * smoothstep(0.55, 1.05, u) * u);
  float wide = chord * (1.0 - 0.28 * u - 0.55 * smoothstep(0.62, 1.0, u));
  // the ends of the feathers along the back edge
  float tip = abs(fract(q.x / (chord * 0.17)) - 0.5);
  float trail = lead - wide + chord * 0.085 * tip * tip * 4.0;
  float th = 0.0016 + chord * 0.085 * (1.0 - u) * smoothstep(trail, lead, q.z) * smoothstep(1.0, 0.4, u);
  float d = max(abs(q.y - 0.16 * chord * (1.0 - square(1.0 - 2.0 * clamp((lead - q.z) / max(wide, 0.01), 0.0, 1.0)))) - th,
                max(q.z - lead, trail - q.z));
  d = max(d, max(-q.x, q.x - span * 1.02));
  // long feathers apart at the end, like fingers
  float f = (lead - q.z) / (chord * 0.14);
  float gap = (abs(fract(f) - 0.5) - 0.36) * chord * 0.14;
  if (fingers > 0.5) d = max(d, min((u - 0.74 - 0.04 * sin(f * 9.0)) * span, -gap));
  lifeAdd(d * 0.6 * scale, LIFE_PLUME, vec3(u, (lead - q.z) / chord, 2.0));
}

// size: 0 songbird, 1 crow, 2 duck
void lifeBird(vec3 p, int kind, float seed, float pose) {
  bool duck = kind == LIFE_DUCK, crow = kind == LIFE_CROW;
  float s = duck ? 0.52 : crow ? 0.46 : 0.145;  // length from beak to tail
  bool sits = pose < -0.5;
  vec3 q = p / s;
  q.x = abs(q.x);
  // well clear of a sitting bird nothing more need be asked
  if (sits && dot(q, q) > 0.36) {
    lifeAdd((length(q) - 0.55) * s, LIFE_PLUME, vec3(0.0));
    return;
  }
  // perched, it sits upright; flying, it lies flat
  float tilt = sits ? duck ? 0.10 : 0.42 : 0.04;
  vec3 b = q;
  b.zy = turned(b.zy, -tilt);
  float body = lifeEgg(b - vec3(0.0, -0.005, -0.02), duck ? vec3(0.170, 0.150, 0.295) : vec3(0.130, 0.135, 0.255));
  float breast = lifeEgg(b - vec3(0.0, -0.022, 0.085), duck ? vec3(0.145, 0.138, 0.160) : vec3(0.112, 0.125, 0.150));
  float t = clamp(0.5 - 0.5 * (breast - body) / 0.06, 0.0, 1.0);
  body = mix(body, breast, t) - 0.06 * t * (1.0 - t);
  // the head and its neck
  vec3 hd = duck ? vec3(0.0, sits ? 0.235 : 0.085, sits ? 0.215 : 0.345)
                 : vec3(0.0, sits ? 0.170 : 0.070, sits ? 0.165 : 0.250);
  float neck = lifeCone(q, vec3(0.0, sits ? 0.045 : 0.010, 0.135), hd - vec3(0.0, 0.015, 0.015), duck ? 0.085 : 0.095,
                        duck ? 0.052 : 0.064);
  float head = lifeEgg(q - hd, duck ? vec3(0.064, 0.068, 0.096) : vec3(0.072, 0.072, 0.090));
  t = clamp(0.5 - 0.5 * (head - neck) / 0.05, 0.0, 1.0);
  head = mix(neck, head, t) - 0.05 * t * (1.0 - t);
  t = clamp(0.5 - 0.5 * (head - body) / 0.07, 0.0, 1.0);
  float d = mix(body, head, t) - 0.07 * t * (1.0 - t);
  float region = head < body - 0.015 ? 1.0 : 0.0;
  if (d < 0.02) d += 0.0050 * (n3(q * vec3(60.0, 60.0, 24.0) + seed) - 0.5);
  lifeAdd(d * s * 0.85, LIFE_PLUME, vec3(region > 0.5 ? q.y - hd.y : b.y, b.z, region));
  // beak: two halves with the line between them
  vec3 k = q - hd - vec3(0.0, -0.006, 0.075);
  float beak = duck ? lifeEgg(k - vec3(0.0, -0.016 - 0.10 * k.z, 0.050), vec3(0.036, 0.017 - 0.03 * k.z, 0.085))
                    : lifeCone(k * vec3(1.15, 1.0, 1.0), vec3(0.0), vec3(0.0, crow ? -0.022 : -0.008, crow ? 0.150 : 0.085),
                               crow ? 0.040 : 0.027, 0.004);
  beak = max(beak, 0.0025 - abs(k.y + 0.16 * k.z + (duck ? 0.018 : 0.0)));
  lifeAdd(beak * s * 0.8, LIFE_BEAK, k);
  float eye = length(q - hd - vec3(duck ? 0.056 : 0.062, 0.014, 0.036)) - (duck ? 0.010 : 0.012);
  lifeAdd(eye * s, LIFE_EYE, q - hd);
  // tail: flat feathers in a fan
  vec3 tl = b - vec3(0.0, 0.0, -0.245);
  float back = -tl.z, fan = (sits ? 0.038 : 0.052) + back * (sits ? 0.10 : 0.36);
  float len = duck ? 0.155 : crow ? 0.300 : 0.310;
  float tail = max(abs(tl.y - 0.02 + 0.10 * back + 0.9 * tl.x * tl.x) - 0.0075 - 0.02 * max(0.08 - back, 0.0),
                   max(tl.x - fan, max(-0.06 - back, back - len + 1.6 * tl.x * tl.x + 0.012 * abs(fract(tl.x * 28.0) - 0.5))));
  lifeAdd(tail * s * 0.7, LIFE_PLUME, vec3(tl.x, back, 3.0));
  if (sits) {
    // folded wings hug the sides, their tips crossing over the tail
    vec3 w = b - vec3(duck ? 0.122 : 0.098, 0.022, -0.035);
    w.zy = turned(w.zy, 0.10);
    float taper = smoothstep(0.02, -0.34, w.z);
    w.x += 0.085 * taper + 0.6 * max(w.y, 0.0) * w.y;
    float wing = lifeEgg(w - vec3(0.0, 0.01 * taper, -0.055), vec3(0.038, 0.098 - 0.05 * taper, duck ? 0.255 : 0.275));
    // the long feathers lie in steps
    wing += 0.006 * abs(fract((w.y + 0.28 * w.z) * 22.0) - 0.5) * smoothstep(0.05, -0.15, w.z);
    lifeAdd(wing * s * 0.7, LIFE_PLUME, vec3(w.y, w.z, 4.0));
    // feet
    if (q.y < -0.03) {
      vec3 hip = vec3(0.052, -0.095, -0.015), foot = vec3(0.060, -0.325 + (duck ? 0.04 : 0.0), 0.035);
      float leg = lifeCone(q, hip, vec3(0.062, -0.215, -0.045), 0.026, 0.013);
      leg = min(leg, lifeCone(q, vec3(0.062, -0.215, -0.045), foot, 0.0125, 0.011));
      leg = min(leg, lifeCone(q, foot, foot + vec3(-0.040, -0.010, 0.085), 0.010, 0.005));
      leg = min(leg, lifeCone(q, foot, foot + vec3(0.000, -0.010, 0.095), 0.010, 0.005));
      leg = min(leg, lifeCone(q, foot, foot + vec3(0.045, -0.010, 0.080), 0.010, 0.005));
      leg = min(leg, lifeCone(q, foot, foot + vec3(0.005, -0.012, -0.060), 0.010, 0.004));
      if (duck)  // web
        leg = min(leg, max(abs(q.y - foot.y + 0.010) - 0.004,
                           max(length((q - foot).xz - vec2(0.0, 0.035)) - 0.060, foot.z - q.z)));
      lifeAdd(leg * s * 0.85, LIFE_LEG, q);
    }
  } else {
    float ph = 6.2831853 * pose;
    float a1 = -0.15 - 0.80 * sin(ph), a2 = -0.45 * sin(ph - 1.1) + 0.08;
    float span = duck ? 0.80 : crow ? 0.95 : 0.78, chord = duck ? 0.235 : crow ? 0.310 : 0.290;
    vec3 w = q - vec3(0.085, 0.035, 0.005);
    if (dot(w, w) < square(span * 1.15)) lifeWing(w, span, chord, a1, a2, crow ? 1.0 : 0.0, s);
    else lifeAdd((length(w) - span * 1.1) * s, LIFE_PLUME, vec3(0.0));
    // feet tucked back
    lifeAdd(lifeCone(q, vec3(0.045, -0.105, -0.11), vec3(0.04, -0.085, -0.27), 0.014, 0.007) * s, LIFE_LEG, q);
  }
}

// ---- fish

void lifeFish(vec3 p, int kind, float seed, float pose) {
  bool carp = kind == LIFE_CARP;
  float L = carp ? 0.45 : 0.36;
  // the tail swings, the head hardly moves
  float back = clamp((0.08 - p.z / L) * 1.6, 0.0, 1.0);
  p.x -= pose * L * 0.17 * back * back;
  float u = clamp(0.5 - p.z / L, 0.0, 1.0);  // 0 at the snout, 1 at the end of the tail
  float body = clamp(u / 0.82, 0.0, 1.0);
  float hump = raised(sin(PI * (0.015 + 0.915 * raised(body, carp ? 0.76 : 0.85))), carp ? 0.68 : 0.62);
  float tall = L * (carp ? 0.172 : 0.118) * hump * (1.0 - 0.38 * body) + L * 0.009;
  float wide = tall * (carp ? 0.46 : 0.56) * (1.0 - 0.45 * body * body);
  float yc = L * (carp ? 0.018 : 0.006) * sin(PI * body);
  vec2 c = vec2(p.x / wide, (p.y - yc) / tall);
  float d = (length(c) - 1.0) * wide;
  d = max(d, max(p.z - 0.5 * L, (0.5 - 0.84) * L - p.z));
  // mouth and gill cover
  float gill = abs(length(vec2(p.z - 0.5 * L + L * 0.02, p.y)) - L * 0.215);
  if (abs(p.x) > wide * 0.5) d += 0.0011 * max(1.0 - gill / 0.005, 0.0);
  d += 0.0018 * max(1.0 - abs(p.y - yc + L * 0.022 + (p.z - 0.5 * L) * 0.35) / 0.003, 0.0) * step(0.415 * L, p.z);
  lifeAdd(d * 0.75, LIFE_SCALE, vec3(p.z, (p.y - yc) / tall, L));
  float side = abs(p.x);
  lifeAdd(length(vec3(side - wide * 0.82, p.y - yc - tall * 0.24, p.z - L * 0.415)) - L * 0.019, LIFE_EYE,
          vec3(p.y - yc - tall * 0.24, p.z - L * 0.415, 1.0));
  // fins: thin, with rays
  float ray = 0.0004 * abs(fract(bearing(p.y, p.z + 0.3 * L) * 16.0) - 0.5);
  float end = -(p.z + 0.32 * L);  // behind the root of the tail
  float spread = L * 0.028 + end * (carp ? 0.72 : 0.62);
  float fork = L * 0.18 - end + (carp ? 0.55 : 0.30) * max(L * 0.085 - abs(p.y), 0.0);
  float tail = max(abs(p.x) - 0.0012 + ray, max(max(abs(p.y) - spread, -end - 0.01), -fork));
  float z = p.z / L, y = (p.y - yc);
  float top = max(y - tall - L * (carp ? 0.075 : 0.095) * clamp((0.10 - z) * 9.0, 0.0, 1.0) * clamp((z + (carp ? 0.26 : 0.06)) * (carp ? 4.0 : 9.0), 0.0, 1.0),
                  max(tall * 0.8 - y, max(z - 0.10, (carp ? -0.26 : -0.06) - z) * L));
  float anal = max(-y - tall - L * 0.065 * clamp((-0.14 - z) * 12.0, 0.0, 1.0) * clamp((z + 0.27) * 9.0, 0.0, 1.0),
                   max(tall * 0.7 + y, max(z + 0.14, -0.27 - z) * L));
  float fins = min(tail, max(abs(p.x) - 0.0011 + ray, min(top, anal)));
  if (!carp)  // the little fat fin of a trout
    fins = min(fins, lifeEgg(p - vec3(0.0, yc + tall + 0.004, -0.24 * L), vec3(0.0025, 0.009, 0.016)));
  // paired fins under the belly
  [[dont_unroll]] for (int i = 0; i < 2; i++) {
    float at = i == 0 ? 0.24 : -0.04;
    vec3 f = vec3(side, y, p.z) - vec3(wide * 0.75, -tall * (i == 0 ? 0.55 : 0.80), at * L);
    f.yz = turned(f.yz, -0.55);
    f.xy = turned(f.xy, 0.55);
    fins = min(fins, max(abs(f.x - 0.15 * f.z) - 0.0010 + ray, length((f.yz - vec2(-0.028 * L, -0.062 * L)) * vec2(1.7, 0.9)) - L * 0.062));
  }
  lifeAdd(fins * 0.7, LIFE_FIN, vec3(p.z, y / tall, L));
  if (carp) {  // two barbels at each corner of the mouth
    vec3 m = vec3(side, p.y, p.z);
    lifeAdd(lifeCone(m, vec3(0.010, -0.014, 0.485 * L), vec3(0.020, -0.045, 0.462 * L), 0.0022, 0.0008), LIFE_FIN, vec3(p.z, -1.0, L));
  }
}

// ---- what is picked up

void lifeFeather(vec3 p, float seed) {
  float u = clamp((p.z + 0.098) / 0.196, 0.0, 1.0);
  float y = p.y - 0.003 - 0.010 * square(u - 0.35);
  float x = p.x - 0.006 * sin(u * 2.6);
  lifeAdd(lifeCone(vec3(x, y, p.z), vec3(0.0, 0.0, -0.100), vec3(0.0, 0.0, 0.094), 0.0019, 0.0004), LIFE_QUILL, p);
  float w = (x > 0.0 ? 0.021 : 0.013) * smoothstep(0.14, 0.30, u) * sqrt(max(1.0 - square(clamp((u - 0.55) / 0.45, 0.0, 1.0)), 0.0));
  // barbs that have parted
  float nick = hash3(ivec2(int(floor((p.z - abs(x) * 1.3) * 120.0)), x > 0.0 ? 1 : 0), 1421).x;
  w *= 1.0 - 0.55 * step(0.84, nick);
  lifeAdd(max(max(abs(y + 0.10 * abs(x)) - 0.0008, abs(x) - w), abs(p.z) - 0.098) * 0.8, LIFE_VANE, vec3(x, p.z, 1.0));
}

// a lump with flat breaks: r its half sizes, n how many faces were struck off
float lifeStone(vec3 p, vec3 r, float seed, int n) {
  float d = lifeEgg(p, r);
  [[dont_unroll]] for (int i = 0; i < n; i++) {
    vec3 h = lifeRand(seed, 10 + i), v = normalize(h - 0.5);
    d = max(d, dot(p, v) - (0.55 + 0.30 * lifeRand(seed, 30 + i).x) * length(v * r));
  }
  return d;
}

void lifeFlint(vec3 p, float seed) {
  vec3 q = p - vec3(0.0, 0.036, 0.0);
  float d = lifeStone(q, vec3(0.076, 0.044, 0.064), seed, 9);
  if (d < 0.015) d += 0.011 * lifeFlakes(q.xz + q.y * 0.7 + seed, 0.027) + 0.005 * lifeFlakes(q.xy + 3.0, 0.014) + 0.003 * (n3(q * 70.0) - 0.5) - 0.004;
  lifeAdd(d * 0.75, LIFE_STONE_F, q);
}

void lifeFibre(vec3 p, float seed) {
  float a = bearing(p.z, p.x), R = length(p.xz), d = 1e3, id = 0.0;
  [[dont_unroll]] for (int i = 0; i < 7; i++) {
    vec3 h = lifeRand(seed, 40 + i);
    float k = float(2 + i % 3);
    float r = 0.097 + 0.020 * (h.x - 0.5) * 2.0 + 0.010 * sin(a * k + 6.28 * h.y);
    float y = 0.008 + 0.022 * float(i) / 7.0 + 0.007 * sin(a * (k + 1.0) + 6.28 * h.z);
    float s = length(vec2(R - r, p.y - y)) - 0.0040;
    if (s < d) {
      d = s;
      id = float(i);
    }
  }
  if (d < 0.01) d += 0.0011 * abs(sin(a * 90.0 + (R + p.y) * 900.0));
  lifeAdd(d * 0.7, LIFE_CORD, vec3(a, id, 1.0));
  // the loose ends, and the tie round them all
  lifeAdd(lifeCone(p, vec3(0.092, 0.020, 0.0), vec3(0.135, 0.004, 0.060), 0.0032, 0.0012), LIFE_CORD, vec3(a, 3.0, 1.0));
  vec3 t = p - vec3(-0.097, 0.020, 0.0);
  lifeAdd(max(length(t.xy) - 0.027, abs(t.z) - 0.014 - 0.002 * sin(t.y * 700.0)) * 0.7, LIFE_CORD, vec3(a, 9.0, 1.0));
}

// pose: 0 raw, 1 roasted
void lifeMeat(vec3 p, float seed, float pose) {
  float y = p.y - 0.034;
  float stick = max(length(vec2(y, p.z) - vec2(0.002 * sin(p.x * 11.0), 0.0)) - 0.0075 + 0.003 * smoothstep(0.20, 0.28, p.x),
                    max(-0.28 - p.x, p.x - 0.28));
  lifeAdd(stick * 0.9, p.x > 0.245 ? LIFE_PALE : GEAR_BARK, p);
  float shrink = 1.0 - 0.12 * pose;
  if (lifeRand(seed, 1).x < 0.5) {  // lumps of meat
    [[dont_unroll]] for (int i = 0; i < 3; i++) {
      vec3 h = lifeRand(seed, 50 + i);
      vec3 q = vec3(p.x - (float(i) - 1.0) * 0.088 - 0.012 * (h.x - 0.5), y, p.z);
      q.yz = turned(q.yz, 6.28 * h.y);
      float d = lifeEgg(q, vec3(0.043 + 0.008 * h.z, 0.028, 0.040) * shrink);
      if (d < 0.015) d += (0.010 + 0.006 * pose) * (n3(q * 48.0 + float(i) * 9.0 + seed) - 0.5);
      lifeAdd(d * 0.7, LIFE_FLESH, vec3(q.x, q.y, 0.0));
    }
  } else {  // a fish, opened and cleaned
    float u = clamp((p.x + 0.16) / 0.33, 0.0, 1.0);
    float tall = 0.052 * sqrt(max(sin(PI * (0.08 + 0.86 * u)), 0.0)) * shrink;
    float body = max((length(vec2(y / max(tall, 0.008), p.z / 0.021)) - 1.0) * 0.014, max(-0.16 - p.x, p.x - 0.17));
    float tail = max(abs(p.z) - 0.0025, max(abs(y) - (-0.155 - p.x) * 0.9 - 0.008, max(-0.215 - p.x + 0.4 * max(0.02 - abs(y), 0.0), p.x + 0.15)));
    if (body < 0.015) body += (0.003 + 0.004 * pose) * (n3(p * 70.0 + seed) - 0.5) + 0.0025 * max(1.0 - abs(fract((p.x - abs(y) * 0.6) * 22.0) - 0.5) / 0.09, 0.0) * step(-0.12, p.x);
    lifeAdd(min(body, tail) * 0.7, LIFE_FLESH, vec3(p.x, y, 1.0));
  }
}

// pose: how much of the wood is burnt
void lifeFire(vec3 p, float seed, float pose) {
  float a = bearing(p.z, p.x);
  // stones in a ring, the three nearest looked at
  float n = 11.0, i0 = floor(a * n / 6.2831853 + 0.5);
  [[dont_unroll]] for (int k = -1; k <= 1; k++) {
    float i = mod(i0 + float(k), n);
    vec3 h = lifeRand(seed, 60 + int(i)), h2 = lifeRand(seed, 80 + int(i));
    float t = (i0 + float(k)) * 6.2831853 / n + 0.12 * (h.x - 0.5);
    vec3 q = p - vec3(cos(t) * (0.430 + 0.04 * h.y), 0.050 + 0.02 * h.z, sin(t) * (0.430 + 0.04 * h.y));
    q.xz = turned(q.xz, t + 1.2 * (h2.x - 0.5));
    float d = boxTo(q, vec3(0.058 + 0.028 * h2.y, 0.052 + 0.035 * h.z, 0.088 + 0.022 * h2.z), 0.042);
    q.xy = turned(q.xy, h.z - 0.5);
    d = max(d, dot(q, normalize(h2 - vec3(0.5, 0.1, 0.5))) - 0.055);
    if (d < 0.02) d += 0.022 * (n3(p * 19.0) - 0.5) + 0.006 * (n3(p * 65.0) - 0.5);
    lifeAdd(d * 0.75, LIFE_HEARTH, vec3(q.x, q.y, i));
  }
  // ash and charcoal in the middle
  float ash = p.y - 0.034 * (0.4 + 0.6 * pose) * smoothstep(0.40, 0.10, length(p.xz)) - 0.022 * (n3(p * 24.0 + seed) - 0.5) - 0.006;
  lifeAdd(max(ash * 0.7, length(p.xz) - 0.38), LIFE_ASH, p);
  // crossed logs, their ends in the middle burn away
  [[dont_unroll]] for (int i = 0; i < 5; i++) {
    vec3 h = lifeRand(seed, 100 + i);
    float t = 1.2566 * float(i) + 0.5 * h.x;
    vec3 q = p;
    q.xz = turned(q.xz, t);
    float in_ = -0.04 + 0.19 * pose + 0.05 * h.y, out_ = 0.36 + 0.05 * h.z;
    if (in_ > out_ - 0.04) continue;
    float u = clamp((q.x - in_) / (out_ - in_), 0.0, 1.0);
    float high = mix(0.085 + 0.055 * h.y * (1.0 - pose), 0.052, u);
    float r = (0.030 + 0.012 * h.z) * (1.0 - 0.45 * pose * (1.0 - u));
    float d = max(length(vec2(q.y - high, q.z - 0.012 * sin(q.x * 14.0 + h.x * 6.0))) - r, max(in_ - q.x, q.x - out_));
    if (d < 0.015) d += 0.007 * (n3(q * vec3(16.0, 75.0, 75.0) + float(i)) - 0.5) +
                        0.006 * (1.0 - smoothstep(0.0, 0.22, q.x)) * abs(n3(q * 38.0) - 0.5);
    float burnt = 1.0 - smoothstep(0.02, 0.16 + 0.2 * pose, q.x - in_ + 0.05 * (n3(q * 30.0) - 0.5));
    lifeAdd(d * 0.8, burnt > 0.5 ? LIFE_CHAR : q.x > out_ - 0.008 ? GEAR_ENDGRAIN : GEAR_BARK, vec3(q.y - high, q.z, q.x));
  }
}

// A loose stone. pose says what was broken out: 0 stone of the cave's own limestone, 1 coal, 2 iron ore, 3 copper ore,
// 4 crystal
// six-sided points of quartz standing out from one root, each leaning its own way
void lifeCrystals(vec3 p, float seed) {
  float d = 1e3;
  [[dont_unroll]] for (int i = 0; i < 6; i++) {
    vec3 r = lifeRand(seed, 90 + i);
    float lean = i == 0 ? 0.08 : 0.35 + 0.55 * r.x, to = 1.2566 * float(i) + 1.0 * r.y;
    vec3 up = vec3(sin(lean) * cos(to), cos(lean), sin(lean) * sin(to));
    vec3 q = p - vec3(0.05 * cos(to), 0.0, 0.05 * sin(to)) * float(i > 0);
    float along = dot(q, up);
    vec3 side = normalize(cross(up, vec3(0.0, 0.0, 1.0))), other = cross(up, side);
    vec2 a = abs(vec2(dot(q, side), dot(q, other)));
    float round_ = max(dot(a, vec2(0.866, 0.5)), a.y);
    float wide = 0.020 + 0.022 * r.z * (i == 0 ? 1.6 : 1.0), len = (i == 0 ? 0.23 : 0.09 + 0.11 * r.y);
    float prism = max(round_ - wide, dot(vec2(round_, along - len), vec2(0.80, 0.60)));
    d = min(d, max(prism, -along - 0.04));
  }
  lifeAdd(d * 0.85, LIFE_LUMP, vec3(p.x, p.y, 5.0));
}

void lifeRock(vec3 p, float seed, float pose) {
  int m = int(pose + 0.5);
  if (m == 5) {
    lifeCrystals(p, seed);
    return;
  }
  vec3 q = p - vec3(0.0, 0.110, 0.0);
  float d = lifeStone(q, vec3(0.195, 0.150, 0.180), seed, m == 0 ? 8 : 12);
  if (d < 0.03) {
    if (m == 1) d += 0.016 * abs(n3(q * vec3(19.0, 34.0, 19.0) + seed) - 0.5) - 0.004;  // coal breaks in bright steps
    else d += 0.022 * (n3(q * 16.0 + seed) - 0.5) + 0.008 * (n3(q * 48.0) - 0.5);
    // the beds of the rock show as steps
    if (m == 0) d += 0.009 * smoothstep(0.30, 0.05, abs(fract(q.y * 15.0 + 1.5 * n3(q * 6.0 + seed)) - 0.5));
    if (m == 4) d = max(d, -0.004 + 0.018 * abs(fract(dot(q, vec3(21.0, 9.0, 13.0))) - 0.5) + d);
  }
  lifeAdd(d * 0.75, LIFE_LUMP, vec3(q.x, q.y, float(m)));
}

// ---- plants and fallen wood

void lifeReeds(vec3 p, float seed) {
  const float CELL = 0.135;
  float y = max(p.y, 0.0), h01 = y / 1.9;
  // they sway together, and stand apart more the higher they are
  vec2 wind = vec2(sin(pc.g.time * 1.3 + seed) + 0.3 * sin(pc.g.time * 3.1), 0.4 * sin(pc.g.time * 0.9)) * 0.045 * h01 * h01;
  float splay = 1.0 + 0.55 * h01 * h01;
  vec2 q = (p.xz - wind) / splay, i = vec2(floor(q.x / CELL - 0.5), floor(q.y / CELL - 0.5));
  [[dont_unroll]] for (int k = 0; k < 4; k++) {
    vec2 c = i + vec2(float(k & 1), float(k >> 1));
    vec3 h = hash3(ivec2(int(c.x) + int(seed) * 7, int(c.y)), 1423), h2 = hash3(ivec2(int(c.x), int(c.y) + int(seed)), 1427);
    vec2 at = (c + 0.5 + (h.xy - 0.5) * 0.55) * CELL;
    if (length(at) > 0.35) continue;
    vec2 lean = (h2.xy - 0.5) * 0.20 * h01 * h01;
    float tall = 0.95 + 0.90 * h.z;
    vec2 v = q - at - lean;
    // the stem, thinning upwards
    float stem = max(length(v) - mix(0.0085, 0.0028, clamp(y / tall, 0.0, 1.0)), p.y - tall);
    bool dry = h2.z > 0.72;
    lifeAdd(stem * 0.8, LIFE_REED, vec3(h01, h.x, dry ? 1.0 : 0.0));
    if (h.x > 0.62 && !dry) {  // a seed head
      vec3 m = vec3(v.x, p.y - tall * 0.90, v.y);
      float head = length(m - vec3(0.0, clamp(m.y, -0.060, 0.060), 0.0)) - 0.0165;
      lifeAdd(head * 0.8, LIFE_HEAD, m);
    }
    // a long flat leaf arching away from it
    float t = 6.28 * h2.z, leaf = 0.55 + 0.75 * h2.x, u = clamp(y / leaf, 0.0, 1.0);
    vec2 dir = vec2(cos(t), sin(t)), w = q - at - dir * (0.19 * u * u * u + 0.012);
    float along = dot(w, dir), across = dot(w, vec2(-dir.y, dir.x));
    across = across * cos(u * 2.0) + along * sin(u * 2.0) * 0.4;
    float blade = max(abs(along) * 0.55 - 0.0012, max(abs(across) - 0.012 * (1.0 - u * u) - 0.0006, p.y - leaf));
    lifeAdd(blade * 0.7, LIFE_LEAF, vec3(u, across * 80.0, h.y));
  }
  // beyond the four cells looked at others may be nearer: no long steps inside the clump
  gearNear = min(gearNear, max(length(q) - 0.40, 0.09));
}

void lifeFern(vec3 p, float seed) {
  float a = bearing(p.z, p.x), R = length(p.xz);
  const float N = 9.0;
  float i0 = floor(a * N / 6.2831853);
  [[dont_unroll]] for (int k = -1; k <= 2; k++) {
    float i = mod(i0 + float(k), N);
    vec3 h = lifeRand(seed, 120 + int(i));
    float t = (i0 + float(k) + 0.6 * (h.x - 0.5)) * 6.2831853 / N, len = 0.45 + 0.19 * h.y;
    float r = p.x * cos(t) + p.z * sin(t), s = p.z * cos(t) - p.x * sin(t);
    if (r < -0.04) continue;
    float u = clamp(r / len, 0.0, 1.0);
    float rise = 0.55 + 0.75 * h.z;
    float y = len * (rise * u - (rise - 0.10) * u * u) + 0.02, slope = rise - 2.0 * (rise - 0.10) * u;
    float lift = (p.y - y) / sqrt(1.0 + slope * slope);
    lifeAdd(max(length(vec2(lift, s)) - 0.0045 * (1.0 - 0.7 * u), r - len) * 0.8, LIFE_REED, vec3(u, 0.5, 0.0));
    // leaflets: long narrow ones side by side, shorter toward the tip
    float as_ = abs(s), wide = len * 0.24 * sqrt(max(sin(PI * (0.06 + 0.94 * u)), 0.0)) * (1.0 - 0.3 * u);
    float f = (r - as_ * 0.55) / 0.034, part = abs(fract(f) - 0.5);
    float teeth = 0.0165 * (1.0 - 0.75 * as_ / max(wide, 0.01)) - part * 0.034 + 0.002 * abs(fract(as_ * 90.0) - 0.5);
    float leaf = max(abs(lift + 0.35 * as_ * as_ / len + 0.10 * as_ - 0.004 * part) - 0.0010,
                     max(max(as_ - wide, -teeth), max(0.035 - r, r - len)));
    lifeAdd(leaf * 0.6, LIFE_LEAF, vec3(u, (part - 0.5) * 2.0 * sign(s), as_ / max(wide, 0.01) + 2.0));
  }
  lifeAdd(lifeEgg(p - vec3(0.0, 0.015, 0.0), vec3(0.085, 0.050, 0.085)) + 0.02 * (n3(p * 40.0) - 0.5), LIFE_SNAG, p);
}

// a shelf of fungus: out along +x from where it grows
void lifeShelf(vec3 q, float r, float id) {
  float u = length(q.xz) / r;
  float cap = max(length(vec2(max(length(q.xz) - r * (0.92 + 0.08 * sin(bearing(q.z, q.x) * 5.0 + id)), 0.0), q.y + 0.22 * r * u * u)) - r * 0.11 * (1.35 - u),
                  -q.x - 0.01);
  lifeAdd(cap * 0.8, q.y + 0.22 * r * u * u < -0.02 * r ? LIFE_GILL : LIFE_CAP, vec3(u, id, q.y));
}

void lifeLog(vec3 p, float seed) {
  vec3 q = p - vec3(0.0, 0.195, 0.015 * sin(p.x * 1.7 + seed));
  float r = 0.195 - 0.018 * (q.x + 1.5) / 3.0 + 0.020 * (n3(vec3(q.x * 2.2, seed, 0.0)) - 0.5);
  float ang = bearing(q.z, q.y), rad = length(q.yz);
  if (rad > 0.34) {  // well clear of it and of all that grows on it
    lifeAdd(rad - 0.31, GEAR_BARK, vec3(rad, q.x, ang));
    return;
  }
  // deep furrows along it
  float furrow = abs(n3(vec3(q.x * 3.0, q.y * 24.0, q.z * 24.0) + seed) - 0.5);
  float d = rad - r - 0.026 * (min(furrow * 3.5, 1.0) - 0.6);
  // bark has come off in one patch
  bool bare = n3(vec3(q.x * 2.1, ang * 1.2, seed + 5.0)) > 0.66;
  if (bare) d = rad - r + 0.012 + 0.004 * (n3(q * vec3(8.0, 60.0, 60.0)) - 0.5);
  // the ends: broken, with splinters, and rotted hollow
  float jag = 0.11 * (n3(vec3(q.y * 34.0, q.z * 34.0, seed)) - 0.5) + 0.07 * (n3(vec3(q.y * 11.0, q.z * 11.0, q.x)) - 0.5);
  float end = max(q.x - 1.47 - jag, -1.48 - q.x + 0.5 * jag);
  float hollow = rad - 0.085 - 0.04 * n3(q * 13.0) + max(1.14 - abs(q.x), 0.0) * 0.6;
  d = max(max(d, end * 0.45), -hollow);
  int made = end > -0.02 ? LIFE_RINGS : -hollow > d - 0.004 ? LIFE_SNAG : bare ? LIFE_PALE : GEAR_BARK;
  lifeAdd(d * 0.75, made, vec3(rad, q.x, ang));
  // stubs of branches
  float s = lifeCone(p, vec3(-0.55, 0.30, 0.05), vec3(-0.68, 0.52, 0.17), 0.055, 0.032);
  s = max(s, dot(p - vec3(-0.65, 0.47, 0.14), vec3(-0.5, 0.82, 0.28)));
  s = min(s, lifeCone(p, vec3(0.62, 0.26, -0.08), vec3(0.74, 0.34, -0.34), 0.048, 0.025));
  if (s < 0.02) s += 0.012 * (n3(p * 33.0) - 0.5);
  lifeAdd(s * 0.8, GEAR_BARK, vec3(0.2, p.x, 0.0));
  // cushions of moss along its back
  if (q.y > 0.05) {
    float patch_ = smoothstep(0.42, 0.66, n3(vec3(q.x * 3.3, q.z * 5.0, seed + 9.0)));
    float m = rad - r - 0.040 * patch_ - 0.012 * (n3(q * 40.0) - 0.5) + 0.012;
    lifeAdd(max(max(m, 0.07 - q.y), abs(q.x) - 1.40) * 0.7, LIFE_SNAG, vec3(q.x, -1.0, 0.0));
  }
  // bracket fungi on the front
  [[dont_unroll]] for (int i = 0; i < 3; i++) {
    float x = 0.10 + 0.17 * float(i), up = 0.205 + 0.045 * float(i % 2);
    vec3 m = p - vec3(x, up - 0.045 * float(i), 0.165 + 0.015 * float(i));
    if (dot(m, m) < 0.03) lifeShelf(vec3(m.z, m.y, -m.x), 0.095 - 0.020 * float(i), float(i));
  }
}

void lifeStump(vec3 p, float seed) {
  float a = bearing(p.z, p.x), R = length(p.xz), y = p.y;
  // roots flaring out at the foot
  float flare = square(max(1.0 - y / 0.22, 0.0)) * (0.05 + 0.20 * raised(0.5 + 0.5 * sin(a * 5.0 + seed + 0.7 * sin(a * 2.0)), 3.0));
  float r = 0.235 + flare - 0.02 * y + 0.018 * sin(a * 3.0 + seed);
  float furrow = abs(n3(vec3(a * 11.0, y * 3.5, seed)) - 0.5);
  float d = (R - r - 0.030 * (min(furrow * 3.5, 1.0) - 0.6)) * 0.6;
  // broken off: tall splinters on one side
  float top = 0.37 + 0.13 * smoothstep(-0.2, 0.9, sin(a + seed)) * smoothstep(0.09, 0.19, R) +
              0.065 * (n3(p * vec3(17.0, 0.0, 17.0) + seed) - 0.5) + 0.028 * (n3(p * vec3(55.0, 0.0, 55.0)) - 0.5);
  float d2 = (y - top) * 0.35;
  d = max(d, d2);
  int made = d2 > -0.008 ? LIFE_RINGS : GEAR_BARK;
  lifeAdd(d * 0.85, made, vec3(R, y, a));
  float moss = max(R - r - 0.016 - 0.014 * (n3(p * 45.0) - 0.5), y - 0.03 - 0.30 * smoothstep(0.40, 0.72, n3(p * 8.0 + seed)));
  moss = max(moss, (0.45 - n3(p * 11.0 + 3.0)) * 0.12);  // in patches
  lifeAdd(max(moss, r - 0.05 - R) * 0.6, LIFE_SNAG, vec3(p.x, -1.0, 0.0));
  // shelves on the side, little caps at the foot
  [[dont_unroll]] for (int i = 0; i < 4; i++) {
    float t = 1.9 + 0.33 * float(i) - 0.2 * float(i % 2), h = 0.30 - 0.055 * float(i), rr = 0.225;
    vec3 m = p - vec3(cos(t) * rr, h, sin(t) * rr);
    if (dot(m, m) > 0.02) continue;
    m.xz = turned(m.xz, t);
    lifeShelf(m, 0.085 - 0.012 * float(i % 3), float(i));
  }
  [[dont_unroll]] for (int i = 0; i < 6; i++) {
    vec3 h = lifeRand(seed, 140 + i);
    float t = 0.2 + 1.6 * h.x, rr = 0.34 + 0.12 * h.y, tall = 0.035 + 0.050 * h.z;
    vec3 m = p - vec3(cos(t) * rr, 0.0, sin(t) * rr);
    if (dot(m, m) > 0.03) continue;
    lifeAdd(lifeCone(m, vec3(0.0), vec3(0.008, tall, 0.0), 0.0075, 0.0055), LIFE_GILL, vec3(0.5, float(i), 0.0));
    vec3 c = m - vec3(0.008, tall, 0.0);
    float cap = max(lifeEgg(c, vec3(0.028, 0.022, 0.028)), -c.y);
    lifeAdd(cap * 0.8, LIFE_CAP, vec3(length(c.xz) / 0.028, float(i), c.y));
  }
}

#include "mouth.glsl"
#include "carve.glsl"

float lifeDist(int kind, vec3 p, float seed, float pose) {
  // from well outside, the box is near enough and costs nothing
  vec3 h = lifeHalf(kind);
  vec3 o = abs(p - vec3(0.0, lifeCentred(kind) ? 0.0 : h.y, 0.0)) - h;
  float far = length(max(o, 0.0));
  if (kind == LIFE_MOUTH) {
    vec3 low, high;
    lifeBounds(kind, pose, low, high);
    far = length(max(max(low - p, p - high), 0.0));
  }
  gearNear = 1e3;
  gearPart = LIFE_HAFT;
  lifeU = p;
  if (far > 0.08) return far;
  if (kind == LIFE_KNIFE) lifeKnife(p, seed);
  else if (kind == LIFE_SPEAR) lifeSpear(p, seed);
  else if (kind == LIFE_BOW) lifeBow(p, seed, pose);
  else if (kind == LIFE_ARROW) lifeArrow(p, seed);
  else if (kind == LIFE_AXE) lifeAxe(p, seed);
  else if (kind == LIFE_PICK) lifePick(p, seed);
  else if (kind == LIFE_TORCH) lifeTorch(p, seed);
  else if (kind == LIFE_ROD) lifeRod(p, seed);
  else if (kind <= LIFE_DUCK) lifeBird(p, kind, seed, pose);
  else if (kind <= LIFE_CARP) lifeFish(p, kind, seed, pose);
  else if (kind == LIFE_FEATHER) lifeFeather(p, seed);
  else if (kind == LIFE_FLINT) lifeFlint(p, seed);
  else if (kind == LIFE_FIBRE) lifeFibre(p, seed);
  else if (kind == LIFE_MEAT) lifeMeat(p, seed, pose);
  else if (kind == LIFE_FIRE) lifeFire(p, seed, pose);
  else if (kind == LIFE_ROCK) lifeRock(p, seed, pose);
  else if (kind == LIFE_REEDS) lifeReeds(p, seed);
  else if (kind == LIFE_FERN) lifeFern(p, seed);
  else if (kind == LIFE_LOG) lifeLog(p, seed);
  else if (kind == LIFE_MOUTH) lifeMouth(p, seed, pose);
  else if (kind == LIFE_BLANK) lifeBlank(p, seed, pose);
  else if (kind == LIFE_CHIP) lifeChip(p, seed);
  else if (kind == LIFE_SPARK) lifeAdd(length(p) - (pose > 1.5 ? 0.0022 : 0.0025 + 0.0025 * pose), LIFE_PALE, p);
  else lifeStump(p, seed);
  return gearNear;
}

// ---- what it is made of

// the colour of each part and nothing else: all that shows from far off
vec3 lifeFlat(int made, int kind, float seed) {
  if (made < 16) {
    const vec3 C[16] = vec3[](vec3(0.23, 0.22, 0.20), vec3(0.15, 0.06, 0.02), vec3(0.10, 0.07, 0.045), vec3(0.14, 0.11, 0.075),
                              vec3(0.16, 0.14, 0.09), vec3(0.18, 0.15, 0.10), vec3(0.07, 0.075, 0.045), vec3(0.075, 0.052, 0.03),
                              vec3(0.09, 0.08, 0.075), vec3(0.11, 0.05, 0.02), vec3(0.075, 0.058, 0.04), vec3(0.20, 0.14, 0.08),
                              vec3(0.18, 0.14, 0.07), vec3(0.13, 0.10, 0.065), vec3(0.19, 0.13, 0.07), vec3(0.08, 0.05, 0.035));
    return C[made];
  }
  const vec3 D[29] = vec3[](
      vec3(0.07, 0.065, 0.06), vec3(0.17, 0.12, 0.065), vec3(0.13, 0.085, 0.045), vec3(0.42, 0.30, 0.16), vec3(0.025, 0.018, 0.012),
      vec3(0.085, 0.095, 0.08), vec3(0.20, 0.14, 0.07), vec3(0.22, 0.20, 0.17), vec3(0.45, 0.42, 0.34), vec3(0.035, 0.027, 0.02),
      vec3(0.9, 0.4, 0.1), vec3(0.10, 0.075, 0.05), vec3(0.10, 0.08, 0.05), vec3(0.15, 0.09, 0.05), vec3(0.004, 0.004, 0.004),
      vec3(0.14, 0.14, 0.09), vec3(0.11, 0.09, 0.05), vec3(0.25, 0.06, 0.045), vec3(0.11, 0.10, 0.09), vec3(0.14, 0.13, 0.115),
      vec3(0.10, 0.09, 0.08), vec3(0.10, 0.14, 0.035), vec3(0.09, 0.045, 0.02), vec3(0.05, 0.085, 0.015), vec3(0.18, 0.09, 0.04),
      vec3(0.36, 0.28, 0.17), vec3(0.20, 0.13, 0.065), vec3(0.04, 0.055, 0.012), vec3(0.14, 0.11, 0.07));
  vec3 c = D[made - 16];
  if (made == LIFE_PLUME) c = kind == LIFE_CROW ? vec3(0.010, 0.010, 0.013) : kind == LIFE_DUCK ? vec3(0.17, 0.14, 0.11) : vec3(0.11, 0.072, 0.04);
  if (made == LIFE_CLIFF) c = lifeU.z < 0.3 && abs(lifeU.x) < 2.0 && lifeU.y < 2.2 ? vec3(0.008) : vec3(0.19, 0.17, 0.13);
  if (made == LIFE_LUMP) {
    int m = int(lifeU.z);
    c = m == 1 ? vec3(0.014) : m == 2 ? vec3(0.12, 0.065, 0.045) : m == 3 ? vec3(0.07, 0.17, 0.11) : m >= 4 ? vec3(0.45, 0.45, 0.52) : vec3(0.24, 0.22, 0.175);
  }
  return c;
}

// rows of overlapping feathers or scales: how far under the next one down a place is (0 at a free edge, 1 deep under)
vec2 lifeRows(vec2 u) {
  float row = floor(u.y);
  u.x += 0.5 * mod(row, 2.0) + 0.3 * hash3(ivec2(int(row), 3), 1431).x;
  float col = floor(u.x), fx = u.x - col - 0.5, edge = fract(u.y) - 1.6 * fx * fx;
  if (edge < 0.0) {
    row -= 1.0;
    edge += 1.0;
  }
  return vec2(clamp(edge, 0.0, 1.0), hash3(ivec2(int(col), int(row)), 1433).x);
}

float lifeGloss;  // how much the feathers shine

vec3 lifePlumage(int kind, float seed, vec3 p, float foot) {
  float s = kind == LIFE_DUCK ? 0.52 : kind == LIFE_CROW ? 0.46 : 0.145;
  float region = lifeU.z, mottle = gearFine(p / s + seed, 16.0, foot / s), fine = gearFine(p / s, 55.0, foot / s);
  vec3 c;
  lifeGloss = 0.0;
  // the feathers themselves: rows down the body, long ones on wing and tail
  vec2 at = region == 2.0 ? vec2(lifeU.x * 17.0, lifeU.y * 3.2)
            : region == 3.0 ? vec2(lifeU.x * 30.0, lifeU.y * 9.0)
            : region == 4.0 ? vec2(lifeU.x * 26.0, -lifeU.y * 11.0)
                            : vec2(bearing(p.x, p.y) * (region == 1.0 ? 9.0 : 7.0), -p.z / s * (region == 1.0 ? 24.0 : 15.0));
  vec2 f = lifeRows(at);
  float show = clamp(2.0 - foot / s * 60.0, 0.0, 1.0);
  if (kind == LIFE_CROW) {
    c = vec3(0.008, 0.008, 0.010) * (0.7 + 0.8 * mottle);
    // blue and purple where the light catches it
    c += vec3(0.004, 0.006, 0.022) * smoothstep(0.3, 0.8, gearFine(p, 22.0, foot)) * (region >= 2.0 ? 1.4 : 0.6);
    lifeGloss = 0.35;
  } else if (kind == LIFE_DUCK) {
    bool hen = lifeRand(seed, 5).x < 0.45;
    if (hen) {
      c = mix(vec3(0.075, 0.048, 0.026), vec3(0.30, 0.215, 0.12), smoothstep(0.3, 0.75, 0.5 * f.y + 0.5 * fine));
      if (region == 1.0 && abs(lifeU.x - 0.012) < 0.013) c *= 0.35;  // the stripe through the eye
    } else if (region == 1.0) {
      c = vec3(0.008, 0.070, 0.035) + vec3(0.0, 0.05, 0.05) * fine;
      lifeGloss = 0.55;
      if (lifeU.x < -0.082) c = vec3(0.55, 0.55, 0.52);  // the white collar
    } else {
      float belly = smoothstep(-0.02, -0.09, lifeU.x);
      c = mix(vec3(0.085, 0.066, 0.05), vec3(0.34, 0.33, 0.31), belly);  // brown back, grey flanks
      c = mix(c, vec3(0.095, 0.036, 0.022), smoothstep(0.08, 0.16, lifeU.y) * step(region, 0.5));  // chestnut breast
      if (region == 3.0 || region == 0.0 && lifeU.y < -0.22) c = vec3(0.018, 0.017, 0.018);
    }
    // the blue patch on the wing, white at its edges
    bool patch_ = region == 4.0 && lifeU.y > -0.12 && lifeU.y < 0.02 && lifeU.x < -0.020 ||
                  region == 2.0 && lifeU.x < 0.45 && lifeU.y > 0.55 && lifeU.y < 0.85;
    if (patch_) {
      c = vec3(0.012, 0.030, 0.17);
      lifeGloss = 0.4;
    }
  } else {
    bool wing = region == 2.0 || region == 4.0 || region == 3.0;
    c = mix(vec3(0.070, 0.045, 0.024), vec3(0.20, 0.135, 0.07), mottle);
    if (region <= 1.0) {
      float breast = smoothstep(-0.01, 0.07, lifeU.y * (region == 1.0 ? 0.0 : 1.0) - lifeU.x + (region == 1.0 ? -0.045 : 0.0));
      c = mix(c, vec3(0.42, 0.115, 0.022) * (0.8 + 0.4 * fine), breast);
      c = mix(c, vec3(0.40, 0.37, 0.30), smoothstep(0.075, 0.13, -lifeU.x) * (region == 0.0 ? 1.0 : 0.0));
    }
    if (wing) {
      c *= 0.72;
      if (region == 4.0 && abs(lifeU.y + 0.02 + 0.4 * lifeU.x) < 0.012) c = mix(c, vec3(0.40, 0.33, 0.22), 0.8 * mottle);  // wing bar
      if (region == 2.0 && lifeU.x < 0.6) c = mix(c, vec3(0.36, 0.29, 0.19), smoothstep(0.08, 0.02, abs(lifeU.y - 0.42)) * mottle);
    }
  }
  float edge = smoothstep(0.0, 0.22, f.x);
  c *= 1.0 + show * ((region >= 2.0 ? 0.55 : 0.30) * (1.0 - edge) - 0.22 * edge * (1.0 - f.x) + 0.30 * (f.y - 0.5));
  return c;
}

GearLook lifeLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
#ifndef GEAR_PART_KNOWN
  lifeDist(kind, p, seed, pose);
#endif
  int made = gearPart;
  vec3 u = lifeU;
  GearLook g;
  g.metal = 0.0;
  g.rough = 0.8;
  g.wet = 0.0;
  g.moss = 0.0;
  g.glow = vec3(0.0);
  if (kind == LIFE_SPARK) {  // hot scale that flies off the anvil, or a drop of the water that boils off
    g.alb = pose > 1.5 ? vec3(0.65) : vec3(0.02);
    if (pose < 1.5) g.glow = mix(vec3(0.55, 0.05, 0.004), vec3(1.7, 0.55, 0.07), pose);
    return g;
  }
  vec3 w = p + 9.0 * lifeRand(seed, 3);
  float cloud = n3(w * 9.0), blot = n3(w * 31.0), grain = gearFine(w, 150.0, foot);
  vec3 f = vec3(90.0);  // how fast the relief changes along x, y, z
  float depth = 0.0008, mossy = 0.0, soil = 0.0;

  if (made == LIFE_STONE_F) {
    // flint: dark and glassy, pale where the weathered skin is left
    float chip = lifeFlakes((kind == LIFE_FLINT ? p.xz + p.y : p.zy) + seed, kind == LIFE_FLINT ? 0.031 : 0.011);
    g.alb = mix(vec3(0.014, 0.013, 0.013), vec3(0.085, 0.070, 0.052), smoothstep(0.35, 0.75, n3(w * 55.0)));
    g.alb = mix(g.alb, vec3(0.27, 0.22, 0.15), smoothstep(0.56, 0.64, n3(w * (kind == LIFE_FLINT ? 24.0 : 60.0) + 4.0)) * (kind == LIFE_FLINT ? 1.0 : 0.6));
    g.alb *= 0.75 + 0.8 * (1.0 - chip) * (1.0 - chip);  // the sharp ridges catch the light
    g.rough = 0.38;
    depth = 0.0006;
    f = vec3(160.0);
  } else if (made == LIFE_CORD) {
    float twist = 0.5 + 0.5 * sin((kind == LIFE_FIBRE ? u.x * 260.0 : p.y * 2600.0 + bearing(p.z, p.x) * 9.0) + (p.x + p.z) * 900.0);
    twist = mix(0.5, twist, clamp(1.5 - foot * 700.0, 0.0, 1.0));
    g.alb = mix(vec3(0.085, 0.060, 0.030), vec3(0.34, 0.265, 0.14), 0.55 * blot + 0.45 * twist);
    if (kind == LIFE_FIBRE) g.alb = mix(g.alb, vec3(0.17, 0.20, 0.07), 0.6 * step(0.6, fract(u.y * 0.37 + 0.2)));
    else g.alb *= 0.75 - 0.25 * smoothstep(0.4, 0.7, cloud);  // handled: dark with sweat and dirt
    g.rough = 0.85;
    f = vec3(300.0);
    depth = 0.0005;
  } else if (made == LIFE_HAFT) {
    float line = gearFine(w * vec3(1.0, 0.07, 1.0), 260.0, foot), wide = gearFine(w * vec3(1.0, 0.1, 1.0), 70.0, foot);
    g.alb = mix(vec3(0.060, 0.034, 0.015), vec3(0.23, 0.145, 0.068), 0.6 * line + 0.4 * wide);
    g.alb *= 1.0 - 0.5 * smoothstep(0.62, 0.72, n3(w * vec3(40.0, 9.0, 40.0)));  // dark streaks and knots
    float held = smoothstep(0.14, 0.02, abs(p.y));
    g.alb *= 1.0 - 0.3 * held * cloud;
    g.rough = mix(0.62, 0.38, held);
    soil = 0.35;
    f = vec3(260.0, 14.0, 260.0);
    depth = 0.0005;
  } else if (made == LIFE_PALE) {
    float line = gearFine(w * vec3(1.0, 0.05, 1.0), 300.0, foot);
    g.alb = mix(vec3(0.27, 0.165, 0.075), vec3(0.52, 0.375, 0.19), 0.65 * line + 0.35 * n3(w * vec3(60.0, 8.0, 60.0)));
    if (kind == LIFE_BOW) g.alb *= vec3(0.62, 0.52, 0.42);
    g.alb *= 1.0 - 0.35 * smoothstep(0.55, 0.75, cloud);  // dirty from the hands
    if (kind == LIFE_SPEAR) g.alb = mix(g.alb, vec3(0.10, 0.045, 0.018), smoothstep(0.66, 0.77, p.y + 0.06 * (blot - 0.5)));  // browned
    g.rough = 0.55;
    f = vec3(300.0, 16.0, 300.0);
    depth = 0.0004;
  } else if (made == LIFE_CHAR) {
    g.alb = mix(vec3(0.010, 0.008, 0.007), vec3(0.075, 0.038, 0.018), smoothstep(0.45, 0.85, blot));
    if (kind == LIFE_FIRE) {
      float scale = smoothstep(0.1, 0.0, abs(n3(vec3(w.x * 40.0, w.y * 55.0, w.z * 55.0)) - 0.5));
      g.alb = mix(g.alb, vec3(0.17, 0.155, 0.14), smoothstep(0.55, 0.75, cloud) * (0.3 + 0.7 * pose));
      float live = pc.g.time * 0.5 + seed;
      g.glow = vec3(3.6, 0.75, 0.06) * scale * smoothstep(0.40, 0.75, n3(w * 14.0 + vec3(0.0, live, 0.0)));
    }
    g.rough = 0.45 + 0.4 * blot;
    f = vec3(120.0, 45.0, 120.0);
    depth = 0.0012;
  } else if (made == LIFE_GROUND) {
    // a greenstone cobble ground at the edge
    g.alb = mix(vec3(0.052, 0.062, 0.050), vec3(0.135, 0.145, 0.120), 0.55 * cloud + 0.45 * blot);
    g.alb = mix(g.alb, vec3(0.30, 0.30, 0.26), 0.6 * step(0.72, gearFine(w, 420.0, foot)));
    float bit = smoothstep(0.055, 0.10, abs(p.z) - (kind == LIFE_PICK ? 0.11 : 0.0));
    g.alb *= 1.0 + 0.5 * bit;  // fresh where it strikes
    g.alb = mix(g.alb, vec3(0.085, 0.055, 0.032), smoothstep(0.55, 0.72, n3(w * 22.0 + 8.0)) * (1.0 - bit));
    g.rough = mix(0.75, 0.32, bit);
    soil = 0.4;
    f = vec3(150.0);
    depth = 0.0011 * (1.0 - 0.7 * bit);
  } else if (made == LIFE_SINEW) {
    float turns = 0.5 + 0.5 * sin((p.y + 0.3 * p.x) * 2400.0);
    g.alb = mix(vec3(0.060, 0.036, 0.018), vec3(0.30, 0.215, 0.11), 0.6 * blot + 0.4 * mix(0.5, turns, clamp(1.5 - foot * 700.0, 0.0, 1.0)));
    if (kind == LIFE_ROD && abs(p.y - 0.34) > 0.02) g.alb *= 0.75;
    g.rough = 0.4;
    f = vec3(200.0, 500.0, 200.0);
    depth = 0.0004;
  } else if (made == LIFE_VANE) {
    float barb = 0.5 + 0.5 * sin((kind == LIFE_FEATHER ? u.y - abs(u.x) * 1.3 : p.y - length(p.xz) * 0.8) * 1900.0);
    barb = mix(0.5, barb, clamp(1.5 - foot * 600.0, 0.0, 1.0));
    float bar = smoothstep(0.35, 0.65, sin((kind == LIFE_FEATHER ? u.y : p.y) * 190.0 + seed + 1.5 * cloud) * 0.5 + 0.5);
    g.alb = mix(vec3(0.30, 0.27, 0.22), vec3(0.055, 0.042, 0.030), bar) * (0.82 + 0.36 * barb);
    if (kind == LIFE_FEATHER && lifeRand(seed, 1).x < 0.4) g.alb = vec3(0.014, 0.014, 0.018) * (0.7 + 0.6 * barb);
    g.rough = 0.6;
  } else if (made == LIFE_QUILL) {
    g.alb = vec3(0.45, 0.40, 0.30) * (0.8 + 0.3 * blot);
    g.rough = 0.35;
  } else if (made == LIFE_WRAP) {
    float weave = 0.5 + 0.5 * sin(p.y * 1500.0) * sin(bearing(p.z, p.x) * 60.0);
    g.alb = mix(vec3(0.020, 0.014, 0.010), vec3(0.13, 0.095, 0.055), smoothstep(0.45, 0.8, cloud)) * (0.8 + 0.4 * weave);
    g.alb = mix(g.alb, vec3(0.006), smoothstep(0.25, 0.31, p.y + 0.04 * (blot - 0.5)));  // charred top
    g.rough = mix(0.8, 0.22, smoothstep(0.5, 0.7, n3(w * 46.0)));  // pitch shines
    float ember = smoothstep(0.55, 0.78, n3(w * 70.0 + vec3(0.0, pc.g.time * 0.8, 0.0))) * smoothstep(0.25, 0.32, p.y);
    g.glow = vec3(4.0, 0.9, 0.08) * ember * lifeGlow;
    f = vec3(170.0);
    depth = 0.0018;
  } else if (made == LIFE_FLAME) {
    float v = u.x, heat = clamp(1.15 - 1.3 * v + 0.9 * u.y, 0.0, 1.0);
    g.alb = vec3(0.0);
    g.glow = mix(vec3(1.6, 0.16, 0.01), vec3(5.5, 2.6, 0.5), heat * heat) * (0.7 + 0.6 * lifeGlow);
    g.glow = mix(g.glow, vec3(0.5, 0.45, 1.1), smoothstep(0.10, 0.0, v));
    g.rough = 1.0;
  } else if (made == LIFE_PLUME) {
    g.alb = lifePlumage(kind, seed, p, foot);
    g.rough = mix(0.82, 0.3, lifeGloss);
    f = vec3(130.0, 130.0, 55.0) * (kind == LIFE_SONGBIRD ? 2.6 : 1.0);
    depth = kind == LIFE_SONGBIRD ? 0.0005 : 0.0016;
  } else if (made == LIFE_BEAK) {
    bool hen = lifeRand(seed, 5).x < 0.45;
    g.alb = kind == LIFE_CROW ? vec3(0.018, 0.017, 0.017)
            : kind == LIFE_DUCK ? (hen ? vec3(0.30, 0.13, 0.025) : vec3(0.50, 0.34, 0.035))
                                : mix(vec3(0.045, 0.030, 0.018), vec3(0.20, 0.12, 0.05), step(u.y, 0.0));
    g.alb *= 0.8 + 0.4 * blot;
    g.rough = 0.32;
  } else if (made == LIFE_LEG) {
    g.alb = (kind == LIFE_DUCK ? vec3(0.52, 0.17, 0.022) : kind == LIFE_CROW ? vec3(0.022, 0.020, 0.020) : vec3(0.16, 0.095, 0.055)) *
            (0.7 + 0.6 * gearFine(w, 220.0, foot));
    g.rough = 0.5;
    f = vec3(100.0, 420.0, 100.0);
    depth = 0.0004;
  } else if (made == LIFE_EYE) {
    g.alb = vec3(0.004);
    // a fish has a ring round its eye
    if (u.z == 1.0 && kind >= LIFE_TROUT && length(u.xy) > 0.0036 * (kind == LIFE_CARP ? 1.3 : 1.0))
      g.alb = vec3(0.24, 0.17, 0.06);
    g.rough = 0.04;
  } else if (made == LIFE_SCALE || made == LIFE_FIN) {
    bool carp = kind == LIFE_CARP;
    float z = u.x / u.z, y = u.y;
    float back = smoothstep(0.10, 0.75, y), belly = smoothstep(-0.15, -0.75, y);
    vec3 c = carp ? mix(mix(vec3(0.21, 0.135, 0.030), vec3(0.050, 0.048, 0.016), back), vec3(0.52, 0.38, 0.13), belly)
                  : mix(mix(vec3(0.23, 0.22, 0.15), vec3(0.040, 0.062, 0.030), back), vec3(0.55, 0.52, 0.42), belly);
    if (made == LIFE_SCALE) {
      vec2 r = lifeRows(vec2(y * (carp ? 6.0 : 17.0), -z * (carp ? 24.0 : 70.0)));
      float show = clamp(1.5 - foot / u.z * (carp ? 40.0 : 110.0), 0.0, 1.0) * (z < 0.27 ? 1.0 : 0.0);
      c *= 1.0 + show * ((carp ? 0.55 : 0.18) * (r.y - 0.5) + (carp ? 0.7 : 0.25) * (smoothstep(0.35, 0.0, r.x) - 0.3));
      if (!carp) {
        // the rose stripe along the side, and black spots with pale rings
        c = mix(c, vec3(0.42, 0.11, 0.085), 0.6 * smoothstep(0.32, 0.0, abs(y + 0.04)) * smoothstep(0.34, 0.22, z));
        vec2 sp = vec2(u.x, p.y) * 125.0 + seed, cell = floor(sp);
        vec3 h = hash3(ivec2(int(cell.x), int(cell.y)), 1437);
        float dot_ = smoothstep(0.30, 0.18, length(sp - cell - 0.3 - 0.4 * h.xy)) * step(0.55, h.z) *
                     clamp(2.0 - foot * 300.0, 0.0, 1.0);
        c = mix(c, vec3(0.010, 0.008, 0.006), dot_ * smoothstep(-0.15, 0.3, y));
      }
      c *= 1.0 - 0.25 * smoothstep(0.035, 0.0, abs(y - 0.02)) * (1.0 - belly);  // the line along the side
      c *= 0.65 + 0.7 * gearFine(w, 55.0, foot);                                 // mottled
      if (z > 0.27) c = mix(c, c * vec3(0.7, 0.7, 0.65), 1.0 - belly);           // no scales on the head, and darker
      g.alb = c;
      g.rough = 0.22;
      g.metal = 0.35 * (1.0 - back);
      f = vec3(260.0);
      depth = 0.0004;
    } else {
      float ray = 0.5 + 0.5 * sin(bearing(p.y, p.z + 0.3 * u.z) * 100.0);
      ray = mix(0.5, ray, clamp(1.5 - foot * 300.0, 0.0, 1.0));
      g.alb = (carp ? vec3(0.085, 0.048, 0.018) : vec3(0.075, 0.072, 0.038)) * (0.75 + 0.5 * ray) * (0.6 + 0.8 * blot);
      if (y < -0.9 && !carp) g.alb = vec3(0.19, 0.085, 0.030) * (0.7 + 0.6 * ray);
      g.rough = 0.3;
    }
    g.wet = 0.8;
  } else if (made == LIFE_FLESH) {
    // thin veins of fat through it
    float fat = smoothstep(0.075, 0.0, abs(n3(w * vec3(30.0, 75.0, 75.0) + 1.7 * blot) - 0.5)) * smoothstep(0.35, 0.7, cloud);
    float roast = clamp(pose, 0.0, 1.0);
    vec3 raw, done;
    if (u.z > 0.5) {  // fish: silver skin, pale flesh in the cuts
      float cut = step(abs(fract((u.x - abs(u.y) * 0.6) * 22.0) - 0.5), 0.09) * step(-0.12, u.x);
      raw = mix(mix(vec3(0.30, 0.31, 0.27), vec3(0.07, 0.085, 0.055), smoothstep(0.008, 0.03, u.y)), vec3(0.55, 0.27, 0.20), cut);
      done = mix(mix(vec3(0.36, 0.17, 0.040), vec3(0.10, 0.052, 0.018), smoothstep(0.4, 0.65, blot)), vec3(0.62, 0.50, 0.32), cut);
      g.rough = mix(0.25, 0.45, roast);
    } else {
      raw = mix(mix(vec3(0.13, 0.010, 0.012), vec3(0.27, 0.035, 0.028), gearFine(w, 140.0, foot)), vec3(0.45, 0.31, 0.23), fat);
      done = mix(vec3(0.115, 0.045, 0.016), vec3(0.28, 0.15, 0.055), fat) * (0.7 + 0.6 * grain);
      g.rough = mix(0.2, 0.4, roast);
    }
    g.alb = mix(raw * (0.75 + 0.5 * cloud), done * (0.65 + 0.7 * cloud), smoothstep(0.0, 0.85, roast));
    g.alb *= 1.0 - 0.8 * smoothstep(0.62, 0.78, n3(w * 26.0 + 2.0)) * roast;  // black where the flame licked
    g.wet = 1.0 - 0.7 * roast;
    f = vec3(110.0);
    depth = 0.0016;
  } else if (made == LIFE_ASH) {
    g.alb = mix(vec3(0.045, 0.040, 0.036), vec3(0.31, 0.29, 0.27), smoothstep(0.35, 0.72, 0.6 * cloud + 0.4 * blot));
    g.alb = mix(g.alb, vec3(0.015), 0.85 * smoothstep(0.55, 0.78, 0.6 * n3(w * 45.0) + 0.4 * grain));  // bits of charcoal
    float live = smoothstep(0.62, 0.82, n3(w * 27.0 + vec3(0.0, pc.g.time * 0.35, 0.0))) * smoothstep(0.30, 0.06, length(p.xz));
    g.glow = vec3(3.0, 0.55, 0.04) * live;
    g.rough = 0.95;
    f = vec3(70.0);
    depth = 0.006;
  } else if (made == LIFE_HEARTH) {
    vec3 h = lifeRand(seed, 60 + int(u.z));
    g.alb = mix(vec3(0.065, 0.055, 0.046), vec3(0.20, 0.18, 0.15), 0.5 * cloud + 0.5 * blot) * (0.6 + 0.8 * h.x);
    g.alb *= 0.65 + 0.7 * grain;
    g.alb = mix(g.alb, vec3(0.012, 0.010, 0.009), 0.92 * smoothstep(0.43, 0.30, length(p.xz) + 0.08 * (blot - 0.5)));  // soot
    mossy = 0.5 * smoothstep(0.42, 0.50, length(p.xz));
    f = vec3(55.0);
    depth = 0.005;
    soil = 0.6;
  } else if (made == LIFE_CLIFF) {
    mouthLook(p, n, seed, pose, foot, g, soil, mossy);
    f = vec3(26.0);
    depth = 0.009;
  } else if (made == LIFE_LUMP) {
    int m = int(u.z);
    f = vec3(45.0);
    depth = 0.004;
    if (m == 5) {
      // clear to milky quartz, smoky violet at the root, with growth lines across the faces
      g.alb = mix(vec3(0.16, 0.10, 0.45), vec3(0.62, 0.80, 1.00), smoothstep(0.02, 0.17, p.y)) * (0.8 + 0.35 * grain);
      g.alb *= 1.0 - 0.18 * smoothstep(0.3, 0.0, abs(fract(p.y * 46.0 + 2.0 * cloud) - 0.5));
      g.rough = 0.05;
      g.metal = 0.45;
      depth = 0.0004;
    } else if (m == 1) {
      g.alb = vec3(0.010, 0.010, 0.011) * (0.6 + 1.4 * blot);
      g.rough = mix(0.14, 0.6, smoothstep(0.4, 0.65, n3(w * vec3(40.0, 90.0, 40.0))));
      depth = 0.0025;
    } else if (m == 2) {
      float vein = smoothstep(0.42, 0.72, 0.7 * n3(w * vec3(22.0, 60.0, 22.0) + 2.0 * cloud) + 0.3 * grain);
      g.alb = mix(vec3(0.055, 0.045, 0.040), vec3(0.24, 0.078, 0.024), vein) * (0.5 + 1.0 * gearFine(w, 120.0, foot));
      float shine = smoothstep(0.72, 0.80, gearFine(w, 260.0, foot));
      g.alb = mix(g.alb, vec3(0.20, 0.19, 0.19), shine);
      g.metal = 0.8 * shine;
      g.rough = mix(0.82, 0.3, shine);
    } else {
      // the limestone of the caves
      g.alb = mix(vec3(0.15, 0.135, 0.105), vec3(0.36, 0.325, 0.26), 0.6 * cloud + 0.4 * blot) * (0.75 + 0.5 * grain);
      g.alb *= 1.0 - 0.35 * smoothstep(0.30, 0.05, abs(fract(p.y * 15.0 + 1.5 * n3(p * 6.0 + seed)) - 0.5));
      g.alb = mix(g.alb, vec3(0.30, 0.17, 0.07), 0.5 * smoothstep(0.55, 0.75, n3(w * 12.0 + 3.0)));
      if (m == 3) {  // green crust, blue where thickest, the red metal where it broke
        float crust = smoothstep(0.34, 0.52, n3(w * 13.0 + 11.0)), blue = smoothstep(0.55, 0.70, n3(w * 8.0 + 47.0));
        vec3 col = mix(vec3(0.015, 0.17, 0.10), vec3(0.16, 0.42, 0.27), blot) * (0.6 + 0.8 * grain);
        g.alb = mix(g.alb, mix(col, vec3(0.018, 0.075, 0.30), blue), crust);
        float native = smoothstep(0.66, 0.76, gearFine(w, 90.0, foot)) * crust;
        g.alb = mix(g.alb, vec3(0.55, 0.22, 0.09), native);
        g.metal = native;
        g.rough = mix(0.72, 0.25, native);
      } else if (m == 4) {
        g.alb = mix(vec3(0.45, 0.42, 0.55), vec3(0.66, 0.70, 0.74), cloud) * (0.7 + 0.5 * blot);
        g.rough = 0.12;
        g.glow = vec3(0.02, 0.022, 0.03) * smoothstep(0.6, 0.85, blot);
        depth = 0.001;
      } else {
        g.alb = mix(g.alb, vec3(0.34, 0.36, 0.29), 0.6 * smoothstep(0.62, 0.72, n3(w * 24.0)));  // lichen
        mossy = 0.4;
        soil = 0.6;
      }
    }
  } else if (made == LIFE_REED) {
    // (the ferns of a cave's mouth look as ferns do anywhere)
    g.alb = mix(vec3(0.055, 0.095, 0.020), vec3(0.155, 0.215, 0.045), cloud);
    g.alb = mix(vec3(0.075, 0.062, 0.030), g.alb, smoothstep(0.02, 0.25, u.x));
    if (u.z > 0.5 && kind == LIFE_REEDS) g.alb = mix(vec3(0.19, 0.13, 0.060), vec3(0.42, 0.31, 0.15), blot);
    if (kind == LIFE_FERN || kind == LIFE_MOUTH) g.alb *= vec3(1.1, 0.75, 0.6);
    g.rough = 0.55;
  } else if (made == LIFE_HEAD) {
    g.alb = mix(vec3(0.055, 0.024, 0.009), vec3(0.155, 0.072, 0.024), gearFine(w, 320.0, foot));
    g.rough = 0.95;
    f = vec3(330.0);
    depth = 0.0012;
  } else if (made == LIFE_LEAF) {
    if (kind == LIFE_FERN || kind == LIFE_MOUTH) {
      float vein = smoothstep(0.14, 0.0, abs(u.y));
      g.alb = mix(vec3(0.030, 0.085, 0.012), vec3(0.11, 0.21, 0.030), 0.5 * cloud + 0.5 * clamp(u.z - 2.0, 0.0, 1.0));
      g.alb = mix(g.alb, vec3(0.16, 0.20, 0.05), 0.5 * vein);
      g.alb = mix(g.alb, vec3(0.13, 0.075, 0.020), smoothstep(0.55, 0.78, 0.5 * n3(w * 6.0) + 0.3 * blot + 0.2 * u.x));  // browning
      g.alb *= 0.7 + 0.5 * gearFine(w, 90.0, foot);
    } else {
      float vein = 0.5 + 0.5 * sin(u.y * 9.0);
      g.alb = mix(vec3(0.045, 0.090, 0.016), vec3(0.135, 0.20, 0.038), 0.6 * cloud + 0.4 * u.z) * (0.85 + 0.3 * vein);
      g.alb = mix(g.alb, vec3(0.30, 0.22, 0.085), smoothstep(0.62, 0.92, u.x + 0.4 * (blot - 0.5)));  // dead tips
      g.alb = mix(g.alb, vec3(0.07, 0.058, 0.028), smoothstep(0.14, 0.0, u.x));
    }
    g.rough = 0.45;
  } else if (made == LIFE_CAP) {
    float band = 0.5 + 0.5 * sin(u.x * 26.0 + 3.0 * cloud + u.y * 7.0);
    g.alb = kind == LIFE_STUMP && u.z >= 0.0 && u.x <= 1.3 && p.y < 0.13
                ? mix(vec3(0.28, 0.13, 0.035), vec3(0.45, 0.28, 0.10), cloud)
                : mix(vec3(0.075, 0.040, 0.018), vec3(0.34, 0.21, 0.085), band);
    g.alb = mix(g.alb, vec3(0.55, 0.47, 0.32), smoothstep(0.86, 1.0, u.x));
    g.rough = 0.45;
    f = vec3(120.0);
    depth = 0.001;
  } else if (made == LIFE_GILL) {
    g.alb = vec3(0.40, 0.33, 0.21) * (0.75 + 0.25 * sin(bearing(p.x, p.z) * 300.0) * clamp(1.0 - foot * 400.0, 0.0, 1.0)) * (0.8 + 0.4 * blot);
    g.rough = 0.8;
  } else if (made == LIFE_RINGS) {
    // the end of a trunk: rings, splits running out from the heart, rot in it
    float rad = kind == LIFE_STUMP ? u.x : u.x, ang = kind == LIFE_STUMP ? u.z : u.z;
    float ring = gearFine(vec3((rad + 0.010 * cloud) * 90.0, 0.0, seed), 1.0, foot * 90.0);
    g.alb = mix(vec3(0.075, 0.048, 0.026), vec3(0.30, 0.215, 0.115), ring) * (0.6 + 0.8 * blot);
    g.alb *= 1.0 - 0.6 * smoothstep(0.62, 0.72, n3(vec3(ang * 9.0, rad * 8.0, seed)));
    g.alb = mix(g.alb, vec3(0.085, 0.072, 0.055), 0.55 * smoothstep(0.35, 0.65, n3(w * 7.0)));  // greyed
    mossy = 0.6;
    f = kind == LIFE_STUMP ? vec3(130.0, 25.0, 130.0) : vec3(25.0, 130.0, 130.0);
    depth = 0.0035;
  } else if (made == LIFE_SNAG) {
    bool moss = u.y < -0.5 || kind == LIFE_FERN;
    if (moss) {
      float tuft = gearFine(w, 75.0, foot), leafy = gearFine(w, 220.0, foot);
      g.alb = mix(vec3(0.012, 0.030, 0.003), vec3(0.11, 0.175, 0.016), smoothstep(0.25, 0.75, 0.55 * tuft + 0.45 * leafy));
      g.alb = mix(g.alb, vec3(0.16, 0.13, 0.024), 0.5 * smoothstep(0.55, 0.75, n3(w * 7.0)));
      if (kind == LIFE_FERN) g.alb = mix(g.alb, vec3(0.07, 0.04, 0.018), 0.7);
      g.rough = 0.95;
      f = vec3(110.0);
      depth = 0.008;
      g.moss = 1.0;
    } else {  // rotten wood inside
      g.alb = mix(vec3(0.040, 0.020, 0.009), vec3(0.17, 0.085, 0.030), blot);
      g.wet = 0.5;
      f = vec3(40.0, 120.0, 120.0);
      depth = 0.006;
    }
  } else if (made == GEAR_BARK) {
    float line = gearFine(w * (kind == LIFE_STUMP ? vec3(1.0, 0.16, 1.0) : vec3(0.16, 1.0, 1.0)), 70.0, foot);
    if (kind == LIFE_SPEAR) line = gearFine(w * vec3(1.0, 0.2, 1.0), 240.0, foot);
    g.alb = mix(vec3(0.022, 0.015, 0.009), vec3(0.17, 0.128, 0.082), smoothstep(0.30, 0.62, line) * (0.5 + 0.5 * blot));
    if (kind == LIFE_LOG || kind == LIFE_STUMP) {
      float furrow = abs(kind == LIFE_LOG ? n3(vec3((p.x + 0.0) * 3.0, p.y * 24.0, p.z * 24.0) + seed) - 0.5
                                          : n3(vec3(bearing(p.z, p.x) * 11.0, p.y * 3.5, seed)) - 0.5);
      g.alb *= 0.45 + 0.9 * smoothstep(0.02, 0.28, furrow);
      mossy = 1.0;
    }
    g.alb = mix(g.alb, vec3(0.20, 0.23, 0.17), 0.55 * smoothstep(0.62, 0.72, n3(w * 19.0 + 3.0)));  // lichen
    g.rough = 0.9;
    f = kind == LIFE_STUMP ? vec3(90.0, 14.0, 90.0) : kind == LIFE_LOG ? vec3(14.0, 90.0, 90.0) : vec3(260.0, 60.0, 260.0);
    depth = kind == LIFE_SPEAR || kind == LIFE_MEAT ? 0.0009 : 0.006;
  } else if (made == GEAR_ENDGRAIN) {
    float ring = gearFine(vec3(length(kind == LIFE_FIRE ? u.xy : p.xz) * 800.0, 0.0, seed), 1.0, foot * 800.0);
    g.alb = mix(vec3(0.11, 0.065, 0.032), vec3(0.34, 0.235, 0.12), ring) * (0.7 + 0.6 * grain);
  } else {  // iron
    g.alb = mix(vec3(0.045, 0.040, 0.038), vec3(0.17, 0.070, 0.025), smoothstep(0.4, 0.75, blot));
    g.rough = 0.55;
    g.metal = 0.7;
  }

  // earth worked into it, more toward the ground
  g.alb = mix(g.alb, vec3(0.070, 0.048, 0.028), soil * smoothstep(0.50, 0.78, 0.6 * n3(w * 13.0 + 1.0) + 0.4 * blot));
  // moss on what lies out in the weather
  if (mossy > 0.0) {
    float cover = 0.5 * n3(w * 6.0) + 0.3 * n3(w * 23.0) + 0.2 * grain + 0.28 * max(n.y, 0.0) + 0.2 * smoothstep(0.20, 0.0, p.y);
    float m = mossy * smoothstep(0.78, 0.90, cover);
    float leafy = gearFine(w, 220.0, foot), tuft = gearFine(w, 60.0, foot);
    g.alb = mix(g.alb, mix(vec3(0.020, 0.042, 0.006), vec3(0.12, 0.175, 0.022), 0.6 * tuft + 0.4 * leafy), m);
    g.rough = mix(g.rough, 0.95, m);
    g.metal *= 1.0 - m;
    g.moss = max(g.moss, m);
  }
  // rain
  if (made != LIFE_FLAME && made != LIFE_EYE) {
    float rain = pc.g.weather.z, damp = kind >= LIFE_FIRE ? smoothstep(0.16, 0.0, p.y + 0.1 * (cloud - 0.5)) : 0.0;
    g.wet = max(g.wet, max(damp, rain));
    if (made != LIFE_SCALE && made != LIFE_FIN && made != LIFE_FLESH) {
      g.alb *= 1.0 - 0.35 * g.wet;
      g.rough = mix(g.rough, 0.22 + 0.4 * g.moss, 0.7 * g.wet);
    } else {
      g.rough = mix(g.rough, 0.12, 0.6 * g.wet);
    }
  }
  g.bump = gearTilt(w, f, depth, foot, n);
  return g;
}
#endif
