#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_control_flow_attributes : require
// The dive: into whatever you point at, from its skin past cells, molecules, atoms and nuclei down to the Planck length.
//
// Nothing of it is stored. Each scene is a formula for how far the nearest matter is, asked only where a ray passes, and one
// scene fades into the next. Lengths are in units of your distance from the point you dive at, which is the origin. That keeps
// every number near 1 at any depth; metres appear only as powers of ten (`depth`) and are never written out.
//
// At the very bottom space itself is made of voxels, one Planck length wide. Above it they are far too small to be seen.
#include "view.glsl"
#include "bodies.glsl"
layout(location = 0) in vec3 vD;
layout(location = 0) out vec4 o;

// what you dive into, as in dive.h
const int STONE_ = 0, METAL = 1, WOOD = 2, FROZEN = 3, SAND_ = 4, LIQUID = 5, PLANT = 6, AIR = 7;

// the scenes, from large to small. What each is measured in: 10^-UNIT metres
const int OUTSIDE = 0, CLOSE = 1, CELL = 2, STACKS = 3, PROTEIN = 4, LATTICE = 5, ATOM = 6, NUCLEUS = 7, NUCLEON = 8, UNKNOWN = 9,
          FOAM = 10, SCENES = 11;
const float UNIT[SCENES] = float[](3.0, 6.0, 6.0, 7.0, 9.0, 10.0, 10.0, 15.0, 15.0, 0.0, 0.0);

const float LOG_PLANCK = -115.569;  // log2 of 1.616e-35 m
const float DECADE = 3.3219281;  // log2 of 10

float depth = pc.t;  // you are 10^-depth metres away
float seconds = pc.dt;
int kind = int(pc.k);
vec3 eye;
int scene;  // which one the functions below describe
float unit;  // your distance in the scene's own unit
float scroll;  // for shapes that look alike at every size: how far on the way to the next power
float atOrigin[5];  // heights of the rough surface at the origin, so that it runs through there
float voxel;  // edge of a voxel of space, FOAM only

float power10(float x) { return exp2(x * DECADE); }

vec3 cellNoise(ivec3 c, int seed) { return vec3(pcg(uvec3(c + 40000 + seed * 977)) >> 8u) / 16777216.0; }

vec3 anyWay(vec3 h) { return normalize(h - 0.5 + 0.01); }

float ball(vec3 p, float r) { return length(p) - r; }

float softMin(float a, float b, float k) {
  float h = max(k - abs(a - b), 0.0) / k;
  return min(a, b) - 0.25 * h * h * k;
}

float lineTo(vec3 p, vec3 a, vec3 b) {
  vec3 d = b - a;
  return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0));
}

float cubeEdges(vec3 p, float half_, float thick) {
  p = abs(p) - half_;
  vec3 q = abs(p + thick) - thick;
  float a = length(max(vec3(p.x, q.y, q.z), 0.0)) + min(max(p.x, max(q.y, q.z)), 0.0);
  float b = length(max(vec3(q.x, p.y, q.z), 0.0)) + min(max(q.x, max(p.y, q.z)), 0.0);
  float c = length(max(vec3(q.x, q.y, p.z), 0.0)) + min(max(q.x, max(q.y, p.z)), 0.0);
  return min(a, min(b, c));
}

// a cylinder standing up, its rims rounded
float drum(vec3 p, float r, float half_, float round_) {
  vec2 d = vec2(length(p.xz) - r, abs(p.y) - half_) + round_;
  return min(max(d.x, d.y), 0.0) + length(max(d, 0.0)) - round_;
}

struct Matter {
  float d;  // how far the nearest is, below 0 inside
  vec3 colour;
  float gloss;
  float soft;  // how much light passes through it
};

// ---- the skin of things
Matter grains(vec3 P) {  // mm. Quartz, feldspar and mica grown into each other, each broken off its own way
  const float SIZE = 0.56;
  if (P.y > 0.45) return Matter(P.y - 0.30, vec3(0.5), 0.0, 0.0);
  // whose grain this is: the nearest middle; and how far the next one is. Seen from above the grains are a flat pattern, so nine
  // middles are enough; the lean makes their sides slant
  vec2 q = P.xz + P.y * vec2(0.45, -0.3), middle = vec2(0.0);
  ivec2 b = ivec2(floor(q / SIZE));
  float first = 9.0, second = 9.0;
  vec3 of = vec3(0.5);
  for (int k = 0; k < 9; k++) {
    ivec2 c = b + ivec2(k % 3, k / 3) - 1;
    vec3 h = hash3(c, 3);
    vec2 at = (vec2(c) + 0.1 + 0.8 * h.xy) * SIZE;
    float d = length(q - at);
    if (d < first) {
      second = first;
      first = d;
      middle = at;
      of = h.zxy;
    } else second = min(second, d);
  }
  vec3 tilt = normalize(vec3(of.x - 0.5, 0.75, of.y - 0.5));  // the plane it broke along
  float top = dot(P - vec3(middle.x, 0.16 * (of.z - 0.5), middle.y), tilt), seam = 0.020 - 0.5 * (second - first);
  float d = -softMin(-top, -seam, 0.05) + 0.010 * n3(P * 17.0 + of * 9.0);
  bool quartz = of.z < 0.55, mica = of.z > 0.85;
  vec3 c = quartz ? vec3(0.58, 0.56, 0.53) : mica ? vec3(0.055, 0.050, 0.046) : vec3(0.62, 0.36, 0.27);
  float sheets = quartz ? 0.0 : step(0.5, fract(dot(P, normalize(of - 0.4)) * 14.0));  // feldspar and mica cleave in sheets
  return Matter(clamp(d, -0.2, 0.2) * 0.65, c * (0.75 + 0.4 * of.x - 0.12 * sheets) * (0.8 + 0.4 * n3(P * 8.0)), mica ? 1.0 : 0.5,
                quartz ? 0.6 : 0.15);
}

Matter sandGrains(vec3 P) {  // mm. Rounded by the sea, lying loose on each other
  const float SIZE = 0.46;
  if (P.y > 0.50) return Matter(P.y - 0.36, vec3(0.5), 0.0, 0.0);
  ivec3 b = ivec3(floor(P / SIZE - 0.5));
  float best = 9.0;
  vec3 of = vec3(0.5);
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    if (c.y > -1) continue;
    vec3 h = cellNoise(c, 3), v = P - (vec3(c) + 0.5 + (h - 0.5) * 0.5) * SIZE;
    float d = length(v * (0.82 + 0.36 * h.zxy)) - SIZE * (0.42 + 0.20 * h.y);
    if (d < best) {
      best = d;
      of = h;
    }
  }
  best += 0.030 * (n3(P * 11.0 + of * 7.0) - 0.5) + 0.010 * (n3(P * 45.0) - 0.5);
  vec3 c = of.z < 0.62   ? mix(vec3(0.60, 0.48, 0.32), vec3(0.64, 0.59, 0.50), of.x)
           : of.z < 0.80 ? vec3(0.48, 0.25, 0.14)
           : of.z < 0.92 ? vec3(0.66, 0.64, 0.61)
                         : vec3(0.07, 0.065, 0.06);
  return Matter(min(best, 0.20) * 0.70, c * (0.8 + 0.4 * of.y), 0.55, of.z < 0.8 ? 0.7 : 0.2);
}

Matter fibres(vec3 P) {  // 0.1 mm. Wood is tubes: the empty cells of what grew
  const float WIDE = 0.36, HIGH = WIDE * 0.87;
  P.yz += 0.05 * sin(P.x * vec2(0.9, 1.3));
  float row = floor(P.y / HIGH);
  vec2 q = vec2(P.z / WIDE + 0.5 * mod(row, 2.0), P.y / HIGH), id = floor(q), f = (fract(q) - 0.5) * vec2(WIDE, HIGH);
  vec3 h = hash3(ivec2(id), 7);
  float r = length(f), tube = abs(r - WIDE * 0.41) - WIDE * (0.06 + 0.035 * h.x);
  float end = abs(P.x + 1.3) - 1.7 - 0.9 * (h.y - 0.35) + 0.05 * sin(bearing(f.y, f.x) * 5.0 + 9.0 * h.x);
  float d = max(max(tube, P.y - 0.06 - 0.22 * step(0.0, P.x + 3.4) * h.x), end);
  // pits, through which water went from one tube to the next
  float pit = length(vec2(fract(P.x * 1.6 + h.z) - 0.5, f.x / WIDE * 1.4)) - 0.10;
  vec3 c = mix(vec3(0.50, 0.31, 0.15), vec3(0.68, 0.48, 0.28), h.z) * (0.85 + 0.3 * n3(P * vec3(3.0, 25.0, 25.0)));
  return Matter(min(d, WIDE * 0.35) * 0.65, c * (1.0 - 0.5 * smoothstep(0.03, 0.0, pit)), 0.15, 0.5);
}

Matter leafSkin(vec3 P) {  // 0.1 mm. Cells like a mosaic, and the lips through which a leaf breathes
  if (P.y > 0.55) return Matter(P.y - 0.40, vec3(0.3, 0.5, 0.1), 0.0, 0.0);
  vec2 p = P.xz;
  // the cells: long, wavy, each a little cushion
  float bow = 0.10 * sin(p.x * 4.0 + 1.3 * sin(p.y * 2.0)), row = floor(p.y / 0.38 + bow), z = fract(p.y / 0.38 + bow) - 0.5;
  vec3 h = hash3(ivec2(int(row), 4), 21);
  float along = p.x / 1.25 + h.x + 0.06 * sin(p.y * 19.0), x = fract(along) - 0.5;
  vec3 of = hash3(ivec2(int(row), int(floor(along))), 22);
  float edge = min((0.5 - abs(z)) * 0.38, (0.5 - abs(x)) * 1.25);
  float y = 0.085 * (1.0 - exp(-edge / 0.05)) + 0.012 * n3(vec3(p * 9.0, 1.0));
  // green bodies under the clear skin; the walls pale
  vec3 dots = hash3(ivec2(floor(p / 0.062)), 23);
  vec2 dot_ = fract(p / 0.062) - 0.5 - 0.35 * (dots.xy - 0.5);
  float body = smoothstep(0.44, 0.24, length(dot_)) * step(0.35, dots.z) * smoothstep(0.03, 0.07, edge);
  vec3 c = mix(vec3(0.105, 0.235, 0.022), vec3(0.185, 0.320, 0.045), of.y);
  c = mix(c, vec3(0.045, 0.130, 0.012), 0.75 * body);
  c = mix(c, vec3(0.34, 0.46, 0.20), smoothstep(0.022, 0.004, edge));
  // the breathing pores
  ivec2 g = ivec2(floor(p / 1.45));
  vec3 s = hash3(g, 25);
  if (s.z < 0.72) {
    vec2 v = p - (vec2(g) + 0.5 + 0.35 * (s.xy - 0.5)) * 1.45;
    vec2 u = v / vec2(0.235, 0.165);
    float r = length(u), lip = exp(-square((r - 0.62) / 0.26)),
          pore = length(v / vec2(0.105, 0.026 + 0.012 * sin(seconds * 0.4 + 6.0 * s.x)));
    float in_ = smoothstep(1.12, 0.95, r);
    y = mix(y, 0.03 + 0.105 * lip, in_);
    y -= 0.16 * smoothstep(1.15, 0.7, pore);
    vec3 pale =
        mix(vec3(0.40, 0.52, 0.27), vec3(0.055, 0.150, 0.020), 0.75 * smoothstep(0.40, 0.25, length(dot_)) * step(0.45, dots.z));
    c = mix(c, pale, in_);
    c = mix(c, vec3(0.62, 0.70, 0.50), smoothstep(0.16, 0.04, abs(r - 1.0)));
    c *= 1.0 - 0.9 * smoothstep(1.1, 0.8, pore);
  }
  float d = (P.y - y) * 0.55;
  // pollen that landed here
  ivec2 k = ivec2(floor(p / 3.1));
  vec3 l = hash3(k, 27);
  if (l.z < 0.6 && k != ivec2(0) && k != ivec2(-1)) {
    vec3 q = P - vec3((float(k.x) + 0.2 + 0.6 * l.x) * 3.1, 0.18, (float(k.y) + 0.2 + 0.6 * l.y) * 3.1);
    float grain = (ball(q, 0.115) + 0.010 * sin(q.x * 90.0) * sin(q.y * 90.0) * sin(q.z * 90.0)) * 0.8;
    if (grain < d) return Matter(grain, vec3(0.62, 0.46, 0.16), 0.2, 0.6);
  }
  return Matter(d, c, 0.45, 0.9);
}

float roughness(vec2 at, float level, int k) {
  // a broken surface looks alike at every size: five sizes of noise, the largest fading out while a smaller one fades in
  float wide = exp2(level + 1.0 - float(k)), fade = k == 0 ? 1.0 - scroll : k == 4 ? scroll : 1.0;
  vec2 stretch = kind == WOOD ? vec2(0.12, 1.0) : kind == METAL && scene == OUTSIDE ? vec2(0.03, 1.6) : vec2(1.0);
  float seed = 37.0 * (level - float(k));
  vec2 q = at * stretch / wide + vec2(seed, 91.0 - seed);
  if (kind == LIQUID) return wide * 0.06 * fade * vnoise(q + seconds * vec2(0.5, 0.3));
  float n = vnoise(q);
  if (kind == WOOD) return wide * 0.30 * n * fade;
  // metal slips and crystals break in steps, one over the other
  float t = (n + (kind == METAL ? 0.5 * q.x : 0.0)) * 5.0, step_ = floor(t) + smoothstep(0.30, 0.70, fract(t));
  if (kind == METAL) return wide * (0.07 * (step_ - 2.5 * q.x) + 0.16 * n * n) * fade;
  n = mix(n, 0.2 * step_, 0.75);
  float shell = 1.0 - abs(2.0 * vnoise(q * 0.7 + 17.0) - 1.0);  // glassy things break in shells with sharp rims
  return wide * (0.20 * n + 0.26 * shell * shell) * fade;
}

Matter rough(vec3 P) {
  float level = floor(log2(unit)), y = 0.0;
  for (int k = 0; k < 5; k++) y += roughness(P.xz, level, k) - atOrigin[k];
  float d = (P.y - y) * 0.45, vein = n3(vec3(P.xz / unit * 1.3, y / unit * 4.0) + 30.0);
  switch (kind) {
    case METAL: return Matter(d, vec3(0.22, 0.23, 0.25) * (0.7 + 0.6 * vein), 1.6, 0.0);
    case WOOD: return Matter(d, vec3(0.48, 0.29, 0.13) * (0.7 + 0.6 * vein), 0.1, 0.4);
    case FROZEN: return Matter(d, mix(vec3(0.10, 0.30, 0.44), vec3(0.34, 0.52, 0.60), vein), 1.0, 0.9);
    case LIQUID: return Matter(d, vec3(0.015, 0.085, 0.125), 1.0, 0.6);
  }
  return Matter(d, mix(vec3(0.30, 0.25, 0.21), vec3(0.50, 0.45, 0.38), vein), 0.8, 0.5);
}

// ---- living things
float stick(vec3 v, vec3 along, float half_, float r) { return length(v - along * clamp(dot(v, along), -half_, half_)) - r; }

Matter plankton(
    vec3 P) {  // micrometres. A drop of the sea is full of life: rods and balls of bacteria, green algae, glassy diatoms
  const float SIZE = 13.0;
  float best = 5.0;
  Matter m = Matter(5.0, vec3(0.1), 0.0, 0.0);
  ivec3 b = ivec3(floor(P / SIZE - 0.5));
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    vec3 h = cellNoise(c, 61);
    bool middle = c == ivec3(0, 0, 0);
    if (!middle && h.z > 0.80) continue;
    vec3 g = cellNoise(c, 62),
         at = middle ? vec3(0.0) : (vec3(c) + 0.5 + 0.45 * (h - 0.5) + 0.05 * sin(seconds * (0.3 + g) + 6.0 * h)) * SIZE;
    if (!middle && lineTo(at, vec3(0.0), eye * unit) < 5.0) continue;
    vec3 u = anyWay(g + 0.03 * sin(seconds * 0.7 + 9.0 * h)), v = P - at;
    float d;
    Matter x;
    if (h.x < 0.62) {  // a rod that swims, its whips behind it
      float l = 0.8 + 1.2 * h.y, s = dot(v, u) + l + 1.5;
      d = stick(v, u, l, 0.55);
      vec3 w = normalize(cross(u, vec3(0.2, 1.0, 0.3))), tail = v + u * (l + 0.5 + 2.2);
      tail += (w * cos(s * 2.6 + 9.0 * seconds) + cross(u, w) * sin(s * 2.6 + 9.0 * seconds)) * 0.28;
      d = min(d, stick(tail, u, 2.2, 0.045) * 0.6);
      x = Matter(d, mix(vec3(0.36, 0.26, 0.10), vec3(0.16, 0.36, 0.30), h.y), 0.5, 1.0);
    } else if (h.x < 0.85) {  // an alga, two of them just parted
      float r = 1.3 + 1.2 * h.y;
      d = softMin(ball(v - 0.6 * r * u, r), ball(v + 0.6 * r * u, r), 0.5) + 0.10 * n3(v * 2.2 + 20.0);
      x = Matter(d, mix(vec3(0.05, 0.20, 0.02), vec3(0.20, 0.38, 0.05), n3(v * 1.7 + 40.0)), 0.6, 1.0);
    } else {  // a diatom: a box of glass with rows of pores
      vec3 w = normalize(cross(u, vec3(0.1, 0.3, 1.0))), q = vec3(dot(v, w), dot(v, u), dot(v, cross(u, w)));
      d = drum(q, 3.2, 0.9, 0.35);
      float a = bearing(q.z, q.x), rib = sin(a * 34.0) * sin(length(q.xz) * 9.0);
      d += 0.03 * rib;
      x = Matter(d, mix(vec3(0.42, 0.26, 0.05), vec3(0.58, 0.50, 0.28), 0.5 + 0.5 * rib), 1.0, 1.0);
    }
    if (d < best) {
      best = d;
      m = x;
    }
  }
  m.d = m.d * 0.85;
  return m;
}

Matter cell(
    vec3 P) {  // micrometres. Inside a cell of a leaf: green bodies that catch light, drops of oil, specks that build protein
  const float SIZE = 5.2;
  float best = 9.0;
  Matter m = Matter(9.0, vec3(0.2, 0.4, 0.1), 0.4, 1.0);
  ivec3 b = ivec3(floor(P / SIZE - 0.5));
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    vec3 h = cellNoise(c, 31), g = cellNoise(c, 32);
    bool middle = c == ivec3(0, -1, 0);
    if (!middle && h.z > 0.74) continue;
    vec3 at = middle ? vec3(0.0, -1.25, 0.0)
                     : (vec3(c) + 0.5 + 0.42 * (h - 0.5)) * SIZE + 0.12 * sin(seconds * (0.4 + 0.3 * g) + 6.0 * h);
    if (!middle && lineTo(at, vec3(0.0), eye * unit) < 3.1) continue;
    vec3 up = middle ? normalize(vec3(0.15, 1.0, 0.1)) : anyWay(g), r = vec3(2.35, 1.15, 1.9) * (0.75 + 0.35 * h.x), v = P - at;
    vec3 side = normalize(cross(up, vec3(0.3, 0.2, 1.0))), q = vec3(dot(v, side), dot(v, up), dot(v, cross(up, side)));
    float l = length(q / r), d = (l - 1.0) * min(r.x, min(r.y, r.z)) * (l < 1.0 ? 1.0 : 0.95);
    if (d > best + 0.2) continue;
    // the stacks inside press against the skin
    float ridge = sin(q.y * 11.0 + 1.5 * n3(q * 1.6 + h * 9.0)), lump = n3(q * 2.6 + 11.0 * g);
    d -= 0.030 * ridge * smoothstep(0.35, 0.7, lump) + 0.10 * lump;
    if (d < best) {
      best = d;
      vec3 c_ = mix(vec3(0.085, 0.260, 0.020), vec3(0.200, 0.420, 0.045), 0.35 + 0.35 * ridge * lump + 0.4 * h.y);
      m = Matter(d * 0.75, c_, 0.35, 1.0);
    }
  }
  b = ivec3(floor(P / 3.3));
  vec3 h = cellNoise(b, 34);
  if (h.z < 0.30) {
    float d = ball(P - (vec3(b) + 0.25 + 0.5 * h) * 3.3 - 0.1 * sin(seconds + 9.0 * h), 0.16 + 0.22 * h.x);
    if (d < m.d) m = Matter(d, h.x < 0.6 ? vec3(0.72, 0.34, 0.04) : vec3(0.62, 0.66, 0.50), 0.8, 1.0);
  }
  b = ivec3(floor(P / 0.62));
  h = cellNoise(b, 36);
  if (h.z < 0.35) {
    float d = ball(P - (vec3(b) + 0.2 + 0.6 * h) * 0.62, 0.035 + 0.02 * h.y);
    if (d < m.d) m = Matter(d, vec3(0.62, 0.68, 0.52), 0.2, 0.7);
  }
  m.d = min(m.d, 0.5);  // what lies in the next squares was not asked for
  return m;
}

Matter stacks(vec3 P) {  // 100 nanometres. Discs in piles, where light turns water and air into sugar; thin sheets join the piles
  const float SIZE = 4.9, STEP_ = 0.20;
  float best = 9.0;
  vec3 c = vec3(0.1, 0.3, 0.03);
  ivec2 b = ivec2(floor(P.xz / SIZE - 0.5));
  for (int k = 0; k < 4; k++) {
    ivec2 g = b + ivec2(k & 1, k >> 1);
    vec3 h = hash3(g, 41);
    vec2 at = (vec2(g) + 0.5 + 0.35 * (h.xy - 0.5)) * SIZE;
    if (g == ivec2(0)) at = vec2(1.0, 0.6);
    float top = g == ivec2(0) ? -0.5 : floor(-9.0 * h.z) - 0.5, n = min(round(P.y / STEP_ - 0.5), top - 0.5);
    vec3 j = hash3(ivec2(int(n), g.x * 57 + g.y), 42);
    vec3 v = P - vec3(at.x + 0.14 * (j.x - 0.5), (n + 0.5) * STEP_, at.y + 0.14 * (j.y - 0.5));
    float d = drum(v, 1.75 + 0.20 * (j.z - 0.5), 0.074, 0.055);
    if (d < best) {
      best = d;
      c = mix(vec3(0.050, 0.230, 0.018), vec3(0.130, 0.370, 0.040), j.z);
    }
  }
  float level = round((P.y + 0.7) / 1.4) * 1.4 - 0.7, wave = 0.16 * sin(P.x * 0.9 + level * 3.0) * cos(P.z * 0.8);
  if (level < 0.1) {
    float d = (abs(P.y - level - wave) - 0.035) * 0.8;
    d = max(d, 0.32 - 1.2 * n3(vec3(P.xz * 0.55, level * 3.0)));  // the sheets have holes
    if (d < best) {
      best = d;
      c = vec3(0.110, 0.300, 0.045);
    }
  }
  float grain = n3(P * 9.0);
  return Matter((best - 0.018 * grain) * 0.8, c * (0.75 + 0.5 * grain), 0.35, 0.9);
}

// nanometres. How high the molecules lie: folded proteins like hills in a leaf, chains of cellulose in wood
float proteinHeight(vec2 p) {
  if (kind == WOOD) return 1.5 * abs(sin(p.y * 0.85 + 0.35 * sin(p.x * 0.12))) + 0.5 * vnoise(p * vec2(0.16, 0.5)) - 0.9;
  float hill = vnoise(p * 0.115 + 40.3), fold = 1.0 - abs(2.0 * vnoise(p * 0.42 + 11.0) - 1.0);
  return 7.0 * (hill - 0.55) + 1.5 * fold - 0.6;
}

Matter protein(vec3 P) {  // every ball is an atom
  const float SIZE = 0.27;
  float base = proteinHeight(vec2(0.0)), over = P.y - proteinHeight(P.xz) + base;
  if (over > 0.8) return Matter((over - 0.4) * 0.42, vec3(0.2), 0.0, 0.0);
  ivec3 b = ivec3(floor(P / SIZE - 0.5));
  float best = 0.30;
  vec3 of = vec3(0.5), at = P;
  float top[4];
  for (int k = 0; k < 4; k++) top[k] = proteinHeight((vec2(b.xz + ivec2(k & 1, k >> 1)) + 0.5) * SIZE) - base;
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 2, k >> 1 & 1);
    if ((float(c.y) + 0.5) * SIZE > top[k & 3]) continue;
    vec3 h = cellNoise(c, 51), q = (vec3(c) + 0.5 + 0.40 * (h - 0.5)) * SIZE;
    if (distance(q, eye * unit) < 0.34 * unit + 0.18) continue;
    float d = ball(P - q - 0.006 * sin(seconds * 5.0 + 40.0 * h), 0.150 + 0.030 * h.x);
    if (d < best) {
      best = d;
      of = h;
      at = q;
    }
  }
  // carbon, hydrogen, oxygen, nitrogen. Whole folds have a colour of their own
  float part = kind == WOOD ? 0.0 : vnoise(at.xz * 0.115 + 90.0);
  vec3 c = of.z < 0.42   ? vec3(0.10, 0.11, 0.10)
           : of.z < 0.80 ? vec3(0.42, 0.45, 0.40)
           : of.z < 0.91 ? vec3(0.50, 0.10, 0.06)
                         : vec3(0.10, 0.19, 0.55);
  vec3 tint = kind == WOOD  ? vec3(0.62, 0.42, 0.22)
              : part < 0.45 ? vec3(0.16, 0.44, 0.07)
              : part < 0.6  ? vec3(0.22, 0.27, 0.36)
                            : vec3(0.50, 0.25, 0.12);
  return Matter(best * 0.8, mix(c, tint, 0.62), 0.45, 0.35);
}

// ---- crystals and molecules, Angstrom
Matter lattice(vec3 P) {  // one atom sits at the origin
  const vec3 OXYGEN = vec3(0.66, 0.08, 0.05);
  float edge = kind == METAL ? 4.05 : kind == FROZEN ? 4.5 : 4.2, small = 9.0;
  vec3 colour = kind == METAL ? vec3(0.42, 0.46, 0.54) : kind == FROZEN ? OXYGEN : vec3(0.64, 0.46, 0.24);
  if (P.y > 2.2) return Matter(P.y - 1.4, colour, 0.0, 0.0);
  vec3 c = round(P / edge);
  c.y = min(c.y, 0.0);
  vec3 swing = 0.05 * sin(seconds * 7.0 + 19.0 * vec3(c.x + c.y, c.y - c.z, c.z + 2.0 * c.x));  // warmth
  float big = ball(P - c * edge - swing, kind == METAL ? 1.43 : kind == FROZEN ? 0.95 : 1.05);
  for (int k = 0; k < 3; k++) {  // between them: more of the same in a metal, else the other kind of atom and the bonds
    vec3 s = vec3(kind == METAL ? 0.5 : 0.0);
    s[k] = 0.5 - s[k];
    vec3 m = round(P / edge - s) + s;
    if (m.y > 0.01) m.y -= 1.0;
    float d = ball(P - m * edge, kind == METAL ? 1.43 : kind == FROZEN ? 0.55 : 0.80);
    if (kind == METAL) big = min(big, d);
    else {
      vec3 bond = P - c * edge;
      bond[k] = 0.0;
      small = min(small, softMin(d, max(length(bond) - 0.17, P.y - 0.3), 0.3));
    }
  }
  return Matter(min(min(big, small), 1.2),
                big < small      ? colour
                : kind == FROZEN ? vec3(0.62, 0.65, 0.70)
                                 : OXYGEN,
                kind == METAL ? 1.0 : 0.6, 0.25);
}

Matter molecules(vec3 P) {  // water, whose molecules are tied to none of their neighbours; air, where they are far apart
  bool air = kind == AIR;
  float size = air ? 9.0 : 3.1, first = 9.0, second = 9.0;
  if (!air && P.y > 3.0) return Matter(P.y - 2.0, vec3(0.5), 0.0, 0.0);
  bool oxygen = false;
  if (air) P.x += seconds * 1.6;
  ivec3 b = ivec3(floor(P / size - 0.5));
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    if (!air && c.y > -1) continue;
    vec3 h = cellNoise(c, 11);
    if (air && h.x > 0.55) continue;
    vec3 g = cellNoise(c, 12), swing = sin(seconds * (0.8 + g) + 6.28 * h);
    vec3 v = P - (vec3(c) + 0.5 + (air ? 0.80 * (vec3(h.x * 1.8, h.yz) - 0.5) : 0.35 * (h - 0.5) + 0.10 * swing)) * size;
    vec3 u = normalize(g - 0.5 + (air ? 1.2 : 0.25) * swing.zxy + 0.01), w = normalize(cross(u, h - 0.5 + 0.02));
    if (air) {  // two atoms each: four of five are nitrogen
      float d = softMin(ball(v - 0.55 * u, 0.95), ball(v + 0.55 * u, 0.95), 0.3);
      if (d < first) {
        first = d;
        oxygen = h.y > 0.79;
      }
      continue;
    }
    first = min(first, ball(v, 1.05));
    second = min(second, min(ball(v - (0.59 * u + 0.76 * w), 0.62), ball(v - (0.59 * u - 0.76 * w), 0.62)));
  }
  vec3 red = vec3(0.62, 0.07, 0.05);
  if (air) return Matter(min(first, 2.0) * 0.9, oxygen ? red : vec3(0.08, 0.17, 0.60), 0.6, 0.3);
  return Matter(min(min(first, second), 1.0) * 0.9, first < second ? red : vec3(0.62, 0.65, 0.70), 0.6, 0.3);
}

// ---- smaller than atoms
Matter nucleus(vec3 P) {  // femtometres. One nucleon in the middle, nine round it, the rest outside
  int n = kind == METAL                      ? 27
          : kind == WOOD || kind == PLANT    ? 12
          : kind == AIR                      ? 14
          : kind == FROZEN || kind == LIQUID ? 16
                                             : 28,
      is = 0;
  float outside = length(P) - 3.9, best = 9.0;
  if (outside > 0.6) return Matter(outside, vec3(0.5), 0.0, 0.0);
  for (int i = 0; i < n; i++) {
    bool inner = i <= 9;
    float k = float(inner ? i - 1 : i - 10), many = float(inner ? 9 : n - 10), z = 1.0 - (2.0 * k + 1.0) / many, a = 2.39996 * k,
          r = sqrt(max(1.0 - z * z, 0.0));
    vec3 c = i == 0
                 ? vec3(0.0)
                 : (inner ? 1.50 : 2.70) * vec3(r * cos(a), z, r * sin(a)) + 0.10 * sin(seconds * vec3(5.0, 6.1, 4.3) + float(i));
    float d = ball(P - c, 0.90);
    if (d < best) {
      best = d;
      is = i;
    }
  }
  best -= 0.05 * n3(P * 2.5 + seconds * 0.8);
  return Matter(best * 0.9, (is & 1) == 1 ? vec3(0.72, 0.11, 0.05) : vec3(0.10, 0.20, 0.60), 0.5, 0.8);
}

Matter unknown(vec3 p) {  // cubes within cubes: sixteen powers of ten of which nobody knows anything
  float best = 9.0, deeper = floor(depth * DECADE * 0.5);
  int is = 0;
  for (int j = -3; j < 3; j++) {
    float s = exp2(2.0 * float(j) + scroll), a = 0.35 * (float(j) - deeper) + 0.03 * seconds;
    vec3 q = p;
    q.xz = mat2(cos(a), sin(a), -sin(a), cos(a)) * q.xz;
    float d = cubeEdges(q, 0.55 * s, 0.012 * s);
    if (d < best) {
      best = d;
      is = j;
    }
  }
  return Matter(best * 0.95, mix(vec3(0.10, 0.14, 0.42), vec3(0.42, 0.10, 0.50), 0.5 + 0.5 * sin(1.9 * (float(is) - deeper))),
                0.9, 0.5);
}

Matter foam(vec3 p) {  // space itself, if it has a grain: voxels that come and go
  ivec3 at = ivec3(floor(p / voxel));
  vec3 c = vec3(at) + 0.5;
  float t = seconds * 0.35;
  float n = 0.65 * n3(c * 0.17 + vec3(50.0, 50.0 + t, 50.0)) + 0.35 * n3(c * 0.45 + 90.0 - vec3(t, 0.0, t));
  vec3 h = cellNoise(at, int(floor(seconds * 5.0 + 9.0 * cellNoise(at, 1).x)));
  bool on = n > 0.545 && h.x > 0.16 && length(c * voxel) < 9.0;
  vec3 hue = 0.5 + 0.5 * cos(6.2832 * (n * 2.6 + vec3(0.0, 0.33, 0.67)));
  return Matter(on ? -0.5 * voxel : max(0.55, (0.52 - n) * 7.0) * voxel, mix(vec3(0.07, 0.09, 0.30), hue * hue, 0.38),
                h.y > 0.93 ? 2.0 : 0.6, 0.0);
}

Matter solid(vec3 p) {
  Matter m = Matter(9.0, vec3(0.0), 0.0, 0.0);
  vec3 P = p * unit;
  switch (scene) {
    case OUTSIDE:
      m = kind == STONE_   ? grains(P)
          : kind == SAND_  ? sandGrains(P)
          : kind == WOOD   ? fibres(P)
          : kind == PLANT  ? leafSkin(P)
          : kind == LIQUID ? plankton(P)
                           : rough(P);
      break;
    case CLOSE: m = rough(P); break;
    case CELL: m = cell(P); break;
    case STACKS: m = stacks(P); break;
    case PROTEIN: m = protein(P); break;
    case LATTICE: m = kind == LIQUID || kind == AIR ? molecules(P) : lattice(P); break;
    case NUCLEUS: m = nucleus(P); break;
    case UNKNOWN: return unknown(p);
    case FOAM: return foam(p);
  }
  m.d /= unit;
  if (scene == STACKS || scene == LATTICE) m.d = max(m.d, 0.34 - length(p - eye));  // nothing sits in your eye
  return m;
}

// ---- clouds of chance: where electrons may be, and the fields inside a proton. Light, not matter
vec3 quark(int i) {
  if (i == 0) return vec3(0.0);
  return (i == 1 ? vec3(0.55, 0.20, -0.25) : vec3(-0.35, 0.40, 0.45)) +
         0.09 * sin(seconds * (vec3(1.7, 2.3, 1.9) + float(i)) + float(i));
}

// wisps: the ridges of a noise that is pushed about by another
float wisps(vec3 q) {
  q += 0.9 * vec3(n3(q * 0.9 + 7.0), n3(q * 0.9 + 31.0), n3(q * 0.9 + 53.0));
  float a = 1.0 - abs(2.0 * n3(q * 1.7 + 20.0) - 1.0), b = 1.0 - abs(2.0 * n3(q * 3.9 + 60.0) - 1.0);
  return smoothstep(0.35, 1.0, a) * (0.25 + 1.3 * b * b * b);
}

vec3 atomCloud(vec3 P) {  // Angstrom. This atom and the ones it is bound to
  vec3 q = P * 2.2 + 30.0 + vec3(0.0, 0.10 * seconds, 0.05 * seconds), sum = vec3(0.0);
  float r = length(P), w = -1.0;
  vec3 own = kind == METAL                      ? vec3(0.55, 0.66, 1.0)
             : kind == FROZEN || kind == LIQUID ? vec3(1.0, 0.36, 0.22)
             : kind == AIR                      ? vec3(0.35, 0.50, 1.0)
                                                : vec3(1.0, 0.78, 0.22);
  if (r < 1.25) {
    w = wisps(q);
    sum += own * (smoothstep(1.02, 0.55, r + 0.25 * w) * (0.06 + 1.7 * w) + 1.4 * exp(-square((r - 0.27) / 0.10)) * (0.4 + w) +
                  4.0 * exp(-square((r - 0.045) / 0.025)));
  }
  for (int i = 0; i < 5; i++) {
    vec3 at = 1.95 * normalize(vec3(cos(2.4 * float(i) + 0.5), 0.75 - 0.36 * float(i), sin(2.4 * float(i) + 0.5)));
    float s = length(P - at);
    if (s > 1.15) continue;
    if (w < 0.0) w = wisps(q);
    vec3 c = (i & 1) == 0 ? vec3(0.16, 0.36, 1.0) : vec3(0.36, 0.90, 0.22);
    sum += c * (smoothstep(0.98, 0.45, s + 0.25 * w) * (0.05 + 1.3 * w) + 3.0 * exp(-square(s / 0.05)));
  }
  return sum;
}

vec3 protonField(vec3 P) {  // the colour field runs in tubes from quark to quark, in a boiling sea
  const float WIDE = 0.075;
  vec3 a = quark(0), b = quark(1), c = quark(2), mid = 0.4 * (b + c);
  vec3 off = vec3(lineTo(P, a, mid), lineTo(P, b, mid), lineTo(P, c, mid)), g = exp(-off * off / (WIDE * WIDE));
  float w = wisps(P * 3.0 + 30.0 + vec3(0.0, 0.5 * seconds, 0.0));
  return (vec3(1.0, 0.16, 0.08) * g.x + vec3(0.10, 0.9, 0.25) * g.y + vec3(0.12, 0.30, 1.0) * g.z) * (0.8 + 2.0 * w) +
         vec3(0.34, 0.12, 0.62) * w * 0.7 * smoothstep(1.05, 0.70, length(P));
}

// what is too small to see at any depth is drawn as a point of light
vec3 points(vec3 from, vec3 d) {
  vec3 c = vec3(0.0);
  for (int i = 0; i < (scene == ATOM ? 1 : 3); i++) {
    vec3 v = (scene == ATOM ? vec3(0.0) : quark(i) / unit) - from;
    float along = dot(v, d);
    if (along <= 0.0) continue;
    float off = length(v - d * along) / along, r = scene == ATOM ? max(3.6e-5 / unit, 0.0030) : 0.010;
    vec3 tint = scene == ATOM ? vec3(1.0, 0.86, 0.62)
                : i == 0      ? vec3(1.0, 0.25, 0.15)
                : i == 1      ? vec3(0.25, 1.0, 0.35)
                              : vec3(0.3, 0.5, 1.0);
    c += tint * (4.0 * smoothstep(r, r * 0.6, off) + 1.2 * r * r / (off * off + 0.3 * r * r));
  }
  return c;
}

vec3 glowing(vec3 from, vec3 d) {  // gathered along the ray
  const int STEPS = 44;
  const float FAR = 2.6;
  float start = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715))));
  vec3 sum = vec3(0.0);
  for (int i = 0; i < STEPS; i++) {
    vec3 P = (from + d * (0.10 + (float(i) + start) * FAR / float(STEPS))) * unit;
    sum += scene == ATOM ? atomCloud(P) : protonField(P);
  }
  // seen from inside a cloud it is thin
  return sum * (scene == ATOM ? 1.15 * min(1.0, unit * 1.1) + 0.006 : 1.25 * min(1.0, unit * 1.2) + 0.05) / float(STEPS);
}

// ---- the ray
bool march(vec3 from, vec3 d, out float t, out vec3 n, out vec3 at, out Matter m) {
  t = 0.03;
  float far = kind == AIR && scene == LATTICE ? 6.0 : 12.0;
  for (int i = 0; i < 110 && t < far; i++) {
    at = from + d * t;
    m = solid(at);
    if (m.d < 0.0007 * t) {
      const vec2 e = vec2(1.0, -1.0);
      float h = 0.0011 * t;
      n = normalize(e.xyy * solid(at + e.xyy * h).d + e.yyx * solid(at + e.yyx * h).d + e.yxy * solid(at + e.yxy * h).d +
                    e.xxx * solid(at + e.xxx * h).d + 1e-9);
      if (dot(n, d) > 0.0) n = normalize(n - d * dot(n, d) * 1.02);
      return true;
    }
    t += m.d;
  }
  return false;
}

bool marchVoxels(vec3 from, vec3 d, out float t, out vec3 n, out vec3 middle, out Matter m) {
  vec3 inv = 1.0 / (abs(d) + 1e-7), way = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(d, vec3(0.0)));
  t = 0.45;
  n = -d;
  for (int i = 0; i < 90 && t < 14.0; i++) {
    vec3 p = from + d * t;
    float room = solid(p).d;
    if (room > 1.9 * voxel) {
      t += room - 0.95 * voxel;
      continue;
    }
    vec3 c = floor(p / voxel), next = t + ((c + 0.5 + 0.5 * way) * voxel - p) * way * inv;
    for (int k = 0; k < 14; k++) {
      middle = (c + 0.5) * voxel;
      m = solid(middle);
      if (m.d < 0.0) return true;
      if (m.d > 3.0 * voxel) break;
      t = min(next.x, min(next.y, next.z));
      vec3 side = next.x <= t ? vec3(1, 0, 0) : next.y <= t ? vec3(0, 1, 0) : vec3(0, 0, 1);
      c += side * way;
      next += side * voxel * inv;
      n = -side * way;
    }
    t += 0.001 * voxel;
  }
  return false;
}

float shadow(vec3 from, vec3 L) {
  float lit = 1.0, s = 0.02;
  for (int i = 0; i < 16 && s < 2.5 && lit > 0.02; i++) {
    float room = solid(from + L * s).d;
    lit = min(lit, 0.5 + 7.0 * room / s);
    s += clamp(room, 0.018, 0.4);
  }
  return smoothstep(0.0, 1.0, clamp(lit, 0.0, 1.0));
}

vec3 backdrop(vec3 d) {
  float up = 0.5 + 0.5 * d.y;
  if (scene >= NUCLEUS) return mix(vec3(0.004, 0.005, 0.012), vec3(0.016, 0.014, 0.034), up);
  if (scene == ATOM) return vec3(0.004, 0.007, 0.008);
  if (kind == PLANT)
    return scene == PROTEIN   ? mix(vec3(0.008, 0.016, 0.008), vec3(0.075, 0.120, 0.060), up * up)
           : scene == OUTSIDE ? mix(vec3(0.03, 0.045, 0.012), vec3(0.24, 0.32, 0.13), up)
                              : mix(vec3(0.020, 0.055, 0.004), vec3(0.170, 0.260, 0.055), up);
  if (kind == AIR) return mix(vec3(0.010, 0.018, 0.035), vec3(0.075, 0.130, 0.220), up);
  if (kind == LIQUID && scene == OUTSIDE) return mix(vec3(0.002, 0.020, 0.030), vec3(0.050, 0.200, 0.220), up);
  vec3 sky = kind == FROZEN || kind == LIQUID ? vec3(0.16, 0.27, 0.36)
             : kind == WOOD                   ? vec3(0.27, 0.20, 0.14)
                                              : vec3(0.22, 0.23, 0.26);
  return mix(sky * 0.12, sky, up * up);
}

vec3 lightOf(vec3 at, vec3 d, vec3 n, Matter m, vec3 back) {
  const vec3 L = normalize(vec3(0.45, 0.78, -0.42));
  float sun = max(dot(n, L), 0.0), open = 1.0;
  if (sun > 0.0) sun *= shadow(at + n * 0.012, L);
  for (int i = 1; i <= 3; i++) {
    float s = 0.035 * float(i * i);
    open -= 0.55 * max(s - solid(at + n * s).d, 0.0) / s / float(i);
  }
  open = clamp(open, 0.12, 1.0);
  // light that went in elsewhere and comes out here: the thinner it is towards the light, the more
  float thin = m.soft > 0.0 ? m.soft * smoothstep(-0.16, 0.10, solid(at + (L - n) * 0.09).d) : 0.0,
        rim = raised(1.0 - max(dot(n, -d), 0.0), 3.0);
  vec3 sky = mix(vec3(0.20, 0.17, 0.15), vec3(0.46, 0.55, 0.68), 0.5 + 0.5 * n.y), H = normalize(L - d);
  vec3 col = m.colour * (vec3(2.7, 2.45, 2.05) * sun + sky * open * 1.15);
  col += raised(m.colour, vec3(0.75)) * vec3(1.15, 1.10, 0.85) * thin * (0.35 + 0.65 * open) * 0.75;
  col += m.gloss * (0.55 * raised(max(dot(n, H), 0.0), 60.0) * sun * 3.0 + (0.04 + 0.5 * rim) * open * mix(back, sky, 0.5));
  return 0.52 * col;
}

vec3 look(int which, vec3 from, vec3 d) {
  scene = which;
  // the skin of wood and leaves is told in tenths of a millimetre, that of metal, ice and water in micrometres
  float u = scene != OUTSIDE || kind == STONE_ || kind == SAND_ ? UNIT[scene] : kind == WOOD || kind == PLANT ? 4.0 : 6.0;
  unit = scene >= UNKNOWN ? 1.0 : power10(u - depth);
  scroll = scene == UNKNOWN ? 2.0 * fract(depth * DECADE * 0.5) : 1.0 - fract(log2(unit));
  if (scene <= CLOSE)
    for (int k = 0; k < 5; k++) atOrigin[k] = roughness(vec2(0.0), floor(log2(unit)), k);

  vec3 back = backdrop(d);
  if (scene == ATOM || scene == NUCLEON) return back + glowing(from, d) + points(from, d);

  float t;
  vec3 n, at;
  Matter m;
  if (scene != FOAM) {
    if (!march(from, d, t, n, at, m)) return back;
    if (scene == NUCLEUS || scene == UNKNOWN) m.colour *= 1.3;
    bool liquid_ = scene == CELL || scene == STACKS || kind == AIR || kind == LIQUID && scene == OUTSIDE;
    return mix(back, lightOf(at, d, n, m, back), exp(-(liquid_ ? 0.42 : scene >= UNKNOWN ? 0.3 : 0.16) * max(t - 0.8, 0.0)));
  }
  // the voxels, each with its edges
  if (!marchVoxels(from, d, t, n, at, m)) return back;
  vec3 p = from + d * t, f = abs(fract(p / voxel + 1e-4) - 0.5) * (1.0 - abs(n));
  float edge = max(f.x, max(f.y, f.z)), groove = smoothstep(0.42, 0.49, edge),
        bevel = smoothstep(0.34, 0.42, edge) - smoothstep(0.42, 0.45, edge);
  float sun = max(dot(n, normalize(vec3(0.45, 0.78, -0.42))), 0.0),
        open = clamp(0.35 + 0.65 * solid(at + n * 2.0 * voxel).d / (2.0 * voxel), 0.15, 1.0);
  vec3 col = m.colour * (1.0 + 0.25 * bevel - 0.45 * groove) * (1.7 * sun + 0.45 * open) +
             m.colour * (m.gloss > 1.0 ? 1.6 : 0.10);
  return mix(back, col, exp(-0.29 * max(t - 1.0, 0.0)));
}

void main() {
  // the depth at which each scene takes over; a scene that does not exist in this matter has the same as the next. dive.h names
  // them by the same numbers
  float start[SCENES + 1] = float[](0.0, 5.3, 8.6, 8.6, 8.6, 8.6, 9.75, 13.75, 15.0, 17.6, 33.0, 99.0);
  if (kind == STONE_ || kind == SAND_) start[CLOSE] = 4.2;
  if (kind == LIQUID) start[CLOSE] = 6.4;
  if (kind == AIR) start[CLOSE] = start[CELL] = start[STACKS] = start[PROTEIN] = start[LATTICE] = 0.0;
  if (kind == WOOD) {
    start[CELL] = start[STACKS] = start[PROTEIN] = 7.6;
    start[LATTICE] = start[ATOM] = 9.65;
  }
  if (kind == PLANT) {
    start[CLOSE] = start[CELL] = 4.75;
    start[STACKS] = 6.35;
    start[PROTEIN] = 7.5;
    start[LATTICE] = start[ATOM] = 9.65;
  }
  int now = 0;
  while (depth >= start[now + 1]) now++;
  int then = now + 1;
  while (then < FOAM && start[then + 1] <= start[then]) then++;

  // a voxel is one Planck length: seen only where that is a good part of your distance
  voxel = exp2(LOG_PLANCK + depth * DECADE);
  eye = -pc.g.fwd;
  vec3 d = normalize(vD), from = eye;
  if (pc.g.wasP.w > 0.0) {  // while you hang still, frames add up: blur what is nearer or further than the point you look at
    vec2 h = hash3(ivec2(gl_FragCoord.xy), int(pc.g.jit.w) + 71).xy,
         lens = 0.022 * sqrt(h.x) * vec2(cos(6.2832 * h.y), sin(6.2832 * h.y));
    vec3 aim = eye + d / max(dot(d, pc.g.fwd), 0.2);
    from += pc.g.right * lens.x + pc.g.up * lens.y;
    d = normalize(aim - from);
  }

  const float FADE = 0.28;
  float left = start[now + 1] - depth, here = smoothstep(0.0, FADE, left);
  vec3 col = vec3(0.0);
  [[dont_unroll]] for (int i = 0; i < (here < 1.0 ? 2 : 1); i++)
    col += (i == 0 ? here : 1.0 - here) * look(i == 0 ? now : then, from, d);

  vec2 q = gl_FragCoord.xy / pc.g.res.xy - 0.5;
  col *= 1.0 - 1.1 * dot(q, q);
  col = col * (2.51 * col + 0.03) / (col * (2.43 * col + 0.59) + 0.14);
  col = raised(clamp(col, 0.0, 1.0), vec3(1.0 / 2.2));
  o = vec4(col + (hash3(ivec2(gl_FragCoord.xy), 5) - 0.5) / 255.0, 1.0);  // the last term hides colour steps
}
