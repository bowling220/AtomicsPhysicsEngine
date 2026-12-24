// What you build (enum Build in survival.h): the shelters of the first nights, the pieces of a house and the things that stand in
// it. All of it is hand work: round poles, split logs, rough stone set in clay, lashings and wedges, so that it stands beside
// the log floor of gear.glsl. A grid cell is 3 m, a wall runs along x from y = 0 with its front to +z. See gear_family.glsl.
#include "work.glsl"

// the box round each kind
void kindBounds(int kind, float pose, out vec3 low, out vec3 high) {
  low = vec3(-1.52, 0.0, -0.19);
  high = vec3(1.52, 2.52, 0.19);
  if (kind == BK_LEANTO) {
    low = vec3(-1.46, 0.0, -1.14);
    high = vec3(1.46, 1.62, 1.05);
  } else if (kind == BK_DEBRIS) {
    low = vec3(-1.0, 0.0, -1.34);
    high = vec3(1.0, 1.24, 1.26);
  } else if (kind == BK_TARP) {
    low = vec3(-1.14, 0.0, -1.55);
    high = vec3(1.14, 1.40, 1.55);
  } else if (kind == BK_FOUNDATION) {
    low = vec3(-1.54, -1.0, -1.54);
    high = vec3(1.54, 0.23, 1.54);
  } else if (kind == BK_PLANKFLOOR) {
    low = vec3(-1.52, 0.0, -1.52);
    high = vec3(1.52, 0.22, 1.52);
  } else if (kind == BK_HALFWALL) {
    high = vec3(1.52, 1.12, 0.19);
    low.z = -0.19;
  } else if (kind == BK_STAIRS) {
    low = vec3(-0.78, 0.0, -1.55);
    high = vec3(0.78, 3.66, 1.55);
  } else if (kind == BK_THATCH || kind == BK_SHINGLES) {
    low = vec3(-1.66, 0.0, -1.72);
    high = vec3(1.66, 1.36, 1.72);
  } else if (kind == BK_GABLE) {
    high = vec3(1.52, 1.10, 0.19);
  } else if (kind == BK_POST) {
    low = vec3(-0.24, 0.0, -0.24);
    high = vec3(0.24, 2.72, 0.24);
  } else if (kind == BK_FENCE) {
    low = vec3(-1.52, 0.0, -0.14);
    high = vec3(1.52, 1.30, 0.14);
  } else if (kind == BK_WORKBENCH) {
    low = vec3(-0.96, 0.0, -0.42);
    high = vec3(0.96, 1.10, 0.42);
  } else if (kind == BK_FURNACE) {
    low = vec3(-0.62, 0.0, -0.62);
    high = vec3(0.62, 1.56, 0.76);
  } else if (kind == BK_ANVIL) {
    low = vec3(-0.40, 0.0, -0.36);
    high = vec3(0.52, 0.80, 0.36);
  } else if (kind == BK_CHEST) {
    low = vec3(-0.50, 0.0, mix(-0.32, -0.60, clamp(pose, 0.0, 1.0)));
    high = vec3(0.50, mix(0.62, 0.92, clamp(pose, 0.0, 1.0)), 0.34);
  } else if (kind == BK_BED) {
    low = vec3(-0.66, 0.0, -1.08);
    high = vec3(0.66, 0.84, 1.08);
  } else if (kind == BK_RACK) {
    low = vec3(-0.84, 0.0, -0.46);
    high = vec3(0.84, 1.74, 0.46);
  } else if (kind == BK_WALLTORCH) {
    low = vec3(-0.17, 1.15, -0.03);
    high = vec3(0.17, 2.22, 0.42);
  } else if (kind == BK_TABLE) {
    low = vec3(-0.74, 0.0, -0.44);
    high = vec3(0.74, 0.90, 0.44);
  } else if (kind == BK_STOOL) {
    low = vec3(-0.26, 0.0, -0.26);
    high = vec3(0.26, 0.52, 0.26);
  }
}

#ifndef GEAR_BOXES
void kindBegin(int kind, float glow) { buildHeat = clamp(glow, 0.0, 1.0); }
bool kindCentred(int kind) { return false; }
bool kindThin(int kind) { return false; }
bool kindFlame(int made) { return made == MT_FLAME; }
// ---- walls

// a door or window frame of hewn timber round the hole x0 = half width, y from a to b
void frame(vec3 p, float x0, float a, float b, float zh, float seed) {
  beam(p, vec3(-x0, 0.5 * (a + b), 0.0), vec3(0.055, 0.5 * (b - a) + 0.05, zh), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 1.0);
  beam(p, vec3(x0, 0.5 * (a + b), 0.0), vec3(0.055, 0.5 * (b - a) + 0.05, zh), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 2.0);
  beam(p, vec3(0.0, b + 0.04, 0.0), vec3(x0 + 0.13, 0.065, zh + 0.012), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 3.0);
  if (a > 0.1) beam(p, vec3(0.0, a - 0.035, 0.012), vec3(x0 + 0.11, 0.045, zh + 0.014), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 4.0);
  knob(p, vec3(-x0, b + 0.04, zh + 0.014), 0.018, MT_END);
  knob(p, vec3(x0, b + 0.04, zh + 0.014), 0.018, MT_END);
}

// upright boards 0.2 wide between y0 and y1, each cut and set a little differently; clip takes away
void boards(vec3 p, float y0, float y1, float z, float thick, float half_, float seed, float clip) {
  const float W = 0.2;
  float i = clamp(floor(p.x / W), -7.0, 6.0), mid = (i + 0.5) * W;
  vec3 r = gearRand(seed, 300 + int(i));
  vec3 q = vec3(p.x - mid, p.y - 0.5 * (y0 + y1), p.z - z - 0.012 * (r.x - 0.5));
  float d = boxTo(q, vec3(0.5 * W - 0.004 - 0.005 * r.y, 0.5 * (y1 - y0) - 0.03 * r.z, thick), 0.005);
  if (d < 0.02) d += 0.004 * (n3(p * vec3(27.0, 3.0, 20.0) + r) - 0.5);
  float next = max(0.5 * W - abs(q.x) + 0.004, abs(p.z - z) - thick - 0.01);
  d = max(min(d, next), max(abs(p.x) - half_, clip));
  put(d * 0.9, p.y > y1 - 0.045 - 0.03 * r.z || p.y < y0 + 0.012 ? MT_END : MT_PLANK, vec3(0.0, 1.0, 0.0), length(q.xz), r.x);
}

void plankWall(vec3 p, float seed, int kind) {
  float hole = 1e3, x0 = 0.6, a = 0.0, b = 2.15;
  if (kind == BK_PLANKWINDOW) {
    x0 = 0.46;
    a = 0.95;
    b = 1.85;
  }
  if (kind != BK_PLANKWALL) hole = max(abs(p.x) - x0, max(p.y - b, a - p.y));
  // boards behind the frame timbers, which stand proud on both faces
  boards(p, 0.05, 2.46, -0.01, 0.028, 1.47, seed, -hole);
  vec3 m = vec3(abs(p.x), p.y, p.z);
  beam(m, vec3(1.43, 1.25, 0.0), vec3(0.07, 1.25, 0.085), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 5.0 + step(0.0, p.x));
  beam(p, vec3(0.0, 0.07, 0.0), vec3(1.5, 0.07, 0.095), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 7.0);
  if (kind == BK_PLANKDOOR) gearNear = max(gearNear, -(max(abs(p.x) - x0, p.y - 0.2)));
  beam(p, vec3(0.0, 2.43, 0.0), vec3(1.5, 0.07, 0.105), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 8.0);
  knob(m, vec3(1.43, 2.43, 0.108), 0.022, MT_END);
  knob(m, vec3(1.43, 0.07, 0.098), 0.022, MT_END);
  if (kind == BK_PLANKWALL) {
    // a middle rail and two braces that keep it from leaning
    beam(p, vec3(0.0, 1.22, 0.03), vec3(1.37, 0.045, 0.028), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 9.0);
    pole(m, vec3(1.40, 1.27, 0.06), vec3(0.55, 2.38, 0.06), 0.038, MT_SPLIT, seed + 10.0);
    float nx = clamp(floor(p.x / 0.2), -7.0, 6.0) * 0.2 + 0.1;
    knob(vec3(p.x - nx, p.y, p.z), vec3(0.03, 1.22, 0.064), 0.010, MT_IRON);
    knob(vec3(p.x - nx, p.y, p.z), vec3(-0.035, 2.33, 0.03), 0.010, MT_IRON);
  } else {
    frame(p, x0 + 0.035, max(a, 0.02), b, 0.085, seed + 11.0);
  }
  if (kind == BK_PLANKWINDOW) {
    beam(p, vec3(0.0, 1.40, -0.01), vec3(0.022, 0.47, 0.022), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 17.0);
    beam(p, vec3(0.0, 1.40, -0.01), vec3(0.46, 0.022, 0.018), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 18.0);
    // the two shutters, swung out flat against the wall
    vec3 s = vec3(abs(p.x) - 0.76, p.y - 1.40, p.z - 0.085);
    float leaf = boxTo(s, vec3(0.19, 0.45, 0.018), 0.004);
    if (leaf < 0.02) leaf += 0.007 * gearJoint(s.x + 0.19, 0.127);
    put(leaf * 0.9, MT_PLANK, vec3(0.0, 1.0, 0.0), 0.0, 0.3 * sign(p.x));
    beam(s, vec3(0.0, 0.30, 0.028), vec3(0.19, 0.035, 0.012), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 19.0);
    beam(s, vec3(0.0, -0.30, 0.028), vec3(0.19, 0.035, 0.012), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 20.0);
    put(boxTo(vec3(s.x + 0.12, abs(s.y) - 0.30, s.z - 0.042), vec3(0.09, 0.016, 0.005), 0.003), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  } else if (kind == BK_PLANKDOOR) {
    float leaf = boxTo(p - vec3(0.0, 1.07, 0.0), vec3(0.578, 1.065, 0.028), 0.006);
    if (leaf < 0.03) leaf += 0.009 * gearJoint(p.x + 0.578, 0.193) + 0.004 * (n3(p * vec3(30.0, 3.0, 30.0)) - 0.5);
    put(leaf * 0.9, MT_PLANK, vec3(0.0, 1.0, 0.0), 0.0, floor((p.x + 0.578) / 0.193) * 0.37);
    vec3 l = vec3(p.x, abs(p.y - 1.07) - 0.72, p.z - 0.042);
    beam(l, vec3(0.0), vec3(0.53, 0.062, 0.016), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 21.0);
    vec2 v = vec2(p.x, p.y - 1.07);
    float brace = max(abs(dot(v, vec2(0.80, -0.60))) - 0.055, max(abs(v.y) - 0.66, abs(p.z - 0.040) - 0.014));
    put(max(brace, abs(p.x) - 0.53), MT_SPLIT, vec3(0.6, 0.8, 0.0), 0.0, 0.7);
    put(boxTo(vec3(p.x + 0.26, l.y, p.z - 0.062), vec3(0.32, 0.024, 0.006), 0.004), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
    float bx = clamp(floor((p.x + 0.50) / 0.14 + 0.5), 0.0, 3.0) * 0.14 - 0.50;
    knob(vec3(p.x - bx, l.y, p.z), vec3(0.0, 0.0, 0.069), 0.012, MT_IRON);
    vec3 h = p - vec3(0.40, 1.06, 0.048);
    put(length(vec2(length(h.xy) - 0.048, h.z - 0.006)) - 0.008, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
    knob(h, vec3(0.0, 0.05, 0.0), 0.022, MT_IRON);
  }
}

// woven withies over and under upright stakes, partly daubed with clay
void weave(vec3 p, float seed, float clip) {
  const float S = 0.36, H = 0.062;
  float j = floor(p.y / H);
  [[dont_unroll]] for (int k = -1; k <= 1; k++) {
    float row = j + float(k);
    if (row < 1.0 || row > 37.0) continue;
    vec3 r = gearRand(seed, 400 + int(row));
    float y = (row + 0.5) * H + 0.010 * sin(p.x * (2.0 + 2.0 * r.x) + 6.0 * r.y) + 0.006 * (r.z - 0.5);
    float z = 0.038 * sin(PI * (p.x / S + row + 0.5));
    float thick = 0.022 + 0.008 * r.x + 0.002 * sin(p.x * 11.0 + 9.0 * r.z);
    float d = max(length(vec2((p.y - y), (p.z - z) * 0.9)) - thick, abs(p.x) - 1.42);
    put(max(d, clip) * 0.8, r.y < 0.3 ? MT_SPLIT : MT_BARK, vec3(1.0, 0.0, 0.0), 0.0, r.x + 0.1 * row);
  }
}

void wattle(vec3 p, float seed, int kind) {
  float hole = kind == BK_WATTLEDOOR ? max(abs(p.x) - 0.62, p.y - 2.14) : 1e3;
  weave(p, seed, -hole);
  // stakes and the corner posts
  float i = clamp(floor(p.x / 0.36 + 0.5), -3.0, 3.0), x = i * 0.36;
  if (kind == BK_WATTLE || abs(x) > 0.66)
    pole(p, vec3(x, 0.0, 0.0), vec3(x + 0.012 * sin(x * 7.0), 2.42 + 0.06 * sin(x * 13.0 + seed), 0.0), 0.027, MT_BARK, i + seed);
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(1.43, 0.0, 0.0), vec3(1.43, 2.50, 0.0), 0.068, MT_BARK, seed + step(0.0, p.x));
  pole(p, vec3(-1.5, 2.40, 0.0), vec3(1.5, 2.42, 0.0), 0.062, MT_BARK, seed + 3.0);
  lash(m, vec3(1.43, 2.40, 0.0), vec3(0.707, 0.707, 0.0), 0.085, 0.04);
  lash(m, vec3(1.43, 2.40, 0.0), vec3(-0.707, 0.707, 0.0), 0.085, 0.04);
  // the daub: trodden clay and grass smeared on from below by hand, cracked in drying, crumbling at its edge
  float lean = gearRand(seed, 5).x - 0.5;
  float edge = 0.92 + 0.85 * (n3(vec3(p.x * 1.3, seed, 2.0)) - 0.4) + 0.45 * lean * p.x + 0.30 * (n3(p * 4.5) - 0.5) +
               0.13 * (n3(p * 14.0) - 0.5);
  float daub = max(abs(p.z) - 0.058, max(p.y - edge, max(abs(p.x) - 1.42, -hole + 0.02))) * 0.7;
  if (daub < 0.04) {
    // finger strokes, sweeping one way here and another there
    vec2 v = turned(p.xy, 1.6 * (n3(vec3(floor(p.x * 2.6), floor(p.y * 2.6 + 0.5 * floor(p.x * 2.6)), seed)) - 0.5) + 0.5);
    daub += 0.016 * (n3(vec3(v.x * 5.0, v.y * 34.0, seed)) - 0.5) + 0.018 * (n3(p * 8.0 + seed) - 0.5) +
            0.007 * (n3(p * 31.0) - 0.5) + 0.010 * gearCrack(p * 2.3, seed);
  }
  put(daub * 0.75, MT_CLAY, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  if (kind == BK_WATTLEDOOR) {
    pole(m, vec3(0.66, 0.0, 0.0), vec3(0.66, 2.42, 0.0), 0.052, MT_BARK, seed + 5.0 + step(0.0, p.x));
    pole(p, vec3(-0.75, 2.17, 0.0), vec3(0.75, 2.19, 0.0), 0.046, MT_BARK, seed + 7.0);
    lash(m, vec3(0.66, 2.18, 0.0), vec3(0.0, 1.0, 0.0), 0.066, 0.05);
    // the leaf: a hurdle of its own, hung on rope loops
    float inside = max(abs(p.x) - 0.555, abs(p.y - 1.08) - 1.0);
    vec3 q = p - vec3(0.0, 0.0, 0.06);
    float jj = floor(q.y / 0.07);
    float z = 0.022 * sin(PI * (q.x / 0.37 + jj));
    float d = max(length(vec2(mod(q.y, 0.07) - 0.035, q.z - z)) - 0.022, inside);
    put(d * 0.75, MT_BARK, vec3(1.0, 0.0, 0.0), 0.0, 0.13 * jj);
    pole(q, vec3(-0.55, 0.06, 0.0), vec3(-0.55, 2.12, 0.0), 0.034, MT_SPLIT, seed + 8.0);
    pole(q, vec3(0.55, 0.06, 0.0), vec3(0.55, 2.12, 0.0), 0.034, MT_SPLIT, seed + 9.0);
    pole(q, vec3(0.0, 0.08, 0.0), vec3(0.0, 2.08, 0.0), 0.022, MT_BARK, seed + 10.0);
    pole(q, vec3(-0.55, 0.16, 0.035), vec3(0.55, 1.95, 0.035), 0.026, MT_SPLIT, seed + 11.0);
    pole(q, vec3(-0.57, 2.07, 0.01), vec3(0.57, 2.07, 0.01), 0.030, MT_SPLIT, seed + 12.0);
    pole(q, vec3(-0.57, 0.12, 0.01), vec3(0.57, 0.12, 0.01), 0.030, MT_SPLIT, seed + 13.0);
    lash(q, vec3(-0.60, 1.82, -0.01), vec3(0.0, 1.0, 0.0), 0.075, 0.028);
    lash(q, vec3(-0.60, 0.42, -0.01), vec3(0.0, 1.0, 0.0), 0.075, 0.028);
    lash(q, vec3(0.55, 1.12, 0.0), vec3(0.0, 1.0, 0.0), 0.048, 0.05);
  }
}

void stoneWall(vec3 p, float seed, int kind) {
  float hole = 1e3, x0 = 0.62, a = 0.0, b = 2.16;
  if (kind == BK_STONEWINDOW) {
    x0 = 0.42;
    a = 1.0;
    b = 1.80;
  }
  if (kind != BK_STONEWALL) hole = max(abs(p.x) - x0 - 0.04, max(p.y - b - 0.1, a - 0.08 - p.y));
  float clip = max(max(abs(p.x) - 1.5, p.y - 2.5), -hole);
  courses(p, 0.165, 0.25, 0.44, seed, clip);
  // the clay between them, pushed in and smoothed with a thumb
  float m = max(abs(p.z) - 0.115, clip);
  if (m < 0.04) m += 0.018 * (n3(p * 13.0 + seed) - 0.5) + 0.007 * (n3(p * 47.0) - 0.5);
  put(m * 0.85, MT_MORTAR, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  if (kind == BK_STONEWALL) return;
  // a long lintel stone over the opening
  vec3 l = p - vec3(0.0, b + 0.14, 0.0);
  float lintel = boxTo(l, vec3(x0 + 0.25, 0.115, 0.17), 0.04);
  if (lintel < 0.05) lintel += 0.028 * (n3(p * 7.0 + seed) - 0.5) + 0.008 * (n3(p * 33.0) - 0.5);
  put(lintel * 0.85, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 1.7);
  frame(p, x0, max(a, 0.02), b, 0.11, seed + 11.0);
  if (kind == BK_STONEWINDOW) {
    float sill = boxTo(p - vec3(0.0, a - 0.085, 0.03), vec3(x0 + 0.17, 0.055, 0.155), 0.025);
    if (sill < 0.05) sill += 0.02 * (n3(p * 9.0) - 0.5);
    put(sill * 0.85, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 2.4);
    for (int i = -1; i <= 1; i++)
      pole(p, vec3(0.19 * float(i), a, -0.02), vec3(0.19 * float(i), b, -0.02), 0.022, MT_SPLIT, float(i) + seed);
    pole(p, vec3(-x0, 1.42, -0.02), vec3(x0, 1.42, -0.02), 0.019, MT_BARK, seed + 6.0);
    lash(p, vec3(0.0, 1.42, -0.02), vec3(0.0, 1.0, 0.0), 0.034, 0.03);
  } else {
    float leaf = boxTo(p - vec3(0.0, 1.06, -0.02), vec3(0.565, 1.055, 0.032), 0.006);
    if (leaf < 0.03) leaf += 0.009 * gearJoint(p.x + 0.565, 0.226) + 0.004 * (n3(p * vec3(30.0, 3.0, 30.0)) - 0.5);
    put(leaf * 0.9, MT_PLANK, vec3(0.0, 1.0, 0.0), 0.0, floor((p.x + 0.565) / 0.226) * 0.31);
    vec3 s = vec3(p.x + 0.06, abs(p.y - 1.06) - 0.68, p.z - 0.022);
    put(boxTo(s, vec3(0.50, 0.040, 0.008), 0.006), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
    float bx = clamp(floor((p.x + 0.45) / 0.15 + 0.5), 0.0, 6.0) * 0.15 - 0.45;
    knob(vec3(p.x - bx, s.y, p.z), vec3(0.0, 0.0, 0.033), 0.017, MT_IRON);
    knob(vec3(p.x - bx, p.y, p.z), vec3(0.0, 1.06, 0.015), 0.014, MT_IRON);
    vec3 h = p - vec3(0.40, 1.02, 0.028);
    put(length(vec2(length(h.xy) - 0.055, h.z - 0.006)) - 0.009, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
    knob(h, vec3(0.0, 0.058, 0.0), 0.025, MT_IRON);
  }
}

// the split logs of gearLogWall with a window cut through, or half as high with a hewn top rail
void logPiece(vec3 p, float seed, int kind) {
  bool window_ = kind == BK_LOGWINDOW;
  float hole = window_ ? max(abs(p.x) - 0.50, max(p.y - 1.86, 0.94 - p.y)) : 1.02 - p.y;
  float d = max(gearLogs(p, seed, 1.50), -hole);
  bool cut = abs(p.x) > 1.485 || window_ && abs(p.x) < 0.52 && p.y > 0.92 && p.y < 1.88;
  put(d, cut ? MT_END : p.z < -0.07 ? MT_SPLIT : MT_BARK, vec3(1.0, 0.0, 0.0), 0.0, -1.0);
  float clay = boxTo(p - vec3(0.0, 1.25, -0.035), vec3(1.485, 1.245, 0.035), 0.008) + 0.006 * (n3(p * 21.0) - 0.5);
  put(max(clay, -hole), MT_MORTAR, vec3(1.0, 0.0, 0.0), 0.0, -1.0);
  if (window_) {
    frame(p, 0.50, 0.96, 1.84, 0.105, seed + 2.0);
    beam(p, vec3(0.0, 1.40, -0.02), vec3(0.025, 0.46, 0.025), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 12.0);
    beam(p, vec3(0.0, 1.40, -0.02), vec3(0.47, 0.022, 0.018), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 13.0);
  } else {
    // the rail along the top and a short post at each end
    beam(p, vec3(0.0, 1.062, -0.01), vec3(1.5, 0.040, 0.135), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 14.0);
    vec3 m = vec3(abs(p.x), p.y, p.z);
    beam(m, vec3(1.40, 0.51, 0.055), vec3(0.06, 0.51, 0.055), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 15.0);
    knob(m, vec3(1.40, 0.90, 0.115), 0.022, MT_END);
    knob(m, vec3(1.40, 0.28, 0.115), 0.022, MT_END);
  }
}

// ---- floors

void foundation(vec3 p, float seed) {
  // the four faces: dry stone down into the slope
  bool xs = abs(p.x) > abs(p.z);
  vec3 q = vec3(xs ? p.z : p.x, p.y + 1.0, (xs ? abs(p.x) : abs(p.z)) - 1.34);
  float clip = max(max(abs(q.x) - 1.5, p.y - 0.165), -p.y - 1.0);
  courses(q, 0.165, 0.29, 0.54, seed + (xs ? 3.0 : 0.0) + step(0.0, xs ? p.x : p.z), clip);
  float core = boxTo(p - vec3(0.0, -0.43, 0.0), vec3(1.40, 0.56, 1.40), 0.02);
  if (core < 0.03) core += 0.02 * (n3(p * 11.0) - 0.5);
  putFlat(core * 0.85, MT_MORTAR);
  // flagstones on top: rows of different depth, slabs of different length
  float zz = p.z + 1.5 + 0.07 * sin(p.x * 2.1 + seed);
  float j = clamp(floor(zz / 0.6), 0.0, 4.0);
  vec3 row = gearRand(seed, 180 + int(j));
  float W = 0.55 + 0.45 * row.x, xx = p.x + 1.5 + row.y * W + 0.05 * sin(p.z * 3.7 + seed), i = floor(xx / W);
  vec3 r = hash3(ivec2(int(i) + 8, int(j) + int(fract(seed * 0.1031) * 900.0)), 1417);
  vec2 u = vec2(xx - (i + 0.5) * W, zz - (j + 0.5) * 0.6);
  vec2 h = vec2(0.5 * W, 0.3) - 0.012 - 0.012 * r.y;
  float top = 0.202 - 0.018 * r.x;
  float d = boxTo(vec3(u.x, p.y - top + 0.05, u.y), vec3(h.x, 0.05, h.y), 0.022);
  d = max(d, dot(abs(u), vec2(0.7071)) - (h.x + h.y) * 0.7071 + 0.02 + 0.09 * r.z);
  if (d < 0.04) d += 0.016 * (n3(p * 7.0 + seed) - 0.5) + 0.006 * (n3(p * 29.0) - 0.5);
  vec2 edge = vec2(0.5 * W, 0.3) - abs(u) + 0.011;
  d = min(d, max(min(edge.x, edge.y), p.y - 0.2));
  d = max(d, max(abs(p.x) - 1.52, abs(p.z) - 1.52));
  put(d * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, r.x * 3.0 + r.y);
  float bed_ = boxTo(p - vec3(0.0, 0.14, 0.0), vec3(1.47, 0.038, 1.47), 0.01);
  if (bed_ < 0.03) bed_ += 0.012 * (n3(p * 19.0) - 0.5);
  putFlat(bed_ * 0.85, MT_MORTAR);
}

void plankFloor(vec3 p, float seed) {
  const float W = 0.25;
  float i = clamp(floor((p.z + 1.5) / W), 0.0, 11.0);
  vec3 r = gearRand(seed, 140 + int(i));
  vec3 q = vec3(p.x - 0.01 * (r.x - 0.5), p.y - 0.170 + 0.004 * r.y, p.z + 1.5 - (i + 0.5) * W);
  float d = boxTo(q, vec3(1.50 - 0.012 * r.z, 0.030, 0.5 * W - 0.004), 0.006);
  if (d < 0.02) d += 0.0035 * (n3(p * vec3(3.0, 25.0, 25.0) + r) - 0.5);
  d = min(d, max(0.5 * W - abs(q.z) + 0.004, abs(q.y) - 0.035));
  put(d * 0.9, abs(p.x) > 1.488 ? MT_END : MT_PLANK, vec3(1.0, 0.0, 0.0), length(q.yz), r.x);
  // nail heads over the joists, two to a board
  float jx = clamp(floor(p.x / 1.3 + 0.5), -1.0, 1.0) * 1.3;
  put(length(vec3(p.x - jx, q.y - 0.029, abs(q.z) - 0.07)) - 0.011, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  float x = p.x - jx;
  beam(vec3(x, p.y, p.z), vec3(0.0, 0.085, 0.0), vec3(0.085, 0.055, 1.46), vec3(0.0, 0.0, 1.0), MT_SPLIT, seed + jx);
  beam(vec3(p.x, p.y, abs(p.z)), vec3(0.0, 0.045, 1.42), vec3(1.46, 0.045, 0.06), vec3(1.0, 0.0, 0.0), MT_BARK, seed + 4.0);
}

// ---- stairs and roofs

void stairs(vec3 p, float seed) {
  float i = clamp(floor((1.5 - p.z) / 0.25), 0.0, 11.0);
  [[dont_unroll]] for (int k = -1; k <= 1; k++) {
    float j = i + float(k);
    if (j < 0.0 || j > 11.0) continue;
    vec3 r = gearRand(seed, 160 + int(j));
    // a split log for a tread, round side down
    vec3 q = vec3(p.x - 0.014 * (r.x - 0.5), p.y - (j + 1.0) * 0.225, p.z - (1.375 - 0.25 * j));
    float d = max(length(vec2(q.z * 0.92, q.y * 1.5 + 0.02)) - 0.133, q.y + 0.004 * r.y);
    d = max(d, abs(q.x) - 0.70 - 0.02 * r.z);
    if (d < 0.03) d += 0.005 * (n3(vec3(p.x * 9.0, p.y * 24.0, p.z * 24.0) + r) - 0.5);
    put(d * 0.8, abs(q.x) > 0.685 ? MT_END : q.y > -0.025 ? MT_SPLIT : MT_BARK, vec3(1.0, 0.0, 0.0), length(q.yz), r.x);
  }
  const vec3 UP = vec3(0.0, 0.669, -0.743);
  vec3 m = vec3(abs(p.x) - 0.58, p.y, p.z);
  // the two stringers under the treads, cut flat at the floor
  float s = dot(m - vec3(0.0, 0.0, 1.5), UP), e = dot(m - vec3(0.0, 0.0, 1.5), vec3(0.0, 0.743, 0.669));
  float str = boxTo(vec3(m.x, e + 0.13, s - 1.98), vec3(0.055, 0.095, 2.02), 0.02);
  if (str < 0.03) str += 0.006 * (n3(p * vec3(20.0, 7.0, 7.0)) - 0.5);
  put(max(str, -p.y) * 0.9, MT_BARK, UP, length(vec2(m.x, e + 0.13)), seed);
  pole(m, vec3(0.0, 0.0, -1.34), vec3(0.0, 2.38, -1.34), 0.07, MT_BARK, seed + step(0.0, p.x));
  pole(p, vec3(-0.66, 1.5, -1.34), vec3(0.66, 0.2, -1.34), 0.04, MT_BARK, seed + 2.0);
  lash(m, vec3(0.0, 2.33, -1.34), vec3(0.0, 1.0, 0.0), 0.09, 0.05);
  // a hand rail on one side
  float n = clamp(floor((1.5 - p.z) / 0.9), 0.0, 3.0);
  float z = 1.35 - 0.9 * n, y = (1.5 - z) * 0.9;
  pole(p, vec3(0.69, max(y - 0.2, 0.0), z), vec3(0.69, y + 0.92, z), 0.034, MT_BARK, seed + n);
  pole(p, vec3(0.69, 1.01, 1.45), vec3(0.69, 3.53, -1.35), 0.042, MT_SPLIT, seed + 9.0);
  lash(p, vec3(0.69, y + 0.92, z), vec3(0.0, 1.0, 0.0), 0.05, 0.03);
}

// the roof's two slopes: q = (|z|, y - 1.14), along runs down the slope from the ridge, e stands on it (as gearRoof has it)
const vec2 SLOPE_DOWN = vec2(0.8321, -0.5547), SLOPE_OUT = vec2(0.5547, 0.8321);

void rafters(vec3 p, float along, float e, float seed) {
  float x = abs(abs(p.x) - 0.72) - 0.66;
  float rafter = max(length(vec2(x, e + 0.155)) - 0.052, max(along - 1.80, -along - 0.05));
  put(rafter * 0.9, along > 1.78 ? MT_END : MT_BARK, vec3(0.0, -0.555, 0.832 * sign(p.z + 1e-4)), length(vec2(x, e + 0.155)), seed);
  float b = (fract(along * 2.2) - 0.5) / 2.2;
  put(max(length(vec2(b, e + 0.11)) - 0.022, max(along - 1.75, abs(p.x) - 1.52)), MT_SPLIT, vec3(1.0, 0.0, 0.0), 0.0, 0.4);
}

void thatch(vec3 p, float seed) {
  vec2 q = vec2(abs(p.z), p.y - 1.14);
  float along = dot(q, SLOPE_DOWN), e = dot(q, SLOPE_OUT), side = step(0.0, p.z);
  // courses whose lower ends are shaggy: straw by straw longer or shorter
  float wander = 0.55 * n3(vec3(p.x * 7.0, seed, side * 7.0)) + 0.28 * n3(vec3(p.x * 29.0, along * 2.0, seed)) +
                 0.12 * n3(vec3(p.x * 83.0, along * 3.0, seed));
  float row = fract(along * 2.7 + wander);
  float top = e - 0.048 * min(row * 1.1, 5.0 * (1.0 - row));
  float ragged = 0.11 * (n3(vec3(p.x * 13.0, seed, side * 9.0)) - 0.5) + 0.08 * (n3(vec3(p.x * 47.0, seed, side * 3.0)) - 0.5);
  if (top < 0.06) {
    // bundles, and the single straws on them
    top -= 0.030 * (n3(vec3(p.x * 13.0, along * 2.2, seed)) - 0.5) + 0.020 * (n3(vec3(p.x * 48.0, along * 5.0, seed)) - 0.5) +
           0.008 * (n3(vec3(p.x * 125.0, along * 13.0, seed)) - 0.5);
  }
  float straw = max(max(top, -0.10 - e), max(along - 1.83 - ragged, abs(p.x) - 1.59 - 0.35 * ragged));
  put(max(straw, -along - 0.1) * 0.55, MT_THATCH, vec3(0.0, -0.555, 0.832 * sign(p.z + 1e-4)), row,
      n3(vec3(p.x * 13.0, floor(along * 2.7 + wander), side)));
  // the ridge: a roll of straw bent over, held down by crossed pegs and two rods on each slope
  float tuft = n3(vec3(p.x * 40.0, p.y * 14.0, p.z * 14.0 + seed)) - 0.5;
  float roll = max(length((q - vec2(0.0, 0.015)) * vec2(1.0, 1.15)) - 0.092 - 0.028 * tuft + 0.008 * sin(p.x * 25.0),
                   abs(p.x) - 1.62);
  put(roll * 0.6, MT_THATCH, vec3(0.0, 0.0, 1.0), 0.5, 0.7);
  vec2 rod = vec2(min(abs(along - 0.20), abs(along - 1.20)), e - 0.045);
  put(max(length(rod) - 0.017, abs(p.x) - 1.56), MT_SPLIT, vec3(1.0, 0.0, 0.0), 0.0, 0.2);
  float px_ = mod(p.x + 0.20, 0.40) - 0.20;
  if (abs(p.x) < 1.5) {
    pole(vec3(px_, p.y, abs(p.z)), vec3(-0.10, 1.07, 0.09), vec3(0.05, 1.33, 0.0), 0.014, MT_BARK, 2.0);
    pole(vec3(px_, p.y, abs(p.z)), vec3(0.10, 1.07, 0.09), vec3(-0.05, 1.32, 0.0), 0.014, MT_BARK, 3.0);
  }
  rafters(p, along, e, seed);
}

void shingles(vec3 p, float seed) {
  vec2 q = vec2(abs(p.z), p.y - 1.14);
  float along = dot(q, SLOPE_DOWN), e = dot(q, SLOPE_OUT), side = step(0.0, p.z);
  const float C = 0.23, W = 0.17;
  // which course, then which shingle of it; the lower edge of each is split a little longer or shorter
  float c = floor(along / C), off = hash3(ivec2(int(c) + 8, int(side)), 1421).x;
  float u = p.x / W + off * 3.0, k = floor(u);
  vec3 r = hash3(ivec2(int(k) + 64, int(c) + 8 + int(side) * 32), 1423);
  float f = along / C - c - 0.22 * (r.x - 0.5);
  float c2 = f > 1.0 ? f - 1.0 : f < 0.0 ? f + 1.0 : f;
  // each rises towards its lower end, where it laps over the course below
  float lift = 0.030 * min(c2 * 1.1, 10.0 * (1.0 - c2)) + 0.010 * (r.y - 0.5) * (fract(u) - 0.5) + 0.006 * r.z;
  float gap = 0.5 - abs(fract(u) - 0.5);
  float top = e - lift + 0.014 * (1.0 - smoothstep(0.0, 0.05, gap));
  if (top < 0.03) top += 0.004 * (n3(vec3(p.x * 40.0, along * 4.0, seed)) - 0.5);
  float d = max(max(top, -0.085 - e), max(along - 1.84 - 0.05 * (r.x - 0.5), abs(p.x) - 1.60));
  put(max(d, -along - 0.1) * 0.6, MT_SHINGLE, vec3(0.0, -0.555, 0.832 * sign(p.z + 1e-4)), c2, r.y + 0.13 * r.z);
  // ridge boards lapping each other, pinned with pegs
  vec2 v = vec2(along - 0.07, e - 0.055);
  float cap = boxTo(vec3(p.x, v.y, v.x), vec3(1.62, 0.018, 0.095), 0.006);
  put(cap * 0.85, abs(p.x) > 1.6 ? MT_END : MT_SPLIT, vec3(1.0, 0.0, 0.0), 0.0, side);
  float px_ = mod(p.x, 0.5) - 0.25;
  put(max(length(vec3(px_, v.y - 0.02, v.x)) - 0.020, abs(p.x) - 1.55), MT_END, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  pole(p, vec3(-1.62, 1.19, 0.0), vec3(1.62, 1.19, 0.0), 0.045, MT_BARK, seed);
  rafters(p, along, e, seed);
}

void gable(vec3 p, float seed) {
  // the underside of the roof above: y = 1.008 - 0.6666 |x|
  float over = (p.y - 1.005 + 0.6666 * abs(p.x)) * 0.832;
  boards(p, 0.02, 1.02, 0.0, 0.026, 1.5, seed + 3.0, max(over + 0.035, -p.y));
  vec3 m = vec3(abs(p.x), p.y, p.z);
  beam(p, vec3(0.0, 0.055, 0.02), vec3(1.46, 0.055, 0.06), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 1.0);
  pole(m, vec3(1.45, 0.02, 0.04), vec3(0.0, 0.985, 0.04), 0.048, MT_BARK, seed + step(0.0, p.x));
  beam(p, vec3(0.0, 0.51, 0.045), vec3(0.05, 0.43, 0.022), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 2.0);
  knob(p, vec3(0.0, 0.90, 0.092), 0.022, MT_END);
  knob(m, vec3(1.22, 0.10, 0.092), 0.022, MT_END);
  knob(p, vec3(0.0, 0.055, 0.084), 0.022, MT_END);
}

void post(vec3 p, float seed) {
  // hewn eight-sided from one trunk
  vec2 a = abs(p.xz);
  float d = max(max(max(a.x, a.y) - 0.096, (a.x + a.y) * 0.7071 - 0.114), abs(p.y - 1.37) - 1.33);
  if (d < 0.03) d += 0.007 * (n3(p * vec3(22.0, 7.0, 22.0) + seed) - 0.5) - 0.004 * abs(sin(p.y * 13.0 + 3.0 * n3(p * 9.0)));
  put(d * 0.85, p.y > 2.695 ? MT_END : MT_SPLIT, vec3(0.0, 1.0, 0.0), length(p.xz), seed);
  float stone = cobble(p - vec3(0.0, 0.035, 0.0), vec3(0.19, 0.075, 0.18), gearRand(seed, 7));
  if (stone < 0.05) stone += 0.025 * (n3(p * 12.0) - 0.5);
  put(stone * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 0.8);
  // a saddle piece on top to take the beam, pinned through
  beam(p, vec3(0.0, 2.645, 0.0), vec3(0.215, 0.055, 0.105), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 3.0);
  lash(p, vec3(0.0, 2.46, 0.0), vec3(0.0, 1.0, 0.0), 0.110, 0.055);
  lash(p, vec3(0.0, 0.42, 0.0), vec3(0.0, 1.0, 0.0), 0.108, 0.028);
  knob(p, vec3(0.13, 2.645, 0.108), 0.018, MT_END);
  knob(p, vec3(-0.13, 2.645, 0.108), 0.018, MT_END);
  knob(p, vec3(0.0, 2.25, 0.098), 0.022, MT_END);
}

void fence(vec3 p, float seed) {
  float i = clamp(floor(p.x / 1.45 + 0.5), -1.0, 1.0);
  pole(p, vec3(1.44 * i, 0.0, 0.0), vec3(1.44 * i + 0.014 * i, 1.24, 0.0), 0.062, MT_BARK, seed + i);
  pole(p, vec3(-1.5, 0.40, 0.045), vec3(1.5, 0.42, 0.045), 0.036, MT_SPLIT, seed + 4.0);
  pole(p, vec3(-1.5, 0.87, 0.045), vec3(1.5, 0.85, 0.045), 0.040, MT_BARK, seed + 5.0);
  lash(p, vec3(1.44 * i, 0.41, 0.03), vec3(0.0, 1.0, 0.0), 0.085, 0.030);
  lash(p, vec3(1.44 * i, 0.86, 0.03), vec3(0.0, 1.0, 0.0), 0.088, 0.032);
  // stakes woven between the rails, pointed with the axe
  float k = floor(p.x / 0.19);
  if (abs(p.x) < 1.36) {
    vec3 r = gearRand(seed, 500 + int(k));
    float top = 0.98 + 0.14 * r.x, x = p.x - (k + 0.5) * 0.19 - 0.012 * (r.y - 0.5) * p.y;
    float rr = length(vec2(x, p.z - 0.002));
    float cone = (rr - min(0.026 + 0.006 * r.z, (top - p.y) * 0.32)) * 0.9;
    float d = max(max(cone, p.y - top), 0.04 - p.y);
    d = min(d, max(0.095 - abs(x) - 0.03, abs(p.z) - 0.035));
    put(d * 0.8, p.y > top - 0.085 ? MT_SPLIT : MT_BARK, vec3(0.0, 1.0, 0.0), rr, r.x);
  }
}

// ---- shelters

// dry litter trodden into a bed
void litter(vec3 p, vec3 c, vec2 size, float high_, float seed) {
  vec3 q = p - c;
  float out_ = length(q.xz / size);
  float d = q.y - high_ * max(1.0 - out_ * out_, 0.0);
  if (d < 0.08) d -= 0.030 * (n3(p * 9.0 + seed) - 0.5) + 0.016 * (n3(p * 31.0) - 0.5);
  put(max(d * 0.7, (out_ - 1.0) * min(size.x, size.y)), MT_LEAF, vec3(1.0, 0.0, 0.0), 0.0, 0.3);
}

// fern fronds laid on a slope in courses, each hanging over the one below. v: across, down the slope, out from it
void fronds(vec3 v, float len, float seed) {
  const float ROW = 0.30, COL = 0.17;
  float row = floor(v.y / ROW);
  [[dont_unroll]] for (int i = -1; i <= 0; i++) {
    float j = row + float(i);
    if (j < -0.5 || j > 5.5) continue;
    float shift = fract(j * 0.618 + seed * 0.13);
    float col = floor(v.x / COL + shift);
    [[dont_unroll]] for (int k = -1; k <= 1; k++) {
      float c = col + float(k);
      vec3 r = hash3(ivec2(int(c) + 64, int(j) + 8 + int(fract(seed * 0.1031) * 900.0)), 1433);
      float long_ = min(0.46 + 0.20 * r.y, len + 0.10 - j * ROW);
      float t = clamp((v.y - j * ROW + 0.04 * r.z) / max(long_, 0.1), 0.0, 1.0);
      float x = v.x - (c - shift + 0.5 + 0.7 * (r.x - 0.5)) * COL - (r.z - 0.5) * 0.55 * (t - 0.3) - 0.03 * sin(3.0 * t + 6.0 * r.y);
      // the leaflets saw out from the middle rib
      float saw = fract(t * (13.0 + 6.0 * r.x) - abs(x) * 17.0);
      saw = min(saw, 3.0 * (1.0 - saw));
      float wide = (0.085 + 0.045 * r.z) * min(1.0, 5.0 * t + 0.15) * (1.0 - t * t * 0.95) * (0.55 + 0.45 * saw);
      float flat_ = max(abs(x) - wide, max(j * ROW - 0.04 * r.z - v.y, v.y - j * ROW + 0.04 * r.z - long_));
      // it rises to lie on the next course and droops at its tip and edges
      float lift = 0.055 + 0.085 * t - 0.05 * t * t * t - 0.5 * abs(x) * 0.6 + 0.02 * r.x;
      float d = max(flat_, abs(v.z - lift) - 0.009);
      put(d * 0.65, MT_FERN, vec3(0.0, -0.64, -0.77), saw * (1.0 - smoothstep(0.004, 0.012, abs(x))) + 0.35 * t, r.y * 3.0 + r.x);
    }
  }
}

void leanTo(vec3 p, float seed) {
  const vec3 TOP = vec3(0.0, 1.32, 0.66), FOOT = vec3(0.0, 0.03, -1.0);
  vec3 U = normalize(FOOT - TOP);
  vec3 N = vec3(0.0, -U.z, U.y);
  if (N.y < 0.0) N = -N;
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  // two forked uprights and the ridge pole lying in them
  pole(m, vec3(1.18, 0.0, 0.70), vec3(1.16, 1.24, 0.66), 0.052, MT_BARK, seed + step(0.0, p.x));
  pole(m, vec3(1.16, 1.17, 0.66), vec3(1.13, 1.55, 0.76), 0.032, MT_BARK, seed + 2.0);
  pole(m, vec3(1.16, 1.17, 0.66), vec3(1.20, 1.56, 0.56), 0.034, MT_BARK, seed + 3.0);
  pole(p, vec3(-1.38, 1.32, 0.66), vec3(1.38, 1.35, 0.66), 0.048, MT_BARK, seed + 4.0);
  lash(m, vec3(1.165, 1.21, 0.665), vec3(0.0, 1.0, 0.0), 0.062, 0.045);
  // the sticks that lean on it
  float i = clamp(floor(p.x / 0.23 + 0.5), -5.0, 5.0);
  vec3 r = gearRand(seed, 520 + int(i));
  vec3 off = vec3(0.23 * i + 0.05 * (r.x - 0.5), 0.0, 0.0);
  pole(p - off, TOP + vec3(0.0, 0.05, 0.0) - U * (0.02 + 0.09 * r.z), FOOT + vec3(0.07 * (r.z - 0.5), 0.0, 0.0),
       0.022 + 0.009 * r.x, MT_BARK, r.x * 9.0);
  // the fern thatch on them
  vec3 v = p - TOP;
  float s = dot(v, U), e = dot(v, N), len = length(FOOT - TOP);
  float out_ = max(max(e - 0.24, -e), max(abs(p.x) - 1.42, max(-s - 0.10, s - len - 0.12)));
  if (out_ < 0.05) {
    fronds(vec3(p.x, s + 0.03, e), len, seed);
    // old growth packed underneath, so that no sky shows through
    float ragged = 0.14 * (n3(vec3(p.x * 9.0, s * 5.0, seed + 2.0)) - 0.5);
    float mat_ = max(abs(e - 0.060 - 0.04 * (n3(p * 13.0) - 0.5)) - 0.032,
                     max(max(-s + ragged * 0.6, s - len + 0.03 + ragged), abs(p.x) - 1.26 - ragged));
    float side = abs(fract(p.x * 4.5 + 1.3 * floor(s * 2.4)) - 0.5);
    float leaflet = abs(fract(s * 19.0 - side * 7.0) - 0.5);
    put(mat_ * 0.8, MT_FERN, U, 0.12 + 1.1 * leaflet * smoothstep(0.02, 0.09, side), floor(p.x * 4.5 + 1.3 * floor(s * 2.4)) * 0.21);
  } else {
    put(out_, MT_FERN, U, 0.2, 0.4);
  }
  // two poles to weigh it down
  pole(p, TOP + U * 0.55 + N * 0.17 - vec3(1.3, 0.0, 0.0), TOP + U * 0.62 + N * 0.17 + vec3(1.3, 0.0, 0.0), 0.027, MT_BARK, 6.0);
  pole(p, TOP + U * 1.55 + N * 0.17 - vec3(1.25, 0.0, 0.0), TOP + U * 1.48 + N * 0.17 + vec3(1.3, 0.0, 0.0), 0.029, MT_SPLIT, 7.0);
  litter(p, vec3(0.0, 0.0, -0.05), vec2(1.10, 0.75), 0.11, seed);
  // a log along the front of the bed
  pole(p, vec3(-1.08, 0.075, 0.66), vec3(1.08, 0.07, 0.70), 0.075, MT_BARK, seed + 8.0);
}

void debrisHut(vec3 p, float seed) {
  // a ridge pole from a forked stick at the door down to the ground behind, ribs on both sides, leaves heaped on
  float t = clamp((p.z + 1.22) / 2.15, 0.0, 1.0);
  float H = 0.10 + 0.90 * t, W = 0.34 + 0.50 * t;
  float ax = abs(p.x), inv = 1.0 / sqrt(H * H + W * W);
  float out_ = (ax * H + p.y * W - W * H) * inv;
  // rounded over the ridge and lumpy
  out_ = max(out_ - 0.14, p.y - H - 0.12);
  float lump = out_;
  if (out_ < 0.14) {
    lump += 0.11 * (n3(p * 4.2 + seed) - 0.5) + 0.11 * (abs(n3(p * 12.0) - 0.5) - 0.12) + 0.045 * (n3(p * 31.0) - 0.5);
  }
  float inner = (ax * H + p.y * W - W * H) * inv + 0.035;
  float heap = max(max(lump, -inner), max(p.z - 0.80 - 0.10 * (n3(p * 8.0) - 0.5), -p.z - 1.26 - 0.06 * n3(p * 6.0)));
  heap = max(heap, -p.y);
  put(heap * 0.5, MT_LEAF, vec3(1.0, 0.0, 0.0), 0.0, 0.7);
  pole(p, vec3(0.0, 0.03, -1.30), vec3(0.0, 1.05, 1.02), 0.050, MT_BARK, seed);
  vec3 m = vec3(ax, p.y, p.z);
  pole(m, vec3(0.50, 0.0, 0.94), vec3(-0.05, 1.10, 0.95), 0.040, MT_BARK, seed + 1.0 + step(0.0, p.x));
  lash(p, vec3(0.0, 0.98, 0.95), vec3(0.0, 0.43, 0.9), 0.075, 0.05);
  // branches thrown on top so the wind does not take the leaves
  pole(m, vec3(0.78, 0.16, 0.62), vec3(0.16, 0.99, -0.02), 0.022, MT_BARK, seed + 11.0);
  pole(m, vec3(0.34, 0.66, 0.66), vec3(0.50, 0.20, -0.66), 0.019, MT_BARK, seed + 12.0 + step(0.0, p.x));
  pole(m, vec3(0.52, 0.10, -0.32), vec3(0.04, 0.66, -0.52), 0.017, MT_SPLIT, seed + 13.0);
  // ribs, their ends showing round the door and through the leaves
  float i = clamp(floor((p.z + 0.05) / 0.26 + 0.5), -4.0, 3.0), z = 0.26 * i - 0.05;
  vec3 r = gearRand(seed, 560 + int(i) + (p.x > 0.0 ? 16 : 0));
  float t2 = clamp((z + 1.22) / 2.15, 0.0, 1.0), H2 = 0.10 + 0.90 * t2, W2 = 0.34 + 0.50 * t2;
  pole(m, vec3(W2 + 0.17, 0.0, z + 0.05 * (r.x - 0.5)), vec3(-0.06, H2 + 0.11 + 0.10 * r.y, z + 0.08 * (r.z - 0.5)), 0.018 + 0.006 * r.x,
       MT_BARK, r.x * 7.0);
  pole(m, vec3(W2 * 0.72, H2 * 0.46, z - 0.30), vec3(W2 * 0.55, H2 * 0.66 + 0.03 * r.x, z + 0.30), 0.016, MT_BARK, 9.0);
  pole(m, vec3(0.60, 0.04, 0.99), vec3(0.20, 0.035, 1.14), 0.035, MT_SPLIT, seed + 5.0);
  litter(p, vec3(0.0, 0.0, 0.10), vec2(0.56, 1.05), 0.09, seed + 3.0);
}

void tarp(vec3 p, float seed) {
  const float L = 1.0;
  float z = clamp(p.z, -L, L);
  float H = 1.24 - 0.11 * max(1.0 - z * z, 0.0);
  vec2 q = vec2(abs(p.x), p.y), dir = normalize(vec2(0.95, 0.06 - H)), nor = vec2(-dir.y, dir.x), v = q - vec2(0.0, H);
  float len = length(vec2(0.95, H - 0.06)), along = dot(v, dir), e = dot(v, nor), u = clamp(along / len, 0.0, 1.0);
  float wave = n3(vec3(p.x * 3.0, p.y * 3.0, p.z * 4.0) + seed) - 0.5;
  // it hangs between the poles and bellies between the stones that hold its edge
  float sag = sin(PI * u) * (0.085 + 0.05 * sin(p.z * 6.9 + seed)) + 0.05 * wave * sin(PI * u) +
              0.012 * sin(p.z * 14.0 + 3.0 * u) * u;
  float torn = 0.03 * (n3(vec3(p.z * 13.0, p.x * 3.0, seed)) - 0.5);
  float side = max(abs(e + sag) - 0.008, max(-along - 0.02, along - len - 0.03 - torn));
  float cloth = max(side, abs(p.z) - 1.16 - torn - 0.05 * u);
  float patch_ = max(abs(e + sag) - 0.013, max(abs(along - 0.62 - 0.1 * gearRand(seed, 9).x) - 0.14, abs(p.z - 0.35) - 0.17));
  put(min(cloth, patch_) * 0.75, MT_CANVAS, vec3(0.0, 1.0, 0.0), patch_ < cloth ? 1.0 : 0.0, sign(p.x));
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  pole(m, vec3(0.0, 0.0, 1.10), vec3(0.0, 1.30, 1.09), 0.034, MT_BARK, seed + step(0.0, p.z));
  pole(m, vec3(0.0, 1.22, 1.09), vec3(0.06, 1.37, 1.09), 0.017, MT_BARK, 2.0);
  // the rope sags from pole to pole
  float ry = 1.25 - 0.12 * max(1.0 - p.z * p.z / 1.21, 0.0);
  put(max(length(vec2(p.x, p.y - ry)) - 0.012, abs(p.z) - 1.10) * 0.9, MT_ROPE, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  pole(m, vec3(0.0, 1.22, 1.09), vec3(0.0, 0.10, 1.48), 0.008, MT_ROPE, 3.0);
  pole(m, vec3(0.0, 0.0, 1.50), vec3(0.0, 0.14, 1.44), 0.018, MT_SPLIT, 4.0);
  lash(m, vec3(0.0, 1.22, 1.095), vec3(0.0, 1.0, 0.0), 0.047, 0.035);
  // stones on the hem
  float i = clamp(floor(p.z / 0.46 + 0.5), -2.0, 2.0);
  vec3 r = gearRand(seed, 580 + int(i) + (p.x > 0.0 ? 8 : 0));
  vec3 c = vec3(0.97 + 0.04 * r.x, 0.055, 0.46 * i + 0.08 * (r.y - 0.5));
  vec3 s = vec3(abs(p.x), p.y, p.z) - c;
  s.xz = turned(s.xz, 6.0 * r.z);
  float stone = cobble(s, vec3(0.10 + 0.04 * r.y, 0.062 + 0.02 * r.x, 0.085), r);
  if (stone < 0.05) stone += 0.025 * (n3(p * 14.0) - 0.5);
  put(stone * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, r.x * 3.0);
  // inside: a ground sheet of bark and a bed roll
  float mat_ = boxTo(p - vec3(0.02, 0.012, -0.1), vec3(0.55, 0.012, 0.82), 0.008) + 0.008 * (n3(p * vec3(9.0, 2.0, 2.0)) - 0.5);
  put(mat_, MT_BARK, vec3(0.0, 0.0, 1.0), 0.0, 0.2);
  vec3 b = p - vec3(0.0, 0.11, -0.72);
  float roll = max(length(b.yz) - 0.088 - 0.006 * sin(b.x * 31.0), abs(b.x) - 0.34);
  put(roll * 0.85, MT_HIDE, vec3(1.0, 0.0, 0.0), length(b.yz), 0.4);
  lash(vec3(abs(b.x), b.y, b.z), vec3(0.19, 0.0, 0.0), vec3(1.0, 0.0, 0.0), 0.095, 0.014);
}

// ---- things that stand in a house

void workbench(vec3 p, float seed) {
  // the top: two halves of a split trunk, flat side up
  float side = step(0.0, p.z);
  vec3 r = gearRand(seed, 600 + int(side));
  vec3 t = vec3(p.x - 0.02 * (r.x - 0.5), p.y - 0.85, p.z - (side - 0.5) * 0.30);
  float top = max(length(vec2(t.z * 0.88, t.y * 1.05)) - 0.138, t.y + 0.006 * r.y);
  top = max(top, abs(t.x) - 0.90 - 0.012 * r.z);
  if (top < 0.03) top += 0.004 * (n3(p * vec3(6.0, 30.0, 30.0) + r) - 0.5);
  put(top * 0.85, abs(t.x) > 0.885 ? MT_END : t.y > -0.028 ? MT_SPLIT : MT_BARK, vec3(1.0, 0.0, 0.0), length(t.yz), 0.2 + side);
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  pole(m, vec3(0.73, 0.0, 0.31), vec3(0.66, 0.79, 0.19), 0.062, MT_BARK, seed + step(0.0, p.x) + 2.0 * side);
  pole(m, vec3(0.715, 0.24, 0.0), vec3(0.715, 0.24, 0.30), 0.033, MT_SPLIT, seed + 4.0);
  pole(p, vec3(-0.715, 0.25, 0.0), vec3(0.715, 0.25, 0.0), 0.040, MT_BARK, seed + 5.0);
  knob(vec3(abs(p.x), p.y, p.z), vec3(0.745, 0.25, 0.0), 0.022, MT_END);
  // wedged tenons through the top
  put(max(length(vec2(m.x - 0.655, m.z - 0.17)) - 0.030, abs(p.y - 0.846) - 0.008), MT_END, vec3(0.0, 1.0, 0.0),
      length(vec2(m.x - 0.655, m.z - 0.17)), 0.5);
  // a vise block: two jaws and the wedge that closes them
  beam(p, vec3(0.62, 0.905, 0.17), vec3(0.14, 0.055, 0.040), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 6.0);
  beam(p, vec3(0.62, 0.905, 0.30), vec3(0.14, 0.055, 0.035), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 7.0);
  pole(p, vec3(0.62, 0.915, 0.10), vec3(0.62, 0.915, 0.385), 0.018, MT_BARK, 8.0);
  pole(p, vec3(0.56, 0.915, 0.375), vec3(0.70, 0.955, 0.375), 0.012, MT_SPLIT, 9.0);
  // the mallet lying on it, a flint chisel, a whetstone and curled shavings
  pole(p, vec3(-0.66, 0.918, -0.16), vec3(-0.50, 0.918, -0.10), 0.068, MT_SPLIT, 10.0);
  pole(p, vec3(-0.55, 0.875, -0.12), vec3(-0.40, 0.868, 0.19), 0.019, MT_BARK, 11.0);
  lash(p, vec3(-0.515, 0.918, -0.106), vec3(0.936, 0.0, 0.351), 0.073, 0.014);
  pole(p, vec3(-0.22, 0.864, 0.14), vec3(-0.02, 0.864, 0.20), 0.017, MT_SPLIT, 12.0);
  lash(p, vec3(-0.02, 0.864, 0.20), vec3(0.958, 0.0, 0.287), 0.020, 0.022);
  vec3 f = p - vec3(0.055, 0.862, 0.222);
  f.xz = turned(f.xz, 0.29);
  float flint = max(boxTo(f, vec3(0.062, 0.011, 0.026), 0.008), abs(f.z) + f.x * 0.42 - 0.030);
  put(flint, MT_COAL, vec3(1.0, 0.0, 0.0), 0.0, 0.9);
  put(cobble(p - vec3(0.20, 0.872, -0.17), vec3(0.095, 0.024, 0.045), gearRand(seed, 604)), MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 2.2);
  float k = clamp(floor(p.x / 0.11 + 0.5), -1.0, 3.0);
  vec3 s = gearRand(seed, 610 + int(k));
  vec3 c = p - vec3(0.11 * k + 0.04 * (s.x - 0.5), 0.866, -0.02 + 0.26 * (s.y - 0.5));
  c.xz = turned(c.xz, 6.28 * s.z);
  float curl = max(abs(length(vec2(c.x, c.y - 0.006)) - 0.014) - 0.0022, abs(c.z + c.x * 0.6) - 0.013);
  if (s.z > 0.25) put(curl * 0.8, MT_END, vec3(0.0, 0.0, 1.0), 0.1, s.x);
}

// the arch of the furnace's mouth: distance across it, from y = 0.12 up
float mouth(vec3 p) {
  float y = p.y - 0.36;
  return max(y > 0.0 ? length(vec2(p.x, y)) - 0.165 : abs(p.x) - 0.165, 0.11 - p.y);
}

void furnace(vec3 p, float seed) {
  float rr = length(p.xz);
  // field stones round the foot, three courses
  float j = clamp(floor(p.y / 0.15), 0.0, 2.0);
  float a = diamond(p.xz) * 3.6 + 0.5 * j, i = floor(a);
  vec3 r = hash3(ivec2(int(mod(i - 0.5 * j, 14.4) * 2.0), int(j) + int(fract(seed * 0.1031) * 500.0)), 1431);
  vec2 dir = around((i + 0.5 - 0.5 * j) / 3.6);
  vec3 q = vec3(dot(p.xz, vec2(-dir.y, dir.x)), p.y - (j + 0.5) * 0.15, dot(p.xz, dir) - 0.46 + 0.025 * j);
  float stone = cobble(q, vec3(0.098 + 0.02 * r.x, 0.068 + 0.012 * r.y, 0.085), r);
  if (stone < 0.05) stone += 0.024 * (n3(p * 11.0 + seed) - 0.5) + 0.008 * (n3(p * 37.0) - 0.5);
  float edge = (0.5 - abs(fract(a) - 0.5)) * 0.13 + 0.012;
  stone = min(stone, length(max(vec3(edge, rr - 0.545, p.y - 0.45), 0.0)));
  float open_ = max(mouth(p), -p.z);
  put(max(stone, -open_ - 0.035) * 0.7, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, r.x * 3.0 + r.y);
  // the body of clay over stone: a squat dome drawn in to the throat
  float prof = mix(0.47, 0.215, smoothstep(0.34, 1.16, p.y));
  float body = max((rr - prof) * 0.85, max(p.y - 1.16, -p.y));
  if (body < 0.07) {
    // fist after fist of clay, the creases between them left open, cracked by the heat
    float lumps = n3(p * 8.5 + seed);
    body += 0.050 * (lumps - 0.5) + 0.030 * (0.12 - min(abs(n3(p * 6.0 + seed + 4.0) - 0.5), 0.12)) / 0.12 +
            0.016 * (n3(p * 19.0) - 0.5) + 0.006 * (n3(p * 47.0) - 0.5) + 0.012 * gearCrack(p * 2.2, seed) - 0.012;
  }
  // the hollow where it burns
  float hollow = max(length(vec3(p.x, (p.y - 0.34) * 1.1, p.z - 0.02)) - 0.29, 0.11 - p.y);
  float cut = min(hollow, open_);
  float inside = max(body, -cut);
  put(inside * 0.75, cut < 0.028 && body < -0.01 ? MT_COAL : MT_CLAY, vec3(0.0, 1.0, 0.0), 0.0, cut < 0.028 ? 2.0 : 1.0);
  // the chimney and its rim of clay, a ring of flat stones on top
  float pipe = max(length(vec2(rr - 0.155, 0.0)) - 0.055 - 0.010 * sin(p.y * 24.0 + seed), abs(p.y - 1.29) - 0.17);
  if (pipe < 0.05) pipe += 0.018 * (n3(p * 13.0) - 0.5);
  put(pipe * 0.85, MT_CLAY, vec3(0.0, 1.0, 0.0), 0.0, 3.0);
  float a2 = diamond(p.xz) * 2.0, i2 = floor(a2);
  vec3 r2 = gearRand(seed, 620 + int(i2));
  vec2 d2 = around((i2 + 0.5) / 2.0);
  vec3 q2 = vec3(dot(p.xz, vec2(-d2.y, d2.x)), p.y - 1.475 - 0.015 * r2.x, dot(p.xz, d2) - 0.165);
  float rim = cobble(q2, vec3(0.075, 0.035 + 0.012 * r2.y, 0.062), r2);
  if (rim < 0.04) rim += 0.012 * (n3(p * 19.0) - 0.5);
  put(rim * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, r2.x * 2.0 + 0.4);
  // the stones of the arch
  if (p.z > 0.28) {
    float y = p.y - 0.36;
    for (int k = 0; k < 7; k++) {
      float ang = 0.2244 + 0.4488 * float(k);
      vec3 rk = gearRand(seed, 630 + k);
      vec3 u = p - vec3(0.232 * cos(ang), 0.36 + 0.232 * sin(ang), 0.45 - 0.06 * sin(ang));
      u.xy = turned(u.xy, ang - 1.5708);
      float v = cobble(u, vec3(0.050, 0.058 + 0.008 * rk.x, 0.070), rk);
      if (v < 0.04) v += 0.016 * (n3(p * 17.0) - 0.5);
      put(v * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, rk.x * 3.0);
    }
    vec3 u = vec3(abs(p.x) - 0.228, mod(p.y - 0.12, 0.12) - 0.06, p.z - 0.45);
    float jamb = max(cobble(u, vec3(0.056, 0.052, 0.070), gearRand(seed, 640 + int((p.y - 0.12) / 0.12))), max(p.y - 0.36, 0.11 - p.y));
    put(jamb * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 1.9);
  }
  // the hearth stone that juts out before the mouth, ash and coals on it
  vec3 h = p - vec3(0.0, 0.055, 0.54);
  float hearth = boxTo(h, vec3(0.30, 0.055, 0.17), 0.035);
  if (hearth < 0.05) hearth += 0.022 * (n3(p * 12.0 + seed) - 0.5);
  put(hearth * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 1.1);
  float coal = p.y - 0.125 - 0.075 * max(1.0 - length((p.xz - vec2(0.0, 0.10)) * vec2(1.0, 0.8)) / 0.24, 0.0);
  if (coal < 0.06) coal += 0.045 * (0.5 - n3(p * 27.0 + seed)) + 0.015 * (0.5 - n3(p * 63.0));
  put(max(coal * 0.6, max(length(p.xz - vec2(0.0, 0.16)) - 0.25, abs(p.x) - 0.17)), MT_COAL, vec3(1.0, 0.0, 0.0), 0.0, 1.0);
  flame(p, vec3(-0.04, 0.17, 0.10), 0.065, 0.28, seed);
  flame(p, vec3(0.07, 0.16, 0.05), 0.048, 0.20, seed + 2.0);
  // split sticks of fuel waiting beside it
  pole(p, vec3(0.50, 0.045, 0.22), vec3(0.56, 0.045, -0.30), 0.042, MT_BARK, seed + 1.0);
  pole(p, vec3(0.57, 0.040, 0.24), vec3(0.55, 0.125, -0.22), 0.032, MT_SPLIT, seed + 2.0);
}

void anvil(vec3 p, float seed) {
  float rr = length(p.xz);
  // the stump, flared into its roots
  float flare = 0.12 * max(0.16 - p.y, 0.0) / 0.16 * (0.5 + n3(vec3(p.x * 9.0, 0.0, p.z * 9.0) + seed)) * 2.0;
  float d = max(rr - 0.255 - flare - 0.018 * (n3(vec3(p.x * 8.0, p.y * 2.0, p.z * 8.0) + seed) - 0.5) * 2.0, abs(p.y - 0.22) - 0.23);
  if (d < 0.03) d += 0.012 * (n3(p * vec3(34.0, 5.0, 34.0)) - 0.5);
  put(d * 0.8, p.y > 0.435 ? MT_END : MT_BARK, vec3(0.0, 1.0, 0.0), rr, 0.3);
  // the iron: foot, waist, face, the horn to +x and a square heel
  float foot_ = boxTo(p - vec3(-0.01, 0.482, 0.0), vec3(0.165, 0.032, 0.115), 0.012);
  float waist = boxTo(p - vec3(-0.01, 0.565, 0.0), vec3(0.092 + 2.6 * (p.y - 0.565) * (p.y - 0.565) * 8.0, 0.075,
                                                        0.052 + 4.0 * (p.y - 0.565) * (p.y - 0.565) * 3.0), 0.016);
  float body = boxTo(p - vec3(-0.035, 0.690, 0.0), vec3(0.235, 0.060, 0.082), 0.010);
  float k = clamp((p.x - 0.19) / 0.27, 0.0, 1.0);
  float horn = max(length(vec2(p.y - 0.688 - 0.040 * k * k, p.z)) - mix(0.060, 0.006, k * (0.6 + 0.4 * k)), max(0.19 - p.x, p.x - 0.465));
  float iron = min(min(foot_, waist), min(body, horn * 0.85));
  iron = max(iron, -boxTo(p - vec3(-0.215, 0.75, 0.0), vec3(0.018, 0.05, 0.018), 0.002));
  put(iron * 0.9, MT_ANVIL, vec3(1.0, 0.0, 0.0), 0.0, p.y > 0.742 ? 1.0 : 0.0);
  // four forged staples hold it down, and an iron band round the stump
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  put(rodTo(m, vec3(0.135, 0.525, 0.10), vec3(0.175, 0.445, 0.14), 0.011), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(max(abs(rr - 0.262) - 0.007, abs(p.y - 0.35) - 0.026), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

void chest(vec3 p, float seed, float pose) {
  // the body: thick boards, iron at the corners
  vec3 q = p - vec3(0.0, 0.235, 0.0);
  float body = boxTo(q, vec3(0.42, 0.175, 0.24), 0.008);
  body = max(body, -boxTo(q - vec3(0.0, 0.05, 0.0), vec3(0.385, 0.175, 0.205), 0.004));
  if (body < 0.02) body += 0.007 * gearJoint(q.y + 0.175, 0.117) + 0.003 * (n3(p * vec3(4.0, 30.0, 30.0)) - 0.5);
  put(body * 0.9, q.y > 0.165 ? MT_END : MT_PLANK, vec3(1.0, 0.0, 0.0), length(q.yz), 0.21 + floor((q.y + 0.175) / 0.117));
  vec3 a = vec3(abs(q.x), q.y, abs(q.z));
  beam(a, vec3(0.412, -0.035, 0.235), vec3(0.034, 0.200, 0.028), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 1.0);
  float band = max(boxTo(vec3(abs(q.x) - 0.27, q.y, q.z), vec3(0.026, 0.180, 0.248), 0.004), -boxTo(q, vec3(0.5, 0.2, 0.236), 0.004));
  put(band, MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  float ny = clamp(floor(q.y / 0.11 + 0.5), -1.0, 1.0) * 0.11;
  knob(vec3(abs(q.x), q.y - ny, abs(q.z)), vec3(0.27, 0.0, 0.249), 0.012, MT_IRON);
  // the lid swings on its back edge
  vec3 l = p - vec3(0.0, 0.41, -0.24);
  float open_ = 1.75 * clamp(pose, 0.0, 1.0);
  l.zy = turned(l.zy, -open_);
  l.z -= 0.24;
  float arch = (length(vec2(l.z, l.y * 1.75)) - 0.262) * 0.6;
  float lid = max(max(arch, -l.y), abs(l.x) - 0.432);
  if (lid < 0.02) lid += 0.007 * gearJoint(diamond(vec2(l.z, l.y * 1.75)) * 0.3, 0.12) + 0.003 * (n3(p * vec3(4.0, 30.0, 30.0)) - 0.5);
  put(lid, abs(l.x) > 0.418 ? MT_END : MT_PLANK, vec3(1.0, 0.0, 0.0), length(l.yz), 2.3 + floor(diamond(vec2(l.z, l.y * 1.75)) * 2.5));
  float strap = max(max(abs(arch - 0.004) - 0.006, -l.y), abs(abs(l.x) - 0.27) - 0.026);
  put(strap, MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  put(max(max(arch - 0.005, -l.y), max(l.y - 0.030, abs(l.x) - 0.436)), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  // hasp and lock ring
  put(boxTo(vec3(l.x, l.y - 0.012, l.z - 0.262), vec3(0.030, 0.042, 0.007), 0.004), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  vec3 h = q - vec3(0.0, 0.115, 0.252);
  put(length(vec2(length(h.xy) - 0.024, h.z)) - 0.006, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(boxTo(h - vec3(0.0, 0.03, -0.006), vec3(0.036, 0.040, 0.006), 0.004), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  pole(vec3(abs(p.x), p.y, p.z), vec3(0.34, 0.03, -0.27), vec3(0.34, 0.03, 0.27), 0.034, MT_BARK, seed + 3.0);
}

void bed(vec3 p, float seed) {
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(0.53, 0.24, -1.04), vec3(0.54, 0.22, 1.04), 0.062, MT_BARK, seed + step(0.0, p.x));
  pole(p, vec3(-0.60, 0.25, -0.98), vec3(0.60, 0.25, -0.98), 0.052, MT_BARK, seed + 2.0);
  pole(p, vec3(-0.60, 0.22, 0.98), vec3(0.60, 0.22, 0.98), 0.052, MT_BARK, seed + 3.0);
  pole(m, vec3(0.55, 0.0, -0.96), vec3(0.55, 0.74, -0.98), 0.060, MT_BARK, seed + 4.0);
  pole(m, vec3(0.55, 0.0, 0.96), vec3(0.55, 0.40, 0.97), 0.060, MT_BARK, seed + 5.0);
  pole(p, vec3(-0.62, 0.62, -0.98), vec3(0.62, 0.62, -0.98), 0.042, MT_SPLIT, seed + 6.0);
  lash(m, vec3(0.55, 0.62, -0.98), vec3(0.0, 1.0, 0.0), 0.078, 0.04);
  lash(m, vec3(0.545, 0.235, -0.97), vec3(0.0, 1.0, 0.0), 0.080, 0.05);
  lash(m, vec3(0.545, 0.22, 0.965), vec3(0.0, 1.0, 0.0), 0.080, 0.05);
  // a tick of moss and dry grass
  vec3 q = p - vec3(0.0, 0.295, 0.0);
  float matt = boxTo(q, vec3(0.49, 0.085, 0.93), 0.075);
  if (matt < 0.05) matt += 0.030 * (n3(p * 9.0 + seed) - 0.5) + 0.014 * (n3(p * 33.0) - 0.5);
  put(matt * 0.75, MT_MOSS, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  // a pelt thrown over the foot end, hanging over the sides
  float wrinkle = 0.022 * (n3(p * vec3(5.0, 5.0, 4.0) + seed) - 0.5) + 0.008 * (n3(p * 16.0) - 0.5);
  float hang = max(abs(p.x) - 0.47, 0.0);
  float cover = abs(q.y - 0.100 + 2.6 * hang * hang + 0.15 * hang - wrinkle) - 0.016;
  float ragged = 0.07 * (n3(vec3(p.x * 9.0, p.z * 9.0, seed)) - 0.5);
  cover = max(cover, max(abs(p.x) - 0.635 - ragged, max(-p.z - 0.18 + ragged + 0.10 * p.x, p.z - 0.92 - ragged)));
  put(cover * 0.55, MT_FUR, vec3(0.2, 0.0, 1.0), 0.0, 0.1);
  // a rolled hide for a pillow
  vec3 c = p - vec3(0.0, 0.425, -0.70);
  float roll = max(length(c.yz * vec2(1.35, 1.0)) - 0.115 - 0.010 * sin(c.x * 17.0 + seed), abs(c.x) - 0.37);
  put(roll * 0.7, MT_HIDE, vec3(1.0, 0.0, 0.0), length(c.yz), 1.0);
  lash(vec3(abs(c.x), c.y, c.z), vec3(0.22, 0.0, 0.0), vec3(1.0, 0.0, 0.0), 0.108, 0.010);
}

float hideShape(vec2 q) {
  // a skin pegged out: the body, a neck and four legs
  float d = length(max(abs(q) - vec2(0.24, 0.32), 0.0)) - 0.14;
  vec2 a = abs(q);
  vec2 leg = a - vec2(0.36, 0.40);
  leg = turned(leg, 0.75);
  d = min(d, length(max(abs(leg) - vec2(0.11, 0.028), 0.0)) - 0.045);
  d = min(d, length(q - vec2(0.0, 0.47)) - 0.10);
  // the belly draws in between the pegs
  d += 0.055 * max(1.0 - (a.y * a.y) / 0.06, 0.0) * step(0.25, a.x);
  return d + 0.020 * (n3(vec3(q * 14.0, 3.0)) - 0.5);
}

void rack(vec3 p, float seed) {
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(0.70, 0.0, 0.0), vec3(0.68, 1.68, 0.0), 0.046, MT_BARK, seed + step(0.0, p.x));
  pole(p, vec3(-0.82, 1.55, 0.02), vec3(0.82, 1.56, 0.02), 0.035, MT_BARK, seed + 2.0);
  pole(p, vec3(-0.80, 0.30, 0.02), vec3(0.80, 0.29, 0.02), 0.035, MT_BARK, seed + 3.0);
  pole(m, vec3(0.69, 1.30, -0.02), vec3(0.74, 0.0, -0.42), 0.032, MT_BARK, seed + 4.0);
  lash(m, vec3(0.685, 1.555, 0.01), vec3(0.0, 1.0, 0.0), 0.062, 0.035);
  lash(m, vec3(0.695, 0.295, 0.01), vec3(0.0, 1.0, 0.0), 0.064, 0.035);
  vec2 q = vec2(p.x, p.y - 0.93);
  float shape = hideShape(q);
  float bulge = 0.040 * max(1.0 - q.x * q.x / 0.2 - q.y * q.y / 0.25, 0.0) + 0.010 * (n3(p * 7.0 + seed) - 0.5);
  float d = max(shape, abs(p.z - 0.01 + bulge) - 0.007);
  put(d * 0.8, MT_HIDE, vec3(0.0, 1.0, 0.0), shape, 0.0);
  // laced to the frame at the legs, the neck and the flanks
  vec3 s = vec3(abs(q.x), q.y, p.z - 0.012);
  float l = min(rodTo(s, vec3(0.43, 0.46, 0.0), vec3(0.68, 0.62, 0.0), 0.006), rodTo(s, vec3(0.43, -0.46, 0.0), vec3(0.69, -0.63, 0.0), 0.006));
  l = min(l, min(rodTo(s, vec3(0.35, 0.02, -0.01), vec3(0.68, 0.0, 0.0), 0.006), rodTo(s, vec3(0.30, 0.36, 0.0), vec3(0.37, 0.63, 0.0), 0.006)));
  l = min(l, min(rodTo(s, vec3(0.30, -0.36, 0.0), vec3(0.37, -0.63, 0.0), 0.006), rodTo(s, vec3(0.0, 0.55, 0.0), vec3(0.0, 0.62, 0.0), 0.006)));
  put(l, MT_ROPE, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

void wallTorch(vec3 p, float seed) {
  put(boxTo(p - vec3(0.0, 1.52, 0.008), vec3(0.036, 0.20, 0.009), 0.005), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  knob(vec3(p.x, abs(p.y - 1.52) - 0.15, p.z), vec3(0.0, 0.0, 0.022), 0.014, MT_IRON);
  // an arm with a ring, and a cup under the foot of the stick
  put(rodTo(p, vec3(0.0, 1.60, 0.01), vec3(0.0, 1.60, 0.10), 0.010), MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  put(rodTo(p, vec3(0.0, 1.40, 0.01), vec3(0.0, 1.38, 0.06), 0.010), MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  vec3 h = p - vec3(0.0, 1.60, 0.135);
  put(length(vec2(length(h.xz) - 0.040, h.y)) - 0.009, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  pole(p, vec3(0.0, 1.34, 0.05), vec3(0.0, 1.85, 0.20), 0.028, MT_BARK, seed);
  // the head: pitch-soaked cloth wound round
  vec3 v = p - vec3(0.0, 1.885, 0.210);
  float head = length(v * vec3(1.0, 0.68, 1.0)) - 0.055;
  if (head < 0.03) head += 0.008 * abs(fract(v.y * 45.0 + v.x * 20.0) - 0.5) - 0.003 + 0.006 * (n3(p * 60.0) - 0.5);
  put(head * 0.7, MT_COAL, vec3(0.0, 1.0, 0.0), 0.0, 3.0);
  lash(p, vec3(0.0, 1.81, 0.188), vec3(0.0, 0.959, 0.282), 0.038, 0.022);
  flame(p, vec3(0.0, 1.89, 0.212), 0.068, 0.30, seed);
}

void table_(vec3 p, float seed) {
  // three thick boards, pegged to two cleats on splayed legs
  float i = clamp(floor((p.z + 0.40) / 0.2667), 0.0, 2.0);
  vec3 r = gearRand(seed, 660 + int(i));
  vec3 q = vec3(p.x - 0.02 * (r.x - 0.5), p.y - 0.745 + 0.003 * r.y, p.z + 0.40 - (i + 0.5) * 0.2667);
  float d = boxTo(q, vec3(0.70 - 0.012 * r.z, 0.028, 0.128), 0.010);
  if (d < 0.02) d += 0.0035 * (n3(p * vec3(4.0, 30.0, 30.0) + r) - 0.5);
  put(d * 0.9, abs(q.x) > 0.684 ? MT_END : MT_SPLIT, vec3(1.0, 0.0, 0.0), length(q.yz - vec2(-0.06, 0.02)), r.x);
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  beam(m, vec3(0.52, 0.690, 0.0), vec3(0.055, 0.030, 0.36), vec3(0.0, 0.0, 1.0), MT_SPLIT, seed + 1.0);
  pole(m, vec3(0.60, 0.0, 0.35), vec3(0.52, 0.70, 0.27), 0.046, MT_BARK, seed + step(0.0, p.x));
  pole(m, vec3(0.575, 0.22, 0.0), vec3(0.575, 0.22, 0.33), 0.027, MT_SPLIT, seed + 3.0);
  pole(p, vec3(-0.575, 0.23, 0.0), vec3(0.575, 0.23, 0.0), 0.032, MT_BARK, seed + 4.0);
  put(max(length(vec2(m.x - 0.52, m.z - 0.265)) - 0.022, abs(p.y - 0.769) - 0.006), MT_END, vec3(0.0, 1.0, 0.0),
      length(vec2(m.x - 0.52, m.z - 0.265)), 0.5);
  // a turned bowl and a wooden cup left on it
  vec3 b = p - vec3(-0.30, 0.815, 0.08);
  float bowl = max(abs(length(b * vec3(1.0, 1.7, 1.0)) - 0.105) * 0.6 - 0.006, b.y);
  put(bowl, MT_SPLIT, vec3(1.0, 0.0, 0.0), length(b.xz), 5.0);
  vec3 c = p - vec3(0.27, 0.815, -0.12);
  float cup = max(abs(length(c.xz) - 0.038) - 0.007, abs(c.y) - 0.045);
  cup = min(cup, max(length(c.xz) - 0.042, abs(c.y + 0.040) - 0.006));
  put(cup, abs(c.y - 0.045) < 0.004 ? MT_END : MT_SPLIT, vec3(0.0, 1.0, 0.0), length(c.xz), 6.0);
}

void stool(vec3 p, float seed) {
  float rr = length(p.xz);
  float d = max(rr - 0.195 - 0.012 * (n3(vec3(p.x * 9.0, 0.0, p.z * 9.0) + seed) - 0.5) * 2.0, abs(p.y - 0.44) - 0.045);
  if (d < 0.02) d += 0.005 * (n3(p * 27.0) - 0.5);
  put((d - 0.004) * 0.9, p.y > 0.478 || p.y < 0.402 ? MT_END : MT_BARK, vec3(0.0, 1.0, 0.0), rr, 0.6);
  for (int i = 0; i < 3; i++) {
    float a = 2.0944 * float(i) + 0.5;
    vec2 v = vec2(cos(a), sin(a));
    pole(p, vec3(0.20 * v.x, 0.0, 0.20 * v.y), vec3(0.11 * v.x, 0.45, 0.11 * v.y), 0.028, MT_BARK, seed + float(i));
    put(max(length(p.xz - 0.108 * v) - 0.020, abs(p.y - 0.486) - 0.005), MT_END, vec3(0.0, 1.0, 0.0), length(p.xz - 0.108 * v), 0.9);
  }
}

float kindDist(int kind, vec3 p, float seed, float pose) {
  // from well outside, the box is near enough and costs nothing
  vec3 low, high;
  kindBounds(kind, pose, low, high);
  vec3 o = abs(p - 0.5 * (low + high)) - 0.5 * (high - low);
  float far = length(max(o, 0.0));
  gearNear = 1e3;
  gearPart = MT_SPLIT;
  if (far > 0.08) return far;
  if (kind == BK_LEANTO) leanTo(p, seed);
  else if (kind == BK_DEBRIS) debrisHut(p, seed);
  else if (kind == BK_TARP) tarp(p, seed);
  else if (kind == BK_FOUNDATION) foundation(p, seed);
  else if (kind == BK_PLANKFLOOR) plankFloor(p, seed);
  else if (kind == BK_WATTLE || kind == BK_WATTLEDOOR) wattle(p, seed, kind);
  else if (kind == BK_PLANKWALL || kind == BK_PLANKWINDOW || kind == BK_PLANKDOOR) plankWall(p, seed, kind);
  else if (kind == BK_STONEWALL || kind == BK_STONEWINDOW || kind == BK_STONEDOOR) stoneWall(p, seed, kind);
  else if (kind == BK_HALFWALL || kind == BK_LOGWINDOW) logPiece(p, seed, kind);
  else if (kind == BK_STAIRS) stairs(p, seed);
  else if (kind == BK_THATCH) thatch(p, seed);
  else if (kind == BK_SHINGLES) shingles(p, seed);
  else if (kind == BK_GABLE) gable(p, seed);
  else if (kind == BK_POST) post(p, seed);
  else if (kind == BK_FENCE) fence(p, seed);
  else if (kind == BK_WORKBENCH) workbench(p, seed);
  else if (kind == BK_FURNACE) furnace(p, seed);
  else if (kind == BK_ANVIL) anvil(p, seed);
  else if (kind == BK_CHEST) chest(p, seed, pose);
  else if (kind == BK_BED) bed(p, seed);
  else if (kind == BK_RACK) rack(p, seed);
  else if (kind == BK_WALLTORCH) wallTorch(p, seed);
  else if (kind == BK_TABLE) table_(p, seed);
  else stool(p, seed);
  return gearNear;
}

#endif
