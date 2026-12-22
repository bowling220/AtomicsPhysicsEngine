// Things people left on the planet: gates, lanterns, boats, wells, mills, old stones, ruins, snow houses, lighthouses. Each is
// one formula: how far the nearest of it is from a point, the way the dive describes matter (dive.frag). There is no mesh. The
// same formula draws it (prop.frag), throws its shadow (tree.comp), and stops you and everything that rolls or flies (body.comp).
// Metres, the foot at 0, the front towards x. Where they stand: Wood::sites in planet.h
const int TORII = 0, LANTERN = 1, BOAT = 2, WELL = 3, MILL = 4, DOLMEN = 5, RUIN = 6, IGLOO = 7, LIGHTHOUSE = 8;

// what a part is made of
const int GRANITE = 0, LACQUER = 1, PLANK = 2, THATCH = 3, PLASTER = 4, SNOWBLOCK = 5, TARRED = 6, MARBLE = 7, SAIL = 8,
          FLAME = 9, POOL = 10, BANDED = 11, GLASS = 12;

// half its width, its height, half its depth
vec3 propBox(int what) {
  const vec3 B[9] = vec3[](vec3(0.45, 4.85, 3.0), vec3(0.60, 2.0, 0.60), vec3(2.2, 1.15, 1.1), vec3(1.15, 2.75, 1.25),
                           vec3(5.3, 12.9, 5.3), vec3(1.9, 2.8, 2.0), vec3(4.2, 5.5, 3.2), vec3(3.4, 2.0, 1.95),
                           vec3(2.6, 16.2, 2.6));
  return B[what];
}

float boxTo(vec3 p, vec3 b, float round_) {
  vec3 d = abs(p) - b + round_;
  return length(max(d, 0.0)) + min(max(d.x, max(d.y, d.z)), 0.0) - round_;
}

// standing from y = a to y = b, its radius ra there and rb
float coneTo(vec3 p, float a, float b, float ra, float rb) {
  float u = clamp((p.y - a) / (b - a), 0.0, 1.0), slope = (ra - rb) / (b - a);
  vec2 d = vec2((length(p.xz) - mix(ra, rb, u)) / sqrt(1.0 + slope * slope), abs(p.y - 0.5 * (a + b)) - 0.5 * (b - a));
  return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float rodTo(vec3 p, vec3 a, vec3 b, float r) {
  vec3 d = b - a;
  return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0)) - r;
}

vec2 turned(vec2 p, float a) { return vec2(cos(a) * p.x + sin(a) * p.y, cos(a) * p.y - sin(a) * p.x); }

// a stone split from the rock: a block with corners broken off, worn round by the weather
float boulderTo(vec3 p, vec3 b, float seed) {
  float d = boxTo(p, b, 0.10);
  [[dont_unroll]] for (int i = 0; i < 9; i++) {
    vec3 n = normalize(hash3(ivec2(i, int(seed)), 975) - 0.5);
    float c = dot(p, n) - 0.74 * dot(abs(n), b), k = max(0.14 - abs(d - c), 0.0) / 0.14;
    d = max(d, c) + 0.035 * k * k;
  }
  vec3 w = p * 3.1 + seed;
  return 0.86 * (d + 0.022 * sin(w.x + 1.3 * w.y) * sin(1.7 * w.y + w.z) + 0.010 * sin(4.9 * w.z - 2.7 * w.x) * sin(5.7 * w.y));
}

int propPart;  // what the nearest part is made of
float propNear;

void part(float d, int is) {
  if (d < propNear) {
    propNear = d;
    propPart = is;
  }
}

float propTo(int what, vec3 p, float t) {
  propNear = 1e3;
  propPart = GRANITE;
  vec3 m = vec3(p.xy, abs(p.z));  // most are alike on both sides
  if (what == TORII) {
    float lift = 0.055 * m.z * m.z;
    part(coneTo(m - vec3(0.0, 0.0, 1.75 - 0.03 * p.y), -1.0, 4.20, 0.18, 0.155), LACQUER);
    part(boxTo(m - vec3(0.0, 3.35, 0.0), vec3(0.075, 0.13, 2.20), 0.01), LACQUER);
    part(boxTo(m - vec3(0.0, 4.26 + 0.7 * lift, 0.0), vec3(0.13, 0.11, 2.45), 0.01) * 0.9, LACQUER);
    part(boxTo(m - vec3(0.0, 4.44 + lift, 0.0), vec3(0.23, 0.075, 2.70), 0.02) * 0.9, TARRED);
    part(boxTo(m - vec3(0.0, 3.82, 0.0), vec3(0.055, 0.34, 0.20), 0.01), TARRED);
    part(coneTo(m - vec3(0.0, 0.0, 1.75), -1.0, 0.28, 0.33, 0.27), GRANITE);
  } else if (what == LANTERN) {
    part(coneTo(p, -0.6, 0.16, 0.42, 0.34), GRANITE);
    part(coneTo(p, 0.10, 0.96, 0.19, 0.145), GRANITE);
    part(coneTo(p, 0.92, 1.10, 0.20, 0.36), GRANITE);
    vec3 q = p - vec3(0.0, 1.29, 0.0), a = abs(q);
    float room = boxTo(q, vec3(0.215, 0.20, 0.215), 0.02);
    room = max(room, -boxTo(q, vec3(0.165, 0.17, 0.165), 0.0));
    room = max(room, -min(boxTo(a, vec3(0.4, 0.12, 0.105), 0.03), boxTo(a, vec3(0.105, 0.12, 0.4), 0.03)));
    part(room, GRANITE);
    part(length((q + vec3(0.0, 0.05, 0.0)) * vec3(1.0, 0.6, 1.0)) - 0.055, FLAME);
    float r = length(p.xz), hat = 1.48 + 0.42 * raised(max(1.0 - r / 0.56, 0.0), 1.5);
    part(max(max(p.y - hat, 1.44 - p.y + 0.10 * r * r), r - 0.54) * 0.65, GRANITE);
    part(length((p - vec3(0.0, 1.88, 0.0)) * vec3(1.0, 0.8, 1.0)) - 0.075, GRANITE);
  } else if (what == BOAT) {
    p.yz = turned(p.yz, 0.16);  // it leans on its side
    p.y += 0.05;
    m = vec3(p.xy, abs(p.z));
    vec3 r = vec3(2.02, 0.66, 0.78), q = p - vec3(0.0, 0.66, 0.0);
    float k = length(q / r), hull = k * (k - 1.0) / max(length(q / (r * r)), 1e-3), rim = p.y - 0.60 - 0.075 * p.x * p.x;
    // planks lie over each other like tiles
    float lap = 0.012 * fract(p.y * 7.5);
    part(max(abs(hull + 0.02 - lap) - 0.020, rim) * 0.8, PLANK);
    part(max(abs(hull + 0.02) - 0.040, abs(rim + 0.02) - 0.03) * 0.8, TARRED);
    part(max(boxTo(vec3(abs(abs(p.x) - 0.55) - 0.0, p.y - 0.44, p.z), vec3(0.12, 0.018, 0.9), 0.005), hull) * 0.9, PLANK);
    part(max(boxTo(vec3(p.x, p.y - 0.10, p.z), vec3(1.8, 0.05, 0.05), 0.01), hull) * 0.9, TARRED);
    for (int i = -1; i <= 1; i += 2) {
      vec3 a = vec3(-1.45, 0.60, 0.20 * float(i)), b = vec3(1.25, 0.53, 0.32 * float(i));
      part(rodTo(p, a, b, 0.022), PLANK);
      part(boxTo(p - b - vec3(0.22, 0.0, 0.03 * float(i)), vec3(0.26, 0.012, 0.075), 0.01), PLANK);
    }
  } else if (what == WELL) {
    float r = length(p.xz);
    part(max(max(abs(r - 0.78) - 0.15, p.y - 0.86), -p.y - 1.0), GRANITE);
    part(max(abs(r - 0.78) - 0.19, abs(p.y - 0.90) - 0.055), GRANITE);
    part(max(r - 0.68, abs(p.y - 0.30) - 0.02), POOL);
    part(boxTo(m - vec3(0.0, 1.45, 0.86), vec3(0.055, 0.75, 0.055), 0.01), PLANK);
    part(rodTo(p, vec3(0.0, 1.72, -1.0), vec3(0.0, 1.72, 1.0), 0.055), PLANK);
    part(rodTo(p, vec3(0.0, 1.72, 0.0), vec3(0.0, 1.32, 0.0), 0.012), TARRED);
    vec3 b = p - vec3(0.0, 1.18, 0.0);
    part(max(coneTo(b, -0.14, 0.14, 0.105, 0.14), -coneTo(b, -0.11, 0.2, 0.09, 0.13)), PLANK);
    vec2 g = vec2(abs(p.x), p.y - 2.52);
    float roof = dot(g, vec2(0.60, 0.80));
    part(max(max(abs(roof) - 0.05, abs(p.z) - 1.18), abs(p.x) - 0.92), THATCH);
  } else if (what == MILL) {
    float r = length(p.xz), a = bearing(p.z, p.x);
    part(coneTo(p, -1.0, 7.6, 2.25, 1.45), PLASTER);
    part(coneTo(p, -1.0, 0.55, 2.42, 2.30), GRANITE);
    part(coneTo(p, 7.55, 7.75, 1.62, 1.62), TARRED);
    part(coneTo(p, 7.7, 9.5, 1.55, 0.12), THATCH);
    vec3 door = p - vec3(-2.10, 1.0, 0.0);
    part(boxTo(door, vec3(0.16, 1.05, 0.52), 0.02), PLANK);
    part(boxTo(vec3(p.x - 1.80, p.y - 3.6, p.z), vec3(0.14, 0.42, 0.30), 0.01), TARRED);
    part(rodTo(p, vec3(0.0, 7.95, 0.0), vec3(2.45, 7.95, 0.0), 0.13), TARRED);
    vec3 s = p - vec3(2.35, 7.95, 0.0);
    s.zy = turned(s.zy, t);
    // four sails in one: the nearest quarter
    if (abs(s.z) > abs(s.y)) s = vec3(s.x, s.z, -s.y);
    if (s.y < 0.0) s.yz = -s.yz;
    part(boxTo(s - vec3(0.0, 2.3, 0.0), vec3(0.055, 2.32, 0.065), 0.01), PLANK);
    vec3 w = s - vec3(0.02 + 0.10 * (s.z - 0.1), 2.85, 0.48);
    vec2 lat = abs(fract(w.yz * vec2(2.6, 2.6)) - 0.5) / 2.6;
    part(max(boxTo(w, vec3(0.022, 1.72, 0.42), 0.0), min(lat.x, lat.y) - 0.022) * 0.85, PLANK);
    part(boxTo(w + vec3(0.03, 0.0, 0.0), vec3(0.006, 1.70, 0.40), 0.0) * 0.85, SAIL);
  } else if (what == DOLMEN) {
    part(boulderTo(p - vec3(0.10, 0.75, 1.05), vec3(0.75, 1.25, 0.26), 1.0), GRANITE);
    part(boulderTo(p - vec3(-0.05, 0.70, -1.05), vec3(0.85, 1.22, 0.30), 4.0), GRANITE);
    part(boulderTo(p - vec3(-0.95, 0.65, 0.05), vec3(0.24, 1.10, 0.72), 7.0), GRANITE);
    vec3 q = p - vec3(0.05, 2.20, 0.0);
    q.xy = turned(q.xy, 0.07);
    part(boulderTo(q, vec3(1.45, 0.30, 1.65), 2.5), GRANITE);
  } else if (what == RUIN) {
    part(boxTo(p - vec3(0.0, -0.30, 0.0), vec3(4.0, 0.52, 3.0), 0.03), MARBLE);
    part(boxTo(p - vec3(0.0, -0.45, 0.0), vec3(4.2, 0.50, 3.2), 0.03), MARBLE);
    // the nearest of eight columns, each broken at its own height
    vec2 c = vec2(clamp(floor(p.x / 2.2 + 2.0), 0.0, 3.0), step(0.0, p.z));
    const float HIGH[8] = float[](4.4, 1.3, 2.7, 0.7, 4.4, 4.4, 4.4, 2.0);
    float h = HIGH[int(c.x) + 4 * int(c.y)];
    vec3 q = p - vec3(2.2 * (c.x - 1.5), 0.2, 4.2 * (c.y - 0.5));
    float a = bearing(q.z, q.x), flute = 0.018 * abs(sin(a * 8.0));
    float shaft = coneTo(q, 0.0, h, 0.36, 0.30) + flute;
    if (h < 4.0) shaft = max(shaft, q.y - h + 0.22 + 0.25 * q.x - 0.16 * q.z + 0.04 * sin(q.x * 9.0) * sin(q.z * 11.0));
    else part(boxTo(q - vec3(0.0, 4.47, 0.0), vec3(0.44, 0.10, 0.44), 0.02), MARBLE);
    part(shaft * 0.85, MARBLE);
    part(coneTo(q, -0.05, 0.14, 0.47, 0.42), MARBLE);
    propNear = min(propNear, 1.70 - abs(q.x));  // the next column may be nearer than this one says
    part(boxTo(p - vec3(0.0, 4.98, 2.1), vec3(2.6, 0.24, 0.40), 0.02) + 0.05 * step(2.2, abs(p.x)) * sin(p.y * 17.0), MARBLE);
    vec3 f = p - vec3(1.0, 0.52, -0.3);  // a drum that rolled away
    f.xz = turned(f.xz, 0.6);
    part(coneTo(f.xzy, -0.55, 0.55, 0.33, 0.32) + 0.018 * abs(sin(bearing(f.y, f.x) * 8.0)), MARBLE);
  } else if (what == IGLOO) {
    float r = length(p), dome = abs(r - 1.70) - 0.14;
    vec3 q = p - vec3(2.1, 0.0, 0.0);
    float way = length(q.yz), hall = max(abs(way - 0.80) - 0.13, abs(q.x) - 0.95);
    dome = max(dome, -max(way - 0.67, abs(q.x) - 1.3));
    hall = max(hall, 1.60 - r);
    part(dome, SNOWBLOCK);
    part(hall, SNOWBLOCK);
  } else {
    float r = length(p.xz);
    part(coneTo(p, -1.5, 12.0, 2.15, 1.25), BANDED);
    part(coneTo(p, -1.5, 0.45, 2.45, 2.35), GRANITE);
    part(coneTo(p, 11.95, 12.20, 1.55, 1.85), TARRED);
    float rail = max(abs(r - 1.76) - 0.022, abs(p.y - 13.02) - 0.022);
    float a = bearing(p.z, p.x) * 16.0 / 6.2831853;
    part(min(rail, max(length(vec2(r - 1.76, (fract(a) - 0.5) * 0.69)) - 0.018, abs(p.y - 12.6) - 0.45)) * 0.9, TARRED);
    part(coneTo(p, 12.2, 12.75, 1.05, 1.05), PLASTER);
    part(coneTo(p, 12.75, 14.20, 0.98, 0.98), GLASS);
    float bar = abs(fract(a * 0.5) - 0.5) * 0.77;
    part(max(bar - 0.025, max(abs(r - 0.99) - 0.025, abs(p.y - 13.48) - 0.74)) * 0.9, TARRED);
    part(coneTo(p, 14.20, 15.25, 1.22, 0.10), LACQUER);
    part(rodTo(p, vec3(0.0, 15.2, 0.0), vec3(0.0, 15.95, 0.0), 0.03), TARRED);
    part(boxTo(p - vec3(2.08, 1.35, 0.0), vec3(0.16, 1.0, 0.48), 0.02), PLANK);
    part(boxTo(vec3(p.x - 1.62, p.y - 6.4, p.z), vec3(0.18, 0.42, 0.24), 0.01), TARRED);
  }
  return propNear;
}

// prop i near you, and a place or a way in its own frame. t: how far a mill's sails have turned
struct Prop {
  vec3 at;
  float yaw, t;
  int what;
};

Prop propOf(int i) {
  vec4 v = PL.props[i];
  Prop o;
  o.what = int(v.w);
  o.yaw = fract(v.w) * 6.2831853;
  o.at = vec3(v.x, v.y + PL.sea, v.z);
  o.t = o.what == MILL ? mod(pc.g.wind.w * 0.09 + v.x, 6.2831853) : 0.0;
  return o;
}

vec3 propIn(Prop o, vec3 d) { return vec3(turned(d.xz, o.yaw), d.y).xzy; }

vec3 propOut(Prop o, vec3 d) { return vec3(turned(d.xz, -o.yaw), d.y).xzy; }

// how far a ray from o along d goes before it meets the prop; `most` when it does not
float propHit(Prop p, vec3 o, vec3 d, float most) {
  vec3 b = propBox(p.what), O = propIn(p, o - p.at) - vec3(0.0, 0.5 * b.y, 0.0), D = propIn(p, d),
       h = b * vec3(1.0, 0.5, 1.0) + 0.1;
  D = mix(D, vec3(1e-6), lessThan(abs(D), vec3(1e-6)));
  vec3 a = (-h - O) / D, e = (h - O) / D, lo = min(a, e), hi = max(a, e);
  float s = max(max(lo.x, max(lo.y, lo.z)), 0.0), end = min(min(hi.x, min(hi.y, hi.z)), most);
  O.y += 0.5 * b.y;
  for (int k = 0; k < 90 && s < end; k++) {
    float f = propTo(p.what, O + D * s, p.t);
    if (f < 0.004) return s;
    s += max(0.9 * f, 0.004);
  }
  return most;
}

// how far the nearest prop is from p, and which way leads out of it. What is far from all of them asks nothing
float propsTo(vec3 p, float want, out vec3 away) {
  float best = want;
  away = vec3(0.0, 1.0, 0.0);
  for (int i = 0; i < PL.propN.x; i++) {
    Prop o = propOf(i);
    vec3 b = propBox(o.what), q = p - o.at;
    if (dot(q.xz, q.xz) > (length(b.xz) + want) * (length(b.xz) + want) || q.y > b.y + want || q.y < -2.0) continue;
    q = propIn(o, q);
    float d = 0.0;
    vec3 g = vec3(0.0);
    for (int k = 0; k < 4; k++) {  // the slope from four corners, their mean is the distance
      vec3 e = vec3(k == 0 || k == 3 ? 1.0 : -1.0, k == 1 || k == 3 ? 1.0 : -1.0, k == 2 || k == 3 ? 1.0 : -1.0);
      float f = propTo(o.what, q + 0.012 * e, o.t);
      g += e * f;
      d += 0.25 * f;
    }
    if (d < best) {
      best = d;
      away = propOut(o, normalize(g + 1e-6));
    }
  }
  return best;
}
