// Coconut palms, grown from numbers: no mesh, no picture. The drawing (tree.vert, tree.frag) and the shadow on the ground
// (tree.comp) ask the same functions, so they agree. Everything is in metres in the palm's own frame: its foot at 0, it leans
// towards +x, and yaw turns it. The trunk is a line with a thickness, palmAxis() and palmThick(). Whatever cuts it later needs
// only those two. trunk height, how far the top leans out, how it bends, leaf length; leaves alive and dead, coconuts; key: for
// its random numbers
struct Palm {
  float H, lean, curve, L, size;
  int green, dry, nuts, key;
  bool tall, drift;
};

Palm palmOf(int kind, vec3 h, float size) {
  Palm p;
  p.tall = kind == 24;
  p.drift = kind == 36;
  p.size = size;
  p.key = int(h.x * 65521.0) + 7 * int(h.z * 8191.0);
  p.curve = h.z;
  if (p.tall) {
    p.H = size * (5.6 + 3.8 * h.x);
    p.lean = size * (0.3 + 2.9 * h.y * h.y);
    p.L = size * (3.4 + 0.6 * h.z);
    p.green = 19 + int(h.y * 5.0);
    p.dry = 1 + int(fract(h.x * 7.0) * 4.0);
    p.nuts = int(fract(h.z * 11.0) * 9.0);
  } else {
    p.H = size * (0.45 + 1.5 * h.x);
    p.lean = size * 0.35 * h.y;
    p.L = size * (2.3 + 0.7 * h.z);
    p.green = 12 + int(h.y * 4.0);
    p.dry = int(fract(h.x * 7.0) * 3.0);
    p.nuts = 0;
  }
  // not a palm: a trunk the sea has thrown on the beach
  if (p.drift) {
    p.H = size * (1.5 + 3.3 * h.x);
    p.lean = p.H * 0.10 * h.y;
    p.L = 0.1;
    p.green = p.dry = p.nuts = 0;
  }
  return p;
}

// the most one palm has; leaflets to one side of a leaf
const int PALM_LEAVES = 28, PALM_NUTS = 8, LEAFLETS = 44;

// like meshOf: height and radius that hold any palm of this kind
vec4 palmBox(int kind) { return kind == 24 ? vec4(0.0, 0.0, 12.5, 6.8) : vec4(0.0, 0.0, 4.2, 3.6); }

// t: 0 the ground, 1 under the crown
vec3 palmAxis(Palm p, float t) {
  return vec3(p.lean * mix(t * t * (1.6 - 0.6 * t), 2.0 * t - t * t, p.curve), p.H * t,
              p.size * 0.09 * t * sin(4.5 * t + 6.28 * p.curve));
}

// swollen at the foot, a little at the top where the leaves hold on
float palmThick(Palm p, float t) {
  if (p.drift)
    return p.size * (mix(0.135, 0.072, t) * (0.80 + 0.40 * p.curve) + 0.010 * sin(t * 9.0 + p.curve * 20.0) -
                     0.03 * smoothstep(0.93, 1.0, t));
  float s = max(p.H * t, 0.0) / p.size;
  return p.size * ((p.tall ? 0.105 : 0.085) + 0.045 * (1.0 - t) + (p.tall ? 0.13 : 0.07) * exp(-s / 0.34) +
                   0.035 * smoothstep(0.35, 0.02, p.H * (1.0 - t) / p.size));
}

// ---- chopped palms. A piece of a trunk is a body (LOG in bodies.glsl) that remembers which stretch of which palm it was, so it
// looks the same lying down. RK[0]: the group it hangs together with, from where to where (0 to 1 up the trunk), 1 = the crown.
// RK[1]: random numbers of the palm, its size, less than 0 for a young one
vec4 qmul(vec4 a, vec4 b) { return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz)); }

vec4 qinv(vec4 q) { return vec4(-q.xyz, q.w); }

vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

Palm palmFrom(vec4 r) { return r.w > 9.0 ? palmOf(36, r.xyz, r.w - 10.0) : palmOf(r.w < 0.0 ? 25 : 24, r.xyz, abs(r.w)); }

vec3 palmAlong(Palm p, float t) { return normalize(palmAxis(p, t + 0.01) - palmAxis(p, t - 0.01)); }

// where a piece is in the standing palm: its middle, half its length and how it is turned (its own x axis points up the trunk)
vec4 logRest(Palm p, float a, float b, bool crown, out vec3 mid, out float half_) {
  vec3 A = palmAxis(p, a), B = palmAxis(p, b), d;
  if (crown) {
    d = palmAlong(p, 1.0);
    half_ = 0.26 * p.size;
    mid = palmAxis(p, 1.0) + d * half_ * 0.9;
  } else {
    d = B - A;
    half_ = max(0.5 * length(d), 1e-3);
    d /= 2.0 * half_;
    mid = 0.5 * (A + B);
  }
  return normalize(vec4(0.0, -d.z, d.y, 1.0 + d.x));
}

// the notch: a wedge with its mouth at angle c.z round the trunk. Moves a point of the trunk's skin to the face of the cut; gives
// how far that was
float notch(Palm p, vec3 c, float t, vec3 o, vec3 al, inout vec3 x, inout vec3 n) {
  // c: height (0 to 1), depth (share of the thickness), angle
  if (c.y <= 0.0) return 0.0;
  float r = palmThick(p, c.x), dy = (t - c.x) * p.H, open = 0.35 * r + 0.75 * r * c.y;
  if (abs(dy) > open) return 0.0;
  vec3 d = vec3(cos(c.z), 0.0, sin(c.z));
  d = normalize(d - al * dot(d, al));
  float most = r * (1.0 - 2.0 * c.y * (1.0 - abs(dy) / open)), at = dot(x - o, d);
  if (at <= most) return 0.0;
  x -= d * (at - most);
  n = normalize(d * open + al * sign(dy) * 2.0 * r * c.y);
  return at - most;
}

// rings of a chopped trunk: half of them close together at the notch
float ringsAt(float u, float lo, float hi, float cut, float wide) {
  if (cut <= lo || cut >= hi) return mix(lo, hi, u);
  float a = max(lo, cut - wide), b = min(hi, cut + wide);
  return u < 0.25 ? mix(lo, a, u * 4.0) : u > 0.75 ? mix(b, hi, u * 4.0 - 3.0) : mix(a, b, u * 2.0 - 0.5);
}

// where it starts, outwards, sideways; angle it starts at, how much it bends down, length; age: 0 the newest, 1 the oldest green
// one, over 1 dead
struct Leaf {
  vec3 at, f, s;
  float lift, droop, len, roll, bow, age;
};

Leaf palmLeaf(Palm p, int i) {
  vec3 h = hash3(ivec2(i, p.key), 901), e = hash3(ivec2(i, p.key), 902);
  Leaf l;
  float az = float(i) * 2.39996 + (h.x - 0.5) * 0.6;
  l.f = vec3(cos(az), 0.0, sin(az));
  l.s = vec3(-l.f.z, 0.0, l.f.x);
  l.age = (float(i) + 0.5) / float(p.green);
  l.lift = mix(1.42, p.tall ? -0.40 : 0.15, pow(min(l.age, 1.0), 0.9)) + (h.y - 0.5) * 0.24;
  l.droop = mix(0.35, 1.45, smoothstep(0.0, 0.55, l.age)) * (0.8 + 0.4 * h.z);
  l.len = p.L * mix(0.60, 1.0, smoothstep(0.0, 0.22, l.age)) * (0.88 + 0.20 * e.x);
  l.roll = (e.y - 0.5) * 1.1;
  l.bow = (e.z - 0.5) * 0.22;
  // dead: it hangs down along the trunk
  if (i >= p.green) {
    l.age = 1.2 + 0.8 * h.y;
    l.lift = (p.tall ? -1.15 : -0.55) - 0.25 * h.z;
    l.droop = 0.5;
    l.len *= 0.82;
  }
  l.droop = clamp(l.droop, 0.25, l.lift + 1.65);
  l.droop = max(l.droop, 0.2);
  l.at = palmAxis(p, 1.0) + vec3(0.0, 0.05 * p.size * (1.0 - 2.0 * min(l.age, 1.2)), 0.0) + l.f * 0.07 * p.size;
  return l;
}

vec3 leafRib(Leaf l, float t, out vec3 dir, out vec3 nrm) {
  // an arc of a circle: angle l.lift at the start, l.droop less at the tip
  float e = l.lift - l.droop * t;
  dir = l.f * cos(e) + vec3(0.0, sin(e), 0.0);
  nrm = -l.f * sin(e) + vec3(0.0, cos(e), 0.0);
  return l.at + l.len / l.droop * ((sin(l.lift) - sin(e)) * l.f + vec3(0.0, cos(e) - cos(l.lift), 0.0)) +
         l.s * (l.bow * l.len * t * t);
}

const float STALK = 0.15;  // the first part of a leaf is bare stalk

// a point on a leaflet. u: 0..1 along the leaf, sd: side -1 or 1, w: 0 at the rib, 1 at its tip. n: its upper side, wide: across
// it
vec3 leaflet(Leaf l, float u, float sd, float w, float loose, out vec3 n, out vec3 wide) {
  vec3 dir, nrm, b = leafRib(l, STALK + (1.0 - STALK) * u, dir, nrm);
  float r = l.roll * u, old = min(l.age, 1.0);
  vec3 s = l.s * cos(r) + nrm * sin(r);
  nrm = cross(s, dir);
  float ll = l.len * 0.255 * min(1.0, 0.45 + 4.5 * u) * (1.0 - 0.70 * u * u * u) * (1.0 + 0.25 * (loose - 0.5)),
        c = mix(0.28, 0.86, u), hang = mix(0.25, 0.85, old) * (0.7 + 0.6 * loose);
  if (l.age > 1.0) hang = 1.2;
  vec3 d = normalize(dir * c + s * (sd * sqrt(1.0 - c * c)) + nrm * mix(0.42, 0.0, old)),
       x = b + ll * (d * (w * (1.0 - 0.25 * hang * w)) - vec3(0.0, 0.50 * hang * w * w, 0.0)),
       dd = normalize(d * (1.0 - 0.5 * hang * w) - vec3(0.0, hang * w, 0.0));
  wide = normalize(dir - dd * dot(dir, dd));
  n = cross(dd, wide) * sd;
  return x;
}

// times half the widest, 2.3 cm
float leafletWide(float w) { return (0.55 + 0.45 * smoothstep(0.0, 0.18, w)) * pow(max(1.0 - w, 0.0), 0.55); }

const float LEAFLET_HALF = 0.0235;

// how many corners: trunk, stalks, leaflets, nuts. d: 0 near, every leaflet is there; 1 and 2: each side of a leaf is a sheet,
// and the gaps are worked out per pixel
ivec2 trunkGrid(int d) { return d == 0 ? ivec2(30, 16) : d == 1 ? ivec2(12, 8) : ivec2(5, 4); }

ivec2 ribGrid(int d) { return d == 0 ? ivec2(10, 5) : d == 1 ? ivec2(6, 3) : ivec2(0); }

ivec2 sheetGrid(int d) { return d == 1 ? ivec2(7, 2) : ivec2(4, 1); }

ivec2 nutGrid(int d) { return d == 0 ? ivec2(7, 10) : d == 1 ? ivec2(4, 5) : ivec2(0); }

int corners(ivec2 g) { return g.x * g.y * 6; }

// a piece lying about: along it, round it; and its two ends
ivec2 logGrid(bool close) { return close ? ivec2(72, 22) : ivec2(3, 8); }

ivec2 capGrid(bool close) { return close ? ivec2(4, 22) : ivec2(1, 8); }

// what stands out of a piece of driftwood besides its roundness: the stumps of its roots at one end, and of branches along it
float driftSkin(Palm p, float t, float a) {
  float r = palmThick(p, t),
        k = r * (0.95 * exp(-t * p.H / (0.13 * p.size)) * pow(0.5 + 0.5 * sin(a * 4.0 + p.curve * 30.0), 1.5) +
                 0.07 * sin(a * 2.0 + t * 7.0) + 0.05 * sin(a * 3.0 - t * 11.0));
  for (int i = 0; i < 4; i++) {
    vec3 h = hash3(ivec2(i, p.key), 907);
    float da = mod(a - 6.2832 * h.x + 3.14159, 6.2832) - 3.14159, dt = (t - 0.16 - 0.76 * (float(i) + h.y) / 4.0) * p.H / r,
          q = da * da / 0.16 + dt * dt / 0.30;
    if (q < 4.0) k += r * (0.35 + 1.5 * h.z * h.z) * exp(-q * q);
  }
  return k;
}

// one corner of a piece that lies about: its skin, then its two ends, in the frame of the standing palm. uv: share of the way
// round, metres up; bare: where it was cut
void logCorner(Palm p, vec2 ab, vec3 cut, int v, bool close, int id, out vec3 x, out vec3 n, out vec2 uv, out float bare) {
  ivec2 g = logGrid(close), e = capGrid(close);
  bare = 0.0;
  if (v < corners(g)) {
    int q = v / 6, k = v % 6;
    vec2 c = vec2(q % g.x, q / g.x) + vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5);
    float t = cut.y > 0.0 ? ringsAt(c.x / float(g.x), ab.x, ab.y, cut.x, 1.2 * palmThick(p, cut.x) / p.H)
                          : mix(ab.x, ab.y, c.x / float(g.x)),
          a = c.y / float(g.y) * 2.0 * PI;
    vec3 o = palmAxis(p, t), al = palmAlong(p, t), z = normalize(cross(vec3(1, 0, 0), al)), y = cross(al, z);
    float r = palmThick(p, t);
    n = y * cos(a) + z * sin(a);
    if (p.drift) {
      const float E = 0.06;
      float s = driftSkin(p, t, a), R = max(r + s, 0.3 * r), sa = (driftSkin(p, t, a + E) - s) / E,
            st = (palmThick(p, t + 0.01) + driftSkin(p, t + 0.01, a) - r - s) / (0.01 * p.H);
      x = o + n * R;
      n = normalize(n - (z * cos(a) - y * sin(a)) * (sa / R) - al * clamp(st, -2.0, 2.0));
    } else x = o + n * r;
    bare = min(notch(p, cut, t, o, al, x, n) * 100.0, 1.0);
    uv = vec2(c.y / float(g.y), p.H * t);
    return;
  }
  v -= corners(g);
  bool up = v >= corners(e);
  if (up) v -= corners(e);
  int q = v / 6, k = v % 6;
  ivec2 c = ivec2(q % e.x, q / e.x) + ivec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5);
  float t = up ? ab.y : ab.x, u = float(c.x) / float(e.x), a = float(c.y) / float(e.y) * 2.0 * PI;
  bool worn = p.drift && (t < 0.001 || t > 0.999);
  float r = (palmThick(p, t) + (p.drift ? driftSkin(p, t, a) : 0.0)) * u;
  vec3 al = palmAlong(p, t), z = normalize(cross(vec3(1, 0, 0), al)), y = cross(al, z), d = y * cos(a) + z * sin(a);
  n = up ? al : -al;
  x = palmAxis(p, t) + d * r +
      n * (worn                 ? 0.45 * palmThick(p, t) * (1.0 - u * u)
           : u > 0.1 && u < 0.9 ? 0.030 * p.size * (hash3(ivec2(c.x, c.y % e.y), id).x - 0.4)
                                : 0.0);
  if (worn) n = normalize(n + d * u * 0.9);
  bare = worn ? 0.0 : 1.0;
  uv = vec2(float(c.y) / float(e.y), p.H * t + (worn ? (up ? -1.0 : 1.0) * (1.0 - u) * 0.1 : 0.0));
}

int leafletCorners(int d) { return d == 0 ? 2 * LEAFLETS * 12 : 2 * corners(sheetGrid(d)); }

int palmCorners(int d) {
  return corners(trunkGrid(d)) + PALM_LEAVES * (corners(ribGrid(d)) + leafletCorners(d)) + PALM_NUTS * corners(nutGrid(d));
}

// how much sunlight the palm's own crown lets through to x: the way through a flat ball of leaves
float palmSun(Palm p, vec3 x, vec3 S) {
  vec3 c = palmAxis(p, 1.0) - vec3(0.0, 0.10 * p.L, 0.0), r = vec3(0.80, 0.48, 0.80) * p.L, o = (x - c) / r, D = S / r;
  float a = dot(D, D), b = dot(o, D), q = b * b - a * (dot(o, o) - 1.0);
  if (q <= 0.0) return 1.0;
  q = sqrt(q);
  return exp(-1.25 * max(0.0, (q - b) / a - max(0.0, (-b - q) / a)) / p.L);
}

// the shadow on level ground. q: the place, from the foot, in the palm's frame; lean: how far the light moves sideways for every
// metre down
float segOff(vec2 p, vec2 a, vec2 b, out float k) {
  vec2 d = b - a;
  k = clamp(dot(p - a, d) / max(dot(d, d), 1e-5), 0.0, 1.0);
  return length(p - a - d * k);
}

// the same for the crown of a felled palm, however it lies. x and S in the standing palm's frame
float crownShadow(Palm p, vec3 x, vec3 S) {
  vec3 A = normalize(abs(S.y) < 0.9 ? cross(S, vec3(0, 1, 0)) : cross(S, vec3(1, 0, 0))), B = cross(S, A), d, n,
       top = palmAxis(p, 1.0) - x;
  if (length(vec2(dot(top, A), dot(top, B))) > p.L || dot(top, S) < -p.L) return 1.0;
  float v = 1.0;
#define ONTO(y) vec2(dot((y) - x, A), dot((y) - x, B))
  for (int i = 0; i < p.green + p.dry; i++) {
    Leaf l = palmLeaf(p, i);
    vec3 m = leafRib(l, 0.55, d, n), e = leafRib(l, 1.0, d, n), s = leafRib(l, 0.10, d, n);
    if (dot(m - x, S) < -0.15) continue;
    float k, k2, o1 = segOff(vec2(0.0), ONTO(s), ONTO(m), k), o2 = segOff(vec2(0.0), ONTO(m), ONTO(e), k2), o = min(o1, o2),
                 u = o1 < o2 ? 0.5 * k : 0.5 + 0.5 * k2, w = 0.20 * l.len * min(1.0, 0.35 + 4.0 * u) * (1.0 - 0.55 * u * u * u);
    v *= 1.0 - 0.50 * smoothstep(1.15 * w, 0.15 * w, o);
  }
  return v;
}

float palmShadow(Palm p, vec2 q, vec2 lean, vec3 c) {
// c: as in notch(); a depth of 1 leaves only the stump
#define FLAT(x) ((x).xz - lean * (x).y)
  float v = 1.0, k;
  vec3 d, n, top = palmAxis(p, 1.0);
  bool stump = c.y >= 1.0;
  float upTo = stump ? c.x : 1.0;
  if (!stump && distance(q, FLAT(top)) < p.L * (1.0 + length(lean)))
    for (int i = 0; i < p.green + p.dry; i++) {
      Leaf l = palmLeaf(p, i);
      vec2 a = FLAT(leafRib(l, 0.10, d, n)), b = FLAT(leafRib(l, 0.55, d, n)), c = FLAT(leafRib(l, 1.0, d, n));
      float k2, o1 = segOff(q, a, b, k), o2 = segOff(q, b, c, k2), o = min(o1, o2), u = o1 < o2 ? 0.5 * k : 0.5 + 0.5 * k2,
                w = 0.20 * l.len * min(1.0, 0.35 + 4.0 * u) * (1.0 - 0.55 * u * u * u);
      v *= 1.0 - 0.50 * smoothstep(1.15 * w, 0.15 * w, o);
    }
  vec2 a = vec2(0.0);
  for (int i = 1; i <= 4; i++) {
    vec2 b = FLAT(palmAxis(p, upTo * float(i) / 4.0));
    float o = segOff(q, a, b, k);
    v = min(v, 0.06 + 0.94 * smoothstep(0.08, 0.30, o / p.size));
    a = b;
  }
  return v;
}
