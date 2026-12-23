#ifndef VOXLAND_GLSL
#define VOXLAND_GLSL
// The land of the two voxel worlds, Rime (body 2, ice and snow) and Ember (body 3, basalt and lava): what stands in one column
// of cubes. This file is both GLSL and C++ (planet.h includes it), so what you see and what you stand on come from the same
// lines. Only what both languages know may be used here.
//
// The cubes lie on the faces of a cube round the world, 2^16 to a face side at equal angles: about 48 cm wide, always half a
// metre high. A column of level k stands for 2^k x 2^k of them and is looked up at its middle.
const int VOXN = 65536;
const float VOXR = 20000.0, VOXH = 0.5;
// nothing on either world stands higher than this (m over the zero)
const float VOXTOP = 900.0;

const int M_SNOW = 0, M_ICEBLUE = 1, M_GREYROCK = 2, M_LAKE = 3, M_PINE = 4, M_PINEWOOD = 5, M_BASALT = 6, M_ASH = 7, M_LAVA = 8, M_OBSIDIAN = 9,
          M_CHARRED = 10, M_CRYSTAL = 11;

// ground up to h; over it, from lo to hi, something that hangs in the air: branches, a piece of floating land. hi 0: nothing
struct VoxCol {
  float h, lo, hi;
  int mat, over;
};

VOXFN uint voxHash(uint v) {
  v ^= v >> 16;
  v *= 0x7feb352du;
  v ^= v >> 15;
  v *= 0x846ca68bu;
  return v ^ (v >> 16);
}

// a number from 0 to 1 for a square of the lattice
VOXFN float voxRnd(int x, int y, int s) {
  return float(voxHash(uint(x) * 0x9e3779b9u ^ voxHash(uint(y) * 0x85ebca6bu ^ uint(s) * 0xc2b2ae35u)) >> 8) / 16777216.0;
}

VOXFN float voxEase(float t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }

// smooth noise in space, -1 to 1
VOXFN float voxNoise(float x, float y, float z, float size, int s) {
  x = x / size + 0.37 * float(s);
  y = y / size + 1.71 * float(s);
  z = z / size + 5.13 * float(s);
  float fx = floor(x), fy = floor(y), fz = floor(z), r = 0.0;
  int ix = int(fx), iy = int(fy), iz = int(fz);
  float u = voxEase(x - fx), v = voxEase(y - fy), w = voxEase(z - fz);
  for (int c = 0; c < 2; c++) {
    uint hz = voxHash(uint(iz + c) + uint(s) * 0x9e3779b9u);
    for (int b = 0; b < 2; b++) {
      uint hy = voxHash(uint(iy + b) * 0x85ebca6bu ^ hz);
      float m0 = float(voxHash(uint(ix) * 0xc2b2ae35u ^ hy) >> 8), m1 = float(voxHash(uint(ix + 1) * 0xc2b2ae35u ^ hy) >> 8);
      r += (c == 1 ? w : 1.0 - w) * (b == 1 ? v : 1.0 - v) * (m0 + (m1 - m0) * u);
    }
  }
  return r / 8388608.0 - 1.0;
}

VOXFN float voxPart(float x) { return x - floor(x); }

VOXFN int voxDiv(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

// a tower that narrows upwards on a lattice of n x n columns: how high it stands over this one (m), 0 beside it
VOXFN float voxSpire(int ci, int cj, int n, int s, float share, float r0, float r1, float h0, float h1, float shape) {
  int a = voxDiv(ci, n), b = voxDiv(cj, n);
  if (voxRnd(a, b, s) > share) return 0.0;
  float q = voxRnd(a, b, s + 1), r = r0 + (r1 - r0) * q, room = float(n) - 2.0 * r;
  float x = float(ci - a * n) + 0.5 - r - room * voxRnd(a, b, s + 2), y = float(cj - b * n) + 0.5 - r - room * voxRnd(a, b, s + 3);
  float d = sqrt(x * x + y * y) / r;
  if (d >= 1.0) return 0.0;
  float big = voxRnd(a, b, s + 4);
  return (h0 + (h1 - h0) * big * big) * (0.4 + 0.6 * q) * pow(1.0 - d, shape);
}

VOXFN VoxCol voxRime(float x, float y, float z, int ci, int cj, int k) {
  VoxCol o;
  o.lo = o.hi = 0.0;
  o.mat = M_SNOW;
  o.over = M_SNOW;
  float wide = voxNoise(x, y, z, 5200.0, 1) + 0.5 * voxNoise(x, y, z, 2300.0, 2) + 0.22 * voxNoise(x, y, z, 900.0, 3);
  float mtn = smoothstep(0.05, 0.62, wide);
  float h = 57.0 + 15.0 * voxNoise(x, y, z, 1400.0, 4) + 7.0 * voxNoise(x, y, z, 330.0, 5) + 2.0 * voxNoise(x, y, z, 70.0, 6);
  if (k < 4) h += 0.7 * voxNoise(x, y, z, 17.0, 7);
  bool lake = h < 49.0 && mtn < 0.05;
  if (lake) {
    h = 48.5;
    o.mat = M_LAKE;
  }
  if (mtn > 0.0) {
    float r1 = 1.0 - abs(voxNoise(x, y, z, 2600.0, 8)), r2 = 1.0 - abs(voxNoise(x, y, z, 1100.0, 9)),
          r3 = 1.0 - abs(voxNoise(x, y, z, 420.0, 10));
    r1 *= r1;
    r2 *= r2;
    r3 *= r3;
    float up = mtn * (r1 * 250.0 + r1 * r2 * 260.0 + r2 * r3 * 120.0 + 16.0 * voxNoise(x, y, z, 90.0, 11) +
                      4.0 * voxNoise(x, y, z, 26.0, 12));
    // shelves of ice and rock with walls between them
    float step_ = 17.0, t = (h + up) / step_, f = voxPart(t), wall = smoothstep(0.62, 0.90, f);
    h = mix(h + up, (floor(t) + wall) * step_, 0.75 * mtn);
    if (mtn > 0.3 && wall > 0.02 && wall < 0.98) o.mat = voxNoise(x, y, z, 210.0, 13) > -0.1 ? M_GREYROCK : M_ICEBLUE;
  }
  // crevasses in the glaciers at the foot of the mountains
  if (k < 6 && mtn > 0.02 && mtn < 0.75) {
    float g = abs(voxNoise(x, y, z, 210.0, 14)), zone = smoothstep(0.0, 0.25, voxNoise(x, y, z, 1700.0, 15));
    if (zone > 0.2 && g < 0.022) {
      h -= zone * (10.0 + 16.0 * voxRnd(voxDiv(ci, 64), voxDiv(cj, 64), 7)) * smoothstep(0.022, 0.012, g);
      o.mat = M_ICEBLUE;
    }
  }
  // towers of ice, from as high as you to forty metres
  float spikes = voxNoise(x, y, z, 1300.0, 16);
  if (k < 7 && spikes > 0.16) {
    float s = max(voxSpire(ci, cj, 44, 20, 0.45 * smoothstep(0.16, 0.4, spikes), 5.0, 12.0, 8.0, 46.0, 1.25),
                  k < 4 ? voxSpire(ci, cj, 15, 30, 0.40, 1.6, 3.6, 1.0, 7.0, 1.1) : 0.0);
    if (s > 0.3) {
      h += s;
      o.mat = M_ICEBLUE;
    }
  } else if (k < 5 && !lake && mtn < 0.55) {
    // pines
    float wood = voxNoise(x, y, z, 700.0, 17) + 0.45 * voxNoise(x, y, z, 140.0, 18);
    int a = voxDiv(ci, 10), b = voxDiv(cj, 10);
    if (wood > 0.0 && voxRnd(a, b, 40) < 0.75 * smoothstep(0.0, 0.30, wood)) {
      float q = voxRnd(a, b, 41), r = 2.4 + 1.9 * q, high = 5.0 + 9.0 * q * (0.6 + 0.4 * voxRnd(a, b, 42));
      int mi = 4 + int(2.0 * voxRnd(a, b, 43)), mj = 4 + int(2.0 * voxRnd(a, b, 44));
      float dx = float(ci - a * 10 - mi), dy = float(cj - b * 10 - mj), d = sqrt(dx * dx + dy * dy);
      if (d < 0.5) {
        o.lo = h;
        o.hi = h + high;
        o.over = M_PINE;
      } else if (d < r) {
        o.hi = h + high * (1.0 - d / (r + 0.4)) + 0.5 * voxRnd(ci, cj, 45);
        o.lo = h + 1.0 + 0.28 * d + 0.7 * voxRnd(ci, cj, 46);
        o.over = M_PINE;
        if (o.hi < o.lo + 0.5) o.hi = o.lo + 0.5;
      }
    }
  }
  // land that floats
  if (o.hi == 0.0) {
    float n = voxNoise(x, y, z, 620.0, 19) + 0.30 * voxNoise(x, y, z, 130.0, 20) + 0.08 * voxNoise(x, y, z, 30.0, 21);
    if (n > 0.62) {
      float thick = (n - 0.62) * 130.0, mid = 165.0 + 70.0 * voxNoise(x, y, z, 2100.0, 22);
      o.lo = mid - thick * (1.0 + 0.6 * voxNoise(x, y, z, 24.0, 23));
      o.hi = mid + min(thick, 5.0) + 3.0 * voxNoise(x, y, z, 90.0, 24);
      if (o.lo < h + 6.0 || o.hi < o.lo + 0.5) o.lo = o.hi = 0.0;
    }
  }
  o.h = h;
  return o;
}

VOXFN VoxCol voxEmber(float x, float y, float z, int ci, int cj, int k) {
  VoxCol o;
  o.lo = o.hi = 0.0;
  o.mat = M_ASH;
  o.over = M_BASALT;
  float wide = voxNoise(x, y, z, 4800.0, 51) + 0.5 * voxNoise(x, y, z, 1900.0, 52);
  float h = 60.0 + 20.0 * voxNoise(x, y, z, 1400.0, 54) + 10.0 * voxNoise(x, y, z, 300.0, 55) + 2.5 * voxNoise(x, y, z, 60.0, 56);
  float up = smoothstep(0.10, 0.70, wide);
  if (up > 0.0) {
    float r1 = 1.0 - abs(voxNoise(x, y, z, 1700.0, 58)), r2 = 1.0 - abs(voxNoise(x, y, z, 520.0, 59));
    h += up * (r1 * r1 * r1 * 260.0 + r1 * r2 * r2 * 110.0 + 9.0 * voxNoise(x, y, z, 60.0, 60));
    if (up > 0.25) o.mat = M_BASALT;
  }
  // volcanoes: one in some squares of 2.7 km
  bool hot = false;
  {
    int n = 5632, a = voxDiv(ci, n), b = voxDiv(cj, n);
    if (voxRnd(a, b, 70) < 0.55) {
      float r = 1500.0 + 1000.0 * voxRnd(a, b, 71), dx = float(ci - a * n) - 2816.0 + 250.0 * (voxRnd(a, b, 72) - 0.5),
            dy = float(cj - b * n) - 2816.0 + 250.0 * (voxRnd(a, b, 73) - 0.5), d = sqrt(dx * dx + dy * dy) / r;
      if (d < 1.0) {
        float top = 300.0 + 220.0 * voxRnd(a, b, 74), c = 0.13, e = max(d, c), cone = pow(1.0 - e, 1.9);
        // gullies down its sides, some of them full of lava
        float g = voxNoise(x, y, z, 340.0, 75) + 0.4 * voxNoise(x, y, z, 95.0, 76);
        h += top * cone * (1.0 + 0.10 * g * smoothstep(c, 0.3, d));
        o.mat = d > 0.55 && up < 0.25 ? M_ASH : M_BASALT;
        if (d < c) {
          h -= top * 0.16 * smoothstep(c, 0.6 * c, d);
          if (d < 0.8 * c) {
            h = floor(60.0 + top * cone * 0.86);
            hot = true;
          }
        } else if (abs(g) < 0.045 * (1.0 - d) + 0.012 && d < 0.85) {
          h -= 2.0;
          hot = true;
        }
      }
    }
  }
  // rivers and lakes of lava
  if (!hot && up < 0.5) {
    float g = abs(voxNoise(x, y, z, 1000.0, 61) + 0.12 * voxNoise(x, y, z, 160.0, 62));
    if (h < 53.0) {
      h = 52.0;
      hot = true;
    } else if (g < 0.040) {
      h -= 7.0 * smoothstep(0.040, 0.016, g);
      o.mat = M_BASALT;
      if (g < 0.018) hot = true;
    }
  }
  if (!hot && k < 5) {
    // basalt columns of 1.4 m, broken off at every height
    float col = voxNoise(x, y, z, 640.0, 63);
    if (col > 0.12) {
      int a = voxDiv(ci + (voxDiv(cj, 3) % 2), 3), b = voxDiv(cj, 3);
      float r = voxRnd(a, b, 64), q = voxNoise(x, y, z, 22.0, 65);
      h += smoothstep(0.12, 0.30, col) * (floor(5.0 * r) * 0.5 + 5.0 * max(q, 0.0));
      o.mat = M_BASALT;
    } else if (col < -0.28) {
      float s = max(voxSpire(ci, cj, 34, 80, 0.4, 2.5, 7.0, 4.0, 26.0, 1.0), voxSpire(ci, cj, 12, 86, 0.3, 1.0, 2.6, 0.8, 4.0, 1.0));
      if (s > 0.3) {
        h += s;
        o.mat = M_OBSIDIAN;
      }
    } else if (up < 0.4) {
      // dead trees
      int a = voxDiv(ci, 12), b = voxDiv(cj, 12);
      if (voxRnd(a, b, 90) < 0.30 * smoothstep(-0.1, 0.2, voxNoise(x, y, z, 420.0, 91))) {
        int dx = ci - a * 12 - 6, dy = cj - b * 12 - 6;
        float high = 3.0 + 5.0 * voxRnd(a, b, 92);
        if (dx == 0 && dy == 0) {
          o.lo = h;
          o.hi = h + high;
          o.over = M_CHARRED;
        } else if ((dx == 0 || dy == 0) && abs(float(dx + dy)) < 3.5) {
          float r = voxRnd(a * 4 + (dx > 0 ? 1 : dx < 0 ? 2 : dy > 0 ? 3 : 0), b, 93);
          if (r > 0.35) {
            o.lo = h + high * (0.35 + 0.5 * r) + 0.5 * floor(abs(float(dx + dy)) * 0.7);
            o.hi = o.lo + 0.5;
            o.over = M_CHARRED;
          }
        }
      }
    }
    // crystals that glow
    if (o.hi == 0.0) {
      float s = voxSpire(ci, cj, 38, 95, 0.10, 1.2, 2.4, 1.0, 5.0, 0.8);
      if (s > 0.3) {
        h += s;
        o.mat = M_CRYSTAL;
      }
    }
  }
  if (hot) o.mat = M_LAVA;
  // rock that floats
  if (o.hi == 0.0) {
    float n = voxNoise(x, y, z, 540.0, 66) + 0.30 * voxNoise(x, y, z, 120.0, 67) + 0.10 * voxNoise(x, y, z, 26.0, 68);
    if (n > 0.70) {
      float thick = (n - 0.70) * 190.0, mid = 190.0 + 80.0 * voxNoise(x, y, z, 1900.0, 69);
      o.lo = mid - thick * (1.1 + 0.7 * voxNoise(x, y, z, 20.0, 70));
      o.hi = mid + min(thick, 4.0) + 4.0 * voxNoise(x, y, z, 80.0, 71);
      if (o.lo < h + 6.0 || o.hi < o.lo + 0.5) o.lo = o.hi = 0.0;
    }
  }
  o.h = h;
  return o;
}

// The column that holds the smallest column (ci, cj) of a face. face: twice the axis, one more on its negative side
VOXFN VoxCol voxColumn(int world, int face, int ci, int cj, int k) {
  float a = tan(((float(ci) + 0.5) / 32768.0 - 1.0) * 0.785398163), b = tan(((float(cj) + 0.5) / 32768.0 - 1.0) * 0.785398163),
        q = VOXR / sqrt(1.0 + a * a + b * b), w = (face & 1) == 1 ? -q : q;
  a *= q;
  b *= q;
  int ax = face >> 1;
  float x = ax == 0 ? w : ax == 1 ? b : a, y = ax == 1 ? w : ax == 2 ? b : a, z = ax == 2 ? w : ax == 0 ? b : a;
  VoxCol o = world == 2 ? voxRime(x, y, z, ci, cj, k) : voxEmber(x, y, z, ci, cj, k);
  o.h = clamp(floor(o.h / VOXH + 0.5) * VOXH, 8.0, VOXTOP - 20.0);
  if (o.hi > 0.0) {
    o.lo = max(floor(o.lo / VOXH + 0.5) * VOXH, o.h);
    o.hi = clamp(floor(o.hi / VOXH + 0.5) * VOXH, o.lo + VOXH, VOXTOP);
  }
  return o;
}

// ground that a spade does not loosen by itself and that does not flow
VOXFN bool voxHard(int m) { return m != M_SNOW && m != M_ASH; }
#endif
