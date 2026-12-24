// How things are made by hand in the survival game: poles, timbers, boards, lashings, stones, flames, and how all of it looks.
// Serves what you build (build.glsl) and what you furnish it with (home.glsl). See gear_family.glsl.
const int BK_LEANTO = 100, BK_DEBRIS = 101, BK_TARP = 102, BK_FOUNDATION = 110, BK_PLANKFLOOR = 111, BK_WATTLE = 112,
          BK_WATTLEDOOR = 113, BK_PLANKWALL = 114, BK_PLANKWINDOW = 115, BK_PLANKDOOR = 116, BK_STONEWALL = 117,
          BK_STONEWINDOW = 118, BK_STONEDOOR = 119, BK_HALFWALL = 120, BK_STAIRS = 121, BK_THATCH = 122, BK_SHINGLES = 123,
          BK_GABLE = 124, BK_POST = 125, BK_FENCE = 126, BK_LOGWINDOW = 127, BK_WORKBENCH = 140, BK_FURNACE = 141, BK_ANVIL = 142,
          BK_CHEST = 143, BK_BED = 144, BK_RACK = 145, BK_WALLTORCH = 146, BK_TABLE = 147, BK_STOOL = 148;
const int HK_CHAIR = 400, HK_BENCH = 401, HK_SHELF = 402, HK_TOOLRACK = 403, HK_CRATE = 404, HK_BARREL = 405, HK_SACK = 406,
          HK_BASKET = 407, HK_PLANKBED = 408, HK_HEARTH = 409, HK_CHIMNEY = 410, HK_HANGLAMP = 411, HK_CANDLE = 412,
          HK_COOKPOT = 413, HK_DRYLINE = 414, HK_SHUTTERS = 415, HK_GLASS = 416, HK_BEAM = 417, HK_MAT = 418, HK_HIDERUG =
          419, HK_JUG = 420, HK_BOWL = 421, HK_CUPS = 422, HK_POT = 423, HK_CURTAIN = 424, HK_PANEL = 425, HK_FIGURE = 426,
          HK_FLOWERS = 427, HK_BUNDLE = 428, HK_DESK = 429, HK_MAPTABLE = 430, HK_SURVEYLAMP = 431, HK_CANVAS = 432;

#ifndef GEAR_BOXES
float kindDist(int kind, vec3 p, float seed, float pose);

// what a part is made of
const int MT_BARK = 32, MT_SPLIT = 33, MT_PLANK = 34, MT_END = 35, MT_THATCH = 36, MT_STONE = 37, MT_MORTAR = 38, MT_CLAY = 39,
          MT_ROPE = 40, MT_LEAF = 41, MT_FERN = 42, MT_HIDE = 43, MT_CANVAS = 44, MT_IRON = 45, MT_MOSS = 46, MT_COAL = 47,
          MT_FLAME = 48, MT_SHINGLE = 49, MT_FUR = 50, MT_ANVIL = 51,
          // only in home.glsl
          MT_CLOTH = 60, MT_LINEN = 61, MT_SACK = 62, MT_POTTERY = 63, MT_GLASS = 64, MT_WAX = 65, MT_CHARRED = 66, MT_KETTLE = 67,
          MT_STEW = 68, MT_HERB = 69, MT_PETAL = 70, MT_FLESH = 71, MT_RUSH = 72, MT_CARVED = 73, MT_PAPER = 74, MT_BOOK = 75,
          MT_BRASS = 76, MT_COPPER = 77, MT_PAINT = 78, MT_LENS = 79, MT_SIGN = 80;

// of the nearest part, besides what it is made of: which way its grain runs, how far from its heart (for the rings of end
// grain) and a number of its own
vec3 buildAxis = vec3(1.0, 0.0, 0.0);
float buildRing = 0.0, buildId = 0.0;
float buildCut = 0.0;     // how fresh the knife has been over it
vec2 buildPlace = vec2(0.0);  // the place on a sheet
float buildHeat = 1.0;  // the furnace and the torch: how high they burn


void put(float d, int made, vec3 axis, float ring, float id) {
  if (d < gearNear) {
    gearNear = d;
    gearPart = made;
    buildAxis = axis;
    buildRing = ring;
    buildId = id;
  }
}

void putFlat(float d, int made) { put(d, made, vec3(1.0, 0.0, 0.0), 0.0, 0.0); }

// ---- the carpenter's pieces

// a round pole from a to b, a little crooked, its ends cut: end grain shows there
void pole(vec3 p, vec3 a, vec3 b, float r, int made, float id) {
  vec3 u = b - a;
  float len = max(length(u), 1e-4);
  u /= len;
  vec3 v = p - a;
  float s = dot(v, u), rr = length(v - u * s);
  if (max(rr - r - 0.03, max(-s, s - len) - 0.03) > gearNear) return;
  float wob = r * 0.11 * sin(s * 6.3 + id * 7.0) + r * 0.05 * sin(s * 17.0 + id * 3.0);
  float side = rr - r - wob, cap = max(-s, s - len);
  float d = min(max(side, cap), 0.0) + length(max(vec2(side, cap), 0.0));
  put(d * 0.9, cap > side - 0.004 ? MT_END : made, u, rr, id);
}

// a squared timber: centre, half size, the axis the grain follows
void beam(vec3 p, vec3 c, vec3 h, vec3 axis, int made, float id) {
  vec3 q = p - c;
  float d = boxTo(q, h, 0.012);
  if (d > gearNear) return;
  if (d < 0.02) d += 0.004 * (n3(p * 23.0 + id) - 0.5) + 0.003 * sin(dot(p, axis) * 9.0 + id);
  float end = abs(dot(q, axis)) - dot(h, abs(axis));
  put(d * 0.9, end > -0.006 ? MT_END : made, axis, length(q - axis * dot(q, axis)), id);
}

// cord wound round a joint: a short ribbed sleeve about the axis u through c
void lash(vec3 p, vec3 c, vec3 u, float r, float half_) {
  vec3 v = p - c;
  float s = dot(v, u), rr = length(v - u * s);
  vec2 q = vec2(rr - r, abs(s) - half_);
  float d = min(max(q.x, q.y), 0.0) + length(max(q, 0.0));
  if (d > gearNear) return;
  if (d < 0.015) d += 0.0035 * abs(fract(s * 70.0 + 0.6 * dot(v, vec3(3.0, 5.0, 4.0))) - 0.5) - 0.001;
  put(d * 0.8, MT_ROPE, u, rr, 0.0);
}

// a wooden peg or a nail head standing out of a face towards z
void knob(vec3 p, vec3 c, float r, int made) { put(length((p - c) * vec3(1.0, 1.0, 1.5)) / 1.2 - r, made, vec3(0.0, 0.0, 1.0), 0.0, 0.0); }

// one field stone, half size h, its faces knocked into shape
float cobble(vec3 q, vec3 h, vec3 r) {
  float d = boxTo(q, h, 0.55 * min(h.x, min(h.y, h.z)));
  d = max(d, dot(q, normalize(r - vec3(0.5, 0.5, 0.45))) - 0.78 * dot(abs(normalize(r - vec3(0.5, 0.5, 0.45))), h));
  return d;
}

// Rough stones laid in courses over the face x-y, half as thick as zh. No two alike: the courses wander, the stones differ in
// length, some places are filled by two small ones, and every face is broken off at a slant. clip takes away
void courses(vec3 q, float zh, float high_, float wide, float seed, float clip) {
  float y = q.y + 0.030 * sin(q.x * 2.3 + seed) + 0.017 * sin(q.x * 5.9 + 2.0 * seed);
  float j = floor(y / high_);
  vec3 row = gearRand(seed, 200 + int(j + 16.0));
  float W = wide * (0.8 + 0.45 * row.y), off = row.x * W, i = floor((q.x + off) / W);
  int salt = int(j) + 64 + int(fract(seed * 0.1031) * 500.0) * 128;
  vec3 r = hash3(ivec2(int(i) + 64, salt), 1411), r2 = hash3(ivec2(int(i) + 64, salt), 1413);
  // the cell of this stone: from a to b, its ends shifted so that the joints are not evenly spaced
  vec2 a = vec2(i * W - off, j * high_), b = a + vec2(W, high_);
  if (r2.x < 0.22) {  // two flat ones on each other
    float m = a.y + high_ * (0.4 + 0.2 * r2.y);
    if (y < m) b.y = m;
    else a.y = m;
    r = fract(r + step(m, y) * 0.37);
  } else if (r2.x < 0.48) {  // a long and a short one
    float m = a.x + W * (0.32 + 0.36 * r2.y);
    if (q.x < m) b.x = m;
    else a.x = m;
    r = fract(r + step(m, q.x) * 0.53);
  }
  vec2 mid = 0.5 * (a + b), half_ = 0.5 * (b - a);
  vec3 u = vec3(q.x - mid.x, y - mid.y, q.z - (r.z - 0.5) * 0.04);
  u.xy = turned(u.xy, (r.z - 0.5) * 0.10);
  vec3 h = vec3(half_.x - 0.008 - 0.012 * r.y, half_.y - 0.007 - 0.008 * r.x, zh - 0.008 - 0.03 * r.y);
  float d = boxTo(u, h, 0.012 + 0.030 * r2.z);
  // knocked off with a hammer: corners and faces cut at a slant
  vec3 n1 = normalize(r - vec3(0.5, 0.5, 0.3)), n2 = normalize(vec3(r2.y - 0.5, r2.z - 0.5, r.x - 0.2));
  d = max(d, max(dot(u, n1) - 0.80 * dot(abs(n1), h), dot(u, n2) - 0.86 * dot(abs(n2), h)));
  if (d < 0.05) d += 0.026 * (n3(q * 9.0 + seed) - 0.5) + 0.016 * abs(n3(q * 19.0) - 0.5) - 0.004;
  float edge = min(half_.x - abs(q.x - mid.x), half_.y - abs(y - mid.y)) + 0.007;
  float next = length(max(vec2(edge, abs(q.z) - zh), 0.0));
  float k = max(min(d, max(next, abs(q.z) - zh)), clip);
  put(k * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, r.x + 3.0 * r.y);
}

// a small flame, licking upwards from its foot
void flame(vec3 p, vec3 c, float wide, float high_, float seed) {
  if (buildHeat <= 0.01) return;
  vec3 q = p - c;
  float t = pc.g.time;
  float v = clamp(q.y / (high_ * (0.5 + 0.5 * buildHeat)), 0.0, 1.0);
  q.x += 0.35 * wide * v * sin(q.y * 23.0 - t * 9.0 + seed);
  q.z += 0.35 * wide * v * sin(q.y * 19.0 - t * 7.0 + 2.0 + seed);
  float lick = n3(vec3(p.x * 19.0, p.y * 11.0 - t * 4.5, p.z * 19.0) + seed);
  float r = wide * (1.0 - v) * (0.55 + 1.6 * v) * (0.55 + 0.9 * lick);
  float d = max(length(q.xz) - r, max(-q.y - 0.01, q.y - high_ * (0.5 + 0.5 * buildHeat)));
  put(d * 0.5, MT_FLAME, vec3(0.0, 1.0, 0.0), v, lick);
}

// a measure of the angle round the y axis, 0 to 4, without an arc tangent
float diamond(vec2 v) {
  float k = v.x / max(abs(v.x) + abs(v.y), 1e-5);
  return v.y >= 0.0 ? 1.0 - k : 3.0 + k;
}

vec2 around(float t) {
  t = mod(t, 4.0);
  vec2 v = t < 2.0 ? vec2(1.0 - t, t < 1.0 ? t : 2.0 - t) : vec2(t - 3.0, t < 3.0 ? 2.0 - t : t - 4.0);
  return normalize(v);
}

// ---- what it is made of

// noise drawn out along the grain, settling on its mean where a pixel covers it
float streak(vec3 w, vec3 axis, float freq, float foot) { return gearFine(w - axis * dot(w, axis) * 0.93, freq, foot); }

#if FAMILY == 4
bool homeLook(int kind, int made, vec3 p, vec3 w, vec3 n, float cloud, float blot, float grain, float foot, inout GearLook g,
              out float freq, out float depth);
#endif

GearLook kindLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
#ifndef GEAR_PART_KNOWN
  kindDist(kind, p, seed, pose);
#endif
  int made = gearPart;
  if (buildId < -0.5) {
    gearPart = made == MT_BARK ? GEAR_BARK : made == MT_SPLIT ? GEAR_SPLIT : made == MT_END ? GEAR_ENDGRAIN : GEAR_MUD;
    return gearLook(GEAR_LOGWALL, p, n, seed, foot);
  }
  vec3 axis = normalize(buildAxis);
  float id = buildId;
  GearLook g = GearLook(vec3(0.2), 0.86, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
  vec3 w = p + 17.0 * gearRand(seed, 3) + vec3(3.1, 5.7, 2.3) * id;
  float cloud = n3(w * 2.1), blot = n3(w * 7.3), grain = gearFine(w, 46.0, foot);
  float tone = fract(id * 0.731 + 0.17);  // every board and stone a shade of its own
  vec3 stretch = vec3(1.0);              // grain of the relief: how much each direction counts
  float freq = 45.0, depth = 0.0015;
  float likes = 0.4, earthy = 1.0;       // how moss and dirt take to it

  bool known = false;
#if FAMILY == 4
  if (made >= MT_CLOTH) {
    known = homeLook(kind, made, p, w, n, cloud, blot, grain, foot, g, freq, depth);
    likes = 0.0;
    earthy = 0.0;
  }
#endif
  if (known) {
    // (all said)
  } else if (made == MT_SPLIT || made == MT_PLANK) {
    float line = streak(w, axis, 62.0, foot), wide = streak(w, axis, 15.0, foot);
    float fresh = made == MT_SPLIT ? 0.32 : 0.06;
    g.alb = mix(vec3(0.058, 0.039, 0.024), vec3(0.235, 0.173, 0.110), 0.6 * line + 0.4 * wide) * (0.78 + 0.45 * tone);
    g.alb = mix(g.alb, vec3(0.30, 0.19, 0.095), fresh * cloud);
    // silvered by the weather
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))) * 1.08,
                smoothstep(0.35, 0.65, n3(w * 3.0 + 5.0)) * (made == MT_PLANK ? 0.42 : 0.32));
    if (made == MT_PLANK) g.alb *= 0.80;
    // knots, and the checks that open along the grain
    vec3 a = w - axis * dot(w, axis) * 0.8;
    g.alb *= 1.0 - 0.55 * smoothstep(0.70, 0.78, n3(a * 13.0)) * clamp(2.0 - 30.0 * foot, 0.0, 1.0);
    g.alb *= 1.0 - 0.40 * smoothstep(0.025, 0.004, abs(streak(w, axis, 28.0, foot) - 0.5)) * smoothstep(0.5, 0.7, blot);
    // tool marks across the worked face
    if (made == MT_SPLIT) g.alb *= 0.90 + 0.20 * smoothstep(0.3, 0.7, n3(vec3(dot(w, axis) * 17.0) + w * 4.0));
    freq = 58.0;
    depth = 0.0017;
    likes = 0.4;
  } else if (made == MT_BARK) {
    float line = gearFine(w - axis * dot(w, axis) * 0.86, 48.0, foot);
    float furrow = smoothstep(0.30, 0.64, 0.7 * line + 0.3 * gearFine(w, 27.0, foot));
    g.alb = mix(vec3(0.028, 0.019, 0.012), vec3(0.165, 0.125, 0.085), furrow * (0.55 + 0.45 * blot)) * (0.75 + 0.5 * tone);
    g.alb = mix(g.alb, vec3(0.25, 0.27, 0.21), 0.22 * smoothstep(0.68, 0.80, n3(w * 8.0 + 3.0) + 0.3 * (grain - 0.5)));  // lichen
    // places where the bark is off
    g.alb = mix(g.alb, mix(vec3(0.13, 0.09, 0.05), vec3(0.27, 0.19, 0.11), line), smoothstep(0.70, 0.76, n3((w - axis * dot(w, axis) * 0.7) * 6.0 + 8.0)) * 0.6);
    g.rough = 0.92;
    freq = 48.0;
    depth = 0.007;
    likes = 1.0;
  } else if (made == MT_END) {
    float rings_ = gearFine(vec3((buildRing + 0.010 * blot) * 62.0, id, seed), 1.0, foot * 62.0);
    g.alb = mix(vec3(0.085, 0.052, 0.028), vec3(0.34, 0.24, 0.13), rings_) * (0.72 + 0.56 * grain);
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))), 0.55 * smoothstep(0.45, 0.7, cloud));
    g.alb *= 1.0 - 0.5 * smoothstep(0.014, 0.004, buildRing);  // the heart
    freq = 55.0;
    likes = 0.4;
  } else if (made == MT_THATCH) {
    float line = streak(w, axis, 95.0, foot), wide = streak(w, axis, 30.0, foot);
    float one = streak(w, axis, 150.0, foot);
    g.alb = mix(vec3(0.060, 0.048, 0.030), vec3(0.38, 0.31, 0.17), smoothstep(0.25, 0.75, 0.45 * one + 0.35 * line + 0.2 * wide));
    g.alb *= 0.80 + 0.4 * buildId;
    g.alb *= 0.50 + 0.50 * smoothstep(0.0, 0.30, buildRing);  // under the lap of the course above
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))), 0.35 + 0.5 * smoothstep(0.50, 0.72, n3(w * 1.7)));
    g.rough = 0.9;
    freq = 110.0;
    depth = 0.006;
    likes = 0.45;
    earthy = 0.0;
  } else if (made == MT_SHINGLE) {
    float line = streak(w, axis, 60.0, foot), wide = streak(w, axis, 17.0, foot);
    g.alb = mix(vec3(0.045, 0.032, 0.022), vec3(0.20, 0.145, 0.092), 0.6 * line + 0.4 * wide) * (0.62 + 0.76 * tone);
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))) * 1.12, smoothstep(0.3, 0.6, n3(w * 2.4 + 5.0)) * 0.75);
    g.alb *= 0.5 + 0.5 * smoothstep(0.0, 0.3, buildRing);
    freq = 55.0;
    depth = 0.003;
    likes = 0.6;
    earthy = 0.0;
  } else if (made == MT_STONE) {
    float speck = gearFine(w, 90.0, foot), mid = gearFine(w, 23.0, foot);
    vec3 cool = vec3(0.135, 0.132, 0.125), warm = vec3(0.175, 0.140, 0.100), dark = vec3(0.070, 0.068, 0.066);
    g.alb = tone < 0.4 ? cool : tone < 0.72 ? warm : tone < 0.86 ? dark : vec3(0.24, 0.215, 0.17);
    g.alb *= (0.65 + 0.7 * cloud) * (0.80 + 0.40 * mid) * (0.82 + 0.36 * speck) * 0.80;
    // veins, and pale lichen in rosettes
    g.alb = mix(g.alb, vec3(0.30, 0.29, 0.26), 0.5 * smoothstep(0.018, 0.004, abs(n3(w * 4.0) - 0.5)) * smoothstep(0.55, 0.7, blot));
    float lichen = smoothstep(0.63, 0.70, n3(w * 6.5 + 4.0) + 0.25 * (mid - 0.5));
    g.alb = mix(g.alb, mix(vec3(0.25, 0.27, 0.19), vec3(0.33, 0.24, 0.07), step(0.68, n3(w * 1.9))), 0.7 * lichen);
    g.rough = 0.88;
    freq = 27.0;
    depth = 0.008;
    likes = 0.85;
  } else if (made == MT_MORTAR || made == MT_CLAY) {
    float fine = gearFine(w, 75.0, foot);
    g.alb = made == MT_CLAY ? mix(vec3(0.085, 0.062, 0.044), vec3(0.215, 0.165, 0.115), 0.6 * cloud + 0.4 * blot)
                            : mix(vec3(0.085, 0.060, 0.038), vec3(0.20, 0.155, 0.10), 0.6 * cloud + 0.4 * grain);
    g.alb *= 0.78 + 0.44 * fine;
    // chopped straw in the mix
    float straw = smoothstep(0.71, 0.77, n3(vec3(w.x * 70.0 + w.y * 30.0, w.y * 17.0 - w.x * 9.0, w.z * 70.0)));
    straw = max(straw, smoothstep(0.73, 0.79, n3(vec3(w.x * 16.0 - w.y * 11.0, w.y * 66.0 + w.x * 20.0, w.z * 70.0 + 5.0))));
    g.alb = mix(g.alb, vec3(0.34, 0.27, 0.14), straw * clamp(2.0 - 70.0 * foot, 0.0, 1.0));
    // dried cracks
    float crack = gearCrack(p * 2.6, seed) * clamp(2.0 - 60.0 * foot, 0.0, 1.0);
    g.alb *= 1.0 - 0.75 * crack;
    // still damp and dark where it is thick and low
    g.alb *= 1.0 - 0.3 * smoothstep(0.45, 0.65, n3(w * 1.9 + 3.0));
    g.rough = 0.94;
    depth = 0.004;
    freq = 38.0;
    likes = 0.6;
    if (kind == BK_FURNACE) {
      // soot above the mouth and at the throat, heat showing through the cracks near the fire
      float soot = smoothstep(0.62, 0.05, length((p - vec3(0.0, 0.66, 0.36)) * vec3(1.9 + 1.2 * (cloud - 0.5), 0.75, 0.9))) * 1.5 +
                   smoothstep(1.15, 1.45, p.y + 0.25 * (blot - 0.5));
      g.alb = mix(g.alb, vec3(0.018, 0.015, 0.013), clamp(soot * (0.6 + 0.8 * blot), 0.0, 0.92));
      float hot = smoothstep(0.62, 0.20, length((p - vec3(0.0, 0.34, 0.30)) * vec3(1.0, 0.9, 1.0)));
      g.glow = vec3(3.2, 0.60, 0.05) * crack * hot * buildHeat;
      likes = 0.15;
    }
  } else if (made == MT_ROPE) {
    float twist = gearFine(w, 160.0, foot);
    g.alb = vec3(0.22, 0.17, 0.095) * (0.55 + 0.7 * blot) * (0.65 + 0.7 * twist);
    g.rough = 0.88;
    freq = 110.0;
    likes = 0.3;
  } else if (made == MT_LEAF || made == MT_FERN) {
    // each leaf of the heap has its own colour
    vec3 u = w * vec3(17.0, 26.0, 17.0) + 1.6 * vec3(n3(w * 21.0), n3(w * 19.0 + 4.0), n3(w * 23.0 + 9.0));
    float one = n3(floor(u) * 0.737 + 0.3), rim = max(max(abs(fract(u.x) - 0.5), abs(fract(u.z) - 0.5)), abs(fract(u.y) - 0.5));
    float fade = clamp(2.0 - 38.0 * foot, 0.0, 1.0);
    one = mix(0.5, one, fade);
    if (made == MT_LEAF) {
      g.alb = mix(vec3(0.050, 0.028, 0.012), vec3(0.25, 0.135, 0.040), smoothstep(0.25, 0.75, one));
      g.alb = mix(g.alb, vec3(0.30, 0.23, 0.11), smoothstep(0.62, 0.8, n3(floor(u) * 0.31 + 7.0)) * fade);
      g.alb *= (1.0 - 0.45 * smoothstep(0.36, 0.5, rim) * fade) * (0.65 + 0.7 * cloud);
    } else {
      float line = gearFine(w, 70.0, foot);
      g.alb = mix(vec3(0.028, 0.040, 0.014), vec3(0.100, 0.108, 0.040), 0.5 * one + 0.5 * line);
      // some fronds have dried brown
      g.alb = mix(g.alb, vec3(0.140, 0.082, 0.030), smoothstep(0.38, 0.62, n3(w * 2.4 + vec3(id * 5.0))));
      g.alb *= 0.55 + 0.85 * buildRing;
    }
    g.rough = 0.88;
    freq = 55.0;
    depth = 0.008;
    likes = 0.15;
    earthy = 0.3;
  } else if (made == MT_MOSS) {
    float leafy = gearFine(w, 120.0, foot), tuft = gearFine(w, 34.0, foot);
    g.alb = mix(vec3(0.025, 0.040, 0.008), vec3(0.135, 0.165, 0.030), 0.6 * tuft + 0.4 * leafy);
    g.alb = mix(g.alb, vec3(0.26, 0.19, 0.075), smoothstep(0.45, 0.70, n3(w * 6.0 + 3.0)));  // dry grass
    g.rough = 0.95;
    freq = 60.0;
    depth = 0.008;
    likes = 0.0;
  } else if (made == MT_HIDE || made == MT_FUR) {
    float hair = gearFine(w - axis * dot(w, axis) * 0.8, 150.0, foot), patch_ = n3(w * 3.3 + 2.0);
    if (made == MT_FUR) {
      g.alb = mix(vec3(0.045, 0.027, 0.014), vec3(0.19, 0.115, 0.052), smoothstep(0.25, 0.75, patch_)) * (0.55 + 0.9 * hair);
      g.alb = mix(g.alb, vec3(0.30, 0.25, 0.17), 0.7 * smoothstep(0.66, 0.78, n3(w * 2.0 + 9.0)));
      g.rough = 0.96;
      depth = 0.007;
      freq = 90.0;
    } else {
      // pose: how far a hide on the rack has dried, from raw to leather
      float dry = kind == BK_RACK ? clamp(pose, 0.0, 1.0) : 0.8;
      g.alb = mix(vec3(0.19, 0.135, 0.085), vec3(0.16, 0.098, 0.048), dry) * (0.80 + 0.40 * patch_) * (0.86 + 0.28 * blot);
      g.alb *= 0.85 + 0.30 * hair;
      if (kind == BK_RACK) {
        g.alb *= 0.72;
        // hair left round the edge
        g.alb = mix(g.alb, vec3(0.050, 0.030, 0.016) * (0.5 + hair), smoothstep(-0.075, -0.035, buildRing + 0.05 * (blot - 0.5)));
        g.alb = mix(g.alb, vec3(0.11, 0.035, 0.022), (1.0 - dry) * smoothstep(0.60, 0.80, n3(w * 7.0)) * 0.35);
        // the scraped fat that is left, pale and greasy
        g.alb = mix(g.alb, vec3(0.27, 0.22, 0.13), (1.0 - dry) * smoothstep(0.62, 0.78, n3(w * 11.0 + 5.0)) * 0.35);
      }
      g.rough = 0.8;
      depth = 0.0025;
      freq = 70.0;
    }
    likes = 0.0;
    earthy = 0.3;
  } else if (made == MT_CANVAS) {
    float weave_ = 0.5 + 0.25 * (sin(p.x * 900.0 + p.z * 500.0) + sin(p.y * 900.0 - p.z * 400.0));
    weave_ = mix(0.5, weave_, clamp(1.5 - foot / 0.004, 0.0, 1.0));
    g.alb = (buildRing > 0.5 ? vec3(0.15, 0.12, 0.075) : vec3(0.23, 0.195, 0.125)) * (0.65 + 0.7 * cloud) * (0.88 + 0.24 * weave_);
    if (buildRing > 0.5) g.alb *= 0.8 + 0.4 * grain;
    g.alb *= 1.0 - 0.30 * smoothstep(0.55, 0.80, n3(vec3(w.x * 13.0, w.y * 1.4, w.z * 13.0)));
    g.alb *= 1.0 - 0.45 * smoothstep(0.55, 0.72, n3(w * 8.0 + 21.0));
    g.alb = mix(g.alb, vec3(0.075, 0.050, 0.030), 0.75 * smoothstep(0.5, 0.0, p.y + 0.5 * (blot - 0.5)));
    g.rough = 0.88;
    freq = 20.0;
    depth = 0.0025;
    likes = 0.3;
  } else if (made == MT_COAL) {
    float facet = gearFine(w, 70.0, foot);
    g.alb = mix(vec3(0.008, 0.007, 0.007), vec3(0.060, 0.052, 0.048), facet) * (0.6 + 0.8 * blot);
    g.rough = 0.7;
    freq = 60.0;
    depth = 0.006;
    likes = 0.0;
    earthy = 0.0;
    if (kind == BK_FURNACE || kind == HK_HEARTH) {
      float t = pc.g.time;
      if (id < 1.5) {
        // embers breathing among the grey ash
        g.alb = mix(g.alb, vec3(0.19, 0.175, 0.16), 0.55 * smoothstep(0.55, 0.75, n3(w * 23.0)));
        float live = smoothstep(0.50, 0.68, n3(w * 26.0 + vec3(0.0, t * 0.35, 0.0))) * (0.75 + 0.25 * sin(t * 3.0 + p.x * 30.0));
        g.glow = vec3(5.0, 1.15, 0.08) * live * buildHeat * smoothstep(0.34, 0.12, length(p.xz - vec2(0.0, 0.12)) * (kind == HK_HEARTH ? 0.8 : 1.0));
      } else {
        // the walls of the hollow glow from below
        float low_ = smoothstep(0.50, 0.14, p.y);
        float patchy = smoothstep(0.35, 0.75, n3(w * 13.0 + vec3(0.0, t * 0.4, 0.0)));
        g.glow = vec3(1.5, 0.27, 0.018) * low_ * low_ * (0.25 + 1.5 * patchy) * buildHeat;
      }
    } else if (kind == BK_WALLTORCH) {
      float ember = smoothstep(0.55, 0.78, n3(w * 70.0 + vec3(0.0, pc.g.time * 0.8, 0.0))) * smoothstep(1.85, 1.90, p.y);
      g.glow = vec3(4.0, 0.9, 0.08) * ember * buildHeat;
    } else {
      // flint
      g.alb = mix(vec3(0.028, 0.026, 0.026), vec3(0.11, 0.095, 0.075), smoothstep(0.4, 0.7, blot));
      g.rough = 0.35;
      depth = 0.002;
    }
  } else if (made == MT_FLAME) {
    float v = buildRing, heat = clamp(1.0 - v * 1.3 + 0.5 * (buildId - 0.5), 0.0, 1.0);
    g.alb = vec3(0.0);
    g.glow = mix(vec3(1.6, 0.16, 0.01), vec3(5.5, 2.6, 0.5), heat * heat) * (0.7 + 0.6 * buildHeat);
    return g;
  } else if (made == MT_IRON) {
    g.alb = mix(vec3(0.045, 0.040, 0.038), vec3(0.17, 0.070, 0.025), smoothstep(0.45, 0.75, 0.6 * blot + 0.4 * grain));
    g.alb *= 0.8 + 0.4 * gearFine(w, 28.0, foot);
    g.rough = 0.55;
    g.metal = 0.7;
    depth = 0.0012;
    freq = 70.0;
    likes = 0.0;
    earthy = 0.4;
  } else {  // the anvil: dark forged iron, its face hammered bright
    float face = id;
    float dent = gearFine(w, 34.0, foot);
    float rust = smoothstep(0.55, 0.75, 0.6 * blot + 0.4 * cloud) * (1.0 - face);
    g.alb = mix(vec3(0.060, 0.060, 0.064), vec3(0.20, 0.20, 0.21), face) * (0.7 + 0.6 * dent);
    g.alb = mix(g.alb, vec3(0.13, 0.055, 0.022), rust);
    g.rough = mix(mix(0.55, 0.30, face), 0.8, rust);
    g.metal = 0.85 - 0.6 * rust;
    depth = 0.0014;
    freq = 34.0;
    likes = 0.0;
    earthy = 0.0;
  }

  // weathered things are darker and greyer than fresh ones
  g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))), 0.18) * 0.85;
  // the ground before a shelter throws the sun back up under its roof
  if (kind <= BK_TARP) g.glow += g.alb * sunlight() * 0.09 * max(-n.y, 0.0);

  // ---- the weather, as gear.glsl lays it on: dirt at the foot, moss where it stays damp
  bool indoor = kind == BK_CHEST || kind == BK_TABLE || kind == BK_STOOL || kind == BK_WORKBENCH || kind == BK_PLANKFLOOR ||
                kind == BK_BED || kind == BK_WALLTORCH || kind == BK_ANVIL || kind == BK_RACK || kind >= HK_CHAIR;
  float low = smoothstep(0.42, 0.0, p.y + 0.45 * (blot - 0.5));
  if (kind == BK_PLANKFLOOR || kind == BK_STAIRS || kind >= HK_CHAIR && kind != HK_HEARTH) low = 0.0;
  if (kind == BK_FOUNDATION) low = smoothstep(0.1, -0.5, p.y + 0.5 * (blot - 0.5));
  float dirt = low * earthy * (indoor ? 0.5 : 1.0);
  g.alb = mix(g.alb, vec3(0.065, 0.045, 0.028), 0.5 * dirt * (0.5 + grain));
  if (indoor) likes *= 0.15;
  if (kind == BK_STAIRS || kind == BK_WORKBENCH || kind == BK_FOUNDATION && p.y > 0.14) likes *= 0.45;
  float cover = 0.55 * n3(w * 2.6) + 0.30 * n3(w * 11.0) + 0.15 * grain + 0.20 * max(n.y, 0.0) + 0.28 * low;
  g.moss = likes * smoothstep(0.74, 0.90, cover);
  if (g.moss > 0.0) {
    float leafy = gearFine(w, 120.0, foot), tuft = gearFine(w, 34.0, foot);
    vec3 green = mix(vec3(0.022, 0.042, 0.008), vec3(0.115, 0.165, 0.025), 0.6 * tuft + 0.4 * leafy);
    green = mix(green, vec3(0.17, 0.13, 0.030), 0.5 * smoothstep(0.55, 0.75, n3(w * 5.0 + 11.0)));
    g.alb = mix(g.alb, green * 0.75, g.moss);
    g.rough = mix(g.rough, 0.95, g.moss);
    g.metal *= 1.0 - g.moss;
  }
  float damp = smoothstep(0.55, 0.78, 0.6 * n3(w * 1.6 + 2.0) + 0.4 * blot + 0.12 * max(n.y, 0.0));
  g.wet = indoor ? 0.0 : clamp(max(damp, 0.8 * low), 0.0, 1.0);
  g.alb *= 1.0 - (g.metal > 0.5 ? 0.0 : 0.30) * g.wet;
  g.rough = mix(g.rough, 0.55 + 0.3 * g.moss, 0.7 * g.wet);

  // ---- fine relief as a tilt of the normal, long along the grain
  float fine = clamp(2.0 - 3.0 * foot * freq, 0.0, 1.0);
  vec3 slope = vec3(0.0);
  if (fine > 0.0 && depth > 0.0) {
    bool grained = made == MT_SPLIT || made == MT_PLANK || made == MT_BARK || made == MT_THATCH || made == MT_SHINGLE;
    float k = grained ? 0.93 : 0.0, e = 0.25 / freq;
    vec3 a = (w - axis * dot(w, axis) * k) * freq;
    vec3 ex = (vec3(e, 0.0, 0.0) - axis * axis.x * e * k) * freq;
    vec3 ey = (vec3(0.0, e, 0.0) - axis * axis.y * e * k) * freq;
    vec3 ez = (vec3(0.0, 0.0, e) - axis * axis.z * e * k) * freq;
    slope = (vec3(n3(a + ex), n3(a + ey), n3(a + ez)) - n3(a)) * depth * (1.0 - g.moss) * fine / e;
  }
  if (g.moss > 0.0) {
    float near_ = clamp(2.0 - 90.0 * foot, 0.0, 1.0);
    if (near_ > 0.0) {
      vec3 q = w * 40.0;
      slope += (vec3(n3(q + vec3(0.3, 0.0, 0.0)), n3(q + vec3(0.0, 0.3, 0.0)), n3(q + vec3(0.0, 0.0, 0.3))) - n3(q)) * 0.7 *
               g.moss * near_;
    }
  }
  slope -= n * dot(slope, n);
  g.bump = -slope * min(1.0, 0.8 / max(length(slope), 1e-4));
  return g;
}

vec3 kindFlat(int made, int kind, float seed) {
  if (made == MT_BARK) return vec3(0.085, 0.066, 0.045);
  if (made == MT_SPLIT || made == MT_END) return vec3(0.16, 0.115, 0.070);
  if (made == MT_PLANK) return vec3(0.135, 0.105, 0.075);
  if (made == MT_THATCH) return vec3(0.17, 0.135, 0.075);
  if (made == MT_SHINGLE) return vec3(0.095, 0.078, 0.058);
  if (made == MT_STONE) return vec3(0.15, 0.14, 0.12);
  if (made == MT_CLAY) return vec3(0.20, 0.135, 0.078);
  if (made == MT_MORTAR) return vec3(0.135, 0.10, 0.065);
  if (made == MT_LEAF) return vec3(0.125, 0.075, 0.028);
  if (made == MT_FERN) return vec3(0.070, 0.085, 0.022);
  if (made == MT_CANVAS) return vec3(0.20, 0.17, 0.11);
  if (made == MT_FLAME) return vec3(0.0);
  return vec3(0.09, 0.07, 0.05);
}

// the fire lights itself; a cold furnace and a dead torch show nothing
void kindGlow(int kind, float glow, inout GearLook g) {
  if (glow <= 0.0) g.glow = vec3(0.0);
}
#endif
