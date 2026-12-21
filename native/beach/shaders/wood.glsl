// Bark and the inside of a palm's trunk, per pixel: for palms that stand (palmlook.glsl) and for the pieces of chopped ones
// (bodyLit in shade.glsl). the bark's height (m) at a place on the trunk: scars of fallen leaves, a few centimetres apart, broken
// and uneven, and cracks along the trunk
float barkAt(vec3 q, float s, out float scar, out float crack) {
  // q: the place round the trunk and along it, in metres
  float bend = 0.030 * (n3(vec3(q.x * 5.0, s * 1.3, q.z * 5.0)) - 0.5) +
               0.010 * (n3(vec3(q.x * 22.0, s * 4.0, q.z * 22.0)) - 0.5),
        k = (s + bend) / 0.072, r = fract(k), id = floor(k);
  float strong = smoothstep(0.22, 0.62, n3(vec3(q.x * 9.0 + id * 3.7, id * 5.1, q.z * 9.0)));
  scar = strong * exp(-pow(min(r, 1.0 - r) / 0.085, 2.0));
  float lip = strong * exp(-pow((r - 0.20) / 0.10, 2.0)),
        c = 0.7 * n3(vec3(q.x * 120.0, s * 9.0, q.z * 120.0)) + 0.3 * n3(vec3(q.x * 260.0, s * 30.0, q.z * 260.0));
  crack = smoothstep(0.60, 0.76, c) * smoothstep(0.30, 0.65, n3(vec3(q.x * 13.0, s * 3.0, q.z * 13.0) + 7.0));
  return 0.0040 * lip - 0.0045 * scar - 0.0030 * crack + 0.0034 * (n3(vec3(q.x * 80.0, s * 26.0, q.z * 80.0)) - 0.5) +
         0.0060 * (n3(vec3(q.x * 24.0, s * 11.0, q.z * 24.0)) - 0.5);
}

// N0: the plain roundness of the trunk; axis: up the trunk; u: the share of the way round it, s: metres up it; key: which palm
void barkLook(vec3 N0, vec3 V, vec3 axis, float u, float s, float key, out vec3 alb, inout vec3 N, inout float open) {
  float a = u * 2.0 * PI, scar, crack;
  vec3 off = vec3(key, 0.0, 0.0) * 9.0, q;
  const float TALL = 0.017;
  reliefSun = 1.0;
  float deepen = clamp(1.7 - px / 0.0030, 0.0, 1.0);
#define AROUND(v) vec3(dot(v, cross(N0, axis)) / 0.14, dot(v, axis), 0.0)
#define PALMBARK                                                                                                                \
  clamp((barkAt(vec3(cos(a + at.x) * 0.14, s + at.y, sin(a + at.x) * 0.14) + off, s + at.y, scar, crack) + 0.0110) / TALL, 0.0, \
        1.0)
  if (deepen > 0.0) {  // the ray goes down into the scars and cracks
    vec3 at, go = AROUND(slideOf(N0, V)), sunny = AROUND(slideOf(N0, pc.g.sun));
    float down, tall = TALL * deepen;
    RELIEF(7, go, tall, PALMBARK) if (dot(N0, pc.g.sun) > 0.05) {
      RELIEFSUN(3, at, sunny, tall, PALMBARK) reliefSun = mix(1.0, reliefSun, deepen);
    }
    a += at.x;
    s += at.y;
  }
  q = vec3(cos(a) * 0.14, s, sin(a) * 0.14) + off;
  float h = barkAt(q, s, scar, crack), seen = clamp(1.5 - px / 0.016, 0.0, 1.0), fine = clamp(1.5 - px / 0.0035, 0.0, 1.0);
  float tone = n3(vec3(q.x * 4.0, s * 1.6, q.z * 4.0)), grain = n3(vec3(q.x * 150.0, s * 34.0, q.z * 150.0)),
        lichen = smoothstep(
            0.60, 0.70,
            0.65 * n3(vec3(q.x * 11.0, s * 9.0, q.z * 11.0) + 31.0) + 0.35 * n3(vec3(q.x * 55.0, s * 48.0, q.z * 55.0)));
  alb = mix(vec3(0.120, 0.098, 0.076), vec3(0.235, 0.205, 0.168), tone) * mix(1.0, 0.72 + 0.56 * grain, fine);
  alb *= mix(0.93, (1.0 - 0.50 * scar) * (1.0 - 0.55 * crack), seen);
  alb = mix(alb, vec3(0.31, 0.31, 0.26), 0.40 * lichen * mix(0.5, 1.0, seen));
  alb = mix(alb, alb * vec3(0.62, 0.60, 0.55), smoothstep(0.5, 0.0, s + 0.25 * tone));
  if (seen > 0.0) {
    // the slope of the bark, from two more looks: round the trunk and up it
    const float e = 0.0022;
    float x1, x2;
    float h1 = barkAt(vec3(cos(a + e / 0.14) * 0.14, s, sin(a + e / 0.14) * 0.14) + off, s, x1, x2),
          h2 = barkAt(q + vec3(0.0, e, 0.0), s + e, x1, x2);
    N = normalize(N - ((h1 - h) * cross(N0, axis) + (h2 - h) * axis) / e * 0.75 * seen);
  }
  open *= 1.0 - 0.45 * max(scar, crack) * seen;
}

// The inside: a palm has no rings but thousands of dark fibres in pale wood, close together under the bark. w: metres along the
// trunk and across it; end: 1 when you look at the fibres' ends
vec3 woodLook(vec3 w, float end, float radius) {
  float rim = smoothstep(0.45, 1.0, length(w.yz) / max(radius, 0.02)), fine = clamp(1.6 - px / 0.0022, 0.0, 1.0),
        streak = n3(vec3(w.x * 9.0, w.yz * 240.0)), broad = n3(w * vec3(3.0, 22.0, 22.0));
  vec3 c = mix(vec3(0.60, 0.455, 0.275), vec3(0.40, 0.255, 0.135), 0.75 * rim + 0.25 * broad);
  vec2 g = w.yz / 0.0042, f = fract(g) - 0.5;
  vec3 h = vec3(pcg(uvec3(ivec3(floor(g), 7) + 9000)) >> 8u) / 16777216.0;
  float dot_ = smoothstep(0.34, 0.16, length(f - (h.xy - 0.5) * 0.4)) * step(h.z, 0.35 + 0.6 * rim);
  c *= mix(1.0, mix(0.68 + 0.64 * streak, 1.0 - 0.62 * dot_, end), fine);
  return c * (0.86 + 0.28 * n3(w * 34.0));
}

// Driftwood: bark gone, bleached silver by salt and sun, split along the grain; under the skin it is still brown, with rings
float driftAt(vec3 q, float s, out float split) {
  float wave = 0.10 * n3(vec3(q.x * 6.0, s * 1.5, q.z * 6.0)),
        a = abs(n3(vec3(q.x * 42.0 + 8.0 * wave, s * 1.6, q.z * 42.0)) - 0.5);
  split = smoothstep(0.055, 0.0, a) * smoothstep(0.40, 0.62, n3(vec3(q.x * 9.0, s * 2.2, q.z * 9.0) + 3.0));
  return 0.0045 * n3(vec3(q.x * 130.0, s * 5.0, q.z * 130.0)) + 0.0070 * n3(vec3(q.x * 30.0, s * 3.0, q.z * 30.0)) -
         0.0085 * split;
}

void driftLook(vec3 N0, vec3 V, vec3 axis, float u, float s, float key, out vec3 alb, inout vec3 N, inout float open) {
  float a = u * 2.0 * PI, split, x1;
  vec3 off = vec3(key, 0.0, 0.0) * 9.0, q;
  const float TALL = 0.018;
  reliefSun = 1.0;
  float deepen = clamp(1.7 - px / 0.0030, 0.0, 1.0);
#define DRIFTWOOD \
  clamp((driftAt(vec3(cos(a + at.x) * 0.11, s + at.y, sin(a + at.x) * 0.11) + off, s + at.y, split) + 0.0085) / TALL, 0.0, 1.0)
  if (deepen > 0.0) {  // the ray goes down into the splits
    vec3 at, go = AROUND(slideOf(N0, V)), sunny = AROUND(slideOf(N0, pc.g.sun));
    go.x *= 0.14 / 0.11;
    sunny.x *= 0.14 / 0.11;
    float down, tall = TALL * deepen;
    RELIEF(8, go, tall, DRIFTWOOD) if (dot(N0, pc.g.sun) > 0.05) {
      RELIEFSUN(3, at, sunny, tall, DRIFTWOOD) reliefSun = mix(1.0, reliefSun, deepen);
    }
    a += at.x;
    s += at.y;
  }
  q = vec3(cos(a) * 0.11, s, sin(a) * 0.11) + off;
  float h = driftAt(q, s, split), seen = clamp(1.5 - px / 0.014, 0.0, 1.0), fine = clamp(1.5 - px / 0.003, 0.0, 1.0);
  float tone = n3(vec3(q.x * 8.0, s * 1.2, q.z * 8.0)), grain = n3(vec3(q.x * 280.0, s * 7.0, q.z * 280.0)),
        streak = n3(vec3(q.x * 70.0, s * 2.0, q.z * 70.0)),
        warm = smoothstep(0.55, 0.80, n3(vec3(q.x * 14.0, s * 2.6, q.z * 14.0) + 21.0));
  alb = mix(vec3(0.235, 0.220, 0.200), vec3(0.440, 0.418, 0.382), 0.55 * tone + 0.45 * streak);
  alb = mix(alb, vec3(0.290, 0.210, 0.140), 0.55 * warm);
  alb *= mix(1.0, 0.70 + 0.60 * grain, fine) * (1.0 - 0.72 * split * seen);
  open *= 1.0 - 0.55 * split * seen;
  if (seen > 0.0) {
    const float e = 0.002;
    float h1 = driftAt(vec3(cos(a + e / 0.11) * 0.11, s, sin(a + e / 0.11) * 0.11) + off, s, x1),
          h2 = driftAt(q + vec3(0.0, e, 0.0), s + e, x1);
    N = normalize(N - ((h1 - h) * cross(N0, axis) + (h2 - h) * axis) / e * 0.65 * seen);
  }
}

vec3 ringWood(vec3 w, float end) {
  float r = length(w.yz) + 0.006 * n3(w * vec3(2.0, 30.0, 30.0)), ring = 0.5 + 0.5 * sin(r * 900.0),
        fine = clamp(1.6 - px / 0.003, 0.0, 1.0), grain = n3(vec3(w.x * 11.0, w.yz * 230.0));
  vec3 c = mix(vec3(0.46, 0.315, 0.185), vec3(0.60, 0.445, 0.285), n3(w * vec3(3.0, 16.0, 16.0)));
  return c * mix(1.0, mix(0.70 + 0.60 * grain, 0.72 + 0.40 * ring, end), fine) * (1.0 - 0.25 * smoothstep(0.03, 0.0, r));
}
