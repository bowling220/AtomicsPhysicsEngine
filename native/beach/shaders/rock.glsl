// Bare rock on the planet: folded layers of different colours, blocks with dark cracks between them, and ledges where soil and
// grass hold on. The same from near and far, so a mountain keeps its look as you fly up to it. Included by shade.glsl.
#define OLDROCK ((int(pc.g.res2.z) & 512) != 0)  // the rock before this, to compare

// from the planet's axes to the camera's
vec3 toEye(vec3 w) { return vec3(dot(w, PL.cx), dot(w, PL.cn), dot(w, PL.cz)); }

// the sky is brighter round the sun than opposite it: what gives rock in the shade its shape. 1 on level ground
float skySide(vec3 N, vec3 S) { return max(0.35, 1.0 + 0.75 * dot(N.xz, S.xz) / max(length(S.xz), 0.2)); }

float bedHash(float i, uint s) { return float(phash(uint(int(i) + 100000) ^ phash(s)) >> 8) / 16777216.0; }

// a stack of layers, t counted in layers. x: what the layer at t is, 0..1; y: its slope; z: a second number for the colour. s: 0
// where the layers are finer than a pixel
vec3 beds(float t, uint seed, float s) {
  if (s <= 0.0) return vec3(0.5, 0.0, 0.5);
  float i = floor(t), f = clamp((t - i - 0.36) / 0.28, 0.0, 1.0), w = f * f * (3.0 - 2.0 * f), a = bedHash(i, seed),
        b = bedHash(i + 1.0, seed);
  return vec3(mix(0.5, mix(a, b, w), s), s * (b - a) * 6.0 * f * (1.0 - f) / 0.28,
              mix(0.5, mix(bedHash(i, seed + 7u), bedHash(i + 1.0, seed + 7u), w), s));
}

// rock breaks into blocks with straight edges: cells round points strewn over a lattice. q: the place in cells, x: how far from
// the edge between two blocks (cells), yzw: which way this block's face leans, rounded off at its edge. id: a number of its own,
// step_: how much further the block beside it sticks out, -1..1
vec4 blocks(ivec3 I, vec3 q, uint seed, out float id, out float step_) {
  vec3 b = floor(q - 0.5), u = q - b;
  ivec3 i = I + ivec3(b);
  float d1 = 9.0, d2 = 9.0;
  vec3 r1 = vec3(0.0), r2 = vec3(0.0);
  uint h1 = 0u, h2 = 0u;
  uint hx[2] = uint[](phash(uint(i.x) + 0x9e3779b9u), phash(uint(i.x + 1) + 0x9e3779b9u)),
       hy[2] = uint[](phash(uint(i.y) + 0x85ebca6bu), phash(uint(i.y + 1) + 0x85ebca6bu)),
       hz[2] = uint[](phash(uint(i.z) + 0xc2b2ae35u), phash(uint(i.z + 1) + 0xc2b2ae35u));
  for (int c = 0; c < 8; c++) {
    int x = c & 1, y = (c >> 1) & 1, z = c >> 2;
    uint h = phash(seed ^ hx[x] ^ hy[y] ^ hz[z]);
    vec3 r = vec3(x, y, z) + 0.08 + 0.84 * vec3(float(h & 1023u), float((h >> 10) & 1023u), float((h >> 20) & 1023u)) / 1023.0 -
             u;
    float d = dot(r, r);
    if (d < d1) {
      d2 = d1;
      r2 = r1;
      d1 = d;
      r1 = r;
      h2 = h1;
      h1 = h;
    } else if (d < d2) {
      d2 = d;
      r2 = r;
      h2 = h;
    }
  }
  uint g = phash(h1 + 0x9e3779b9u);
  id = float(g >> 22) / 1023.0;
  step_ = float(phash(h2 + 0x9e3779b9u) >> 22) / 1023.0 - id;
  vec3 w = r2 - r1;
  w /= max(length(w), 1e-3);
  float e = dot(0.5 * (r1 + r2), w);
  return vec4(e, vec3(float(h1 & 1023u), float((h1 >> 10) & 1023u), float((h1 >> 20) & 1023u)) / 511.5 - 1.0 +
                     w * (2.2 * step_ * smoothstep(0.16, 0.0, e)));
}

// call it right after earthAt and strataAt for the same place. N: the ground's normal, in the camera's axes, comes back with the
// rock's shape on it. open: how much sky a spot sees
void rockFace(vec3 dl, vec3 up, float y, float foot, inout vec3 N, out vec3 alb, out float open) {
  // the layers were folded long ago: they dip and bend, and do not lie along the contour
  vec3 U = toEye(up);
  float lean = sqrt(max(1.0 - N.y * N.y, 0.04)), ft = foot * lean, fold = 60.0 * eO[4] + 34.0 * eO[5] + 7.0 * eF[0];
  // the place in all three directions, so nothing stretches on a cliff. Squeezed along up: blocks are flatter than they are wide
  vec3 q = dl + up * ((1.9 * y + 0.9 * fold) / PL.R);
  // here the rock stands out, there rubble and weather hide it
  float rub = smoothstep(-0.30, 0.40, eBroad + 0.7 * eF[0] + 0.3 * eF[1]), show = 0.35 + 0.65 * rub;
  float sz[4] = float[](clamp(40.0 / (4.0 * foot) - 0.7, 0.0, 1.0), clamp(12.0 / (4.0 * foot) - 0.7, 0.0, 1.0),
                        clamp(4.8 / (4.0 * foot) - 0.7, 0.0, 1.0), clamp(1.2 / (4.0 * foot) - 0.7, 0.0, 1.0)),
        am[4] = float[](0.34, 0.36, 0.34, 0.24), mv[4] = float[](6.0, 2.4, 0.8, 0.2), tone = 0.0, t = y + fold;
  vec3 gh = vec3(0.0);
  open = 1.0;
  for (int k = 0; k < 4; k++) {
    if (sz[k] <= 0.0) break;
    int o = O_FINE + k;
    float id, st;
    vec4 b = blocks(PL.I[o], PL.F[o] + PL.f[o] * q, OSEED[o] ^ 0x3c6ef372u, id, st);
    float a = sz[k] * (k < 2 ? show : 0.40 + 0.60 * show);
    // a block that sticks out shades the one beside it
    gh += a * am[k] * b.yzw;
    tone += a * (id - 0.5) * 0.22;
    t += a * mv[k] * (id - 0.5);
    open *= 1.0 - (k < 2 ? 0.50 : 0.80) * a * max(st, 0.0) * smoothstep(k < 1 ? 0.07 : k < 2 ? 0.15 : 0.28, 0.0, b.x);
    // the smaller blocks are moved about by the one they lie in, so no grid runs through them all
    q += (PL.X * (id - 0.5) + PL.Z * (st * 0.5)) * (0.25 / PL.f[o]);
  }
  vec3 b1 = beds(t / 19.0, 11u, clamp(19.0 / (3.0 * ft) - 0.6, 0.0, 1.0)),
       b2 = beds(t / 5.3, 23u, clamp(5.3 / (3.0 * ft) - 0.6, 0.0, 1.0)),
       b3 = beds(t / 1.3, 37u, clamp(1.3 / (3.0 * ft) - 0.6, 0.0, 1.0));
  vec3 gr = toEye(gh) + U * show * (0.16 * b1.y + 0.14 * b2.y + 0.10 * b3.y);
  N = normalize(N - (gr - N * dot(N, gr)));
  float v = clamp(
            0.50 + show * (0.85 * (b1.x - 0.5) + 0.55 * (b2.x - 0.5) + 0.30 * (b3.x - 0.5)) + tone + 0.12 * eF[1] + 0.10 * eF[2],
            0.0, 1.0),
        warm = smoothstep(-0.50, 0.50, 0.8 * eO[2] + 0.5 * eO[5] + 1.2 * (b1.z - 0.5) + 0.5 * (b2.z - 0.5) + 0.25 * eBroad);
  warm = mix(warm, 1.0, eClime.x);
  alb = mix(mix(vec3(0.185, 0.178, 0.166), vec3(0.500, 0.470, 0.415), v),
            mix(vec3(0.300, 0.185, 0.118), vec3(0.580, 0.440, 0.290), v), warm) *
        mix(vec3(1.0), vec3(1.16, 0.80, 0.58), eClime.x);
  // old faces darken; ledges hold soil
  alb *= mix(1.0, 0.72, smoothstep(0.1, 0.7, eF[1] + 0.5 * eBroad)) * (0.75 + 0.25 * open);
  float hold = smoothstep(0.82, 0.94, dot(N, U) + 0.07 * eF[2] + 0.05 * eF[1]) * (1.0 - 0.3 * show);
  alb = mix(alb,
            mix(vec3(0.215, 0.180, 0.140), vec3(0.066, 0.096, 0.026) * 1.25,
                smoothstep(250.0, 150.0, y + 40.0 * eBroad) * smoothstep(-0.3, 0.2, eBroad - 0.6 * eO[1] + 0.3 * eF[1])),
            0.8 * hold * (1.0 - 0.8 * eClime.x));
}
