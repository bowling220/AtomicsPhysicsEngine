// What survival mode puts on the land: broken concrete, drums, crates, a tent, a pack, a rifle, sticks and the pieces you build
// with. Like the props (props.glsl) each is one formula and there is no mesh. Metres, the middle of the footprint on the ground
// is 0, y up, the front towards z, walls are wide along x. Include after shade.glsl and props.glsl: n3, hash3, boxTo, rodTo and
// turned come from there.
const int GEAR_WALL = 0, GEAR_RUBBLE = 1, GEAR_DRUM = 2, GEAR_CRATE = 3, GEAR_TENT = 4, GEAR_PACK = 5, GEAR_RIFLE = 6,
          GEAR_STICK = 7, GEAR_LOGWALL = 8, GEAR_FLOOR = 9, GEAR_ROOF = 10, GEAR_DOOR = 11;

// what a part is made of
const int GEAR_CONCRETE = 0, GEAR_RUST = 1, GEAR_PAINT = 2, GEAR_BOARD = 3, GEAR_CANVAS = 4, GEAR_ROPE = 5, GEAR_CLOTH = 6,
          GEAR_STRAP = 7, GEAR_STEEL = 8, GEAR_STOCK = 9, GEAR_BARK = 10, GEAR_SPLIT = 11, GEAR_STRAW = 12, GEAR_MUD = 13,
          GEAR_ENDGRAIN = 14, GEAR_IRON = 15;

#ifndef GEAR_BOXES  // gear.vert wants only the sizes of the boxes
int gearPart;  // what the nearest part is made of
float gearNear;

void gearAdd(float d, int made) {
  if (d < gearNear) {
    gearNear = d;
    gearPart = made;
  }
}

#endif

// half the size of the box round it; the box stands on the ground
vec3 gearHalf(int kind) {
  if (kind == GEAR_WALL) return vec3(1.62, 1.55, 0.42);
  if (kind == GEAR_RUBBLE) return vec3(1.6, 0.52, 1.35);
  if (kind == GEAR_DRUM) return vec3(0.34, 0.47, 0.34);
  if (kind == GEAR_CRATE) return vec3(0.43, 0.43, 0.43);
  if (kind == GEAR_TENT) return vec3(1.25, 0.68, 1.75);
  if (kind == GEAR_PACK) return vec3(0.30, 0.36, 0.28);
  if (kind == GEAR_RIFLE) return vec3(0.62, 0.06, 0.14);
  if (kind == GEAR_STICK) return vec3(0.68, 0.08, 0.28);
  if (kind == GEAR_LOGWALL) return vec3(1.52, 1.27, 0.14);
  if (kind == GEAR_FLOOR) return vec3(1.52, 0.11, 1.52);
  if (kind == GEAR_ROOF) return vec3(1.66, 0.68, 1.72);
  return vec3(1.52, 1.27, 0.17);
}

#ifndef GEAR_BOXES
// numbers that stay the same all over one instance
vec3 gearRand(float seed, int i) { return hash3(ivec2(i, int(fract(seed * 0.1031) * 8191.0)), 1301); }

// ---- concrete

// hairline breaks: 1 in the middle of one
float gearCrack(vec3 p, float seed) {
  vec3 w = p + 0.09 * n3(p * 7.0 + seed);
  float line = abs(n3(w * vec3(1.9, 1.1, 1.9) + seed * 3.1) - 0.5);
  return (1.0 - smoothstep(0.004, 0.014, line)) * smoothstep(0.42, 0.60, n3(p * 0.9 + seed + 4.0));
}

// a bar that leaves the concrete at a, bends at b and ends at c
float gearBar(vec3 p, vec3 a, vec3 b, vec3 c) { return min(rodTo(p, a, b, 0.011), rodTo(p, b, c, 0.011)); }

float gearWallTop(float x, float z, float seed) {
  float side = gearRand(seed, 1).x < 0.5 ? -1.0 : 1.0;
  return 2.52 - 0.8 * max(n3(vec3(x * 1.1, seed, 0.5)) - 0.35, 0.0) - 0.45 * smoothstep(0.3, 1.5, side * x) +
         0.20 * (n3(vec3(x * 4.3, seed + 7.0, z * 9.0)) - 0.5);
}

void gearWall(vec3 p, float seed) {
  float d = boxTo(p - vec3(0.0, 1.30, 0.0), vec3(1.50, 1.30, 0.125), 0.012);
  if (p.y > 1.2) d = max(d, (p.y - gearWallTop(p.x, p.z, seed)) * 0.45);
  // corners and edges knocked off
  if (abs(p.x) > 1.1) {
    [[dont_unroll]] for (int i = 0; i < 5; i++) {
      vec3 r = gearRand(seed, 10 + i);
      vec3 c = vec3(i < 3 ? 1.52 : -1.52, i == 0 || i == 3 ? 0.0 : 0.5 + 1.6 * r.x, r.y < 0.5 ? -0.14 : 0.14);
      d = max(d, 0.1 + 0.16 * r.z - length(p - c) + 0.05 * (n3(p * 11.0) - 0.5));
    }
  }
  if (d < 0.025) d += 0.012 * gearCrack(p, seed) + 0.008 * (n3(p * 17.0 + seed) - 0.5);
  gearAdd(d * 0.9, GEAR_CONCRETE);
  // moss cushions at the foot
  if (p.y < 0.3 && abs(p.z) < 0.34) {
    float z = abs(p.z) - 0.11;
    float m = length(vec2(z, p.y)) - 0.05 - 0.13 * max(n3(p * 4.0 + seed) - 0.35, 0.0) - 0.04 * n3(p * 19.0);
    gearAdd(max(m, abs(p.x) - 1.45) * 0.6, GEAR_CONCRETE);
  }
  // rusty bars out of the broken top
  if (p.y > 1.45 && abs(p.z) < 0.36) {
    [[dont_unroll]] for (int i = 0; i < 6; i++) {
      vec3 r = gearRand(seed, 20 + i), s = gearRand(seed, 30 + i);
      float x = -1.3 + 0.52 * float(i) + 0.2 * (r.x - 0.5);
      if (abs(p.x - x) > 0.24) continue;
      float z = i % 2 == 0 ? 0.05 : -0.05;
      vec3 a = vec3(x, gearWallTop(x, z, seed) - 0.25, z);
      vec3 b = a + vec3(0.12 * (r.y - 0.5), 0.30 + 0.16 * r.z, 0.06 * (s.x - 0.5));
      vec3 c = b + vec3(0.28 * (s.y - 0.5), 0.02 + 0.16 * s.z, 0.45 * (r.x - 0.5));
      c.y = min(c.y, 3.02);
      gearAdd(gearBar(p, a, b, c), GEAR_RUST);
    }
  }
}

void gearRubble(vec3 p, float seed) {
  // the big slab, one end resting on the heap
  vec3 q = p - vec3(-0.15, 0.36, -0.1);
  q.xz = turned(q.xz, 0.5 * (gearRand(seed, 2).x - 0.5));
  q.xy = turned(q.xy, 0.30);
  float d = boxTo(q, vec3(0.95, 0.09, 0.66), 0.015);
  d = max(d, (dot(q.xz, vec2(0.75, 0.66)) - 0.85 + 0.14 * (n3(q * 6.0 + seed) - 0.5)) * 0.7);
  if (d < 0.05) d += 0.012 * gearCrack(q, seed) + 0.01 * (n3(p * 15.0) - 0.5);
  gearAdd(d * 0.9, GEAR_CONCRETE);
  [[dont_unroll]] for (int i = 0; i < 11; i++) {
    vec3 r = gearRand(seed, 40 + i), s = gearRand(seed, 60 + i);
    float a = 0.571 * float(i) + r.x, out_ = 0.30 + 0.80 * r.y, size = 0.11 + 0.18 * s.x * s.x;
    vec3 c = vec3(out_ * cos(a) * 1.1, size * 0.55 + 0.06 * (1.2 - out_), out_ * sin(a) * 0.95), u = p - c;
    float far = length(u) - size * 1.8;
    if (far > 0.05) {
      gearAdd(far, GEAR_CONCRETE);
      continue;
    }
    u.xz = turned(u.xz, 6.28 * s.y);
    u.xy = turned(u.xy, 1.2 * (s.z - 0.5));
    float k = boxTo(u, size * vec3(1.0, 0.45 + 0.3 * r.z, 0.75), 0.012);
    k = max(k, dot(u, normalize(r - 0.5)) - size * 0.55);
    k += 0.02 * (n3(p * 13.0 + float(i)) - 0.5);
    gearAdd(k * 0.85, GEAR_CONCRETE);
  }
  // a second slab stands leaning on the heap, and broken blocks are piled under them
  vec3 m = p - vec3(0.45, 0.42, 0.30);
  m.xz = turned(m.xz, 0.6 + gearRand(seed, 5).x);
  m.xy = turned(m.xy, -0.95);
  float lean = boxTo(m, vec3(0.50, 0.075, 0.36), 0.012);
  lean = max(lean, (dot(m.xz, vec2(-0.6, 0.8)) - 0.36 + 0.16 * (n3(m * 7.0 + seed) - 0.5)) * 0.7);
  if (lean < 0.05) lean += 0.012 * gearCrack(m, seed) + 0.014 * (n3(p * 14.0) - 0.5);
  gearAdd(lean * 0.9, GEAR_CONCRETE);
  [[dont_unroll]] for (int i = 0; i < 4; i++) {
    vec3 r = gearRand(seed, 70 + i);
    vec3 u = p - vec3(-0.42 + 0.27 * float(i), 0.16 + 0.10 * r.x + (i == 1 ? 0.30 : 0.0), 0.34 * (r.y - 0.5) - 0.05);
    float far = length(u) - 0.34;
    if (far > 0.05) {
      gearAdd(far, GEAR_CONCRETE);
      continue;
    }
    u.xz = turned(u.xz, 6.28 * r.z);
    u.xy = turned(u.xy, 1.1 * (r.x - 0.5));
    float k = boxTo(u, vec3(0.20, 0.11 + 0.05 * r.y, 0.15), 0.010);
    k = max(k, dot(u, normalize(r - 0.5)) - 0.13);
    if (k < 0.04) k += 0.030 * (n3(p * 10.0 + float(i)) - 0.5) + 0.008 * (n3(p * 41.0) - 0.5);
    gearAdd(k * 0.8, GEAR_CONCRETE);
  }
  // grit between the pieces
  float g = p.y - 0.09 * (1.0 - smoothstep(0.5, 1.2, length(p.xz))) - 0.06 * (n3(p * 9.0 + seed) - 0.5) + 0.03;
  gearAdd(max(g * 0.7, length(p.xz) - 1.2), GEAR_CONCRETE);
  gearAdd(gearBar(p, vec3(0.6, 0.30, 0.1), vec3(1.05, 0.55, 0.2), vec3(1.25, 0.74, 0.0)), GEAR_RUST);
  gearAdd(gearBar(p, vec3(0.5, 0.25, -0.4), vec3(0.95, 0.42, -0.6), vec3(1.35, 0.30, -0.75)), GEAR_RUST);
}

// ---- drum and crate

float gearDents(vec3 p, float seed) {
  float d = 0.0;
  [[dont_unroll]] for (int i = 0; i < 4; i++) {
    vec3 r = gearRand(seed, 80 + i);
    float a = 6.28 * r.x;
    vec3 c = vec3(0.30 * cos(a), 0.12 + 0.66 * r.y, 0.30 * sin(a)), u = (p - c) * vec3(1.0, 1.6, 1.0);
    float k = max(1.0 - dot(u, u) / (0.06 + 0.04 * r.z), 0.0);
    d += 0.045 * k * k;
  }
  return d;
}

void gearDrum(vec3 p, float seed) {
  float r = length(p.xz), y = p.y;
  float wall = r - 0.29 + gearDents(p, seed);
  // two rolled hoops and the rims at both ends
  float hoop = min(abs(y - 0.30), abs(y - 0.60));
  wall -= 0.014 * max(1.0 - hoop * hoop / 0.0006, 0.0);
  float body = max(wall, abs(y - 0.45) - 0.43);
  gearAdd(body * 0.8, GEAR_PAINT);
  float rim = length(vec2(r - 0.29, min(abs(y - 0.887), abs(y - 0.018)))) - 0.016;
  gearAdd(rim, GEAR_RUST);
  // the lid lies below the rim, so cut a shallow cup into the top
  gearNear = max(gearNear, -max(r - 0.268, 0.855 - y));
  gearAdd(length(vec2(max(length(p.xz - vec2(0.17, 0.05)) - 0.03, 0.0), y - 0.862)) - 0.012, GEAR_IRON);
}

// boards one after another along u: the joint between two
float gearJoint(float u, float wide) {
  float f = abs(fract(u / wide + 0.5) - 0.5) * wide;
  return 1.0 - smoothstep(0.002, 0.007, f);
}

void gearCrate(vec3 p, float seed) {
  vec3 q = p - vec3(0.0, 0.405, 0.0), a = abs(q);
  float core = boxTo(q, vec3(0.375), 0.002);
  if (core < 0.04) {
    // which face: boards run round the sides, and across the lid
    float u = a.y > a.x && a.y > a.z ? q.x : q.y;
    float board = floor((u + 0.094) / 0.188 + 0.5);
    core += 0.014 * gearJoint(u + 0.094, 0.188) + 0.005 * (hash3(ivec2(int(board), int(seed)), 1303).x - 0.5);
  }
  gearAdd(core, GEAR_BOARD);
  // the frame of battens along all twelve edges
  vec3 e = a - 0.355, w = abs(e + 0.045) - 0.045;
  float fx = length(max(vec3(e.x, w.y, w.z), 0.0)) + min(max(e.x, max(w.y, w.z)), 0.0);
  float fy = length(max(vec3(w.x, e.y, w.z), 0.0)) + min(max(w.x, max(e.y, w.z)), 0.0);
  float fz = length(max(vec3(w.x, w.y, e.z), 0.0)) + min(max(w.x, max(w.y, e.z)), 0.0);
  float frame = min(fx, min(fy, fz)) - 0.043;
  // one brace across each side, proud of the boards
  float s = a.x > a.z ? q.z * sign(q.x) : -q.x * sign(q.z);
  float brace = max(abs(s - q.y) * 0.707 - 0.045, max(abs(max(a.x, a.z) - 0.384) - 0.012, a.y - 0.33));
  frame = min(frame, max(brace, max(min(a.x, a.z) - 0.31, core - 0.03)));
  if (frame < 0.03) {
    // splinters knocked off, worst at the corners
    float corner = smoothstep(0.55, 0.68, length(q));
    frame += 0.014 * max(n3(p * 16.0 + seed) - 0.55, 0.0) + 0.055 * corner * max(n3(p * 27.0 + seed) - 0.42, 0.0);
  }
  gearAdd(frame * 0.9, GEAR_BOARD);
  // nail heads in the corners of each face
  vec3 n = a.x > a.y && a.x > a.z ? a : a.y > a.z ? a.yxz : a.zxy;
  gearAdd(length(vec3(n.x - 0.401, n.y - 0.33, n.z - 0.33)) - 0.011, GEAR_IRON);
}

// ---- tent

const float GEAR_TL = 1.12;  // half the length of the tent

float gearRidge(float z) { return 1.22 - 0.10 * max(1.0 - z * z / (GEAR_TL * GEAR_TL), 0.0); }

void gearTent(vec3 p, float seed) {
  float W = 0.90, H = gearRidge(clamp(p.z, -GEAR_TL, GEAR_TL));
  vec2 q = vec2(abs(p.x), p.y), dir = normalize(vec2(W, -H)), nor = vec2(-dir.y, dir.x), v = q - vec2(0.0, H);
  float len = length(vec2(W, H)), along = dot(v, dir), e = dot(v, nor), u = clamp(along / len, 0.0, 1.0);
  float wave = n3(vec3(p.x * 4.0, p.y * 4.0, p.z * 3.0) + seed) - 0.5;
  float sag = sin(PI * u) * (0.055 + 0.035 * sin(p.z * 5.6 + seed) * sin(p.z * 2.1)) + 0.030 * wave * sin(PI * u);
  float ends = abs(p.z) - GEAR_TL;
  float side = max(abs(e + sag) - 0.007, max(-along - 0.012, along - len));
  gearAdd(max(side, max(ends, -p.y)) * 0.8, GEAR_CANVAS);
  // closed back, and two flaps drawn aside at the front
  float tri = max(e + sag, -p.y);
  gearAdd(max(tri, abs(p.z + GEAR_TL - 0.012 - 0.025 * wave) - 0.006) * 0.8, GEAR_CANVAS);
  float gap = 0.50 * (1.0 - p.y / H) + 0.03;
  float flap = abs(p.z - GEAR_TL - 0.05 * (abs(p.x) - gap) - 0.04 * sin(p.x * 23.0) * (1.0 - p.y)) - 0.007;
  gearAdd(max(max(tri, (gap - abs(p.x)) * 0.8), flap) * 0.7, GEAR_CANVAS);
  // ground sheet
  gearAdd(boxTo(p - vec3(0.0, 0.008, 0.0), vec3(0.78, 0.008, GEAR_TL - 0.04), 0.004), GEAR_CLOTH);
  // poles, guy lines, pegs; the same at both ends and both sides
  vec3 m = vec3(abs(p.x), p.y, abs(p.z));
  gearAdd(rodTo(m, vec3(0.0, 0.0, GEAR_TL + 0.015), vec3(0.0, 1.31, GEAR_TL + 0.015), 0.018), GEAR_SPLIT);
  gearAdd(rodTo(m, vec3(0.0, 1.27, GEAR_TL + 0.02), vec3(0.0, 0.07, 1.68), 0.005), GEAR_ROPE);
  gearAdd(rodTo(m, vec3(0.82, 0.10, GEAR_TL), vec3(1.16, 0.06, 1.40), 0.005), GEAR_ROPE);
  gearAdd(rodTo(m, vec3(0.45, 0.60, 0.05), vec3(1.18, 0.06, 0.05), 0.005), GEAR_ROPE);
  gearAdd(rodTo(m, vec3(0.0, 0.0, 1.70), vec3(0.0, 0.12, 1.65), 0.013), GEAR_SPLIT);
  gearAdd(rodTo(m, vec3(1.19, 0.0, 1.43), vec3(1.14, 0.11, 1.39), 0.013), GEAR_SPLIT);
  gearAdd(rodTo(m, vec3(1.21, 0.0, 0.05), vec3(1.16, 0.11, 0.05), 0.013), GEAR_SPLIT);
}

// ---- backpack; its back is towards -z

void gearPack(vec3 p, float seed) {
  vec3 q = p - vec3(0.0, 0.27, 0.0);
  // soft folds and sharper creases where the straps pull
  float fold = n3(p * 11.0 + seed) - 0.5;
  float crease = 0.055 - abs(n3(p * vec3(14.0, 30.0, 14.0) + seed + 3.0) - 0.5);
  fold += 0.8 * (n3(p * 29.0 + seed) - 0.5) - 2.2 * max(crease, 0.0);
  // wider and deeper below, where the load has settled
  float fat = 1.0 + 0.10 * clamp(-q.y * 4.0, -1.0, 1.0);
  float body = boxTo(q, vec3(0.175 * fat, 0.265, 0.125 * fat), 0.060) + 0.012 * fold;
  // the seams stand up
  body -= 0.005 * max(1.0 - abs(abs(q.x) - 0.128) / 0.006, 0.0) + 0.004 * max(1.0 - abs(q.y + 0.19) / 0.006, 0.0);
  gearAdd(body * 0.85, GEAR_CLOTH);
  float lid = boxTo(q - vec3(0.0, 0.205 - 1.1 * q.x * q.x, 0.012), vec3(0.188, 0.072, 0.146), 0.038) + 0.009 * fold;
  lid -= 0.005 * max(1.0 - abs(q.y - 0.165 + 1.1 * q.x * q.x) / 0.007, 0.0);
  gearAdd(lid * 0.85, GEAR_CLOTH);
  float pocket = boxTo(q - vec3(0.0, -0.095, 0.138), vec3(0.125, 0.105, 0.052), 0.028) + 0.009 * fold;
  gearAdd(pocket * 0.85, GEAR_CLOTH);
  gearAdd((boxTo(q - vec3(0.0, -0.010 - 1.4 * q.x * q.x, 0.146), vec3(0.132, 0.030, 0.055), 0.016) + 0.006 * fold) * 0.8, GEAR_CLOTH);
  vec3 s = vec3(abs(q.x), q.y, q.z);
  gearAdd((boxTo(s - vec3(0.19, -0.11, 0.0), vec3(0.048, 0.10, 0.082), 0.035) + 0.006 * fold) * 0.85, GEAR_CLOTH);
  // the two straps down the front with their buckles
  float strap = boxTo(s - vec3(0.085, 0.10, 0.008), vec3(0.016, 0.185, 0.158), 0.006);
  gearAdd(max(strap, -boxTo(q - vec3(0.0, 0.10, 0.0), vec3(0.2, 0.175, 0.146), 0.05)), GEAR_STRAP);
  // straps drawn round the sides, and a cord laced down the front pocket
  gearAdd(max(boxTo(s - vec3(0.205, -0.045, 0.0), vec3(0.042, 0.011, 0.090), 0.008), -boxTo(s - vec3(0.19, -0.045, 0.0), vec3(0.046, 0.05, 0.079), 0.03)) * 0.9, GEAR_STRAP);
  float lace = rodTo(vec3(s.x, mod(q.y + 0.2, 0.055), q.z), vec3(0.0, 0.0, 0.194), vec3(0.03, 0.055, 0.192), 0.0025);
  gearAdd(max(lace, abs(q.y + 0.11) - 0.062) * 0.8, GEAR_ROPE);
  vec3 b = s - vec3(0.085, 0.085, 0.171);
  gearAdd(max(boxTo(b, vec3(0.026, 0.022, 0.008), 0.004), -boxTo(b, vec3(0.015, 0.011, 0.02), 0.002)), GEAR_IRON);
  // shoulder straps looping behind
  vec2 l = vec2((s.y + 0.02) * 0.55, s.z + 0.125);
  float loop_ = max(abs(length(l) - 0.115) - 0.009, max(abs(s.x - 0.085 - 0.03 * max(-s.y, 0.0)) - 0.028, s.z + 0.11));
  gearAdd(loop_ * 0.55, GEAR_STRAP);
  // bedroll tied on top
  vec3 r = p - vec3(0.0, 0.625, -0.01);
  float roll = length(r.yz) - 0.078 - 0.004 * sin(atan(r.z, r.y) * 3.0 + r.x * 20.0) - 0.006 * fold;
  gearAdd(max(roll, abs(r.x) - 0.25) * 0.85, GEAR_CANVAS);
  gearAdd(max(length(r.yz) - 0.090, abs(abs(r.x) - 0.13) - 0.016), GEAR_STRAP);
}

// ---- rifle, lying on its side along x, muzzle to +x. In its own profile: u along it, v up the gun (which lies along -z)

// a flat piece between two heights of the profile that change evenly from a to b
float gearBlade(vec2 q, float a, float b, vec2 va, vec2 vb) {
  float k = clamp((q.x - a) / (b - a), 0.0, 1.0);
  vec2 v = mix(va, vb, k);
  return max(max(a - q.x, q.x - b), max(v.x - q.y, q.y - v.y));
}

float gearFlat(float shape, float w, float thick, float round_) {
  vec2 d = vec2(shape, abs(w) - thick) + round_;
  return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - round_;
}

void gearRifle(vec3 p, float seed) {
  vec2 q = vec2(p.x, -p.z);
  float w = p.y - 0.028;
  // butt, wrist, fore end
  float wood = min(gearBlade(q, -0.56, -0.28, vec2(-0.095, 0.012), vec2(-0.032, 0.018)),
                   gearBlade(q, -0.29, -0.17, vec2(-0.032, 0.018), vec2(-0.020, 0.012)));
  wood = min(wood, gearBlade(q, -0.18, 0.34, vec2(-0.028, 0.004), vec2(-0.016, 0.006)));
  gearAdd(gearFlat(wood, w, 0.022, 0.012) * 0.8, GEAR_STOCK);
  gearAdd(boxTo(vec3(p.x + 0.562, w, q.y + 0.042), vec3(0.006, 0.021, 0.054), 0.003), GEAR_IRON);
  gearAdd(rodTo(vec3(q.x, q.y, w), vec3(-0.20, 0.016, 0.0), vec3(0.04, 0.016, 0.0), 0.019), GEAR_STEEL);
  gearAdd(rodTo(vec3(q.x, q.y, w), vec3(0.02, 0.015, 0.0), vec3(0.575, 0.015, 0.0), 0.0105), GEAR_STEEL);
  // bolt handle and knob, sticking up into the air
  gearAdd(rodTo(vec3(q.x, q.y, w), vec3(-0.14, 0.018, 0.012), vec3(-0.155, -0.004, 0.026), 0.0065), GEAR_STEEL);
  gearAdd(length(vec3(q.x + 0.157, q.y + 0.008, w - 0.022)) - 0.0105, GEAR_STEEL);
  // trigger guard, trigger, magazine, bands and sights
  float ring_ = abs(length((q - vec2(-0.15, -0.042)) * vec2(0.75, 1.0)) - 0.022) - 0.003;
  gearAdd(gearFlat(ring_, w, 0.006, 0.002) * 0.75, GEAR_STEEL);
  gearAdd(rodTo(vec3(q.x, q.y, w), vec3(-0.152, -0.024, 0.0), vec3(-0.160, -0.052, 0.0), 0.0035), GEAR_STEEL);
  gearAdd(boxTo(vec3(q.x + 0.065, q.y + 0.040, w), vec3(0.036, 0.018, 0.014), 0.004), GEAR_STEEL);
  gearAdd(boxTo(vec3(abs(q.x - 0.25) - 0.075, q.y + 0.004, w), vec3(0.007, 0.024, 0.025), 0.01), GEAR_IRON);
  gearAdd(boxTo(vec3(q.x - 0.56, q.y - 0.033, w), vec3(0.008, 0.010, 0.0025), 0.001), GEAR_IRON);
  gearAdd(boxTo(vec3(q.x - 0.07, q.y - 0.038, w), vec3(0.018, 0.006, 0.008), 0.002), GEAR_IRON);
}

// ---- fallen stick

// a branch that thins from a to b
float gearTwig(vec3 p, vec3 a, vec3 b, float ra, float rb) {
  vec3 d = b - a;
  float k = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0);
  return length(p - a - d * k) - mix(ra, rb, k);
}

void gearStick(vec3 p, float seed) {
  vec3 r = gearRand(seed, 90), s = gearRand(seed, 91);
  vec3 a = vec3(-0.62, 0.034, 0.05 * (r.x - 0.5)), b = vec3(-0.22, 0.040, 0.20 * (r.y - 0.5)),
       c = vec3(0.20, 0.030, 0.20 * (r.z - 0.5)), d = vec3(0.64, 0.016, 0.16 * (s.x - 0.5));
  float k = min(gearTwig(p, a, b, 0.032, 0.029), min(gearTwig(p, b, c, 0.029, 0.022), gearTwig(p, c, d, 0.022, 0.009)));
  k = min(k, gearTwig(p, b, b + vec3(0.17, 0.012, s.y < 0.5 ? -0.17 : 0.17), 0.018, 0.007));
  k = min(k, gearTwig(p, c, c + vec3(0.11, 0.035, s.z < 0.5 ? -0.09 : 0.09), 0.011, 0.005));
  if (k < 0.04) k += 0.007 * (n3(p * vec3(14.0, 60.0, 60.0) + seed) - 0.5) - 0.006 * max(n3(p * 26.0) - 0.6, 0.0);
  // the thick end is broken off in splinters
  float cut = -0.60 - p.x + 0.07 * (n3(p * vec3(3.0, 90.0, 90.0) + seed) - 0.5);
  k = max(k, cut * 0.35);
  gearAdd(k * 0.85, cut > -0.012 ? GEAR_ENDGRAIN : GEAR_BARK);
}

// ---- building pieces

// split logs laid along x, round side out to +z, flat side at back. y from 0 to 2.5
float gearLogs(vec3 p, float seed, float wide) {
  const float H = 0.278;
  float i = clamp(floor(p.y / H), 0.0, 8.0), d = 1e3;
  [[dont_unroll]] for (int k = -1; k <= 1; k++) {
    float j = i + float(k);
    if (j < 0.0 || j > 8.0) continue;
    vec3 r = gearRand(seed, 100 + int(j));
    float y = p.y - (j + 0.5) * H - 0.014 * sin(p.x * (1.7 + r.z) + 6.0 * r.x) - 0.006 * sin(p.x * 6.1 + 9.0 * r.y);
    float thick = 0.135 + 0.016 * (r.y - 0.5) + 0.010 * (r.x - 0.5) * p.x / 1.5 + 0.022 * (n3(vec3(p.x * 2.6, j * 7.0, seed)) - 0.5);
    // a knot where a branch was cut off
    float knot = max(1.0 - dot(vec2((p.x - 2.2 * (r.z - 0.5)) / 0.07, y / 0.06 - 2.0 * (r.x - 0.5)), vec2((p.x - 2.2 * (r.z - 0.5)) / 0.07, y / 0.06 - 2.0 * (r.x - 0.5))), 0.0);
    float round_ = length(vec2((p.z + 0.075) * 0.82, y)) - thick - 0.016 * knot * knot;
    float log_ = max(max(round_, -p.z - 0.085), abs(p.x) - wide - 0.018 * (r.z - 0.5));
    d = min(d, log_);
  }
  if (d < 0.04) d += 0.012 * (n3(vec3(p.x * 2.5, p.y * 34.0, p.z * 34.0) + seed) - 0.5);
  return d * 0.85;
}

void gearLogWall(vec3 p, float seed) {
  float d = gearLogs(p, seed, 1.50);
  gearAdd(d, abs(p.x) > 1.485 ? GEAR_ENDGRAIN : p.z < -0.07 ? GEAR_SPLIT : GEAR_BARK);
  // clay pressed into the joints
  gearAdd(boxTo(p - vec3(0.0, 1.25, -0.035), vec3(1.485, 1.245, 0.035), 0.008) + 0.006 * (n3(p * 21.0) - 0.5), GEAR_MUD);
}

void gearFloor(vec3 p, float seed) {
  const float H = 0.2727;
  float i = clamp(floor((p.z + 1.5) / H), 0.0, 10.0), d = 1e3;
  [[dont_unroll]] for (int k = -1; k <= 1; k++) {
    float j = i + float(k);
    if (j < 0.0 || j > 10.0) continue;
    vec3 r = gearRand(seed, 120 + int(j));
    float z = p.z + 1.5 - (j + 0.5) * H, top = 0.198 - 0.014 * r.x - 0.010 * (p.x / 1.5) * (r.y - 0.5);
    float log_ = max(length(vec2(z, (p.y - 0.17) * 0.8)) - 0.129, p.y - top);
    d = min(d, max(log_, abs(p.x) - 1.50 - 0.014 * (r.z - 0.5)));
  }
  if (d < 0.04) d += 0.006 * (n3(vec3(p.x * 9.0, p.y * 20.0, p.z * 22.0) + seed) - 0.5);
  gearAdd(d * 0.85, abs(p.x) > 1.485 ? GEAR_ENDGRAIN : p.y > 0.165 ? GEAR_SPLIT : GEAR_BARK);
}

void gearRoof(vec3 p, float seed) {
  const vec2 DIR = vec2(0.8321, -0.5547);  // down the slope, in z and y
  vec2 q = vec2(abs(p.z), p.y - 1.14);
  float along = dot(q, DIR), e = dot(q, vec2(0.5547, 0.8321));
  float ragged = 0.11 * (n3(vec3(p.x * 14.0, seed, step(0.0, p.z) * 9.0)) - 0.5);
  // courses of straw, each lapping over the one below
  float row = fract(along * 3.1 + 0.35 * n3(vec3(p.x * 3.5, seed, 1.0)));
  float tuft = n3(vec3(p.x * 30.0, along * 4.0, seed)) - 0.5;
  // the step back up is a short ramp, so that no ray jumps through it
  float top = e - 0.045 * min(row, 7.0 * (1.0 - row)) - 0.022 * tuft;
  float straw = max(max(top, -0.11 - e), max(along - 1.86 - ragged, abs(p.x) - 1.60 - 0.5 * ragged));
  gearAdd(max(straw, -along - 0.1) * 0.75, GEAR_STRAW);
  gearAdd(max(length(q - vec2(0.0, 0.02)) - 0.075 - 0.02 * tuft, abs(p.x) - 1.62) * 0.8, GEAR_STRAW);
  // rafters and the battens that carry the straw
  float x = abs(abs(p.x) - 0.72) - 0.66;
  float rafter = max(length(vec2(x, e + 0.155)) - 0.05, max(along - 1.80, -along - 0.05));
  gearAdd(rafter, GEAR_BARK);
  float b = (fract(along * 2.2) - 0.5) / 2.2;
  gearAdd(max(length(vec2(b, e + 0.11)) - 0.022, max(along - 1.75, abs(p.x) - 1.52)), GEAR_SPLIT);
}

void gearDoor(vec3 p, float seed) {
  float hole = max(abs(p.x) - 0.65, p.y - 2.30);
  float d = gearLogs(p, seed, 1.50);
  d = max(d, -hole);
  gearAdd(d, abs(p.x) > 1.485 || abs(p.x) < 0.67 && p.y < 2.32 ? GEAR_ENDGRAIN : p.z < -0.07 ? GEAR_SPLIT : GEAR_BARK);
  float clay = boxTo(p - vec3(0.0, 1.25, -0.035), vec3(1.485, 1.245, 0.035), 0.008);
  gearAdd(max(clay, -hole), GEAR_MUD);
  // posts and head of the frame
  vec3 m = vec3(abs(p.x), p.y, p.z);
  float frame = min(boxTo(m - vec3(0.605, 1.12, -0.005), vec3(0.052, 1.12, 0.112), 0.012),
                    boxTo(p - vec3(0.0, 2.255, -0.005), vec3(0.70, 0.052, 0.118), 0.012));
  gearAdd(frame, GEAR_SPLIT);
  // the leaf: five boards, two ledges and a brace on the front
  float leaf = boxTo(p - vec3(0.0, 1.105, 0.0), vec3(0.546, 1.09, 0.028), 0.005);
  if (leaf < 0.03) leaf += 0.008 * gearJoint(p.x + 0.55, 0.22) + 0.004 * (n3(p * vec3(30.0, 3.0, 30.0)) - 0.5);
  gearAdd(leaf * 0.9, GEAR_BOARD);
  float ledge = boxTo(vec3(p.x, abs(p.y - 1.11) - 0.76, p.z - 0.040), vec3(0.50, 0.065, 0.016), 0.005);
  vec2 v = vec2(p.x, p.y - 1.11);
  float brace = max(abs(dot(v, vec2(0.830, -0.557))) - 0.06, max(abs(v.y) - 0.70, abs(p.z - 0.038) - 0.014));
  gearAdd(min(ledge, max(brace, abs(p.x) - 0.50)), GEAR_BOARD);
  // strap hinges, their pins, bolts and a ring to pull
  float y = abs(p.y - 1.11) - 0.76;
  gearAdd(boxTo(vec3(p.x + 0.24, y, p.z - 0.060), vec3(0.31, 0.027, 0.006), 0.004), GEAR_IRON);
  gearAdd(max(length(vec2(p.x + 0.552, p.z - 0.055)) - 0.017, abs(y) - 0.065), GEAR_IRON);
  float bx = clamp(floor((p.x + 0.50) / 0.14 + 0.5), 0.0, 3.0) * 0.14 - 0.50;
  gearAdd(length(vec3(p.x - bx, y, p.z - 0.066)) - 0.012, GEAR_IRON);
  vec3 h = p - vec3(0.42, 1.05, 0.045);
  gearAdd(length(vec2(length(h.xy) - 0.048, h.z - 0.008)) - 0.007, GEAR_IRON);
  gearAdd(length(h - vec3(0.0, 0.048, 0.0)) - 0.018, GEAR_IRON);
}

float gearDist(int kind, vec3 p, float seed) {
  // from well outside, the box is near enough and costs nothing
  vec3 b = gearHalf(kind), o = abs(p - vec3(0.0, b.y, 0.0)) - b;
  float far = length(max(o, 0.0));
  gearNear = 1e3;
  gearPart = GEAR_CONCRETE;
  if (far > 0.08) return far;
  if (kind == GEAR_WALL) gearWall(p, seed);
  else if (kind == GEAR_RUBBLE) gearRubble(p, seed);
  else if (kind == GEAR_DRUM) gearDrum(p, seed);
  else if (kind == GEAR_CRATE) gearCrate(p, seed);
  else if (kind == GEAR_TENT) gearTent(p, seed);
  else if (kind == GEAR_PACK) gearPack(p, seed);
  else if (kind == GEAR_RIFLE) gearRifle(p, seed);
  else if (kind == GEAR_STICK) gearStick(p, seed);
  else if (kind == GEAR_LOGWALL) gearLogWall(p, seed);
  else if (kind == GEAR_FLOOR) gearFloor(p, seed);
  else if (kind == GEAR_ROOF) gearRoof(p, seed);
  else gearDoor(p, seed);
  return gearNear;
}

// ---- what it is made of

struct GearLook {
  vec3 alb;
  float rough;
  float metal;
  float wet;
  float moss;
  vec3 bump;
  vec3 glow;  // light of its own
};

// noise that settles on its mean once a pixel covers it
float gearFine(vec3 p, float freq, float foot) {
  float k = clamp(2.0 - 2.5 * foot * freq, 0.0, 1.0);
  return k > 0.0 ? mix(0.5, n3(p * freq), k) : 0.5;
}

// how fast noise along the grain and across it: boards, logs and straw are long one way
vec3 gearGrain(int made, int kind) {
  if (made == GEAR_BARK) return kind == GEAR_ROOF ? vec3(30.0, 6.0, 6.0) : vec3(7.0, 48.0, 48.0);
  if (made == GEAR_SPLIT) return kind == GEAR_TENT || kind == GEAR_DOOR ? vec3(50.0, 4.0, 50.0) : vec3(3.0, 60.0, 60.0);
  if (made == GEAR_BOARD) return kind == GEAR_DOOR ? vec3(55.0, 3.0, 55.0) : vec3(5.0, 55.0, 5.0);
  if (made == GEAR_STOCK) return vec3(7.0, 90.0, 90.0);
  if (made == GEAR_STRAW) return vec3(75.0, 9.0, 9.0);
  if (made == GEAR_CONCRETE) return vec3(38.0);
  if (made == GEAR_CANVAS || made == GEAR_CLOTH) return vec3(16.0, 24.0, 16.0);
  if (made == GEAR_RUST || made == GEAR_IRON) return vec3(90.0);
  if (made == GEAR_STEEL) return vec3(150.0);
  if (made == GEAR_ENDGRAIN) return vec3(60.0);
  return vec3(45.0);
}

// how deep the fine relief is, metres
float gearDepth(int made) {
  if (made == GEAR_BARK) return 0.007;
  if (made == GEAR_CONCRETE || made == GEAR_MUD || made == GEAR_STRAW) return 0.004;
  if (made == GEAR_CANVAS || made == GEAR_CLOTH) return 0.0025;
  if (made == GEAR_STEEL || made == GEAR_PAINT) return 0.0004;
  return 0.0015;
}

// fine relief as a tilt of the normal n: f how fast it changes along x, y and z, depth in metres, foot the size of a pixel
vec3 gearTilt(vec3 w, vec3 f, float depth, float foot, vec3 n) {
  float thin = max(f.x, max(f.y, f.z)), fine = clamp(2.0 - 3.0 * foot * thin, 0.0, 1.0);
  if (fine <= 0.0 || depth <= 0.0) return vec3(0.0);
  float e = 0.25 / thin, here = n3(w * f);
  vec3 slope = vec3(n3((w + vec3(e, 0.0, 0.0)) * f), n3((w + vec3(0.0, e, 0.0)) * f), n3((w + vec3(0.0, 0.0, e)) * f)) - here;
  slope *= depth * fine / e;
  slope -= n * dot(slope, n);
  return -slope * min(1.0, 0.8 / max(length(slope), 1e-4));
}

GearLook gearLook(int kind, vec3 p, vec3 n, float seed, float foot) {
#ifndef GEAR_PART_KNOWN
  gearDist(kind, p, seed);
#endif
  int made = gearPart;
  GearLook g;
  g.metal = 0.0;
  g.rough = 0.85;
  g.glow = vec3(0.0);
  vec3 w = p + 17.0 * gearRand(seed, 3);
  float cloud = n3(w * 2.1), blot = n3(w * 7.3), grain = gearFine(w, 46.0, foot);
  vec3 f = gearGrain(made, kind);
  float thin = max(f.x, max(f.y, f.z)), fine = clamp(2.0 - 3.0 * foot * thin, 0.0, 1.0);
  float line = fine > 0.0 ? mix(0.5, n3(w * f), fine) : 0.5;

  if (made == GEAR_CONCRETE) {
    g.alb = mix(vec3(0.17, 0.16, 0.145), vec3(0.34, 0.33, 0.30), 0.65 * cloud + 0.35 * blot) * (0.82 + 0.36 * grain);
    // stones of the aggregate where the skin has gone
    float bare = smoothstep(0.58, 0.72, n3(w * 3.4));
    float pebble = gearFine(w, 85.0, foot);
    g.alb = mix(g.alb, mix(vec3(0.07, 0.06, 0.05), vec3(0.42, 0.36, 0.27), smoothstep(0.3, 0.7, pebble)), 0.7 * bare);
    g.alb *= 1.0 - 0.75 * gearCrack(p, seed) * fine;
    g.alb = mix(g.alb, vec3(0.28, 0.29, 0.21), 0.6 * smoothstep(0.64, 0.74, n3(w * 9.0)));  // lichen
  } else if (made == GEAR_RUST) {
    g.alb = mix(vec3(0.075, 0.028, 0.012), vec3(0.26, 0.105, 0.030), 0.5 * blot + 0.5 * line);
    g.rough = 0.8;
    g.metal = 0.25;
  } else if (made == GEAR_PAINT) {
    vec3 r = gearRand(seed, 4);
    vec3 paint = r.x < 0.33 ? vec3(0.035, 0.085, 0.11) : r.x < 0.66 ? vec3(0.22, 0.045, 0.020) : vec3(0.075, 0.095, 0.040);
    paint *= 0.75 + 0.5 * cloud;
    // rust creeps out from the hoops, the foot and the dents
    float hoop = 1.0 - smoothstep(0.015, 0.07, min(abs(p.y - 0.30), abs(p.y - 0.60)));
    float low = 1.0 - smoothstep(0.02, 0.28, p.y);
    float eat = 0.55 * n3(w * 6.0) + 0.30 * n3(w * 23.0) + 0.16 * hoop + 0.28 * low + 4.0 * gearDents(p, seed);
    float rust = smoothstep(0.56, 0.68, eat);
    float run = smoothstep(0.55, 0.80, n3(vec3(atan(p.z, p.x) * 11.0, p.y * 1.6, seed)));
    paint = mix(paint, vec3(0.16, 0.065, 0.022), 0.55 * run * smoothstep(0.1, 0.6, p.y));
    g.alb = mix(paint, mix(vec3(0.07, 0.027, 0.012), vec3(0.24, 0.10, 0.030), line), rust);
    g.rough = mix(0.42, 0.85, rust);
    g.metal = 0.2 * rust;
    // chalked by the sun, scratched to the steel, splashed with earth, stained where things ran over the rim
    float chalk = smoothstep(0.45, 0.75, n3(w * 2.7 + 11.0)) * (1.0 - rust);
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))) * 1.5 + 0.02, 0.45 * chalk);
    float scratch = smoothstep(0.035, 0.008, abs(n3(vec3(w.x * 26.0, w.y * 5.0 + w.x * 19.0, w.z * 26.0)) - 0.5)) *
                    smoothstep(0.55, 0.75, n3(w * 4.0 + 7.0)) * fine;
    g.alb = mix(g.alb, vec3(0.13, 0.11, 0.095), 0.8 * scratch);
    float splash = smoothstep(0.62, 0.76, gearFine(w, 55.0, foot) + 0.45 * smoothstep(0.35, 0.0, p.y));
    g.alb = mix(g.alb, vec3(0.085, 0.062, 0.040), 0.85 * splash);
    float spill = smoothstep(0.5, 0.72, n3(vec3(atan(p.z, p.x) * 7.0, p.y * 0.9, seed + 3.0))) * smoothstep(0.2, 0.85, p.y);
    g.alb *= 1.0 - 0.6 * spill;
    g.rough = mix(g.rough, 0.9, max(chalk, splash));
  } else if (made == GEAR_BOARD || made == GEAR_SPLIT) {
    float wide = gearFine(w * f / f.y, 14.0, foot);
    float fresh = made == GEAR_SPLIT ? 0.35 : 0.0;
    g.alb = mix(vec3(0.060, 0.040, 0.024), vec3(0.23, 0.170, 0.108), 0.6 * line + 0.4 * wide);
    g.alb = mix(g.alb, vec3(0.30, 0.19, 0.095), fresh * cloud);
    // silvered by the weather
    g.alb = mix(g.alb, vec3(dot(g.alb, vec3(0.3, 0.6, 0.1))) * 1.08, smoothstep(0.35, 0.65, n3(w * 3.0 + 5.0)) * (0.65 - fresh));
    g.alb *= 1.0 - 0.45 * smoothstep(0.62, 0.70, n3(w * f * 0.45)) * fine;  // checks and knots
  } else if (made == GEAR_BARK) {
    float furrow = smoothstep(0.30, 0.64, 0.7 * line + 0.3 * gearFine(w, 27.0, foot));
    g.alb = mix(vec3(0.028, 0.019, 0.012), vec3(0.165, 0.125, 0.085), furrow * (0.6 + 0.4 * blot));
    g.alb = mix(g.alb, vec3(0.25, 0.27, 0.21), 0.35 * smoothstep(0.66, 0.76, n3(w * 8.0 + 3.0)));  // lichen
    g.rough = 0.92;
  } else if (made == GEAR_ENDGRAIN) {
    vec2 c = kind == GEAR_STICK ? p.yz - vec2(0.034, 0.0)
             : kind == GEAR_FLOOR ? vec2(p.y - 0.17, mod(p.z + 1.5, 0.2727) - 0.136)
                                  : vec2(mod(p.y, 0.278) - 0.139, p.z + 0.075);
    float rings_ = gearFine(vec3((length(c) + 0.012 * blot) * 55.0, 0.0, seed), 1.0, foot * 55.0);
    g.alb = mix(vec3(0.085, 0.052, 0.028), vec3(0.34, 0.24, 0.13), rings_) * (0.7 + 0.6 * grain);
  } else if (made == GEAR_STRAW) {
    g.alb = mix(vec3(0.085, 0.062, 0.032), vec3(0.34, 0.26, 0.13), 0.7 * line + 0.3 * cloud);
    g.alb *= 0.55 + 0.45 * smoothstep(0.0, 0.3, fract(dot(vec2(abs(p.z), p.y - 1.14), vec2(0.8321, -0.5547)) * 3.1 +
                                                          0.35 * n3(vec3(p.x * 3.5, seed, 1.0))));
    g.alb = mix(g.alb, vec3(0.11, 0.105, 0.09), 0.6 * smoothstep(0.55, 0.75, n3(w * 1.7)));
    g.rough = 0.9;
  } else if (made == GEAR_MUD) {
    g.alb = mix(vec3(0.085, 0.060, 0.038), vec3(0.20, 0.155, 0.10), 0.6 * cloud + 0.4 * grain);
    g.rough = 0.93;
  } else if (made == GEAR_CANVAS || made == GEAR_CLOTH) {
    vec3 base = made == GEAR_CANVAS ? vec3(0.23, 0.195, 0.125) : vec3(0.070, 0.078, 0.040);
    if (kind == GEAR_PACK && made == GEAR_CANVAS) base = vec3(0.10, 0.092, 0.070);
    float weave = 0.5 + 0.25 * (sin(p.x * 900.0 + p.z * 500.0) + sin(p.y * 900.0 - p.z * 400.0));
    weave = mix(0.5, weave, clamp(1.5 - foot / 0.004, 0.0, 1.0));
    g.alb = base * (0.65 + 0.7 * cloud) * (0.90 + 0.20 * weave);
    // grime from the ground up, and runs down from above
    float dirt = smoothstep(0.55, 0.0, p.y + 0.5 * (blot - 0.5));
    g.alb = mix(g.alb, vec3(0.075, 0.050, 0.030), 0.75 * dirt);
    float run = smoothstep(0.55, 0.80, n3(vec3(w.x * 13.0, w.y * 1.4, w.z * 13.0)));
    g.alb *= 1.0 - 0.30 * run;
    // stained and scuffed
    g.alb *= 1.0 - 0.45 * smoothstep(0.55, 0.72, n3(w * 8.0 + 21.0));
    g.alb = mix(g.alb, g.alb * 1.6 + 0.025, 0.7 * smoothstep(0.62, 0.78, n3(w * 17.0 + 2.0)) * gearFine(w, 90.0, foot));
    g.rough = 0.88;
  } else if (made == GEAR_STRAP || made == GEAR_ROPE) {
    g.alb = (made == GEAR_ROPE ? vec3(0.24, 0.20, 0.13) : vec3(0.075, 0.052, 0.030)) * (0.6 + 0.8 * blot) * (0.8 + 0.4 * grain);
    g.rough = 0.75;
  } else if (made == GEAR_STEEL) {
    float rust = smoothstep(0.63, 0.78, 0.6 * n3(w * 17.0) + 0.4 * line);
    g.alb = mix(vec3(0.085, 0.087, 0.095), vec3(0.14, 0.060, 0.022), rust);
    g.rough = mix(0.34, 0.75, rust);
    g.metal = 1.0 - 0.8 * rust;
  } else if (made == GEAR_STOCK) {
    g.alb = mix(vec3(0.040, 0.018, 0.008), vec3(0.19, 0.085, 0.030), smoothstep(0.25, 0.75, 0.7 * line + 0.3 * blot));
    g.alb = mix(g.alb, vec3(0.25, 0.17, 0.10), smoothstep(0.66, 0.8, n3(w * 21.0)));  // worn through the oil
    g.rough = 0.45;
  } else {  // iron
    g.alb = mix(vec3(0.045, 0.040, 0.038), vec3(0.17, 0.070, 0.025), smoothstep(0.4, 0.75, 0.6 * blot + 0.4 * line));
    g.rough = 0.6;
    g.metal = 0.7;
  }

  // ---- what the weather has done to all of them
  bool hard = made == GEAR_STEEL || made == GEAR_STOCK;
  float low = smoothstep(0.45, 0.0, p.y + 0.45 * (blot - 0.5));
  if (!hard && kind != GEAR_FLOOR) g.alb = mix(g.alb, vec3(0.065, 0.045, 0.028), 0.5 * low * (0.5 + grain));
  // water runs down the upright faces and leaves dark tracks
  float upright = 1.0 - smoothstep(0.3, 0.7, abs(n.y));
  if (made == GEAR_CONCRETE) {
    float run = smoothstep(0.52, 0.78, n3(vec3(w.x * 9.0, w.y * 0.8, w.z * 9.0)));
    float iron = smoothstep(0.60, 0.80, n3(vec3(w.x * 14.0 + 9.0, w.y * 0.9, w.z * 14.0)));
    g.alb *= 1.0 - 0.42 * run * upright;
    g.alb = mix(g.alb, g.alb * vec3(1.35, 0.78, 0.45), iron * upright * smoothstep(0.8, 1.8, p.y));
  }
  // moss likes what looks up and what stays damp
  float likes = made == GEAR_CONCRETE || made == GEAR_STRAW || made == GEAR_BARK || made == GEAR_MUD ? 1.0
                : made == GEAR_SPLIT || made == GEAR_BOARD ? 0.55
                : made == GEAR_CANVAS                      ? 0.3
                                                           : 0.0;
  if (kind == GEAR_STICK || kind == GEAR_FLOOR) likes *= 0.35;  // turned over, or walked on
  if (kind == GEAR_RUBBLE) likes *= 0.7;
  float cover = 0.55 * n3(w * 2.6) + 0.30 * n3(w * 11.0) + 0.15 * grain + 0.22 * max(n.y, 0.0) + 0.30 * low;
  float tall = gearHalf(kind).y * 2.0;
  if (kind == GEAR_WALL) cover += 0.16 * smoothstep(1.7, 2.3, p.y) * max(n.y, 0.0) + 0.06 * low;
  if (kind == GEAR_ROOF) cover -= 0.10 * smoothstep(0.3 * tall, tall, p.y);
  g.moss = likes * smoothstep(0.76, 0.90, cover);
  float leafy = gearFine(w, 120.0, foot), tuft = gearFine(w, 34.0, foot);
  vec3 green = mix(vec3(0.022, 0.042, 0.008), vec3(0.115, 0.165, 0.025), 0.6 * tuft + 0.4 * leafy);
  green = mix(green, vec3(0.17, 0.13, 0.030), 0.5 * smoothstep(0.55, 0.75, n3(w * 5.0 + 11.0)));
  g.alb = mix(g.alb, green, g.moss);
  g.rough = mix(g.rough, 0.95, g.moss);
  g.metal *= 1.0 - g.moss;
  // damp at the foot, in hollows of noise, and more on what catches the rain
  float damp = smoothstep(0.55, 0.78, 0.6 * n3(w * 1.6 + 2.0) + 0.4 * blot + 0.12 * max(n.y, 0.0));
  g.wet = clamp(max(damp, 0.8 * low), 0.0, 1.0);
  g.alb *= 1.0 - (g.metal > 0.5 ? 0.0 : 0.38) * g.wet;
  g.rough = mix(g.rough, 0.18 + 0.4 * g.moss, 0.8 * g.wet);

  // ---- fine relief, as a tilt of the normal
  vec3 slope = vec3(0.0);
  if (fine > 0.0) {
    float e = 0.25 / thin;
    vec3 q = w * f;
    slope = vec3(n3(q + vec3(e, 0.0, 0.0) * f), n3(q + vec3(0.0, e, 0.0) * f), n3(q + vec3(0.0, 0.0, e) * f)) - n3(q);
    slope *= gearDepth(made) * (1.0 - g.moss) * fine / e;
  }
  if (g.moss > 0.0) {
    float near_ = clamp(2.0 - 90.0 * foot, 0.0, 1.0);
    if (near_ > 0.0) {
      vec3 q = w * 40.0;
      slope += (vec3(n3(q + vec3(0.3, 0.0, 0.0)), n3(q + vec3(0.0, 0.3, 0.0)), n3(q + vec3(0.0, 0.0, 0.3))) - n3(q)) *
               0.7 * g.moss * near_;
    }
  }
  slope -= n * dot(slope, n);
  g.bump = -slope * min(1.0, 0.8 / max(length(slope), 1e-4));
  return g;
}
#endif
