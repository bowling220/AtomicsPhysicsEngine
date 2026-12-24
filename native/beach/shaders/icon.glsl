// A small picture of one thing of the survival game, for the crafting screen: the formula that draws it in the world, seen from
// far away, in the light of a studio: a warm lamp from the upper left, a cool wall on the right, and the dark round both for what
// shines. Made once, a stripe of 32 rows a frame. pc.k = 1 makes the smaller ones from the largest.
// ONLY: the family has one kind that is ever asked for, and the rest of its formulas is left out.
#include "common.glsl"
float px = 0.001;  // the size of a dot on the thing, for detail that would be too fine
vec3 sunlight() { return vec3(2.5); }
#include "bodies.glsl"
#include "props.glsl"
#define GEAR_PART_KNOWN
#include "gear_family.glsl"
#include "craft.glsl"
layout(local_size_x = 8, local_size_y = 8) in;

const int WALK = 0, SLOPE = 1, SHADOW = 2, OPEN = 3, AGAIN = 4, DONE = 5;

// what a polished thing sees of the room
vec3 studio(vec3 d) {
  float up = 0.5 + 0.5 * d.y;
  vec3 c = mix(vec3(0.045, 0.036, 0.028), vec3(0.30, 0.33, 0.38), up * up);
  c += vec3(2.6, 2.35, 2.0) * smoothstep(0.72, 0.93, dot(d, normalize(vec3(-0.55, 0.70, 0.45))));  // the lamp's cloth
  c += vec3(0.55, 0.68, 0.85) * smoothstep(0.55, 0.95, dot(d, normalize(vec3(0.95, 0.15, 0.10))));
  return c;
}

vec3 axis(int i) { return vec3(i == 0, i == 1, i == 2); }

// a: kind, seed, pose, glow. b: how it is turned (below), how close, how far along it, by how much more it is turned.
// fine: how much thicker it is than in the world, w: how much a dark thing is lifted
vec4 looked(vec2 at, vec4 a, vec4 b, vec4 fine) {
#ifdef ONLY
  int kind = ONLY;
#else
  int kind = int(a.x);
#endif
  float seed = a.y, pose = a.z;
  kindBegin(kind, a.w);
  vec3 low, high, thick = vec3(1.0), size;
  kindBounds(kind, pose, low, high);
  size = high - low;
  int l = size.x > size.y && size.x > size.z ? 0 : size.y > size.z ? 1 : 2, w_ = size[(l + 1) % 3] > size[(l + 2) % 3] ? (l + 1) % 3 : (l + 2) % 3;
  vec3 X, Y, u, v, mid = 0.5 * (low + high);
  if (b.x < 0.5 ? size[l] > 2.1 * size[w_] : b.x < 1.5) {  // long: from corner to corner, its flat side towards you
    u = axis(l);
    v = axis(w_) * (fine.y < 0.0 ? -1.0 : 1.0);
    thick = vec3(fine.x);
    thick[l] = 1.0;
    X = normalize(vec3(0.70, 0.70, 0.20));
    Y = normalize(vec3(-0.70, 0.70, 0.0));
    vec3 Z = cross(X, Y);
    Y = Y * cos(b.w) + Z * sin(b.w);
    mid += u * b.z * size[l];
  } else {  // as it stands, from the front, a little from the side and above
    float turn = 0.62 + b.w, tilt = size.y < 0.45 * min(size.x, size.z) ? 0.86 : 0.46;
    if (b.x > 2.5) tilt = 1.2;
    u = vec3(1.0, 0.0, 0.0);
    v = vec3(0.0, 1.0, 0.0);
    X = vec3(cos(turn), sin(turn) * sin(tilt), -sin(turn) * cos(tilt));
    Y = vec3(0.0, cos(tilt), sin(tilt));
    mid.y += b.z * size.y;
  }
  vec3 Z = cross(X, Y), z = cross(u, v), h2 = 0.5 * size * thick;
  mat3 R = mat3(X * u.x + Y * v.x + Z * z.x, X * u.y + Y * v.y + Z * z.y, X * u.z + Y * v.z + Z * z.z);  // from the thing to the picture
  vec3 seen = abs(R[0]) * h2.x + abs(R[1]) * h2.y + abs(R[2]) * h2.z;
  b.w = 1.06 * max(seen.x, seen.y) / b.y;
  float least = min(thick.x, min(thick.y, thick.z)), most = max(thick.x, max(thick.y, thick.z));
  vec3 c = mid * thick + vec3(at * b.w, 0.0) * R + vec3(0.0, 0.0, 6.0 * b.w + length(h2)) * R, d = vec3(0.0, 0.0, -1.0) * R;
  d = mix(d, vec3(1e-5), lessThan(abs(d), vec3(1e-5)));
  low *= thick;
  high *= thick;
  vec3 h = 0.5 * (high - low), m = (0.5 * (low + high) - c) / d, w = abs(h / d);
  float t = max(max(m.x - w.x, m.y - w.y), m.z - w.z), end = min(min(m.x + w.x, m.y + w.y), m.z + w.z);
  if (end <= t) return vec4(0.0);
  px = 2.0 * b.w / float(CRAFT_SIDE);
  float reach = 0.5 * length(h), e = max(0.0003, 0.7 * px);
  vec3 S = normalize(vec3(-0.55, 0.78, 0.62)) * R, F = normalize(vec3(0.9, 0.1, 0.35)) * R, V = -d;
  int phase = WALK, k = 0;
  vec3 x = vec3(0.0), n = vec3(0.0);
  float sun = 0.0, open = 1.0, shade = 1.0, s = 0.0;
  bool hit = false;
  [[dont_unroll]] for (int i = 0; i < 190 && phase != DONE; i++) {
    vec3 q = x, way = vec3(0.0);
    if (phase == WALK) q = c + d * t;
    else if (phase == SLOPE) {
      way = vec3(k == 0 || k == 3 ? 1.0 : -1.0, k == 1 || k == 3 ? 1.0 : -1.0, k >= 2 ? 1.0 : -1.0);
      q = x + e * way;
    } else if (phase == SHADOW) q = x + n * (2.0 * px) + S * s;
    else if (phase == OPEN) q = x + n * (0.06 * reach * float(k * k));
    float far = kindDist(kind, q / thick, seed, pose) * least;
    if (phase == WALK) {
      k++;
      if (far > 0.0002 + 0.35 * px && k < 130) {
        t += far * 0.8;
        if (t >= end) phase = DONE;
      } else if (far < 2.0 * px) {
        hit = true;
        x = q;
        phase = SLOPE;
        k = 0;
      } else phase = DONE;
    } else if (phase == SLOPE) {
      n += way * far;
      k++;
      if (k == 4) {
        n = normalize(n + vec3(0.0, 1e-9, 0.0));
        sun = max(dot(n, S), 0.0);
        k = 0;
        s = 4.0 * px;
        phase = sun > 0.0 ? SHADOW : OPEN;
        if (phase == OPEN) k = 1;
      }
    } else if (phase == SHADOW) {
      shade = min(shade, 0.5 + 9.0 * far / s);
      s += clamp(far, 0.02 * reach, 0.3 * reach);
      k++;
      if (k >= 18 || shade <= 0.01 || s > 2.0 * reach) {
        shade = clamp(shade, 0.0, 1.0);
        sun *= shade * shade * (3.0 - 2.0 * shade);
        phase = OPEN;
        k = 1;
      }
    } else if (phase == OPEN) {
      float r = 0.06 * reach * float(k * k);
      open -= 0.38 * max(r - far, 0.0) / r;
      k++;
      if (k > 3) phase = AGAIN;
    } else phase = DONE;  // the part and the place on it are those of x once more
  }
  if (!hit) return vec4(0.0);
  int made = gearPart;
  GearLook g = GearLook(vec3(0.0), 0.85, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
  [[dont_unroll]] for (int j = 0; j < 1; j++) g = kindLook(kind, x / thick, n, seed, px / most, pose);
  kindGlow(kind, a.w, g);
  n = normalize(n + g.bump);
  open = clamp(open, 0.12, 1.0);
  float smooth_ = square(1.0 - g.rough), power = 4.0 + 220.0 * smooth_ * smooth_;
  vec3 N = R * n, amb = mix(vec3(0.20, 0.17, 0.14), vec3(0.52, 0.56, 0.62), 0.5 + 0.5 * N.y);
  // things as dark as coal are lifted a little: nobody finds black on dark brown
  vec3 alb = g.alb + fine.w * vec3(0.05, 0.052, 0.056) * (1.0 - smoothstep(0.0, 0.10, dot(g.alb, vec3(0.33))));
  vec3 light = vec3(3.3, 2.95, 2.5) * sun + amb * open + vec3(0.42, 0.52, 0.66) * max(dot(n, F), 0.0) * open;
  vec3 col = alb * (1.0 - 0.75 * g.metal) * light + g.glow * 0.6;
  vec3 f0 = mix(vec3(0.04), alb, g.metal);
  float rim = raised(1.0 - max(dot(n, V), 0.0), 4.0);
  col += (f0 + (1.0 - f0) * rim * 0.5) * studio(reflect(vec3(0.0, 0.0, -1.0), N)) * open * (0.15 + 0.85 * g.metal) * (0.35 + smooth_) * 1.1;
  col += f0 * vec3(3.3, 2.95, 2.5) * sun * raised(max(dot(n, normalize(S + V)), 0.0), power) * smooth_ * (power + 8.0) * 0.03;
  col += vec3(0.30, 0.34, 0.40) * rim * open * 0.5;  // the edge stands out from what is behind it
  col = max(col, vec3(0.0));
  col = clamp((col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14), 0.0, 1.0);
  return vec4(raised(col, vec3(1.0 / 2.2)), 1.0);
}

void main() {
  ivec2 at = ivec2(gl_GlobalInvocationID.xy);
  int to = CRAFT_AT + int(pc.b) * CRAFT_ONE;
  if (pc.k == 1u) {
    [[dont_unroll]] for (int m = 1; m < 4; m++) {
      int side = CRAFT_SIDE >> m, n = 1 << m;
      if (at.x >= side || at.y >= side) continue;
      vec4 sum = vec4(0.0);
      [[dont_unroll]] for (int i = 0; i < n * n; i++) {
        ivec2 p = at * n + ivec2(i % n, i / n);
        vec4 v = unpackUnorm4x8(pc.g.CAVE.d[to + p.x + CRAFT_SIDE * p.y]);
        sum += vec4(v.rgb * v.a, v.a);
      }
      pc.g.CAVE.d[to + craftLevel(m) + at.x + side * at.y] = packUnorm4x8(vec4(sum.rgb / max(sum.a, 1e-4), sum.a / float(n * n)));
    }
    return;
  }
  at.y += 32 * int(pc.s);
  int from = CRAFT_ASK + 4 * int(pc.f);
  vec4 a = pc.g.UIV.d[from], b = pc.g.UIV.d[from + 1], fine = pc.g.UIV.d[from + 2], sum = vec4(0.0);
  [[dont_unroll]] for (int i = 0; i < 4; i++) {
    vec2 p = (vec2(at) + vec2(i & 1, i >> 1) * 0.5 + 0.25) / (0.5 * float(CRAFT_SIDE)) - 1.0;
    vec4 v = looked(vec2(p.x, -p.y), a, b, fine);
    sum += vec4(v.rgb * v.a, v.a);
  }
  pc.g.CAVE.d[to + at.x + CRAFT_SIDE * at.y] = packUnorm4x8(vec4(sum.rgb / max(sum.a, 1e-4), 0.25 * sum.a));
}
