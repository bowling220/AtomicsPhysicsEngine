// Looking at a voxel world: columns kept on the card, and a ray that steps through them.
//
// Every wall between columns lies in a plane through the middle of the world, so where a ray meets the wall j is one division:
// the program hands over one wall near the camera (PL.voxN, PL.voxT) and every other is that one turned by j steps. All of it is
// relative to the camera, so it is exact beside you and off by less than a pixel far away.
//
// Kept (vox.comp) in the memory of the trees, which stand on the other planet: for 3 faces and 8 levels 512 x 512 columns, then for
// each 8 x 8 of them the highest, the highest ground and the lowest thing that hangs over it. A column is two numbers: height in steps of 1/8 m and what it is, then from where to where
// something hangs over it, in steps of 1/4 m.
Pairs voxStore() { return Pairs(pc.g.INST); }

const int VOXS = 512, VOXCOARSE = 24 * VOXS * VOXS;
const float VOXA = 2.39684498e-5;  // the angle of one column

int voxAt(int s, int k, ivec2 c) { return (s * 8 + k) * VOXS * VOXS + (c.x & 511) + VOXS * (c.y & 511); }

int voxTopAt(int s, int k, ivec2 b) { return VOXCOARSE + (s * 8 + k) * 4096 + (b.x & 63) + 64 * (b.y & 63); }

uvec2 voxPack(VoxCol o) {
  return uvec2(uint(o.h * 8.0 + 0.5) | uint(o.mat) << 16 | uint(o.over) << 20, uint(o.lo * 4.0 + 0.5) | uint(o.hi * 4.0 + 0.5) << 16);
}

VoxCol voxOpen(uvec2 e) {
  return VoxCol(float(e.x & 65535u) / 8.0, float(e.y & 65535u) / 4.0, float(e.y >> 16) / 4.0, int(e.x >> 16 & 15u), int(e.x >> 20 & 15u));
}

// is the block b (8 x 8 columns) of this level kept, with a column to spare all round?
bool voxHas(int s, int k, ivec2 b) {
  ivec4 n = PL.voxNow[s * 8 + k];
  ivec2 a = b * 8 - n.xy;
  return n.x >= 0 && all(greaterThanEqual(a, ivec2(0))) && all(lessThan(a, ivec2(VOXS)));
}

const int V_TOP = 1, V_U = 2, V_V = 3, V_UNDER = 4, V_FINE = 5;

struct VoxHit {
  float t;  // metres along the ray, less than 0: nothing
  int face, k, side;  // side: which way what was hit faces. V_FINE: ground somebody has worked, in cells of 5 cm
  ivec2 c;
  VoxCol col;
  vec3 N;
  bool over;  // what hangs over the column
  float beside;  // of a wall: how high the ground before it is
  int besideMat;
  ivec2 cell;  // of worked ground
};

// ---- one family of walls for one ray: x = a + p t metres in front of the wall j = 0, w = b + q t from the middle of the world
struct VoxWalls {
  float a, b, p, q;
  int i0;
  bool up;  // the ray goes towards higher columns
};

VoxWalls voxWalls(int n, vec3 from, vec3 d) {
  vec4 N = PL.voxN[n], T = PL.voxT[n];
  VoxWalls w;
  w.a = N.w + dot(N.xyz, from);
  w.b = T.w + dot(T.xyz, from);
  w.p = dot(N.xyz, d);
  w.q = dot(T.xyz, d);
  w.i0 = PL.voxI[n >> 1][n & 1];
  w.up = w.p * w.b - w.a * w.q > 0.0;
  return w;
}

// the turn for j columns: sine and cosine, exact for the small ones
vec2 voxTurn(int j) {
  float x = float(j) * VOXA, y = x * x;
  return abs(x) < 0.15 ? vec2(x * (1.0 - y / 6.0 * (1.0 - y / 20.0)), 1.0 - 0.5 * y * (1.0 - y / 12.0)) : vec2(sin(x), cos(x));
}

float voxCross(VoxWalls w, int i) {
  vec2 r = voxTurn(i - w.i0);
  float d = w.p * r.y - w.q * r.x;
  float t = abs(d) < 1e-9 ? 1e9 : -(w.a * r.y - w.b * r.x) / d;
  return t;
}

// which column, with its fraction, less i0
float voxIndex(VoxWalls w, float t) {
  float x = (w.a + w.p * t) / max(w.b + w.q * t, 1.0), y = x * x;
  return (abs(x) < 0.02 ? x * (1.0 - y * (1.0 / 3.0 - y * 0.2)) : atan(x)) / VOXA;
}

vec3 voxNormal(int n, int i) {
  vec2 r = voxTurn(i - PL.voxI[n >> 1][n & 1]);
  return PL.voxN[n].xyz * r.y - PL.voxT[n].xyz * r.x;
}

int voxFaceOf(vec3 world) {
  vec3 a = abs(world);
  int ax = a.x >= a.y && a.x >= a.z ? 0 : a.y >= a.z ? 1 : 2;
  return ax * 2 + (world[ax] < 0.0 ? 1 : 0);
}

vec3 voxWorld(vec3 v) { return PL.cx * v.x + PL.cn * v.y + PL.cz * v.z; }

// height over the zero along a ray from a place at height h0, whose middle distance is r0; m: how steeply it climbs
float voxHigh(float h0, float r0, float m, float t) {
  float x = 2.0 * r0 * m * t + t * t;
  return h0 + x / (sqrt(max(r0 * r0 + x, 0.0)) + r0);
}

// ground of the window that somebody has worked: column k = 0 (i, j) has been marked by derive.comp
uint voxMark(int face, ivec2 c) { return (uint(c.x) | uint(c.y) << 16) * 6u + uint(face) + 1u; }

int voxMarkAt(ivec2 c) { return (c.x & 255) + 256 * (c.y & 255); }

bool voxWorked(int face, ivec2 c) { return PL.win.z == 1 && pc.g.GRS.d[voxMarkAt(c)] == voxMark(face, c); }

// how far (m) a level is good enough: levelTo in planet.h
float voxReach(int k) { return 76.0 * exp2(float(k)); }

// from: where the ray begins, from the camera. away: how far from the camera that is. jit: 0 to 1, where between two levels to
// change over
VoxHit voxMarch(vec3 from, vec3 d, float away, float t, float most, int steps, float jit) {
  VoxHit H;
  H.t = -1.0;
  H.face = H.k = H.side = 0;
  H.c = ivec2(0);
  H.N = vec3(0.0, 1.0, 0.0);
  H.beside = -1e9;
  H.besideMat = 0;
  H.over = false;
  H.cell = ivec2(0);
  // where it begins
  float R0 = PL.R + PL.alt;
  vec3 O = vec3(from.x, R0 + from.y, from.z);
  float r0 = length(O), h0 = PL.alt + (2.0 * R0 * from.y + dot(from, from)) / (r0 + R0), m = dot(O, d) / r0;
  if (h0 > VOXTOP) {  // come down to where the land can begin
    float over_ = (h0 - VOXTOP) * (r0 + PL.R + VOXTOP), b = m * r0, q = b * b - over_;
    if (b >= 0.0 || q <= 0.0) return H;
    t = max(t, over_ / (-b + sqrt(q)));
  }
  float y0 = voxHigh(h0, r0, m, t);
  int face = voxFaceOf(voxWorld(O + d * t)), s = face >> 1, k = 0, side = V_TOP, turns = 0;
  if (PL.voxI[s].z != face) return H;
  VoxWalls U = voxWalls(face * 2, from, d), V = voxWalls(face * 2 + 1, from, d);
  float reach = 0.80 + 0.20 * jit;
  while (k < 7 && t + away > voxReach(k) * reach) k++;
  ivec2 i = clamp(ivec2(floor(vec2(voxIndex(U, t), voxIndex(V, t)))) + ivec2(U.i0, V.i0), ivec2(0), ivec2(VOXN - 1)), b = i >> (k + 3), c = i >> k;
  bool fine = false;
  for (int n = 0; n < steps; n++) {
    int z = fine ? k : k + 3;
    if (!fine) {
      while (k < 7 && (t + away > voxReach(k) * reach || !voxHas(s, k, b))) {
        k++;
        b >>= 1;
      }
      z = k + 3;
    }
    ivec2 at = fine ? c : b;
    float tu = voxCross(U, at.x + (U.up ? 1 : 0) << z), tv = voxCross(V, at.y + (V.up ? 1 : 0) << z);
    // a wall the ray never gets to comes out far behind; one just behind is rounding, on a ray nearly along it
    if (tu < -0.5) tu = 1e9;
    if (tv < -0.5) tv = 1e9;
    bool alongU = tu <= tv;
    float te = max(alongU ? tu : tv, t), y1 = voxHigh(h0, r0, m, te);
    if (!fine) {
      uvec2 e = voxStore().d[voxTopAt(s, k, b)];
      float low = min(y0, y1), slack = 0.01;
      if (low < float(e.y & 65535u) / 8.0 + slack || low < float(e.x) / 8.0 + slack && max(y0, y1) > float(e.y >> 16) / 8.0 - slack) {  // something here may be in the way: look at its columns
        fine = true;
        vec2 x = (vec2(voxIndex(U, t), voxIndex(V, t)) + vec2(U.i0, V.i0)) / float(1 << k);
        c = clamp(ivec2(floor(x)), b * 8, b * 8 + 7);
        // it has just come through a wall of this block: no rounding may put it behind the first column
        if (n > 0 && side == V_U) c.x = U.up ? b.x * 8 : b.x * 8 + 7;
        if (n > 0 && side == V_V) c.y = V.up ? b.y * 8 : b.y * 8 + 7;
        continue;
      }
    } else {
      uvec2 e = voxStore().d[voxAt(s, k, c)];
      VoxCol o = voxOpen(e);
      if (k == 0 && voxWorked(face, c)) {
        // cells of 5 cm
        vec2 q = pc.g.cam.xz + from.xz + d.xz * t, dq = d.xz;
        ivec2 a = ivec2(floor(q / DX)), up = ivec2(dq.x > 0.0 ? 1 : -1, dq.y > 0.0 ? 1 : -1);
        vec2 per = DX / max(abs(dq), vec2(1e-6)), nx = (vec2(a) + max(vec2(up), vec2(0.0)) - q / DX) * vec2(up) * per;
        float tt = t, ya = y0;
        int w = 0;
        for (int l = 0; l < 30 && tt < te; l++) {
          float tn = min(t + min(nx.x, nx.y), te), yb = voxHigh(h0, r0, m, tn), g = cellIn(a) ? pc.g.DS.d[idx(a)].x - PL.sea : o.h;
          if (ya < g && l > 0 || yb < g) {
            H.side = V_FINE;
            H.cell = a;
            H.face = face;
            H.k = 0;
            H.c = c;
            H.col = o;
            bool wall = ya < g;
            H.t = wall ? tt : tt + (tn - tt) * clamp((ya - g) / max(ya - yb, 1e-6), 0.0, 1.0);
            H.N = !wall ? vec3(0.0, 1.0, 0.0) : w == 1 ? vec3(-float(up.x), 0.0, 0.0) : vec3(0.0, 0.0, -float(up.y));
            return H;
          }
          tt = tn;
          ya = yb;
          if (nx.x < nx.y) {
            nx.x += per.x;
            a.x += up.x;
            w = 1;
          } else {
            nx.y += per.y;
            a.y += up.y;
            w = 2;
          }
        }
        ivec2 g0 = ivec2(floor((q + dq * 0.01) / DX));
        if (cellIn(g0) && pc.g.DS.d[idx(g0)].x - PL.sea > o.h + 3.0) o.hi = 0.0;
        else o.h = -1.0;
      }
      float low = min(y0, y1);
      bool g = low < o.h, over = o.hi > 0.0 && low < o.hi && max(y0, y1) > o.lo;
      if (g || over) {
        int what = 0;
        float at_ = t;
        if (over && y0 > o.lo && y0 < o.hi || y0 < o.h) {
          what = side == V_TOP ? V_TOP : side;
          H.over = y0 >= o.h;
        } else {
          float aim = over && y0 >= o.hi ? o.hi : over && y0 <= o.lo && y1 > o.lo ? o.lo : o.h;
          what = over && y0 <= o.lo && y1 > o.lo ? V_UNDER : V_TOP;
          H.over = aim != o.h || what == V_UNDER;
          at_ = mix(t, te, clamp((y0 - aim) / (y0 - y1 == 0.0 ? 1e-6 : y0 - y1), 0.0, 1.0));
          at_ += (aim - voxHigh(h0, r0, m, at_)) / (abs(m) < 0.02 ? (m < 0.0 ? -0.02 : 0.02) : m) * step(0.05, abs(m));
          at_ = clamp(at_, t, te);
        }
        H.t = at_;
        H.side = what;
        H.face = face;
        H.k = k;
        H.c = c;
        H.col = o;
        vec3 up = normalize(O + d * at_);
        if (what == V_U) H.N = voxNormal(face * 2, c.x + (U.up ? 0 : 1) << k) * (U.up ? -1.0 : 1.0);
        else if (what == V_V) H.N = voxNormal(face * 2 + 1, c.y + (V.up ? 0 : 1) << k) * (V.up ? -1.0 : 1.0);
        else H.N = what == V_UNDER ? -up : up;
        return H;
      }
      H.beside = o.h;
      H.besideMat = o.mat;
    }
    t = te;
    y0 = y1;
    if (t > most || y0 > VOXTOP && y1 >= y0 && m > 0.0) return H;
    side = alongU ? V_U : V_V;
    ivec2 by = alongU ? ivec2(U.up ? 1 : -1, 0) : ivec2(0, V.up ? 1 : -1);
    if (fine) {
      c += by;
      ivec2 nb = c >> 3;
      if (nb != b) {
        b = nb;
        fine = false;
      }
    } else b += by;
    int last = (VOXN >> (k + 3)) - 1;
    if (min(b.x, b.y) < 0 || max(b.x, b.y) > last) {  // over the edge onto the next face
      if (++turns > 3) return H;
      int f = voxFaceOf(voxWorld(O + d * (t + 0.02 + 1e-5 * t)));
      if (f == face) f = voxFaceOf(voxWorld(O + d * (t * 1.001 + 0.5)));
      if (f == face || PL.voxI[f >> 1].z != f) return H;
      face = f;
      s = f >> 1;
      U = voxWalls(face * 2, from, d);
      V = voxWalls(face * 2 + 1, from, d);
      i = clamp(ivec2(floor(vec2(voxIndex(U, t), voxIndex(V, t)))) + ivec2(U.i0, V.i0), ivec2(0), ivec2(VOXN - 1));
      b = i >> (k + 3);
      fine = false;
      ivec2 e = min(i, VOXN - 1 - i);
      side = e.x < e.y ? V_U : V_V;
    }
  }
  return H;
}
