// What makes a house a home (enum Home in survival.h): seats, shelves, stores, lamps, the hearth, cloth, clay ware and carvings.
// Hand work like the house itself (work.glsl). Things for the floor stand on y = 0 with their front to +z. Things for a wall
// have the middle of their back at the origin, the wall behind it. What hangs from the ceiling hangs from the origin down.
#include "work.glsl"

// the box round each kind
void kindBounds(int kind, float pose, out vec3 low, out vec3 high) {
  low = vec3(-0.30, 0.0, -0.30);
  high = vec3(0.30, 0.60, 0.30);
  if (kind == HK_CHAIR) low = vec3(-0.29, 0.0, -0.36), high = vec3(0.29, 1.08, 0.29);
  else if (kind == HK_BENCH) low = vec3(-0.76, 0.0, -0.24), high = vec3(0.76, 0.50, 0.24);
  else if (kind == HK_SHELF) low = vec3(-0.62, -0.30, -0.01), high = vec3(0.62, 0.06, 0.33);
  else if (kind == HK_TOOLRACK) low = vec3(-0.72, -0.34, -0.01), high = vec3(0.72, 0.34, 0.17);
  else if (kind == HK_CRATE) low = vec3(-0.38, 0.0, -0.30), high = vec3(0.38, 0.58, 0.30);
  else if (kind == HK_BARREL) low = vec3(-0.36, 0.0, -0.36), high = vec3(0.36, 0.90, 0.36);
  else if (kind == HK_SACK) low = vec3(-0.32, 0.0, -0.30), high = vec3(0.32, 0.72, 0.30);
  else if (kind == HK_BASKET) low = vec3(-0.30, 0.0, -0.30), high = vec3(0.30, 0.56, 0.30);
  else if (kind == HK_PLANKBED) low = vec3(-0.66, 0.0, -1.12), high = vec3(0.66, 1.06, 1.10);
  else if (kind == HK_HEARTH) low = vec3(-0.86, 0.0, -0.36), high = vec3(0.86, 1.46, 0.62);
  else if (kind == HK_CHIMNEY) low = vec3(-0.44, -0.02, -0.36), high = vec3(0.44, 1.64, 0.36);
  else if (kind == HK_HANGLAMP) low = vec3(-0.15, -0.80, -0.15), high = vec3(0.15, 0.01, 0.15);
  else if (kind == HK_CANDLE) low = vec3(-0.11, 0.0, -0.11), high = vec3(0.13, 0.30, 0.11);
  else if (kind == HK_COOKPOT) low = vec3(-0.25, 0.0, -0.25), high = vec3(0.25, 0.62, 0.25);
  else if (kind == HK_DRYLINE) low = vec3(-1.02, -0.52, -0.01), high = vec3(1.02, 0.10, 0.34);
  else if (kind == HK_SHUTTERS) {
    float s = sin(1.75 * clamp(pose, 0.0, 1.0));
    low = vec3(-0.62 - 0.14 * clamp(pose, 0.0, 1.0), -0.52, -0.01);
    high = vec3(0.62 + 0.14 * clamp(pose, 0.0, 1.0), 0.52, 0.08 + 0.52 * s);
  } else if (kind == HK_GLASS) low = vec3(-0.54, -0.50, -0.03), high = vec3(0.54, 0.50, 0.05);
  else if (kind == HK_BEAM) low = vec3(-1.52, -0.52, -0.13), high = vec3(1.52, 0.01, 0.13);
  else if (kind == HK_MAT) low = vec3(-0.92, -0.01, -0.62), high = vec3(0.92, 0.05, 0.62);
  else if (kind == HK_HIDERUG) low = vec3(-0.90, -0.01, -1.05), high = vec3(0.90, 0.07, 1.05);
  else if (kind == HK_JUG) low = vec3(-0.13, 0.0, -0.13), high = vec3(0.21, 0.34, 0.13);
  else if (kind == HK_BOWL) low = vec3(-0.16, 0.0, -0.16), high = vec3(0.16, 0.13, 0.16);
  else if (kind == HK_CUPS) low = vec3(-0.17, 0.0, -0.13), high = vec3(0.19, 0.14, 0.13);
  else if (kind == HK_POT) low = vec3(-0.30, 0.0, -0.30), high = vec3(0.30, 0.62, 0.30);
  else if (kind == HK_CURTAIN) low = vec3(-1.52, 0.0, -0.14), high = vec3(1.52, 2.30, 0.14);
  else if (kind == HK_PANEL) low = vec3(-0.50, -0.37, -0.01), high = vec3(0.50, 0.37, 0.09);
  else if (kind == HK_FIGURE) low = vec3(-0.12, 0.0, -0.12), high = vec3(0.12, 0.35, 0.12);
  else if (kind == HK_FLOWERS) low = vec3(-0.20, 0.0, -0.20), high = vec3(0.20, 0.48, 0.20);
  else if (kind == HK_BUNDLE) low = vec3(-0.18, -0.46, -0.01), high = vec3(0.18, 0.08, 0.17);
  else if (kind == HK_DESK) low = vec3(-0.68, 0.0, -0.38), high = vec3(0.68, 1.12, 0.38);
  else if (kind == HK_MAPTABLE) low = vec3(-0.84, 0.0, -0.60), high = vec3(0.84, 0.92, 0.60);
  else if (kind == HK_SURVEYLAMP) low = vec3(-0.42, 0.0, -0.42), high = vec3(0.42, 1.62, 0.44);
  else if (kind == HK_CANVAS) low = vec3(-0.70, -0.52, -0.01), high = vec3(0.70, 0.52, 0.08);
}

#ifndef GEAR_BOXES
void kindBegin(int kind, float glow) { buildHeat = clamp(glow, 0.0, 1.0); }

// not on the ground: hung on a wall or from the ceiling, or put on a table
bool kindCentred(int kind) {
  return kind == HK_SHELF || kind == HK_TOOLRACK || kind == HK_HANGLAMP || kind == HK_DRYLINE || kind == HK_SHUTTERS ||
         kind == HK_GLASS || kind == HK_BEAM || kind == HK_PANEL || kind == HK_BUNDLE || kind == HK_CANVAS || kind == HK_CHIMNEY;
}

bool kindThin(int kind) { return false; }
bool kindFlame(int made) { return made == MT_FLAME; }

// ---- small helpers

// a board: centre, half size, the way its grain runs. Lighter than beam() and worn at the edges
void plank(vec3 p, vec3 c, vec3 h, vec3 axis, float id) {
  vec3 q = p - c;
  float d = boxTo(q, h, 0.006);
  if (d > gearNear) return;
  if (d < 0.02) d += 0.004 * (n3(p * 21.0 + id * 9.0) - 0.5);
  float end = abs(dot(q, axis)) - dot(h, abs(axis));
  put(d * 0.9, end > -0.006 ? MT_END : MT_PLANK, axis, length(q - axis * dot(q, axis)), id);
}

// something turned on the wheel: r the radius of its skin at this height, hollow from above. rim: its height
void ware(vec3 p, float r, float slope, float thick, float foot_, float rim, int made, float id) {
  float rr = length(p.xz);
  float skin = (rr - r) * slope;
  float d = max(abs(skin + 0.5 * thick) - 0.5 * thick, p.y - rim);
  d = min(d, max(skin, p.y - foot_ - 0.008));  // its bottom
  d = max(d, foot_ - p.y);
  if (d < 0.02) d += 0.0012 * sin(p.y * 330.0) + 0.003 * (n3(p * 26.0 + id) - 0.5);  // the rings of the fingers
  put(d * 0.85, made, vec3(0.0, 1.0, 0.0), clamp((p.y - foot_) / max(rim - foot_, 0.01), 0.0, 1.0), id);
}

// what a store holds, seen from above. fill: ten times what it is, and how full it is after the point
void filling(vec3 p, float fill, float low, float high_, float d2, float seed) {
  float much = fract(fill);
  int what = int(fill);
  if (much < 0.01) return;
  float y = mix(low, high_, much), d = p.y - y;
  int made = MT_BARK;
  float id = 0.3;
  if (d < 0.14) {
    if (what == 1) {  // wood, laid in layers
      float i = floor(p.x / 0.062);
      vec3 r = gearRand(seed, 700 + int(i));
      vec3 u = vec3(p.x - (i + 0.5) * 0.062, p.y - y - 0.02 * (r.x - 0.5), p.z);
      d = min(length(u.xy) - 0.028, d + 0.022);
      id = r.y;
      made = r.z < 0.35 ? MT_SPLIT : MT_BARK;
    } else {
      // lumps: each cell of the heap holds one
      float W = what == 2 ? 0.115 : what == 3 ? 0.075 : 0.09;
      vec2 i = floor(p.xz / W);
      vec3 r = hash3(ivec2(i) + 64, 1501 + int(seed));
      vec3 u = vec3(p.x - (i.x + 0.5) * W, p.y - y - 0.3 * W * (r.x - 0.5), p.z - (i.y + 0.5) * W);
      float lump = cobble(u, vec3(0.47, 0.40, 0.45) * W, r) + 0.12 * W * (n3(p * 30.0) - 0.5);
      d = min(lump, d + 0.3 * W);
      id = r.y * 3.0;
      made = what == 2 ? MT_STONE : what == 3 ? MT_COAL : what == 4 ? MT_CLAY : MT_THATCH;
      if (what >= 5) d = p.y - y + 0.05 * n3(vec3(p.x * 22.0, 1.0, p.z * 22.0) + seed) + 0.02 * n3(p * 60.0), id = 0.6;
    }
  }
  put(max(d * 0.7, d2), made, vec3(0.0, 0.0, 1.0), 0.6, id);
}

// ---- seats and beds

void chair(vec3 p, float seed) {
  vec3 m = vec3(abs(p.x), p.y, p.z);
  float s = step(0.0, p.x);
  // three boards for a seat, a little hollow from use
  float i = clamp(floor((p.x + 0.225) / 0.15), 0.0, 2.0);
  vec3 r = gearRand(seed, 701 + int(i));
  float dip = 0.012 * max(1.0 - dot(p.xz, p.xz) / 0.04, 0.0);
  plank(p + vec3(0.0, dip, 0.0), vec3(-0.15 + 0.15 * i, 0.45 + 0.003 * r.x, 0.01), vec3(0.071, 0.018, 0.225 + 0.006 * r.y),
        vec3(0.0, 0.0, 1.0), r.z);
  pole(m, vec3(0.205, 0.0, 0.215), vec3(0.185, 0.44, 0.185), 0.026, MT_BARK, seed + s);
  // the back posts run on up and lean
  pole(m, vec3(0.205, 0.0, -0.215), vec3(0.19, 0.47, -0.185), 0.027, MT_BARK, seed + 2.0 + s);
  pole(m, vec3(0.19, 0.44, -0.185), vec3(0.20, 1.04, -0.300), 0.026, MT_BARK, seed + 4.0 + s);
  float j = clamp(floor((p.y - 0.56) / 0.15), 0.0, 2.0), y = 0.64 + 0.15 * j, z = -0.185 - 0.192 * (y - 0.44);
  vec3 b = gearRand(seed, 710 + int(j));
  float bow = 0.35 * p.x * p.x;
  plank(p + vec3(0.0, 0.0, 0.012 - bow), vec3(0.0, y, z), vec3(0.20, 0.048 + 0.008 * b.x, 0.010), vec3(1.0, 0.0, 0.0), b.y);
  lash(m, vec3(0.195, y, z), vec3(0.0, 0.982, -0.188), 0.034, 0.018);
  beam(p, vec3(0.0, 0.415, 0.185), vec3(0.20, 0.022, 0.014), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 5.0);
  beam(p, vec3(0.0, 0.415, -0.175), vec3(0.20, 0.022, 0.014), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 6.0);
  pole(m, vec3(0.20, 0.17, -0.21), vec3(0.20, 0.19, 0.21), 0.017, MT_SPLIT, seed + 7.0 + s);
  pole(p, vec3(-0.20, 0.23, 0.203), vec3(0.20, 0.22, 0.203), 0.017, MT_SPLIT, seed + 9.0);
}

void bench(vec3 p, float seed) {
  // half a trunk, flat side up
  vec3 q = p - vec3(0.0, 0.455, 0.0);
  float d = max(length(vec2(q.z * 0.62, q.y)) - 0.112, q.y - 0.004 * sin(p.x * 5.0 + seed));
  d = max(d, abs(q.x) - 0.72 - 0.05 * q.z);
  if (d < 0.03) d += 0.005 * (n3(p * vec3(5.0, 30.0, 30.0) + seed) - 0.5);
  put(d * 0.8, abs(q.x + 0.0) > 0.70 ? MT_END : q.y > -0.018 ? MT_SPLIT : MT_BARK, vec3(1.0, 0.0, 0.0), length(q.yz * vec2(1.0, 0.62)), 0.3);
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  float s = step(0.0, p.x) + 2.0 * step(0.0, p.z);
  pole(m, vec3(0.60, 0.0, 0.19), vec3(0.52, 0.40, 0.075), 0.034, MT_BARK, seed + s);
  put(max(length(vec2(m.x - 0.515, m.z - 0.07)) - 0.022, abs(p.y - 0.458) - 0.005), MT_END, vec3(0.0, 1.0, 0.0),
      length(vec2(m.x - 0.515, m.z - 0.07)), 0.5);
}

// a blanket or curtain as a skin about the height field d0; id picks its weave
void cloth(float d0, float thick, float side, vec3 axis, float across, float id) {
  put(max(abs(d0) - thick, side) * 0.6, MT_CLOTH, axis, across, id);
}

void plankBed(vec3 p, float seed) {
  vec3 m = vec3(abs(p.x), p.y, p.z);
  float s = step(0.0, p.x);
  beam(m, vec3(0.575, 0.48, -1.03), vec3(0.045, 0.48, 0.045), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + s);
  beam(m, vec3(0.575, 0.31, 1.03), vec3(0.045, 0.31, 0.045), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 2.0 + s);
  put(length((m - vec3(0.575, 0.985, -1.03)) * vec3(1.0, 1.1, 1.0)) - 0.046, MT_SPLIT, vec3(0.0, 1.0, 0.0), 0.0, 0.7);
  plank(m, vec3(0.585, 0.30, 0.0), vec3(0.020, 0.085, 1.0), vec3(0.0, 0.0, 1.0), 0.2 + 0.3 * s);
  // the boards at head and foot
  float i = clamp(floor((p.x + 0.54) / 0.18), 0.0, 5.0);
  vec3 r = gearRand(seed, 720 + int(i));
  float arch = 0.10 * (1.0 - p.x * p.x / 0.3);
  plank(p, vec3(-0.45 + 0.18 * i, 0.52 + 0.5 * arch, -1.03), vec3(0.086, 0.32 + 0.5 * arch, 0.014), vec3(0.0, 1.0, 0.0), r.x);
  plank(p, vec3(-0.45 + 0.18 * i, 0.36, 1.03), vec3(0.086, 0.18, 0.014), vec3(0.0, 1.0, 0.0), r.y);
  beam(p, vec3(0.0, 0.70, -1.005), vec3(0.54, 0.028, 0.014), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 5.0);
  beam(p, vec3(0.0, 0.55, 1.03), vec3(0.54, 0.028, 0.026), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 6.0);
  // straw in linen
  vec3 q = p - vec3(0.0, 0.43, 0.0);
  float tick = boxTo(q, vec3(0.545, 0.085, 0.99), 0.06) + 0.020 * (n3(p * 6.0 + seed) - 0.5);
  put(tick * 0.8, MT_LINEN, vec3(0.0, 0.0, 1.0), 0.0, 0.2);
  // the blanket: over the foot end, folded back below the pillow, hanging over both sides
  float hang = max(abs(p.x) - 0.52, 0.0);
  float wrinkle = 0.026 * (n3(vec3(p.x * 4.0, seed, p.z * 5.0)) - 0.5) + 0.010 * (n3(p * vec3(13.0, 5.0, 11.0)) - 0.5) +
                  hang * 0.10 * sin(p.z * 13.0 + 2.0 * sin(p.z * 5.0));
  float top = 0.530 + wrinkle + 0.020 * smoothstep(-0.34, -0.26, -abs(p.z + 0.30));
  // round the edge of the bed: a corner of 0.07
  vec2 c = vec2(abs(p.x) - 0.575, p.y - top + 0.06);
  float skin = c.x > 0.0 || c.y > 0.0 ? length(max(c, 0.0)) - 0.06 : max(c.x, c.y) - 0.06;
  float hem = 0.19 + 0.02 * sin(p.z * 9.0 + seed) - p.y;
  cloth(skin + 0.3 * wrinkle * step(0.0, c.x), 0.013, max(hem, max(-p.z - 0.42, p.z - 0.985)), vec3(1.0, 0.0, 0.0), p.z, 0.0);
  // the pillow
  vec3 w = p - vec3(0.02, 0.575, -0.72);
  float fat = 0.075 * sqrt(max(1.0 - 4.4 * w.x * w.x, 0.0)) * sqrt(max(1.0 - 14.0 * w.z * w.z, 0.0)) + 0.006;
  float pillow = max((abs(w.y) - fat) * 0.6, max(abs(w.x) - 0.43, abs(w.z) - 0.24)) + 0.012 * (n3(p * 8.0) - 0.5);
  put(pillow * 0.8, MT_LINEN, vec3(1.0, 0.0, 0.0), 0.0, 0.6);
}

// ---- shelves and stores

void shelf(vec3 p, float seed) {
  float s = step(0.0, p.x);
  vec3 m = vec3(abs(p.x), p.y, p.z);
  // a slab with the bark left on its front edge
  vec3 q = p - vec3(0.0, -0.022, 0.145);
  float front = 0.15 + 0.012 * sin(p.x * 5.0 + seed) + 0.008 * sin(p.x * 13.0);
  float d = max(max(abs(q.y) - 0.022, abs(q.x) - 0.60), max(-q.z - 0.145, q.z - front + 0.5 * abs(q.y)));
  if (d < 0.02) d += 0.004 * (n3(p * vec3(5.0, 30.0, 30.0)) - 0.5);
  put(d * 0.8, abs(q.x) > 0.592 ? MT_END : q.z > front - 0.018 ? MT_BARK : MT_SPLIT, vec3(1.0, 0.0, 0.0), length(q.yz), 0.45);
  // grown forks carry it
  pole(m, vec3(0.42, -0.29, 0.022), vec3(0.42, 0.045, 0.022), 0.021, MT_BARK, seed + s);
  pole(m, vec3(0.42, -0.245, 0.02), vec3(0.42, -0.052, 0.225), 0.018, MT_BARK, seed + 2.0 + s);
  pole(m, vec3(0.42, -0.058, 0.0), vec3(0.42, -0.058, 0.265), 0.016, MT_BARK, seed + 4.0 + s);
  lash(m, vec3(0.42, -0.058, 0.215), vec3(0.0, 0.0, 1.0), 0.026, 0.022);
  knob(m, vec3(0.42, -0.255, 0.043), 0.011, MT_IRON);
}

void toolRack(vec3 p, float seed) {
  float s = step(0.0, p.y);
  vec3 m = vec3(p.x, abs(p.y), p.z);
  plank(m, vec3(0.0, 0.21, 0.018), vec3(0.68, 0.062, 0.016), vec3(1.0, 0.0, 0.0), 0.3 + 0.4 * s);
  vec3 k = vec3(abs(p.x), p.y, p.z);
  beam(k, vec3(0.60, 0.0, 0.010), vec3(0.030, 0.31, 0.010), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + step(0.0, p.x));
  knob(vec3(abs(p.x), abs(p.y), p.z), vec3(0.60, 0.21, 0.035), 0.012, MT_IRON);
  // two pegs for each of four tools, standing a little up
  float i = clamp(floor(p.x / 0.32), -2.0, 1.0), x = (i + 0.5) * 0.32;
  vec3 u = vec3(abs(p.x - x), p.y, p.z);
  pole(u, vec3(0.045, 0.200, 0.02), vec3(0.047, 0.235, 0.150), 0.0125, MT_SPLIT, i);
  pole(u, vec3(0.045, -0.215, 0.02), vec3(0.047, -0.195, 0.095), 0.0115, MT_SPLIT, i + 5.0);
}

void crate(vec3 p, float seed, float pose) {
  // four slats a side between corner posts, open on top
  vec3 a = vec3(abs(p.x), p.y, abs(p.z));
  float side = step(a.x - 0.33, a.z - 0.25), j = clamp(floor((p.y - 0.03) / 0.125), 0.0, 3.0);
  vec3 r = gearRand(seed, 730 + int(j) + 8 * int(side) + (side > 0.5 ? (p.z > 0.0 ? 16 : 0) : (p.x > 0.0 ? 16 : 0)));
  float y = 0.095 + 0.125 * j + 0.006 * (r.x - 0.5), t = 0.010 * (r.y - 0.5);
  vec3 q = p;
  q.xy = turned(q.xy - vec2(0.0, y), 0.02 * (r.z - 0.5)) + vec2(0.0, y);
  plank(vec3(q.x, q.y, a.z), vec3(t, y, 0.245), vec3(0.345, 0.055, 0.010), vec3(1.0, 0.0, 0.0), r.x);
  plank(a, vec3(0.325, y, 0.0), vec3(0.010, 0.055, 0.235), vec3(0.0, 0.0, 1.0), r.y);
  beam(a, vec3(0.300, 0.275, 0.220), vec3(0.018, 0.265, 0.018), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed);
  put(boxTo(p - vec3(0.0, 0.035, 0.0), vec3(0.32, 0.012, 0.24), 0.004), MT_PLANK, vec3(1.0, 0.0, 0.0), 0.0, 0.8);
  knob(vec3(a.x, p.y - y, a.z), vec3(0.302, 0.02, 0.256), 0.007, MT_IRON);
  // rope handles
  vec3 h = vec3(a.x - 0.345, p.y - 0.36, p.z);
  put((length(vec2(length(vec2(h.y, h.z) * vec2(1.0, 0.7)) - 0.055, h.x)) - 0.009) * 0.7 + step(0.0, h.y) * 0.02, MT_ROPE,
      vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  filling(p, pose, 0.05, 0.47, max(a.x - 0.312, a.z - 0.232), seed);
}

void barrel(vec3 p, float seed, float pose) {
  float rr = length(p.xz), v = (p.y - 0.43) / 0.43, R = 0.325 - 0.062 * v * v;
  // sixteen staves
  float a = diamond(p.xz) * 4.0, i = floor(a), f = abs(fract(a) - 0.5);
  vec3 r = gearRand(seed, 740 + int(i));
  float skin = (rr - R - 0.003 * r.x) * 0.95 + 0.005 * smoothstep(0.44, 0.5, f);
  float d = max(abs(skin + 0.013) - 0.013, abs(p.y - 0.44) - 0.42 - 0.010 * r.y);
  put(d * 0.8, p.y > 0.845 ? MT_END : MT_PLANK, vec3(0.0, 1.0, 0.0), rr, r.z);
  put(max(rr - R + 0.02, abs(p.y - 0.07) - 0.012), MT_PLANK, vec3(1.0, 0.0, 0.0), 0.0, 0.4);
  // hoops of split withy, one of iron
  float y = abs(p.y - 0.43);
  float hoop = max(abs(rr - R - 0.004) - 0.007, abs(y - 0.33) - 0.024);
  hoop = min(hoop, max(abs(rr - R - 0.004) - 0.006, abs(y - 0.16) - 0.020));
  put(hoop * 0.8, y > 0.25 ? MT_IRON : MT_BARK, normalize(vec3(-p.z, 0.0, p.x) + 1e-4), 0.0, 0.7);
  filling(p, pose, 0.10, 0.78, rr - R + 0.024, seed);
}

void sack(vec3 p, float seed) {
  // slumped on itself, tied at the neck
  float y = p.y;
  float R = 0.245 * sqrt(clamp(1.0 - square((y - 0.20) / 0.36), 0.0, 1.0)) + 0.035;
  R = mix(R, 0.052 + 0.50 * max(y - 0.565, 0.0), smoothstep(0.44, 0.54, y));
  float a = diamond(p.xz);
  float fold = 0.018 * sin(a * 9.42 + 3.0 * sin(y * 5.0 + seed)) * smoothstep(0.12, 0.50, y) + 0.05 * (n3(p * 4.5 + seed) - 0.5) * smoothstep(0.6, 0.3, y);
  vec2 lean = vec2(0.05, 0.02) * smoothstep(0.35, 0.7, y);
  float d = (length((p.xz - lean) * vec2(0.92, 1.05)) - R - fold) * 0.62;
  d = max(d, max(y - 0.655 - 0.02 * sin(a * 7.0), -y));
  put(d * 0.8, MT_SACK, vec3(0.0, 1.0, 0.0), 0.0, 0.3);
  lash(p, vec3(0.05, 0.545, 0.02), vec3(0.0, 1.0, 0.0), 0.066, 0.016);
  put(rodTo(p, vec3(0.10, 0.54, 0.04), vec3(0.15, 0.43, 0.09), 0.006), MT_ROPE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  // a patch
  vec3 q = p - vec3(0.02, 0.26, 0.26);
  q.xy = turned(q.xy, 0.2);
  put(max(d - 0.006, max(max(abs(q.x) - 0.06, abs(q.y) - 0.05), -p.z)) * 0.7, MT_SACK, vec3(1.0, 0.0, 0.0), 1.0, 0.9);
}

void basket(vec3 p, float seed, float pose) {
  float rr = length(p.xz), R = 0.185 + 0.16 * p.y - 0.10 * p.y * p.y;
  float a = diamond(p.xz) * 5.0, row = floor(p.y / 0.021);
  // withies over and under upright stakes
  float wave = 0.007 * sin(PI * (a + row)), ridge = 0.006 * sqrt(max(1.0 - square(2.0 * fract(p.y / 0.021) - 1.0), 0.0));
  float d = max(abs(rr - R - wave) - 0.006 - ridge, abs(p.y - 0.165) - 0.16);
  put(d * 0.62, MT_BARK, normalize(vec3(-p.z, 0.0, p.x) + 1e-4), 0.0, 0.2 + 0.13 * mod(row, 5.0));
  put(max(rr - R, abs(p.y - 0.012) - 0.010), MT_BARK, vec3(1.0, 0.0, 0.0), 0.0, 0.5);
  float rim = length(vec2(rr - R - 0.002, p.y - 0.325)) - 0.017 - 0.004 * sin(a * 6.2832 + p.y * 90.0);
  put(rim * 0.8, MT_SPLIT, normalize(vec3(-p.z, 0.0, p.x) + 1e-4), 0.0, 0.4);
  // the bow over it
  float h = length(vec2(p.x * 1.02, (p.y - 0.29) * 0.98)) - 0.228;
  put(max(length(vec2(h, p.z)) - 0.013 - 0.003 * sin(diamond(p.xy) * 60.0), 0.30 - p.y) * 0.8, MT_BARK, vec3(1.0, 0.0, 0.0), 0.0, 0.8);
  filling(p, pose, 0.03, 0.31, rr - R + 0.004, seed);
}

// ---- fire and light

void hearth(vec3 p, float seed) {
  // laid stones round a mouth with a flat arch; the breast narrows to the throat, where the chimney goes on
  float up = max(p.y - 1.02, 0.0), half_ = 0.76 - 1.05 * up;
  float y = p.y - 0.10, hole = max(abs(p.x) - 0.42, max(y - 0.56 + 0.35 * p.x * p.x, -y));
  hole = max(hole, -0.20 - p.z);
  float body = max(max(abs(p.x) - half_, p.y - 1.36), max(-0.33 - p.z, p.z - (p.y > 1.04 ? 0.17 : 0.32)));  // over the mantel it stands back
  if (max(body, -hole) < gearNear)
    courses(vec3(p.xy, p.z), p.y > 1.04 ? 0.18 : 0.33, 0.155, 0.30, seed, max(body - 0.012, -hole));
  // the ends show stones too
  if (abs(p.x) > 0.5 && p.y < 1.04)
    courses(vec3(p.z, p.y, abs(p.x) - 0.60), 0.17, 0.155, 0.27, seed + 3.0, max(abs(p.z) - 0.335, max(p.y - 1.03, -hole)));
  put(max(boxTo(p - vec3(0.0, 0.0, -0.02), vec3(0.70, 1.0, 0.27), 0.02), -hole + 0.02) * 0.8, MT_MORTAR, vec3(1.0, 0.0, 0.0), 0.0, 0.2);
  // the lintel stone, the mantel shelf of a hewn log
  vec3 l = p - vec3(0.0, 0.735, 0.27);
  float lintel = cobble(l, vec3(0.53, 0.085, 0.085), vec3(0.6, 0.3, 0.7)) + 0.018 * (n3(p * 11.0) - 0.5);
  put(lintel * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 1.3);
  beam(p, vec3(0.0, 1.025, 0.21), vec3(0.83, 0.038, 0.175), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 1.0);
  beam(vec3(abs(p.x), p.yz), vec3(0.60, 0.955, 0.33), vec3(0.035, 0.045, 0.045), vec3(0.0, 0.0, 1.0), MT_SPLIT, seed + 2.0);
  // the hearth stone
  float slab = boxTo(p - vec3(0.0, 0.045, 0.20), vec3(0.66, 0.050, 0.39), 0.022);
  if (slab < 0.05) slab += 0.016 * (n3(p * 10.0 + seed) - 0.5) + 0.008 * gearJoint(p.x + 0.1 * p.z, 0.44);
  put(slab * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 1.1);
  // soot behind, ash, coals and three logs
  put(max(boxTo(p - vec3(0.0, 0.38, -0.215), vec3(0.43, 0.30, 0.016), 0.002), -0.24 - p.z), MT_COAL, vec3(0.0, 1.0, 0.0), 0.0, 2.0);
  float bed_ = p.y - 0.10 - 0.055 * max(1.0 - length((p.xz - vec2(0.0, 0.03)) * vec2(1.0, 1.5)) / 0.36, 0.0);
  if (bed_ < 0.05) bed_ += 0.040 * (0.5 - n3(p * 27.0 + seed)) + 0.012 * (0.5 - n3(p * 63.0));
  put(max(bed_ * 0.6, length((p.xz - vec2(0.0, 0.03)) * vec2(1.0, 1.5)) - 0.36), MT_COAL, vec3(1.0, 0.0, 0.0), 0.0, 1.0);
  pole(p, vec3(-0.27, 0.165, -0.03), vec3(0.27, 0.175, 0.02), 0.042, MT_CHARRED, seed + 3.0);
  pole(p, vec3(-0.24, 0.170, 0.12), vec3(0.23, 0.160, 0.09), 0.037, MT_CHARRED, seed + 4.0);
  pole(p, vec3(-0.17, 0.235, -0.02), vec3(0.20, 0.250, 0.10), 0.036, MT_CHARRED, seed + 5.0);
  // the iron crane the pot hangs from
  put(rodTo(p, vec3(-0.40, 0.60, 0.05), vec3(0.06, 0.60, 0.05), 0.009), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  flame(p, vec3(-0.11, 0.20, 0.05), 0.085, 0.34, seed);
  flame(p, vec3(0.05, 0.22, 0.03), 0.095, 0.40, seed + 2.0);
  flame(p, vec3(0.17, 0.20, 0.07), 0.062, 0.24, seed + 4.0);
}

void chimney(vec3 p, float seed, float pose) {
  float top = pose > 0.5 ? 1.42 : 1.505;
  float box = max(max(abs(p.x) - 0.37, abs(p.z) - 0.29), max(p.y - top, -p.y));
  float flue = max(max(abs(p.x) - 0.20, abs(p.z) - 0.14), 0.5 - p.y);
  courses(p, 0.285, 0.150, 0.27, seed, max(box, -flue));
  if (abs(p.x) > 0.16) courses(vec3(p.z, p.y, abs(p.x) - 0.24), 0.125, 0.150, 0.25, seed + 5.0, max(box, -flue));
  put(max(box + 0.05, -flue) * 0.8, MT_MORTAR, vec3(1.0, 0.0, 0.0), 0.0, 0.2);
  if (pose > 0.5) {  // the last length has a rim of flat stones
    vec3 a = vec3(abs(p.x), p.y - 1.475, abs(p.z));
    float slab = max(boxTo(a, vec3(0.42, 0.052, 0.34), 0.018), -max(abs(p.x) - 0.19, abs(p.z) - 0.13));
    if (slab < 0.05) slab += 0.020 * (n3(p * 9.0 + seed) - 0.5) + 0.010 * gearJoint(p.x + 0.13, 0.31);
    put(slab * 0.75, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 0.9);
  }
}

// a candle: its foot at c
void candle(vec3 p, vec3 c, float r, float high_, float seed) {
  vec3 q = p - c;
  float rr = length(q.xz), a = diamond(q.xz);
  float d = max(rr - r - 0.004 * smoothstep(0.4, 1.0, sin(a * 4.7 + seed)) * smoothstep(0.0, high_, q.y), max(q.y - high_ + 0.10 * max(r - rr, 0.0) * 2.0, -q.y));
  put(d * 0.8, MT_WAX, vec3(0.0, 1.0, 0.0), clamp(q.y / high_, 0.0, 1.0), 0.0);
  put(rodTo(q, vec3(0.0, high_ - 0.005, 0.0), vec3(0.002, high_ + 0.014, 0.0), 0.0018), MT_CHARRED, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  if (buildHeat > 0.01) {
    float t = pc.g.time, v = clamp((q.y - high_ - 0.006) / 0.045, 0.0, 1.0);
    vec2 u = q.xz - 0.006 * v * vec2(sin(t * 5.0 + seed), sin(t * 4.3 + 2.0 * seed));
    float f = max(length(u) - 0.0095 * (1.0 - v) * (0.55 + 1.9 * v), max(high_ + 0.006 - q.y, q.y - high_ - 0.052));
    put(f * 0.6, MT_FLAME, vec3(0.0, 1.0, 0.0), 0.4 * v, 0.7);
  }
}

void hangLamp(vec3 p, float seed) {
  // the rope from its hook, then a cage of iron with horn panes
  put(max(length(p.xz - 0.002 * vec2(sin(p.y * 90.0), cos(p.y * 90.0))) - 0.0065, max(p.y, -0.40 - p.y)), MT_ROPE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(length(vec2(length(p.xy - vec2(0.0, -0.418)) - 0.022, p.z)) - 0.0045, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  vec3 q = p - vec3(0.0, -0.60, 0.0), a = abs(q);
  float cap = max(dot(vec2(max(a.x, a.z), q.y - 0.165), vec2(0.60, 0.80)), 0.105 - q.y);
  put(max(cap, -(cap + 0.006)) * 0.8, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(boxTo(q + vec3(0.0, 0.135, 0.0), vec3(0.098, 0.008, 0.098), 0.003), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(rodTo(vec3(a.x, q.y, a.z), vec3(0.083, -0.135, 0.083), vec3(0.083, 0.115, 0.083), 0.0065), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(boxTo(vec3(a.x, abs(q.y + 0.01) - 0.118, a.z), vec3(0.088, 0.006, 0.088), 0.002) + step(max(a.x, a.z), 0.070) * 0.02, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  float bar = max(max(min(a.x, a.z) - 0.0035, abs(max(a.x, a.z) - 0.084) - 0.0035), a.y - 0.12);
  put(bar, MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  candle(q, vec3(0.0, -0.125, 0.0), 0.024, 0.115, seed);
}

void candlePot(vec3 p, float seed) {
  float rr = length(p.xz);
  // a saucer with a thumb ring, wax run down into it
  float r = 0.070 + 0.5 * p.y;
  ware(p, r, 0.8, 0.008, 0.0, 0.036, MT_POTTERY, 0.2);
  vec3 h = p - vec3(0.098, 0.030, 0.0);
  put((length(vec2(length(h.xy) - 0.020, h.z)) - 0.0065) * 0.9, MT_POTTERY, vec3(0.0, 1.0, 0.0), 0.5, 0.2);
  put(max(rr - 0.042 - 0.012 * n3(vec3(p.x * 40.0, 1.0, p.z * 40.0) + seed), p.y - 0.017) * 0.7, MT_WAX, vec3(0.0, 1.0, 0.0), 0.2, 0.0);
  candle(p, vec3(0.0, 0.012, 0.0), 0.025, 0.135, seed);
}

void cookPot(vec3 p, float seed, float pose) {
  // the kettle: a round belly on three feet, its bail over it. y = 0: what it stands or hangs above
  vec3 q = p - vec3(0.0, 0.185, 0.0);
  float rr = length(q.xz), l = length(q * vec3(1.0, 1.12, 1.0));
  float d = max(abs(l - 0.178) - 0.008, q.y - 0.105);
  float lip = length(vec2(rr - 0.140, q.y - 0.112)) - 0.014;
  d = min(d * 0.85, lip);
  if (d < 0.02) d += 0.004 * (n3(p * 22.0 + seed) - 0.5);
  put(d, MT_KETTLE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(max(abs(l - 0.187) - 0.004, abs(q.y - 0.02) - 0.008), MT_KETTLE, vec3(1.0, 0.0, 0.0), 0.0, 0.5);
  for (int i = 0; i < 3; i++) {
    vec2 v = around(1.333 * float(i) + 0.3);
    put(rodTo(p, vec3(0.10 * v.x, 0.05, 0.10 * v.y), vec3(0.125 * v.x, 0.006, 0.125 * v.y), 0.012), MT_KETTLE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  }
  vec3 b = q - vec3(0.0, 0.10, 0.0);
  float bail = length(vec2(length(b.xy * vec2(1.0, 0.80)) - 0.158, b.z)) - 0.0065;
  put(max(bail, -b.y) * 0.85, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(length(vec2(length(vec2(abs(b.x) - 0.158, b.y + 0.004)) - 0.014, b.z)) - 0.005, MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  // the hook it hangs on
  put(rodTo(p, vec3(0.0, 0.485, 0.0), vec3(0.0, 0.60, 0.0), 0.007), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  float much = fract(pose);
  if (much > 0.01) {
    float level = mix(-0.02, 0.085, much), t = pc.g.time;
    float stew = q.y - level - (0.004 + 0.006 * buildHeat) * (n3(vec3(p.x * 34.0, t * 1.6 * buildHeat, p.z * 34.0)) - 0.5);
    // lumps swim in it
    vec2 i = floor(p.xz / 0.055);
    vec3 r = hash3(ivec2(i) + 32, 1511);
    vec3 u = vec3(p.x - (i.x + 0.5) * 0.055, q.y - level + 0.006, p.z - (i.y + 0.5) * 0.055);
    float lump = r.x > 0.45 ? cobble(u, vec3(0.018, 0.014, 0.016), r) : 1.0;
    put(max(min(stew, lump) * 0.7, l - 0.172), MT_STEW, vec3(1.0, 0.0, 0.0), lump < stew ? 1.0 : 0.0, r.y);
  }
}

// a bunch of dried stems, tied at the top c, its heads hanging down
void bunch(vec3 p, vec3 c, float size, float id) {
  vec3 q = (p - c) / size;
  float rr = length(q.xz), y = -q.y;
  if (max(rr - 0.20, max(y - 0.44, -y - 0.05)) * size > gearNear) return;
  float R = 0.022 + 0.115 * smoothstep(0.02, 0.40, y);
  float a = diamond(q.xz);
  float ruff = 0.045 * (n3(vec3(q.x * 26.0, q.y * 9.0, q.z * 26.0) + id * 7.0) - 0.5) + 0.012 * sin(a * 22.0 + id);
  float d = max((rr - R - ruff * smoothstep(0.0, 0.2, y)) * 0.55, max(y - 0.36 - 1.7 * ruff + 0.45 * rr, -y - 0.045));
  put(d * size * 0.8, MT_HERB, vec3(0.0, 1.0, 0.0), clamp(y / 0.4, 0.0, 1.0), id);
  lash(p, c - vec3(0.0, 0.035 * size, 0.0), vec3(0.0, 1.0, 0.0), 0.030 * size, 0.016 * size);
}

void dryLine(vec3 p, float seed, float pose) {
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(0.93, 0.0, 0.0), vec3(0.93, 0.035, 0.30), 0.020, MT_BARK, seed + step(0.0, p.x));
  plank(m, vec3(0.93, 0.0, 0.012), vec3(0.045, 0.085, 0.012), vec3(0.0, 1.0, 0.0), 0.4);
  float y = 0.030 - 0.055 * (1.0 - p.x * p.x / 0.86);
  put(max(length(vec2(p.y - y, p.z - 0.25)) - 0.0065, abs(p.x) - 0.93) * 0.9, MT_ROPE, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  lash(m, vec3(0.93, 0.030, 0.25), vec3(0.0, 0.116, 0.993), 0.027, 0.018);
  // six places. pose: ten times what hangs there (1 herbs, 2 raw meat, 3 dried meat) and how many
  int what = int(pose) / 10, many = int(pose) % 10;
  float i = clamp(floor((p.x + 0.84) / 0.28), 0.0, 5.0);
  if (int(i) >= many) return;
  float x = -0.70 + 0.28 * i, top = 0.030 - 0.055 * (1.0 - x * x / 0.86);
  vec3 r = gearRand(seed, 750 + int(i));
  if (what == 1) bunch(p, vec3(x, top - 0.01, 0.25), 0.95 + 0.15 * r.x, r.y);
  else if (what > 1) {
    float dry = what == 3 ? 1.0 : 0.0;
    vec3 q = p - vec3(x, top - 0.18, 0.25);
    float twist = 0.6 * (r.x - 0.5) + dry * q.y * 3.0;
    q.xz = turned(q.xz, twist);
    float w = mix(0.062, 0.036, dry) * (1.0 + 0.35 * sin(q.y * 17.0 + 6.0 * r.y));
    float strip = max(length(max(abs(q.xz) - vec2(w - 0.012, 0.004), 0.0)) - 0.012 + 0.010 * (n3(p * 19.0) - 0.5), abs(q.y) - 0.17 - 0.02 * r.z);
    put(strip * 0.7, MT_FLESH, vec3(0.0, 1.0, 0.0), dry, r.y);
  }
}

// ---- windows, beams, cloth

void shutters(vec3 p, float seed, float pose) {
  // two leaves on iron straps, hung beside the window; pose: how far they stand open
  float side = p.x < 0.0 ? -1.0 : 1.0;
  vec3 m = vec3(abs(p.x), p.y, p.z);
  beam(m, vec3(0.565, 0.0, 0.020), vec3(0.028, 0.50, 0.020), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + side);
  vec2 v = vec2(m.x - 0.530, m.z - 0.050);
  v = turned(v, -2.6 * clamp(pose, 0.0, 1.0));  // about the hinge
  vec3 q = vec3(v.x + 0.262, p.y, v.y);
  float i = clamp(floor((q.x + 0.255) / 0.17), 0.0, 2.0);
  vec3 r = gearRand(seed, 760 + int(i) + (side > 0.0 ? 8 : 0));
  plank(q, vec3(-0.17 + 0.17 * i, 0.004 * r.x, 0.0), vec3(0.082, 0.468, 0.012), vec3(0.0, 1.0, 0.0), r.y);
  plank(vec3(q.x, abs(q.y), q.z), vec3(0.0, 0.31, 0.021), vec3(0.235, 0.038, 0.010), vec3(1.0, 0.0, 0.0), 0.6);
  float brace = max(abs(dot(q.xy, vec2(0.80, side * 0.60))) - 0.030, max(abs(q.y) - 0.27, max(abs(q.z - 0.020) - 0.009, abs(q.x) - 0.235)));
  put(brace, MT_SPLIT, vec3(0.6, -0.8 * side, 0.0), 0.0, 0.3);
  put(boxTo(vec3(q.x - 0.10, abs(q.y) - 0.31, q.z - 0.034), vec3(0.155, 0.013, 0.0035), 0.002), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(rodTo(vec3(m.x, abs(p.y) - 0.31, p.z), vec3(0.532, -0.035, 0.054), vec3(0.532, 0.035, 0.054), 0.010), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  // a heart cut through each leaf to look out by
  vec2 h = vec2(abs(q.x), q.y - 0.155);
  float heart = h.y + h.x * 0.9 > 0.042 ? length(h - vec2(0.021, 0.028)) - 0.026 : dot(vec2(h.x, -h.y), vec2(0.72, 0.69)) - 0.029;
  if (abs(q.z) < 0.04) gearNear = max(gearNear, -max(heart, abs(q.z) - 0.05));
}

void glass(vec3 p, float seed) {
  vec3 a = vec3(abs(p.x), abs(p.y), p.z);
  // the sash, two bars across and one up, and panes of uneven green glass between
  beam(a, vec3(0.485, 0.0, 0.010), vec3(0.028, 0.47, 0.024), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed);
  beam(a, vec3(0.0, 0.455, 0.010), vec3(0.51, 0.028, 0.025), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 1.0);
  beam(p, vec3(0.0, 0.0, 0.010), vec3(0.013, 0.44, 0.016), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 2.0);
  beam(vec3(p.x, abs(p.y), p.z), vec3(0.0, 0.148, 0.010), vec3(0.47, 0.011, 0.014), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + 3.0);
  float pane = max(abs(p.z - 0.008 - 0.004 * n3(vec3(p.xy * 9.0, seed))) - 0.003, max(a.x - 0.47, a.y - 0.44));
  put(pane * 0.9, MT_GLASS, vec3(1.0, 0.0, 0.0), 0.0, floor(p.x * 2.1) + 3.0 * floor(p.y * 3.4 + 0.5));
}

void ceilingBeam(vec3 p, float seed) {
  // hewn with the axe: its faces are not quite flat
  vec3 q = p - vec3(0.0, -0.095, 0.0);
  float d = boxTo(q, vec3(1.5, 0.092, 0.080), 0.016);
  if (d < 0.05) {
    float cut = n3(vec3(floor(p.x * 7.0 + 2.0 * p.y), floor(p.z * 9.0), seed));
    d += 0.007 * (cut - 0.5) * smoothstep(0.0, 0.2, abs(fract(p.x * 7.0 + 2.0 * p.y) - 0.5)) + 0.010 * (n3(p * vec3(1.7, 6.0, 6.0) + seed) - 0.5);
  }
  put(d * 0.85, abs(q.x) > 1.49 ? MT_END : MT_SPLIT, vec3(1.0, 0.0, 0.0), length(q.yz), 0.35);
  // a knee under each end
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(1.45, -0.50, 0.0), vec3(1.08, -0.17, 0.0), 0.042, MT_BARK, seed + step(0.0, p.x));
  knob(vec3(m.x, m.y, abs(p.z)), vec3(1.10, -0.10, 0.080), 0.016, MT_END);
  // two iron hooks for lamps and lines
  vec3 h = vec3(abs(p.x) - 0.5, p.y + 0.205, p.z);
  put(max(length(vec2(length(h.xy) - 0.020, h.z)) - 0.005, -max(h.x - 0.05, max(-h.x, h.y - 0.0))), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

void mat_(vec3 p, float seed) {
  // plaited rush: strands over and under, a fringe at both ends
  vec2 q = p.xz;
  float w = 0.014, i = floor(q.x / w), j = floor(q.y / (3.0 * w) + 0.5 * mod(i, 2.0));
  float over = sin(PI * (q.y / (3.0 * w) + 0.5 * mod(i, 2.0)));
  float strand = sqrt(max(1.0 - square(2.0 * fract(q.x / w) - 1.0), 0.0));
  float edge = max(abs(q.x) - 0.82, abs(q.y) - 0.56 - 0.006 * sin(q.x * 11.0));
  float lift = 0.010 * smoothstep(0.55, 0.8, n3(vec3(q * 2.3, seed)));
  float d = max(p.y - 0.010 - lift - 0.0035 * strand * (0.5 + 0.5 * over), max(edge, -p.y - 0.005));
  put(d * 0.7, MT_RUSH, vec3(0.0, 0.0, 1.0), abs(q.x) / 0.82, 0.3 * mod(j, 3.0));
  float k = floor(p.z / 0.022);
  vec3 r = gearRand(seed, 770 + int(k) + (p.x > 0.0 ? 64 : 0));
  vec3 a = vec3(abs(p.x), p.y, p.z - (k + 0.5) * 0.022);
  put(max(rodTo(a, vec3(0.81, 0.012, 0.0), vec3(0.86 + 0.04 * r.x, 0.006, 0.010 * (r.y - 0.5)), 0.0045), abs(p.z) - 0.55), MT_RUSH, vec3(1.0, 0.0, 0.0), 0.5, r.z);
}

void hideRug(vec3 p, float seed) {
  vec2 q = p.xz / 1.62;
  q.y = -q.y;
  // a skin: body, neck, four legs, a little tail
  vec2 a = abs(q);
  float d = length(max(a - vec2(0.17, 0.27), 0.0)) - 0.12;
  vec2 leg = turned(a - vec2(0.33, 0.40), 0.80);
  d = min(d, length(max(abs(leg) - vec2(0.14, 0.020), 0.0)) - 0.045);
  d = min(d, length((q - vec2(0.0, 0.46)) * vec2(1.0, 0.8)) - 0.095);
  d = min(d, length(max(abs(q - vec2(0.0, -0.46)) - vec2(0.004, 0.07), 0.0)) - 0.020);
  d += 0.030 * (n3(vec3(q * 11.0, seed)) - 0.5) + 0.014 * (n3(vec3(q * 60.0, seed)) - 0.5);
  float hair = 0.012 * n3(vec3(p.x * 70.0, 1.0, p.z * 24.0) + seed) + 0.018 * smoothstep(0.45, 0.8, n3(vec3(p.xz * 2.1, seed)));
  float top = p.y - (0.016 + hair) * smoothstep(0.02, -0.05, d);
  put(max(d * 0.8, max(top, -p.y - 0.005)) * 0.6, MT_FUR, vec3(0.1, 0.0, 1.0), 0.0, 0.4);
}

void curtain(vec3 p, float seed, float pose) {
  // a pole on two posts, the cloth on wooden rings; pose: drawn aside
  vec3 m = vec3(abs(p.x), p.y, p.z);
  pole(m, vec3(1.43, 0.0, 0.0), vec3(1.43, 2.26, 0.0), 0.040, MT_BARK, seed + step(0.0, p.x));
  pole(p, vec3(-1.49, 2.18, 0.0), vec3(1.49, 2.19, 0.0), 0.026, MT_SPLIT, seed + 2.0);
  lash(m, vec3(1.43, 2.185, 0.0), vec3(0.707, 0.707, 0.0), 0.052, 0.022);
  float open_ = clamp(pose, 0.0, 1.0), w = mix(1.38, 0.34, open_), x = 1.40 - m.x;  // from the post inwards
  float waves = mix(10.0, 34.0, open_), deep = mix(0.020, 0.050, open_);
  float s = step(0.0, p.x) * 5.0;
  float tie = open_ * smoothstep(0.45, 0.0, abs(p.y - 1.05));  // gathered at the height of the hand
  float squeeze = 1.0 + 0.9 * tie;
  float z = deep * (1.0 - 0.4 * tie) * sin(x * squeeze * waves + 0.8 * sin(p.y * 1.7 + s) + s) + 0.010 * sin(x * squeeze * waves * 2.3 + p.y * 2.0);
  float side = max(max(-x * squeeze - 0.0, x * squeeze - w), max(p.y - 2.13, 0.045 + 0.012 * sin(x * 21.0) - p.y));
  float steep = 1.0 / sqrt(1.0 + square(deep * waves * squeeze));
  put(max((abs(p.z - z) - 0.006) * steep, side) * 0.75, MT_CLOTH, vec3(1.0, 0.0, 0.0), p.y, 1.0);
  float step_ = w / 6.0, i = clamp(floor(x / step_), 0.0, 5.0);
  vec3 r = vec3(x - (i + 0.5) * step_, p.y - 2.170, p.z);
  put(length(vec2(length(r.yz) - 0.040, r.x)) - 0.0065, MT_SPLIT, vec3(0.0, 1.0, 0.0), 0.0, 0.2 * i);
  if (open_ > 0.5) put(max(length(vec2((x - 0.09) * 0.72, p.z)) - 0.085, abs(p.y - 1.05) - 0.012), MT_ROPE, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

// ---- clay ware and what stands in it

void jug(vec3 p, float seed) {
  float v = p.y / 0.30;
  float r = 0.055 + 0.20 * v * exp(-2.4 * v * v) + 0.028 * smoothstep(0.80, 1.05, v);
  // the lip is drawn out to a spout at -x
  vec3 q = p;
  q.x += 0.030 * smoothstep(0.24, 0.31, p.y) * smoothstep(0.0, -0.06, p.x) * smoothstep(0.05, 0.0, abs(p.z));
  ware(q, r, 0.72, 0.009, 0.0, 0.305, MT_POTTERY, 0.4);
  vec3 h = p - vec3(0.095, 0.195, 0.0);
  float bow = length(vec2(length(h.xy * vec2(1.0, 0.72)) - 0.062, h.z * 0.75)) - 0.0105;
  put(max(bow, -h.x - 0.005) * 0.75, MT_POTTERY, vec3(0.0, 1.0, 0.0), 0.5, 0.4);
}

void bowl(vec3 p, float seed) {
  float r = 0.050 + 0.35 * sqrt(max(p.y + 0.002, 0.0)) * (1.0 - 1.1 * p.y);
  ware(p, r, 0.55, 0.010, 0.0, 0.092, MT_POTTERY, 0.7);
  // a wooden spoon left in it
  pole(p, vec3(0.02, 0.035, 0.0), vec3(0.145, 0.118, 0.045), 0.0065, MT_SPLIT, 2.0);
  put(length((p - vec3(0.005, 0.028, -0.005)) * vec3(1.0, 1.9, 1.3)) * 0.55 - 0.018, MT_SPLIT, vec3(1.0, 0.0, 0.0), 0.0, 0.3);
}

void cups(vec3 p, float seed) {
  for (int i = 0; i < 2; i++) {
    vec3 q = p - (i == 0 ? vec3(-0.085, 0.0, 0.035) : vec3(0.075, 0.0, -0.045));
    float id = i == 0 ? 0.1 : 0.85;
    ware(q, 0.034 + 0.10 * q.y + 0.014 * sin(q.y * 30.0), 0.9, 0.007, 0.0, i == 0 ? 0.098 : 0.112, MT_POTTERY, id);
    q.xz = turned(q.xz, i == 0 ? 2.6 : 0.5);
    vec3 h = q - vec3(0.050, 0.055, 0.0);
    put(max(length(vec2(length(h.xy) - 0.024, h.z)) - 0.0055, -h.x - 0.006) * 0.85, MT_POTTERY, vec3(0.0, 1.0, 0.0), 0.5, id);
  }
}

void potBig(vec3 p, float seed) {
  float v = clamp(p.y / 0.56, 0.0, 1.05);
  float r = 0.135 + 0.42 * v * (1.0 - v) * 1.15 + 0.030 * smoothstep(0.90, 1.0, v);
  ware(p, r, 0.68, 0.014, 0.0, 0.56, MT_POTTERY, 1.3);
  // two lugs, and a lid of wood
  vec3 h = vec3(abs(p.x) - 0.235, p.y - 0.40, p.z);
  put((length(vec2(length(h.xy) - 0.032, h.z)) - 0.012) * 0.8, MT_POTTERY, vec3(0.0, 1.0, 0.0), 0.7, 1.3);
  put(max(length(p.xz) - 0.182, abs(p.y - 0.572) - 0.010), MT_END, vec3(0.0, 1.0, 0.0), length(p.xz), 0.4);
  pole(p, vec3(-0.055, 0.592, 0.0), vec3(0.055, 0.594, 0.0), 0.014, MT_BARK, 1.0);
}

void flowers(vec3 p, float seed) {
  float v = p.y / 0.16;
  ware(p, 0.040 + 0.055 * v * (1.35 - v) + 0.010 * smoothstep(0.85, 1.0, v), 0.8, 0.007, 0.0, 0.155, MT_POTTERY, 0.55);
  if (p.y < 0.08) return;
  for (int i = 0; i < 9; i++) {
    vec3 r = gearRand(seed, 780 + i);
    vec2 v2 = around(0.444 * float(i) + 0.3 * r.x);
    float out_ = 0.045 + 0.105 * r.y, high_ = 0.30 + 0.13 * r.z;
    vec3 foot_ = vec3(-0.02 * v2.x, 0.05, -0.02 * v2.y), head = vec3(out_ * v2.x, high_, out_ * v2.y);
    vec3 mid = mix(foot_, head, 0.5) + vec3(-0.012 * v2.x, 0.03, -0.012 * v2.y);
    put(min(rodTo(p, foot_, mid, 0.0028), rodTo(p, mid, head, 0.0022)), MT_HERB, vec3(0.0, 1.0, 0.0), 0.0, r.x);
    vec3 q = p - head;
    float l = length(q);
    if (l > 0.06) {
      if (l - 0.045 < gearNear) put(l - 0.040, MT_PETAL, vec3(0.0, 1.0, 0.0), 0.0, r.y);
      continue;
    }
    if (i % 3 == 0) {  // an ear of grass
      put((length(q * vec3(1.0, 0.36, 1.0)) - 0.011 - 0.004 * sin(q.y * 260.0)) * 0.5, MT_RUSH, vec3(0.0, 1.0, 0.0), 0.5, r.y);
    } else {  // a dry head of petals, a dark middle
      float a = diamond(q.xz), petal = 0.026 * (0.62 + 0.38 * abs(sin(a * 6.2832)));
      float cup = q.y - 0.35 * length(q.xz) + 0.006;
      put(max(abs(cup) - 0.0025, length(q.xz) - petal) * 0.6, MT_PETAL, vec3(0.0, 1.0, 0.0), length(q.xz) / 0.026, r.y);
      put(length(q * vec3(1.0, 1.4, 1.0)) * 0.8 - 0.0075, MT_PETAL, vec3(0.0, 1.0, 0.0), 0.0, r.y);
    }
  }
}

// ---- carvings. pose: ten times the pattern, and after the point how far the knife has come (0.99: done)

float ring2(vec2 q, float r) { return abs(length(q) - r); }

float line2(vec2 p, vec2 a, vec2 b) {
  vec2 u = b - a, v = p - a;
  return length(v - u * clamp(dot(v, u) / dot(u, u), 0.0, 1.0));
}

// how far from the nearest cut of the pattern, on a board of 0.84 x 0.58
float pattern(vec2 q, int what) {
  float d = 1.0;
  if (what == 0) {  // the sun over the hills, its rays, a river
    vec2 s = q - vec2(0.0, 0.02);
    d = min(ring2(s, 0.085), ring2(s, 0.060));
    float a = diamond(s) * 4.0;
    vec2 e = around((floor(a) + 0.5) / 4.0);
    float l = dot(s, e), w = abs(dot(s, vec2(-e.y, e.x)));
    float ray = mod(floor(a), 2.0) > 0.5 ? 0.225 : 0.180;
    d = min(d, max(w, max(0.108 - l, l - ray)));
    float hill = q.y + 0.13 - 0.06 * sin(q.x * 9.0 + 0.8) - 0.03 * sin(q.x * 21.0);
    if (hill < 0.012) d = min(1.0, abs(hill));
    d = min(d, max(abs(q.y + 0.215 + 0.012 * sin(q.x * 32.0)) * 0.9, abs(q.x) - 0.36));
    d = min(d, max(abs(q.y + 0.245 + 0.012 * sin(q.x * 32.0 + 1.0)) * 0.9, abs(q.x) - 0.36));
  } else if (what == 1) {  // a fern, its leaflets, two curled fronds
    float bend = 0.05 * sin(q.x * 5.0);
    vec2 u = vec2(q.x, q.y - bend);
    d = max(abs(u.y), abs(q.x) - 0.34);
    float i = clamp(floor((q.x + 0.32) / 0.055), 0.0, 10.0), x = -0.32 + 0.055 * (i + 0.2), l = 0.165 * (1.0 - 0.07 * i) + 0.02;
    d = min(d, line2(vec2(q.x, abs(u.y)), vec2(x, 0.0), vec2(x + 0.055, l)));
    d = min(d, line2(vec2(q.x, abs(u.y)), vec2(x + 0.022, l * 0.45), vec2(x + 0.062, l * 0.62)));
  } else if (what == 2) {  // two bands that cross and cross again
    float y = 0.085 * sin(q.x * 14.0);
    float a = abs(q.y - y) * 0.68, b = abs(q.y + y) * 0.68;
    d = min(abs(a - 0.020), abs(b - 0.020));
    bool over = cos(q.x * 14.0) > 0.0;  // one runs over the other in turn
    if (over ? a < 0.017 : b < 0.017) d = over ? abs(a - 0.020) : abs(b - 0.020);
    d = min(d, max(abs(abs(q.y) - 0.185), abs(q.x) - 0.37));
    float x = mod(q.x + 0.0375, 0.075) - 0.0375;
    d = min(d, line2(vec2(abs(x), abs(q.y)), vec2(0.0, 0.200), vec2(0.0375, 0.245)));
  } else {  // mountain, pines and the moon
    float m = q.y - 0.10 + 1.05 * abs(q.x - 0.06);
    float n_ = q.y - 0.005 + 0.9 * abs(q.x + 0.20);
    d = abs(max(-1.0, min(m, n_))) * 0.70;
    d = min(d, max(abs(q.y - 0.045 + 0.030 * sin(q.x * 58.0)) * 0.6, m * 0.7));
    d = min(d, ring2(q - vec2(-0.24, 0.165), 0.048));
    d = min(d, max(ring2(q - vec2(-0.220, 0.172), 0.044), length(q - vec2(-0.24, 0.165)) - 0.048));
    float i = clamp(floor((q.x + 0.36) / 0.12), 0.0, 5.0), x = q.x + 0.30 - 0.12 * i, y = q.y + 0.245;
    float tree = max(max(abs(x) - 0.045 * (1.0 - y / 0.15) - 0.012 * abs(fract(y * 21.0) - 0.5), y - 0.15), -y);
    if (tree < 0.008) d = abs(tree);
  }
  return d;
}

void panel(vec3 p, float seed, float pose) {
  float done = min(fract(pose) * 1.02, 1.0);
  int what = int(pose) % 10;
  // three boards joined, in a frame with pegs at its corners
  float b = clamp(floor((p.y + 0.29) / 0.1933), 0.0, 2.0);
  vec3 q = p - vec3(0.0, 0.0, 0.028);
  float d = boxTo(q, vec3(0.43, 0.30, 0.022), 0.004);
  if (d < 0.03) {
    d += 0.004 * gearJoint(p.y + 0.29, 0.1933) + 0.002 * (n3(p * vec3(5.0, 34.0, 20.0)) - 0.5);
    // the knife goes over it from the left to the right: a cut is a groove with slanting sides
    float reach = p.x / 0.84 + 0.5 + 0.10 * (n3(vec3(p.xy * 9.0, seed)) - 0.5);
    float g = pattern(p.xy, what), cut = max(0.0175 - g, 0.0) * step(max(abs(p.x) - 0.405, abs(p.y) - 0.275), 0.0);
    float fresh = done >= 1.0 ? 1.0 : smoothstep(0.02, 0.0, reach - done);
    d += 0.80 * cut * fresh * step(0.0, q.z);
    buildCut = max(buildCut, smoothstep(0.001, 0.007, cut) * fresh);
  }
  put(d * 0.7, MT_CARVED, vec3(1.0, 0.0, 0.0), 0.0, 0.2 + 0.31 * b);
  vec3 a = vec3(abs(p.x), abs(p.y), p.z);
  beam(a, vec3(0.0, 0.318, 0.034), vec3(0.475, 0.030, 0.032), vec3(1.0, 0.0, 0.0), MT_SPLIT, seed + step(0.0, p.y));
  beam(a, vec3(0.448, 0.0, 0.032), vec3(0.030, 0.345, 0.030), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + 2.0 + step(0.0, p.x));
  knob(a, vec3(0.448, 0.318, 0.066), 0.012, MT_END);
}

// smooth union
float melt(float a, float b, float k) {
  float h = max(k - abs(a - b), 0.0) / k;
  return min(a, b) - h * h * k * 0.25;
}

float egg(vec3 p, vec3 c, vec3 r) { return (length((p - c) / r) - 1.0) * min(r.x, min(r.y, r.z)); }

void figure(vec3 p, float seed, float pose) {
  float done = min(fract(pose) * 1.02, 1.0);
  int what = int(pose) % 10;
  vec3 m = vec3(abs(p.x), p.y, p.z);
  float d;
  if (what == 0) {  // an owl
    d = egg(p, vec3(0.0, 0.135, 0.0), vec3(0.066, 0.105, 0.060));
    d = melt(d, egg(p, vec3(0.0, 0.232, 0.006), vec3(0.056, 0.048, 0.050)), 0.03);
    d = melt(d, egg(m, vec3(0.034, 0.278, 0.004), vec3(0.012, 0.024, 0.012)), 0.018);
    d = melt(d, egg(m, vec3(0.058, 0.130, -0.004), vec3(0.018, 0.078, 0.042)), 0.010);
    float eye_ = length(vec2(length(m.xy - vec2(0.024, 0.240)) - 0.017, p.z - 0.050)) - 0.004;
    d = min(d, eye_);
    d = min(d, egg(m, vec3(0.024, 0.240, 0.048), vec3(0.007, 0.007, 0.008)));
    d = min(d, egg(p, vec3(0.0, 0.222, 0.058), vec3(0.006, 0.013, 0.009)));
    if (p.z > 0.0 && m.x < 0.045) d += 0.0035 * smoothstep(0.3, 0.0, abs(fract(p.y * 52.0 + 2.2 * abs(fract(p.x * 42.0) - 0.5)) - 0.5)) * step(p.y, 0.195) * step(0.055, p.y);
    d = min(d, egg(m, vec3(0.024, 0.040, 0.050), vec3(0.016, 0.010, 0.020)));
  } else if (what == 1) {  // a bear on its hind legs
    d = egg(p, vec3(0.0, 0.130, -0.004), vec3(0.066, 0.092, 0.058));
    d = melt(d, egg(p, vec3(0.0, 0.238, 0.010), vec3(0.042, 0.040, 0.042)), 0.035);
    d = melt(d, egg(p, vec3(0.0, 0.228, 0.050), vec3(0.020, 0.017, 0.026)), 0.012);
    d = melt(d, egg(m, vec3(0.031, 0.276, 0.004), vec3(0.014, 0.014, 0.009)), 0.008);
    d = melt(d, rodTo(m, vec3(0.054, 0.180, 0.012), vec3(0.036, 0.122, 0.062), 0.0165), 0.018);
    d = melt(d, rodTo(m, vec3(0.038, 0.075, 0.010), vec3(0.042, 0.036, 0.034), 0.024), 0.020);
    d = min(d, egg(p, vec3(0.0, 0.232, 0.074), vec3(0.008, 0.006, 0.006)));
    d = max(d, -egg(m, vec3(0.017, 0.250, 0.050), vec3(0.005, 0.005, 0.006)));
  } else if (what == 2) {  // a trout leaping from a wave
    vec3 q = p - vec3(0.0, 0.185, 0.0);
    q.x -= 0.035 - 4.2 * q.y * q.y;
    // the head is up; a deep body, thinnest before the tail
    float v = clamp((q.y + 0.110) / 0.220, 0.0, 1.0), wide = 0.012 + 0.030 * sqrt(max(1.0 - square((v - 0.60) / 0.47), 0.0)) * smoothstep(-0.10, 0.45, v);
    d = max(length(vec2(q.x, q.z * 1.7)) - wide, abs(q.y) - 0.108) * 0.58;
    d = melt(d, egg(q, vec3(0.002, 0.092, 0.0), vec3(0.022, 0.030, 0.016)), 0.014);
    // the tail, a fin on the back, two below
    d = min(d, max(max(abs(q.z) - 0.005, abs(q.x) - 0.010 - 0.75 * max(-q.y - 0.092, 0.0)), max(-q.y - 0.140 + 0.35 * abs(q.x), q.y + 0.090)) * 0.7);
    d = min(d, max(max(abs(q.z) - 0.0045, -q.x - 0.066 + 0.7 * abs(q.y - 0.012)), max(q.x, abs(q.y - 0.012) - 0.034)) * 0.7);
    d = min(d, max(max(abs(q.z) - 0.0045, q.x - 0.055 + 0.9 * abs(q.y + 0.036)), max(-q.x, abs(q.y + 0.036) - 0.020)) * 0.7);
    vec3 e_ = vec3(q.x + 0.004, q.y - 0.096, abs(q.z) - 0.0145);
    d = max(d, -(abs(length(e_) - 0.0065) - 0.0013));
    if (d < 0.01) {  // the edge of the gill, fine scales
      d += 0.0022 * smoothstep(0.0028, 0.0, abs(length(vec2(q.x, q.y - 0.094)) - 0.034)) * step(q.y, 0.090);
      if (q.y < 0.056 && q.y > -0.085) d += 0.0007 * sin((q.y + q.x) * 560.0) * sin((q.y - q.x) * 560.0);
    }
    float a = diamond(p.xz);
    float wave = p.y - 0.052 - 0.016 * sin(a * 6.2832 + length(p.xz) * 40.0) - 0.022 * smoothstep(0.085, 0.03, length(p.xz));
    d = min(d, max(wave * 0.6, length(p.xz) - 0.082));
  } else {  // a post of three faces
    float rr = length(p.xz), k = floor((p.y - 0.032) / 0.088), y = p.y - 0.032 - 0.088 * (k + 0.5);
    d = max(rr - 0.056 + 0.006 * smoothstep(0.030, 0.044, abs(y)), abs(p.y - 0.160) - 0.150);
    vec3 f = vec3(m.x, y, p.z - 0.050);
    d = melt(d, egg(f, vec3(0.0, -0.002, 0.004), vec3(0.009, 0.020, 0.013)), 0.006);
    d = melt(d, egg(f, vec3(0.022, 0.021, -0.010), vec3(0.020, 0.007, 0.012)), 0.006);
    d = max(d, -egg(f, vec3(0.022, 0.008, 0.0), vec3(0.012, mod(k, 2.0) > 0.5 ? 0.008 : 0.004, 0.012)));
    d = max(d, -egg(f, vec3(0.0, -0.028, 0.0), vec3(mod(k, 2.0) > 0.5 ? 0.012 : 0.028, 0.006, 0.014)));
    if (k > 1.5) d = min(d, max(boxTo(m - vec3(0.060, 0.262, -0.008), vec3(0.045, 0.026, 0.006), 0.004), dot(vec2(m.x - 0.09, p.y - 0.262), vec2(0.7, 0.7)) - 0.012));
  }
  // what stands of the block: down to where the knife has come it is near the figure already, still in broad facets
  float base = max(length(p.xz) - 0.088, abs(p.y - 0.016) - 0.016);
  float fresh = 1.0;
  if (done < 1.0) {
    float reach = 1.0 - p.y / 0.32 + 0.12 * (n3(p * 21.0 + seed) - 0.5);
    float left = smoothstep(done - 0.10, done + 0.06, reach);
    vec3 facet = floor(p * 38.0 + 0.7 * n3(p * 9.0));
    float rough = left * (0.05 + 0.02 * n3(facet)) + (left > 0.0 ? 0.004 * n3(facet) : 0.0);
    float block = max(max(abs(p.x) - 0.080, abs(p.z) - 0.074), abs(p.y - 0.155) - 0.155);
    d = max(block, d - rough);
    fresh = 1.0 - left;
  }
  if (d < 0.015) d += 0.0016 * (n3(floor(p * 90.0 + 2.0 * n3(p * 20.0))) - 0.5);  // small flat cuts all over
  buildCut = 0.35 + 0.4 * fresh;
  put(min(d, base) * 0.7, MT_CARVED, vec3(0.0, 1.0, 0.0), 0.0, 0.6);
}

// ---- the desk, the maps, and what the Survey left

// a sheet of paper lying at c, turned by a. what: 0 written, 1 a map
void sheet(vec3 p, vec3 c, vec2 h, float a, float what) {
  vec3 q = p - c;
  q.xz = turned(q.xz, a);
  float curl = 0.010 * smoothstep(0.7, 1.0, max(abs(q.x) / h.x, abs(q.z) / h.y)) * n3(vec3(q.xz * 9.0, what));
  float d = max(abs(q.y - curl) - 0.0014, max(abs(q.x) - h.x, abs(q.z) - h.y) + 0.004 * (n3(vec3(q.xz * 40.0, a)) - 0.5));
  if (d < gearNear) buildPlace = q.xz / h;
  put(d * 0.8, MT_PAPER, vec3(1.0, 0.0, 0.0), 0.0, what);
}

void desk(vec3 p, float seed) {
  float i = clamp(floor((p.z + 0.33) / 0.22), 0.0, 2.0);
  vec3 r = gearRand(seed, 790 + int(i));
  plank(p, vec3(0.0, 0.755 + 0.002 * r.x, -0.22 + 0.22 * i), vec3(0.64 - 0.008 * r.y, 0.018, 0.107), vec3(1.0, 0.0, 0.0), r.z);
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  beam(m, vec3(0.575, 0.37, 0.265), vec3(0.030, 0.37, 0.030), vec3(0.0, 1.0, 0.0), MT_SPLIT, seed + step(0.0, p.x) + 2.0 * step(0.0, p.z));
  plank(m, vec3(0.0, 0.675, 0.262), vec3(0.56, 0.060, 0.012), vec3(1.0, 0.0, 0.0), 0.5);
  plank(m, vec3(0.580, 0.675, 0.0), vec3(0.012, 0.060, 0.25), vec3(0.0, 0.0, 1.0), 0.7);
  pole(m, vec3(0.575, 0.16, -0.26), vec3(0.575, 0.16, 0.26), 0.018, MT_BARK, seed + 4.0);
  pole(p, vec3(-0.575, 0.17, -0.20), vec3(0.575, 0.17, -0.20), 0.020, MT_BARK, seed + 5.0);
  // the drawer
  plank(p, vec3(0.0, 0.675, 0.282), vec3(0.20, 0.045, 0.010), vec3(1.0, 0.0, 0.0), 0.15);
  knob(p, vec3(0.0, 0.675, 0.302), 0.016, MT_END);
  // pigeonholes along the back: the journal, rolled papers
  vec3 q = p - vec3(0.0, 0.925, -0.245);
  float box = max(boxTo(q, vec3(0.56, 0.152, 0.085), 0.004), -max(boxTo(vec3(mod(q.x + 0.55, 0.275) - 0.1375, q.y, q.z - 0.02), vec3(0.127, 0.138, 0.085), 0.002), abs(q.x) - 0.548));
  put(box, MT_PLANK, vec3(1.0, 0.0, 0.0), 0.0, 0.35);
  for (int k = 0; k < 4; k++) {
    vec3 c = vec3(-0.46 + 0.052 * float(k), k == 3 ? 0.876 : 0.815, -0.24);
    if (k == 3) c.x = -0.434;
    vec3 u = p - c;
    put(max(length(u.xy) - 0.0235 + 0.003 * sin(diamond(u.xy) * 4.0), abs(u.z) - 0.082), MT_PAPER, vec3(0.0, 0.0, 1.0), 0.0, 2.0);
  }
  float b = clamp(floor((p.x - 0.03) / 0.036), 0.0, 5.0);
  vec3 g = gearRand(seed, 795 + int(b));
  float high_ = 0.085 + 0.030 * g.x;
  put(boxTo(p - vec3(0.048 + 0.036 * b, 0.787 + high_, -0.225), vec3(0.0150, high_, 0.055 + 0.012 * g.y), 0.004), MT_BOOK, vec3(0.0, 1.0, 0.0), 0.0, g.z);
  // an open page, ink and a feather
  sheet(p, vec3(-0.06, 0.776, 0.10), vec2(0.105, 0.140), 0.14, 0.0);
  sheet(p, vec3(0.17, 0.775, 0.07), vec2(0.100, 0.135), -0.32, 0.0);
  vec3 k = p - vec3(0.36, 0.773, -0.02);
  ware(k, 0.027 - 0.10 * max(k.y - 0.030, 0.0), 0.9, 0.006, 0.0, 0.052, MT_POTTERY, 0.9);
  vec3 f0 = vec3(0.355, 0.80, -0.02), f1 = vec3(0.435, 0.985, -0.075);
  put(rodTo(p, f0, f1, 0.0022), MT_PAPER, vec3(0.0, 1.0, 0.0), 0.0, 2.0);
  vec3 fu = normalize(f1 - f0), fv = p - f0;
  float ft = dot(fv, fu), wide = 0.017 * smoothstep(0.06, 0.10, ft) * smoothstep(0.22, 0.17, ft);
  vec3 fw = fv - fu * ft;
  put(max(max(abs(fw.z + 0.3 * fw.x) - 0.0015, length(fw) - wide), max(0.05 - ft, ft - 0.215)) * 0.8, MT_PAPER, fu, 0.0, 2.0);
  candle(p, vec3(-0.50, 0.773, 0.10), 0.020, 0.085, seed);
}

void mapTable(vec3 p, float seed) {
  float i = clamp(floor((p.z + 0.54) / 0.27), 0.0, 3.0);
  vec3 r = gearRand(seed, 800 + int(i));
  plank(p, vec3(0.0, 0.775 + 0.002 * r.x, -0.405 + 0.27 * i), vec3(0.80 - 0.010 * r.y, 0.022, 0.131), vec3(1.0, 0.0, 0.0), r.z);
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  // crossed legs at either end, a stretcher between them
  pole(vec3(abs(p.x), p.y, p.z * sign(p.x)), vec3(0.62, 0.0, -0.42), vec3(0.60, 0.755, 0.36), 0.038, MT_BARK, seed + step(0.0, p.x));
  pole(vec3(abs(p.x), p.y, p.z * sign(p.x)), vec3(0.55, 0.0, 0.42), vec3(0.54, 0.755, -0.36), 0.038, MT_BARK, seed + 2.0 + step(0.0, p.x));
  pole(p, vec3(-0.64, 0.385, 0.0), vec3(0.64, 0.385, 0.0), 0.030, MT_SPLIT, seed + 4.0);
  beam(m, vec3(0.57, 0.735, 0.0), vec3(0.045, 0.024, 0.48), vec3(0.0, 0.0, 1.0), MT_SPLIT, seed + 5.0);
  // the great map, held down by stones
  sheet(p, vec3(-0.02, 0.800, 0.0), vec2(0.60, 0.41), 0.03, 1.0);
  for (int k = 0; k < 3; k++) {
    vec3 g = gearRand(seed, 806 + k);
    vec3 c = k == 0 ? vec3(-0.57, 0.822, -0.35) : k == 1 ? vec3(0.53, 0.822, 0.35) : vec3(0.55, 0.820, -0.34);
    vec3 u = p - c;
    u.xz = turned(u.xz, 5.0 * g.x);
    put((cobble(u, vec3(0.045, 0.024, 0.035), g) + 0.008 * (n3(p * 30.0) - 0.5)) * 0.8, MT_STONE, vec3(1.0, 0.0, 0.0), 0.0, 3.0 * g.y);
  }
  // little flags on pins where the mouths of caves are
  for (int k = 0; k < 4; k++) {
    vec3 g = gearRand(seed, 812 + k);
    vec3 c = vec3(-0.42 + 0.26 * float(k), 0.80, 0.44 * (g.x - 0.5));
    put(rodTo(p, c, c + vec3(0.004, 0.062, 0.0), 0.0018), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
    vec3 u = p - c - vec3(0.018, 0.050, 0.0);
    put(max(max(abs(u.z) - 0.0014, abs(u.y) - 0.011 + 0.35 * (u.x + 0.016)), abs(u.x) - 0.016) * 0.9, MT_PETAL, vec3(1.0, 0.0, 0.0), 0.8, 0.02);
  }
  // a compass of brass
  vec3 b = p - vec3(0.30, 0.808, -0.20);
  put(max(length(b.xz) - 0.034, abs(b.y) - 0.008), MT_BRASS, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  put(max(length(b.xz) - 0.028, abs(b.y - 0.004) - 0.0046), MT_PAPER, vec3(1.0, 0.0, 0.0), 0.0, 2.0);
  vec2 v = turned(b.xz, 0.7);
  put(max(abs(v.x) + 0.18 * abs(v.y) - 0.0042, max(abs(v.y) - 0.024, abs(b.y - 0.009) - 0.0012)), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

void surveyLamp(vec3 p, float seed) {
  // three legs of steel tube, a hub, the mast
  for (int i = 0; i < 3; i++) {
    vec2 v = around(1.333 * float(i) + 0.33);
    put(rodTo(p, vec3(0.37 * v.x, 0.012, 0.37 * v.y), vec3(0.030 * v.x, 0.62, 0.030 * v.y), 0.012), MT_PAINT, vec3(0.0, 1.0, 0.0), 0.0, 0.2);
    put(rodTo(p, vec3(0.20 * v.x, 0.29, 0.20 * v.y), vec3(0.0, 0.33, 0.0), 0.006), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
    put(length((p - vec3(0.37 * v.x, 0.012, 0.37 * v.y)) * vec3(1.0, 1.6, 1.0)) * 0.7 - 0.016, MT_COAL, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  }
  put(max(length(p.xz) - 0.040, abs(p.y - 0.62) - 0.030), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(rodTo(p, vec3(0.0, 0.30, 0.0), vec3(0.0, 1.22, 0.0), 0.015), MT_PAINT, vec3(0.0, 1.0, 0.0), 0.0, 0.2);
  // copper wire wound round the mast where it was broken
  float rr = length(p.xz);
  put(max(rr - 0.0205 - 0.002 * sin(p.y * 700.0), abs(p.y - 0.93) - 0.050), MT_COPPER, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(rodTo(p, vec3(0.018, 0.98, 0.0), vec3(0.075, 1.27, -0.06), 0.0045), MT_COPPER, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  // the head in its fork, tipped a little down
  vec3 q = p - vec3(0.0, 1.38, 0.02);
  vec3 f = vec3(abs(q.x), q.y, q.z);
  put(min(rodTo(f, vec3(0.0, -0.17, -0.02), vec3(0.185, -0.12, -0.02), 0.010), rodTo(f, vec3(0.185, -0.12, -0.02), vec3(0.185, 0.0, 0.0), 0.010)), MT_IRON, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  put(max(length(f.yz) - 0.026, abs(f.x - 0.190) - 0.012), MT_COPPER, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  q.zy = turned(q.zy, 0.16);
  float r = length(q.xy), body = max(r - 0.150 + 0.55 * max(-q.z, 0.0), max(q.z - 0.115, -q.z - 0.135));
  body = max(body, -max(r - 0.136, 0.060 - q.z));
  put(body * 0.85, MT_PAINT, vec3(0.0, 0.0, 1.0), 0.0, 0.6);
  put(max(abs(r - 0.146) - 0.012, abs(q.z - 0.112) - 0.010), MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
  // the lens of ribbed glass, a guard of wire
  put(max(r - 0.138, abs(q.z - 0.080 - 0.10 * (0.02 - r * r) - 0.0022 * sin(r * 420.0)) - 0.004) * 0.7, MT_LENS, vec3(0.0, 0.0, 1.0), r / 0.138, 0.0);
  float w = min(abs(mod(q.x + 0.045, 0.09) - 0.045), abs(q.y));
  put(max(length(vec2(w, q.z - 0.120)) - 0.0035, r - 0.145), MT_IRON, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  // fins at the back
  put(max(max(abs(mod(q.z + 0.13, 0.024) - 0.012) - 0.003, r - 0.112), max(q.z + 0.040, -q.z - 0.125)), MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
}

void canvas_(vec3 p, float seed) {
  vec3 a = vec3(abs(p.x), abs(p.y), p.z);
  float s = step(0.0, p.x) + 2.0 * step(0.0, p.y);
  pole(vec3(p.x, abs(p.y), p.z), vec3(-0.68, 0.44, 0.036), vec3(0.68, 0.45, 0.036), 0.021, MT_BARK, seed + s);
  pole(a, vec3(0.61, -0.50, 0.032), vec3(0.62, 0.50, 0.032), 0.020, MT_BARK, seed + 4.0 + step(0.0, p.x));
  lash(a, vec3(0.615, 0.445, 0.036), vec3(0.707, 0.707, 0.0), 0.034, 0.016);
  // the cloth, laced to the sticks, torn at one corner
  vec2 q = p.xy;
  float torn = max(0.0, 0.12 - length(q - vec2(0.53, -0.38))) * 1.4;
  float edge = max(a.x - 0.545, a.y - 0.375) + torn + 0.010 * (n3(vec3(q * 24.0, seed)) - 0.5) + 0.018 * sin(q.x * 18.0) * step(0.3, a.y);
  float sag = 0.010 * sin(q.x * 7.0) * sin(q.y * 9.0) + 0.006 * (n3(vec3(q * 11.0, 2.0)) - 0.5);
  put(max(abs(p.z - 0.030 - sag) - 0.0035, edge) * 0.7, MT_SIGN, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
  if (max(a.x - 0.54, a.y - 0.37) + torn < 0.0) buildPlace = q;
  float x = clamp(floor(p.x / 0.175 + 0.5), -3.0, 3.0) * 0.175;
  put(rodTo(vec3(p.x - x, a.y, p.z), vec3(0.0, 0.352, 0.036), vec3(0.03, 0.462, 0.052), 0.0045), MT_ROPE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  float y = clamp(floor(p.y / 0.19 + 0.5), -1.0, 1.0) * 0.19;
  put(rodTo(vec3(a.x, p.y - y, p.z), vec3(0.522, 0.0, 0.036), vec3(0.632, 0.03, 0.050), 0.0045), MT_ROPE, vec3(1.0, 0.0, 0.0), 0.0, 0.0);
}

float kindDist(int kind, vec3 p, float seed, float pose) {
  // from well outside, the box is near enough and costs nothing
  vec3 low, high;
  kindBounds(kind, pose, low, high);
  vec3 o = abs(p - 0.5 * (low + high)) - 0.5 * (high - low);
  float far = length(max(o, 0.0));
  gearNear = 1e3;
  gearPart = MT_SPLIT;
  buildCut = 0.0;
  if (far > 0.06) return far;
  if (kind == HK_CHAIR) chair(p, seed);
  else if (kind == HK_BENCH) bench(p, seed);
  else if (kind == HK_SHELF) shelf(p, seed);
  else if (kind == HK_TOOLRACK) toolRack(p, seed);
  else if (kind == HK_CRATE) crate(p, seed, pose);
  else if (kind == HK_BARREL) barrel(p, seed, pose);
  else if (kind == HK_SACK) sack(p, seed);
  else if (kind == HK_BASKET) basket(p, seed, pose);
  else if (kind == HK_PLANKBED) plankBed(p, seed);
  else if (kind == HK_HEARTH) hearth(p, seed);
  else if (kind == HK_CHIMNEY) chimney(p, seed, pose);
  else if (kind == HK_HANGLAMP) hangLamp(p, seed);
  else if (kind == HK_CANDLE) candlePot(p, seed);
  else if (kind == HK_COOKPOT) cookPot(p, seed, pose);
  else if (kind == HK_DRYLINE) dryLine(p, seed, pose);
  else if (kind == HK_SHUTTERS) shutters(p, seed, pose);
  else if (kind == HK_GLASS) glass(p, seed);
  else if (kind == HK_BEAM) ceilingBeam(p, seed);
  else if (kind == HK_MAT) mat_(p, seed);
  else if (kind == HK_HIDERUG) hideRug(p, seed);
  else if (kind == HK_JUG) jug(p, seed);
  else if (kind == HK_BOWL) bowl(p, seed);
  else if (kind == HK_CUPS) cups(p, seed);
  else if (kind == HK_POT) potBig(p, seed);
  else if (kind == HK_CURTAIN) curtain(p, seed, pose);
  else if (kind == HK_PANEL) panel(p, seed, pose);
  else if (kind == HK_FIGURE) figure(p, seed, pose);
  else if (kind == HK_FLOWERS) flowers(p, seed);
  else if (kind == HK_BUNDLE) {
    bunch(p, vec3(-0.045, 0.0, 0.075), 0.95, 0.2 + 0.1 * fract(seed));
    bunch(p, vec3(0.055, -0.03, 0.085), 0.85, 0.7);
    put(length(p - vec3(0.0, 0.035, 0.030)) - 0.014, MT_IRON, vec3(0.0, 0.0, 1.0), 0.0, 0.0);
    put(min(rodTo(p, vec3(0.0, 0.04, 0.035), vec3(-0.045, -0.01, 0.075), 0.005), rodTo(p, vec3(0.0, 0.04, 0.035), vec3(0.055, -0.04, 0.085), 0.005)),
        MT_ROPE, vec3(0.0, 1.0, 0.0), 0.0, 0.0);
  } else if (kind == HK_DESK) desk(p, seed);
  else if (kind == HK_MAPTABLE) mapTable(p, seed);
  else if (kind == HK_SURVEYLAMP) surveyLamp(p, seed);
  else canvas_(p, seed);
  return gearNear;
}

// ---- what only these are made of. true: known here
bool homeLook(int kind, int made, vec3 p, vec3 w, vec3 n, float cloud, float blot, float grain, float foot, inout GearLook g, out float freq, out float depth) {
  float id = buildId;
  vec3 axis = normalize(buildAxis);
  freq = 45.0;
  depth = 0.0015;
  if (made == MT_CLOTH) {
    // woven on a frame of wool and nettle: stripes run across. id 0 the blanket, 1 the curtain
    float u = buildRing, near_ = clamp(1.5 - foot / 0.003, 0.0, 1.0);
    vec3 plain = vec3(0.30, 0.245, 0.165), dye = id < 0.5 ? vec3(0.175, 0.045, 0.028) : vec3(0.060, 0.082, 0.062), dark = vec3(0.060, 0.048, 0.040);
    float s = abs(fract(u * (id < 0.5 ? 2.1 : 1.25) + 0.15) - 0.5);
    g.alb = id < 0.5 ? dye : plain;
    g.alb = mix(g.alb, id < 0.5 ? plain : dye, smoothstep(0.004, 0.0, abs(s - 0.33) - 0.055));
    g.alb = mix(g.alb, dark, smoothstep(0.004, 0.0, abs(s - 0.23) - 0.018));
    g.alb = mix(g.alb, id < 0.5 ? plain : dye, smoothstep(0.004, 0.0, abs(s - 0.17) - 0.010));
    float yarn = 0.5 + 0.25 * (sin(p.x * 760.0) + sin((p.y + p.z) * 760.0));
    g.alb *= (0.74 + 0.42 * cloud) * (0.88 + 0.24 * mix(0.5, yarn, near_)) * (0.86 + 0.28 * gearFine(w, 90.0, foot));
    g.rough = 0.95;
    freq = 95.0;
    depth = 0.0026;
  } else if (made == MT_LINEN || made == MT_SACK) {
    float near_ = clamp(1.5 - foot / 0.003, 0.0, 1.0), k = made == MT_SACK ? 520.0 : 900.0;
    float yarn = 0.5 + 0.25 * (sin((p.x - p.z) * k) + sin(p.y * k + p.z * 0.3 * k));
    g.alb = made == MT_SACK ? vec3(0.235, 0.170, 0.095) : vec3(0.40, 0.36, 0.285);
    if (made == MT_SACK && buildRing > 0.5) g.alb = vec3(0.150, 0.095, 0.060);
    g.alb *= (0.70 + 0.50 * cloud) * (0.80 + 0.40 * mix(0.5, yarn, near_)) * (0.88 + 0.24 * blot);
    g.rough = 0.93;
    freq = made == MT_SACK ? 120.0 : 60.0;
    depth = 0.0022;
  } else if (made == MT_POTTERY) {
    // fired clay, darker where the smoke got to it; some pots dipped in a pale slip, some with a band of dots
    float t = fract(id * 1.37 + 0.11), v = buildRing;
    vec3 red = mix(vec3(0.270, 0.118, 0.058), vec3(0.205, 0.135, 0.082), t);
    g.alb = red * (0.74 + 0.52 * cloud) * (0.90 + 0.20 * gearFine(w, 80.0, foot));
    float dip = smoothstep(0.012, 0.0, 0.58 + 0.030 * sin(p.x * 31.0) + 0.02 * sin(p.z * 47.0) - v);
    float glaze = t > 0.30 ? dip : 0.0;
    g.alb = mix(g.alb, mix(vec3(0.33, 0.30, 0.225), vec3(0.085, 0.125, 0.100), step(0.62, t)) * (0.8 + 0.4 * blot), glaze);
    if (t <= 0.30) {
      float a = diamond(p.xz) * 7.0;
      float zig = abs(v - 0.60 - 0.055 * (abs(fract(a) - 0.5) * 4.0 - 1.0));
      g.alb = mix(g.alb, vec3(0.055, 0.035, 0.026), smoothstep(0.014, 0.008, min(zig, min(abs(v - 0.74), abs(v - 0.46)))));
    }
    g.alb = mix(g.alb, vec3(0.040, 0.030, 0.026), 0.65 * smoothstep(0.56, 0.74, n3(w * 5.0 + 4.0)));
    g.rough = mix(0.72, 0.28, glaze);
    freq = 60.0;
    depth = 0.0010 * (1.0 - 0.7 * glaze);
  } else if (made == MT_GLASS) {
    g.alb = vec3(0.10, 0.145, 0.120) * (0.7 + 0.6 * blot);
    g.rough = 0.06;
    freq = 7.0;
    depth = 0.0035;
  } else if (made == MT_WAX) {
    g.alb = vec3(0.50, 0.40, 0.235) * (0.82 + 0.36 * blot);
    g.rough = 0.5;
    g.glow = vec3(1.1, 0.50, 0.13) * buildHeat * square(buildRing) * (kind == HK_CANDLE || kind == HK_HANGLAMP || kind == HK_DESK ? 1.0 : 0.0);
    depth = 0.0004;
  } else if (made == MT_CHARRED) {
    float line = gearFine(w, 60.0, foot), check = smoothstep(0.05, 0.0, abs(gearFine(w * vec3(1.0, 2.0, 1.0), 38.0, foot) - 0.5));
    g.alb = mix(vec3(0.012, 0.010, 0.009), vec3(0.055, 0.040, 0.030), line);
    g.alb = mix(g.alb, vec3(0.20, 0.19, 0.18), 0.6 * smoothstep(0.58, 0.72, n3(w * 13.0)) * max(n.y, 0.0));
    float live = smoothstep(0.48, 0.66, n3(w * 17.0 + vec3(0.0, pc.g.time * 0.3, 0.0)));
    g.glow = vec3(4.2, 0.85, 0.06) * buildHeat * (0.75 * check + 0.6 * live * max(-n.y + 0.3, 0.0)) * (0.8 + 0.2 * sin(pc.g.time * 2.6 + p.x * 21.0));
    g.rough = 0.92;
    freq = 42.0;
    depth = 0.006;
  } else if (made == MT_KETTLE) {
    g.alb = mix(vec3(0.030, 0.029, 0.029), vec3(0.060, 0.052, 0.046), grain) * (0.8 + 0.5 * blot);
    g.alb = mix(g.alb, vec3(0.13, 0.055, 0.024), 0.45 * smoothstep(0.60, 0.78, n3(w * 9.0)));
    g.rough = 0.52;
    g.metal = 0.6;
    freq = 60.0;
    depth = 0.0014;
  } else if (made == MT_STEW) {
    g.alb = buildRing > 0.5 ? mix(vec3(0.23, 0.105, 0.045), vec3(0.30, 0.17, 0.045), step(0.5, id)) : vec3(0.135, 0.062, 0.022);
    g.alb *= 0.75 + 0.5 * blot;
    g.rough = 0.22;
    depth = 0.0006;
  } else if (made == MT_HERB) {
    float line = gearFine(w - axis * dot(w, axis) * 0.8, 130.0, foot), v = buildRing;
    vec3 leaf = mix(vec3(0.085, 0.094, 0.040), vec3(0.150, 0.118, 0.052), fract(id * 3.7));
    g.alb = mix(vec3(0.150, 0.105, 0.050), leaf, smoothstep(0.12, 0.34, v)) * (0.45 + 1.0 * line);
    // small flowers left on some of them
    float dots = smoothstep(0.66, 0.74, n3(w * 62.0)) * clamp(2.0 - 60.0 * foot, 0.0, 1.0) * smoothstep(0.45, 0.75, v);
    g.alb = mix(g.alb, fract(id * 5.3) > 0.5 ? vec3(0.20, 0.12, 0.27) : vec3(0.38, 0.26, 0.07), dots);
    g.rough = 0.92;
    freq = 80.0;
    depth = 0.007;
  } else if (made == MT_PETAL) {
    float t = fract(id * 4.1);
    vec3 c = t < 0.3 ? vec3(0.42, 0.065, 0.030) : t < 0.55 ? vec3(0.45, 0.26, 0.055) : t < 0.8 ? vec3(0.24, 0.13, 0.30) : vec3(0.46, 0.40, 0.30);
    g.alb = mix(vec3(0.050, 0.030, 0.016), c, smoothstep(0.25, 0.42, buildRing)) * (0.7 + 0.6 * gearFine(w, 200.0, foot));
    g.rough = 0.85;
    depth = 0.0008;
  } else if (made == MT_FLESH) {
    float dry = buildRing, fibre_ = streak(w, axis, 60.0, foot);
    g.alb = mix(mix(vec3(0.235, 0.040, 0.030), vec3(0.32, 0.10, 0.075), fibre_), mix(vec3(0.055, 0.020, 0.012), vec3(0.135, 0.055, 0.028), fibre_), dry);
    g.alb = mix(g.alb, mix(vec3(0.46, 0.36, 0.27), vec3(0.22, 0.14, 0.075), dry), smoothstep(0.62, 0.70, n3(w * vec3(16.0, 5.0, 16.0))));
    g.rough = mix(0.32, 0.62, dry);
    freq = 45.0;
    depth = 0.0024;
  } else if (made == MT_RUSH) {
    float line = streak(w, axis, 170.0, foot);
    float band = smoothstep(0.030, 0.020, abs(buildRing - 0.72)) + smoothstep(0.018, 0.010, abs(buildRing - 0.60)) + smoothstep(0.05, 0.04, buildRing);
    g.alb = mix(vec3(0.150, 0.115, 0.058), vec3(0.36, 0.295, 0.165), 0.35 + 0.65 * line) * (0.72 + 0.4 * cloud + 0.25 * fract(id * 2.3));
    if (kind == HK_MAT) g.alb = mix(g.alb, vec3(0.135, 0.055, 0.032) * (0.6 + 0.8 * line), 0.85 * clamp(band, 0.0, 1.0));
    g.rough = 0.85;
    freq = 100.0;
    depth = 0.002;
  } else if (made == MT_CARVED) {
    // a face worked by the knife is pale and clean, a cut in it paler still, with a dark line where it ends
    float line = streak(w, axis, 60.0, foot), wide = streak(w, axis, 13.0, foot);
    vec3 old = mix(vec3(0.105, 0.066, 0.036), vec3(0.235, 0.155, 0.085), 0.6 * line + 0.4 * wide);
    vec3 pale = mix(vec3(0.33, 0.225, 0.125), vec3(0.48, 0.35, 0.205), 0.55 * line + 0.45 * wide);
    float cut = clamp(buildCut, 0.0, 1.0);
    if (kind == HK_PANEL) old *= 0.62, pale *= 1.25;  // rubbed with oil before the knife, so that a cut stands out
    g.alb = mix(old, pale, cut) * (0.84 + 0.32 * cloud);
    g.alb *= 1.0 - 0.45 * smoothstep(0.72, 0.80, n3((w - axis * dot(w, axis) * 0.8) * 11.0));
    g.rough = mix(0.62, 0.74, cut);
    freq = 58.0;
    depth = 0.0011;
  } else if (made == MT_PAPER) {
    vec2 q = buildPlace;
    float near_ = clamp(2.0 - foot / 0.004, 0.0, 1.0);
    g.alb = vec3(0.47, 0.40, 0.275) * (0.80 + 0.30 * cloud) * (0.92 + 0.16 * grain);
    g.alb = mix(g.alb, vec3(0.27, 0.19, 0.095), 0.5 * smoothstep(0.55, 0.75, n3(w * 7.0 + 2.0)));
    if (id < 0.5) {  // lines of a hand, a small drawing
      float row = q.y * 9.0, k = floor(row);
      float hand = abs(fract(row) - 0.5 + 0.17 * (n3(vec3(q.x * 26.0, k, 3.0)) - 0.5)) - 0.05;
      float word = step(0.30, n3(vec3(q.x * 8.0, k * 3.0, 1.0))) * step(abs(q.x), 0.80 - 0.25 * n3(vec3(k, 2.0, 2.0))) * step(abs(q.y), 0.86);
      if (q.y > 0.35 && q.x > 0.0) word = 0.0, hand = ring2(q - vec2(0.42, 0.60), 0.17) - 0.012;
      if (q.y > 0.35 && q.x > 0.0) word = 1.0;
      g.alb = mix(g.alb, vec3(0.045, 0.034, 0.030), 0.85 * near_ * word * smoothstep(0.05, 0.0, hand));
    } else if (id < 1.5) {  // the land in lines of equal height, a river, a grid
      vec2 v = q * vec2(1.46, 1.0);
      float h = 0.65 * n3(vec3(v * 1.7, 4.0)) + 0.25 * n3(vec3(v * 4.1, 7.0)) + 0.10 * n3(vec3(v * 9.0, 2.0));
      float c = h * 17.0, wide = 0.055 + 1.2 * foot * 17.0;
      float line = smoothstep(wide + 0.05, wide, abs(fract(c) - 0.5) * 0.9 + 0.02) * near_;
      g.alb = mix(g.alb, vec3(0.115, 0.150, 0.075), 0.30 * smoothstep(0.52, 0.42, h));
      g.alb = mix(g.alb, vec3(0.17, 0.085, 0.040), 0.62 * line);
      float river = abs(v.y + 0.16 * sin(v.x * 3.1) + 0.05 * sin(v.x * 9.0) - 0.12);
      g.alb = mix(g.alb, vec3(0.055, 0.105, 0.150), 0.85 * smoothstep(0.030, 0.018, river));
      vec2 grid = abs(fract(v * 3.0) - 0.5);
      g.alb = mix(g.alb, vec3(0.10, 0.085, 0.07), 0.30 * near_ * smoothstep(0.490, 0.497, max(grid.x, grid.y)));
      g.alb = mix(g.alb, vec3(0.055, 0.042, 0.035), 0.8 * smoothstep(0.010, 0.004, abs(max(abs(q.x), abs(q.y)) - 0.95)));
    }
    g.rough = 0.88;
    depth = 0.0007;
  } else if (made == MT_BOOK) {
    float t = fract(id * 5.0);
    g.alb = (t < 0.35 ? vec3(0.150, 0.050, 0.030) : t < 0.7 ? vec3(0.055, 0.070, 0.048) : vec3(0.110, 0.075, 0.042)) * (0.7 + 0.6 * blot);
    if (n.y > 0.7) g.alb = vec3(0.38, 0.32, 0.22) * (0.7 + 0.6 * gearFine(vec3(p.x * 9.0, 0.0, 0.0), 60.0, foot));
    else g.alb = mix(g.alb, vec3(0.34, 0.25, 0.09), 0.6 * smoothstep(0.003, 0.0015, abs(abs(p.y - 0.86) - 0.022)));
    g.rough = 0.65;
    depth = 0.0010;
  } else if (made == MT_BRASS || made == MT_COPPER) {
    g.alb = made == MT_BRASS ? vec3(0.42, 0.27, 0.085) : vec3(0.46, 0.185, 0.085);
    g.alb *= 0.55 + 0.55 * blot + 0.2 * grain;
    g.alb = mix(g.alb, vec3(0.085, 0.165, 0.125), 0.5 * smoothstep(0.64, 0.80, n3(w * 13.0)));
    g.rough = 0.38;
    g.metal = 0.85;
    depth = 0.0006;
  } else if (made == MT_PAINT) {
    // the Survey's yellow, chipped to bare rust
    float chip = smoothstep(0.54, 0.60, 0.6 * n3(w * 9.0 + 3.0) + 0.4 * gearFine(w, 31.0, foot));
    g.alb = mix(vec3(0.42, 0.245, 0.035) * (0.65 + 0.5 * cloud), mix(vec3(0.060, 0.050, 0.046), vec3(0.18, 0.070, 0.026), blot), chip);
    g.rough = mix(0.45, 0.75, chip);
    g.metal = 0.4 * chip;
    depth = 0.0010;
  } else if (made == MT_LENS) {
    g.alb = vec3(0.32, 0.33, 0.31) * (0.6 + 0.5 * blot);
    g.rough = 0.12;
    g.glow = vec3(9.0, 6.6, 3.9) * buildHeat * (1.15 - 0.6 * buildRing * buildRing);
    depth = 0.0;
  } else if (made == MT_SIGN) {
    // tent canvas with the Survey's mark: a triangle, its middle line, letters worn away
    vec2 q = buildPlace;
    float yarn = 0.5 + 0.25 * (sin(p.x * 820.0) + sin(p.y * 820.0));
    g.alb = vec3(0.225, 0.205, 0.130) * (0.62 + 0.62 * cloud) * (0.86 + 0.28 * mix(0.5, yarn, clamp(1.5 - foot / 0.003, 0.0, 1.0)));
    vec2 t = vec2(abs(q.x), q.y - 0.045);
    float tri = max(dot(t, vec2(0.866, 0.5)) - 0.085, -t.y - 0.085);
    float ink = min(abs(tri) - 0.012, max(abs(t.y + 0.02) - 0.006, tri));
    ink = min(ink, length(t - vec2(0.0, 0.0)) - 0.018);
    float i = floor((q.x + 0.24) / 0.06), x = fract((q.x + 0.24) / 0.06), y = (q.y + 0.215) / 0.075;
    if (y > 0.0 && y < 1.0 && i >= 0.0 && i < 8.0) {
      vec3 r = hash3(ivec2(int(i), 3), 1521);
      float letter = min(abs(x - 0.28) - 0.09, min(abs(y - (r.x > 0.5 ? 0.90 : 0.50)) - 0.09, r.y > 0.4 ? abs(x - 0.72) - 0.09 : abs(y - 0.1) - 0.09));
      ink = min(ink, max(letter * 0.06, abs(x - 0.5) * 0.06 - 0.0234));
    }
    float worn = smoothstep(0.30, 0.50, gearFine(w, 24.0, foot) * 0.6 + 0.4 * blot);
    g.alb = mix(g.alb, vec3(0.045, 0.060, 0.062), 0.80 * worn * smoothstep(0.003, -0.002, ink));
    g.alb = mix(g.alb, vec3(0.095, 0.075, 0.042), 0.55 * smoothstep(0.52, 0.75, n3(w * 3.7 + 8.0)));
    g.rough = 0.92;
    freq = 30.0;
    depth = 0.0030;
  } else return false;
  return true;
}
#endif
