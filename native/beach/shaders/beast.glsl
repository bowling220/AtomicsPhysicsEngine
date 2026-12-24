// The animals of the land: deer, stag, hare, boar and fox, a hide on the ground and the drops of blood a hurt one leaves. See
// gear_family.glsl for what every family must have. Metres, the middle of the footprint on the ground is 0, y up, the head to +z.
// Side views are given as vec2(z, y). All are one skeleton with other measures: three masses for the trunk, a neck in two
// pieces, a head with its own frame, and legs whose middle joint is where two bones of fixed length must meet, so they bend at
// the knee and the hock and do not swing like sticks.
// pose: below 0 stands (-1 - pose - 0.5: which way the head looks), 0..1 one stride of a walk, 2..3 a bounding run,
// 3..4 the head going down, 4..5 grazing, 5 lies dead. A hide (A_HIDE) with a pose below 0 is a drop of blood.
const int BEAST_DEER = 300, BEAST_STAG = 301, BEAST_HARE = 302, BEAST_BOAR = 303, BEAST_FOX = 304, BEAST_HIDE = 305;

struct Beast {
  float size;  // the stag is a deer made larger
  // the trunk: chest, belly and rump, each its middle (z, y) and half sizes (across, high, long), and how softly they join
  vec2 chest, belly, rump;
  vec3 chestR, bellyR, rumpR;
  float join;
  // fore leg: shoulder, elbow, knee, fetlock, toe; hind leg: hip, stifle, hock, fetlock, toe. How far out, and how thick
  float shoulderX, foreX, hipX, hindX;
  vec2 S, E, C, F, T, J, K, O, G, U;
  vec4 foreR, hindR;
  float hoofR;
  // the neck: where it leaves the trunk, how thick there and at the head
  vec2 neck;
  vec2 neckR;
  // where the head begins and how far the nose points down: looking up, walking, feeding, running
  vec3 up, walk, feed, run;
  vec3 skull;     // half sizes
  vec4 muzzle;    // length, drop, thick at the root and at the end
  vec3 ear;       // length, half width, spread
  vec3 eye;       // out, up, forward
  float eyeR;
  vec3 tail;      // length, thick, how far it hangs
};

Beast beastShape(int kind) {
  Beast a;
  if (kind == BEAST_HARE) {
    a = Beast(1.0, vec2(0.055, 0.160), vec2(-0.025, 0.170), vec2(-0.095, 0.170), vec3(0.068, 0.085, 0.090),
              vec3(0.080, 0.099, 0.105), vec3(0.083, 0.106, 0.095), 0.035, 0.034, 0.032, 0.048, 0.062, vec2(0.085, 0.160),
              vec2(0.062, 0.100), vec2(0.095, 0.052), vec2(0.105, 0.022), vec2(0.140, 0.008), vec2(-0.095, 0.165),
              vec2(0.012, 0.105), vec2(-0.140, 0.055), vec2(-0.060, 0.022), vec2(0.040, 0.010), vec4(0.030, 0.019, 0.012, 0.010),
              vec4(0.056, 0.036, 0.017, 0.012), 0.010, vec2(0.100, 0.190), vec2(0.052, 0.036), vec3(0.135, 0.292, 0.20),
              vec3(0.165, 0.255, 0.35), vec3(0.215, 0.100, 0.90), vec3(0.205, 0.215, 0.12), vec3(0.040, 0.045, 0.052),
              vec4(0.064, 0.016, 0.034, 0.025), vec3(0.128, 0.037, 0.16), vec3(0.033, 0.012, 0.042), 0.0115,
              vec3(0.050, 0.030, -0.6));
  } else if (kind == BEAST_BOAR) {
    a = Beast(1.0, vec2(0.170, 0.485), vec2(-0.060, 0.455), vec2(-0.270, 0.470), vec3(0.185, 0.255, 0.270),
              vec3(0.175, 0.205, 0.290), vec3(0.160, 0.190, 0.200), 0.09, 0.105, 0.120, 0.100, 0.120, vec2(0.270, 0.420),
              vec2(0.225, 0.300), vec2(0.265, 0.165), vec2(0.262, 0.070), vec2(0.295, 0.022), vec2(-0.275, 0.470),
              vec2(-0.190, 0.320), vec2(-0.365, 0.205), vec2(-0.332, 0.070), vec2(-0.305, 0.022), vec4(0.092, 0.056, 0.031, 0.025),
              vec4(0.115, 0.070, 0.033, 0.025), 0.029, vec2(0.330, 0.505), vec2(0.185, 0.125), vec3(0.520, 0.560, 0.42),
              vec3(0.540, 0.490, 0.62), vec3(0.545, 0.300, 1.02), vec3(0.580, 0.470, 0.45), vec3(0.096, 0.112, 0.115),
              vec4(0.265, 0.050, 0.080, 0.040), vec3(0.110, 0.038, 0.60), vec3(0.078, 0.030, 0.105), 0.011,
              vec3(0.250, 0.015, 1.30));
  } else if (kind == BEAST_FOX) {
    a = Beast(1.0, vec2(0.095, 0.290), vec2(-0.030, 0.295), vec2(-0.140, 0.300), vec3(0.070, 0.096, 0.130),
              vec3(0.062, 0.078, 0.140), vec3(0.068, 0.084, 0.100), 0.05, 0.042, 0.044, 0.045, 0.050, vec2(0.160, 0.295),
              vec2(0.128, 0.208), vec2(0.150, 0.105), vec2(0.155, 0.038), vec2(0.178, 0.009), vec2(-0.150, 0.305),
              vec2(-0.085, 0.208), vec2(-0.212, 0.120), vec2(-0.185, 0.038), vec2(-0.160, 0.009), vec4(0.038, 0.024, 0.013, 0.012),
              vec4(0.052, 0.030, 0.014, 0.012), 0.014, vec2(0.165, 0.335), vec2(0.064, 0.044), vec3(0.262, 0.455, 0.14),
              vec3(0.300, 0.395, 0.28), vec3(0.330, 0.150, 1.00), vec3(0.345, 0.355, 0.10), vec3(0.053, 0.048, 0.056),
              vec4(0.135, 0.020, 0.030, 0.011), vec3(0.088, 0.045, 0.45), vec3(0.028, 0.016, 0.066), 0.0085,
              vec3(0.400, 0.068, 0.62));
  } else {  // deer and stag
    a = Beast(1.0, vec2(0.235, 0.705), vec2(-0.045, 0.715), vec2(-0.315, 0.755), vec3(0.150, 0.215, 0.265),
              vec3(0.142, 0.180, 0.330), vec3(0.150, 0.182, 0.215), 0.125, 0.080, 0.092, 0.085, 0.095, vec2(0.355, 0.715),
              vec2(0.280, 0.525), vec2(0.320, 0.300), vec2(0.323, 0.095), vec2(0.353, 0.022), vec2(-0.330, 0.760),
              vec2(-0.220, 0.555), vec2(-0.465, 0.375), vec2(-0.425, 0.095), vec2(-0.397, 0.022), vec4(0.082, 0.046, 0.027, 0.020),
              vec4(0.105, 0.064, 0.031, 0.020), 0.027, vec2(0.355, 0.770), vec2(0.138, 0.071), vec3(0.515, 1.155, 0.26),
              vec3(0.630, 1.040, 0.50), vec3(0.690, 0.300, 1.18), vec3(0.750, 1.005, 0.28), vec3(0.060, 0.068, 0.082),
              vec4(0.150, 0.026, 0.050, 0.028), vec3(0.150, 0.060, 0.64), vec3(0.052, 0.018, 0.075), 0.0135,
              vec3(0.140, 0.045, 1.10));
    if (kind == BEAST_STAG) {
      a.size = 1.21;
      a.neckR = vec2(0.162, 0.086);
    }
  }
  return a;
}

// how the body moves: rise, how it pitches, how far the head has gone down, the head and where it points
struct Move {
  float gait;  // 0 stands, 1 walks, 2 runs
  float t;     // the stride
  float rise, pitch, look, chew;
  vec3 head;   // z, y, nose down
  bool dead;
};

Move beastMove(Beast a, float pose) {
  Move m = Move(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, a.up, false);
  if (pose < -0.5) {
    m.look = clamp(-1.0 - pose - 0.5, -0.5, 0.5) * 1.9;
  } else if (pose < 1.5) {
    m.gait = 1.0;
    m.t = fract(pose);
    m.rise = 0.012 * a.up.y * abs(sin(6.2831853 * m.t));
    m.head = a.walk + vec3(0.015, 0.020, 0.05) * sin(12.566371 * m.t) * a.up.y * vec3(1.0, 1.0, 2.0);
  } else if (pose < 3.0) {
    m.gait = 2.0;
    m.t = fract(pose);
    float w = 6.2831853 * m.t;
    m.rise = a.up.y * (0.055 + 0.085 * sin(w - 2.2));
    m.pitch = 0.13 * sin(w + 0.4);
    m.head = a.run;
  } else if (pose < 5.0) {
    float down = clamp(pose - 3.0, 0.0, 1.0);
    down = down * down * (3.0 - 2.0 * down);
    m.head = mix(a.up, a.feed, down);
    m.head.x += 0.10 * a.up.y * sin(PI * down);  // the neck swings forward on its way down
    if (pose > 4.0) {
      m.chew = sin(6.2831853 * 3.0 * fract(pose));
      m.head.y += 0.008 * a.up.y * sin(6.2831853 * fract(pose));
    }
  } else {
    m.dead = true;
    m.head = vec3(a.walk.x + 0.04 * a.up.y, a.neck.y + 0.02 * a.up.y, 0.55);
  }
  return m;
}

// a place of the trunk in the run: pitched round its middle and lifted
vec2 beastCarried(Beast a, Move m, vec2 v) {
  vec2 mid = vec2(0.0, a.belly.y);
  v -= mid;
  float c = cos(m.pitch), s = sin(m.pitch);
  return mid + vec2(c * v.x - s * v.y, s * v.x + c * v.y) + vec2(0.0, m.rise);
}

// half the width of an animal's trunk: it lies on that
float beastWide(Beast a) { return max(a.chestR.x, a.rumpR.x); }

void beastBox(int kind, float pose, out vec3 low, out vec3 high) {
  Beast a = beastShape(kind);
  Move m = beastMove(a, pose);
  float H = a.up.y, W = beastWide(a) + 0.04 * H;
  float back = min(a.rump.x - a.rumpR.z, min(a.G.x, a.O.x)) - a.tail.x * 0.85 - 0.04 * H;
  vec2 head = m.head.xy;
  float reach = a.muzzle.x + a.skull.z + 0.05;
  float front = max(head.x + reach, max(a.chest.x + a.chestR.z, a.T.x + 0.1 * H));
  float top = max(head.y + a.skull.y + a.ear.x, a.chest.y + a.chestR.y + 0.06 * H);
  float side = max(W, a.ear.z * a.ear.x + a.skull.x + 0.03);
  if (kind == BEAST_STAG) {
    top += 0.62;
    side = max(side, 0.36);
    front += 0.04;
  }
  if (m.gait == 2.0) {
    top += 0.22 * H;
    front += 0.20 * H;
    back -= 0.20 * H;
  }
  if (m.gait == 1.0) front += 0.08 * H, back -= 0.08 * H;
  if (abs(m.look) > 0.05) side = max(side, 0.75 * front);
  low = vec3(-side, -0.01, back);
  high = vec3(side, top, front);
  if (m.dead) {
    float mid = a.chest.y;
    low = vec3(mid - top, -0.01, back);
    high = vec3(mid + 0.02, 2.0 * W + 0.06 * H, front);
    if (kind == BEAST_STAG) high.y += 0.34;
  }
  low *= a.size;
  high *= a.size;
}

void kindBounds(int kind, float pose, out vec3 low, out vec3 high) {
  if (kind == BEAST_HIDE) {
    if (pose < -0.5) {
      low = vec3(-0.12, 0.0, -0.12);
      high = vec3(0.12, 0.07, 0.12);
    } else {
      low = vec3(-0.62, 0.0, -0.78);
      high = vec3(0.62, 0.10, 0.78);
    }
    return;
  }
  beastBox(kind, pose, low, high);
}

#ifndef GEAR_BOXES
#define GEAR_SHADE  // kindShade is there
// what a part is made of, after those of gear.glsl
const int BEAST_TRUNK = 16, BEAST_NECK = 17, BEAST_FACE = 18, BEAST_EAR = 19, BEAST_LIMB = 20, BEAST_HOOF = 21, BEAST_EYE = 22,
          BEAST_NOSE = 23, BEAST_HORN = 24, BEAST_TUSK = 25, BEAST_BRUSH = 26, BEAST_PELT = 27, BEAST_GORE = 28, BEAST_LID = 29;

vec3 beastLow, beastHigh;
vec3 beastU;  // where on the nearest part, by the part's own measure
vec3 beastTrunkU, beastNeckU;
float beastBlend = 0.0;  // 0 the trunk's colours, 1 the neck's
// the way the ray goes, learned from the first two places the walk asks about: the coat is paler where it is seen edge on
vec3 beastFirst, beastView = vec3(0.0);
int beastAsked = 0;

void beastAdd(float d, int made, vec3 u) {
  if (d < gearNear) {
    gearNear = d;
    gearPart = made;
    beastU = u;
  }
}

float beastMin(float a, float b, float k) {
  float h = max(k - abs(a - b), 0.0) / k;
  return min(a, b) - 0.25 * k * h * h;
}

float beastEgg(vec3 p, vec3 r) {
  float k0 = length(p / r), k1 = length(p / (r * r));
  return k0 * (k0 - 1.0) / max(k1, 1e-5);
}

// from a to b, ra thick at a and rb at b
float beastCone(vec3 p, vec3 a, vec3 b, float ra, float rb) {
  vec3 d = b - a;
  float k = clamp(dot(p - a, d) / max(dot(d, d), 1e-8), 0.0, 1.0);
  return length(p - a - d * k) - mix(ra, rb, k);
}

// where the joint is between bones l1 long from a and l2 long to b; side: which way it bends (1: to the front)
vec2 beastJoint(vec2 a, inout vec2 b, float l1, float l2, float side) {
  vec2 d = b - a;
  float far = max(length(d), 1e-4), len = clamp(far, abs(l1 - l2) + 0.002, l1 + l2 - 0.0005);
  vec2 u = d / far;
  b = a + u * len;
  float along = (l1 * l1 - l2 * l2 + len * len) / (2.0 * len);
  return a + u * along + vec2(-u.y, u.x) * sqrt(max(l1 * l1 - along * along, 0.0)) * side;
}

// how far a foot is ahead of where it stands, and how high; z: 0 on the ground, 1 in the middle of its swing
// (stride: how far one stride of the run takes it, in heights; the walk's is what its own measures give)
vec3 beastFoot(Move m, float H, float off, float fore, float stride) {
  if (m.gait < 0.5) return vec3(0.0);
  bool runs = m.gait > 1.5;
  float c = fract(m.t - off), duty = runs ? 0.52 / stride : 0.64;
  float travel = H * (runs ? 0.52 : 0.34), lift = H * (runs ? (fore > 0.5 ? 0.26 : 0.20) : 0.085);
  if (c < duty) return vec3(travel * (0.5 - c / duty), 0.0, 0.0);
  float u = (c - duty) / (1.0 - duty), s = sin(PI * u);
  return vec3(travel * (-0.5 + u * u * (3.0 - 2.0 * u)), lift * s, s);
}

// The walk asks for the distance at dozens of places of the same animal: all that does not change from place to place is
// worked out at the first of them
struct Leg {
  vec3 A, B, C, D, Z;  // shoulder or hip, elbow or stifle, knee or hock, fetlock, toe
  vec4 r;
  vec2 ax;             // the way of the upper bone, for the muscle round it
  float ll;
  float reach;         // all of it lies this near the line from A to Z
};

bool beastReady = false;
Beast beastA;
Move beastM;
Leg beastL[4];  // fore and hind on the right (x < 0), then on the left
vec2 beastBase, beastHeadAt, beastElbow;
vec3 beastT0, beastT1, beastT2;
vec2 beastTurn, beastNod;  // cos and sin of the run's pitch and of the nose pointing down

// how far p is from the line between a and b
float beastOff(vec3 p, vec3 a, vec3 b) { return beastCone(p, a, b, 0.0, 0.0); }

void beastSetup(int kind, float pose, float seed) {
  beastReady = true;
  Beast a = beastShape(kind);
  Move m = beastMove(a, pose);
  beastA = a;
  beastM = m;
  float H = a.up.y;
  for (int i = 0; i < 4; i++) {
    float side = i < 2 ? -1.0 : 1.0;
    bool fore = (i & 1) == 0;
    // left hind, left fore, right hind, right fore: each a quarter of a stride after the one before. In the run the hind pair
    // leaves the ground together, then the fore pair
    float off = m.gait > 1.5 ? (fore ? (side > 0.0 ? 0.56 : 0.48) : (side > 0.0 ? 0.08 : 0.0))
                             : (fore ? (side > 0.0 ? 0.25 : 0.75) : (side > 0.0 ? 0.0 : 0.5));
    vec3 step_ = beastFoot(m, H, off, fore ? 1.0 : 0.0, kind == BEAST_HARE ? 4.5 : kind == BEAST_BOAR ? 2.6 : kind == BEAST_FOX ? 3.2 : 2.1);
    // standing, the legs of one side are not set just as the others
    if (m.gait < 0.5) step_.x = side * H * (fore ? 0.018 : -0.030);
    if (m.dead) step_ = vec3(H * (fore ? 0.10 + 0.10 * side : -0.12 - 0.06 * side), H * (0.05 - 0.03 * side), 0.0);
    vec2 top = fore ? a.S : a.J, mid = fore ? a.E : a.K, bend = fore ? a.C : a.O, lock = fore ? a.F : a.G,
         toe = fore ? a.T : a.U;
    float x0 = fore ? a.shoulderX : a.hipX, x1 = fore ? a.foreX : a.hindX;
    top = beastCarried(a, m, top);
    vec2 elbow = beastCarried(a, m, mid) + vec2(0.34 * step_.x, 0.22 * step_.y);
    vec2 foot = lock + step_.xy;
    vec2 knee = beastJoint(elbow, foot, 1.01 * distance(mid, bend), 1.01 * distance(bend, lock), fore ? 1.0 : -1.0);
    // the foot folds back under as it swings
    vec2 tip = toe - lock;
    tip = mix(tip, vec2(-0.75, -0.55) * length(tip), step_.z);
    vec2 end = foot + tip;
    end.y = max(end.y, a.hoofR * 0.55);
    Leg l;
    l.r = fore ? a.foreR : a.hindR;
    l.A = vec3(x0, top.y, top.x);
    l.B = vec3(x1 + 0.012 * H, elbow.y, elbow.x);
    l.C = vec3(x1, knee.y, knee.x);
    l.D = vec3(x1, foot.y, foot.x);
    l.Z = vec3(x1, end.y, end.x);
    vec3 along = l.B - l.A;
    l.ll = length(along);
    l.ax = along.zy / l.ll;
    l.reach = max(beastOff(l.B, l.A, l.Z), beastOff(l.C, l.A, l.Z)) + max(l.r.x * 1.4, 0.07 * H);
    beastL[i] = l;
  }
  beastBase = beastCarried(a, m, a.neck);
  beastHeadAt = m.head.xy + vec2(0.0, m.rise * 0.8);
  vec2 way = beastHeadAt - beastBase;
  float len = max(length(way), 0.01);
  vec2 out_ = vec2(way.y, -way.x) / len;
  beastElbow = beastBase + way * 0.52 + out_ * len * 0.07 * (way.y < 0.0 ? -1.0 : 1.0);
  float tl = a.tail.x;
  vec2 t0 = beastCarried(a, m, vec2(a.rump.x - a.rumpR.z * 0.88, a.rump.y + a.rumpR.y * 0.42));
  float hang = a.tail.z - (m.gait > 1.5 ? (kind == BEAST_FOX ? 0.45 : 1.6) : 0.0);
  beastT0 = vec3(0.0, t0.y, t0.x);
  beastT2 = vec3(0.0, t0.y - sin(hang) * tl, t0.x - cos(hang) * tl);
  beastT2.y = max(beastT2.y, a.tail.y * 0.8);
  beastT1 = mix(beastT0, beastT2, 0.5) + vec3(0.02 * H * sin(seed + 6.28 * m.t), 0.09 * tl, 0.0);
  beastTurn = vec2(cos(m.pitch), sin(m.pitch));
  beastNod = vec2(cos(m.head.z), sin(m.head.z));
}

// the muscle of shoulder and haunch, flat against the trunk and grown into it
float beastMuscle(vec3 p, float d, int i) {
  Leg l = beastL[i];
  float H = beastA.up.y;
  if (beastOff(p, l.A, l.Z) - l.reach > d + 0.24 * H) return d;
  vec3 q = p - mix(l.A, l.B, 0.44) - vec3(0.004 * H, 0.0, 0.0);
  q.zy = vec2(dot(q.zy, l.ax), dot(q.zy, vec2(-l.ax.y, l.ax.x)));
  float muscle = beastEgg(q, vec3(l.r.x * 0.66, l.r.x * ((i & 1) == 0 ? 1.05 : 1.35), l.ll * 0.70));
  return beastMin(d, muscle, 0.16 * H);
}

// the two legs on the side p is on. p is in the animal's frame, x folded to that side
void beastLegs(vec3 p, int first) {
  Beast a = beastA;
  float H = a.up.y;
  for (int leg = 0; leg < 2; leg++) {
    Leg l = beastL[first + leg];
    bool fore = leg == 0;
    vec3 A = l.A, B = l.B, C = l.C, D = l.D, Z = l.Z;
    vec4 r = l.r;
    // a leg well off costs one distance
    float away = beastOff(p, l.A, l.Z) - l.reach;
    if (away > 0.04) {
      beastAdd(away, BEAST_LIMB, vec3(p.y, 0.0, 0.0));
      continue;
    }
    float upper = beastCone(p, mix(A, B, 0.3), B, r.x * 0.70, r.y);
    float shank = beastCone(p, B, C, r.y * (fore ? 0.95 : 1.02), r.z);
    shank = beastMin(shank, beastCone(p, C, D, r.z * 0.86, r.w), 0.022 * H);
    // the knob of the knee and the point of the hock
    shank = beastMin(shank, length(p - C - vec3(0.0, 0.0, fore ? 0.006 : -0.012) * H) - r.z * 1.08, 0.02 * H);
    shank = beastMin(shank, length(p - D) - r.w * 1.18, 0.014 * H);
    shank = beastMin(shank, beastCone(p, D, Z, r.w * 0.86, r.w * 0.96), 0.012 * H);
    float d = beastMin(upper, shank, 0.035 * H);
    if (d < 0.015 && p.y > 0.12 * H)
      d += 0.0014 * (n3(p * vec3(220.0, 45.0, 220.0)) - 0.5) * clamp(2.2 - px * 260.0, 0.0, 1.0) * smoothstep(0.1 * H, 0.45 * H, p.y);
    beastAdd(d * 0.9, BEAST_LIMB, vec3(p.y, p.z - mix(D.z, C.z, clamp(p.y / max(C.y, 0.01), 0.0, 1.0)), p.x - C.x));
    // the hoof or paw: flat below, slanting in front
    vec3 h = p - Z;
    if (dot(h, h) > square(0.09 * H)) continue;
    float hoof = beastCone(h, vec3(0.0, 0.010 * H, -0.010 * H), vec3(0.0, -0.001, 0.008 * H), a.hoofR * 0.82, a.hoofR);
    hoof = max(hoof, -p.y + max(Z.y - 0.55 * a.hoofR - 0.002, 0.0));
    hoof = max(hoof, 0.0016 - abs(h.x) + max(h.y, 0.0));  // cloven
    beastAdd(hoof * 0.9, BEAST_HOOF, h);
  }
}

// the head in its own frame: 0 where it meets the neck, +z along the face
void beastHead(vec3 q, int kind, Beast a, Move m, float seed) {
  float H = a.up.y, side = q.x < 0.0 ? -1.0 : 1.0;
  q.x = abs(q.x);
  float L = a.muzzle.x, drop = a.muzzle.y;
  vec3 sk = a.skull, mid = vec3(0.0, 0.0, sk.z * 0.62);
  float d = beastEgg(q - mid, sk);
  // the face narrows to the nose, the jaw lies under it and drops as it chews
  vec3 root = vec3(0.0, -0.10 * sk.y, sk.z * 1.05), nose = vec3(0.0, -drop - 0.05 * sk.y, sk.z + L);
  float muzzle = beastCone(q * vec3(1.14, 1.0, 1.0), root, nose, a.muzzle.z, a.muzzle.w) * 0.9;
  d = beastMin(d, muzzle, sk.x * 0.75);
  float open_ = max(m.chew, 0.0) * 0.07 * a.muzzle.z / 0.05;
  vec3 chin = vec3(0.0, nose.y - a.muzzle.w * 0.75 - open_ * 0.25, nose.z - a.muzzle.w * 0.8);
  float jaw = beastCone(q, vec3(0.0, -sk.y * 0.55, sk.z * 0.55), chin, sk.y * 0.46, a.muzzle.w * 0.55);
  d = beastMin(d, jaw, sk.x * 0.40);
  // cheek and brow
  d = beastMin(d, beastEgg(q - vec3(sk.x * 0.45, -sk.y * 0.30, sk.z * 0.75), vec3(sk.x * 0.55, sk.y * 0.62, sk.z * 0.60)),
               sk.x * 0.45);
  d = beastMin(d, length(q - a.eye - vec3(-0.35, 0.55, -0.1) * a.eyeR) - a.eyeR * 0.95, a.eyeR * 1.1);
  // the hollow the eye sits in, and the line of the mouth
  float socket = length(q - a.eye - vec3(a.eyeR * 0.55, 0.0, 0.0)) - a.eyeR * 1.15;
  d = max(d, -socket);
  float line = abs(q.y - (nose.y - a.muzzle.w * 0.38 + (nose.z - q.z) * 0.10)) - 0.0022 * H;
  d = max(d, -max(line, max(nose.z - L * 0.62 - q.z, -d - a.muzzle.w * 0.3)));
  beastAdd(d * 0.92, BEAST_FACE, vec3(q.x, q.y, (q.z - sk.z) / L));
  float eye = length(q - a.eye) - a.eyeR;
  beastAdd(eye, BEAST_EYE, (q - a.eye) / a.eyeR);
  if (px < 0.0035 && abs(eye) < a.eyeR) {  // close by: a heavy upper lid over it and a thin one below
    float dy = q.y - a.eye.y + 0.10 * (q.z - a.eye.z);
    float lid = max(abs(eye - 0.10 * a.eyeR) - 0.16 * a.eyeR, min(0.36 * a.eyeR - dy, dy + 0.66 * a.eyeR));
    beastAdd(lid * 0.9, BEAST_LID, q);
  }
  // the wet nose, with its two holes
  float w = a.muzzle.w;
  if (kind == BEAST_BOAR) {
    vec3 s = q - nose - vec3(0.0, 0.004, 0.018);
    float disc = max(length(s.xy * vec2(1.0, 1.08)) - w * 1.20, abs(s.z) - 0.020) - 0.006;
    disc = max(disc, -(length(s - vec3(w * 0.45, 0.004, 0.025)) - w * 0.30));
    beastAdd(disc * 0.9, BEAST_NOSE, s);
    // tusks curving up out of the lower jaw
    float tusk = beastCone(q, vec3(w * 0.85, nose.y - w * 0.55, nose.z - 0.085), vec3(w * 1.55, nose.y - w * 0.15, nose.z - 0.050),
                           0.0130, 0.0095);
    tusk = min(tusk, beastCone(q, vec3(w * 1.55, nose.y - w * 0.15, nose.z - 0.050), vec3(w * 1.62, nose.y + w * 0.72, nose.z - 0.070),
                               0.0095, 0.0022));
    beastAdd(tusk * 0.85, BEAST_TUSK, q);
  } else {
    vec3 s = q - nose - vec3(0.0, w * 0.20, w * 0.62);
    float pad = beastEgg(s, vec3(w * 0.78, w * 0.60, w * 0.55));
    pad = max(pad, -(length(s - vec3(w * 0.50, w * 0.08, w * 0.48)) - w * 0.24));
    beastAdd(pad * 0.9, BEAST_NOSE, s);
  }
  // ears: cupped leaves, turned a little on their own
  float flick = 0.10 * sin(seed * 7.0 + side * 1.9) + (m.gait > 1.5 ? -0.75 : 0.0) + (m.dead ? -0.3 : 0.0);
  vec3 base = vec3(sk.x * 0.72, sk.y * 0.66, sk.z * 0.20);
  vec3 axis = normalize(vec3(a.ear.z, 0.92, -0.26 + flick + (kind == BEAST_HARE ? -0.25 : 0.0)));
  vec3 e = q - base - axis * a.ear.x * 0.50;
  if (dot(e, e) < square(a.ear.x * 0.75)) {
    vec3 across = normalize(cross(axis, vec3(0.75, 0.0, 0.70))), face = cross(across, axis);
    vec3 v = vec3(dot(e, across), dot(e, axis), dot(e, face));
    float u = clamp(v.y / a.ear.x + 0.5, 0.0, 1.0);
    // widest a third of the way up, then to a point
    float wide = a.ear.y * (kind == BEAST_FOX ? 1.0 - 0.75 * u * u : sqrt(max(sin(PI * (0.14 + 0.80 * u)), 0.0)) * (1.0 - 0.25 * u));
    float th = 0.0045 + 0.004 * (1.0 - u) * H;
    float cup = v.z - 0.55 * v.x * v.x / max(a.ear.y, 0.01) + wide * 0.22;
    float leaf = max(abs(cup) - th, max(abs(v.x) - wide, abs(v.y) - a.ear.x * 0.5));
    leaf = min(leaf, beastCone(e, -axis * a.ear.x * 0.50, -axis * a.ear.x * 0.24, a.ear.y * 0.50, a.ear.y * 0.36));
    beastAdd(leaf * 0.7, BEAST_EAR, vec3(v.x / max(wide, 0.004), u, cup));
  } else beastAdd(length(e) - a.ear.x * 0.65, BEAST_EAR, vec3(0.0, 0.5, -1.0));
  // the stag's crown
  if (kind == BEAST_STAG && q.y > 0.0) {
    vec3 A0 = vec3(0.030, 0.055, 0.035), A1 = vec3(0.078, 0.158, -0.038), A2 = vec3(0.152, 0.262, -0.088),
         A3 = vec3(0.218, 0.368, -0.078), A4 = vec3(0.240, 0.462, -0.026), A5 = vec3(0.218, 0.535, 0.048);
    if (beastEgg(q - vec3(0.16, 0.30, 0.02), vec3(0.20, 0.34, 0.20)) < 0.05) {
      float h = beastCone(q, A0, A1, 0.0215, 0.0165);
      h = min(h, beastCone(q, A1, A2, 0.0165, 0.0135));
      h = min(h, beastCone(q, A2, A3, 0.0135, 0.0100));
      h = min(h, beastCone(q, A3, A4, 0.0100, 0.0064));
      h = min(h, beastCone(q, A4, A5, 0.0064, 0.0018));
      // brow tine, bay tine, and two off the upper beam: each in two pieces, bending upward
      h = min(h, beastCone(q, mix(A0, A1, 0.20), vec3(0.070, 0.108, 0.092), 0.0125, 0.0075));
      h = min(h, beastCone(q, vec3(0.070, 0.108, 0.092), vec3(0.080, 0.182, 0.142), 0.0075, 0.0015));
      h = min(h, beastCone(q, A1, vec3(0.108, 0.222, 0.050), 0.0105, 0.0062));
      h = min(h, beastCone(q, vec3(0.108, 0.222, 0.050), vec3(0.112, 0.305, 0.082), 0.0062, 0.0015));
      h = min(h, beastCone(q, A2, vec3(0.160, 0.358, -0.020), 0.0095, 0.0055));
      h = min(h, beastCone(q, vec3(0.160, 0.358, -0.020), vec3(0.152, 0.445, 0.030), 0.0055, 0.0014));
      h = min(h, beastCone(q, A3, vec3(0.290, 0.430, -0.098), 0.0080, 0.0048));
      h = min(h, beastCone(q, vec3(0.290, 0.430, -0.098), vec3(0.308, 0.512, -0.088), 0.0048, 0.0013));
      // the burr it grows from, and the pearls along the beam
      h = min(h, length(vec2(length((q - A0).xz) - 0.022, q.y - A0.y - 0.006)) - 0.009);
      if (h < 0.012) h += 0.0035 * (n3(q * 160.0) - 0.5);
      beastAdd(h * 0.85, BEAST_HORN, q);
    } else beastAdd(beastEgg(q - vec3(0.16, 0.30, 0.02), vec3(0.20, 0.34, 0.20)), BEAST_HORN, q);
  }
}

void beastAnimal(vec3 p, int kind, float seed, float pose) {
  if (!beastReady) beastSetup(kind, pose, seed);
  Beast a = beastA;
  Move m = beastM;
  float H = a.up.y;
  if (m.dead) {
    // on its right side: what stood up now lies along -x, and the legs sag to the ground
    float W = beastWide(a);
    vec3 s = vec3(p.y - W * 0.96, a.chest.y - p.x, p.z);
    s.x += 0.22 * max(a.belly.y - 0.4 * H - s.y, 0.0) + 0.10 * max(s.z - a.neck.x, 0.0);
    p = s;
  }
  float side = p.x < 0.0 ? -1.0 : 1.0;
  vec3 pl = vec3(abs(p.x), p.y, p.z);

  // ---- the neck turns as the head looks round
  vec2 base = beastBase, head = beastHeadAt, way = head - base;
  float len = max(length(way), 0.01);
  vec3 pn = p;
  if (abs(m.look) > 0.001) {
    float along = clamp(dot(p.zy - base, way) / (len * len), 0.0, 1.0);
    pn.xz = turned(vec2(p.x, p.z - base.x), -m.look * along) + vec2(0.0, base.x);
  }
  vec3 N0 = vec3(0.0, base.y, base.x), N1 = vec3(0.0, beastElbow.y, beastElbow.x), N2 = vec3(0.0, head.y, head.x);

  // ---- the trunk, in its own frame: it pitches and rises in the run
  vec2 v = p.zy - vec2(0.0, a.belly.y + m.rise);
  float c = beastTurn.x, s_ = beastTurn.y;
  v = vec2(c * v.x + s_ * v.y, c * v.y - s_ * v.x) + vec2(0.0, a.belly.y);
  vec3 b = vec3(p.x, v.y, v.x);
  float breathe = 1.0 + 0.012 * sin(pc.g.time * (m.gait > 1.5 ? 9.0 : 2.2) + seed) * (m.dead ? 0.0 : 1.0);
  // well clear of the trunk one capsule says how far it is (farther than the softest join reaches, or its edge shows)
  float zr = a.rump.x - a.rumpR.z * 0.6, zc = a.chest.x + a.chestR.z * 0.6;
  float bulk = length(vec3(b.x, b.y - a.belly.y - 0.06 * H, b.z - clamp(b.z, zr, zc))) - 1.45 * a.chestR.y;
  float headRoom = kind == BEAST_STAG ? 0.34 : a.muzzle.x + a.skull.z + a.ear.x + 0.04;
  // most places the walk asks about are in the air: a few capsules round the whole animal say how far that is
  float shell = bulk;
  shell = min(shell, beastCone(pn, N0, N2, a.neckR.x * 2.0 + 0.08 * H, a.neckR.x + 0.08 * H));
  shell = min(shell, length(pn - N2) - headRoom);
  if (kind == BEAST_STAG) shell = min(shell, length(pn - N2 - vec3(0.0, 0.36, 0.0)) - 0.40);
  for (int i = 0; i < 2; i++) {
    Leg l = beastL[(side > 0.0 ? 2 : 0) + i];
    shell = min(shell, beastOff(pl, l.A, l.Z) - l.reach - 0.02 * H);
  }
  shell = min(shell, length(p - mix(beastT0, beastT2, 0.5)) - 0.5 * a.tail.x - a.tail.y * 1.6 - 0.06 * H);
  if (shell > 0.06) {  // farther than the softest join reaches
    if (shell < gearNear) {
      gearNear = shell;
      gearPart = BEAST_TRUNK;
    }
    return;
  }
  float d = bulk;
  if (bulk < 0.17 * H) {
    d = beastEgg(b - vec3(0.0, a.chest.y, a.chest.x), a.chestR * vec3(breathe, 1.0, 1.0));
    d = beastMin(d, beastEgg(b - vec3(0.0, a.belly.y, a.belly.x), a.bellyR * vec3(breathe, 1.0, 1.0)), a.join);
    d = beastMin(d, beastEgg(b - vec3(0.0, a.rump.y, a.rump.x), a.rumpR), a.join);
    // the point of the buttocks, and the brisket between the fore legs
    d = beastMin(d, beastCone(vec3(abs(b.x), b.y, b.z), vec3(a.rumpR.x * 0.45, a.rump.y + 0.45 * a.rumpR.y, a.rump.x - 0.2 * a.rumpR.z),
                              vec3(a.rumpR.x * 0.35, a.rump.y - 0.15 * a.rumpR.y, a.rump.x - 0.88 * a.rumpR.z), 0.075 * H, 0.052 * H),
                 0.06 * H);
    d = beastMin(d, beastEgg(b - vec3(0.0, a.chest.y - 0.45 * a.chestR.y, a.chest.x + 0.55 * a.chestR.z),
                             a.chestR * vec3(0.62, 0.55, 0.52)), a.join * 0.7);
    if (kind == BEAST_BOAR) {  // the high shoulders and the ridge of bristles
      d = beastMin(d, beastEgg(b - vec3(0.0, a.chest.y + 0.50 * a.chestR.y, a.chest.x - 0.02), vec3(0.085, 0.140, 0.230)), 0.11);
    }
  }
  d = beastMuscle(pl, beastMuscle(pl, d, side > 0.0 ? 2 : 0), side > 0.0 ? 3 : 1);
  float trunk = d;

  // ---- the neck: two pieces that bend, from the trunk to the head
  float neck = beastCone(pn, N0, N2, a.neckR.x * 1.7 + 0.06 * len, a.neckR.x * 1.2 + 0.06 * len);
  if (neck < 0.17 * H) {
    float rm = mix(a.neckR.x, a.neckR.y, 0.62);
    neck = beastCone(pn * vec3(1.22, 1.0, 1.0), N0 - vec3(0.0, 0.03 * H, 0.05 * H), N1, a.neckR.x, rm);
    neck = beastMin(neck, beastCone(pn * vec3(1.16, 1.0, 1.0), N1, N2, rm, a.neckR.y), 0.04 * H) / 1.10;
    // the crest above and the throat below fill it out
    neck = beastMin(neck, beastCone(pn * vec3(1.5, 1.0, 1.0), N0 - vec3(0.0, a.neckR.x * 0.55, -0.02 * H),
                                    mix(N1, N2, 0.55), a.neckR.x * 0.62, a.neckR.y * 0.55) / 1.3, 0.05 * H);
  }
  d = beastMin(trunk, neck, 0.15 * H);

  // ---- the tail
  vec3 T0 = beastT0, T1 = beastT1, T2 = beastT2;
  float tail = length(p - mix(T0, T2, 0.5)) - 0.5 * a.tail.x - a.tail.y * 1.6 - 0.06 * H;
  if (tail < 0.04) {
    if (kind == BEAST_FOX) {
      tail = beastCone(p, T0, T1, a.tail.y * 0.42, a.tail.y);
      tail = beastMin(tail, beastCone(p, T1, T2, a.tail.y, a.tail.y * 0.22), 0.03);
      if (tail < 0.03) tail += 0.016 * (n3(vec3(p.x * 70.0, p.y * 70.0, p.z * 26.0) + seed) - 0.5);
    } else if (kind == BEAST_BOAR) {
      tail = beastCone(p, T0, T1, a.tail.y * 1.4, a.tail.y);
      tail = beastMin(tail, beastCone(p, T1, T2, a.tail.y * 0.7, a.tail.y * 0.55), 0.01);
      tail = beastMin(tail, beastCone(p, T2, T2 + vec3(0.0, -0.055, 0.0), 0.020, 0.004), 0.008);
    } else {
      tail = beastCone(p, T0, T2, a.tail.y, a.tail.y * (kind == BEAST_HARE ? 1.0 : 0.45));
    }
  }
  float tailU = clamp(dot(p - T0, T2 - T0) / max(dot(T2 - T0, T2 - T0), 1e-5), 0.0, 1.0);

  // hair: the outline is not smooth. Fine strands lie along the body
  float fur = 0.0;
  if (min(d, tail) < 0.03 && (px < 0.0042 * a.size || kind == BEAST_BOAR)) {
    float fine = clamp(2.2 - px * 620.0 / a.size, 0.0, 1.0), coarse = clamp(2.2 - px * 140.0 / a.size, 0.0, 1.0);
    vec3 q = vec3(b.x, b.y + 0.35 * b.z, b.z);
    float k = H > 0.6 ? 1.0 : 1.9;
    fur = 0.0015 * (n3(q * vec3(130.0, 130.0, 22.0) * k + seed) - 0.5) * coarse;
    if (fine > 0.0) fur += 0.0011 * (n3(q * vec3(330.0, 330.0, 50.0) * k) - 0.5) * fine;
    if (kind == BEAST_BOAR) {
      fur *= 8.0;
      float crest = smoothstep(0.075, 0.0, abs(b.x)) * smoothstep(-0.30, 0.0, b.z) * smoothstep(0.02, 0.10, b.y - a.belly.y);
      fur -= crest * (0.018 + 0.026 * max(n3(vec3(b.x * 110.0, 3.0, b.z * 70.0)) - 0.35, 0.0) * coarse);
    }
    if (kind == BEAST_STAG && neck < trunk) fur *= 9.0;  // the mane on his neck
    if (kind == BEAST_FOX || kind == BEAST_HARE) fur *= 0.8;
  }
  d += fur;
  beastTrunkU = vec3(b.x, (b.y - a.belly.y) / a.chestR.y, b.z);
  beastNeckU = vec3(b.x, pn.y - mix(base.y, head.y, clamp((pn.z - base.x) / max(head.x - base.x, 0.05), 0.0, 1.0)),
                    clamp(dot(pn.zy - base, way) / (len * len), 0.0, 1.0));
  beastBlend = smoothstep(0.05 * H, -0.05 * H, neck - trunk);
  beastAdd(d * 0.9, beastBlend > 0.5 ? BEAST_NECK : BEAST_TRUNK, beastTrunkU);
  beastAdd((tail + fur * 0.7) * 0.9, BEAST_BRUSH, vec3(p.x, p.y - mix(T0.y, T2.y, tailU), tailU));

  // ---- legs
  beastLegs(pl, side > 0.0 ? 2 : 0);

  // ---- the head
  vec3 h = pn - N2;
  if (kind == BEAST_STAG) headRoom = 0.85;
  if (dot(h, h) >= square(headRoom + 0.04)) beastAdd(length(h) - headRoom, BEAST_NECK, vec3(0.0, 0.0, 1.0));
  else {
    float ca = beastNod.x, sa = beastNod.y;
    vec3 q = vec3(h.x, h.z * sa + h.y * ca, h.z * ca - h.y * sa);
    float before = gearNear;
    int made = gearPart;
    vec3 u = beastU;
    gearNear = 1e3;
    beastHead(q, kind, a, m, seed);
    float hd = gearNear;
    // the head grows out of the neck without a seam
    if (gearPart == BEAST_FACE) {
      float joined = beastMin(hd, before, 0.035 * H);
      if (before < hd) {
        gearPart = made;
        beastU = u;
      }
      gearNear = joined;
    } else if (before < hd) {
      gearNear = before;
      gearPart = made;
      beastU = u;
    }
  }
}

// a skin spread on the ground, hair up: the shape of the body with its four legs
void beastPelt(vec3 p, float seed) {
  vec2 q = vec2(abs(p.x), p.z);
  float wob = 0.05 * (n3(vec3(p.x * 9.0, seed, p.z * 9.0)) - 0.5) + 0.02 * (n3(vec3(p.x * 31.0, 1.0, p.z * 31.0)) - 0.5);
  float body = (length(q / vec2(0.34, 0.54)) - 1.0) * 0.34;
  float fore = length(q - vec2(0.18, 0.34) - vec2(0.26, 0.20) * clamp(dot(q - vec2(0.18, 0.34), vec2(0.26, 0.20)) / 0.108, 0.0, 1.0)) - 0.085;
  float hind = length(q - vec2(0.20, -0.36) - vec2(0.24, -0.24) * clamp(dot(q - vec2(0.20, -0.36), vec2(0.24, -0.24)) / 0.1152, 0.0, 1.0)) - 0.095;
  float neck = max(q.x - 0.11 + 0.1 * (p.z - 0.5), abs(p.z - 0.58) - 0.16);
  float edge = beastMin(beastMin(body, min(fore, hind), 0.10), neck, 0.08) + wob;
  float high = 0.016 + 0.022 * n3(vec3(p.x * 5.0, seed + 2.0, p.z * 5.0)) * smoothstep(0.0, -0.2, edge);
  float d = max(abs(p.y - high) - 0.009, edge);
  if (d < 0.02) d += 0.006 * (n3(vec3(p.x * 160.0, p.y * 90.0, p.z * 45.0)) - 0.5);
  beastAdd(d * 0.7, BEAST_PELT, vec3(p.x, edge, p.z));
}

bool kindCentred(int kind) { return false; }

void kindBegin(int kind, float glow) {}

bool kindThin(int kind) { return false; }

bool kindFlame(int made) { return false; }

float kindDist(int kind, vec3 p, float seed, float pose) {
  if (!beastReady) kindBounds(kind, pose, beastLow, beastHigh);
  vec3 o = max(max(beastLow - p, p - beastHigh), 0.0);
  float far = length(o);
  if (beastAsked == 0) {
    beastFirst = p;
    beastAsked = 1;
  } else if (beastAsked == 1 && distance(p, beastFirst) > 0.0001) {
    beastView = normalize(p - beastFirst);
    beastAsked = 2;
  }
  gearNear = 1e3;
  gearPart = BEAST_TRUNK;
  beastU = vec3(0.0);
  if (kind != BEAST_HIDE && !beastReady) beastSetup(kind, pose, seed);
  if (far > 0.08) return far;
  if (kind == BEAST_HIDE) {
    if (pose < -0.5) {  // a drop of blood and its spatter
      float a = bearing(p.z, p.x), r = 0.017 * (0.35 + 1.3 * n3(vec3(a * 3.7, seed, 0.0)));
      float d = length(p.xz) - r;
      for (int i = 0; i < 4; i++) {  // the spatter, drawn out away from the middle
        vec3 h = hash3(ivec2(i, int(seed)), 1501);
        vec2 at = (h.xy - 0.5) * 0.13, out_ = normalize(at + vec2(0.001, 0.0));
        vec2 v = p.xz - at;
        d = min(d, length(vec2(dot(v, out_) * 0.55, dot(v, vec2(-out_.y, out_.x)))) - 0.0022 - 0.0038 * h.z);
      }
      d = max(d, abs(p.y - 0.012) - 0.0015);
      beastAdd(d * 0.8, BEAST_GORE, p);
    } else beastPelt(p, seed);
    return gearNear;
  }
  float size = kind == BEAST_STAG ? 1.21 : 1.0;
  px /= size;
  beastAnimal(p / size, kind, seed, pose);
  px *= size;
  return gearNear * size;
}

// ---- what it is made of

// the coat from far off
vec3 beastCoat(int kind) {
  if (kind == BEAST_HARE) return vec3(0.118, 0.084, 0.052);
  if (kind == BEAST_BOAR) return vec3(0.078, 0.058, 0.042);
  if (kind == BEAST_FOX) return vec3(0.190, 0.072, 0.025);
  if (kind == BEAST_STAG) return vec3(0.096, 0.060, 0.038);
  return vec3(0.122, 0.076, 0.047);
}

vec3 kindFlat(int made, int kind, float seed) {
  if (made == BEAST_HOOF || made == BEAST_NOSE || made == BEAST_EYE) return vec3(0.012, 0.010, 0.009);
  if (made == BEAST_HORN) return vec3(0.22, 0.17, 0.10);
  if (made == BEAST_TUSK) return vec3(0.42, 0.38, 0.27);
  if (made == BEAST_GORE) return vec3(0.030, 0.002, 0.0015);
  if (made == BEAST_PELT) return vec3(0.17, 0.095, 0.045);
  if (made == BEAST_LIMB) return beastCoat(kind) * 0.6;
  return beastCoat(kind);
}

vec3 beastTrunkColour(int kind, vec3 u, vec3 p, float seed, float scale, float cloud, float blot, vec3 coat, vec3 pale,
                      vec3 dark) {
  vec3 c = coat;
  float y = u.y + 0.20 * (cloud - 0.5), x = abs(u.x);
  // dark along the back, pale underneath
  c = mix(c, dark * 1.6, 0.75 * smoothstep(0.35, 1.05, y) * smoothstep(0.14, 0.0, x * (kind == BEAST_BOAR ? 0.6 : 1.0)));
  c = mix(c, c * 1.28, smoothstep(0.30, -0.45, y) * smoothstep(-0.95, -0.55, y));
  c = mix(c, pale, smoothstep(-0.46, -1.04, y + 0.16 * (blot - 0.5)) * (kind == BEAST_BOAR ? 0.35 : 0.92));
  if (kind == BEAST_DEER || kind == BEAST_STAG) {
    // the pale patch round the tail, rimmed dark
    float rear = length(vec2(x, (p.y / scale - 0.80) * 0.82)) + max(u.z + 0.40, 0.0) * 0.9;
    c = mix(c, dark, smoothstep(0.17, 0.135, rear) * step(u.z, -0.34));
    c = mix(c, pale * 1.15, smoothstep(0.14, 0.105, rear) * step(u.z, -0.34));
    // some keep the fawn's spots in two rows along the back
    if (kind == BEAST_DEER && fract(seed * 0.377) < 0.45) {
      vec2 cell = vec2(u.z * 15.0, bearing(u.x, u.y + 0.2) * 5.5);
      vec3 h = hash3(ivec2(int(floor(cell.x)), int(floor(cell.y))), 1505);
      float spot = smoothstep(0.34, 0.20, length(fract(cell) - 0.3 - 0.4 * h.xy)) * step(0.35, h.z);
      c = mix(c, pale, 0.75 * spot * smoothstep(0.1, 0.45, y) * smoothstep(1.2, 0.8, y) * smoothstep(-0.36, -0.28, u.z));
    }
  }
  if (kind == BEAST_HARE) c = mix(c, vec3(0.20, 0.16, 0.11), 0.6 * smoothstep(-0.03, -0.13, u.z));  // greyer haunches
  if (kind == BEAST_FOX) {
    c = mix(c, pale, smoothstep(-0.20, -0.65, y) * smoothstep(0.02, 0.14, u.z));
    c = mix(c, vec3(0.33, 0.20, 0.09), 0.5 * smoothstep(-0.10, -0.20, u.z) * smoothstep(0.3, 0.8, blot));
  }
  return c;
}

vec3 beastNeckColour(int kind, vec3 u, float cloud, float tuft, vec3 coat, vec3 pale, vec3 dark) {
  vec3 c;
  float under = smoothstep(0.01, -0.07, u.y + 0.03 * (cloud - 0.5));
  c = mix(coat, dark * 1.8, 0.45 * smoothstep(0.02, 0.09, u.y));
  if (kind == BEAST_STAG) c = mix(coat * 0.72, dark * 1.5, smoothstep(0.3, 0.7, tuft));  // the dark mane
  if (kind == BEAST_DEER) c = mix(c, pale * 0.8, under * smoothstep(0.55, 0.95, u.z));
  if (kind == BEAST_FOX || kind == BEAST_HARE) c = mix(c, pale, under);
  if (kind == BEAST_BOAR) c = mix(coat, dark, smoothstep(0.02, 0.10, u.y));
  return c;
}

GearLook kindLook(int kind, vec3 p, vec3 n, float seed, float foot, float pose) {
#ifndef GEAR_PART_KNOWN
  kindDist(kind, p, seed, pose);
#endif
  int made = gearPart;
  vec3 u = beastU;
  GearLook g = GearLook(vec3(0.0), 0.88, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
  float scale = kind == BEAST_STAG ? 1.21 : 1.0;
  vec3 w = p / scale + 3.0 * hash3(ivec2(int(seed), 5), 1503);
  float H = kind == BEAST_HARE ? 0.29 : kind == BEAST_BOAR ? 0.56 : kind == BEAST_FOX ? 0.45 : 1.25;
  float cloud = n3(w * 7.0), blot = n3(w * 23.0);
  // hair: streaks along the way it lies; on the legs that is downward
  vec3 lie = made == BEAST_LIMB ? vec3(330.0, 55.0, 330.0) : made == BEAST_FACE ? vec3(380.0, 380.0, 110.0) : vec3(260.0, 260.0, 55.0);
  float hair = gearFine(w * lie / 260.0, 260.0, foot), tuft = gearFine(w * vec3(1.0, 1.0, 0.45), 75.0, foot);
  float grizzle = gearFine(w, 210.0, foot);
  vec3 coat = beastCoat(kind), pale = vec3(0.38, 0.33, 0.24), dark = coat * 0.32;
  if (kind == BEAST_BOAR) pale = vec3(0.150, 0.118, 0.080), dark = vec3(0.012, 0.009, 0.007);
  if (kind == BEAST_FOX) pale = vec3(0.46, 0.42, 0.34), dark = vec3(0.018, 0.012, 0.009);
  if (kind == BEAST_HARE) pale = vec3(0.36, 0.32, 0.24), dark = vec3(0.022, 0.015, 0.010);
  vec3 c = coat;
  float furry = 1.0;

  if (made == BEAST_TRUNK || made == BEAST_NECK) {
    c = beastTrunkColour(kind, beastTrunkU, p, seed, scale, cloud, blot, coat, pale, dark);
    if (beastBlend > 0.0) c = mix(c, beastNeckColour(kind, beastNeckU, cloud, tuft, coat, pale, dark), beastBlend);
  } else if (made == BEAST_FACE) {
    float along = u.z, y = u.y;
    c = mix(coat * 0.85, dark * 1.5, smoothstep(0.25, 0.95, along) * 0.6);
    if (kind == BEAST_DEER || kind == BEAST_STAG) {
      c = mix(c, dark, 0.45 * smoothstep(0.030, 0.0, u.x) * smoothstep(0.0, 0.25, y + 0.02) * step(along, 0.8));
      c = mix(c, pale, 0.55 * smoothstep(0.55, 0.74, along + 0.08 * (blot - 0.5)) * smoothstep(0.92, 0.76, along));  // the pale ring of the muzzle
      c = mix(c, dark, smoothstep(0.82, 0.90, along) * step(-0.055, y));
      c = mix(c, pale, smoothstep(-0.045, -0.075, y + 0.010 * (blot - 0.5)));  // chin and throat
    } else if (kind == BEAST_FOX) {
      c = mix(coat, pale, smoothstep(0.004, -0.020, y + 0.012 * (blot - 0.5)));
      c = mix(c, dark, 0.8 * smoothstep(0.018, 0.008, abs(u.x - 0.022 - along * -0.01)) * smoothstep(0.05, 0.35, along) *
                           step(-0.008, y));  // the tear marks
    } else if (kind == BEAST_HARE) {
      c = mix(c, pale, smoothstep(-0.012, -0.030, y));
    } else {
      c = mix(coat * (0.8 + 0.6 * grizzle), dark, smoothstep(0.55, 0.95, along));
    }
    // round the eye itself: a little paler skin and the dark rim of the lids
    Beast a = beastA;
    float ring = length(vec3(u.x, y, u.z * a.muzzle.x + a.skull.z) - a.eye) / a.eyeR;
    if (kind != BEAST_BOAR) c = mix(c, pale, smoothstep(2.3, 1.7, ring) * 0.22);
    c = mix(c, dark * 0.5, smoothstep(1.55, 1.15, ring));
  } else if (made == BEAST_EAR) {
    bool inner = u.z > 0.0;
    c = inner ? mix(vec3(0.21, 0.135, 0.10), pale, smoothstep(0.35, 0.95, abs(u.x))) : coat * 0.85;
    if (inner) c = mix(c, dark, smoothstep(0.80, 0.98, abs(u.x)));
    if (kind == BEAST_HARE) c = mix(c, vec3(0.010), smoothstep(0.74, 0.82, u.y));
    else c = mix(c, dark, smoothstep(0.72, 0.92, u.y) * (kind == BEAST_FOX && !inner ? 1.0 : 0.6));
    if (kind == BEAST_FOX && !inner) c = mix(c, dark, smoothstep(0.25, 0.55, u.y));
    if (kind == BEAST_BOAR) c = mix(dark, coat, 0.5);
  } else if (made == BEAST_LIMB) {
    float y = p.y / scale / H;
    float shin = smoothstep(0.50, 0.22, p.y / scale / (kind == BEAST_HARE ? 0.20 : kind == BEAST_BOAR ? 0.55 : kind == BEAST_FOX ? 0.36 : 0.90));
    c = mix(coat, coat * 0.55, shin);
    if (kind == BEAST_DEER || kind == BEAST_STAG) c = mix(c, pale * 0.75, smoothstep(-0.004, -0.020, u.z) * (1.0 - 0.5 * shin));
    if (kind == BEAST_FOX) c = mix(coat, dark, smoothstep(0.20, 0.55, shin + 0.3 * (cloud - 0.5)));  // black stockings
    if (kind == BEAST_BOAR) c = mix(coat, dark, shin);
    if (kind == BEAST_HARE) c = mix(coat * 1.1, pale, 0.4 * shin);
  } else if (made == BEAST_BRUSH) {
    if (kind == BEAST_FOX) c = mix(mix(coat, dark * 3.0, 0.4 * smoothstep(0.55, 0.8, blot)), pale * 1.2,
                                   smoothstep(0.70, 0.80, u.z + 0.14 * (tuft - 0.5)));
    else if (kind == BEAST_HARE) c = mix(pale * 1.3, dark, smoothstep(0.004, 0.018, u.y));
    else if (kind == BEAST_BOAR) c = dark * 1.6;
    else c = mix(pale, dark, smoothstep(0.0, 0.025, u.y));
  } else if (made == BEAST_HOOF) {
    c = vec3(0.017, 0.013, 0.010) * (0.7 + 0.8 * blot);
    if (kind == BEAST_HARE || kind == BEAST_FOX) c = kind == BEAST_FOX ? dark : coat;
    else g.rough = 0.35, furry = 0.0;
  } else if (made == BEAST_EYE) {
    // a dark wet ball, the sky caught in it
    c = vec3(0.012, 0.006, 0.003);
    g.rough = 0.02;
    furry = 0.0;
    float glint = dot(normalize(u), normalize(vec3(n.x < 0.0 ? -0.55 : 0.55, 0.62, 0.55)));
    g.glow = vec3(0.75, 0.82, 0.92) * smoothstep(0.945, 0.985, glint) * max(pc.g.sun.y + 0.15, 0.20) * (pose >= 5.0 ? 0.12 : 1.0);
  } else if (made == BEAST_LID) {
    c = mix(dark * 0.8, coat * 0.6, 0.35 * blot);
    g.rough = 0.6;
    furry = 0.0;
  } else if (made == BEAST_NOSE) {
    c = kind == BEAST_BOAR ? vec3(0.085, 0.055, 0.045) : kind == BEAST_HARE ? vec3(0.13, 0.065, 0.045) : vec3(0.010, 0.008, 0.007);
    c *= 0.75 + 0.5 * gearFine(w, 340.0, foot);
    g.rough = 0.30;
    g.wet = 0.6;
    furry = 0.0;
  } else if (made == BEAST_HORN) {
    float groove = gearFine(vec3(p.x * 420.0, p.y * 60.0, p.z * 420.0) / 420.0, 420.0, foot);
    c = mix(vec3(0.050, 0.028, 0.014), vec3(0.24, 0.17, 0.085), groove * 0.7 + 0.3 * blot);
    c = mix(c, vec3(0.55, 0.47, 0.32), smoothstep(0.42, 0.52, u.y) + smoothstep(0.12, 0.18, u.z));  // polished tips
    g.rough = 0.45;
    furry = 0.0;
  } else if (made == BEAST_TUSK) {
    c = vec3(0.47, 0.41, 0.27) * (0.75 + 0.4 * blot);
    g.rough = 0.3;
    furry = 0.0;
  } else if (made == BEAST_PELT) {
    float edge = u.y;
    c = mix(vec3(0.165, 0.080, 0.032), vec3(0.060, 0.030, 0.015), clamp(smoothstep(0.14, 0.0, abs(u.x)) + 0.9 * (cloud - 0.5), 0.0, 1.0));
    c = mix(c, vec3(0.34, 0.26, 0.16), smoothstep(-0.065, -0.030, edge + 0.04 * (tuft - 0.5)));
    c = mix(c, vec3(0.27, 0.15, 0.095), smoothstep(-0.016, -0.004, edge));  // the raw rim
  } else {
    // fresh it is red and glistens, then it dries dark and dull
    float dry = clamp(-1.0 - pose, 0.0, 1.0);
    c = mix(vec3(0.060, 0.0030, 0.0018), vec3(0.016, 0.0028, 0.0016), dry) * (0.7 + 0.6 * blot);
    g.rough = mix(0.20, 0.75, dry);
    g.wet = 0.5 * (1.0 - dry);
    furry = 0.0;
  }

  if (furry > 0.0) {
    // each animal its own shade; the hair breaks the colour up, coarser patches under it
    c *= 1.0 + 0.16 * (fract(seed * 0.731) - 0.5);
    float grain = kind == BEAST_HARE ? 1.3 : kind == BEAST_BOAR ? 1.5 : 0.8;
    c *= 1.0 + grain * (0.52 * (hair - 0.5) + 0.18 * (grizzle - 0.5)) + 0.07 * (tuft - 0.5) + 0.10 * (cloud - 0.5);
    // pale tips catch the light
    c += (kind == BEAST_BOAR ? vec3(0.075, 0.065, 0.048) : coat * 0.30) * smoothstep(0.68, 0.86, grizzle * 0.4 + hair * 0.6);
    // the hairs at the outline let the light through
    float edge_ = 1.0 - min(abs(dot(n, beastView)), 1.0);
    c = mix(c, c * 1.7 + pale * 0.10, 0.8 * edge_ * edge_ * edge_);
    g.bump = gearTilt(w, vec3(lie.x, lie.y, lie.z), made == BEAST_FACE ? 0.0005 : kind == BEAST_BOAR ? 0.0016 : 0.0007, foot, n);
    // hair is soft: no sheen but a faint one along the back
    g.rough = kind == BEAST_BOAR ? 0.78 : 0.90;
  }
  // wet in the rain
  float rain = pc.g.weather.z;
  if (made != BEAST_EYE) {
    c *= 1.0 - 0.30 * rain;
    g.wet = max(g.wet, rain * 0.7);
    g.rough = mix(g.rough, 0.45, rain * 0.6);
  }
  g.alb = max(c, vec3(0.0));
  return g;
}

void kindGlow(int kind, float glow, inout GearLook g) {}

// how dark the ground is at p (on it) under an animal: there the sky is shut out (gear.frag speckles it in)
float kindShade(int kind, vec3 p, float pose) {
  if (kind == BEAST_HIDE) return 0.0;
  Beast a = beastShape(kind);
  float W = beastWide(a), mid = 0.5 * (a.chest.x + a.rump.x), half_ = 0.5 * (a.chest.x - a.rump.x) + a.chestR.z;
  p /= a.size;
  if (pose >= 5.0) p.x += 0.6 * a.chest.y, W = 0.45 * a.chest.y;
  float r = length(vec2(p.x / (1.25 * W), (p.z - mid) / (1.05 * half_)));
  return (pose >= 5.0 ? 0.55 : 0.46) * smoothstep(1.15, 0.25, r);
}
#endif
