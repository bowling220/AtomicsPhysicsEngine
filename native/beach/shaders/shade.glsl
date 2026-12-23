// How things look: light on sand, rocks and other bodies, above and under water. Used by every fragment shader that draws the
// world.
#include "view.glsl"
#ifndef SOIL_PIECES
#define SOIL_PIECES false
#endif
#include "bodies.glsl"
#include "powers.glsl"
#include "landlight.glsl"
#include "fire.glsl"

// A slope is found from noise at places a small step apart. Those nearly always lie in the same cell of its lattice or in the
// next one, so the numbers of the corners they share are worked out once. The values are those that vnoise and n3 give

// vnoise at three places close together
vec3 vnoise3(vec2 p, vec2 q, vec2 r) {
  ivec2 i = ivec2(floor(p));
  uvec2 a = uvec2(i) * 1664525u + 1013904223u, b = a + 1664525u;
  const uint z = 1013904223u;
  vec4 c = vec4(pcgOne(a.x, a.y, z), pcgOne(b.x, a.y, z), pcgOne(a.x, b.y, z), pcgOne(b.x, b.y, z));
  vec2 f = p - vec2(i), g = q - vec2(i), h = r - vec2(i);
  f = f * f * (3.0 - 2.0 * f);
  g = g * g * (3.0 - 2.0 * g);
  h = h * h * (3.0 - 2.0 * h);
  vec3 v = vec3(mix(mix(c.x, c.y, f.x), mix(c.z, c.w, f.x), f.y), mix(mix(c.x, c.y, g.x), mix(c.z, c.w, g.x), g.y),
                mix(mix(c.x, c.y, h.x), mix(c.z, c.w, h.x), h.y));
  if (ivec2(floor(q)) != i) v.y = vnoise(q);
  if (ivec2(floor(r)) != i) v.z = vnoise(r);
  return v;
}

// lo, hi: the numbers of a cell's corners below and above; f: the place in the cell
float inCell3(vec4 lo, vec4 hi, vec3 f) {
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(mix(lo.x, lo.y, f.x), mix(lo.z, lo.w, f.x), f.y), mix(mix(hi.x, hi.y, f.x), mix(hi.z, hi.w, f.x), f.y), f.z);
}

// n3 at p (here), and at p moved along x, along y and along z. q: how far each of the three has come: (q.x, p.y, p.z) and so on.
// The steps must go forwards and be shorter than a cell
vec3 n3Steps(vec3 p, vec3 q, out float here) {
  ivec3 i = ivec3(floor(p));
  vec3 f = p - vec3(i), g = q - vec3(i);
  uvec2 e = Pairs(pc.g.TSH).d[NOISE_AT + noiseCell(i)];
  vec4 lo = unpackUnorm4x8(e.x), hi = unpackUnorm4x8(e.y);
  here = inCell3(lo, hi, f);
  // over into the next cell: other corners
  vec3 v;
  if (g.x < 1.0) v.x = inCell3(lo, hi, vec3(g.x, f.yz));
  else v.x = n3(vec3(q.x, p.yz));
  if (g.y < 1.0) v.y = inCell3(lo, hi, vec3(f.x, g.y, f.z));
  else v.y = n3(vec3(p.x, q.y, p.z));
  if (g.z < 1.0) v.z = inCell3(lo, hi, vec3(f.xy, g.z));
  else v.z = n3(vec3(p.xy, q.z));
  return v;
}

// the light of everything that burns, from the few places fire.comp has gathered it into. No shadows: the flames are wide and
// move
vec3 fireLit(vec3 P, vec3 N) {
  vec3 sum = vec3(0.0);
  if (pc.g.boom.w > 0.0) {
    vec3 d = pc.g.boom.xyz - P;
    float r2 = dot(d, d) + 0.5;
    sum += vec3(11.0, 4.6, 1.3) * pc.g.boom.w * (0.15 + 0.85 * max(dot(N, d) / sqrt(r2), 0.0)) / r2;
  }
  if (PL.fire.x < 0.5) return sum;
  for (int k = 0; k < 6; k++) {
    vec4 L = pc.g.ST.d[26 + k];
    if (L.w <= 0.0) continue;
    vec3 d = L.xyz - P;
    float r2 = dot(d, d) + 0.10 + 0.05 * L.w, t = pc.g.time * 7.0 + float(k) * 13.0,
          f = 0.80 + 0.28 * vnoise(vec2(t, float(k))) + 0.14 * vnoise(vec2(t * 2.7, 9.0));
    sum += vec3(2.5, 0.78, 0.14) * raised(L.w, 0.55) * f * (0.22 + 0.78 * max(dot(N, d) / sqrt(r2), 0.0)) / r2;
  }
#ifdef PACK
  packFire = sum.x / (sum.x + 1.5);
  return vec3(0.0);
#endif
  return sum;
}

// ground that has burnt: soot and pale ash, and embers that still glow in it. f: scorch()
vec3 scorched(vec2 p, vec2 f, inout vec3 alb) {
  float a = vnoise(p * 31.0), b = vnoise(p * 97.0), n = 0.6 * a + 0.4 * b, got = smoothstep(0.15, 0.75, f.y + 0.5 * (n - 0.5));
  alb = mix(
      alb,
      mix(vec3(0.016, 0.015, 0.014), vec3(0.150, 0.145, 0.138), smoothstep(0.58, 0.78, 0.5 * n + 0.5 * vnoise(p * 9.0 + 7.0))),
      0.94 * got);
  float live = clamp(f.x, 0.0, 1.0) * smoothstep(0.1, 0.5, f.y) *
               smoothstep(0.52, 0.80, b * 0.7 + 0.3 * vnoise(p * 60.0 + vec2(0.0, pc.g.time * 0.7)));
  return vec3(5.0, 1.15, 0.10) * live * live;
}

// wood that chars: black scales with pale edges, split by cracks in which it still glows. done: how much is burnt, hot: how hot
// it is. Returns the glow
vec3 charred(vec3 q, float got, float hot, inout vec3 alb, inout vec3 N) {
  if (got <= 0.0) return vec3(0.0);
  vec3 u, e;
  float edge = cellsAt(q, u, e), crack = smoothstep(0.13, 0.01, edge),
        ash = smoothstep(0.45, 0.8, n3(q * 2.3) * 0.7 + 0.35 * edge);
  alb = mix(alb, mix(vec3(0.014, 0.013, 0.012), vec3(0.115, 0.110, 0.105), 0.55 * ash) * (1.0 - 0.6 * crack), got);
  N = normalize(N + (e - 0.5) * 0.45 * got);
  float live = hot * got * (0.45 + 0.75 * n3(q * 0.8 + vec3(0.0, pc.g.time * 0.35, 0.0)));
  float some = smoothstep(0.35, 0.75, n3(q * 0.23 + vec3(0.0, pc.g.time * 0.10, 0.0)));
  return vec3(4.2, 0.85, 0.07) * live * live * (0.05 + 0.10 * some + crack * (0.15 + 1.1 * some));
}

float pxLong = 0.0;  // its longer side
float px;  // size of this pixel on the surface it shows (m)

// every drawing shader is built twice: for an eye above the water and for one below
layout(constant_id = 1) const bool UNDER = false;

bool isUnder() { return UNDER; }

// per metre: water swallows red first. On the survival planet it is brown from leaves and mud
#define ABSORB (WILD ? vec3(0.52, 0.34, 0.62) : vec3(0.46, 0.105, 0.075))

// the nine waves of ripples(): which way each runs (a = 0.35 + 1.15 sin(2.4 i + 1): cos a, sin a), k = 2 pi / (0.95 * 0.74^i) and
// its speed sqrt(G k + 7e-5 k^3). Worked out beforehand: sin, cos, pow and sqrt of the same few numbers cost every wave at every
// pixel
const vec4 WAVE[9] =
    vec4[](vec4(0.25041094, 0.96813964, 6.6138793, 8.056203), vec4(0.99842525, 0.056098267, 8.9376747, 9.3663529),
           vec4(0.98306615, -0.18325107, 12.077939, 10.890726), vec4(0.13850944, 0.99036111, 16.321539, 12.665648),
           vec4(0.75758452, -0.65273707, 22.056134, 14.735052), vec4(0.67251678, 0.74008187, 29.805586, 17.153609),
           vec4(0.76575228, 0.64313564, 40.277819, 19.992484), vec4(0.79772545, -0.60302082, 54.429485, 23.350392),
           vec4(0.098443032, 0.99514269, 73.553358, 27.37542));

// The waves the wind has raised, between the swell (seaAt in planetground.glsl, 19 m and longer) and the ripples (under 1 m): 14
// m to 1.7 m from crest to crest. As in WAVE: direction, k = 2 pi / length, sqrt(G k). They are too short to be felt by the mesh,
// so only their slope is worked out
const vec4 CHOP[7] =
    vec4[](vec4(0.85252452, 0.52268723, 0.45862666, 2.1211147), vec4(0.31532236, 0.94898462, 0.69045992, 2.6025779),
           vec4(0.99875026, 0.049979169, 0.93778885, 3.0331021), vec4(0.58168309, 0.8134155, 1.3368479, 3.6213918),
           vec4(-0.079120889, 0.99686503, 1.8479957, 4.2577973), vec4(0.95533649, 0.29552021, 2.6179939, 5.0677924),
           vec4(0.45359612, 0.89120736, 3.6959914, 6.0214346));

// g: their slope at p where the sea is `depth` deep. High and sharp in some places, nearly gone in others, as gusts leave it
void chop(vec2 p, float depth, inout vec2 g) {
  if (depth < 0.4 || LUNA) return;
  float far = max(px, pxLong * 0.8), wind = clamp(0.25 + 0.085 * pc.g.wind.z, 0.25, 1.6) * min(pc.g.sea.x * 1.6, 1.0);
  vec2 drift = p - vec2(0.7, 0.5) * pc.g.time * 1.3;
  float gust = 0.45 + 1.1 * vnoise(drift * 0.031) * (0.55 + 0.9 * vnoise(drift * 0.11 + 7.0));
  for (int i = 0; i < 7; i++) {
    float k = CHOP[i].z, seen_ = clamp(2.0 * PI / (k * far * 4.0) - 0.6, 0.0, 1.0);
    if (seen_ <= 0.0) break;
    vec2 d = CHOP[i].xy;
    // no crest runs on for ever or quite straight
    float over = dot(p, vec2(-d.y, d.x)) * k, a = dot(d, p) * k - CHOP[i].w * pc.g.time + 1.3 * sin(over * 0.23 + 2.0 * float(i)),
          group = 0.6 + 0.4 * sin(over * 0.37 + 0.11 * a + 1.7 * float(i)),
          s = 0.085 * wind * gust * group * seen_ * min(1.0, depth * k);
    g += s * (cos(a) + 0.45 * sin(2.0 * a)) * d;  // the second part makes crests sharp and troughs wide
  }
}

// small wind ripples the grid cannot hold: g = slope, H = second derivatives (xx, zz, xz) for the caustics
void ripples(vec2 p, float strength, out vec2 g, out vec3 H) {
  g = vec2(0.0);
  H = vec3(0.0);
  for (int i = 0; i < 9; i++) {
    float f = float(i), k = WAVE[i].z, fade = clamp(2.0 * PI / (k * max(px, pxLong * 0.8) * 5.0) - 0.7, 0.0, 1.0);
    if (fade <= 0.0) break;
    vec2 d = WAVE[i].xy;
    // more wind, rougher water
    float ph = dot(d, p) * k - WAVE[i].w * pc.g.time + f * 1.9 + 2.1 * sin(dot(p, vec2(-d.y, d.x)) * k * 0.31 + f),
          s = 0.030 * strength * fade * clamp(0.4 + 0.12 * pc.g.wind.z, 0.4, 2.0);
    g += s * cos(ph) * d;
    H -= s * k * sin(ph) * vec3(d.x * d.x, d.y * d.y, d.x * d.y);
  }
  if (pc.g.weather.x > 0.02 && px < 0.03)
    for (int i = 0; i < 2; i++) {
      // rings of raindrops: each square of the water gets one drop after another
      float cell = i == 0 ? 0.17 : 0.11;
      vec2 q = p / cell + float(i) * 5.3;
      ivec2 c = ivec2(floor(q));
      vec3 a = hash3(c, 501 + i);
      float t = pc.g.time * 1.7 + a.z * 9.0, age = fract(t);
      vec3 h = hash3(c, 511 + i + int(floor(t)) % 4096);
      if (h.z > 0.85 * pc.g.weather.x) continue;
      vec2 d = q - vec2(c) - 0.35 - 0.3 * h.xy;
      float l = length(d), w = (l - 0.35 * age) * 26.0;
      g += d / max(l, 0.01) * cos(w) * exp(-w * w * 0.10) * (1.0 - age) * (1.0 - age) * 0.30 * strength *
           clamp(2.0 - px * 70.0, 0.0, 1.0);
    }
}

// caustics: how strongly the sun rays bent by the surface above converge at p, `depth` metres down. The surface is the
// simulated waves plus the ripples; where its curvature brings rays together the light is stronger.
float focusAt(vec2 p, float depth) {
  if (depth >= 2.5) return 1.0;  // so deep the rays have crossed and spread evenly again: the last line would say the same
  vec3 R = refract(-pc.g.sun, vec3(0, 1, 0), 0.75), H;
  vec2 up = p - R.xz / max(-R.y, 0.2) * depth, gg;
  ripples(up, smoothstep(0.0, 0.12, depth), gg, H);
  if (px < 0.1 && inWinBy(up, 1.5, 1.0)) {
    vec2 a = bil(pc.g.DW, up + vec2(2.0 * DX, 0)).yz - bil(pc.g.DW, up - vec2(2.0 * DX, 0)).yz,
         b = bil(pc.g.DW, up + vec2(0, 2.0 * DX)).yz - bil(pc.g.DW, up - vec2(0, 2.0 * DX)).yz;
    H += clamp(vec3(a.x, b.y, 0.5 * (a.y + b.x)) / (4.0 * DX), vec3(-2.0), vec3(2.0)) * 0.35;
  }
  H *= 0.8 * depth;
  float J = abs((1.0 - H.x) * (1.0 - H.y) - H.z * H.z);
  return mix(min(0.55 / max(J, 0.16), 3.2) + 0.25, 1.0, smoothstep(0.6, 2.5, depth));
}

#include "tree.glsl"
#include "palm.glsl"

// ---- shadows
// How much of the sun a body leaves free: follow the ray towards the sun to where it comes closest to the body, and compare that
// distance with the width of the sun's disc seen from here. No noise, and one answer near and far, so edges are smooth.
float bodyShade(int id, vec3 o) {
  Body b = getBody(pc.g.B[pc.b], id);
  if (b.type == 0) return 1.0;
  if (b.type == STICK) b.r.yz *= 0.5;
  vec3 S = pc.g.sun, c = drawPosition(b) - o;
  float m = dot(c, S), rb = reach(b), soft = 0.0105 * max(m, 0.0) + 0.8 * px + 0.0015, side = dot(c, c) - m * m;
  if (m < -rb || side > (rb + soft) * (rb + soft)) return 1.0;
  if (b.type == SHOVEL) {
    float t;
    vec3 x;
    return rayBodyAt(b, c + o, o, S, t, x) ? 0.0 : 1.0;
  }
  mat3 R = rot(b.q);
  vec3 a = (-c * R) / b.r, e = (S * R) / b.r;
  float lo = max(0.0, m - rb), hi = m + rb;
  if (hi <= 0.0) return 1.0;
  vec4 g = vec4(0.0);
  for (int i = 0; i < 7; i++) {
    float t = 0.5 * (lo + hi);
    g = gauge(b, a + e * t);
    if (dot(g.xyz, e) > 0.0) hi = t;
    else lo = t;
  }
  return smoothstep(-soft, soft, (g.w - 1.0) / max(length(g.xyz / b.r), 1e-4));
}

// trees: splatted once per sun position into a map that is slid along the sunlight to y = 0, so any height can look itself up
// on the planet: a map of the crowns' shadows on the ground round you, 1024 cells of 20 cm (tree.comp, k = 6)
float woodShade(vec2 p) {
  if (PL.shNow.w == 0) return 1.0;
  vec2 a = p / 0.2 - vec2(PL.shNow.xy) - 0.5;
  float e = min(min(a.x, a.y), min(1022.0 - a.x, 1022.0 - a.y));
  if (e < 0.0) return 1.0;
  ivec2 i = ivec2(a);
  vec2 t = a - vec2(i);
  int n = i.x + 1024 * i.y + PL.shNow.z * 1048576;
  U1 m = pc.g.TSH;
  vec4 v = uintBitsToFloat(uvec4(m.d[n], m.d[n + 1], m.d[n + 1024], m.d[n + 1025]));
  return mix(1.0, mix(mix(v.x, v.y, t.x), mix(v.z, v.w, t.x), t.y), min(e / 60.0, 1.0));
}

float treeShadeAt(vec3 p, float up) {  // up: how far above p something has to be to count
  return woodShade(p.xz);
}

float treeShade1(vec3 p, float up) { return woodShade(p.xz); }

float treeShade(vec3 p) { return px > 0.04 ? treeShade1(p, 0.12) : treeShadeAt(p, 0.12); }

// march towards the sun over the ground, then ask the bodies and the trees that can reach this spot (not body `self`)
// ground: p, y lie on the ground itself, whose shadow on itself shadow.comp has worked out per cell
float sunVisibleOn(vec2 p, float y, int self, bool ground) {
  vec3 S = pc.g.sun;
  if (S.y < 0.01) return 0.0;
  // the trees, then hills and mountains
  float v = treeShade(vec3(p.x, y, p.y)) * landLight(p).x;
  if (v <= 0.0) return 0.0;
  if (ground && px < 0.12 && pc.g.opt[1].x > 0.0 && (int(pc.g.res2.z) & 8) == 0 && inWinBy(p, DX, DX)) {
    vec2 u = p / DX - 0.5;
    ivec2 i = ivec2(floor(u));
    vec2 t = u - vec2(i);
    U1 b = pc.g.SHD;
    v *= mix(mix(uintBitsToFloat(b.d[idx(i)]), uintBitsToFloat(b.d[idx(i + ivec2(1, 0))]), t.x),
             mix(uintBitsToFloat(b.d[idx(i + ivec2(0, 1))]), uintBitsToFloat(b.d[idx(i + ivec2(1, 1))]), t.x), t.y);
    if (v <= 0.0) return 0.0;
  } else if (px < 0.12) {
    float t = 0.03, j = hash3(speckle(gl_FragCoord.xy), 3).x, w = 1.0;
    for (int i = 0; i < int(pc.g.opt[1].x); i++) {
      float tt = t * (1.0 + 0.45 * j);
      vec2 q = p + S.xz * tt;
      if (!inWin(q)) break;
      float h = y + 0.006 + S.y * tt - (tt > 0.3 ? pc.g.DS.d[idx(ivec2(floor(q / DX)))].x : bil(pc.g.DS, q).x);
      w = min(w, 0.5 + 18.0 * h / tt);
      if (w <= 0.0) return 0.0;
      t *= pc.g.opt[1].y;
    }
    v *= w;
  }
  vec2 key = (p - S.xz / max(S.y, 0.06) * y) / (16.0 * DX);
  ivec2 T = ivec2(NX / 16, NZ / 16), c = (ivec2(floor(key)) + 10000 * T) % T;
  uint at = 8u * uint(c.x + c.y * T.x);
  for (uint k = 0u; k < 8u; k++) {
    uint m = pc.g.BSH.d[at + k];
    while (m != 0u) {
      int id = findLSB(m);
      m &= m - 1u;
      id += int(k) * 32;
      if (id == self) continue;
      v *= bodyShade(id, vec3(p.x, y + 0.004, p.y));
      if (v <= 0.002) return 0.0;
    }
  }
  for (int k = 0; k < 4; k++) {  // leaves of felled palms
    int id = int(pc.g.ST.d[24][k]) - 1;
    if (id < 0 || id == self) break;
    Body b = getBody(pc.g.B[pc.b], id);
    if (b.type != LOG) continue;
    vec4 k1 = pc.g.RK.d[id * 12 + 1];
    vec3 o = vec3(p.x, y + 0.01, p.y) - b.p;
    float m = dot(o, S), far_ = 4.6 * abs(k1.w);
    if (dot(o, o) - m * m > far_ * far_ || m > far_) continue;
    Palm q = palmFrom(k1);
    vec3 mid;
    float hl;
    vec4 Q = qinv(qmul(b.q, qinv(logRest(q, 1.0, 1.0, true, mid, hl))));
    v *= crownShadow(q, mid + qrot(Q, o), qrot(Q, S));
    if (v <= 0.002) return 0.0;
  }
  return v;
}

float sunVisible(vec2 p, float y, int self) { return sunVisibleOn(p, y, self, false); }

// ---- earth, gravel and moss
const vec3 SANDC = vec3(0.60, 0.47, 0.31), DIRT = vec3(0.165, 0.108, 0.066), STONE = vec3(0.235, 0.21, 0.18),
           MOSS = vec3(0.066, 0.096, 0.026);

// the last answer: lookAt and sandLit ask for the same place, and outside the window it takes up to four octaves of noise
vec2 madeAt = vec2(1e9);
vec3 madeWas;

vec3 madeOf(vec2 p) {
  if (p == madeAt) return madeWas;
  madeAt = p;
  if (inWin(p)) madeWas = bil(pc.g.M[pc.s], p).xyz;
  else {
    vec3 deep;
    LAND(p)
    strataAt(eDl, footG, eHere, length(chartSlope(eHere.mg)), madeWas, deep);
  }
  return madeWas;
}

// sand, mud, stones and green of each climate: red sand in the desert, red earth and deep green in the jungle
vec3 climeTint(vec3 m, float y, vec4 c) {
  vec3 t = max(0.0, 1.0 - m.x - m.y - m.z) * mix(vec3(1.0), vec3(1.10, 0.80, 0.54), c.x) +
           m.x * mix(mix(vec3(1.0), vec3(1.35, 0.85, 0.62), c.y), vec3(1.5, 1.05, 0.75), c.x) +
           m.y * mix(vec3(1.0), vec3(1.30, 0.92, 0.66), c.x) +
           m.z * mix(mix(vec3(1.0), vec3(0.66, 0.92, 0.66), c.y), vec3(0.95, 1.12, 0.85), c.z);
  return mix(vec3(1.0), t, smoothstep(1.2, 4.0, y));
}

vec3 flatColour(vec3 m) { return SANDC * max(0.0, 1.0 - m.x - m.y - m.z) + DIRT * m.x + STONE * m.y + MOSS * m.z; }

#include "grit.glsl"

// how damp and shady a place is: what moss needs. y: metres over the sea
float mossDamp(vec2 p, float y) {
  if (LUNA || y < 2.5 || y > 260.0 || PL.alt > 4000.0) return 0.0;
  LAND(p)
  vec4 c = eClime;
  float wood = smoothstep(0.03, 0.18, woodsHere(y));
  return clamp(0.12 + 0.78 * wood + 0.45 * max(c.y, c.z) + 0.50 * eHere.near, 0.0, 1.0) * (1.0 - c.x) *
         (1.0 - 0.85 * smoothstep(0.3, 0.7, c.w)) * smoothstep(2.5, 5.0, y) * smoothstep(260.0, 170.0, y);
}

// the same on something you hold or that lies on a thing: y, N and V are turned into its own frame, so the pieces turn with it
void soilOn(mat3 R, vec3 y, vec3 V, vec3 m, float wet, out vec3 alb, inout vec3 N, out float open) {
  gritInGround = false;
  gritSun = pc.g.sun * R;
  vec3 n0 = N * R, n = n0, v = V * R;
  float sun = 1.0, shine = 0.0, glint = 0.0;
  alb = SANDC;
  open = 1.0;
  if (m.x + m.y + m.z < 0.98) sandGrains(y, v, n0, wet, alb, n, open, glint);
  soilLook(y, v, n0, m, wet, alb, n, open, sun, shine);
  open *= 0.55 + 0.45 * sun;
  N = normalize(R * n);
  gritInGround = true;
}

// Dead leaves on the floor of a wood: six layers of them, each leaf with its own shape, curl and colour. Every layer lies a few
// millimetres above the next, so they shift against each other as you move, and each throws its shadow on those below
float leafEdge(vec2 d, vec3 e, float len) {
  // how far inside the leaf, in cells: oak, beech, birch, and a stalk
  float s = d.y / len * 0.5 + 0.5,
        wide = len * (e.y < 0.45  ? 0.52 * sqrt(max(s, 0.0)) * (1.0 - s) * 2.4 * (1.0 + 0.30 * cos(s * 25.0))
                      : e.y < 0.8 ? 0.50 * sqrt(max(4.0 * s * (1.0 - s), 0.0)) * (1.05 - 0.35 * s)
                                  : 0.95 * sqrt(max(s, 0.0)) * (1.0 - s) * 1.6),
        in_ = s <= 0.0 || s >= 1.0 ? -0.05 : wide - abs(d.x);
  return s < 0.06 && s > -0.22 ? max(in_, 0.012 - abs(d.x)) : in_;
}

void leafLitter(vec2 p, vec3 V, vec3 S, float much, inout vec3 alb, inout vec3 N, inout float open) {
  const float LEAF = 0.078;
  float fine = clamp(1.8 - px / 0.011, 0.0, 1.0);
  if (much < 0.02) return;
  vec3 c0 = vec3(0.088, 0.058, 0.034) * (0.75 + 0.50 * vnoise(p * 2.3)) * (0.85 + 0.30 * vnoise(p * 11.0));
  if (fine > 0.0) c0 = mix(c0, vec3(0.052, 0.036, 0.024) * (0.6 + 0.8 * vnoise(p * 60.0)), fine);
  float o0 = mix(1.0, 0.45, fine), hold = smoothstep(0.10, 0.55, much);
  vec3 n0 = N;
  const float GAP = 0.0065;
  vec2 p0 = p, eye = slideOf(N, V).xz * GAP, lit = (dot(N, S) > 0.05 ? slideOf(N, S).xz * GAP : vec2(0.0)) - eye;
  if (fine > 0.0)
    for (int k = 0; k < 6; k++) {
      p = p0 - eye * float(5 - k);
      float t = 1.1 * float(k) + 0.4, cs = cos(t), sn = sin(t);
      vec2 q = vec2(cs * p.x - sn * p.y, sn * p.x + cs * p.y) / LEAF + vec2(0.37, 0.71) * float(k);
      ivec2 c = ivec2(floor(q));
      vec3 w = hash3(c, 1001 + k);
      if (w.z > 0.25 + 0.75 * much) continue;
      vec3 h = hash3(c, 981 + k), e = hash3(c, 991 + k);
      vec2 d = fract(q) - 0.5 - (h.xy - 0.5) * 0.22;
      float a = h.z * 6.2832;
      d = vec2(cos(a) * d.x - sin(a) * d.y, sin(a) * d.x + cos(a) * d.y);
      vec2 l = vec2(cs * lit.x - sn * lit.y, sn * lit.x + cs * lit.y) * 1.4 / LEAF;
      l = d + vec2(cos(a) * l.x - sin(a) * l.y, sin(a) * l.x + cos(a) * l.y);
      l.x += 1.4 * (w.x - 0.5) * l.y * l.y;
      d.x += 1.4 * (w.x - 0.5) * d.y * d.y;
      float len = 0.30 + 0.09 * e.x, s = d.y / len * 0.5 + 0.5;
      float in_ = leafEdge(d, e, len);
      float foot = px / LEAF, cov = clamp(in_ / max(foot, 0.004) + 0.5, 0.0, 1.0),
            shade = 0.30 * smoothstep(-0.085, 0.0, in_) + 0.42 * smoothstep(-0.020, 0.020, leafEdge(l, e, len));
      c0 *= 1.0 - shade * (1.0 - cov);
      if (cov <= 0.0) continue;
      vec3 tone = e.z < 0.34   ? mix(vec3(0.105, 0.058, 0.030), vec3(0.175, 0.098, 0.046), w.y)
                  : e.z < 0.62 ? mix(vec3(0.205, 0.130, 0.066), vec3(0.290, 0.195, 0.105), w.y)
                  : e.z < 0.84 ? mix(vec3(0.058, 0.038, 0.025), vec3(0.092, 0.060, 0.036), w.y)
                  : e.z < 0.96 ? vec3(0.215, 0.098, 0.034)
                               : vec3(0.330, 0.225, 0.060);
      float rib = smoothstep(0.022 + foot, 0.0, abs(d.x)),
            vein = smoothstep(0.30, 0.0, abs(fract(s * 7.0 + abs(d.x) / len * 2.2) - 0.5) * 2.0) * 0.5;
      tone *= (0.70 + 0.06 * float(k)) * (1.0 + 0.30 * rib - 0.18 * vein * clamp(1.5 - foot * 20.0, 0.0, 1.0)) *
              (0.85 + 0.3 * vnoise(q * 9.0));
      vec2 bend = vec2(d.x / len * (w.x - 0.25) * 2.2 + (e.x - 0.5) * 0.7, (e.y - 0.5) * 0.7);
      bend = vec2(cos(a) * bend.x + sin(a) * bend.y, -sin(a) * bend.x + cos(a) * bend.y);
      bend = vec2(cs * bend.x + sn * bend.y, -sn * bend.x + cs * bend.y);
      c0 = mix(c0, tone, cov);
      n0 = normalize(mix(n0, normalize(N + vec3(bend.x, 0.0, bend.y)), cov));
      o0 = mix(o0, 0.55 + 0.09 * float(k), cov);
    }
  alb = mix(alb, c0, hold);
  N = normalize(mix(N, n0, hold));
  open = mix(open, o0, hold);
}

// wind ripples: long gentle backs and short steep fronts, on lines that wander and run together. Height in metres, at p, at p
// moved by e along x and at p moved by e along z
vec3 ripplesAt(vec2 p, float e) {
  const vec2 L = vec2(5.0, 1.6);
  vec2 q = p + vec2(e, 0), r = p + vec2(0, e);
  vec3 a = vnoise3(p * 1.3, q * 1.3, r * 1.3), b = vnoise3(p * 3.7 + 13.0, q * 3.7 + 13.0, r * 3.7 + 13.0),
       ph = vec3(p.x, q.x, r.x) * 58.0 + 9.0 * a + 2.6 * b + 1.3 * sin(vec3(p.y, q.y, r.y) * 6.0 + 5.0 * a),
       u = ph + 0.55 * sin(ph);
  return 0.0042 * (0.5 + 0.5 * sin(u)) * (0.55 + 0.9 * vnoise3(p * L + 40.0, q * L + 40.0, r * L + 40.0));
}

// sunlight and daylight that reach a point `depth` metres under water
void lightAt(vec2 p, float depth, out vec3 sunC, out vec3 amb) {
  sunC = sunlight();
  amb = ambient();
#ifdef PACK
  return;  // the pack has water of its own
#endif
  if (depth < 0.004) return;
  vec3 R = refract(-pc.g.sun, vec3(0, 1, 0), 0.75);
  sunC *= exp(-ABSORB * 0.95 * depth / max(-R.y, 0.3)) * focusAt(p, depth);
  amb *= exp(-0.35 * depth);
}

// bedrock: layered, cracked, rough in all three directions
void bedrock(vec3 o, float rock, float wet, inout vec3 alb, inout vec3 N) {
  float mid = clamp(1.6 - px * 14.0, 0.0, 1.0), fine = clamp(1.5 - px * 120.0, 0.0, 1.0);
  vec3 w = o + 0.35 * vec3(n3(o * 1.3), 0.0, n3(o * 1.3 + 7.0));
  float bed = w.y * 2.3 + 0.8 * n3(o * 0.7), line = abs(fract(bed) - 0.5) * 2.0, layer = hash3(ivec2(int(floor(bed)), 3), 9).x,
        broad = n3(o * 2.1), pits = n3(o * 13.0);
  float crack = smoothstep(0.90, 0.99, line) * mid +
                smoothstep(0.06, 0.0, abs(n3(vec3(w.x * 1.6, w.y * 0.5, w.z * 1.6)) - 0.5)) * 0.25 * mid;
  vec3 c = mix(vec3(0.33, 0.305, 0.27), vec3(0.50, 0.435, 0.345), 0.6 * layer + 0.4 * broad) *
           (0.72 + 0.30 * broad + 0.30 * pits) * (1.0 - 0.55 * min(crack, 1.0));
  if (fine > 0.0) {
    vec3 g = vec3(pcg(uvec3(ivec3(floor(o / 0.006)) + 4000000)) >> 8u) / 16777216.0;
    c *= mix(1.0, g.x < 0.12 ? 0.5 : g.x > 0.9 ? 1.5 : 1.0, 0.7 * fine);
  }
  Moss g = mossAt(o, normalize(pc.g.cam - o - vec3(0.0, PL.sea, 0.0)), N, mossWant(o, N.y, 0.75), wet);
  // the bumps tilt the light: slope of h from the pixels beside this one
  float h = 0.16 * n3(o * 4.0) + 0.05 * pits;
  vec3 dx = dFdx(o), dy = dFdy(o), q1 = cross(dy, N), q2 = cross(N, dx);
  float det = dot(dx, q1);
  vec3 gr = clamp((q1 * dFdx(h) + q2 * dFdy(h)) * sign(det) / max(abs(det), 1e-7), -1.2, 1.2);
  vec3 N0 = N;
  alb = mix(alb, mix(c, g.alb * g.open, g.cover), rock);
  N = normalize(mix(N, normalize(N - gr * (0.3 + 0.7 * mid) + vec3(0, 1, 0) * 0.35 * (line - 0.5) * mid), rock));
  N = normalize(mix(N, g.n, rock * g.cover));
}

#include "rock.glsl"

// ---- marks people cut. Nine of them round the place are blended, so no squares show
vec3 hotColour(float h) { return vec3(14.0 * h, 5.0 * h * h, 1.6 * h * h * h * h); }

vec4 groundCut(vec2 p) {  // slope x, z, depth (m), heat
  vec2 q = p / FINE, f = fract(q), a = 0.5 * (1.0 - f) * (1.0 - f), b = 0.75 - (f - 0.5) * (f - 0.5), c = 0.5 * f * f;
  ivec2 i = ivec2(floor(q));
  vec3 wx = vec3(a.x, b.x, c.x), wy = vec3(a.y, b.y, c.y), dx = vec3(f.x - 1.0, 1.0 - 2.0 * f.x, f.x),
       dy = vec3(f.y - 1.0, 1.0 - 2.0 * f.y, f.y);
  vec4 r = vec4(0.0);
  for (int z = 0; z < 3; z++)
    for (int x = 0; x < 3; x++) {
      uint m = pc.g.ETCH.d[fineAt(i + ivec2(x - 1, z - 1))];
      if (m == 0u) continue;
      float d = float(m & 65535u) / 65535.0 * GROOVE;
      r += vec4(d * dx[x] * wy[z] / FINE, d * wx[x] * dy[z] / FINE, d * wx[x] * wy[z], markHeat(m) * wx[x] * wy[z]);
    }
  return r;
}

vec2 rockCut(int s, vec3 d) {  // depth (m), heat
  vec2 q = toOct(d) * float(OCT), f = fract(q), a = 0.5 * (1.0 - f) * (1.0 - f), b = 0.75 - (f - 0.5) * (f - 0.5),
       c = 0.5 * f * f;
  ivec2 i = ivec2(floor(q));
  vec3 wx = vec3(a.x, b.x, c.x), wy = vec3(a.y, b.y, c.y);
  vec2 r = vec2(0.0);
  for (int z = 0; z < 3; z++)
    for (int x = 0; x < 3; x++) {
      ivec2 e = clamp(i + ivec2(x - 1, z - 1), ivec2(0), ivec2(OCT - 1));
      uint m = pc.g.RMAP.d[s * MAPW + 4 + e.x + OCT * e.y];
      if (m != 0u) r += vec2(float(m & 65535u) / 65535.0 * GROOVE, markHeat(m)) * wx[x] * wy[z];
    }
  return r;
}

vec3 soilLate = vec3(1.0);
float petalsOn = 0.0;

// blossom that has come down under cherry trees
float underCherries(vec2 p) {
  float u = 0.0;
  ivec2 c = ivec2(floor(p / TREE_CELL));
  for (int z = -1; z <= 1; z++)
    for (int x = -1; x <= 1; x++) {
      int n = woodCell(c + ivec2(x, z));
      for (int k = 0; k < 2; k++) {
        vec4 v = pc.g.WOOD.d[n + k];
        if (v.w < 0.5) break;
        if (int(v.w) == 27) u = max(u, smoothstep(4.6, 1.6, distance(v.xz, p) / (0.5 + 2.0 * fract(v.w))));
      }
    }
  return u;
}

void fallenPetals(vec2 p, float y, inout vec3 alb, inout vec3 N) {
  float under = underCherries(p),
        thick = petalsOn * (0.01 + 0.42 * under) * smoothstep(0.25, 0.7, vnoise(p * 0.9 + 3.0) + 0.5 * under);
  if (thick < 0.005) return;
  float fine = clamp(1.6 - px / 0.007, 0.0, 1.0);
  const vec3 C = vec3(0.86, 0.58, 0.66);
  if (fine < 1.0) alb = mix(alb, C, thick * 0.55 * (1.0 - fine));
  if (fine > 0.0)
    for (int k = 0; k < 2; k++) {
      vec2 q = p / 0.019 + float(k) * vec2(0.37, 0.61) * 7.0;
      ivec2 c = ivec2(floor(q));
      vec3 h = hash3(c, 941 + k), e = hash3(c, 951 + k);
      if (h.z > thick * 1.3) continue;
      vec2 d = fract(q) - 0.5 - (h.xy - 0.5) * 0.35;
      float a = e.x * 6.2832;
      d = vec2(cos(a) * d.x - sin(a) * d.y, sin(a) * d.x + cos(a) * d.y);
      d.y *= 1.45;
      float l = length(d) + 0.10 * max(0.0, d.x) * (1.0 - 4.0 * abs(d.y));
      if (l < 0.34) {
        alb = mix(alb, C * (0.80 + 0.35 * e.y), fine);
        N = normalize(N + vec3(e.y - 0.5, 0.0, e.z - 0.5) * 0.5 * fine);
      }
    }
}

#include "ice.glsl"

// is there ice at a place whose land is known (earthHere)? y: its height
bool icy(float y) { return !LUNA && PL.clime.w >= 0.2 && y <= PL.sea + ICE + 1.2 && y >= PL.sea - 1.35 && eIce > 0.0; }

struct Look {
  vec3 alb, N;
  float open, between, gloss, glint;
};

Look look;
bool haveLook = false;

// everything fine about the ground at p that does not depend on the light: call it once for a pixel, then sandLit for the same
// place. Both take the land at p as it was last asked for (landFor in surface.frag)
// does the shadow of the land, of its own shape or of the trees lie on this ground? Only a yes has to be right
bool darkGround(vec2 p) {
  float v = woodShade(p) * landLight(p).x;
  if (v > 0.015 && px < 0.12 && pc.g.opt[1].x > 0.0 && inWinBy(p, DX, DX)) {
    ivec2 i = ivec2(floor(p / DX - 0.5));
    U1 b = pc.g.SHD;
    v *= max(max(uintBitsToFloat(b.d[idx(i)]), uintBitsToFloat(b.d[idx(i + ivec2(1, 0))])),
             max(uintBitsToFloat(b.d[idx(i + ivec2(0, 1))]), uintBitsToFloat(b.d[idx(i + ivec2(1, 1))])));
  }
  return v <= 0.015;
}

// How much of the ground at p is bare rock. Also when nothing else of it can show: then nobody need ask how sand or earth would
// look there. oneGround: false where a pixel shows two places, the dry ground and the one under the water
vec3 cragWas = vec3(1e9, 1e9, 0.0);
bool oneGround = false;

float cragHere(vec2 p, float y) {
  if (p == cragWas.xy) return cragWas.z;
  float up = y - PL.sea, r = 0.0;
  if (!LUNA && up > 8.0 && PL.alt < 4000.0) {
    // too gentle a slope for rock wherever the noise puts the edge
    float grade = length(chartSlope(eHere.mg));
    r = grade < 0.29 ? 0.0 : cragOf(up, grade + 0.25 * (vnoise(p * 0.35) - 0.5));
    if (inWin(p)) r *= smoothstep(0.05, 0.01, y - bil(pc.g.M[pc.s], p).w);
  }
  cragWas = vec3(p, r);
  return r;
}

void lookAt(vec2 p, vec4 s, vec3 V) {
  if (oneGround && snowHere(s.x - PL.sea) <= 0.0 && cragHere(p, s.x) >= 1.0) {
    look = Look(SANDC, vec3(0, 1, 0), 1.0, 1.0, 0.0, 0.0);
    haveLook = true;
    return;
  }
  float up0 = s.x - PL.sea, wet = max(s.w, mix(0.80, 0.40, smoothstep(2.0, 6.0, up0)) * pc.g.weather.z * (1.0 - snowHere(up0))),
        grain = clamp(1.5 - px * 260.0, 0.0, 1.0), fine = clamp(1.5 - px * 60.0, 0.0, 1.0),
        dry = 1.0 - smoothstep(0.05, 0.45, wet), open = 1.0, between = 1.0, gloss = 0.0, glint = 0.0;
  vec2 g = s.yz;
  vec3 alb, N;
  vec3 made = madeOf(p);
  float earth = made.x + made.y + made.z;
  dry *= max(0.0, 1.0 - 1.6 * earth);
  vec3 P3 = vec3(p.x, s.x, p.y), N0 = normalize(vec3(-g.x, 1.0, -g.y)), S = pc.g.sun;
  float crest = 0.0;
  float snow0 = snowHere(up0);
  if (dry > 0.0 && px < 0.04 && !LUNA && snow0 < 0.9) {
    float k = dry * smoothstep(0.35, 0.65, vnoise(p * 0.6 + 9.0)) * smoothstep(0.50, 0.25, length(s.yz)) *
              clamp(1.8 - px * 60.0, 0.0, 1.0);
    if (k > 0.0) {
      const float e = 0.006;
      vec3 h = ripplesAt(p, e);
      g += k * (h.yz - h.x) / e;
      crest = k * h.x / 0.0042;
    }
  }
  N = normalize(vec3(-g.x, 1.0, -g.y));
  alb = SANDC * (0.88 + 0.24 * vnoise(p * 0.9)) * (1.06 - 0.14 * crest);
  if (fine > 0.0) alb *= mix(1.0, 0.90 + 0.20 * n3(P3 * 13.0), fine);
  if (earth < 0.985 && px < 0.03 && !LUNA && snow0 < 0.9) {
    if (fine > 0.0) {
      float a;
      vec3 b = n3Steps(P3 * 55.0, (P3 + 0.004) * 55.0, a);
      N += 0.35 * fine * (1.0 - 0.6 * wet) * (a - vec3(b.x, a, b.z));
    }
    sandGrains(P3, V, normalize(N), wet, alb, N, open, glint);
  }
  float up_ = s.x - PL.sea, snow = snowHere(up_);
  if (!LUNA) {
    vec4 c = PL.clime;
    soilLate = climeTint(made, up_, c);
    petalsOn = c.z;
  }
  if (snow > 0.0) {
    float h1 = grain > 0.0 ? hash3(ivec2(floor(p / 0.0022)), 1).z : 0.5;
    alb = mix(alb, SNOWC * 1.18 * (0.97 + 0.05 * h1 * grain), snow);
    vec2 w = s.yz + driftSlope(p) * smoothstep(0.7, 0.2, length(s.yz));
    if (fine > 0.0) w += 0.10 * fine * (vec2(vnoise(p * 90.0), vnoise(p * 90.0 + 50.0)) - 0.5);
    N = normalize(mix(N, normalize(vec3(-w.x, 1.0, -w.y)), snow));
    glint *= 1.0 - snow;
    gloss *= 1.0 - snow;
  }
  // leaves that hide all the ground: no need to know what lies under them
  if (earth > 0.015 || px < 0.012 && snow < 0.5 && !LUNA) {
    gritSun = S;
    gritDark = oneGround && darkGround(p);
    leafFall = 0.0;
    if (!LUNA && up_ > 5.0 && PL.alt < 4000.0) { leafFall = 0.92 * smoothstep(0.04, 0.16, woodsHere(up_)) * (1.0 - eClime.x); }
    float much = leafFall * (made.x + 0.10 * made.z);
    if (much < 0.55) soilLook(P3, V, N0, made, wet, alb, N, open, between, gloss);
    else {
      N = N0;
      gloss = 0.0;
    }
    if (much > 0.0) {
      leafLitter(p, V, S, much, alb, N, open);
      between = mix(between, 1.0, smoothstep(0.10, 0.55, much));
    }
  }
  alb *= mix(soilLate, vec3(1.0), snow);
  if (petalsOn > 0.2 && snow < 0.5 && px < 0.05) fallenPetals(p, s.x, alb, N);
  look = Look(alb, N, open, between, gloss, glint);
  haveLook = true;
}

vec3 sandLit(vec2 p, vec4 s, float depth, vec3 V) {  // s: from sandAt(); depth: water over this point
  // the broken edge of a hole: thick ice, blue
  if (icy(s.x)) {
    vec3 sunC, amb, S = pc.g.sun;
    lightAt(p, depth, sunC, amb);
    vec2 l = landLight(p);
    float vis = sunVisibleOn(p, s.x, -1, true) * l.x, cut = smoothstep(0.02, 0.10, PL.sea + ICE - s.x);
    vec3 c = iceCol(p, V, normalize(vec3(-s.y, 1.0, -s.z)), S, sunC, vis, amb * l.y, eIce, SANDC * 0.5);
    c = mix(c, vec3(0.34, 0.58, 0.68) / PI * (sunC * vis * 0.6 + amb), cut);
    float heap = smoothstep(0.004, 0.018, s.x - PL.sea - ICE);
    if (heap > 0.0) {
      float a = n3(vec3(p.x, s.x, p.y) * 60.0), b = n3(vec3(p.x, s.x, p.y) * 170.0);
      c = mix(c,
              snowCol(mix(vec3(0.50, 0.68, 0.76), SNOWC * 1.15, smoothstep(0.35, 0.6, a)),
                      normalize(vec3(-s.y + 0.8 * (a - 0.5), 1.0, -s.z + 0.8 * (b - 0.5))), V, S, p, sunC, vis, amb * l.y),
              heap);
      iceClear *= 1.0 - heap;
    }
    return c;
  }
  float up0 = s.x - PL.sea, wet = max(s.w, mix(0.80, 0.40, smoothstep(2.0, 6.0, up0)) * pc.g.weather.z * (1.0 - snowHere(up0))),
        grain = clamp(1.5 - px * 260.0, 0.0, 1.0), fine = clamp(1.5 - px * 60.0, 0.0, 1.0),
        dry = 1.0 - smoothstep(0.05, 0.45, wet);
  vec2 g = s.yz;
  vec3 made = madeOf(p);
  float earth = made.x + made.y + made.z;
  dry *= max(0.0, 1.0 - 1.6 * earth);
  vec3 S = pc.g.sun, N, alb;
  float open = 1.0, between = 1.0, gloss = 0.0, glint = 0.0, up_ = s.x - PL.sea, snow = snowHere(up_);
  bool mirror = depth < 0.004 && wet > 0.6;  // freshly wet sand, unless it is earth
  // small clumps
  vec3 h2 = fine > 0.0 && (mirror || !haveLook) ? hash3(ivec2(floor(p / 0.006)), 2) : vec3(0.5);
  if (haveLook) {
    alb = look.alb;
    N = look.N;
    open = look.open;
    between = look.between;
    gloss = look.gloss;
    glint = look.glint;
  }
  // seen in a mirror or through a drop: plain
  else {
    alb = mix(flatColour(made) * (0.80 + 0.40 * vnoise(p * 6.0)) * mix(1.0, 0.8 + 0.4 * h2.z, fine), SNOWC, snow);
    N = normalize(vec3(-g.x, 1.0, -g.y) + vec3(h2.x - 0.5, 0.0, h2.y - 0.5) * 0.4 * fine);
  }
  float rock = 0.0;
  if (PL.falls.x > 0) {
    vec3 dl = stepAt(p);
    int fi;
    vec2 uv;
    if (fallHere(dl, fi, uv)) {
      rock = fallRock(uv, dl) * smoothstep(0.9, 0.5, abs(fallBend(uv.x, uv.y)) < 2.0 && uv.x < -0.5 ? 0.5 : 0.0);
      if (inWin(p)) rock *= smoothstep(0.05, 0.01, s.x - bil(pc.g.M[pc.s], p).w);
      if (rock > 0.0) {
        bedrock(vec3(p.x, s.x - PL.sea, p.y), rock, wet, alb, N);
        earth = max(earth, rock);
      }
    }
  }
  if (!LUNA && up_ > 8.0 && PL.alt < 4000.0) {
    float r = cragHere(p, s.x);
    if (r > 0.0) {
      float lie = snow * smoothstep(0.35, 0.75, N.y + 0.5 * (vnoise(p * 1.1) - 0.5));
      vec3 was = alb, n0 = N;
      N = normalize(mix(N, normalize(vec3(-s.y, 1.0, -s.z)), r));
      open = mix(open, 1.0, r);
      vec3 c, Nr = normalize(vec3(-s.y, 1.0, -s.z));
      // of strataAt only this is wanted
      float o, sb = seen(O_BROAD, footG);
      eBroad = sb > 0.0 ? planetNoise(O_BROAD, eDl).x * sb : 0.0;
      rockFace(eDl, normalize(PL.N + eDl), up_, footG, Nr, c, o);
      float fine_ = clamp(1.6 - px * 16.0, 0.0, 1.0);
      if (fine_ > 0.0) {
        vec3 x = vec3(p.x, 1.5 * up_, p.y);
        float i1, e1, f2 = clamp(1.5 - px * 60.0, 0.0, 1.0);
        vec4 m1 = blocks(ivec3(0), x / 0.36, 0x51u, i1, e1), m2 = f2 > 0.0 ? latNoise(ivec3(0), x / 0.07, 1.0, 0x52u) : vec4(0.0),
             m3 = latNoise(ivec3(0), x / 0.8, 1.0, 0x53u);
        vec3 gm = 0.22 * m1.yzw + 0.12 * f2 * m2.yzw + 0.10 * m3.yzw;
        Nr = normalize(Nr - fine_ * (gm - Nr * dot(Nr, gm)));
        // hand-sized breaks and grains, close up
        float h1 = grain > 0.0 ? hash3(ivec2(floor(p / 0.0022)), 1).z : 0.5;
        c *= 1.0 + fine_ * (0.24 * (i1 - 0.5) + 0.14 * f2 * m2.x + 0.12 * m3.x) + 0.35 * grain * (h1 - 0.5);
        o *= 1.0 - 0.40 * fine_ * smoothstep(0.25, 0.0, m1.x) * max(e1, 0.0) * 2.0;
      }
      if (px < 0.05) {
        vec3 x = vec3(p.x, up_, p.y);
        float want = mossWant(x, Nr.y, 0.8 * mossDamp(p, up_));
        if (want > 0.01) {
          gritSun = pc.g.sun;
          Moss g_ = mossAt(x, V, Nr, want, wet);
          g_.cover *= smoothstep(0.05, 0.03, px);
          c = mix(c, g_.alb, g_.cover);
          Nr = normalize(mix(Nr, g_.n, g_.cover));
          o = mix(o, g_.open * (0.5 + 0.5 * g_.sun), g_.cover);
        }
      }
      alb = mix(alb, c, r);
      N = normalize(mix(N, Nr, r));
      open = mix(open, o, r);
      alb = mix(alb, was, 0.85 * lie);
      N = normalize(mix(N, n0, 0.6 * lie));
      earth = max(earth, r);
      rock = max(rock, r);
      between = mix(between, 1.0, r);
      gloss *= 1.0 - r;
    }
  }

  vec4 cut = vec4(0.0);
  if (pc.g.powN.w > 0.5 && px < 0.03 && inWin(p)) {
    cut = groundCut(p);
    if (cut.z > 1e-5 || cut.w > 1e-3) {
      float k = smoothstep(0.03, 0.012, px), in_ = smoothstep(0.0, 0.008, cut.z) * k;
      N = normalize(N + vec3(cut.x, 0.0, cut.y) * 1.6 * k);
      alb *= 1.0 - 0.62 * in_;
      open *= 1.0 - 0.45 * in_;
      wet *= 1.0 - in_;
    }
  }
  if (!LUNA && up_ > 10.0 && up_ < 70.0 && PL.alt < 4000.0) {
    Farm f = farmOf(eDl, eClime, eO[5] + 0.5 * eO[6], eHere.m, length(chartSlope(eHere.mg)));
    if (f.in_ > 0.0) {
      vec3 at = vec3(p.x, s.x, p.y);
      float near_ = f.crop == 3 ? 1.0 : smoothstep(0.45, 0.95, distance(at, pc.g.cam) / max(pc.g.opt[5].x, 4.0)),
            k = smoothstep(0.40, 0.60, f.in_ * (1.0 - eHere.near)) * near_ * smoothstep(0.4, 1.2, f.edge) *
                (1.0 - smoothstep(0.02, 0.10, inWin(p) ? abs(s.x - bil(pc.g.M[pc.s], p).w) : 0.0));
      if (k > 0.0) alb = mix(alb, cropAlb(f, px) * (0.75 + 0.5 * vnoise(p * 9.0)), k);
    }
  }
  if (LUNA) {
    alb = moonColour(0.0) * dot(alb, vec3(0.3, 0.6, 0.1)) / 0.49;
  } else if (pc.g.wind.z > 8.0 && dry > 0.0) {  // loose sand blown along the ground in long thin veils
    vec2 d = pc.g.wind.xy, q = vec2(dot(p, d) - 1.1 * pc.g.wind.w, dot(p, vec2(-d.y, d.x)));
    float v = vnoise(vec2(q.x * 0.22, q.y * 1.7 + 0.8 * vnoise(q * 0.3))) * 0.65 + vnoise(vec2(q.x * 0.9, q.y * 7.0)) * 0.35;
    alb = mix(alb, vec3(0.72, 0.60, 0.43), 0.55 * dry * smoothstep(0.50, 0.80, v) * smoothstep(8.0, 16.0, pc.g.wind.z));
  }
  // water between the grains traps light: wet sand is darker
  alb = mix(alb, alb * alb * vec3(0.95, 0.92, 0.86) + alb * 0.10, smoothstep(0.1, 0.8, wet));
  vec3 coals = vec3(0.0);
  {
    vec2 f = scorch(p);
    if (f.y > 0.01) {
      coals = scorched(p, f, alb);
      gloss = glint = 0.0;
    }
  }
  float sun = max(dot(N, S), 0.0), seenSun = 0.0;
  if (sun > 0.0 || snow > 0.0 && dot(N, S) > -0.22) seenSun = sunVisibleOn(p, s.x, -1, true);
  sun *= seenSun;
  sun *= mix(1.0, open, 0.35) * between;
  if (LUNA) sun *= dustShine(dot(N, S), dot(N, V), dot(S, V));
  if (inWin(p) && px < 0.06) {
    // less sky under something that lies close above: the four cells round this point, blended
    vec2 q = p / DX - 0.5;
    ivec2 i = ivec2(floor(q));
    vec2 t = q - vec2(i);
    float o = 0.0;
    for (int k = 0; k < 4; k++) {
      ivec2 d = ivec2(k & 1, k >> 1);
      float top, bottom, w = (d.x == 1 ? t.x : 1.0 - t.x) * (d.y == 1 ? t.y : 1.0 - t.y);
      int id = bodyAt(idx(i + d), top, bottom);
      o += w * (id >= 0 ? clamp(0.25 + 5.0 * (bottom - s.x), 0.25, 1.0) : 1.0);
    }
    open *= o;
  }
  packSeen(N, seenSun, 0.0);
  // less sky in a valley
  vec3 sunC, amb;
  lightAt(p, depth, sunC, amb);
  amb *= mix(1.0, skySide(N, S), rock);
  vec3 col = alb / PI *
                 (sunC * sun + amb * (0.55 + 0.45 * N.y) * open * landLight(p).y +
                  bounceOn(N.y, sunC * max(S.y, 0.0), amb) * open + fireLit(vec3(p.x, s.x, p.y), N)) +
             hotColour(cut.w) + coals;
  if (snow > 0.0)
    col = mix(col,
              snowCol(alb, N, V, S, p, sunC, seenSun, amb * open * landLight(p).y) +
                  SNOWC / PI * fireLit(vec3(p.x, s.x, p.y), N) + hotColour(cut.w),
              snow * (1.0 - rock) * (1.0 - smoothstep(0.1, 0.6, earth)));
  if (depth < 0.004 && (gloss > 0.0 || glint > 0.0)) {
    vec3 H = normalize(S + V);
    float hn = max(dot(N, H), 0.0), F = 0.04 + 0.96 * raised(1.0 - max(dot(N, V), 0.0), 5.0);
    col += sunC * sun *
               (gloss * mix(0.05, 0.55, wet) * raised(hn, mix(14.0, 70.0, wet)) +
                glint * (1.0 - 0.7 * wet) * 0.9 * raised(hn, 24.0)) +
           amb * F * gloss * wet * 0.35 * open;
  }
  if (depth < 0.004 && wet > 0.6 && earth < 0.9) {  // freshly wet sand mirrors the sky
    float sh = smoothstep(0.72, 0.99, wet);
    vec3 M = normalize(vec3(-s.y, 1.0, -s.z) + vec3(h2.x - 0.5, 0, h2.y - 0.5) * 0.05 * fine), R = reflect(-V, M);
    R.y = abs(R.y);
    col = mix(col, skyR(R), (0.02 + 0.6 * raised(1.0 - max(dot(M, V), 0.0), 5.0)) * (sh = sh * (1.0 - earth)) * open);
    col += sunlight() * raised(max(dot(normalize(S + V), M), 0.0), 260.0) * 0.2 * sh;
  }
  return col;
}

// which mesh the pixel is on (body.vert, vM), its normal in the body's frame and the two numbers that came with it. 0: only the
// plain shape is known
int propOn = 0;
vec3 propN;
vec2 propT;

#include "wood.glsl"

// the ground as one sees it in a ball of water: its colour and its light, without the grains
vec3 plainGround(vec2 p, vec4 s) {
  float up = s.x - PL.sea, snow = snowHere(up);
  vec3 m = bil(pc.g.M[pc.s], p).xyz, N = normalize(vec3(-s.y, 1.0, -s.z)),
       alb = mix(flatColour(m) * climeTint(m, up, PL.clime) * (0.72 + 0.35 * vnoise(p * 6.0) + 0.25 * vnoise(p * 70.0)), SNOWC,
                 snow);
  if (LUNA) alb = vec3(0.45 * dot(alb, vec3(0.3, 0.6, 0.1)));
  alb = mix(alb, alb * alb * vec3(0.95, 0.92, 0.86) + alb * 0.10, smoothstep(0.1, 0.8, s.w));
  float sun = max(dot(N, pc.g.sun), 0.0);
  if (sun > 0.0) sun *= sunVisibleOn(p, s.x, -1, true);
  packLit(N, sun);
  return alb / PI * (sunlight() * sun + ambient() * (0.55 + 0.45 * N.y) * landLight(p).y);
}

#include "things.glsl"
#include "thinglook.glsl"

// a bucket or cup, and what is in it: the sun gets in only through the mouth, and the sky less the deeper you look
vec3 binLit(Body b, int id, vec3 x, vec3 y, vec3 P, vec3 V, vec3 N, mat3 R, vec3 soilA, vec3 soilN, float depth, Finish o) {
  bool filling = propOn == 5, in_ = filling || propOn == 1 && propT.x > 0.5 && propT.x < 1.5;
  vec3 S = pc.g.sun, s = S * R, alb = o.alb;
  float metal = o.metal, shine = o.shine, inside = 1.0;
  if (in_) {
    float t = (b.r.y - y.y) / max(s.y, 1e-3);
    vec2 m = y.xz + s.xz * max(t, 0.0);
    inside = s.y > 0.0 ? 1.0 - smoothstep(0.88, 0.98, length(m) / b.r.x) : 0.0;
  }
  float deep = in_ ? clamp((b.r.y - y.y) / (2.0 * b.r.y), 0.0, 1.0) : 0.0;
  if (filling) {
    vec4 is = pc.g.RK.d[id * 12];
    float full = pc.g.RK.d[id * 12 + 1].x;
    N = normalize(R * propN);
    if (dot(N, V) < 0.0) N = -N;
    if (is.w > 0.6) {  // water: the sky in it, and the bottom of the bucket through it
      vec3 w = normalize(
               N + R * vec3(vnoise(y.xz * 60.0 + pc.g.time * 1.3) - 0.5, 0.0, vnoise(y.xz * 60.0 + 9.0 - pc.g.time * 1.1) - 0.5) *
                       0.05),
           M = reflect(-V, w);
      float F = 0.02 + 0.98 * raised(1.0 - max(dot(w, V), 0.0), 5.0);
      vec3 base = mix(b.type == BUCKET ? vec3(0.30, 0.31, 0.32) : vec3(0.62, 0.64, 0.62), flatColour(is.xyz),
                      clamp((1.0 - is.w) * 8.0, 0.0, 1.0)) *
                  exp(-ABSORB * 4.0 * b.r.y * full);
      base = mix(base * 0.55, vec3(0.10, 0.27, 0.30), 0.45 * min(1.0, 3.0 * full));
      return mix(base / PI * (sunlight() * max(S.y, 0.0) * inside * 0.8 + ambient() * mix(1.0, 0.5, deep)),
                 skyR(vec3(M.x, abs(M.y), M.z)) * mix(1.0, 0.4, deep), F) +
             sunlight() * inside * raised(max(dot(normalize(S + V), w), 0.0), 400.0) * 3.0;
    }
    alb = mix(soilA, soilA * soilA + soilA * 0.10, smoothstep(0.02, 0.3, is.w));
    N = soilN;
    metal = shine = 0.0;
  }
  vec3 sunC = sunlight() * inside, amb = ambient() * mix(1.0, 0.30, deep);
  float sun = max(dot(N, S), 0.0);
  if (sun > 0.0 && inside > 0.0) sun *= sunVisible(P.xz + N.xz * 0.02, P.y + 0.01, id);
  packLit(N, sun);
  if (depth > 0.0) {
    sunC *= exp(-ABSORB * depth);
    amb *= exp(-0.35 * depth);
  }
  vec3 bounce = flatColour(madeOf(P.xz)) * (sunlight() * max(S.y, 0.0) + ambient()) * 0.22, M = reflect(-V, N),
       sky = skyR(vec3(M.x, abs(M.y), M.z));
  float glance = raised(1.0 - max(dot(N, V), 0.0), 5.0), glint = max(dot(normalize(S + V), N), 0.0), lit = min(sun * 4.0, 1.0);
  vec3 blaze = fireLit(P, N) * (1.0 - 0.6 * deep);
  vec3 col = alb / PI * (sunC * sun + amb * (0.55 + 0.45 * N.y) + bounce * (0.5 - 0.5 * N.y) * (in_ ? 0.3 : 1.0) + blaze);
  // zinc: dull metal
  if (metal > 0.0) {
    vec3 F = alb + (1.0 - alb) * 0.5 * glance,
         // What stands round it, blurred as rough zinc blurs it, and so without much colour of its own: the ground, a dark band
         // where the land meets the sky, the sky, and all of it brighter on the side of the sun
        env = mix(mix(bounce, vec3(dot(bounce, vec3(0.33))), 0.75) * 0.95 + amb / PI * 0.12,
                  mix(sky, vec3(dot(sky, vec3(0.3, 0.6, 0.1))), 0.72), smoothstep(-0.45, 0.60, M.y)) *
              (1.0 - 0.40 * exp(-square((M.y - 0.02) / 0.16))) * (in_ ? mix(0.80, 0.16, deep) : 1.0) *
              (0.42 + 1.05 * raised(0.5 + 0.5 * dot(normalize(M.xz + 1e-4), normalize(S.xz + 1e-4)), 2.2));
    // a sharp glint on a broad one, as on metal that is smooth but not polished
    col = mix(col,
              col * 0.16 + (env + 0.30 * blaze) * F + sunC * F * (0.16 * raised(glint, 9.0) + 1.3 * raised(glint, 60.0)) * lit,
              metal);
  }
  return col + (sky * (0.04 + 0.9 * glance) * (1.0 - deep) + sunC * raised(glint, 80.0) * 0.6 * lit) * shine;
}

// light on a body. x: the point in its own frame, divided by its half sizes; P: the same point in the world; depth: water over it
vec3 bodyLit(Body b, int id, vec3 x, vec3 P, vec3 V, float depth) {
  mat3 R = rot(b.q);
  vec3 N = normalize(R * (gauge(b, x).xyz / b.r)), S = pc.g.sun, y = x * b.r, alb;
  float metal = 0.0, shine = 0.03, fine = clamp(1.5 - px * 150.0, 0.0, 1.0);
  // earth that is held, carried, kept in something or lies on it
  vec3 soilA = SANDC, soilN = propOn == 0 ? N : normalize(R * propN), soil0 = soilN;
  {
    int soil = propOn == 2 ? 1 : isBin(b.type) ? (propOn == 5 ? 2 : 0) : b.type == CLUMP && clumpOf(id).w <= 0.5 ? 3 : 0;
    vec4 lies = vec4(0.0);
    if (soil == 0 && isShelf(b.type) && id < NB && inWin(P.xz)) {
      lies = bil(pc.g.TP[0], P.xz);
      if (lies.x > 1e-5 && N.y > -0.45) soil = 4;
    }
    if (soil > 0) {
      if (soil == 4) soil0 = soilN = N;
      vec3 m = soil == 1 ? pc.g.paint.xyz : soil == 4 ? lies.yzw : pc.g.RK.d[id * 12].xyz;
      if (SOIL_PIECES) {
        float open;
        soilOn(soil == 4 ? mat3(1.0) : R, soil == 4 ? P : y + b.seed * vec3(0.37, 0.11, 0.23), V, m,
               soil == 1   ? pc.g.tool.z
               : soil == 2 ? smoothstep(0.02, 0.3, pc.g.RK.d[id * 12].w)
                           : b.wet,
               soilA, soilN, open);
        soilA *= 0.45 + 0.55 * open;
      } else soilA = flatColour(m);
    }
  }
  if (b.type == ROCK && iceBody(id)) {
    float a1 = 1e-6, a2 = 0.0;
    vec3 n1 = vec3(0, 1, 0);
    for (int k = 0; k < 12; k++) {
      vec3 f = pc.g.RK.d[id * 12 + k].xyz;
      float t = dot(x, f);
      if (t > a1) {
        a2 = a1;
        a1 = t;
        n1 = f;
      } else a2 = max(a2, t);
    }
    n1 = normalize(n1 / b.r);
    vec3 sunC, amb;
    lightAt(P.xz, depth, sunC, amb);
    return iceSlab(x, y, b.r, n1, smoothstep(0.955, 0.995, a2 / a1), normalize(R * n1), V, S, sunC, sunVisible(P.xz, P.y, id),
                   amb, b.seed);
  }
  if (b.type == ROCK) {
    if (propOn == 3) N = normalize(R * propN);
    vec3 h = hash3(ivec2(int(b.seed), 5), 6), o = y + h * 17.0;
    int kind = stoneOf(b.seed);
    float size = raised(b.r.x * b.r.y * b.r.z, 1.0 / 3.0), mid = clamp(1.6 - px * 22.0, 0.0, 1.0),
          near_ = clamp(1.6 - px * 70.0, 0.0, 1.0);
    float stand = length(y) * (1.0 - 1.0 / max(gauge(b, x).w, 0.2)) / size, hollow = smoothstep(0.02, -0.17, stand), clean = 0.0;
    // how far the surface stands out of the plain shape or lies in a hollow
    if (isFresh(b.seed)) {
      vec3 old = vec3(pc.g.RK.d[id * 12 + 1].w, pc.g.RK.d[id * 12 + 2].w, pc.g.RK.d[id * 12 + 3].w);
      clean = 1.0 - smoothstep(0.60, 0.66, dot(normalize(y), old) + 0.22 * (n3(o * 7.0) - 0.5));
      hollow *= 1.0 - clean;
    }
    // dent: which way the skin slopes, downhill
    float broad = n3(o * 2.6 / max(size, 0.12)), blot = n3(o * 9.0), pits = n3(o * 38.0), grit = fine > 0.0 ? n3(o * 130.0) : 0.5,
          hole = 0.0;
    vec3 dent = vec3(0.0);
    if (kind == LIMESTONE) {  // pale, full of holes, the old skin gone grey, clean where it broke
      alb = mix(vec3(0.345, 0.300, 0.230), vec3(0.440, 0.400, 0.325), h.y);
      alb = mix(alb, vec3(0.190, 0.180, 0.158), 0.75 * smoothstep(0.42, 0.66, 0.6 * broad + 0.4 * blot + 0.16 * N.y));
      vec4 p1 = mid > 0.0 ? pitsAt(o / 0.065 + 0.9 * vec3(blot, broad, pits), 0.80 * smoothstep(0.25, 0.60, broad + 0.25))
                          : vec4(0.0),
           p2 = near_ > 0.0 ? pitsAt(o / 0.028 + 0.6 * vec3(pits, blot, broad), 0.80 * smoothstep(0.20, 0.60, blot + 0.1))
                            : vec4(0.0);
      dent = -(0.55 * mid * p1.xyz + 0.45 * near_ * p2.xyz);
      hole = min(1.0, 1.25 * max(mid * p1.w, 0.9 * near_ * p2.w));
    } else if (kind == SANDSTONE) {  // thin beds, each its own colour, the soft ones worn back
      vec3 ax = bedAxis(b.seed);
      float at = dot(o, ax) + 0.030 * n3(o * 4.0) + 0.006 * blot, k1 = at / 0.055, k2 = at / 0.0135;
      vec3 e1 = hash3(ivec2(int(floor(k1)), 78), 5), e2 = hash3(ivec2(int(floor(k1)) + 1, 78), 5);
      e1 = mix(e1, e2, smoothstep(0.75, 1.0, fract(k1)));
      float thinBed = hash3(ivec2(int(floor(k2)), 79), 5).x, soft = smoothstep(0.55, 0.85, e1.y);
      alb = mix(vec3(0.440, 0.325, 0.205), vec3(0.530, 0.430, 0.295), e1.x);
      alb = mix(alb, vec3(0.335, 0.190, 0.105), 0.75 * smoothstep(0.70, 0.95, e1.z));
      alb *= mix(1.0, 0.82 + 0.36 * thinBed, near_) * (0.82 + 0.28 * broad);
      hole = 0.55 * soft * mid;
      float f1 = fract(k1), f2 = fract(k2);
      dent = ax * ((smoothstep(0.75, 0.9, f1) * smoothstep(1.0, 0.9, f1) * (e2.y - 0.5) * 1.6) * mid +
                   (thinBed - 0.5) * 0.8 * near_ * smoothstep(0.5, 0.8, f2));
    } else {
      // basalt: dark and dense, cut by a few straight cracks, brown where it rusts
      alb = mix(vec3(0.078, 0.080, 0.084), vec3(0.165, 0.160, 0.150), 0.5 * h.y + 0.5 * broad);
      vec3 u, e;
      float edge = cellsAt(o / (0.30 * max(size, 0.15)) + 0.35 * blot, u, e),
            line = smoothstep(max(0.035, px * 4.0 / max(size, 0.15)), 0.0, edge) *
                   smoothstep(0.50, 0.62, n3(o * 3.1 / max(size, 0.15) + 17.0));
      alb *= 0.94 + 0.12 * e.x;
      hole = line * mid;
      alb = mix(alb, vec3(0.170, 0.105, 0.060), 0.55 * smoothstep(0.56, 0.78, 0.6 * n3(o * 5.0 + 3.0) + 0.4 * blot));
      vec4 p2 = near_ > 0.0 ? pitsAt(o / 0.016, 0.28) : vec4(0.0);
      dent = -0.30 * near_ * p2.xyz + (e - 0.5) * 0.14 * mid;
      hole = max(hole, 0.6 * near_ * p2.w);
    }
    if (clean > 0.0) {
      // where it has just split: the stone's own colour, no holes, no grey skin, bright chips and bruises along the edges
      vec3 c;
      float vein = smoothstep(0.035, 0.0, abs(n3(o * 5.5 + 3.0) - 0.5)) * smoothstep(0.45, 0.65, broad);
      if (kind == LIMESTONE) c = mix(vec3(0.470, 0.425, 0.340), vec3(0.560, 0.530, 0.455), 0.5 * h.y + 0.5 * blot) + 0.10 * vein;
      else if (kind == SANDSTONE) c = mix(alb, vec3(0.560, 0.395, 0.240), 0.45) * 1.10;
      else c = mix(vec3(0.070, 0.073, 0.080), vec3(0.120, 0.122, 0.125), 0.6 * blot + 0.4 * h.y) + 0.22 * vein;
      float a1 = 1e-6, a2 = 0.0;
      for (int k = 0; k < 12; k++) {
        float t = dot(x, pc.g.RK.d[id * 12 + k].xyz);
        if (t > a1) {
          a2 = a1;
          a1 = t;
        } else a2 = max(a2, t);
      }
      float edge = smoothstep(0.93, 0.99, a2 / a1);
      c *= 1.0 + 0.35 * edge * smoothstep(0.35, 0.7, pits);
      alb = mix(alb, c, clean);
      hole *= 1.0 - clean;
      dent *= 1.0 - 0.85 * clean;
    }
    alb *= (0.84 + 0.16 * broad + 0.16 * blot * mid) * (1.0 - 0.62 * clamp(hole, 0.0, 1.0)) * (1.0 - 0.45 * hollow);
    if (fine > 0.0) {  // single grains
      vec3 g = vec3(pcg(uvec3(ivec3(floor(o / 0.0045)))) >> 8u) / 16777216.0,
           g2 = vec3(pcg(uvec3(ivec3(floor(o / 0.0022)) + 771)) >> 8u) / 16777216.0;
      float k = kind == BASALT ? 0.9 : 0.45;
      alb *= mix(1.0, g.x < 0.10 ? 0.55 : g.x > 0.92 ? 1.6 : 0.88 + 0.24 * g.y, k * fine);
      alb *= mix(1.0, g2.x < 0.10 ? 0.65 : g2.x > 0.92 ? 1.35 : 1.0, k * fine);
    }
    if (mid > 0.0) {  // the rough skin: slope of the noise, from three more looks at it
      const float e = 0.006;
      float hh = 0.65 * n3(o * 21.0) + 0.35 * pits;
      vec3 gr = vec3(0.65 * n3((o + vec3(e, 0, 0)) * 21.0) + 0.35 * n3((o + vec3(e, 0, 0)) * 38.0),
                     0.65 * n3((o + vec3(0, e, 0)) * 21.0) + 0.35 * n3((o + vec3(0, e, 0)) * 38.0),
                     0.65 * n3((o + vec3(0, 0, e)) * 21.0) + 0.35 * n3((o + vec3(0, 0, e)) * 38.0)) -
                hh;
      vec3 f = vec3(grit, fine > 0.0 ? n3(o * 130.0 + 31.0) : 0.5, fine > 0.0 ? n3(o * 130.0 + 67.0) : 0.5) - 0.5;
      N = normalize(N - R * (gr * (0.014 / e) * mid * (1.0 - 0.55 * clean) + f * 0.35 * fine + dent));
    }
    {  // lichen above the spray, a dark band of weed where the sea comes and goes
      float up = P.y - PL.sea,
            li = smoothstep(0.66, 0.74,
                            0.62 * n3(o * 13.0 + 40.0) + 0.38 * n3(o * 4.0 + 11.0) + 0.22 * (pits - 0.5) + 0.06 * N.y) *
                 smoothstep(1.3, 2.6, up + broad) * smoothstep(0.10, 0.30, size) * mid * (1.0 - clean);
      alb = mix(alb, (n3(o * 3.1 + 80.0) > 0.72 ? vec3(0.38, 0.235, 0.075) : vec3(0.33, 0.335, 0.265)) * (0.75 + 0.5 * pits),
                0.6 * li);
      alb = mix(alb, alb * vec3(0.40, 0.46, 0.34),
                0.75 * smoothstep(0.50, 0.10, up + 0.35 * (broad - 0.5)) * smoothstep(-1.5, -0.2, up));
      // snow on its back
      if (!LUNA && PL.clime.w > 0.3 && inWinBy(P.xz, 0.0, 0.0)) {
        float lies = smoothstep(0.50, 0.72, N.y + 0.35 * (broad - 0.5) + 0.2 * (blot - 0.5)) * smoothstep(0.3, 0.6, PL.clime.w) *
                     (1.0 - clean) * step(0.2, size);
        alb = mix(alb, SNOWC * 1.15, lies);
      }
      if (size > 0.10 && px < 0.08) {  // moss, in the stone's own frame, so it turns with it
        float damp = mossDamp(P.xz, up) * (1.0 - clean) * smoothstep(0.10, 0.22, size);
        vec3 ln = soil0 * R;
        if (damp > 0.0) {
          gritSun = pc.g.sun * R;
          Moss g = mossAt(o, V * R, ln, mossWant(o, ln.y, damp), b.wet);
          alb = mix(alb, g.alb * (0.45 + 0.55 * g.open) * (0.50 + 0.50 * g.sun), g.cover);
          N = normalize(mix(N, R * g.n, g.cover));
        }
      }
    }
    shine = 0.03;
  } else if (b.type == LOG) {  // a piece of a palm: bark round it, fibres where it was cut
    bool drift = pc.g.RK.d[id * 12 + 1].w > 9.0;
    float u = propT.x, s = propT.y, bare = 0.0;
    vec3 n = N;
    if (propOn == 6) {
      bare = length(propN) - 1.0;
      N = n = normalize(R * propN);
    } else {
      u = bearing(y.z, y.y) / 6.2832 + 0.5;
      s = y.x;
      bare = step(0.97, abs(x.x));
    }
    float open = 1.0;
    if (drift) driftLook(n, V, R[0], u, s, pc.g.RK.d[id * 12 + 1].x, alb, N, open);
    else barkLook(n, V, R[0], u, s, pc.g.RK.d[id * 12 + 1].x, alb, N, open);
    alb *= (0.6 + 0.4 * open) * (0.55 + 0.45 * reliefSun);
    bare = smoothstep(0.25, 0.75, bare);
    if (bare > 0.0) {
      alb = mix(alb,
                drift ? ringWood(y, smoothstep(0.4, 0.9, abs(dot(n, R[0]))))
                      : woodLook(y, smoothstep(0.4, 0.9, abs(dot(n, R[0]))), b.r.y),
                bare);
      N = normalize(mix(N, n, bare));
    }
    shine = 0.02;
  } else if (b.type == DISC) {
    float r = length(x.xz), aa = max(0.012, px / b.r.x);
    float stripe = 1.0 - smoothstep(0.024, 0.024 + aa, abs(r - 0.72));
    float dash = smoothstep(0.78, 0.78 + aa, r) * (1.0 - smoothstep(0.91, 0.91 + aa, r)) * smoothstep(0.33, 0.33 + aa * 3.0, x.x);
    alb = mix(vec3(0.91, 0.15, 0.024), vec3(0.92, 0.89, 0.65), max(stripe, dash));
    alb *= mix(0.61, 1.0, smoothstep(-0.7, 0.2, x.y));
    shine = 0.19;
  } else if (b.type == BALL) {
    float a = bearing(x.z, x.x) / (2.0 * PI) * 6.0;
    int k = int(floor(a + 6.0)) % 6;
    alb = k % 2 == 0 ? vec3(0.85, 0.85, 0.82)
          : k == 1   ? vec3(0.80, 0.06, 0.05)
          : k == 3   ? vec3(0.05, 0.22, 0.65)
                     : vec3(0.90, 0.62, 0.04);
    if (abs(x.y) > 0.94) alb = vec3(0.85, 0.85, 0.82);
    shine = 0.05;
  } else if (propOn == 2) {
    N = soilN;
    alb = soilA;
    alb = mix(alb, alb * alb + alb * 0.10, smoothstep(0.1, 0.8, pc.g.tool.z));
    shine = 0.0;
  } else if (isThing(b.type)) {
    bool mesh = propOn == 1;
    Finish o = thingLook(b, x, y, mesh ? propN : normalize(gauge(b, x).xyz / b.r), mesh ? propT.x : -1.0);
    // sheets are seen from both sides
    alb = o.alb;
    N = normalize(R * o.n);
    metal = o.metal;
    shine = o.shine;
    if (mesh && b.type != CRATE && dot(N, V) < -0.2) N = -N;
    if (b.type == SHOVEL) {
      float on = smoothstep(-0.24, -0.42, x.x) * clamp(b.seed, 0.0, 1.0);
      if (on > 0.0) {
        // sand that stuck to the blade (seed: how much): single grains, thickest at the edge and in the hollow
        vec2 q = y.xz + y.y * vec2(0.7, 0.9);
        float inside = smoothstep(-0.1, 0.5, (propOn == 1 ? propN.y : x.y)),
              patchy = vnoise(q * 38.0) * 0.65 + vnoise(q * 120.0 + 7.0) * 0.35;
        on *= mix(0.30, 1.0, inside) * (0.10 + 0.95 * smoothstep(0.30, 0.72, patchy) + 0.5 * smoothstep(-0.78, -0.97, x.x));
        on = min(on, 0.95);
        const float SIZE[3] = float[](0.0026, 0.0015, 0.0008);
        const float MANY[3] = float[](0.55, 0.75, 0.9);
        float damp = b.wet;
        vec3 sandC = vec3(0.60, 0.47, 0.31);
        sandC = mix(sandC, sandC * sandC + sandC * 0.10, damp);
        vec3 tilt = vec3(0.0);
        for (int k = 0; k < 3; k++) {
          vec2 g = q / SIZE[k];
          ivec2 cell = ivec2(floor(g));
          vec3 h = hash3(cell, 60 + k), e = hash3(cell, 70 + k);
          vec2 o = fract(g) - 0.5 - (h.yz - 0.5) * 0.35;
          float seen = clamp(1.6 - px / SIZE[k] * 1.2, 0.0, 1.0), r = 0.30 + 0.14 * e.x,
                hit = h.x < on * MANY[k] ? 1.0 - smoothstep(r - 0.10, r, length(o)) : 0.0;
          alb = mix(alb, sandC * (0.65 + 0.65 * e.y), mix(on * MANY[k] * 0.42, hit, seen));
          tilt = mix(tilt, vec3(o.x, 0.0, o.y) / r * 0.8, hit * seen);
          shine *= 1.0 - 0.8 * mix(on * 0.5, hit, seen);
        }
        N = normalize(N + R * tilt);
      }
    }
    if (isBin(b.type)) return binLit(b, id, x, y, P, V, N, R, soilA, soilN, depth, o);
  } else if (b.type == CLUMP) {
    vec4 is = clumpOf(id);
    if (propOn == 4) N = normalize(R * propN);
    else propN = x;
    if (is.w > 0.5) {
      // a ball of water: light bends going in and coming out again, so you see the world behind it upside down
      vec3 C = drawPosition(b), T = refract(-V, N, 0.75),
           W = P + T * max(0.2 * min(b.r.x, b.r.y), -2.0 * dot(T, N) * min(b.r.x, b.r.y)),
           N2 = normalize(R * (((W - C) * R) / (b.r * b.r))), T2 = refract(T, -N2, 1.333), back;
      if (dot(T2, T2) < 0.5) T2 = reflect(T, -N2);
      float F = 0.02 + 0.98 * raised(1.0 - max(dot(N, V), 0.0), 5.0), was = px;
      if (T2.y < -0.03) {
        float gy = floorAt(W.xz).x, t = clamp((W.y - gy) / -T2.y, 0.0, 40.0);
        vec2 q = W.xz + T2.xz * t;
        px = max(px * 4.0, 0.012);
        back = plainGround(q, floorAt(q));
        px = was;
      } else back = skyR(T2);
      // small bubbles drift up through it
      vec3 M = reflect(-V, N),
           col = back * exp(-ABSORB * 2.0 * length(W - P)) + vec3(0.010, 0.045, 0.055) * (sunlight() * 0.10 + ambient() * 0.3);
      float lit = sunVisible(P.xz, P.y, id), bub = 0.0;
      vec3 I = -V * R, o = y;
      if (fine > 0.0)
        for (int k = 0; k < 5; k++) {
          vec3 u, e;
          cellsAt((o + vec3(0.0, -0.05 * pc.g.time, 0.0)) / 0.030, u, e);
          bub = max(bub, fine * step(e.y, 0.10) * smoothstep(0.22, 0.14, length(u)) *
                             (0.35 + 0.65 * smoothstep(0.05, 0.16, length(u))));
          o += I * 0.26 * min(b.r.x, b.r.y);
        }
      col = mix(col, vec3(0.80, 0.90, 0.95) / PI * (sunlight() * lit + ambient()), 0.45 * bub);
      col += sunlight() * lit * vec3(0.55, 0.80, 0.85) * 0.22 * raised(max(dot(-V, S), 0.0), 4.0);
      col = mix(col, skyR(vec3(M.x, abs(M.y), M.z)), F);
      return col + sunlight() * lit *
                       (raised(max(dot(normalize(S + V), N), 0.0), 600.0) * 5.0 +
                        0.10 * raised(max(dot(normalize(S + V), N), 0.0), 40.0));
    }
    // dark in the gaps between the clods
    {
      vec3 e = y * 1.7 / raised(b.r.x * b.r.y * b.r.z, 1.0 / 3.0) + b.seed * 3.7;
      float c1 = abs(2.0 * n3(e * 2.7 + 9.0) - 1.0), c2 = 1.0 - abs(2.0 * n3(e * 6.5 + 21.0) - 1.0),
            loose = min(is.x + is.y + is.z, 1.0);
      alb = soilA * mix(1.0, (0.45 + 0.55 * smoothstep(0.0, 0.35, c1)) * (0.60 + 0.40 * smoothstep(0.1, 0.6, c2)), loose);
    }
    N = soilN;
    shine = 0.0;
  }
  vec3 glow = vec3(0.0);
  {
    vec4 f = bodyFire(id, b.type);
    if (f.x > 0.0 || f.y > 0.0) {
      float got = smoothstep(0.05, -0.05, distance(y, pc.g.RK.d[id * 12 + 9].xyz) - f.w + 0.10 * (n3(y * 16.0) - 0.5));
      if (f.y >= 1.0) got = 1.0;
      glow = charred(y / 0.030, got * smoothstep(0.0, 0.10, f.y + 0.05), min(f.x, 1.1), alb, N);
      shine *= 1.0 - got;
    }
  }
  if (b.type == ROCK && pc.g.powN.w > 0.5) {
    int s = rockMap(id);
    if (s >= 0) {
      vec3 u = normalize(y), t1 = normalize(cross(u, abs(u.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), t2 = cross(u, t1);
      const float e = 0.004;
      vec2 k = rockCut(s, u);
      float l = length(y) * e, k1 = rockCut(s, normalize(u + e * t1)).x, k2 = rockCut(s, normalize(u + e * t2)).x,
            in_ = smoothstep(0.0, 0.006, k.x);
      N = normalize(N + R * (t1 * (k1 - k.x) + t2 * (k2 - k.x)) / l * 1.4);
      alb *= 1.0 - 0.60 * in_;
      glow = hotColour(k.y);
    }
  }
  if (LUNA && b.type == ROCK) alb = (0.09 + 0.9 * dot(alb, vec3(0.3, 0.6, 0.1))) * vec3(0.98, 0.95, 0.90);
  float foot = 0.0, laid = 0.0;
  if (b.type == ROCK) {
    vec4 sw = sandAt(P.xz);
    foot = smoothstep(0.45, 0.85, sw.w) * smoothstep(0.30, 0.04, P.y - sw.x + 0.12 * (n3(y * 11.0) - 0.5));
  }
  if (isShelf(b.type) && id < NB && inWin(P.xz)) {
    vec4 t = bil(pc.g.TP[0], P.xz);
    if (t.x > 1e-5) {
      float n = 0.6 * n3(y * vec3(26.0, 9.0, 26.0)) + 0.4 * n3(y * 95.0);
      laid = smoothstep(0.0, 0.0035, t.x - 0.0060 * (n - 0.28) * (N.y > 0.6 ? 0.7 : 1.5)) * smoothstep(-0.45, 0.05, N.y);
      t.x = min(t.x, 1.0);
      if (laid > 0.0) {
        const float e = 0.05;
        float a0, a1, b0, b1, u;
        bool ok = bodyAt(idx(ivec2(floor((P.xz - vec2(e, 0)) / DX))), a0, u) == id &&
                  bodyAt(idx(ivec2(floor((P.xz + vec2(e, 0)) / DX))), a1, u) == id;
        ok = ok && bodyAt(idx(ivec2(floor((P.xz - vec2(0, e)) / DX))), b0, u) == id &&
             bodyAt(idx(ivec2(floor((P.xz + vec2(0, e)) / DX))), b1, u) == id;
        vec3 Ns = propOn == 3 ? normalize(R * propN) : N;
        if (ok) {
          vec2 g = vec2(a1 - a0 + bil(pc.g.TP[0], P.xz + vec2(e, 0)).x - bil(pc.g.TP[0], P.xz - vec2(e, 0)).x,
                        b1 - b0 + bil(pc.g.TP[0], P.xz + vec2(0, e)).x - bil(pc.g.TP[0], P.xz - vec2(0, e)).x) /
                   (2.0 * e);
          Ns = normalize(mix(Ns, normalize(vec3(-g.x, 1.0, -g.y)), smoothstep(0.004, 0.03, t.x)));
        }
        Ns = normalize(Ns + soilN - soil0);
        alb = mix(alb, soilA, laid);
        N = normalize(mix(N, Ns, laid));
        shine *= 1.0 - laid;
      }
    }
  }
  float w = max(max(b.wet * (1.0 - laid), foot), depth > 0.0 ? 1.0 : 0.0) * (propOn == 2                         ? 0.0
                                                                             : b.type == BALL                    ? 0.2
                                                                             : b.type == CAN || b.type == SHOVEL ? 0.1
                                                                                                                 : 1.0);
  alb = mix(alb, alb * alb + alb * 0.28, w);
  shine = mix(shine, max(shine, 0.35), (propOn == 2 ? 0.0 : max(b.wet * (1.0 - laid), foot)) * (b.type == BALL ? 0.5 : 1.0));
  vec4 s = sandAt(P.xz);
  float low = clamp((P.y - s.x) / (0.6 * b.r.y) * 0.6 + 0.4, 0.35, 1.0), sun = max(dot(N, S), 0.0);
  if (sun > 0.0) sun *= sunVisible(P.xz + N.xz * 0.04, P.y + 0.02, id);
  packLit(N, sun);
  vec3 sunC, amb;
  lightAt(P.xz, depth, sunC, amb);
  vec3 bounce = vec3(0.42, 0.33, 0.22) * (sunlight() * max(S.y, 0.0) + ambient()) * 0.25 * exp(-0.35 * depth);
  vec3 col = alb / PI * (sunC * sun + amb * (0.55 + 0.45 * N.y) * low + bounce * (0.5 - 0.5 * N.y) * low + fireLit(P, N));
  if (depth <= 0.0) {
    vec3 M = reflect(-V, N);
    col += skyR(vec3(M.x, abs(M.y), M.z)) * shine * (0.04 + 0.9 * raised(1.0 - max(dot(N, V), 0.0), 5.0)) * low +
           sunC * raised(max(dot(normalize(S + V), N), 0.0), 60.0) * shine * 0.22 * min(sun * 4.0, 1.0);
  }
  if (metal > 0.0) {  // painted tin: the paint's colour lies on the mirror
    vec3 M = reflect(-V, N), F = mix(vec3(0.04), alb, metal);
    F += (1.0 - F) * 0.5 * raised(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 env = depth > 0.0 ? amb / PI : mix(bounce * 1.3, skyR(vec3(M.x, abs(M.y), M.z)), smoothstep(-0.15, 0.2, M.y));
    col = col * (1.0 - 0.75 * metal) + env * F * low +
          sunC * F * raised(max(dot(normalize(S + V), N), 0.0), 70.0) * 1.6 * min(sun * 4.0, 1.0);
  }
  return col + glow;
}

// the last steps for every pixel of the world: haze, or the water between it and you, then the display curve
vec3 finish(vec3 col, vec3 P) {
#ifdef PACK
  packWay = vec4(packN, packSun);
  packWet = vec4(packDeep, packKind, packFire, 1.0);
  return raised(clamp(col, vec3(0.0), vec3(1.0)), vec3(1.0 / 2.2));
#endif
  vec3 D = P - pc.g.cam;
  float dist = length(D);
  D /= max(dist, 1e-4);
  // from space the eye adapts to the ground, not to the haze before it
  if (!isUnder()) {
    vec3 T, a = airAlong(D, dist, dist < 500.0 ? 1 : dist < 2000.0 ? 2 : dist < 6000.0 ? 4 : 6, T);
    if (PL.dark > 0.0) {
      float clear = 0.6 * PL.dark * smoothstep(0.15, 0.8, -dot(D, normalize(vec3(0.0, PL.R + PL.alt, 0.0) + D * dist)));
      a *= 1.0 - clear;
      T = mix(T, sqrt(T), clear);
    }
    col = col * T + a;
    vec4 f = mist(D, dist);
    col = mix(col, f.rgb, f.a);
    if (PL.alt < 700.0) return display(col, gl_FragCoord.xy);
    float lit;
    vec4 c = cloudsSeen(D, dist, lit);
    return display(col * (1.0 - c.a) + c.rgb, gl_FragCoord.xy);
  }
  if (!isUnder()) return display(mix(col, skyAt(normalize(vec3(D.x, 0.015, D.z))), 1.0 - exp(-dist * 0.00035)), gl_FragCoord.xy);
  vec3 S = pc.g.sun, glow = vec3(0.020, 0.105, 0.125) * (sunlight() * max(S.y, 0.05) * 0.30 + ambient() * 0.45);
  vec3 ext = ABSORB * 0.75 + 0.03, sunW = -refract(-S, vec3(0, 1, 0), 0.75);
  float shaft = 0.0, n = 0.0, far = min(dist, 11.0), j = hash3(ivec2(gl_FragCoord.xy), 11).x;
  // light shafts: caustics seen in the water itself
  px = 0.08;
  for (int i = 0; i < 7; i++) {
    float t = far * (float(i) + j) / 7.0, w = exp(-0.25 * t);
    vec3 q = pc.g.cam + D * t;
    float f = focusAt(q.xz, clamp(pc.g.ST.d[1].y - q.y, 0.05, 1.1));
    shaft += w * f * f * 0.75;
    n += w;
  }
  float g = 0.6, mu = dot(D, sunW), phase = 0.25 + 0.9 * (1.0 - g * g) / raised(1.0 + g * g - 2.0 * g * mu, 1.5) * 0.35;
  return display(col * exp(-ext * dist) + glow * (0.35 + 1.7 * phase * shaft / n) * (1.0 - exp(-(ext * 0.6 + 0.10) * dist)),
                 gl_FragCoord.xy);
}
