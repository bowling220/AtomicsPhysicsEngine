#version 460
#extension GL_GOOGLE_include_directive : require
// The dive: into a thing you point at, from grains and fibres past atoms and nuclei down to the Planck length, in voxels all the way.
//
// Nothing of it is stored. A voxel is there or not by a formula, asked only where a ray passes. Its edge is always a whole power of
// two times the Planck length, chosen so that it covers a dozen pixels or so. While you shrink, every voxel splits into eight, a
// hundred times over, until an edge is one Planck length and there is nothing left to split.
//
// Lengths are in units of your distance from the point you dive at, which is the origin. That keeps every number near 1 at any
// depth; metres appear only as powers of ten (`depth`) and are never written out.
#include "view.glsl"
#include "bodies.glsl"
layout(location = 0) in vec3 vD;
layout(location = 0) out vec4 o;

const float LOG_PLANCK = -115.569;     // log2 of 1.616e-35 m
const float DECADE = 3.3219281;        // log2 of 10
const int STONE_ = 0, METAL = 1, WOOD = 2, FROZEN = 3;   // what you dive into; as in dive.h
const int SURFACE = 0, FRACTURE = 1, LATTICE = 2, ATOM = 3, NUCLEUS = 4, NUCLEON = 5, UNKNOWN = 6, FOAM = 7;

float depth = pc.t;                    // you are 10^-depth metres away
int kind = pc.k == 4u ? STONE_ : pc.k == 5u ? FROZEN : int(pc.k);
bool loose = pc.k == 4u;               // sand and soil: stone, but in round grains
bool liquid = pc.k == 5u;              // water: ice whose molecules have let go of each other
int scene;                             // which of the eight the functions below describe
float voxel;                           // edge of a voxel
float unit;                            // your distance in the scene's own unit: mm, micrometres, Angstrom or femtometres
float scroll;                          // for shapes that look alike at every size: how far on the way to the next power
float atOrigin[5];                     // heights of the rough surface at the origin, so that it runs through there

float power10(float x) { return exp2(x * DECADE); }

vec3 cellNoise(ivec3 c, int seed) { return vec3(pcg(uvec3(c + 40000 + seed * 977)) >> 8u) / 16777216.0; }

float ball(vec3 p, float r) { return length(p) - r; }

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

// ---- the scenes: how far to the nearest solid, and what it is
struct Matter {
  float d;       // below 0: solid
  vec3 colour;
  float shine;   // light of its own
};

// a broken surface that looks alike at every size: five sizes of noise, the largest fading out while a smaller one fades in
float roughness(vec2 at, float level, int k) {
  float wide = exp2(level + 1.0 - float(k)), fade = k == 0 ? 1.0 - scroll : k == 4 ? scroll : 1.0;
  vec2 stretch = kind == WOOD ? vec2(0.12, 1.0) : kind == METAL && scene == SURFACE ? vec2(0.03, 1.6) : vec2(1.0);
  float seed = 37.0 * (level - float(k));
  vec2 q = at * stretch / wide + vec2(seed, 91.0 - seed);
  if (liquid) return wide * 0.05 * fade * vnoise(q + pc.dt * vec2(0.5, 0.3));
  float n = vnoise(q);
  if (kind == METAL) return wide * 0.45 * n * n * fade;
  if (kind == WOOD) return wide * 0.30 * n * fade;
  float shell = 1.0 - abs(2.0 * vnoise(q * 0.7 + 17.0) - 1.0);   // glassy things break in shells with sharp rims
  return wide * (0.20 * n + 0.26 * shell * shell) * fade;
}

Matter rough(vec3 p) {
  float level = floor(log2(unit)), y = 0.0;
  vec3 P = p * unit;
  for (int k = 0; k < 5; k++) y += roughness(P.xz, level, k) - atOrigin[k];
  vec3 c = kind == METAL  ? vec3(0.30, 0.315, 0.335)
           : kind == WOOD ? vec3(0.50, 0.33, 0.18)
           : kind == FROZEN  ? vec3(0.24, 0.42, 0.53)
                          : vec3(0.50, 0.43, 0.37);
  return Matter((P.y - y) / unit * 0.50, c, kind == FROZEN ? 0.10 : 0.0);
}

Matter sandGrains(vec3 p) {  // unit: millimetres. Rounded by the sea, lying loose on each other
  const float CELL = 0.46;
  vec3 P = p * unit, of = vec3(0.5);
  if (P.y > 0.50) return Matter((P.y - 0.36) / unit, of, 0.0);
  ivec3 b = ivec3(floor(P / CELL - 0.5));
  float best = 9.0;
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    if (c.y > -1) continue;
    vec3 h = cellNoise(c, 3), v = P - (vec3(c) + 0.5 + (h - 0.5) * 0.5) * CELL;
    float d = length(v * (0.82 + 0.36 * h.zxy)) - CELL * (0.42 + 0.20 * h.y);
    if (d < best) {
      best = d;
      of = h;
    }
  }
  vec3 c = of.z < 0.62   ? mix(vec3(0.62, 0.50, 0.34), vec3(0.66, 0.60, 0.50), of.x)
           : of.z < 0.80 ? vec3(0.52, 0.29, 0.17)
           : of.z < 0.92 ? vec3(0.68, 0.66, 0.62)
                         : vec3(0.08, 0.075, 0.07);
  return Matter(min(best, 0.20) * 0.75 / unit, c * (0.8 + 0.4 * of.y), 0.0);
}

Matter molecules(vec3 p) {  // unit: Angstrom. Water: one oxygen, two hydrogens, near its neighbours but tied to none
  const float CELL = 3.1;
  vec3 P = p * unit;
  if (P.y > 3.0) return Matter((P.y - 2.0) / unit, vec3(0.5), 0.0);
  ivec3 b = ivec3(floor(P / CELL - 0.5));
  float oxygen = 9.0, hydrogen = 9.0;
  for (int k = 0; k < 8; k++) {
    ivec3 c = b + ivec3(k & 1, k >> 1 & 1, k >> 2);
    if (c.y > -1) continue;
    vec3 h = cellNoise(c, 11), g = cellNoise(c, 12), swing = sin(pc.dt * (0.8 + g) + 6.28 * h);
    vec3 v = P - (vec3(c) + 0.5 + 0.35 * (h - 0.5) + 0.10 * swing) * CELL;
    vec3 u = normalize(g - 0.5 + 0.25 * swing.zxy + 0.01), w = normalize(cross(u, h - 0.5 + 0.02));
    oxygen = min(oxygen, ball(v, 1.05));
    hydrogen = min(hydrogen, min(ball(v - (0.59 * u + 0.76 * w), 0.62), ball(v - (0.59 * u - 0.76 * w), 0.62)));
  }
  bool o_ = oxygen < hydrogen;
  return Matter(min(min(oxygen, hydrogen), 1.0) * 0.9 / unit, o_ ? vec3(0.72, 0.11, 0.09) : vec3(0.80, 0.83, 0.88), 0.0);
}

Matter grains(vec3 p) {  // unit: millimetres. Grains of quartz, feldspar and mica grown into each other, each broken off its own way
  const float CELL = 0.56;
  vec3 P = p * unit;
  if (P.y > 0.45) return Matter((P.y - 0.30) / unit, vec3(0.5), 0.0);
  // whose grain this is: the nearest middle; and how far the next one is. Seen from above the grains are a flat pattern, so nine
  // middles are enough; the lean makes their sides slant
  vec2 q = P.xz + P.y * vec2(0.45, -0.3), middle = vec2(0.0);
  ivec2 b = ivec2(floor(q / CELL));
  float first = 9.0, second = 9.0;
  vec3 of = vec3(0.5);
  for (int k = 0; k < 9; k++) {
    ivec2 c = b + ivec2(k % 3, k / 3) - 1;
    vec3 h = hash3(c, 3);
    vec2 at = (vec2(c) + 0.1 + 0.8 * h.xy) * CELL;
    float d = length(q - at);
    if (d < first) {
      second = first;
      first = d;
      middle = at;
      of = h.zxy;
    } else second = min(second, d);
  }
  vec3 tilt = normalize(vec3(of.x - 0.5, 0.75, of.y - 0.5));   // the plane it broke along
  float top = dot(P - vec3(middle.x, 0.16 * (of.z - 0.5), middle.y), tilt), seam = 0.035 - 0.5 * (second - first);
  float d = max(top, seam);
  vec3 c = of.z < 0.55 ? vec3(0.62, 0.59, 0.55) : of.z < 0.85 ? vec3(0.66, 0.38, 0.28) : vec3(0.07, 0.065, 0.06);
  float stripe = of.z < 0.55 ? 0.0 : step(0.5, fract(dot(P, normalize(of - 0.4)) * 14.0));   // feldspar and mica cleave in sheets
  return Matter(clamp(d, -0.2, 0.2) * 0.7 / unit, c * (0.70 + 0.45 * of.x - 0.16 * stripe), 0.0);
}

Matter fibres(vec3 p) {  // unit: 0.1 mm. Wood is tubes: the empty cells of what grew
  const float WIDE = 0.36, HIGH = WIDE * 0.87;
  vec3 P = p * unit;
  P.yz += 0.05 * sin(P.x * vec2(0.9, 1.3));
  float row = floor(P.y / HIGH);
  vec2 q = vec2(P.z / WIDE + 0.5 * mod(row, 2.0), P.y / HIGH), id = floor(q), f = (fract(q) - 0.5) * vec2(WIDE, HIGH);
  vec3 h = hash3(ivec2(id), 7);
  float tube = abs(length(f) - WIDE * 0.41) - WIDE * (0.06 + 0.035 * h.x), end = abs(P.x + 1.3) - 1.7 - 0.9 * (h.y - 0.35);
  float d = max(max(tube, P.y - 0.06 - 0.22 * step(0.0, P.x + 3.4) * h.x), end);
  return Matter(min(d, WIDE * 0.35) * 0.8 / unit, mix(vec3(0.56, 0.37, 0.20), vec3(0.72, 0.53, 0.33), h.z), 0.0);
}

Matter lattice(vec3 p) {  // unit: Angstrom. One atom sits at the origin
  const vec3 OXYGEN = vec3(0.80, 0.12, 0.09), HYDROGEN = vec3(0.86, 0.88, 0.92);
  float edge = kind == METAL ? 4.05 : kind == FROZEN ? 4.5 : 4.2, high = 0.0, small = 9.0;
  vec3 colour = kind == METAL  ? vec3(0.36, 0.40, 0.48)
                : kind == WOOD ? vec3(0.13, 0.13, 0.15)
                : kind == FROZEN  ? OXYGEN
                               : vec3(0.80, 0.62, 0.38);
  vec3 P = p * unit, c = round(P / edge);
  if (P.y > 2.2) return Matter((P.y - 1.4) / unit, colour, 0.0);
  c.y = min(c.y, 0.0);
  float big = ball(P - c * edge, kind == METAL ? 1.43 : kind == FROZEN ? 0.95 : 1.05);
  for (int k = 0; k < 3; k++) {  // between them: more of the same in a metal, else the other kind of atom and the bonds
    vec3 s = vec3(kind == METAL ? 0.5 : 0.0);
    s[k] = 0.5 - s[k];
    vec3 m = round(P / edge - s) + s;
    if (m.y > 0.01) m.y -= 1.0;
    float d = ball(P - m * edge, kind == METAL ? 1.43 : kind == STONE_ ? 0.80 : 0.55);
    if (kind == METAL) big = min(big, d);
    else {
      vec3 bond = P - c * edge;
      bond[k] = 0.0;
      small = min(small, min(d, max(length(bond) - 0.20, P.y - 0.3)));
    }
  }
  return Matter(min(min(big, small), 1.2) / unit, big < small ? colour : kind == WOOD || kind == FROZEN ? HYDROGEN : OXYGEN, 0.0);
}

Matter nucleus(vec3 p) {  // unit: femtometres. One nucleon in the middle, nine round it, the rest outside
  vec3 P = p * unit;
  int n = kind == METAL ? 27 : kind == WOOD ? 12 : kind == FROZEN ? 16 : 28, is = 0;   // aluminium, carbon, oxygen, silicon
  float outside = length(P) - 3.9, best = 9.0;
  if (outside > 0.6) return Matter(outside / unit, vec3(0.5), 0.0);
  for (int i = 0; i < n; i++) {
    bool inner = i <= 9;
    float k = float(inner ? i - 1 : i - 10), many = float(inner ? 9 : n - 10), z = 1.0 - (2.0 * k + 1.0) / many, a = 2.39996 * k;
    vec3 c = i == 0 ? vec3(0.0)
                    : (inner ? 1.55 : 2.85) * vec3(sqrt(max(1.0 - z * z, 0.0)) * cos(a), z, sqrt(max(1.0 - z * z, 0.0)) * sin(a)) +
                          0.10 * sin(pc.dt * vec3(5.0, 6.1, 4.3) + float(i));
    float d = ball(P - c, 0.86);
    if (d < best) {
      best = d;
      is = i;
    }
  }
  return Matter(best / unit, (is & 1) == 1 ? vec3(0.86, 0.17, 0.10) : vec3(0.20, 0.34, 0.72), 0.10);
}

Matter unknown(vec3 p) {  // cubes within cubes: sixteen powers of ten of which nobody knows anything
  float best = 9.0;
  int is = 0;
  for (int j = -3; j < 3; j++) {
    float s = exp2(2.0 * float(j) + scroll), a = 0.35 * (float(j) - floor(depth * DECADE * 0.5)) + 0.03 * pc.dt;
    vec3 q = p;
    q.xz = mat2(cos(a), sin(a), -sin(a), cos(a)) * q.xz;
    float d = cubeEdges(q, 0.55 * s, 0.020 * s);
    if (d < best) {
      best = d;
      is = j;
    }
  }
  float tint = 0.5 + 0.5 * sin(1.9 * (float(is) - floor(depth * DECADE * 0.5)));
  return Matter(best * 0.95, mix(vec3(0.10, 0.12, 0.30), vec3(0.34, 0.10, 0.42), tint), 0.25);
}

Matter foam(vec3 p) {  // space itself, if it has a grain: voxels that come and go
  ivec3 cell = ivec3(floor(p / voxel));
  vec3 c = vec3(cell) + 0.5;
  float t = pc.dt * 0.35;
  float n = 0.65 * n3(c * 0.17 + vec3(50.0, 50.0 + t, 50.0)) + 0.35 * n3(c * 0.45 + 90.0 - vec3(t, 0.0, t));
  vec3 h = cellNoise(cell, int(floor(pc.dt * 5.0 + 9.0 * cellNoise(cell, 1).x)));
  bool on = n > 0.545 && h.x > 0.16 && length(c * voxel) < 9.0;
  vec3 hue = 0.5 + 0.5 * cos(6.2832 * (n * 2.6 + vec3(0.0, 0.33, 0.67)));
  return Matter(on ? -0.5 * voxel : max(0.55, (0.52 - n) * 7.0) * voxel, mix(vec3(0.16, 0.20, 0.42), hue, 0.55),
                h.y > 0.93 ? 1.6 : 0.12);
}

Matter solid(vec3 p) {
  switch (scene) {
    case SURFACE: return loose ? sandGrains(p) : kind == STONE_ ? grains(p) : kind == WOOD ? fibres(p) : rough(p);
    case FRACTURE: return rough(p);
    case LATTICE: return liquid ? molecules(p) : lattice(p);
    case NUCLEUS: return nucleus(p);
    case UNKNOWN: return unknown(p);
    case FOAM: return foam(p);
  }
  return Matter(9.0, vec3(0.0), 0.0);
}

// ---- clouds of chance: where electrons may be, and the fields inside a proton. Light, not matter
vec3 quark(int i) {
  if (i == 0) return vec3(0.0);
  return (i == 1 ? vec3(0.55, 0.20, -0.25) : vec3(-0.35, 0.40, 0.45)) + 0.09 * sin(pc.dt * (vec3(1.7, 2.3, 1.9) + float(i)) + float(i));
}

vec3 atomCloud(vec3 P, vec3 p) {  // three shells of silicon-like orbitals, unit: Angstrom
  float r = length(P);
  vec3 u = P / max(r, 1e-6);
  vec3 c = vec3(0.16, 0.42, 1.00) * exp(-pow((r - 0.95) / 0.32, 2.0)) * (0.35 + 1.3 * pow(abs(u.y * u.x + 0.6 * u.z), 1.2));
  c += vec3(0.32, 0.85, 0.80) * exp(-pow((r - 0.27) / 0.09, 2.0)) * (0.8 + 1.9 * u.y * u.y);
  c += vec3(0.75, 0.65, 1.00) * exp(-pow((r - 0.045) / 0.020, 2.0)) * 3.0;
  float grain = smoothstep(0.38, 0.72, n3(p * 4.0 + 20.0)) + 0.25;   // more likely here, less there
  return 0.55 * c * grain / max(1.0, unit);
}

vec3 protonField(vec3 P, vec3 p) {  // the colour field runs in tubes from quark to quark
  const float WIDE = 0.085;
  vec3 a = quark(0), b = quark(1), c = quark(2), mid = 0.4 * (b + c);
  vec3 off = vec3(lineTo(P, a, mid), lineTo(P, b, mid), lineTo(P, c, mid)), g = exp(-off * off / (WIDE * WIDE));
  float sea = n3(p * 3.0 + vec3(20.0, 20.0 + pc.dt * 0.9, 20.0)) * n3(p * 7.0 + 40.0 - pc.dt * 0.7);
  return (vec3(1.0, 0.16, 0.08) * g.x + vec3(0.10, 0.9, 0.25) * g.y + vec3(0.12, 0.30, 1.0) * g.z) * 2.0 * min(1.0, unit * 3.0) +
         vec3(0.55, 0.22, 0.60) * smoothstep(0.30, 0.62, sea) * 1.6 * smoothstep(1.05, 0.70, length(P));
}

// what is too small to see at any depth is drawn as a point of light
vec3 points(vec3 eye, vec3 d) {
  vec3 c = vec3(0.0);
  for (int i = 0; i < (scene == ATOM ? 1 : 3); i++) {
    vec3 v = (scene == ATOM ? vec3(0.0) : quark(i) / unit) - eye;
    float along = dot(v, d);
    if (along <= 0.0) continue;
    float off = length(v - d * along) / along, r = scene == ATOM ? max(3.6e-5 / unit, 0.0035) : 0.012;
    vec3 tint = scene == ATOM ? vec3(1.0, 0.72, 0.42) : i == 0 ? vec3(1.0, 0.25, 0.15) : i == 1 ? vec3(0.25, 1.0, 0.35) : vec3(0.3, 0.5, 1.0);
    c += tint * (4.0 * smoothstep(r, r * 0.6, off) + 0.9 * r * r / (off * off + 0.3 * r * r));
  }
  return c;
}

vec3 glowing(vec3 eye, vec3 d) {  // gathered along the ray, block by block
  const int STEPS = 72;
  const float FAR = 2.4;
  float block = 2.0 * voxel, from = hash3(ivec2(gl_FragCoord.xy), int(pc.g.jit.w)).x;
  vec3 sum = vec3(0.0);
  for (int i = 0; i < STEPS; i++) {
    vec3 at = (eye + d * (float(i) + from) * FAR / float(STEPS)) / block, c = (floor(at) + 0.5) * block, f = abs(fract(at) - 0.5);
    float blink = 0.55 + 0.9 * cellNoise(ivec3(floor(at)), int(pc.dt * 7.0)).x, rim = smoothstep(0.40, 0.48, max(f.x, max(f.y, f.z)));
    sum += (scene == ATOM ? atomCloud(c * unit, c) : protonField(c * unit, c)) * blink * (0.75 + 0.8 * rim);
  }
  return (scene == ATOM ? 1.1 : 1.5) * sum / float(STEPS);
}

// ---- the ray: strides through empty space by the distance formula, and goes voxel by voxel once something is near
bool march(vec3 eye, vec3 d, out float t, out vec3 n, out vec3 middle, out Matter m) {
  vec3 inv = 1.0 / (abs(d) + 1e-7), way = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(d, vec3(0.0)));
  t = scene == FOAM ? 0.45 : 0.02;
  n = -d;
  for (int i = 0; i < 90 && t < 14.0; i++) {
    vec3 p = eye + d * t;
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
  float lit = 1.0, s = 1.6 * voxel;
  for (int i = 0; i < 18 && s < 3.0 && lit > 0.02; i++) {
    float room = solid(from + L * s).d;
    lit *= smoothstep(-0.5 * voxel, 0.7 * voxel + 0.02 * s, room);
    s += max(room, 0.9 * voxel);
  }
  return lit;
}

vec3 backdrop(vec3 d) {
  float up = 0.5 + 0.5 * d.y;
  if (scene <= LATTICE) return mix(vec3(0.030, 0.034, 0.042), kind == FROZEN ? vec3(0.16, 0.27, 0.36) : vec3(0.20, 0.23, 0.28), up * up);
  return mix(vec3(0.004, 0.005, 0.012), vec3(0.016, 0.014, 0.034), up);
}

vec3 look(int which, vec3 eye, vec3 d) {
  const float UNIT[8] = float[](3.0, 6.0, 10.0, 10.0, 15.0, 15.0, 0.0, 0.0);   // the unit of each scene: 10^-this metres
  scene = which;
  unit = power10((scene != SURFACE || kind == STONE_ ? UNIT[scene] : kind == WOOD ? 4.0 : 6.0) - depth);
  scroll = scene == UNKNOWN ? 2.0 * fract(depth * DECADE * 0.5) : 1.0 - fract(log2(unit));
  if (scene <= FRACTURE)
    for (int k = 0; k < 5; k++) atOrigin[k] = roughness(vec2(0.0), floor(log2(unit)), k);

  vec3 back = backdrop(d);
  if (scene == ATOM || scene == NUCLEON) return back + glowing(eye, d) + points(eye, d);

  float t;
  vec3 n, c;
  Matter m;
  if (!march(eye, d, t, n, c, m)) return back;
  vec3 p = eye + d * t, L = normalize(vec3(0.45, 0.78, -0.42)), h = cellNoise(ivec3(floor(c / voxel)), 5);
  vec3 f = abs(fract(p / voxel + 1e-4) - 0.5) * (1.0 - abs(n));
  // seen: whether a voxel is large enough on the screen to show its edges
  float edge = max(f.x, max(f.y, f.z)), seen = clamp(voxel * pc.g.res.x * pc.g.fx * 0.06 / t - 0.5, 0.0, 1.0);
  float open = clamp(0.35 + 0.65 * solid(c + n * 2.0 * voxel).d / (2.0 * voxel), 0.15, 1.0) *
               clamp(0.45 + 0.55 * solid(c + n * 6.0 * voxel).d / (6.0 * voxel), 0.25, 1.0);
  float sun = max(dot(n, L), 0.0);
  if (sun > 0.0) sun *= shadow(c + n * voxel, L);

  float groove = smoothstep(0.42, 0.49, edge), bevel = smoothstep(0.34, 0.42, edge) - smoothstep(0.42, 0.45, edge);
  vec3 alb = m.colour * (0.86 + 0.28 * h.x) * (1.0 + seen * (0.25 * bevel - 0.40 * groove));
  vec3 sky = mix(vec3(0.16, 0.14, 0.13), vec3(0.42, 0.52, 0.68), 0.5 + 0.5 * n.y);
  float gloss = kind == METAL && scene <= LATTICE || kind == FROZEN && scene < LATTICE ? 0.9 : 0.12;
  vec3 col = alb * (vec3(2.05, 1.88, 1.60) * sun + 0.8 * sky * open) + m.colour * m.shine +
             gloss * pow(max(dot(normalize(L - d), n), 0.0), 24.0) * sun;
  return mix(back, col, exp(-(scene >= UNKNOWN ? 0.29 : 0.16) * max(t - 1.0, 0.0)));
}

void main() {
  // the depth at which each scene takes over; dive.h names them by the same numbers
  float start[9] = float[](0.0, kind == STONE_ ? 4.2 : 5.3, 8.75, 9.95, 13.75, 15.0, 17.6, 33.0, 99.0);
  int now = 0;
  while (depth > start[now + 1]) now++;

  // the voxel: 0.022 of your distance (2^-5.5), rounded down to a power of two times the Planck length
  voxel = exp2(max(0.0, floor(-5.5 - LOG_PLANCK - depth * DECADE)) + LOG_PLANCK + depth * DECADE);
  vec3 d = normalize(vD), eye = -pc.g.fwd, col = look(now, eye, d);
  const float FADE = 0.22;
  float left = start[now + 1] - depth;
  if (left < FADE) col = mix(look(now + 1, eye, d), col, smoothstep(0.0, FADE, left));

  vec2 q = gl_FragCoord.xy / pc.g.res.xy - 0.5;
  col *= 1.0 - 0.9 * dot(q, q);
  col = col * (2.51 * col + 0.03) / (col * (2.43 * col + 0.59) + 0.14);
  col = pow(clamp(col, 0.0, 1.0), vec3(1.0 / 2.2));
  o = vec4(col + (hash3(ivec2(gl_FragCoord.xy), 5) - 0.5) / 255.0, 1.0);   // the last term hides colour steps
}
