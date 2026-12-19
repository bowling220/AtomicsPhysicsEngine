// Coconut palms, grown from numbers: no mesh, no picture. The drawing (tree.vert, tree.frag) and the shadow on the ground (tree.comp) ask the
// same functions, so they agree. Everything is in metres in the palm's own frame: its foot at 0, it leans towards +x, and yaw turns it.
// The trunk is a line with a thickness, palmAxis() and palmThick(). Whatever cuts it later needs only those two.
struct Palm { float H, lean, curve, L, size; int green, dry, nuts, key; bool tall; };   // trunk height, how far the top leans out, how it bends, leaf length; leaves alive and dead, coconuts; key: for its random numbers
Palm palmOf(int kind, vec3 h, float size) {
  Palm p; p.tall = kind == 24; p.size = size; p.key = int(h.x * 65521.0) + 7 * int(h.z * 8191.0); p.curve = h.z;
  if (p.tall) { p.H = size * (5.6 + 3.8 * h.x); p.lean = size * (0.3 + 2.9 * h.y * h.y); p.L = size * (3.4 + 0.6 * h.z); p.green = 19 + int(h.y * 5.0); p.dry = 1 + int(fract(h.x * 7.0) * 4.0); p.nuts = int(fract(h.z * 11.0) * 9.0); }
  else { p.H = size * (0.45 + 1.5 * h.x); p.lean = size * 0.35 * h.y; p.L = size * (2.3 + 0.7 * h.z); p.green = 12 + int(h.y * 4.0); p.dry = int(fract(h.x * 7.0) * 3.0); p.nuts = 0; }
  return p;
}
const int PALM_LEAVES = 28, PALM_NUTS = 8, LEAFLETS = 44;   // the most one palm has; leaflets to one side of a leaf
vec4 palmBox(int kind) { return kind == 24 ? vec4(0.0, 0.0, 12.5, 6.8) : vec4(0.0, 0.0, 4.2, 3.6); }   // like meshOf: height and radius that hold any palm of this kind

vec3 palmAxis(Palm p, float t) { return vec3(p.lean * mix(t * t * (1.6 - 0.6 * t), 2.0 * t - t * t, p.curve), p.H * t, p.size * 0.09 * t * sin(4.5 * t + 6.28 * p.curve)); }   // t: 0 the ground, 1 under the crown
float palmThick(Palm p, float t) { float s = max(p.H * t, 0.0) / p.size; return p.size * ((p.tall ? 0.105 : 0.085) + 0.045 * (1.0 - t) + (p.tall ? 0.13 : 0.07) * exp(-s / 0.34) + 0.035 * smoothstep(0.35, 0.02, p.H * (1.0 - t) / p.size)); }   // swollen at the foot, a little at the top where the leaves hold on

struct Leaf { vec3 at, f, s; float lift, droop, len, roll, bow, age; };   // where it starts, outwards, sideways; angle it starts at, how much it bends down, length; age: 0 the newest, 1 the oldest green one, over 1 dead
Leaf palmLeaf(Palm p, int i) {
  vec3 h = hash3(ivec2(i, p.key), 901), e = hash3(ivec2(i, p.key), 902); Leaf l; float az = float(i) * 2.39996 + (h.x - 0.5) * 0.6; l.f = vec3(cos(az), 0.0, sin(az)); l.s = vec3(-l.f.z, 0.0, l.f.x); l.age = (float(i) + 0.5) / float(p.green);
  l.lift = mix(1.42, p.tall ? -0.40 : 0.15, pow(min(l.age, 1.0), 0.9)) + (h.y - 0.5) * 0.24; l.droop = mix(0.35, 1.45, smoothstep(0.0, 0.55, l.age)) * (0.8 + 0.4 * h.z); l.len = p.L * mix(0.60, 1.0, smoothstep(0.0, 0.22, l.age)) * (0.88 + 0.20 * e.x); l.roll = (e.y - 0.5) * 1.1; l.bow = (e.z - 0.5) * 0.22;
  if (i >= p.green) { l.age = 1.2 + 0.8 * h.y; l.lift = (p.tall ? -1.15 : -0.55) - 0.25 * h.z; l.droop = 0.5; l.len *= 0.82; }   // dead: it hangs down along the trunk
  l.droop = clamp(l.droop, 0.25, l.lift + 1.65); l.droop = max(l.droop, 0.2); l.at = palmAxis(p, 1.0) + vec3(0.0, 0.05 * p.size * (1.0 - 2.0 * min(l.age, 1.2)), 0.0) + l.f * 0.07 * p.size; return l;
}
vec3 leafRib(Leaf l, float t, out vec3 dir, out vec3 nrm) {   // an arc of a circle: angle l.lift at the start, l.droop less at the tip
  float e = l.lift - l.droop * t; dir = l.f * cos(e) + vec3(0.0, sin(e), 0.0); nrm = -l.f * sin(e) + vec3(0.0, cos(e), 0.0);
  return l.at + l.len / l.droop * ((sin(l.lift) - sin(e)) * l.f + vec3(0.0, cos(e) - cos(l.lift), 0.0)) + l.s * (l.bow * l.len * t * t);
}
const float STALK = 0.15;              // the first part of a leaf is bare stalk
// a point on a leaflet. u: 0..1 along the leaf, sd: side -1 or 1, w: 0 at the rib, 1 at its tip. n: its upper side, wide: across it
vec3 leaflet(Leaf l, float u, float sd, float w, float loose, out vec3 n, out vec3 wide) {
  vec3 dir, nrm, b = leafRib(l, STALK + (1.0 - STALK) * u, dir, nrm); float r = l.roll * u, old = min(l.age, 1.0); vec3 s = l.s * cos(r) + nrm * sin(r); nrm = cross(s, dir);
  float ll = l.len * 0.255 * min(1.0, 0.45 + 4.5 * u) * (1.0 - 0.70 * u * u * u) * (1.0 + 0.25 * (loose - 0.5)), c = mix(0.28, 0.86, u), hang = mix(0.25, 0.85, old) * (0.7 + 0.6 * loose); if (l.age > 1.0) hang = 1.2;
  vec3 d = normalize(dir * c + s * (sd * sqrt(1.0 - c * c)) + nrm * mix(0.42, 0.0, old)), x = b + ll * (d * (w * (1.0 - 0.25 * hang * w)) - vec3(0.0, 0.50 * hang * w * w, 0.0)), dd = normalize(d * (1.0 - 0.5 * hang * w) - vec3(0.0, hang * w, 0.0));
  wide = normalize(dir - dd * dot(dir, dd)); n = cross(dd, wide) * sd; return x;
}
float leafletWide(float w) { return (0.55 + 0.45 * smoothstep(0.0, 0.18, w)) * pow(max(1.0 - w, 0.0), 0.55); }   // times half the widest, 2.3 cm
const float LEAFLET_HALF = 0.0235;

// how many corners: trunk, stalks, leaflets, nuts. d: 0 near, every leaflet is there; 1 and 2: each side of a leaf is a sheet, and the gaps are worked out per pixel
ivec2 trunkGrid(int d) { return d == 0 ? ivec2(30, 16) : d == 1 ? ivec2(12, 8) : ivec2(5, 4); }
ivec2 ribGrid(int d) { return d == 0 ? ivec2(10, 5) : d == 1 ? ivec2(6, 3) : ivec2(0); }
ivec2 sheetGrid(int d) { return d == 1 ? ivec2(7, 2) : ivec2(4, 1); }
ivec2 nutGrid(int d) { return d == 0 ? ivec2(7, 10) : d == 1 ? ivec2(4, 5) : ivec2(0); }
int corners(ivec2 g) { return g.x * g.y * 6; }
int leafletCorners(int d) { return d == 0 ? 2 * LEAFLETS * 12 : 2 * corners(sheetGrid(d)); }
int palmCorners(int d) { return corners(trunkGrid(d)) + PALM_LEAVES * (corners(ribGrid(d)) + leafletCorners(d)) + PALM_NUTS * corners(nutGrid(d)); }

// how much sunlight the palm's own crown lets through to x: the way through a flat ball of leaves
float palmSun(Palm p, vec3 x, vec3 S) {
  vec3 c = palmAxis(p, 1.0) - vec3(0.0, 0.10 * p.L, 0.0), r = vec3(0.80, 0.48, 0.80) * p.L, o = (x - c) / r, D = S / r; float a = dot(D, D), b = dot(o, D), q = b * b - a * (dot(o, o) - 1.0); if (q <= 0.0) return 1.0;
  q = sqrt(q); return exp(-1.25 * max(0.0, (q - b) / a - max(0.0, (-b - q) / a)) / p.L);
}
// the shadow on level ground. q: the place, from the foot, in the palm's frame; lean: how far the light moves sideways for every metre down
float segOff(vec2 p, vec2 a, vec2 b, out float k) { vec2 d = b - a; k = clamp(dot(p - a, d) / max(dot(d, d), 1e-5), 0.0, 1.0); return length(p - a - d * k); }
float palmShadow(Palm p, vec2 q, vec2 lean) {
  #define FLAT(x) ((x).xz - lean * (x).y)
  float v = 1.0, k; vec3 d, n, top = palmAxis(p, 1.0); if (distance(q, FLAT(top)) < p.L * (1.0 + length(lean)))
    for (int i = 0; i < p.green + p.dry; i++) {
      Leaf l = palmLeaf(p, i); vec2 a = FLAT(leafRib(l, 0.10, d, n)), b = FLAT(leafRib(l, 0.55, d, n)), c = FLAT(leafRib(l, 1.0, d, n)); float k2, o1 = segOff(q, a, b, k), o2 = segOff(q, b, c, k2), o = min(o1, o2), u = o1 < o2 ? 0.5 * k : 0.5 + 0.5 * k2, w = 0.20 * l.len * min(1.0, 0.35 + 4.0 * u) * (1.0 - 0.55 * u * u * u);
      v *= 1.0 - 0.50 * smoothstep(1.15 * w, 0.15 * w, o);
    }
  vec2 a = vec2(0.0); for (int i = 1; i <= 4; i++) { vec2 b = FLAT(palmAxis(p, float(i) / 4.0)); float o = segOff(q, a, b, k); v = min(v, 0.06 + 0.94 * smoothstep(0.08, 0.30, o / p.size)); a = b; }
  return v;
}
