// The forge and what comes out of it (enum Survival::Metal, kinds 200 and up): flint, copper and iron tools and weapons, the bar
// on the anvil, ores, bars and what else the workshop keeps. See gear_family.glsl for what every family must have. Each thing is
// one formula in metres. Held tools: the middle of the grip is 0, the tool points up (+y), its edge or point towards +z. Things
// that lie stand on y = 0.
const int METAL_CLUB = 200, METAL_HAMMER = 201, METAL_COPPER_AXE = 202, METAL_COPPER_PICK = 203, METAL_IRON_KNIFE = 204,
          METAL_IRON_AXE = 205, METAL_IRON_PICK = 206, METAL_SWORD = 207, METAL_IRON_SPEAR = 208, METAL_CROSSBOW = 209,
          METAL_LANTERN = 210, METAL_KNIFE = 211, METAL_AXE = 212, METAL_PICK = 213, METAL_TONGS = 220, METAL_HOTBAR = 221,
          METAL_COPPER_ORE = 222, METAL_IRON_ORE = 223, METAL_COAL = 224, METAL_CLAY = 225, METAL_CHARCOAL = 226,
          METAL_COPPER_BAR = 227, METAL_IRON_BAR = 228, METAL_NAILS = 229, METAL_ROPE = 230, METAL_PLANK = 231,
          METAL_LEATHER = 232, METAL_BONE = 233, METAL_BOLT = 234, METAL_PAGE = 235;

// is the box round its own 0 (held things and the bolt), or standing on 0?
bool metalCentred(int kind) { return kind <= METAL_PICK || kind == METAL_TONGS || kind == METAL_BOLT; }

// the box round a thing
void metalBox(int kind, out vec3 low, out vec3 high) {
  vec3 h;
  if (kind == METAL_CLUB) { low = vec3(-0.065, -0.15, -0.065); high = vec3(0.065, 0.53, 0.065); return; }
  if (kind == METAL_HAMMER) { low = vec3(-0.045, -0.13, -0.095); high = vec3(0.045, 0.37, 0.095); return; }
  if (kind == METAL_COPPER_AXE || kind == METAL_IRON_AXE || kind == METAL_AXE) {
    low = vec3(-0.045, -0.13, -0.085);
    high = vec3(0.045, 0.46, 0.165);
    return;
  }
  if (kind == METAL_COPPER_PICK || kind == METAL_IRON_PICK || kind == METAL_PICK) {
    low = vec3(-0.050, -0.15, -0.260);
    high = vec3(0.050, 0.56, 0.260);
    return;
  }
  if (kind == METAL_IRON_KNIFE) { low = vec3(-0.026, -0.11, -0.045); high = vec3(0.026, 0.27, 0.045); return; }
  if (kind == METAL_KNIFE) { low = vec3(-0.030, -0.09, -0.045); high = vec3(0.030, 0.19, 0.045); return; }
  if (kind == METAL_SWORD) { low = vec3(-0.035, -0.14, -0.110); high = vec3(0.035, 0.85, 0.110); return; }
  if (kind == METAL_IRON_SPEAR) { low = vec3(-0.040, -0.88, -0.050); high = vec3(0.040, 0.93, 0.050); return; }
  if (kind == METAL_CROSSBOW) { low = vec3(-0.34, -0.10, -0.44); high = vec3(0.34, 0.08, 0.40); return; }
  if (kind == METAL_LANTERN) { low = vec3(-0.085, -0.30, -0.085); high = vec3(0.085, 0.035, 0.085); return; }
  if (kind == METAL_TONGS) { low = vec3(-0.025, -0.14, -0.075); high = vec3(0.025, 0.36, 0.075); return; }
  if (kind == METAL_BOLT) { low = vec3(-0.022, -0.17, -0.022); high = vec3(0.022, 0.17, 0.022); return; }
  if (kind == METAL_HOTBAR) h = vec3(0.37, 0.028, 0.080);
  else if (kind <= METAL_IRON_ORE) h = vec3(0.135, 0.090, 0.135);
  else if (kind == METAL_COAL) h = vec3(0.120, 0.080, 0.120);
  else if (kind == METAL_CLAY) h = vec3(0.120, 0.065, 0.100);
  else if (kind == METAL_CHARCOAL) h = vec3(0.140, 0.060, 0.120);
  else if (kind <= METAL_IRON_BAR) h = vec3(0.110, 0.028, 0.050);
  else if (kind == METAL_NAILS) h = vec3(0.090, 0.030, 0.090);
  else if (kind == METAL_ROPE) h = vec3(0.200, 0.050, 0.190);
  else if (kind == METAL_PLANK) h = vec3(0.610, 0.060, 0.125);
  else if (kind == METAL_LEATHER) h = vec3(0.180, 0.045, 0.135);
  else if (kind == METAL_BONE) h = vec3(0.180, 0.035, 0.070);
  else h = vec3(0.130, 0.060, 0.160);
  low = vec3(-h.x, 0.0, -h.z);
  high = vec3(h.x, 2.0 * h.y, h.z);
}

void kindBounds(int kind, float pose, out vec3 low, out vec3 high) { metalBox(kind, low, high); }

#ifndef GEAR_BOXES
bool kindCentred(int kind) { return metalCentred(kind); }

float metalHeat = 0.0;  // the bar on the anvil: how hot, the lantern: does it burn
void kindBegin(int kind, float glow) { metalHeat = clamp(glow, 0.0, 1.0); }

bool kindThin(int kind) { return false; }

bool kindFlame(int made) { return false; }

// what a part is made of, after those of gear.glsl
const int MF_FLINT = 16, MF_HAFT = 17, MF_CORD = 18, MF_SINEW = 19, MF_PITCH = 20, MF_STONE = 21, MF_COPPER = 22,
          MF_IRON = 23, MF_STEEL = 24, MF_BONE = 25, MF_LEATHER = 26, MF_ROPE = 27, MF_PLANK = 28, MF_ENDGRAIN = 29,
          MF_HOT = 30, MF_ROCK = 31, MF_MALACHITE = 32, MF_NATIVE = 33, MF_RUSTORE = 34, MF_COAL = 35, MF_CLAY = 36,
          MF_CHARCOAL = 37, MF_HORN = 38, MF_PAGE = 39, MF_FEATHER = 40, MF_STOCK = 41, MF_COUNT = 42;

vec3 metalU;  // where on the nearest part: x is how far in from the cutting edge (blades), or along the grain

void metalAdd(float d, int made, vec3 u) {
  if (d < gearNear) {
    gearNear = d;
    gearPart = made;
    metalU = u;
  }
}

vec3 metalRand(float seed, int i) { return hash3(ivec2(i, int(fract(seed * 0.1031) * 8191.0)), 1509); }

float metalEgg(vec3 p, vec3 r) {  // an ellipsoid, near enough
  float k0 = length(p / r), k1 = length(p / (r * r));
  return k0 * (k0 - 1.0) / max(k1, 1e-5);
}

// from a to b, ra thick at a and rb at b
float metalCone(vec3 p, vec3 a, vec3 b, float ra, float rb) {
  vec3 d = b - a;
  float k = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0);
  return length(p - a - d * k) - mix(ra, rb, k);
}

float metalMin(float a, float b, float k) {  // two masses grown into one
  float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
  return mix(b, a, h) - k * h * (1.0 - h);
}

// scars and dents, one to a cell: x is how deep in the hollow (0 on the ridges), y how far from where it was struck, in cells
vec2 metalScars(vec2 p, float cell) {
  vec2 q = p / cell, i = vec2(floor(q.x), floor(q.y));
  float best = 4.0, r = 0.0;
  [[dont_unroll]] for (int k = 0; k < 9; k++) {
    vec2 c = i + vec2(float(k % 3 - 1), float(k / 3 - 1));
    vec3 h = hash3(ivec2(int(c.x), int(c.y)), 1511);
    vec2 d = q - c - h.xy;
    float v = dot(d, d) + 0.25 * h.z;
    if (v < best) {
      best = v;
      r = length(d + vec2(0.45, 0.2));
    }
  }
  return vec2(max(1.0 - best * 1.6, 0.0), r);
}

// ---- hafts and lashings

float metalKnot = 9.0, metalFlat = 0.0;  // of the haft last asked: how far from its knot, which scraped flat

// a riven haft from y = a to b: oval, scraped to flats that follow the grain, a knot, swelling at the hand and under the head
float metalHaft(vec3 p, float a, float b, float r, float seed) {
  float y = p.y;
  p.z -= 0.010 * sin((y - a) * 5.0) * smoothstep(b - 0.05, b - 0.16, y);
  float k = r * (1.0 + 0.30 * smoothstep(a + 0.08, a, y) + 0.16 * smoothstep(b - 0.15, b - 0.04, y));
  vec2 q = p.xz * vec2(1.14, 0.90);
  float l = length(q);
  float d = max(l - k, max(a - y, y - b));
  if (d < 0.012) {
    float t = bearing(q.y, q.x) * 1.1141 + 0.55 * sin(y * 17.0 + seed);  // seven flats round it
    metalFlat = fract(floor(mod(t, 7.0)) * 0.618 + floor(y * 7.0 + t * 0.4) * 0.37);
    d += 0.0021 * (abs(fract(t) - 0.5) * 2.0 - 0.5);
    vec2 knot = vec2((y - a - 0.15 - 0.09 * fract(seed * 0.37)) / 0.020, (q.x - 0.5 * r) / (0.8 * r));
    metalKnot = length(knot);
    d -= 0.0032 * max(1.0 - dot(knot, knot), 0.0);
    d += 0.0009 * (n3(p * vec3(150.0, 16.0, 150.0) + seed) - 0.5);
    d = max(d, max(a - y, y - b));
  }
  return d * 0.8;
}

// cord wound tight round something of radius r along y: the turns lie side by side
float metalWound(vec3 p, float r, float pitch) {
  float a = bearing(p.z, p.x) * 0.15915494, f = abs(fract(p.y / pitch + a + 0.12 * sin(p.y * 190.0)) - 0.5);
  return length(p.xz) - r - 0.34 * pitch * sqrt(max(1.0 - 4.0 * f * f, 0.0));
}

// strands lashed over whatever `under` is the distance of: two slanting bands crossing round y, and a ring above and below
float metalLash(vec3 p, float under, float y, float tall) {
  float s = p.y - y, slant = 0.85 * (p.x + p.z), slant2 = 0.85 * (p.z - p.x);
  float band = min(abs(s - slant), abs(s + slant2)) - 0.0075;
  float ring = min(abs(s - tall), abs(s + tall)) - 0.0075;
  float strand = fract((s + 0.55 * p.z + 0.3 * p.x) * 290.0) - 0.5;
  float thick = 0.0022 + 0.0022 * sqrt(max(1.0 - 4.0 * strand * strand, 0.0));
  return max(under - thick, min(band, ring));
}

// ---- blades

// a slab of metal from the outline in (z, y): edge the distance to the cutting line, rest to all other sides, T thick
float metalSlab(float px, float edge, float rest, float T, float taper) {
  float thick = clamp(0.0004 - edge * taper, 0.0002, T);
  return max((abs(px) - thick) * 0.92, max(edge, rest));
}

// ---- the old tools made anew

// a knapped flint blade from y = a to b, w half wide, t half thick: a row of pressure scars along the edge, broad ones inside
float metalFlintBlade(vec3 p, float a, float b, float w, float t, float seed, out float inward) {
  float u = clamp((p.y - a) / (b - a), 0.0, 1.0);
  float half_ = w * (0.64 + 0.36 * smoothstep(0.0, 0.34, u)) * (1.0 - u * u * u * 0.97);
  float zz = p.z - 0.10 * w * sin(u * 3.4 + seed) - 0.004 * u;
  float rim = abs(zz) - half_;
  inward = -rim;
  float d = max(rim, max(a - p.y, p.y - b));
  if (d > 0.01) return max(d, abs(p.x) - t);
  float thick = t * clamp(1.2 - square(zz / max(half_, 1e-3)), 0.10, 1.0) * (1.0 - 0.55 * u);
  vec2 s = metalScars(vec2(p.y + seed, zz * 0.8) + 3.1 * sign(p.x), 0.016);
  float face = abs(p.x) - thick + thick / t * (0.0026 * s.x + 0.00045 * sin(s.y * 17.0) * s.x);
  rim += 0.0030 * metalScars(vec2(p.y + seed, sign(zz) * 0.3), 0.0085).x;
  return max(max(face, rim * 0.6), max(a - p.y, p.y - b)) * 0.75;
}

void metalKnife(vec3 p, float seed) {
  float in_;
  float blade = metalFlintBlade(p, 0.030, 0.178, 0.028, 0.0070, seed, in_);
  metalAdd(blade, MF_FLINT, vec3(in_, p.y, p.z));
  float haft = metalHaft(p, -0.068, 0.062, 0.0135, seed);
  metalAdd(haft, MF_HAFT, p);
  // pitch glue gathered where the blade sits in the split
  float glue = metalEgg(p - vec3(0.0, 0.062, 0.0), vec3(0.0105, 0.020, 0.0205));
  if (glue < 0.01) glue += 0.0045 * (n3(p * 210.0 + seed) - 0.5);
  metalAdd(glue * 0.7, MF_PITCH, p);
  float wrap = max(metalWound(p * vec3(1.12, 1.0, 0.82), 0.0137, 0.0046), abs(p.y - 0.040) - 0.020);
  metalAdd(wrap * 0.8, MF_SINEW, p);
  float x = max(length(p.xz * vec2(1.35, 0.66)) - 0.0150,
                min(abs(p.y - 0.066 - p.z * 0.75), abs(p.y - 0.068 + p.z * 0.75)) - 0.0030);
  metalAdd(x * 0.6, MF_SINEW, p);
  float grip = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0140, 0.0040), abs(p.y + 0.040) - 0.014);
  metalAdd(grip * 0.8, MF_CORD, p);
}

void metalStoneAxe(vec3 p, float seed) {
  float haft = metalHaft(p, -0.115, 0.440, 0.0165, seed);
  metalAdd(haft, MF_HAFT, p);
  // the head: a broad knapped wedge through the split top, its edge to +z, the bit ground smooth
  vec2 q = vec2(p.z, p.y - 0.365);
  float u = clamp((q.x + 0.055) / 0.19, 0.0, 1.0);
  float tall = 0.024 + 0.036 * u * u;
  float edge = q.x - (0.135 - 13.0 * q.y * q.y);
  float rest = max(abs(q.y + 0.008 * u) - tall, -0.062 - q.x);
  float head = max(max(edge, rest), abs(p.x) - 0.030);
  if (head < 0.012) {
    float thick = 0.029 * sqrt(clamp(1.0 - 0.93 * u * u, 0.02, 1.0));
    vec2 s = metalScars(p.zy + seed + 2.0 * sign(p.x), 0.028);
    float rough = 1.0 - smoothstep(0.55, 0.9, u);
    float face = abs(p.x) - thick + 0.0075 * (s.x - 0.3) * rough + 0.0012 * sin(s.y * 14.0) * rough * s.x;
    head = max(face, max(edge, rest) + 0.0030 * metalScars(p.yz * 1.7 + seed, 0.018).x * rough);
    head = length(max(vec2(head, max(edge, rest)) + 0.004, 0.0)) - 0.004 + min(max(head, max(edge, rest)) + 0.004, 0.0);
  }
  metalAdd(head * 0.8, MF_STONE, vec3(-edge, p.y, p.z));
  float under = min(haft, head);
  if (under < 0.02) metalAdd(metalLash(p, under, 0.365, 0.040) * 0.65, MF_SINEW, p);
  // and two broad turns over the stone itself, crossing on its cheeks
  float cross_ = min(abs(q.y - 1.1 * (q.x - 0.014)), abs(q.y + 1.1 * (q.x - 0.014))) - 0.0065;
  float strand = fract((q.y * 0.6 + q.x) * 310.0) - 0.5;
  float over = max(head - 0.0028 - 0.0022 * sqrt(max(1.0 - 4.0 * strand * strand, 0.0)), max(cross_, abs(q.y) - 0.052));
  metalAdd(max(over, abs(q.x - 0.014) - 0.040) * 0.6, MF_SINEW, p);
  metalAdd(max(metalWound(p, 0.0178, 0.0046), abs(p.y - 0.296) - 0.011) * 0.8, MF_CORD, p);
  float glue = metalEgg(p - vec3(0.0, 0.405, 0.0), vec3(0.020, 0.017, 0.024));
  if (glue < 0.01) glue += 0.006 * (n3(p * 160.0 + seed) - 0.5);
  metalAdd(glue * 0.7, MF_PITCH, p);
  float thong = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0176, 0.0055), abs(p.y + 0.010) - 0.052);
  metalAdd(thong * 0.8, MF_LEATHER, p);
}

void metalStonePick(vec3 p, float seed) {
  float haft = metalHaft(p, -0.135, 0.535, 0.0178, seed);
  metalAdd(haft, MF_HAFT, p);
  float z = p.z, au = abs(z) / 0.245;
  vec2 q = vec2(p.x, p.y - 0.470 + 1.20 * z * z);
  // a long stone struck to rough faces, a point at both ends
  float r = 0.033 * max(1.0 - au * au * 0.84, 0.0) * (z < 0.0 ? 0.92 : 1.0);
  vec2 a = abs(q);
  float head = max(max(a.x * 1.15, a.y * 0.90), (a.x + a.y) * 0.74) - r;
  head = max(head, abs(z) - 0.245);
  if (head < 0.014) {
    vec2 s = metalScars(vec2(p.z, p.y + 1.7 * q.x) + seed, 0.026);
    head += 0.0065 * (s.x - 0.4) + 0.0008 * sin(s.y * 13.0) * s.x + 0.0030 * (n3(p * 60.0 + seed) - 0.5);
  }
  metalAdd(head * 0.65, MF_STONE, vec3(0.245 - abs(z), p.y, p.z));
  float under = min(haft, head);
  if (under < 0.02) metalAdd(metalLash(p, under, 0.468, 0.044) * 0.6, MF_SINEW, p);
  metalAdd(max(metalWound(p, 0.0190, 0.0046), abs(p.y - 0.395) - 0.012) * 0.8, MF_CORD, p);
  float thong = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0190, 0.0055), abs(p.y + 0.010) - 0.055);
  metalAdd(thong * 0.8, MF_LEATHER, p);
}

void metalClub(vec3 p, float seed) {
  float y = p.y, u = clamp((y - 0.14) / 0.30, 0.0, 1.0);
  float r = mix(0.0170, 0.046, u * u * (3.0 - 2.0 * u)) + 0.006 * smoothstep(-0.08, -0.12, y);
  float d = max(length(p.xz - vec2(0.0, 0.006 * u)) - r, max(-0.125 - y, y - 0.50));
  d = metalMin(d, metalEgg(p - vec3(0.0, 0.455, 0.006), vec3(0.047, 0.065, 0.047)), 0.020);
  if (d < 0.03) {
    // burls: knobs where branches began
    [[dont_unroll]] for (int i = 0; i < 4; i++) {
      vec3 h = metalRand(seed, 4 + i);
      float t = 1.7 * float(i) + h.x, at = 0.34 + 0.135 * h.y;
      d = metalMin(d, length(p - vec3(0.038 * cos(t), at, 0.038 * sin(t))) - 0.012 - 0.009 * h.z, 0.012);
    }
    d += 0.0085 * (n3(p * 48.0 + seed) - 0.5) * (0.35 + u) + 0.0010 * (n3(p * vec3(150.0, 20.0, 150.0)) - 0.5);
    // the grip is carved: two spirals that cross, between rings
    if (y > -0.075 && y < 0.085) {
      float a = bearing(p.z, p.x) * 0.95493, k = y * 55.0;
      float cut = min(abs(fract(k + a) - 0.5), abs(fract(k - a) - 0.5));
      d += 0.0026 * max(1.0 - cut / 0.14, 0.0);
    }
    d += 0.0030 * max(1.0 - min(abs(y - 0.092), abs(y + 0.082)) / 0.004, 0.0);
  }
  metalAdd(d * 0.7, MF_HAFT, p);
  // a thong through the butt, hanging in a loop
  vec3 t = p - vec3(0.0, -0.118, -0.020);
  float loop = length(vec2(length(t.yz * vec2(0.8, 1.1)) - 0.020, t.x - 0.003 * sin(t.y * 180.0))) - 0.0032;
  metalAdd(loop * 0.8, MF_LEATHER, p);
}

// ---- copper and iron

// an eye: the thick socket of a metal head round the haft
float metalEye(vec3 p, float y, float r, float tall) {
  float d = max(length(p.xz * vec2(1.12, 0.88)) - r, abs(p.y - y) - tall);
  return d - 0.002;
}

// the wedge that holds a head on, seen on top of the haft
void metalWedge(vec3 p, float y) {
  metalAdd(boxTo(p - vec3(0.0, y, 0.0), vec3(0.0030, 0.006, 0.0140), 0.001), MF_STEEL, vec3(1.0, p.y, p.z));
}

void metalHammer(vec3 p, float seed) {
  metalAdd(metalHaft(p, -0.115, 0.322, 0.0160, seed), MF_HAFT, p);
  vec3 q = p - vec3(0.0, 0.290, 0.004);
  // a squat block, waisted at the eye, one face crowned, the other drawn narrower
  float az = abs(q.z);
  float half_ = 0.030 - 0.005 * smoothstep(0.02, 0.05, az) + 0.004 * smoothstep(0.055, 0.078, az) -
                (q.z < 0.0 ? 0.008 * smoothstep(0.02, 0.078, az) : 0.0);
  vec3 b = vec3(abs(q.x) - half_, abs(q.y) - half_, az - 0.078);
  float head = max(max(b.x, b.y), b.z);
  head = max(head, (abs(q.x) + abs(q.y)) * 0.7071 - half_ * 1.22);  // corners hammered off
  head = max(head, length(vec2(length(q.xy) * 0.35, q.z)) - 0.079);
  if (head < 0.01) {
    head += 0.0018 * metalScars(vec2(p.z + p.x, p.y + 0.7 * p.x) + seed, 0.019).x - 0.0010;
    head -= 0.0012 * max(1.0 - abs(q.x) / 0.0022, 0.0);  // the seam of the mould
  }
  metalAdd(head * 0.8, MF_COPPER, vec3(0.079 - az, p.y, p.z));
  metalWedge(p, 0.321);
  float thong = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0170, 0.0058), abs(p.y + 0.015) - 0.070);
  metalAdd(thong * 0.8, MF_LEATHER, p);
}

// which: 0 copper, 1 iron
void metalAxe(vec3 p, int which, float seed) {
  int made = which == 0 ? MF_COPPER : MF_IRON;
  metalAdd(metalHaft(p, -0.118, 0.428, 0.0162, seed), MF_HAFT, p);
  float y = p.y - 0.370, z = p.z;
  float t = clamp((z - 0.012) / 0.11, 0.0, 1.0);
  float edge, rest;
  if (which == 0) {  // a fan: the flat flares into a half moon
    edge = length(vec2(y * 0.92, z - 0.040)) - 0.092;
    rest = max(abs(y) - (0.022 + 0.050 * t * t), 0.004 - z);
  } else {  // bearded: the edge hangs far down below the eye
    edge = length(vec2(y + 0.034, z + 0.060)) - 0.188;
    float top = y - 0.026 - 0.020 * t;
    float low = -0.024 - 0.085 * smoothstep(0.35, 0.95, t) - y;
    rest = max(max(top, low), 0.004 - z);
  }
  float blade = metalSlab(p.x, edge, rest, 0.0105 - 0.004 * t, 0.36);
  float eye = metalEye(p, 0.370, 0.0245, which == 0 ? 0.027 : 0.031);
  // the poll behind the eye
  float poll = boxTo(vec3(p.x, y, z + 0.030), vec3(0.0145, 0.022, 0.016), 0.004);
  float head = metalMin(metalMin(blade, eye, 0.012), poll, 0.008);
  if (head < 0.01) {
    float flats = metalScars(p.zy + seed + 2.0 * sign(p.x), 0.019).x;
    head += 0.0016 * flats * smoothstep(0.004, 0.022, -edge) - 0.0005;
    if (which == 0) head -= 0.0010 * max(1.0 - abs(p.x) / 0.0022, 0.0) * step(-z, 0.035);  // cast seam on the back
  }
  metalAdd(head * 0.8, made, vec3(-edge, p.y, p.z));
  metalWedge(p, 0.427);
  if (which == 0) {
    float x = metalLash(p, metalHaft(p, -0.118, 0.428, 0.0162, seed), 0.312, 0.020);
    metalAdd(x * 0.65, MF_SINEW, p);
    float thong = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0172, 0.0058), abs(p.y + 0.015) - 0.060);
    metalAdd(thong * 0.8, MF_LEATHER, p);
  } else {
    float wrap = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0171, 0.0050), abs(p.y + 0.010) - 0.068);
    metalAdd(wrap * 0.8, MF_LEATHER, p);
    float ring = max(length(p.xz * vec2(1.12, 0.90)) - 0.0192, abs(p.y - 0.308) - 0.010);
    metalAdd(ring - 0.0008, MF_IRON, vec3(1.0, p.y, p.z));
  }
}

void metalPick(vec3 p, int which, float seed) {
  int made = which == 0 ? MF_COPPER : MF_IRON;
  metalAdd(metalHaft(p, -0.138, 0.520, 0.0175, seed), MF_HAFT, p);
  float z = p.z, L = which == 0 ? 0.215 : 0.240, au = min(abs(z) / L, 1.0);
  float bend = which == 0 ? 0.95 : 1.15;
  vec2 q = vec2(p.x, p.y - 0.480 + bend * z * z);
  // square bar drawn to a point at one end; at the other a point (iron) or a chisel edge (copper)
  float r = (which == 0 ? 0.0200 : 0.0175) * (1.0 - 0.90 * au * au * au);
  vec2 half_ = vec2(r, r * 1.08);
  if (which == 0 && z < 0.0) half_ = vec2(r + 0.010 * au * au, mix(r, 0.0025, au * au));
  vec2 a = abs(q) - half_;
  float bar = max(max(a.x, a.y), (abs(q.x) + abs(q.y)) * 0.7071 - 1.18 * r - (which == 0 && z < 0.0 ? 0.012 * au : 0.0));
  bar = max(bar, abs(z) - L);
  float eye = metalEye(p, 0.478, 0.0255, 0.026);
  float head = metalMin(bar * 0.85, eye, 0.014);
  if (head < 0.01) head += 0.0014 * metalScars(p.zy + seed + 3.0 * p.x, 0.016).x - 0.0007;
  metalAdd(head * 0.8, made, vec3(L - abs(z), p.y, p.z));
  metalWedge(p, 0.519);
  if (which == 0) metalAdd(metalLash(p, metalHaft(p, -0.138, 0.520, 0.0175, seed), 0.424, 0.020) * 0.65, MF_SINEW, p);
  else metalAdd(max(length(p.xz * vec2(1.12, 0.90)) - 0.0205, abs(p.y - 0.426) - 0.011) - 0.0008, MF_IRON, vec3(1.0, p.y, p.z));
  float wrap = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0184, 0.0054), abs(p.y + 0.015) - 0.070);
  metalAdd(wrap * 0.8, MF_LEATHER, p);
}

void metalIronKnife(vec3 p, float seed) {
  // the blade: straight thick back, the edge swelling and running up to the point
  float y = p.y, u = clamp((y - 0.060) / 0.195, 0.0, 1.0);
  float belly = 0.017 + 0.004 * sin(u * 3.0) - 0.030 * u * u * u * u;
  float edge = (p.z - belly) * 0.85;
  float back = max(-0.0115 + 0.016 * smoothstep(0.66, 1.0, u) - p.z, max(0.058 - y, y - 0.255));
  float blade = metalSlab(p.x, edge, back, 0.0033, 0.24);
  metalAdd(blade, MF_STEEL, vec3(-edge, p.y, p.z));
  float guard = boxTo(p - vec3(0.0, 0.058, 0.002), vec3(0.0095, 0.0055, 0.020), 0.003);
  metalAdd(guard, MF_IRON, vec3(1.0, p.y, p.z));
  // the tang between two scales of bone, pinned
  float waist = 0.0140 - 0.0022 * sin(clamp((y + 0.085) / 0.135, 0.0, 1.0) * PI) + 0.004 * smoothstep(-0.062, -0.085, y);
  float o = max(abs(p.z) - waist, max(-0.090 - y, y - 0.053));
  float tang = max(o - 0.0008, abs(p.x) - 0.0026);
  metalAdd(tang, MF_IRON, vec3(1.0, p.y, p.z));
  float side = abs(p.x) - 0.0062;
  float scales = max(max(o, abs(side) - 0.0042), 0.0);
  scales = length(max(vec2(o, abs(side) - 0.0042) + 0.0032, 0.0)) - 0.0032 + min(max(o, abs(side) - 0.0042) + 0.0032, 0.0);
  metalAdd(scales * 0.9, MF_BONE, p);
  float py = y + 0.012 - clamp(floor((y + 0.012) / 0.040 + 0.5), -1.0, 1.0) * 0.040;
  float pin = max(length(vec2(py, p.z)) - 0.0033, abs(p.x) - 0.0112);
  metalAdd(pin, MF_STEEL, vec3(1.0, p.y, p.z));
}

void metalSword(vec3 p, float seed) {
  float y = p.y, u = clamp((y - 0.095) / 0.73, 0.0, 1.0);
  float half_ = 0.0265 - 0.006 * u - 0.020 * smoothstep(0.80, 1.0, u) * smoothstep(0.80, 1.0, u);
  float edge = (abs(p.z) - half_) * 0.95;
  float blade = metalSlab(p.x, edge, max(0.085 - y, y - 0.827), 0.0046, 0.22);
  // the fuller: a groove down each face
  float fuller = max(length(vec2(abs(p.x) - 0.0105, p.z)) - 0.0078, max(0.10 - y, y - 0.66));
  blade = max(blade, -fuller);
  metalAdd(blade, MF_STEEL, vec3(-edge, p.y, p.z));
  // cross guard, a little turned up at its ends
  vec3 g = p - vec3(0.0, 0.078 + 2.2 * p.z * p.z, 0.0);
  float guard = boxTo(g, vec3(0.0085 - 0.02 * abs(p.z) * 0.3, 0.0085, 0.095), 0.004);
  guard = metalMin(guard, length(vec3(g.x, g.y, abs(g.z) - 0.095)) - 0.011, 0.006);
  metalAdd(guard * 0.9, MF_IRON, vec3(1.0, p.y, p.z));
  float grip = max(length(p.xz * vec2(1.25, 0.95)) - 0.0150 - 0.002 * sin(clamp((y + 0.072) / 0.14, 0.0, 1.0) * PI),
                   max(-0.072 - y, y - 0.072));
  metalAdd(grip, MF_LEATHER, p);
  float wrap = max(metalWound(p * vec3(1.25, 1.0, 0.95), 0.0160, 0.0090), abs(y) - 0.066);
  metalAdd(wrap * 0.8, MF_LEATHER, p);
  float collar = max(length(p.xz * vec2(1.2, 0.95)) - 0.0178, min(abs(y - 0.067), abs(y + 0.070)) - 0.0035);
  metalAdd(collar - 0.001, MF_STEEL, vec3(1.0, p.y, p.z));
  float pommel = metalEgg(p - vec3(0.0, -0.098, 0.0), vec3(0.017, 0.028, 0.029));
  pommel = max(pommel, abs(p.x) - 0.0135);
  pommel = min(pommel, length(p - vec3(0.0, -0.127, 0.0)) - 0.0075);
  metalAdd(pommel * 0.9, MF_IRON, vec3(1.0, p.y, p.z));
}

void metalSpear(vec3 p, float seed) {
  float y = p.y;
  metalAdd(metalHaft(p, -0.860, 0.620, 0.0168, seed), MF_HAFT, p);
  // the leaf with a rib down it
  float u = clamp((y - 0.695) / 0.215, 0.0, 1.0);
  float half_ = 0.031 * sin(PI * min(0.12 + 0.60 * u, 0.5)) * (1.0 - smoothstep(0.35, 1.0, u) * 0.99);
  float edge = (abs(p.z) - half_) * 0.9;
  float leaf = metalSlab(p.x, edge, max(0.690 - y, y - 0.910), 0.0042, 0.24);
  float rib = max((abs(p.x) * 1.4 + abs(p.z)) * 0.6 - 0.0048 * (1.0 - u), max(0.69 - y, y - 0.90));
  leaf = min(leaf, rib);
  metalAdd(leaf, MF_STEEL, vec3(-edge, p.y, p.z));
  float socket = max(metalCone(p, vec3(0.0, 0.590, 0.0), vec3(0.0, 0.715, 0.0), 0.0188, 0.0080), 0.585 - y);
  if (socket < 0.01) socket += 0.0010 * metalScars(p.zy + p.x, 0.012).x - 0.0005;
  metalAdd(socket, MF_IRON, vec3(1.0, p.y, p.z));
  // langets down the shaft, riveted
  float lang = max(max(abs(abs(p.x) - 0.0150) - 0.0022, abs(p.z) - 0.0060 + 0.02 * max(0.50 - y, 0.0)), max(0.445 - y, y - 0.60));
  metalAdd(lang, MF_IRON, vec3(1.0, p.y, p.z));
  float ry = y - 0.475 - clamp(floor((y - 0.475) / 0.055 + 0.5), 0.0, 2.0) * 0.055;
  metalAdd(max(length(vec2(ry, p.z)) - 0.0034, abs(p.x) - 0.0188), MF_STEEL, vec3(1.0, p.y, p.z));
  float wrap = max(metalWound(p * vec3(1.14, 1.0, 0.90), 0.0168, 0.0058), abs(y) - 0.095);
  metalAdd(wrap * 0.8, MF_LEATHER, p);
  float tie = max(metalWound(p, 0.0168, 0.0044), min(abs(y - 0.425), abs(y + 0.30)) - 0.012);
  metalAdd(tie * 0.8, MF_SINEW, p);
  float shoe = max(metalCone(p, vec3(0.0, -0.875, 0.0), vec3(0.0, -0.805, 0.0), 0.006, 0.0215), -0.875 - y);
  metalAdd(max(shoe, y + 0.805), MF_IRON, vec3(1.0, p.y, p.z));
}

// pose: drawn or not; drawn, a bolt lies in the groove
void metalCrossbow(vec3 p, float seed, float pose) {
  float draw = clamp(pose, 0.0, 1.0);
  // the stock: deep at the shoulder, waisted at the hand, a groove along the top
  float z = p.z;
  float top = 0.028 - 0.016 * smoothstep(-0.16, -0.42, z);
  float low = -0.012 - 0.066 * smoothstep(-0.14, -0.40, z) - 0.014 * smoothstep(0.02, 0.10, z) * smoothstep(0.30, 0.18, z);
  float wide = 0.0215 - 0.004 * smoothstep(-0.02, -0.10, z) * smoothstep(-0.24, -0.14, z);
  vec2 s = vec2(abs(p.x) - wide, max(p.y - top, low - p.y)) + 0.009;
  float stock = length(max(s, 0.0)) + min(max(s.x, s.y), 0.0) - 0.009;
  stock = max(stock, max(-0.420 - z, z - 0.315));
  stock = max(stock, -max(length(vec2(p.x, p.y - 0.031)) - 0.0062, -0.02 - z));
  if (stock < 0.01) stock += 0.0008 * (n3(p * vec3(160.0, 160.0, 20.0) + seed) - 0.5);
  metalAdd(stock * 0.85, MF_STOCK, p);
  // the prod: a bar of iron across the front, its ends drawn back
  float ax = abs(p.x), u = clamp(ax / 0.320, 0.0, 1.0);
  float zc = 0.292 - (0.038 + 0.045 * draw) * u * u;
  float limb = max(max(abs(p.z - zc) - 0.0115 * (1.0 - 0.45 * u), abs(p.y - 0.008) - 0.0180 * (1.0 - 0.45 * u)), ax - 0.320);
  metalAdd((limb - 0.0015) * 0.8, MF_IRON, vec3(1.0, p.y, p.x));
  float bind = max(boxTo(p - vec3(0.0, 0.006, 0.293), vec3(0.028, 0.030, 0.014), 0.008),
                   -(min(abs(ax - 0.010), abs(ax - 0.022)) - 0.0012));
  metalAdd(bind * 0.8, MF_SINEW, p);
  float m = length(vec2(ax - 0.313, p.z - (0.292 - 0.036 - 0.045 * draw))) - 0.0095;
  metalAdd(max(m, abs(p.y - 0.008) - 0.012), MF_SINEW, p);
  // the string, from tip to tip, back to the nut when drawn
  float tipZ = 0.292 - 0.040 - 0.045 * draw, nutZ = mix(tipZ, 0.000, draw);
  float line = rodTo(vec3(ax, p.y, p.z), vec3(0.314, 0.012, tipZ), vec3(0.0, 0.032, nutZ), 0.0032);
  metalAdd(line, MF_ROPE, vec3(ax * 3.0, p.y, p.z));
  // nut, trigger lever and the stirrup for the foot
  metalAdd(max(length(vec2(p.y - 0.026, p.z + 0.010)) - 0.0115, abs(p.x) - 0.012), MF_BONE, p);
  float lever = min(rodTo(p, vec3(0.0, -0.014, -0.015), vec3(0.0, -0.052, -0.055), 0.0042),
                    rodTo(p, vec3(0.0, -0.052, -0.055), vec3(0.0, -0.060, -0.150), 0.0036));
  metalAdd(lever, MF_IRON, vec3(1.0, p.y, p.z));
  vec3 r = p - vec3(0.0, 0.006, 0.340);
  float stirrup = length(vec2(length(r.xz * vec2(0.85, 1.3)) - 0.038, r.y)) - 0.0052;
  metalAdd(max(stirrup, -0.028 - r.z) * 0.8, MF_IRON, vec3(1.0, p.y, p.z));
  float plate = max(stock - 0.0016, abs(z - 0.305) - 0.012);
  metalAdd(plate * 0.8, MF_IRON, vec3(1.0, p.y, p.z));
  if (draw > 0.9) {
    vec3 b = p - vec3(0.0, 0.0345, 0.150);
    metalAdd(max(length(b.xy) - 0.0050, abs(b.z) - 0.140), MF_PLANK, p);
    float tip = max((abs(b.x) + abs(b.y)) * 0.7071 - 0.0090 * clamp((0.190 - b.z) / 0.045, 0.0, 1.0), 0.135 - b.z);
    metalAdd(tip * 0.8, MF_STEEL, vec3(1.0, p.y, p.z));
    float vane = max(abs(b.y) - 0.0008, max(abs(b.x) - 0.017 * smoothstep(-0.150, -0.115, b.z), abs(b.z + 0.105) - 0.038));
    metalAdd(vane, MF_FEATHER, p);
  }
}

// held by its ring; the light hangs below the hand
void metalLantern(vec3 p, float seed) {
  float ring = length(vec2(length(p.xy - vec2(0.0, -0.002)) - 0.024, p.z)) - 0.0042;
  metalAdd(ring, MF_IRON, vec3(1.0, p.y, p.z));
  metalAdd(rodTo(p, vec3(0.0, -0.026, 0.0), vec3(0.0, -0.062, 0.0), 0.0045), MF_IRON, vec3(1.0, p.y, p.x));
  float a = bearing(p.z, p.x);
  float R = length(p.xz);
  float six = R * cos(mod(a + 0.5236, 1.0472) - 0.5236);  // six-sided
  // the hat: a peaked cap with a vent
  float cap = max(six - clamp((-0.055 - p.y) * 1.5 + 0.012, 0.0, 0.070), max(p.y + 0.055, -0.100 - p.y));
  metalAdd(cap * 0.55, MF_IRON, vec3(1.0, p.y, p.x));
  float rim = max(abs(six - 0.066) - 0.004, abs(p.y + 0.100) - 0.0055);
  float base = max(six - 0.064, abs(p.y + 0.262) - 0.012);
  float foot = max(abs(six - 0.052) - 0.006, abs(p.y + 0.282) - 0.010);
  metalAdd(min(min(rim, base), foot) - 0.001, MF_IRON, vec3(1.0, p.y, p.x));
  // posts at the corners and a guard band
  float t = mod(a, 1.0472) - 0.5236;
  vec2 post = vec2(R * cos(t) - 0.0650, R * sin(t));
  float posts = max(length(post) - 0.0045, abs(p.y + 0.180) - 0.082);
  float band = max(abs(six - 0.0580) - 0.0028, abs(p.y + 0.180) - 0.0042);
  metalAdd(min(posts, band), MF_IRON, vec3(1.0, p.y, p.x));
  float horn = max(abs(six - 0.0520) - 0.0022, abs(p.y + 0.178) - 0.076);
  metalAdd(horn, MF_HORN, vec3(t * R, p.y + 0.215, a));
}

void metalTongs(vec3 p, float seed) {
  float d = 1e3;
  [[dont_unroll]] for (int i = 0; i < 2; i++) {
    float s = i == 0 ? 1.0 : -1.0;
    vec3 q = vec3(p.x - s * 0.0048, p.y, p.z * s);
    // a rein from below, crossing at the rivet, then the jaw coming in to bite
    float k = metalCone(q, vec3(0.0, -0.125, 0.046), vec3(0.0, 0.050, 0.022), 0.0060, 0.0065);
    k = min(k, metalCone(q, vec3(0.0, 0.050, 0.022), vec3(0.0, 0.210, -0.004), 0.0065, 0.0095));
    k = min(k, metalCone(q, vec3(0.0, 0.210, -0.004), vec3(0.0, 0.265, -0.030), 0.0095, 0.0075));
    k = min(k, metalCone(q, vec3(0.0, 0.265, -0.030), vec3(0.0, 0.345, -0.009), 0.0075, 0.0055));
    d = min(d, k);
  }
  if (d < 0.01) d += 0.0012 * metalScars(p.zy + p.x, 0.012).x - 0.0006;
  metalAdd(d * 0.85, MF_IRON, vec3(1.0, p.y, p.z));
  metalAdd(max(length(vec2(p.y - 0.210, p.z + 0.004)) - 0.0095, abs(p.x) - 0.0165) - 0.001, MF_STEEL, vec3(1.0, p.y, p.z));
}

// ---- the bar on the anvil

// the outline seen from above (x, z) and the half thickness of each thing a bar may become: 0 knife, 1 axe head, 2 pick head,
// 3 sword blade, 4 spear head, 5 nails, 6 lantern
float metalShape(vec3 p, int what, out float thick) {
  float x = p.x, z = p.z, out2;
  thick = 0.0055;
  if (what == 0) {
    float u = clamp((x + 0.045) / 0.185, 0.0, 1.0);
    float tang = max(abs(z) - 0.008, max(-0.140 - x, x + 0.040));
    float blade = max(z - (0.022 + 0.004 * sin(u * 3.0) - 0.034 * u * u * u * u), -0.017 + 0.026 * smoothstep(0.6, 1.0, u) - z);
    out2 = min(tang, max(blade * 0.85, max(-0.045 - x, x - 0.140)));
    thick = 0.0045;
  } else if (what == 1) {
    float u = clamp((x + 0.055) / 0.125, 0.0, 1.0);
    float side = abs(z) - (0.022 + 0.048 * u * u);
    out2 = max(max(side * 0.85, -0.075 - x), length(vec2(x - 0.000, z * 0.85)) - 0.082);
    out2 = max(out2, 0.014 - length(vec2(x + 0.040, z)));  // the eye punched
    thick = 0.012 - 0.008 * u;
  } else if (what == 2) {
    float u = clamp(abs(x) / 0.215, 0.0, 1.0);
    float zc = z - 0.040 * u * u + 0.012;
    out2 = max(abs(zc) - 0.019 * (1.0 - 0.86 * u * u), abs(x) - 0.215) * 0.9;
    out2 = min(out2, length(vec2(x, zc)) - 0.028);
    out2 = max(out2, 0.010 - length(vec2(x, zc)));
    thick = 0.0125 * (1.0 - 0.6 * u * u);
  } else if (what == 3) {
    float u = clamp((x + 0.22) / 0.58, 0.0, 1.0);
    float half_ = 0.0250 - 0.006 * u - 0.020 * square(smoothstep(0.82, 1.0, u));
    float blade = max(abs(z) - half_, max(-0.22 - x, x - 0.36));
    float tang = max(abs(z) - 0.008, max(-0.355 - x, x + 0.21));
    out2 = min(blade, tang);
    thick = 0.0048;
  } else if (what == 4) {
    float u = clamp((x + 0.015) / 0.185, 0.0, 1.0);
    float half_ = 0.036 * sin(PI * min(0.12 + 0.62 * u, 0.5)) * (1.0 - smoothstep(0.35, 1.0, u));
    float leaf = max(abs(z) - half_, max(-0.015 - x, x - 0.170));
    float socket = max(abs(z) - mix(0.018, 0.009, clamp((x + 0.14) / 0.125, 0.0, 1.0)), max(-0.140 - x, x));
    out2 = min(leaf, socket);
    thick = x < -0.01 ? 0.010 : 0.0055;
  } else if (what == 5) {
    float i = clamp(floor(z / 0.030 + 0.5 + 0.5) - 0.5, -1.5, 1.5);
    float zz = z - i * 0.030;
    float u = clamp((x + 0.07) / 0.15, 0.0, 1.0);
    float shank = max(abs(zz) - 0.0055 * (1.0 - 0.85 * u), max(-0.070 - x, x - 0.080));
    float head = max(abs(zz) - 0.011, abs(x + 0.074) - 0.0065);
    out2 = min(shank, head);
    thick = 0.0050 * (1.0 - 0.6 * u);
  } else {
    // the lantern: a plate with its three windows punched, to be folded round
    float plate = max(abs(x) - 0.100, abs(z) - 0.055);
    float cx = x - 0.060 * clamp(floor(x / 0.060 + 0.5), -1.0, 1.0);
    out2 = max(plate, -max(abs(cx) - 0.019, abs(z) - 0.036));
    thick = 0.0032;
  }
  return out2;
}

// pose: 2 x what it becomes, plus how far it has come (0 to 1)
void metalHotbar(vec3 p, float seed, float pose) {
  int what = clamp(int(pose / 2.0), 0, 6);
  float f = clamp(pose - 2.0 * float(what), 0.0, 1.0);
  float thick;
  float outline = metalShape(p, what, thick);
  // the bar as it came out of the fire, drawing out and flattening blow by blow
  float bar = max(abs(p.x) - 0.105, abs(p.z) - 0.019);
  float flat_ = mix(0.017, thick, smoothstep(0.0, 0.8, f));
  float o = mix(bar, outline, smoothstep(0.0, 1.0, f));
  float y = p.y - flat_ - 0.001;
  vec2 s = vec2(o, abs(y) - flat_) + 0.0035;
  float d = length(max(s, 0.0)) + min(max(s.x, s.y), 0.0) - 0.0035;
  if (d < 0.008) {
    float dents = metalScars(p.xz + seed + sign(y) * 0.7, 0.021).x;
    d += (0.0008 + 0.0018 * sin(PI * clamp(f, 0.08, 0.92))) * (dents - 0.3);
  }
  metalAdd(d * 0.7, MF_HOT, vec3(p.x, abs(y) / max(flat_, 0.002), -o));
}

// ---- what is dug, gathered and made

// a broken lump: r its half sizes, n faces struck off it
float metalLump(vec3 p, vec3 r, float seed, int n) {
  float d = metalEgg(p, r);
  [[dont_unroll]] for (int i = 0; i < n; i++) {
    vec3 h = metalRand(seed, 10 + i), v = normalize(h - 0.5);
    d = max(d, dot(p, v) - (0.60 + 0.30 * metalRand(seed, 30 + i).x) * length(v * r));
  }
  return d;
}

// which: 0 copper, 1 iron, 2 coal
void metalOre(vec3 p, int which, float seed) {
  float big = which == 2 ? 0.88 : 1.0;
  vec3 r = vec3(0.115, 0.082, 0.105) * big;
  vec3 q = p - vec3(-0.008, r.y * 0.90, 0.0);
  float d = metalLump(q, r, seed, which == 2 ? 14 : 9);
  // and a smaller piece that broke off beside it
  vec3 q2 = p - vec3(0.085 * big, 0.030 * big, 0.070 * big);
  d = min(d, metalLump(q2, vec3(0.044, 0.033, 0.040) * big, seed + 31.0, 8));
  if (d > 0.025) {
    metalAdd(d * 0.8, MF_ROCK, p);
    return;
  }
  if (which == 2) {  // coal breaks into bright flat steps
    d += 0.008 * (n3(q * 38.0 + seed) - 0.5) + 0.003 * (n3(q * 90.0) - 0.5);
    metalAdd(d * 0.55, MF_COAL, p);
    return;
  }
  d += 0.020 * (n3(q * 26.0 + seed) - 0.5) + 0.008 * (n3(q * 70.0) - 0.5);
  if (which == 0) {
    metalAdd(d * 0.7, MF_ROCK, p);
    float where_ = 0.45 * n3(q * 24.0 + seed + 3.0) + 0.55 * n3(q * 75.0);
    // the green crust in little grapes, in patches over part of it
    float crust = d - 0.0015 - 0.0050 * n3(q * 120.0);
    metalAdd(max(crust, (0.61 - where_) * 0.07) * 0.55, MF_MALACHITE, p);
    // wires and knobs of native copper
    float nat = d - 0.0022 - 0.004 * n3(q * 90.0);
    metalAdd(max(nat, (0.67 - n3(q * 27.0 + seed + 11.0)) * 0.10) * 0.6, MF_NATIVE, p);
  } else {
    // heavy rounded kidneys
    float knob = n3(q * 44.0 + seed);
    metalAdd((d - 0.009 * knob + 0.004) * 0.65, MF_RUSTORE, p);
  }
}

void metalClay(vec3 p, float seed) {
  vec3 q = p - vec3(0.0, 0.052, 0.0);
  float d = metalEgg(q, vec3(0.105, 0.064, 0.085));
  d = metalMin(d, metalEgg(q - vec3(0.052, -0.016, 0.028), vec3(0.060, 0.042, 0.052)), 0.022);
  d = metalMin(d, metalEgg(q - vec3(-0.050, -0.022, -0.020), vec3(0.058, 0.036, 0.062)), 0.026);
  if (d < 0.03) {
    d += 0.012 * (n3(q * 26.0 + seed) - 0.5) + 0.0022 * (n3(q * 95.0) - 0.5);
    // where fingers pressed
    [[dont_unroll]] for (int i = 0; i < 3; i++) {
      float x = -0.034 + 0.031 * float(i);
      d = max(d, -(rodTo(q, vec3(x, 0.068, -0.045), vec3(x + 0.012, 0.058, 0.034), 0.0130)));
    }
    d = max(d, -(length(q - vec3(0.030, 0.035, 0.093)) - 0.028));  // the thumb
  }
  metalAdd(max(d, -p.y) * 0.8, MF_CLAY, p);
}

void metalCharcoal(vec3 p, float seed) {
  [[dont_unroll]] for (int i = 0; i < 6; i++) {
    vec3 h = metalRand(seed, 40 + i);
    float a = 2.3 * float(i) + 2.0 * h.x, r = 0.016 + 0.010 * h.y, len = 0.040 + 0.035 * h.z;
    vec3 at = vec3(0.060 * cos(a * 1.3) * (i < 4 ? 1.0 : 0.2), r + (i < 4 ? 0.0 : 0.034), 0.050 * sin(a * 1.3) * (i < 4 ? 1.0 : 0.2));
    vec3 q = p - at;
    float far = length(q) - len - r;
    if (far > 0.02) {
      metalAdd(far, MF_CHARCOAL, p);
      continue;
    }
    q.xz = turned(q.xz, a);
    float d = max(length(q.yz) - r, abs(q.x) - len);
    // lumpy and broken, the cracks are in the colour
    d += 0.0050 * (n3(q * vec3(60.0, 85.0, 85.0) + seed) - 0.5);
    metalAdd(d * 0.6, MF_CHARCOAL, vec3(q.x, q.y, len - abs(q.x)));
  }
}

void metalBar(vec3 p, int which, float seed) {
  // cast in an open mould: sides that slope, chamfered, the top sunk as it cooled
  vec3 a = abs(p - vec3(0.0, 0.0245, 0.0));
  float lean = (p.y - 0.0245) * 0.34;
  float d = max(max(a.x - 0.098 + lean, a.z - 0.042 + lean), a.y - 0.0235);
  d = max(d, max((a.x + a.y) * 0.7071 - 0.082 + lean * 0.7, (a.z + a.y) * 0.7071 - 0.0425 + lean * 0.7));
  if (d < 0.012) {
    d += 0.0035 * max(1.0 - square((p.x) / 0.060) - square(p.z / 0.020), 0.0) * step(0.035, p.y);
    d += 0.0022 * (n3(p * 55.0 + seed) - 0.5) + 0.0006 * (n3(p * 190.0) - 0.5);
    // the maker's marks: a row of punched dots
    float x = p.x - clamp(floor(p.x / 0.016 + 0.5), -1.0, 1.0) * 0.016;
    d += 0.0022 * max(1.0 - length(vec2(x, p.z)) / 0.0048, 0.0) * step(0.03, p.y);
  }
  metalAdd(d * 0.8, which == 0 ? MF_COPPER : MF_IRON, vec3(1.0, p.y, p.z));
}

void metalNails(vec3 p, float seed) {
  [[dont_unroll]] for (int i = 0; i < 11; i++) {
    vec3 h = metalRand(seed, 60 + i);
    float a = 1.9 * float(i) + 3.0 * h.x;
    vec3 q = p - vec3(0.038 * (h.y - 0.5) * 2.0, 0.0050 + 0.0036 * float(i), 0.038 * (h.z - 0.5) * 2.0);
    if (dot(q, q) > 0.0036) {
      metalAdd(length(q) - 0.055, MF_IRON, vec3(1.0, p.y, p.z));
      continue;
    }
    q.xz = turned(q.xz, a);
    q.xy = turned(q.xy, 0.22 * (h.x - 0.5));
    float r = 0.0040 * clamp((0.040 - q.x) / 0.030, 0.12, 1.0);
    float d = max(max(abs(q.y), abs(q.z)) - r, abs(q.x) - 0.040);
    d = min(d, boxTo(q + vec3(0.041, 0.0, 0.0), vec3(0.0028, 0.0085, 0.0085), 0.0015));
    metalAdd(d * 0.85, MF_IRON, vec3(1.0, p.y, p.z));
  }
}

void metalRope(vec3 p, float seed) {
  float R = length(p.xz), a = bearing(p.z, p.x);
  float d = 1e3, along = 0.0, round_ = 0.0;
  // turns lying on one another, none quite on the last
  [[dont_unroll]] for (int i = 0; i < 7; i++) {
    vec3 h = metalRand(seed, 80 + i);
    int layer = i / 3;
    float rr = 0.098 + 0.030 * float(i % 3) - 0.012 * float(layer) + 0.007 * sin(a * 2.0 + 6.28 * h.x);
    float y = 0.015 + 0.0245 * float(layer) + 0.004 * sin(a * 3.0 + 6.28 * h.y);
    vec2 v = vec2(R - rr, p.y - y);
    float k = length(v) - 0.0130;
    if (k < d) {
      d = k;
      along = a * rr + float(i);
      round_ = bearing(v.y, v.x);
    }
  }
  // three strands twisted
  if (d < 0.008) d += 0.0028 * abs(sin(along * 135.0 + round_ * 1.5)) - 0.0018;
  metalAdd(d * 0.6, MF_ROPE, vec3(along, p.y, round_));
  float tail = min(metalCone(p, vec3(0.152, 0.018, 0.0), vec3(0.172, 0.013, 0.085), 0.0125, 0.0120),
                   metalCone(p, vec3(0.172, 0.013, 0.085), vec3(0.118, 0.012, 0.165), 0.0120, 0.0105));
  if (tail < 0.008) tail += 0.0028 * abs(sin((p.x + p.z) * 260.0 + p.y * 200.0)) - 0.0018;
  metalAdd(tail * 0.6, MF_ROPE, p);
}

void metalPlanks(vec3 p, float seed) {
  [[dont_unroll]] for (int i = 0; i < 4; i++) {
    vec3 h = metalRand(seed, 90 + i);
    // two below side by side, two on top across the gap
    float level = i < 2 ? 0.0 : 1.0;
    float z = i < 2 ? (i == 0 ? -0.058 : 0.060) : i == 2 ? -0.040 : 0.064;
    vec3 q = p - vec3(0.050 * (h.x - 0.5), 0.0175 + 0.036 * level, z);
    q.xz = turned(q.xz, 0.04 * (h.y - 0.5) + 0.05 * level * (h.z - 0.3));
    float d = boxTo(q, vec3(0.550, 0.0170, 0.055), 0.0035);
    if (d < 0.008) d += 0.0014 * (n3(q * vec3(9.0, 60.0, 60.0) + float(i)) - 0.5) + 0.0006 * sin(q.x * 190.0 + 3.0 * h.x);
    metalAdd(d * 0.85, abs(q.x) > 0.546 ? MF_ENDGRAIN : MF_PLANK, vec3(q.x + float(i), q.y + 3.0 * h.z, q.z));
  }
}

void metalHide(vec3 p, float seed) {
  float wave = 0.006 * sin(p.x * 17.0 + seed) + 0.004 * sin(p.z * 29.0);
  float d = 1e3;
  [[dont_unroll]] for (int i = 0; i < 3; i++) {
    float y = 0.0090 + 0.0185 * float(i);
    float wx = 0.160 - 0.012 * float(i) + 0.008 * sin(p.z * 23.0 + float(i) * 2.0),
          wz = 0.112 - 0.008 * float(i) + 0.007 * sin(p.x * 31.0 + float(i));
    d = min(d, boxTo(p - vec3(0.004 * float(i), y + wave * 0.5 * float(i), 0.0), vec3(wx, 0.0075, wz), 0.0072));
  }
  // the fold that joins them
  d = min(d, max(length(vec2(p.x + 0.150, p.y - 0.022 - wave * 0.5)) - 0.021, abs(p.z) - 0.105));
  if (d < 0.01) d += 0.0022 * (n3(p * 60.0 + seed) - 0.5);
  metalAdd(d * 0.7, MF_LEATHER, p);
}

float metalBoneShape(vec3 p, float len, float r) {
  float u = clamp(p.x / len, -1.0, 1.0);
  float d = length(p.yz) - r * (0.72 + 0.55 * u * u * u * u);
  d = max(d, abs(p.x) - len);
  d = metalMin(d, length(p - vec3(len, 0.004, r * 0.72)) - r * 1.05, r);
  d = metalMin(d, length(p - vec3(len, 0.0, -r * 0.65)) - r * 0.92, r);
  d = metalMin(d, length(p - vec3(-len, 0.003, 0.0)) - r * 1.35, r * 1.3);
  return d;
}

void metalBoneThing(vec3 p, float seed) {
  float d = metalBoneShape(p - vec3(0.0, 0.026, -0.012), 0.135, 0.0180);
  vec3 q = p - vec3(0.020, 0.014, 0.042);
  q.xz = turned(q.xz, 0.45);
  d = min(d, metalBoneShape(q, 0.080, 0.0100));
  if (d < 0.008) d += 0.0016 * (n3(p * 120.0 + seed) - 0.5);
  metalAdd(d * 0.75, MF_BONE, p);
}

// a crossbow bolt, centred, its head up (+y)
void metalBoltThing(vec3 p, float seed) {
  metalAdd(max(length(p.xz) - 0.0055, max(-0.160 - p.y, p.y - 0.125)), MF_PLANK, p.yxz);
  float tip = max((abs(p.x) + abs(p.z)) * 0.7071 - 0.0100 * clamp((0.168 - p.y) / 0.040, 0.0, 1.0), 0.118 - p.y);
  metalAdd(tip * 0.8, MF_STEEL, vec3(0.168 - p.y, p.y, p.z));
  metalAdd(max(metalWound(p, 0.0058, 0.0028), abs(p.y - 0.112) - 0.009) * 0.8, MF_SINEW, p);
  float vw = 0.019 * smoothstep(-0.165, -0.140, p.y) * smoothstep(-0.075, -0.125, p.y);
  float vane = max(min(max(abs(p.z) - 0.0009, abs(p.x) - vw), max(abs(p.x) - 0.0009, abs(p.z) - vw)),
                   abs(p.y + 0.118) - 0.045);
  metalAdd(vane * 0.9, MF_FEATHER, p);
}

void metalPageThing(vec3 p, float seed) {
  // the sheet: it has lain in the wet and curls at one corner
  vec3 q = p;
  q.xz = turned(q.xz, 0.18);
  float curl = 0.050 * square(max(q.x - 0.030, 0.0) / 0.080) * smoothstep(-0.02, 0.12, q.z) +
               0.004 * sin(q.x * 55.0) * sin(q.z * 37.0);
  float sheet = max(abs(q.y - 0.0055 - curl) - 0.0012, max(abs(q.x) - 0.098, abs(q.z) - 0.135));
  if (sheet < 0.01) sheet = max(sheet, (abs(q.x) - 0.094 + 0.010 * (n3(q * 70.0 + seed) - 0.5)) * 0.7);
  metalAdd(sheet * 0.6, MF_PAGE, vec3(q.x, q.z, 0.0));
  vec3 s = p - vec3(-0.050, 0.034, -0.082);
  float stone = metalLump(s, vec3(0.052, 0.036, 0.044), seed, 6);
  if (stone < 0.015) stone += 0.008 * (n3(s * 40.0 + seed) - 0.5);
  metalAdd(stone * 0.8, MF_ROCK, p);
}

float kindDist(int kind, vec3 p, float seed, float pose) {
  // from well outside, the box is near enough and costs nothing
  vec3 low, high;
  metalBox(kind, low, high);
  vec3 o = max(low - p, p - high);
  float far = length(max(o, 0.0));
  gearNear = 1e3;
  gearPart = MF_HAFT;
  metalU = p;
  if (far > 0.05) return far;
  if (kind == METAL_CLUB) metalClub(p, seed);
  else if (kind == METAL_HAMMER) metalHammer(p, seed);
  else if (kind == METAL_COPPER_AXE) metalAxe(p, 0, seed);
  else if (kind == METAL_COPPER_PICK) metalPick(p, 0, seed);
  else if (kind == METAL_IRON_KNIFE) metalIronKnife(p, seed);
  else if (kind == METAL_IRON_AXE) metalAxe(p, 1, seed);
  else if (kind == METAL_IRON_PICK) metalPick(p, 1, seed);
  else if (kind == METAL_SWORD) metalSword(p, seed);
  else if (kind == METAL_IRON_SPEAR) metalSpear(p, seed);
  else if (kind == METAL_CROSSBOW) metalCrossbow(p, seed, pose);
  else if (kind == METAL_LANTERN) metalLantern(p, seed);
  else if (kind == METAL_KNIFE) metalKnife(p, seed);
  else if (kind == METAL_AXE) metalStoneAxe(p, seed);
  else if (kind == METAL_PICK) metalStonePick(p, seed);
  else if (kind == METAL_TONGS) metalTongs(p, seed);
  else if (kind == METAL_HOTBAR) metalHotbar(p, seed, pose);
  else if (kind <= METAL_COAL) metalOre(p, kind - METAL_COPPER_ORE, seed);
  else if (kind == METAL_CLAY) metalClay(p, seed);
  else if (kind == METAL_CHARCOAL) metalCharcoal(p, seed);
  else if (kind <= METAL_IRON_BAR) metalBar(p, kind - METAL_COPPER_BAR, seed);
  else if (kind == METAL_NAILS) metalNails(p, seed);
  else if (kind == METAL_ROPE) metalRope(p, seed);
  else if (kind == METAL_PLANK) metalPlanks(p, seed);
  else if (kind == METAL_LEATHER) metalHide(p, seed);
  else if (kind == METAL_BONE) metalBoneThing(p, seed);
  else if (kind == METAL_BOLT) metalBoltThing(p, seed);
  else metalPageThing(p, seed);
  int cuts = int(seed / 100.0);
  if (cuts > 0 && kind <= METAL_PICK && gearNear < 0.008 && length(p.xz) < 0.045) {
    [[dont_unroll]] for (int i = 0; i < min(cuts, 3); i++)
      gearNear += 0.0026 * max(1.0 - abs(p.y - 0.062 + 0.014 * float(i)) / 0.0034, 0.0);
  }
  return gearNear;
}

// ---- what it is made of

// the colour of each part and nothing else: all that shows from far off
vec3 kindFlat(int made, int kind, float seed) {
  if (made < 16) return vec3(0.12, 0.09, 0.06);
  const vec3 C[MF_COUNT - 16] = vec3[](
      vec3(0.06, 0.052, 0.045), vec3(0.17, 0.10, 0.048), vec3(0.16, 0.12, 0.062), vec3(0.19, 0.13, 0.065),
      vec3(0.012, 0.009, 0.007), vec3(0.11, 0.11, 0.095), vec3(0.42, 0.18, 0.09), vec3(0.075, 0.070, 0.066),
      vec3(0.32, 0.31, 0.29), vec3(0.45, 0.38, 0.25), vec3(0.11, 0.055, 0.025), vec3(0.24, 0.18, 0.09),
      vec3(0.26, 0.17, 0.085), vec3(0.22, 0.14, 0.07), vec3(0.06, 0.055, 0.052), vec3(0.12, 0.11, 0.095),
      vec3(0.02, 0.15, 0.09), vec3(0.45, 0.20, 0.09), vec3(0.17, 0.065, 0.030), vec3(0.012, 0.012, 0.013),
      vec3(0.22, 0.12, 0.065), vec3(0.016, 0.015, 0.014), vec3(0.45, 0.28, 0.11), vec3(0.45, 0.40, 0.29),
      vec3(0.12, 0.10, 0.08), vec3(0.11, 0.055, 0.025));
  return C[made - 16];
}

// hammered or cast metal: dents seen only in the light, rgb of the tilt
vec3 metalDents(vec3 w, vec3 n, float cell, float depth, float foot) {
  float fine = clamp(2.0 - 3.0 * foot / cell, 0.0, 1.0);
  if (fine <= 0.0) return vec3(0.0);
  vec2 q = abs(n.x) > 0.6 ? w.zy : abs(n.y) > 0.6 ? w.xz : w.xy;
  float e = 0.12 * cell, here = metalScars(q, cell).x;
  vec2 s = vec2(metalScars(q + vec2(e, 0.0), cell).x, metalScars(q + vec2(0.0, e), cell).x) - here;
  s *= depth * fine / e;
  s /= max(1.0, 2.5 * length(s));
  vec3 g = abs(n.x) > 0.6 ? vec3(0.0, s.y, s.x) : abs(n.y) > 0.6 ? vec3(s.x, 0.0, s.y) : vec3(s.x, s.y, 0.0);
  return g - n * dot(g, n);
}

// the colours steel takes as it is warmed: straw, brown, violet, blue
vec3 metalTemper(float t) {
  vec3 c = mix(vec3(0.52, 0.38, 0.14), vec3(0.34, 0.14, 0.07), smoothstep(0.15, 0.4, t));
  c = mix(c, vec3(0.17, 0.08, 0.24), smoothstep(0.4, 0.65, t));
  return mix(c, vec3(0.08, 0.14, 0.34), smoothstep(0.65, 0.9, t));
}

GearLook kindLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
#ifndef GEAR_PART_KNOWN
  kindDist(kind, p, seed, pose);
#endif
  int made = gearPart;
  vec3 u = metalU;
  GearLook g = GearLook(vec3(0.2), 0.8, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
  vec3 w = p + 9.0 * metalRand(seed, 3);
  float cloud = n3(w * 13.0), blot = n3(w * 43.0), grain = gearFine(w, 170.0, foot);
  vec3 f = vec3(90.0);
  float depth = 0.0006, soil = 0.0;

  if (made == MF_FLINT) {
    vec2 s = metalScars(vec2(u.y + seed, u.z * 0.8) + 3.1 * sign(p.x), 0.016);
    float ripple = 0.5 + 0.5 * sin(s.y * 24.0);
    g.alb = mix(vec3(0.016, 0.015, 0.015), vec3(0.10, 0.082, 0.060), smoothstep(0.35, 0.75, n3(w * 48.0)));
    g.alb *= 0.8 + 0.35 * mix(0.5, ripple, clamp(2.0 - foot * 900.0, 0.0, 1.0)) * s.x + 0.9 * square(1.0 - s.x);
    g.alb = mix(g.alb, vec3(0.30, 0.25, 0.17), smoothstep(0.60, 0.68, n3(w * 33.0 + 4.0)) * 0.8);  // the white skin left
    // thin at the edge the light comes through, amber
    float thin = 1.0 - smoothstep(0.0012, 0.0060, u.x);
    g.alb = mix(g.alb, vec3(0.32, 0.17, 0.055), thin * 0.75);
    g.glow = vec3(0.020, 0.009, 0.002) * thin;
    g.rough = 0.22 + 0.15 * blot;
    f = vec3(220.0);
    depth = 0.00025;
  } else if (made == MF_HAFT) {
    // grey brown, long grain, each scraped flat its own tone
    float bend = 0.012 * n3(w * vec3(20.0, 7.0, 20.0));
    float line = gearFine((w + bend) * vec3(1.0, 0.05, 1.0), 330.0, foot), wide = gearFine((w + bend) * vec3(1.0, 0.07, 1.0), 120.0, foot);
    // here and there a split that runs with the grain
    float split = smoothstep(0.030, 0.006, abs(n3((w + bend) * vec3(75.0, 5.0, 75.0) + 7.0) - 0.5));
    g.alb = mix(vec3(0.050, 0.034, 0.022), vec3(0.175, 0.130, 0.086), smoothstep(0.20, 0.80, 0.45 * line + 0.35 * wide + 0.20 * cloud));
    g.alb *= 1.0 - 0.55 * split * step(0.45, blot);
    g.alb *= 0.74 + 0.52 * metalFlat;
    g.alb *= 1.0 - 0.45 * smoothstep(0.62, 0.74, n3(w * vec3(45.0, 9.0, 45.0)));
    // the knot, dark in its rings
    float knot = 1.0 - smoothstep(0.75, 1.35, metalKnot);
    g.alb = mix(g.alb, vec3(0.022, 0.012, 0.007) * (1.0 + 1.6 * step(0.5, fract(metalKnot * 3.2))), knot);
    if (kind == METAL_CLUB) g.alb *= mix(vec3(0.70, 0.60, 0.55), vec3(1.0), smoothstep(0.06, 0.12, abs(p.y)));
    // dark and smooth where the hand holds
    float held_ = smoothstep(0.17, 0.04, abs(p.y + 0.01));
    g.alb *= 1.0 - (0.45 + 0.2 * cloud) * held_;
    g.rough = mix(0.66, 0.34, held_);
    soil = 0.3;
    f = vec3(280.0, 18.0, 280.0);
    depth = 0.0006;
  } else if (made == MF_STOCK) {
    // a plank of dark fruit wood, the grain running forward and waving
    float wave = p.y + 0.35 * p.x + 0.006 * sin(p.z * 23.0 + seed) + 0.004 * n3(vec3(p.x * 30.0, p.y * 30.0, p.z * 9.0));
    float ring = mix(0.5, n3(vec3(wave * 260.0, p.x * 40.0, p.z * 5.0)), clamp(1.6 - foot * 260.0, 0.0, 1.0));
    float line = gearFine(w * vec3(1.0, 1.0, 0.05), 300.0, foot);
    g.alb = mix(vec3(0.040, 0.019, 0.009), vec3(0.135, 0.068, 0.030), smoothstep(0.20, 0.80, 0.50 * ring + 0.30 * line + 0.20 * cloud));
    // rubbed pale on the edges and where the cheek and the hands go
    float rub = smoothstep(0.35, 0.75, 1.0 - max(abs(n.x), max(abs(n.y), abs(n.z)))) + 0.6 * smoothstep(0.10, 0.02, abs(p.z + 0.02));
    g.alb *= 1.0 + 0.7 * clamp(rub, 0.0, 1.0) * gearFine(w, 130.0, foot);
    g.rough = 0.42 + 0.2 * blot;
    soil = 0.15;
    f = vec3(280.0, 280.0, 18.0);
    depth = 0.0003;
  } else if (made == MF_CORD || made == MF_SINEW || made == MF_ROPE) {
    float t = made == MF_ROPE && kind == METAL_ROPE ? u.x * 420.0 + u.z * 3.0 : (p.y + 0.35 * p.x + 0.45 * p.z) * 2500.0;
    float twist = mix(0.5, 0.5 + 0.5 * sin(t), clamp(1.6 - foot * 600.0, 0.0, 1.0));
    g.alb = made == MF_SINEW ? mix(vec3(0.085, 0.045, 0.017), vec3(0.34, 0.235, 0.105), 0.55 * blot + 0.45 * twist)
                             : mix(vec3(0.085, 0.060, 0.030), vec3(0.36, 0.28, 0.14), 0.55 * blot + 0.45 * twist);
    if (made != MF_ROPE) g.alb *= 0.85 - 0.3 * smoothstep(0.4, 0.7, cloud);
    g.rough = made == MF_SINEW ? 0.36 : 0.85;
    f = vec3(330.0);
    depth = 0.00045;
  } else if (made == MF_PITCH) {
    g.alb = mix(vec3(0.006, 0.004, 0.003), vec3(0.055, 0.028, 0.010), smoothstep(0.55, 0.8, blot));
    g.rough = 0.16 + 0.35 * smoothstep(0.4, 0.7, cloud);
    f = vec3(190.0);
    depth = 0.0012;
  } else if (made == MF_STONE) {
    g.alb = mix(vec3(0.038, 0.044, 0.042), vec3(0.125, 0.122, 0.102), 0.55 * cloud + 0.45 * blot);
    g.alb = mix(g.alb, vec3(0.34, 0.33, 0.29), 0.7 * step(0.73, gearFine(w, 430.0, foot)));
    float vein = smoothstep(0.035, 0.0, abs(n3(w * vec3(19.0, 19.0, 33.0) + 2.0 * cloud) - 0.5));
    g.alb = mix(g.alb, vec3(0.30, 0.28, 0.22), 0.5 * vein);
    float bit = smoothstep(0.036, 0.030, u.x);  // ground smooth at the edge or the point
    vec2 scar = metalScars(p.zy + seed + 2.0 * sign(p.x), 0.028);
    g.alb *= mix(0.70 + 0.75 * square(1.0 - scar.x), 1.45, bit);  // the ridges between the scars catch the light
    g.alb += vec3(0.10) * smoothstep(0.0022, 0.0002, abs(u.x));
    g.rough = mix(0.72, 0.28, bit);
    soil = 0.35 * (1.0 - bit);
    f = vec3(190.0);
    depth = 0.0010 * (1.0 - 0.75 * bit);
  } else if (made == MF_COPPER || made == MF_NATIVE) {
    g.metal = 1.0;
    g.alb = mix(vec3(0.120, 0.047, 0.035), vec3(0.245, 0.100, 0.070), smoothstep(0.25, 0.75, cloud));
    // dull brown where no hand or blow has rubbed it
    float tarnish = smoothstep(0.38, 0.68, 0.55 * n3(w * 21.0) + 0.45 * blot);
    g.alb = mix(g.alb, vec3(0.052, 0.029, 0.024), 0.88 * tarnish);
    g.rough = 0.20 + 0.24 * tarnish + 0.08 * grain;
    if (made == MF_COPPER) {
      // green only in the corners: round the eye and under the binding, a little at the foot of a bar
      float corner = kind == METAL_COPPER_BAR ? smoothstep(0.016, 0.004, p.y)
                     : kind == METAL_HAMMER   ? smoothstep(0.024, 0.014, abs(p.z - 0.004))
                                              : smoothstep(0.034, 0.025, length(p.xz));
      float green = corner * smoothstep(0.60, 0.74, 0.5 * n3(w * 160.0 + 7.0) + 0.5 * n3(w * 420.0));
      g.alb = mix(g.alb, mix(vec3(0.016, 0.055, 0.040), vec3(0.050, 0.120, 0.090), blot), green);
      g.metal = 1.0 - green;
      g.rough = mix(g.rough, 0.85, green);
      float bright = kind == METAL_COPPER_BAR || kind == METAL_HAMMER ? 0.0 : smoothstep(0.0065, 0.0025, u.x);
      g.alb = mix(g.alb, vec3(0.62, 0.34, 0.24), bright);
      g.rough = mix(g.rough, 0.14, bright);
      g.bump = metalDents(p + seed, n, kind == METAL_COPPER_BAR ? 0.009 : 0.014, 0.0012, foot) * (1.0 - bright);
    }
    f = vec3(230.0);
    depth = 0.00018;
  } else if (made == MF_IRON) {
    g.metal = 0.85;
    g.alb = mix(vec3(0.040, 0.039, 0.040), vec3(0.155, 0.145, 0.135), smoothstep(0.35, 0.8, 0.6 * cloud + 0.4 * blot));
    float rust = smoothstep(0.70, 0.86, 0.55 * n3(w * 34.0 + 3.0) + 0.45 * blot) * (kind == METAL_CROSSBOW ? 0.25 : 1.0);
    g.alb = mix(g.alb, vec3(0.17, 0.062, 0.022), 0.75 * rust);
    g.rough = 0.42 + 0.25 * blot + 0.2 * rust;
    g.metal *= 1.0 - 0.5 * rust;
    // forged heads: a ground bright bevel, scratched along the edge, temper colours behind it
    if (u.x < 0.9 && (kind == METAL_IRON_AXE || kind == METAL_IRON_PICK)) {
      float wide = kind == METAL_IRON_PICK ? 0.040 : 0.020 + 0.002 * sin(u.y * 140.0);
      float temper = smoothstep(wide + 0.017, wide, u.x);
      g.alb = mix(g.alb, metalTemper(clamp((u.x - wide) / 0.017, 0.0, 1.0)), temper * 0.8);
      float bright = smoothstep(wide + 0.0008, wide - 0.0008, u.x);
      float scratch = gearFine(vec3(u.x * 2200.0, (p.y + p.z) * 60.0, seed), 1.0, foot * 2200.0);
      g.alb = mix(g.alb, vec3(0.46, 0.45, 0.43) * (0.75 + 0.5 * scratch), bright);
      g.rough = mix(g.rough, 0.17 + 0.2 * scratch, bright);
      g.metal = mix(g.metal, 1.0, max(bright, temper));
    }
    g.bump = metalDents(p + seed, n, 0.016, 0.0009, foot);
    f = vec3(260.0);
    depth = 0.0003;
  } else if (made == MF_STEEL) {
    g.metal = 1.0;
    float scratch = gearFine(vec3((kind == METAL_IRON_KNIFE || kind == METAL_SWORD ? p.z : p.x + p.z) * 1800.0, p.y * 40.0, p.x * 900.0),
                             1.0, foot * 1800.0);
    g.alb = vec3(0.40, 0.395, 0.385) * (0.82 + 0.36 * scratch);
    g.rough = 0.16 + 0.18 * scratch + 0.15 * smoothstep(0.5, 0.8, cloud);
    if (kind == METAL_SWORD && u.x < 0.9) {
      // bright ground bevels, satin flats, scale left in the fuller, the wear of use
      float bevel = smoothstep(0.0092, 0.0078, u.x), groove = smoothstep(0.0078, 0.0062, abs(p.z)) * step(0.10, p.y) * step(p.y, 0.66);
      g.alb = mix(vec3(0.26, 0.255, 0.25) * (0.75 + 0.5 * scratch), vec3(0.52, 0.515, 0.50) * (0.85 + 0.3 * scratch), bevel);
      g.rough = mix(0.30 + 0.12 * scratch, 0.11 + 0.10 * scratch, bevel);
      g.alb = mix(g.alb, vec3(0.085, 0.082, 0.080) * (0.6 + 0.9 * blot), groove);
      g.rough = mix(g.rough, 0.45, groove);
      g.alb += vec3(0.28) * smoothstep(0.0013, 0.0002, u.x);
      float stain = smoothstep(0.55, 0.75, 0.6 * n3(w * vec3(40.0, 14.0, 40.0)) + 0.4 * blot);
      g.alb *= 1.0 - 0.22 * stain;
      g.rough += 0.2 * stain;
    } else if ((kind == METAL_IRON_KNIFE || kind == METAL_IRON_SPEAR) && u.x < 0.9) {
      // black forge scale left on the flats, the bevel ground bright, a line of temper between
      float wide = kind == METAL_IRON_KNIFE ? 0.0115 : 0.0085;
      float flats = smoothstep(wide, wide + 0.0012, u.x);
      vec3 black = mix(vec3(0.050, 0.047, 0.045), vec3(0.135, 0.128, 0.120), smoothstep(0.30, 0.75, 0.65 * cloud + 0.35 * blot));
      g.alb = mix(g.alb, metalTemper(clamp((u.x - wide * 0.55) / (wide * 0.45), 0.0, 1.0)),
                  0.55 * smoothstep(wide * 0.5, wide * 0.7, u.x) * (1.0 - flats));
      g.alb = mix(g.alb, black, flats);
      g.rough = mix(g.rough, 0.45, flats);
      g.alb += vec3(0.20) * smoothstep(0.0014, 0.0002, u.x);  // the honed edge
      g.bump = metalDents(p + seed, n, 0.013, 0.0006, foot) * flats;
    }
    g.alb = mix(g.alb, vec3(0.13, 0.055, 0.022), 0.6 * smoothstep(0.70, 0.82, 0.6 * n3(w * 70.0) + 0.4 * blot));
    f = vec3(300.0);
    depth = 0.0001;
  } else if (made == MF_BONE) {
    g.alb = mix(vec3(0.20, 0.135, 0.065), vec3(0.46, 0.38, 0.235), smoothstep(0.25, 0.75, 0.5 * cloud + 0.5 * blot));
    float pore = step(0.74, gearFine(w * vec3(1.0, 0.25, 1.0), 520.0, foot));
    g.alb *= 1.0 - 0.45 * pore;
    g.alb = mix(g.alb, vec3(0.14, 0.085, 0.040), 0.6 * smoothstep(0.58, 0.75, n3(w * 29.0 + 2.0)));
    g.rough = 0.38;
    f = vec3(200.0);
    depth = 0.0004;
  } else if (made == MF_LEATHER) {
    float pebble = gearFine(w, 420.0, foot);
    g.alb = mix(vec3(0.055, 0.026, 0.010), vec3(0.20, 0.10, 0.040), smoothstep(0.25, 0.8, 0.6 * cloud + 0.4 * blot));
    if (kind == METAL_LEATHER) g.alb *= vec3(1.45, 1.40, 1.35);
    g.alb *= 0.8 + 0.4 * pebble;
    g.alb = mix(g.alb, vec3(0.34, 0.21, 0.10), 0.5 * smoothstep(0.66, 0.80, n3(w * 24.0 + 9.0)));  // scuffed
    g.rough = 0.48 + 0.25 * blot;
    f = vec3(300.0);
    depth = 0.0006;
  } else if (made == MF_PLANK) {
    float x = kind == METAL_PLANK ? u.x : kind == METAL_BOLT ? u.x : p.z, y = kind == METAL_PLANK ? u.y : p.y,
          z = kind == METAL_PLANK ? u.z : p.x;
    float ring = gearFine(vec3(x * 6.0, (y + 0.006 * n3(vec3(x * 14.0, y * 30.0, z * 30.0))) * 140.0, z * 140.0), 1.0, foot * 140.0);
    g.alb = mix(vec3(0.130, 0.068, 0.030), vec3(0.350, 0.225, 0.105), smoothstep(0.2, 0.8, ring)) * (0.8 + 0.4 * n3(w * 7.0));
    float saw = 0.5 + 0.5 * sin((x + z * 0.3) * 420.0);
    if (kind == METAL_PLANK) g.alb *= 0.9 + 0.2 * saw * clamp(1.5 - foot * 120.0, 0.0, 1.0);
    g.alb *= 1.0 - 0.6 * smoothstep(0.72, 0.80, n3(vec3(x * 16.0, z * 45.0, y * 45.0)));  // knots
    g.rough = 0.62;
    f = vec3(30.0, 260.0, 260.0);
    depth = 0.0006;
  } else if (made == MF_ENDGRAIN) {
    float ring = gearFine(vec3(length(vec2(u.y - floor(u.y) - 0.5 + 0.04, u.z * 1.4 + 0.05)) * 900.0, 0.0, seed), 1.0, foot * 900.0);
    g.alb = mix(vec3(0.10, 0.052, 0.022), vec3(0.40, 0.26, 0.12), ring) * (0.75 + 0.5 * grain);
  } else if (made == MF_HOT) {
    // hottest in the thick middle, the ends that the tongs and the air have cooled are dull
    float reach = int(pose / 2.0) == 3 ? 0.34 : int(pose / 2.0) == 2 ? 0.21 : 0.13;
    float heat = 0.97 * metalHeat * (1.0 - 0.74 * square(clamp(abs(u.x) / (0.85 * reach), 0.0, 1.0))) - 0.06 * u.y * u.y;
    // scale: black flakes that the blows knock off; bright metal shows where it has gone
    float flake = smoothstep(0.50, 0.58, 0.6 * n3(w * 62.0) + 0.4 * gearFine(w, 170.0, foot));
    float dent = metalScars(p.xz + seed + sign(p.y - 0.01) * 0.7, 0.021).x;
    g.alb = mix(vec3(0.028, 0.026, 0.025), vec3(0.13, 0.12, 0.11), blot);
    g.alb = mix(g.alb, vec3(0.30, 0.29, 0.28), (1.0 - flake) * 0.5);
    g.metal = 0.8;
    g.rough = 0.40 + 0.25 * flake;
    float t = clamp(heat - 0.09 * flake + 0.10 * (dent - 0.4) + 0.08 * (cloud - 0.5), 0.0, 1.0);
    vec3 c = mix(vec3(0.0), vec3(0.11, 0.003, 0.0), smoothstep(0.10, 0.36, t));
    c = mix(c, vec3(0.50, 0.030, 0.001), smoothstep(0.34, 0.58, t));
    c = mix(c, vec3(1.25, 0.20, 0.006), smoothstep(0.56, 0.80, t));
    c = mix(c, vec3(2.2, 0.66, 0.05), smoothstep(0.80, 1.0, t));
    // the flats of the hammer and the black scale show even in the glow, and the sides are deeper than the top
    g.glow = c * (1.0 - 0.36 * flake) * (0.65 + 0.6 * dent) * (0.55 + 0.45 * abs(n.y));
    g.alb *= 1.0 - 0.8 * smoothstep(0.15, 0.6, t);
    g.bump = metalDents(p + seed, n, 0.021, 0.0022, foot);
    f = vec3(240.0);
    depth = 0.0008;
  } else if (made == MF_ROCK) {
    g.alb = mix(vec3(0.075, 0.066, 0.056), vec3(0.22, 0.20, 0.165), 0.6 * cloud + 0.4 * blot) * (0.75 + 0.5 * grain);
    if (kind == METAL_COPPER_ORE) g.alb = mix(g.alb, vec3(0.055, 0.095, 0.068), 0.6 * smoothstep(0.46, 0.70, n3(w * 30.0 + 5.0)));
    // grains of pale and dark mineral
    float salt = gearFine(w + 3.0, 300.0, foot);
    g.alb *= 1.0 - 0.6 * smoothstep(0.36, 0.24, salt);
    g.alb = mix(g.alb, vec3(0.30, 0.28, 0.24), smoothstep(0.70, 0.80, salt));
    g.rough = 0.94;
    g.bump = gearTilt(w, vec3(260.0), 0.0009, foot, n);
    soil = 0.4;
    f = vec3(70.0);
    depth = 0.0045;
  } else if (made == MF_MALACHITE) {
    float grape = gearFine(w, 210.0, foot), band = n3(w * 75.0);
    g.alb = mix(vec3(0.006, 0.022, 0.015), vec3(0.030, 0.100, 0.062), smoothstep(0.25, 0.75, 0.55 * grape + 0.45 * band));
    g.alb = mix(g.alb, vec3(0.008, 0.028, 0.095), 0.8 * smoothstep(0.68, 0.78, n3(w * 40.0 + 8.0)));  // blue azurite
    g.alb = mix(g.alb, vec3(0.10, 0.085, 0.060), 0.85 * smoothstep(0.46, 0.68, 0.6 * n3(w * 55.0 + 2.0) + 0.4 * grain));  // earth in it
    g.alb *= 0.55 + 0.9 * gearFine(w + 5.0, 340.0, foot);
    g.rough = 0.70 + 0.28 * blot;
    g.bump = gearTilt(w, vec3(300.0), 0.0008, foot, n);
    f = vec3(230.0);
    depth = 0.0014;
  } else if (made == MF_RUSTORE) {
    float speck = gearFine(w, 260.0, foot);
    g.alb = mix(vec3(0.024, 0.017, 0.016), vec3(0.100, 0.044, 0.026), smoothstep(0.25, 0.75, 0.4 * cloud + 0.3 * blot + 0.3 * grain));
    g.alb *= 0.55 + 0.9 * speck;
    g.alb = mix(g.alb, vec3(0.170, 0.100, 0.042), 0.55 * smoothstep(0.66, 0.78, n3(w * 52.0 + 4.0)));  // ochre
    float hem = smoothstep(0.62, 0.70, 0.5 * n3(w * 48.0 + 9.0) + 0.5 * gearFine(w, 130.0, foot));  // grey-blue metal showing
    g.alb = mix(g.alb, vec3(0.085, 0.085, 0.100), hem);
    g.metal = 0.85 * hem;
    g.rough = mix(0.92, 0.32, hem);
    g.bump = gearTilt(w, vec3(250.0), 0.0009, foot, n) * (1.0 - hem);
    f = vec3(160.0);
    depth = 0.0028;
  } else if (made == MF_COAL) {
    g.alb = vec3(0.014, 0.014, 0.016) * (0.5 + 1.4 * blot);
    float dull = smoothstep(0.42, 0.66, n3(w * 62.0));
    g.rough = mix(0.10, 0.6, dull);
    g.metal = 0.35 * (1.0 - dull);
    g.alb += vec3(0.05) * g.metal + vec3(0.10) * step(0.80, gearFine(w, 330.0, foot));
    g.bump = gearTilt(w, vec3(200.0), 0.0007, foot, n) * dull;
    f = vec3(130.0);
    depth = 0.0012;
  } else if (made == MF_CLAY) {
    g.alb = mix(vec3(0.052, 0.024, 0.013), vec3(0.135, 0.068, 0.034), smoothstep(0.3, 0.7, cloud)) * (0.75 + 0.5 * grain);
    g.alb = mix(g.alb, vec3(0.085, 0.080, 0.070), 0.6 * smoothstep(0.55, 0.75, n3(w * 21.0 + 1.0)));
    g.rough = 0.42 + 0.40 * smoothstep(0.35, 0.7, n3(w * 30.0));  // wet in places
    g.wet = 0.4;
    f = vec3(210.0);
    depth = 0.0006;
  } else if (made == MF_CHARCOAL) {
    vec2 check = metalScars(vec2(u.x + seed, u.y + p.z), 0.0085);  // small squares, as wood chars
    g.alb = vec3(0.011, 0.010, 0.011) + vec3(0.030, 0.030, 0.034) * smoothstep(0.45, 0.8, gearFine(w * vec3(1.0, 3.0, 3.0), 90.0, foot));
    g.alb *= 0.55 + 0.45 * smoothstep(0.0, 0.35, check.x);
    if (u.z < 0.003) g.alb = vec3(0.03) * (0.4 + 1.2 * blot);
    g.metal = 0.25;
    g.rough = 0.38 + 0.4 * blot;
    f = vec3(60.0, 250.0, 250.0);
    depth = 0.0014;
  } else if (made == MF_HORN) {
    float streak = gearFine(w * vec3(1.0, 0.12, 1.0), 210.0, foot);
    g.alb = mix(vec3(0.16, 0.085, 0.030), vec3(0.50, 0.33, 0.14), streak);
    g.rough = 0.22;
    if (metalHeat > 0.0) {
      // the flame behind it, seen through: brightest low in the middle of each pane, swaying
      float t = pc.g.time, y = u.y - 0.045;
      float sway = 0.006 * sin(t * 7.0 + u.z * 2.0) * max(y + 0.02, 0.0) * 20.0;
      float flame = length(vec2((u.x - sway) / 0.016, y / (y > 0.0 ? 0.042 * (0.9 + 0.2 * n3(vec3(t * 6.0, seed, 0.0))) : 0.018)));
      float lit = 0.20 + 0.8 * exp(-square(u.x / 0.040) - square(y / 0.070));
      g.glow = metalHeat * (vec3(1.5, 0.62, 0.13) * lit * (0.6 + 0.6 * streak) +
                            vec3(4.5, 2.6, 0.8) * smoothstep(1.25, 0.45, flame));
      g.alb *= 0.4;
    }
  } else if (made == MF_PAGE) {
    g.alb = vec3(0.55, 0.48, 0.34) * (0.82 + 0.3 * cloud);
    g.alb = mix(g.alb, vec3(0.28, 0.19, 0.09), 0.6 * smoothstep(0.52, 0.75, n3(w * 17.0 + 6.0)));  // damp stains
    // lines of writing and a little map
    float row = floor((u.y + 0.115) / 0.0150), y = fract((u.y + 0.115) / 0.0150) - 0.5;
    float word = step(0.42, n3(vec3(u.x * 130.0, row * 3.7, seed)));
    float stroke = 0.6 + 0.4 * step(0.4, n3(vec3(u.x * 900.0, u.y * 500.0, row)));
    float ink = smoothstep(0.26, 0.10, abs(y + 0.20 * (n3(vec3(u.x * 420.0, row, 1.0)) - 0.5))) * word * stroke;
    bool text = u.y < 0.040 && u.y > -0.110 && abs(u.x) < 0.074 - 0.02 * step(0.6, fract(row * 0.37));
    float map = smoothstep(0.0024, 0.0008, abs(length(u.xy - vec2(0.018, 0.080)) - 0.028 - 0.014 * (n3(vec3(u.xy * 70.0, 2.0)) - 0.5)));
    map = max(map, smoothstep(0.0028, 0.001, min(abs(u.x - 0.018 - u.y + 0.080), abs(u.x - 0.018 + u.y - 0.080))) *
                       step(length(u.xy - vec2(0.018, 0.080)), 0.010));
    g.alb = mix(g.alb, vec3(0.035, 0.028, 0.025), max(text ? ink : 0.0, map) * clamp(2.2 - foot * 350.0, 0.0, 1.0));
    g.rough = 0.8;
    f = vec3(120.0);
    depth = 0.0004;
  } else if (made == MF_FEATHER) {
    float barb = 0.5 + 0.5 * sin((p.y + p.z - length(p.xz) * 0.8) * 1800.0);
    g.alb = vec3(0.14, 0.095, 0.050) * (0.6 + 0.5 * blot + 0.4 * mix(0.5, barb, clamp(1.5 - foot * 600.0, 0.0, 1.0)));
    g.rough = 0.6;
  }

  // earth and soot worked into it
  g.alb = mix(g.alb, vec3(0.065, 0.044, 0.026), soil * smoothstep(0.52, 0.78, 0.6 * n3(w * 17.0 + 1.0) + 0.4 * blot));
  // rain
  float rain = pc.g.weather.z;
  if (rain > 0.0 && made != MF_HOT) {
    g.wet = max(g.wet, rain);
    g.alb *= 1.0 - 0.3 * g.wet * (1.0 - g.metal);
    g.rough = mix(g.rough, 0.16, 0.6 * rain);
  }
  g.bump += gearTilt(w, f, depth, foot, n);
  return g;
}

void kindGlow(int kind, float glow, inout GearLook g) {}
#endif
