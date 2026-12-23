// Loose ground as separate pieces: pebbles, crushed stone, clods, crumbs, leaves and bits of shell. Every piece is a solid shape
// with its own place in space: it fills part of one cell of a lattice, and a ray from the eye walks through the cells of that
// lattice until it meets one. So pieces have sides and throw shadows, are never stretched on a slope, and digging uncovers the
// ones that lay below. Used by shade.glsl. Pieces of a layer fade out before they get smaller than a pixel.
#extension GL_EXT_control_flow_attributes : require

// how far along the ray, the way its surface faces, colour, shine when wet, how deep below the ground's surface
struct Grit {
  float t;
  vec3 n, alb;
  float gloss, deep;
};

// the lattice stands askew, so its rows do not show
const mat3 GRIT_TURN = mat3(0.7384, 0.5230, -0.4258, -0.6157, 0.7822, -0.1068, 0.2772, 0.3411, 0.8982);
// pieces ask the ground at their own middle how high it is and what it is made of; on a body they use the values of this pixel
bool gritInGround = true;
vec3 gritMade, gritSun = vec3(0.0, 1.0, 0.0);
bool gritDark = false;  // no sun comes here: nobody asks what the pieces shade

uvec3 gritHash(ivec3 c, uint seed) { return pcg(uvec3(c + 500000) + uvec3(seed, seed * 3u, seed * 7u)); }

vec3 unit3(uvec3 h) { return vec3(h >> 8u) / 16777216.0; }

// what a stone is made of: the three kinds that the loose rocks have, some quartz between them
vec3 pebbleColour(vec3 h, vec3 x) {
  float n = n3(x * 5.0 + h * 40.0), m = n3(x * 13.0 + h * 70.0);
  vec3 c;
  if (h.x < 0.34) c = mix(vec3(0.31, 0.285, 0.235), vec3(0.47, 0.43, 0.35), h.y);
  else if (h.x < 0.60)
    c = mix(vec3(0.30, 0.19, 0.11), vec3(0.42, 0.30, 0.19), h.y) *
        (0.86 + 0.28 * smoothstep(0.2, 0.8, abs(2.0 * fract(x.y * 1.7 + 0.35 * n + h.z) - 1.0)));
  else if (h.x < 0.93) c = mix(vec3(0.085, 0.087, 0.09), vec3(0.20, 0.195, 0.185), h.y);
  else c = vec3(0.58, 0.55, 0.50);
  return c * (0.72 + 0.36 * n + 0.20 * m);
}

#include "relief.glsl"
#include "moss.glsl"
float leafFall = 0.0;  // how much of the loose earth here is dead leaves, as it is under trees

// how many of the cells of a layer hold a stone, a clod, a leaf, or the litter that lies in sand
vec4 gritShare(int size, vec3 m) {
  float sand = max(0.0, 1.0 - m.x - m.y - m.z);
  return vec4((size == 0 ? 0.72 : 0.86) * smoothstep(0.02, 0.50, m.y) * (1.0 - 0.75 * leafFall),
              (size == 0   ? 0.16
               : size == 1 ? 0.36
               : size == 2 ? 0.62
                           : 0.88) *
                  smoothstep(0.05, 0.6, m.x),
              (size < 2    ? 0.0
               : size == 2 ? 0.03
                           : 0.06) *
                  smoothstep(0.30, 0.75, m.z),
              (size == 0   ? 0.003
               : size == 1 ? 0.009
               : size == 2 ? 0.020
                           : 0.032) *
                  sand);
}

// One layer. P: a point on the ground, V: towards the eye, N0: the ground's own slope there, cell: how big the lattice is,
// most: the share of cells that can hold a piece here, shade: only ask whether anything is in the way
bool gritLayer(vec3 P, vec3 V, vec3 N0, float cell, int size, float most, bool shade, inout Grit g) {
  float nv = max(abs(dot(V, N0)), 0.16), up = 0.42 * cell / nv, down = shade ? 0.0 : (size == 0 ? 1.1 : 1.6) * cell / nv;
  vec3 oP = GRIT_TURN * (P / cell);
  oP += 0.45 * sin(oP.yzx * 0.50 + float(size));
  vec3 d = GRIT_TURN * (shade ? V : -V), o = oP - d * (shade ? 0.0 : up / cell);
  // a larger piece already stands before the rest of the ray. At least the cell it starts in is looked at
  float end = (shade ? up : up + down) / cell;
  if (!shade) end = max(min(end, (g.t + up) / cell), 1e-4);
  ivec3 c = ivec3(floor(o)), s = ivec3(sign(d));
  vec3 inv = 1.0 / max(abs(d), 1e-4), tn = (mix(o - vec3(c), vec3(c) + 1.0 - o, greaterThan(d, vec3(0.0)))) * inv;
  float t = 0.0;
  bool got = false;
  uint seed = 0x9e37u * uint(size + 1);
  [[dont_unroll]] for (int k = 0; k < 9 && t < end; k++) {
    uvec3 a = gritHash(c, seed);
    vec3 h = unit3(a);
    if (h.x < most) {
      a = pcg(a + 17u);
      vec3 e = unit3(a);
      float r = 0.5 * mix(0.62, 1.0, h.y);
      vec3 m = vec3(c) + 0.5 + (e - 0.5) * 2.0 * (0.5 - r), q = o - m;
      float b = dot(q, d), disc = b * b - dot(q, q) + r * r;
      if (disc > 0.0 && -b + sqrt(disc) > 0.0) {
        vec3 w = P + transpose(GRIT_TURN) * (m - oP) * cell, made = gritMade;
        float deep;
        bool here = true;
        if (gritInGround && inWin(w.xz)) {
          vec4 G = bil(pc.g.DS, w.xz);
          made = bil(pc.g.M[pc.s], w.xz).xyz;
          deep = (G.x - w.y) / length(vec3(G.y, 1.0, G.z));
        } else deep = dot(P - w, N0);
        deep /= cell;
        here = deep > -0.10 * r;
        // 0 stone, 1 clod, 2 leaf, 3 straw, 4 shell
        uvec3 a2 = pcg(a + 29u);
        vec3 f = unit3(a2), z = unit3(pcg(a2 + 41u));
        int kind;
        vec3 axes = vec3(1.0, 0.80, 0.62);
        float cut = 1.0;
        float u = h.x;
        vec4 q4 = gritShare(size, made);
        float S = q4.x, C = q4.y, L = q4.z;
        if (u < S) {
          kind = 0;
          cut = f.x < 0.25 ? 1.0 : mix(0.50, 0.80, f.y);
          axes = vec3(1.0, mix(0.66, 0.95, z.y), mix(0.46, 0.80, z.z));
        } else if (u < S + C) {
          kind = f.x < 0.07 ? 3 : f.x < 0.16 ? 0 : f.y < leafFall ? 2 : 1;
          cut = kind == 0 ? 0.70 : 0.62;
        } else if (u < S + C + L) kind = f.x < 0.10 ? 3 : 2;
        // litter lies in drifts
        else if (u < S + C + L + q4.w * (0.2 + 1.8 * smoothstep(0.45, 0.75, vnoise(w.xz * 0.9 + 31.0))))
          kind = size > 1 && f.x < 0.40 ? 4 : f.x < 0.52 ? 3 : 0;
        else here = false;
        if (here) {
          if (kind == 1) axes = vec3(1.0, 0.88, 0.80);
          else if (kind == 2) axes = vec3(1.0, 0.55, 0.10);
          else if (kind == 3) axes = vec3(1.0, 0.085, 0.085);
          else if (kind == 4) axes = vec3(1.0, 0.75, 0.16);
          mat3 T = rot(normalize(vec4(f - 0.5, z.x - 0.47)));
          vec3 R = r * axes, p = (q * T) / R, v = (d * T) / R;
          float A = dot(v, v), B2 = dot(p, v), D = B2 * B2 - A * (dot(p, p) - 1.0);
          if (D > 0.0) {
            float t0 = (-B2 - sqrt(D)) / A, t1 = (-B2 + sqrt(D)) / A;
            vec3 n = p + v * t0;
            if (cut < 1.0) [[dont_unroll]]
              for (int j = 0; j < (shade ? 5 : 10); j++) {
                // flat sides where it broke
                vec3 y = unit3(pcg(a2 + uint(j) * 53u)) - 0.5;
                float l = length(y);
                if (l < 0.05) continue;
                y /= l;
                float dist = cut + 0.28 * fract(l * 9.7), vn = dot(v, y), pn = dist - dot(p, y);
                if (abs(vn) < 1e-5) {
                  if (pn < 0.0) t1 = -1e9;
                  continue;
                }
                float tt = pn / vn;
                if (vn < 0.0) {
                  if (tt > t0) {
                    t0 = tt;
                    n = y * 1.0;
                  }
                } else t1 = min(t1, tt);
              }
            if (t1 > t0 && t1 > 0.0 && (!shade || t0 > 0.03 || kind > 0 && t0 > -0.01) && t0 < end) {
              if (shade) return true;
              vec3 x = p + v * t0;
              if (g.t > t0 * cell - up) {
                // hardly any dark stones lie in sand
                got = true;
                g.t = t0 * cell - up;
                g.n = normalize(transpose(GRIT_TURN) * (T * (n / R)));
                g.deep = max(g.t * dot(V, N0), 0.0) / cell;
                g.gloss = kind == 0 ? 1.0 : kind == 2 ? 0.5 : 0.15;
                vec3 k3 = unit3(pcg(a2 + 977u));
                if (made.y < 0.2 && u >= S) k3.x *= 0.62;
                g.alb = kind == 0   ? pebbleColour(k3, x)
                        : kind == 1 ? DIRT * (0.62 + 0.75 * k3.y) * mix(vec3(0.95, 1.0, 1.08), vec3(1.12, 0.98, 0.84), k3.x) *
                                          (0.75 + 0.5 * n3(x * 4.0 + k3 * 30.0))
                        : kind == 2 ? (leafFall > 0.0 ? mix(mix(vec3(0.085, 0.050, 0.026), vec3(0.215, 0.125, 0.052), k3.y),
                                                            vec3(0.260, 0.190, 0.085), smoothstep(0.75, 1.0, k3.x))
                                       : k3.x < 0.16  ? mix(vec3(0.16, 0.115, 0.045), vec3(0.24, 0.19, 0.075), k3.y)
                                                      : mix(vec3(0.095, 0.130, 0.036), vec3(0.190, 0.215, 0.066), k3.y))
                        : kind == 3 ? mix(vec3(0.25, 0.185, 0.10), vec3(0.44, 0.35, 0.21), k3.y)
                                    : mix(vec3(0.62, 0.56, 0.48), vec3(0.72, 0.60, 0.52), k3.y) *
                                          (0.85 + 0.15 * sin(length(x.xy - vec2(0.9, 0.0)) * 34.0));
                if (kind == 2) g.n = normalize(g.n + 1.6 * N0);  // a leaf lets light through
                if (kind < 2) {
                  vec3 y = x * 6.0 + k3 * 50.0;
                  g.n = normalize(g.n + (vec3(n3(y), n3(y + 17.0), n3(y + 39.0)) - 0.5) * (kind == 1 ? 1.3 : 0.40));
                }
              }
            }
          }
        }
      }
    }
    if (got && g.t < t * cell - up) break;  // it lies before everything in the cells behind
    t = min(tn.x, min(tn.y, tn.z));
    if (tn.x <= t) {
      c.x += s.x;
      tn.x += inv.x;
    } else if (tn.y <= t) {
      c.y += s.y;
      tn.y += inv.y;
    } else {
      c.z += s.z;
      tn.z += inv.z;
    }
  }
  return got;
}

// grains of sand. Close by each is a small ball of its own colour; further off only the speckle is left, always as fine as the
// picture can show
vec3 sandGrain(vec3 h) {
  return h.x < 0.50   ? mix(vec3(0.60, 0.50, 0.36), vec3(0.78, 0.69, 0.54), h.y)
         : h.x < 0.82 ? mix(vec3(0.46, 0.31, 0.17), vec3(0.64, 0.46, 0.27), h.y)
         : h.x < 0.91 ? vec3(0.17, 0.125, 0.09) * (0.6 + h.y)
                      : mix(vec3(0.74, 0.70, 0.62), vec3(0.88, 0.85, 0.80), h.y);
}

void sandGrains(vec3 P, vec3 V, vec3 N0, float wet, inout vec3 alb, inout vec3 N, inout float open, inout float glint) {
  // by the true size of a pixel, whatever the ground detail is set to: drawn smaller than that, the rows of grains show as rings
  float ball = clamp(2.4 - px / pc.g.jit.z * 4000.0, 0.0, 1.0);
  if (ball < 1.0) {
    // speckle: two sizes of it are mixed, so that none appears at once as you come closer
    float l = log2(max(px * 1.4, 0.0009) / 0.0009), f = fract(l);
    float k0 = 0.0009 * exp2(floor(l));
    for (int i = 0; i < 2; i++) {
      float c = k0 * (i == 0 ? 1.0 : 2.0), w = (i == 0 ? 1.0 - f : f) * (1.0 - ball) * clamp(0.0030 / c, 0.0, 1.0);
      if (w <= 0.005) continue;
      vec3 q = GRIT_TURN * (P / c);
      uvec3 a = gritHash(ivec3(floor(q)), 77u);
      vec3 h = unit3(a);
      alb *= mix(vec3(1.0), sandGrain(h) / vec3(0.60, 0.475, 0.325), w * 0.75);
      N += (unit3(pcg(a)) - 0.5) * 0.55 * w;
      glint = max(glint, w * step(0.985, h.z));
    }
  }
  if (ball > 0.0) {
    const float cell = 0.00115;
    vec3 oP = GRIT_TURN * (P / cell), d = GRIT_TURN * -V, o = oP - d * 0.5;
    ivec3 c = ivec3(floor(o)), s = ivec3(sign(d));
    vec3 inv = 1.0 / max(abs(d), 1e-4), tn = (mix(o - vec3(c), vec3(c) + 1.0 - o, greaterThan(d, vec3(0.0)))) * inv;
    vec3 ca = vec3(0.16, 0.12, 0.08), cn = N0;
    float co = 0.35, cg = 0.0, t = 0.0;
    for (int k = 0; k < 8; k++) {
      uvec3 a = gritHash(c, 91u);
      vec3 h = unit3(a), e = unit3(pcg(a + 5u));
      float r = 0.5 * mix(0.74, 1.0, e.x);
      vec3 m = vec3(c) + 0.5 + (h - 0.5) * 2.0 * (0.5 - r), q = o - m;
      float b = dot(q, d), D = b * b - dot(q, q) + r * r, below = dot(transpose(GRIT_TURN) * (oP - m), N0);
      if (D > 0.0 && below > -0.1) {
        float t0 = -b - sqrt(D);
        cn = normalize(transpose(GRIT_TURN) * (q + d * t0) / r + (unit3(pcg(a + 9u)) - 0.5) * 0.7);
        ca = sandGrain(vec3(e.y, e.z, 0.0));
        co = clamp(1.05 - 0.45 * below, 0.35, 1.0);
        cg = step(0.93, e.z);
        break;
      }
      t = min(tn.x, min(tn.y, tn.z));
      if (tn.x <= t) {
        c.x += s.x;
        tn.x += inv.x;
      } else if (tn.y <= t) {
        c.y += s.y;
        tn.y += inv.y;
      } else {
        c.z += s.z;
        tn.z += inv.z;
      }
    }
    float tone = dot(alb, vec3(0.33)) / 0.46;
    alb = mix(alb, ca * tone, ball);
    N = mix(N, normalize(mix(N0, cn, 0.75 - 0.35 * wet)) + (N - N0), ball);
    open *= mix(1.0, co, ball);
    glint = mix(glint, cg, ball);
  }
  N = normalize(N);
}

// The look of ground made of m at P. alb, N: the sand as it is so far, coming out as what is seen; open: how much of the sky it
// sees; sun: how much of the sunlight gets between the pieces
void soilLook(vec3 P, vec3 V, vec3 N0, vec3 m, float wet, inout vec3 alb, inout vec3 N, inout float open, inout float sun,
              inout float gloss) {
  float grit = max(0.0, 1.0 - m.x - m.y - m.z), near = clamp(1.6 - px * 90.0, 0.0, 1.0), mid = clamp(1.6 - px * 18.0, 0.0, 1.0);
  vec4 w = vec4(grit, m);
  if (grit < 0.985) {  // what lies between the pieces
    vec3 c1 = DIRT, c2 = STONE, c3 = MOSS, t1 = vec3(0.0), t3 = vec3(0.0);
    vec4 hi = vec4(0.5);
    float o1 = 1.0, o3 = 1.0, s3 = 1.0;
    if (mid > 0.0) {
      // The highest of them covers the others. Even at its most dirt or moss may be too low to show beside the rest at their
      // least: then it is not worked out. low, most: as k below, with the least and the most that hi can be
      vec4 low = w * (0.25 + vec4(0.5, 0.25, 0.5, 0.30)), most = w * (0.25 + vec4(0.5, 1.0, 0.5, 1.0));
      float hidden = mid < 0.5 ? -1.0 : max(max(low.x, low.y), max(low.z, low.w)) - 0.161 - 0.25 * (1.0 - mid), a = 0.5, b = 0.5;
      vec3 step_ = vec3(0.0);  // b a little further along each axis
      bool dirt = m.x > 0.01 && most.y > hidden, moss = m.z > 0.01 && most.w > hidden;
      if (m.x > 0.01) hi.y = 0.25;
      if (m.z > 0.01) hi.w = 0.30;
      if (dirt) {
        a = n3(P * 9.0);
        step_ = n3Steps(P * 37.0, (P + 0.006) * 37.0, b);
        hi.y = 0.25 + 0.5 * a + 0.25 * b;
      }
      if (moss) {
        Moss g = mossAt(P, V, N0, 1.0, wet);
        hi.w = 0.30 + 0.70 * g.high;
        t3 = mid * (g.n / max(dot(g.n, N0), 0.35) - N0);
        c3 = mix(MOSS, g.alb, mid);
        o3 = mix(1.0, g.open, mid);
        s3 = g.sun;
      }
      // the higher one covers the other, so edges are ragged, not blurred
      vec4 k = w * (0.25 + hi);
      float top = max(max(k.x, k.y), max(k.z, k.w));
      w = max(k - top + 0.16 + 0.25 * (1.0 - mid), 0.0) * step(0.005, w);
      // and back to a plain mix where that is too fine to see
      w = mix(vec4(grit, m), w / max(w.x + w.y + w.z + w.w, 1e-5), smoothstep(0.0, 0.5, mid));
      // from here on only what is seen
      if (dirt && w.y > 0.0) {
        float c = near > 0.0 ? n3(P * 170.0) : 0.5;
        c1 *= mix(1.0, 0.55 + 0.40 * a + 0.30 * b + 0.35 * c * near + 0.15 * (1.0 - near), mid);
        c1 *= 1.0 - 0.35 * near;
        o1 = mix(1.0, 0.60 + 0.5 * b, near);
        t1 = mid * 1.5 * (b - step_);
        if (near > 0.0) t1 += near * (vec3(c, n3(P * 170.0 + 31.0), n3(P * 170.0 + 57.0)) - 0.5) * 0.9;
      }
      float bits = clamp(1.8 - px * 70.0, 0.0, 1.0);
      if (w.z > 0.0 && bits > 0.0) c2 = mix(STONE, vec3(0.15, 0.125, 0.095) * (0.7 + 0.6 * n3(P * 90.0)), bits);
    }
    float wide = clamp(1.6 - px * 1.2, 0.0, 1.0);
    if (wide > 0.0) {
      if (w.w > 0.0) c3 *= 1.0 + wide * (0.5 * vnoise(P.xz * 0.7 + 4.0) - 0.25);
      if (w.y > 0.0) c1 *= 1.0 + wide * (0.36 * vnoise(P.xz * 0.8) - 0.18);
      if (w.z > 0.0) c2 *= 1.0 + wide * (0.30 * vnoise(P.xz * 2.1 + 8.0) + 0.20 * vnoise(P.xz * 0.6) - 0.25);
    }
    w /= max(w.x + w.y + w.z + w.w, 1e-5);
    float covered = smoothstep(0.015, 0.09, 1.0 - grit);
    w = mix(vec4(1, 0, 0, 0), w, covered);
    alb = alb * w.x + c1 * w.y + c2 * w.z + c3 * w.w;
    N = normalize(N0 + (N - N0) * w.x + (t1 - N0 * dot(t1, N0)) * w.y + (t3 - N0 * dot(t3, N0)) * w.w);
    open *= w.x + o1 * w.y + w.z + o3 * w.w;
    sun *= 1.0 - w.w + s3 * w.w;
    gloss *= w.x;
  }
  if (px > 0.030 || LUNA) return;
  const float CELL[4] = float[](0.050, 0.028, 0.0165, 0.0095);
  gritMade = m;
  vec3 a0 = alb, n0 = N;
  float op0 = open, gl0 = gloss;
  vec3 S = gritSun;
  float seen[4];
  for (int k = 0; k < 4; k++) { seen[k] = clamp(1.7 - px / CELL[k] * 3.6, 0.0, 1.0); }
  Grit g, x;
  g.t = 1e9;
  g.deep = 0.0;
  g.gloss = 0.0;
  g.alb = a0;
  g.n = n0;
  x = g;
  float its = 0.0, fill = m.y + m.x + m.z, hide = 0.0;
  vec3 Q = P;
  bool toSun = false;
  [[dont_unroll]] for (int i = 0; i < 7; i++) {
    // four sizes of piece for the eye, then the three larger ones again for the sun
    int k = i % 4;
    if (i == 4) {
      if (g.t < 1e8) {
        alb = mix(a0, g.alb, its);
        N = normalize(mix(n0, g.n, its));
        open = mix(op0, clamp(1.0 - 0.80 * g.deep, 0.22, 1.0), its);
        gloss = mix(gl0, g.gloss, its);
      } else if (fill > 0.3) open *= mix(1.0, 0.45, seen[2] * min(1.0, m.y * 1.5 + 0.4 * m.x));
      Q = P - V * (g.t < 1e8 ? g.t : 0.0) + N * 0.0012;
      toSun = true;
      if (gritDark || S.y < 0.03 || dot(N, S) <= 0.0 || fill < 0.02 && g.t > 1e8) break;
    }
    if (seen[k] <= 0.0) continue;
    vec4 q4 = gritShare(k, m);
    float most = (q4.x + q4.y + q4.z) * 1.12 + 2.0 * q4.w;
    if (most < (toSun ? 0.05 : 0.002)) continue;
    bool hit = gritLayer(Q, toSun ? S : V, N0, CELL[k], k, min(most, 0.95), toSun, g);
    if (hit) {
      if (toSun) {
        hide = seen[k];  // smaller pieces are never seen better than this one: none of them can hide more
        break;
      }
      its = seen[k];
    }
  }
  sun *= 1.0 - 0.92 * hide;
}
