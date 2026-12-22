// The made things on the beach: crate, stick, tin can, shovel, bucket and cup. No mesh is stored anywhere. Every thing is a few
// surfaces, each a formula of two numbers between 0 and 1, and the vertex shader walks over them. What they are made of is in
// thinglook.glsl. The physics does not know any of this: it goes by the plain shapes in bodies.glsl.
//
// Lengths here are in units of the body's half sizes (Body.r), so a thing always fills the shape it collides with. Where a pipe
// has to be round, metres are used and divided by the half sizes at the end.

// gl_VertexIndex starts here: near by, and with fewer corners further off
const int THING_CORNERS = 5000000, THING_CORNERS_FAR = 5500000;
// half size over distance, from which on the coarse one will do
const float THING_FAR = 0.055;

bool isThing(int type) { return type == CRATE || type == STICK || type == CAN || type == SHOVEL || isBin(type); }

// place in half sizes, normal in the body's frame, and for the look: which part, and a number that goes with it
struct Corner {
  vec3 x, n;
  vec2 t;
};

// six corners make a square
vec2 cornerOf(int k) { return vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5); }

// ---- the crate: planks behind a frame, on all six sides. Frame pieces meet in butt joints, so no two faces lie in one plane
const int PLANKS = 5, SIDE_BOARDS = PLANKS + 4, CRATE_BOARDS = 6 * SIDE_BOARDS;
const float FRAME_WIDE = 0.17;

// one board of a broken crate
bool isBoard(vec3 r) { return min(r.x, min(r.y, r.z)) < 0.25 * max(r.x, max(r.y, r.z)); }

int longSide(vec3 r) { return r.x >= r.y && r.x >= r.z ? 0 : r.y >= r.z ? 1 : 2; }

// board k of a crate with half sizes r: the box it fills, and the axis its grain runs along
void crateBoard(int k, vec3 r, out vec3 lo, out vec3 hi, out int along) {
  int side = k / SIDE_BOARDS, piece = k % SIDE_BOARDS, axis = side / 2, other = (axis + 1) % 3, third = (axis + 2) % 3;
  int len = r[other] >= r[third] ? other : third, wide = len == other ? third : other;
  vec3 thick = vec3(0.055 * min(r.x, min(r.y, r.z))) / r, reach;
  // the earlier axis covers the end of the later one
  for (int c = 0; c < 3; c++) reach[c] = c < axis ? 1.0 - thick[c] : 1.0;
  float out1 = 1.0, out0 = 1.0 - thick[axis];
  lo = -reach;
  hi = reach;
  along = len;
  if (piece < PLANKS) {
    out1 = out0;
    out0 -= thick[axis];
    float step_ = 2.0 * reach[wide] / float(PLANKS), gap = 0.012;
    lo[wide] = -reach[wide] + step_ * float(piece) + gap;
    hi[wide] = lo[wide] + step_ - 2.0 * gap;
  } else {
    // two rails along the side, two posts between them
    int p = piece - PLANKS;
    float s = (p & 1) == 0 ? -1.0 : 1.0;
    bool rail = p < 2;
    int c = rail ? wide : len;
    float w = FRAME_WIDE * r[wide] / r[c], a = s * reach[c], b = s * (reach[c] - 2.0 * w);
    lo[c] = min(a, b);
    hi[c] = max(a, b);
    if (!rail) {
      along = wide;
      float inner = reach[wide] - 2.0 * FRAME_WIDE;
      lo[wide] = -inner;
      hi[wide] = inner;
    }
  }
  bool back = (side & 1) == 1;
  lo[axis] = back ? -out1 : out0;
  hi[axis] = back ? -out0 : out1;
}

// which board shows at a place on the outside of the crate: for a crate that is far away, or seen through water
int boardAt(vec3 x, vec3 r) {
  vec3 a = abs(x);
  int axis = a.x > a.y && a.x > a.z ? 0 : a.y > a.z ? 1 : 2, other = (axis + 1) % 3, third = (axis + 2) % 3;
  int len = r[other] >= r[third] ? other : third, wide = len == other ? third : other,
      first = (axis * 2 + (x[axis] < 0.0 ? 1 : 0)) * SIDE_BOARDS;
  if (a[wide] > 1.0 - 2.0 * FRAME_WIDE) return first + PLANKS + (x[wide] < 0.0 ? 0 : 1);
  if (a[len] > 1.0 - 2.0 * FRAME_WIDE * r[wide] / r[len]) return first + PLANKS + 2 + (x[len] < 0.0 ? 0 : 1);
  return first + clamp(int((x[wide] * 0.5 + 0.5) * float(PLANKS)), 0, PLANKS - 1);
}

Corner boxCorner(int v, vec3 lo, vec3 hi, float part) {
  int face = v / 6, axis = face / 2;
  float s = (face & 1) == 0 ? 1.0 : -1.0;
  vec2 g = cornerOf(v % 6);
  vec3 u, n = vec3(0.0);
  u[axis] = s * 0.5 + 0.5;
  u[(axis + 1) % 3] = g.x;
  u[(axis + 2) % 3] = g.y;
  n[axis] = s;
  return Corner(mix(lo, hi, u), n, vec2(part, 0.0));
}

// ---- things turned on a wheel: the outline, as radius and height, from the middle of the bottom up the outside and down the
// inside
// ..._IN: from this ring on it is the inside
const int BUCKET_RINGS = 25, CUP_RINGS = 17, CAN_RINGS = 15, BUCKET_IN = 18, CUP_IN = 11;
const vec2 BUCKET_OUTLINE[BUCKET_RINGS + 1] = vec2[](
    // the foot
    vec2(0.000, -0.955), vec2(0.700, -0.955), vec2(0.725, -1.000), vec2(0.765, -1.000), vec2(0.780, -0.960),
    // two beads pressed into the wall, BUCKET_BEADS
    vec2(0.846, -0.345), vec2(0.872, -0.324), vec2(0.883, -0.300), vec2(0.876, -0.276), vec2(0.855, -0.255), vec2(0.927, 0.547),
    vec2(0.953, 0.568), vec2(0.964, 0.592), vec2(0.957, 0.616), vec2(0.936, 0.637),
    // the rolled rim
    vec2(0.972, 0.920), vec2(1.000, 0.945), vec2(0.998, 0.982), vec2(0.975, 1.000), vec2(0.950, 0.982), vec2(0.950, 0.940),
    vec2(0.915, 0.600), vec2(0.828, -0.300), vec2(0.755, -0.915), vec2(0.720, -0.935), vec2(0.000, -0.935));
// the middle of the two beads and half their width; the middle of the rolled rim and its half width
const vec3 BUCKET_BEADS = vec3(-0.300, 0.592, 0.045), BUCKET_RIM = vec3(0.974, 0.957, 0.045);
const vec2 CUP_OUTLINE[CUP_RINGS + 1] = vec2[](vec2(0.000, -0.965), vec2(0.620, -0.965), vec2(0.660, -1.000), vec2(0.730, -0.995),
                                               vec2(0.810, -0.945), vec2(0.862, -0.840), vec2(0.885, -0.700),
                                               // the lip
                                               vec2(0.920, 0.860), vec2(0.950, 0.935), vec2(0.992, 0.955), vec2(1.000, 0.980),
                                               vec2(0.985, 1.000), vec2(0.935, 0.985), vec2(0.900, 0.880), vec2(0.862, -0.700),
                                               vec2(0.835, -0.840), vec2(0.760, -0.920), vec2(0.000, -0.930));
const vec2 CAN_OUTLINE[CAN_RINGS + 1] = vec2[](vec2(0.000, -0.885), vec2(0.450, -0.915), vec2(0.690, -0.965), vec2(0.760, -1.000),
                                               vec2(0.805, -0.998), vec2(0.905, -0.950), vec2(0.985, -0.905), vec2(1.000, -0.870),
                                               // shoulder and neck
                                               vec2(1.000, 0.800), vec2(0.985, 0.845), vec2(0.870, 0.935), vec2(0.852, 0.965),
                                               vec2(0.858, 0.990), vec2(0.835, 1.000), vec2(0.805, 0.965), vec2(0.000, 0.955));

int ringsOf(int type) { return type == BUCKET ? BUCKET_RINGS : type == CUP ? CUP_RINGS : CAN_RINGS; }

vec2 outline(int type, int i) { return type == BUCKET ? BUCKET_OUTLINE[i] : type == CUP ? CUP_OUTLINE[i] : CAN_OUTLINE[i]; }

int insideFrom(int type) { return type == BUCKET ? BUCKET_IN : type == CUP ? CUP_IN : CAN_RINGS; }

Corner turnedCorner(int type, vec3 r, int v, int round_) {
  int q = v / 6, ring = q / round_;
  vec2 g = cornerOf(v % 6), A = outline(type, ring), B = outline(type, ring + 1), e = B - A, p = mix(A, B, g.y);
  vec2 n = normalize(vec2(e.y * r.y / r.x, -e.x));
  float a = (float(q % round_) + g.x) / float(round_) * 2.0 * PI;
  return Corner(vec3(p.x * cos(a), p.y, p.x * sin(a)), normalize(vec3(n.x * cos(a), n.y, n.x * sin(a))),
                vec2(ring >= insideFrom(type) ? 1.0 : 0.0, p.y));
}

// ---- things made of pipes and one sheet. Each part is a surface over u and v, in metres; its normal comes from two more looks
// at it on a bucket or cup
const int PIPE_WIRE = 0, PIPE_GRIP = 1, PIPE_EAR = 2;
const int BLADE = 0, SOCKET = 1, SHAFT = 2, ARM_LEFT = 3, ARM_RIGHT = 4, CROSSBAR = 5;  // of the shovel

// closes a pipe with a dome
float roundEnds(float u, float share) {
  float e = min(u, 1.0 - u) / share;
  return e >= 1.0 ? 1.0 : sqrt(max(0.0, e * (2.0 - e)));
}

vec3 pipe(vec3 middle, vec3 side, vec3 up, float thick, float v) {
  float a = v * 2.0 * PI;
  return middle + (side * cos(a) + up * sin(a)) * thick;
}

// the line of the shaft over the blade
float shaftHigh(float x) { return mix(-0.35, 0.30, smoothstep(-0.45, 0.95, x)); }

float bladeWide(float s) { return s < 0.55 ? 0.97 : 0.97 * sqrt(max(0.0, 1.0 - pow((s - 0.55) / 0.45, 2.4))); }

vec3 shovelPart(int part, float u, float v, vec3 r) {
  float a = v * 2.0 * PI;
  if (part == BLADE) {
    // u: from the step to the tip
    float across = v * 2.0 - 1.0, z = across * bladeWide(u),
          hollow = 0.62 * z * z + 0.30 * smoothstep(0.35, 0.0, u) * exp(-9.0 * z * z);
    return vec3(mix(-0.31, -1.0, u), -0.93 + hollow + 0.10 * u * u, z) * r;
  }
  if (part == SOCKET) {
    float x = mix(-0.40, -0.10, u);
    return pipe(vec3(x, shaftHigh(x), 0.0) * r, vec3(0, 0, 1), vec3(0, 1, 0), mix(0.010, 0.0152, smoothstep(0.0, 0.5, u)), v);
  }
  if (part == SHAFT) {
    float x = mix(-0.14, 0.62, u);
    return pipe(vec3(x, shaftHigh(x), 0.0) * r, vec3(0, 0, 1), vec3(0, 1, 0), 0.0130, v);
  }
  if (part == CROSSBAR)
    return pipe(vec3(0.915 * r.x, shaftHigh(0.915) * r.y, mix(-0.93, 0.93, u) * r.z), vec3(1, 0, 0), vec3(0, 1, 0),
                0.0125 * roundEnds(u, 0.10), v);
  float s = part == ARM_LEFT ? -1.0 : 1.0, b = u * 0.5 * PI, x = 0.60 + 0.315 * (1.0 - cos(b));
  vec3 go = normalize(vec3(0.315 * r.x * sin(b), 0.0, s * 0.80 * r.z * cos(b)));
  return pipe(vec3(x, shaftHigh(x), s * 0.80 * sin(b)) * r, vec3(-go.z, 0, go.x), vec3(0, 1, 0), mix(0.0105, 0.0080, u), v);
}

vec3 stickPart(float u, float v, vec3 r, float seed) {
  // a branch the sea brought: bent, knobbly, worn round at the ends
  float x = u * 2.0 - 1.0, bend = 0.30 * sin(2.3 * x + seed) + 0.16 * sin(5.1 * x + 2.0 * seed), a = v * 2.0 * PI;
  float thick = (0.70 - 0.13 * x + 0.16 * exp(-pow((x - 0.35) / 0.05, 2.0)) + 0.12 * exp(-pow((x + 0.42) / 0.06, 2.0)) +
                 0.05 * sin(3.0 * a + 4.0 * x)) *
                roundEnds(u, 0.035);
  return vec3(x, bend + thick * sin(a), 0.7 * bend * cos(seed) + thick * cos(a)) * r;
}

vec3 handlePart(int type, int part, float u, float v, vec3 r) {
  if (type == CUP) {
    float a = mix(-0.5, 0.5, u) * PI;
    vec3 out_ = vec3(cos(a), sin(a), 0.0);
    return pipe(vec3(0.88 + 0.50 * cos(a), 0.08 + 0.56 * sin(a), 0.0) * r, out_, vec3(0, 0, 1), 0.0042, v);
  }
  // the bail leans on the wall on one side, like a real one that has been let go
  float a = (part == PIPE_GRIP ? mix(0.40, 0.60, u) : u) * PI;
  if (part == PIPE_EAR) {
    float s = u < 0.5 ? -1.0 : 1.0, w = fract(u * 2.0 * 0.9999);
    return vec3(s * 0.985 * r.x, 0.76 * r.y, 0.0) +
           vec3(s * 0.0035, 0.018 * w * sin(v * 2.0 * PI), 0.018 * w * cos(v * 2.0 * PI));
  }
  vec3 along = normalize(vec3(-1.05 * sin(a), -0.58 * cos(a), 0.99 * cos(a)) * r),
       up = normalize(cross(along, vec3(cos(a), 0.0, sin(a))));
  return pipe(vec3(1.05 * cos(a), 0.76 - 0.58 * sin(a), 0.99 * sin(a)) * r, cross(up, along), up,
              part == PIPE_GRIP ? 0.0095 * roundEnds(u, 0.10) : 0.0030, v);
}

vec3 thingPart(int type, int part, float u, float v, vec3 r, float seed) {
  return type == SHOVEL ? shovelPart(part, u, v, r) : type == STICK ? stickPart(u, v, r, seed) : handlePart(type, part, u, v, r);
}

int partsOf(int type) { return type == SHOVEL ? 6 : type == BUCKET ? 3 : 1; }

ivec2 partGrid(int type, int part, bool near) {
  // squares along and round
  if (type == STICK) return near ? ivec2(28, 12) : ivec2(10, 6);
  if (type == SHOVEL)
    return part == BLADE ? near ? ivec2(18, 16) : ivec2(8, 8) : near ? ivec2(part == SHAFT ? 6 : 10, 14) : ivec2(3, 6);
  if (type == CUP) return near ? ivec2(18, 10) : ivec2(6, 5);
  return part == PIPE_EAR ? ivec2(2, near ? 14 : 6) : near ? ivec2(26, 8) : ivec2(12, 4);
}

Corner partCorner(int type, int part, int v, ivec2 grid, vec3 r, float seed) {
  int q = v / 6;
  vec2 g = (vec2(q / grid.y, q % grid.y) + cornerOf(v % 6).yx) / vec2(grid);
  // the two ears are apart: no sheet from one to the other across the mouth
  if (type == BUCKET && part == PIPE_EAR) g.x = 0.5 * float(q / grid.y) + 0.49 * cornerOf(v % 6).y;
  const float e = 0.004;
  float su = g.x > 0.5 ? -e : e;
  vec3 p = thingPart(type, part, g.x, g.y, r, seed), du = (thingPart(type, part, g.x + su, g.y, r, seed) - p) / su;
  vec3 dv = thingPart(type, part,
                      g.x + (g.x < 0.001   ? e
                             : g.x > 0.999 ? -e
                                           : 0.0),
                      g.y + e, r, seed) -
            thingPart(type, part,
                      g.x + (g.x < 0.001   ? e
                             : g.x > 0.999 ? -e
                                           : 0.0),
                      g.y - e, r, seed);
  vec3 n = cross(dv, du);
  return Corner(p / r, dot(n, n) > 0.0 ? normalize(n) : vec3(0, 1, 0), vec2(float(part) + (isBin(type) ? 3.0 : 0.0), g.x));
}

// ---- how many corners, and the corner itself
int thingCorners(Body b, bool near) {
  if (b.type == CRATE) return isBoard(b.r) || !near ? 36 : 36 * CRATE_BOARDS;
  int n = b.type == CAN || isBin(b.type) ? ringsOf(b.type) * (near ? 48 : 20) * 6 : 0;
  if (b.type != CAN)
    for (int p = 0; p < partsOf(b.type); p++) {
      ivec2 g = partGrid(b.type, p, near);
      n += g.x * g.y * 6;
    }
  return n;
}

Corner thingCorner(Body b, int v, bool near) {
  if (b.type == CRATE) {
    if (isBoard(b.r) || !near) return boxCorner(v, vec3(-1.0), vec3(1.0), -1.0);
    vec3 lo, hi;
    int along;
    crateBoard(v / 36, b.r, lo, hi, along);
    return boxCorner(v % 36, lo, hi, float(v / 36));
  }
  if (b.type == CAN || isBin(b.type)) {
    int round_ = near ? 48 : 20, n = ringsOf(b.type) * round_ * 6;
    if (v < n) return turnedCorner(b.type, b.r, v, round_);
    v -= n;
  }
  for (int p = 0; p < partsOf(b.type); p++) {
    ivec2 g = partGrid(b.type, p, near);
    int n = g.x * g.y * 6;
    if (v < n) return partCorner(b.type, p, v, g, b.r, b.seed);
    v -= n;
  }
  return Corner(vec3(0.0), vec3(0, 1, 0), vec2(0.0));
}
