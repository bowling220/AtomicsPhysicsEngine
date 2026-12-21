#version 460
#extension GL_GOOGLE_include_directive : require
// Fire, shock waves, beams, black holes, tornadoes and the skins of gravity fields, out of noise and geometry. The kinds are
// numbered as in powers.inc.
#include "shade.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) in vec3 vP;
layout(location = 2) in flat int vI;
layout(location = 0) out vec4 o;

bool ball(vec3 c, float R, vec3 d, out float a, out float b) {
  vec3 q = pc.g.cam - c;
  float m = dot(q, d), h = m * m - dot(q, q) + R * R;
  a = b = 0.0;
  if (h <= 0.0) return false;
  h = sqrt(h);
  a = max(0.0, -m - h);
  b = -m + h;
  return b > 0.0;
}

float puff(vec3 p) { return 0.58 * n3(p + 40.0) + 0.28 * n3(p * 2.3 + 45.0) + 0.14 * n3(p * 5.1 + 49.0); }

bool buried(vec3 p) { return inWin(p.xz) && p.y < sandAt(p.xz).x; }

vec3 fire(float t) {
  return vec3(5.0 * smoothstep(0.0, 0.35, t), 3.2 * smoothstep(0.15, 0.75, t), 2.0 * smoothstep(0.55, 1.0, t));
}

void show(vec3 c, float a, vec3 P) {
  if (a < 0.004) discard;
  o = vec4(finish(c, P), min(a, 1.0));
}

void main() {
  vec4 A = pc.g.powA[vI], B = pc.g.powB[vI], C = pc.g.powC[vI];
  int kind = int(A.w);
  float R = B.x, age = B.z, life = B.w, t0, t1, j = hash3(speckle(gl_FragCoord.xy), 83).x;
  vec3 d = normalize(vP - pc.g.cam);
  px = 0.05;
  cloudy = 1.0;
  vec3 lit = sunlight() * 0.35 + ambient() * 0.8;
  float fade = smoothstep(0.0, min(0.5, 0.2 * life), age) * smoothstep(life, life - min(0.6, 0.25 * life), age);
  if (kind == 22) {
    float x = abs(vQ.x);
    bool red = B.y < 0.5;
    float core = smoothstep(0.30, 0.12, x), halo = pow(max(0.0, 1.0 - x), 2.5) * (0.85 + 0.15 * sin(pc.g.time * 90.0));
    show(red ? vec3(9.0, 0.25, 0.10) * halo + vec3(9.0, 1.9, 1.2) * core : vec3(2.5, 4.5, 9.0) * halo + vec3(12.0) * core,
         (core + 0.75 * halo) * (red ? 1.0 : fade), vP);
    return;
  }
  if (kind == 23) {  // a stroke of lightning with two weaker branches
    float y = 0.5 * vQ.y + 0.5, sum = 0.0;
    for (int b = 0; b < 3; b++) {
      float to = 0.0, amp = 0.30, f = 4.0;
      for (int i = 0; i < 5; i++) {
        float q = y * f + C.w * 3.1 + float(b) * 17.0, k = floor(q);
        to +=
            amp *
            (mix(hash3(ivec2(int(k), i + 9 * b), 91).x, hash3(ivec2(int(k) + 1, i + 9 * b), 91).x, smoothstep(0.0, 1.0, q - k)) -
             0.5) *
            min(1.0, 5.0 * (1.0 - y));
        amp *= 0.62;
        f *= 2.2;
      }
      float l = abs(vQ.x - to * 1.6) * R;
      sum += (b == 0 ? 1.0 : 0.35 * step(y, 0.7)) * 0.10 / (l + 0.05) * smoothstep(1.0, 0.7, abs(vQ.x));
    }
    show(vec3(4.0, 5.0, 9.0) * sum, sum * exp(-age * 7.0) * (0.6 + 0.4 * sin(age * 120.0)), vP);
    return;
  }
  if (kind == 24) {
    // something burning on its way down: a head and a tail of fire and smoke
    vec3 ax = C.xyz - A.xyz;
    float L = length(ax);
    ax /= L;
    if (ball(A.xyz, R, d, t0, t1)) {
      vec3 P = pc.g.cam + d * t0, n = (P - A.xyz) / R;
      float q = puff(n * 2.2 + C.w), hot = smoothstep(0.35, 0.65, q) * (0.55 - 0.45 * dot(n, ax));
      show(mix(vec3(0.05, 0.045, 0.04) * lit, fire(0.5 + 0.5 * hot) * 1.5, clamp(hot * 1.6, 0.0, 1.0)), 1.0, P);
      return;
    }
    float y = dot(vP - A.xyz, ax) / L, q = puff(vec3(vQ.x * 2.0, y * 14.0 - pc.g.time * 7.0, C.w)),
          wide = y < 0.0 ? 0.48 * sqrt(max(0.0, 1.0 + y * L / (2.2 * R))) : mix(0.48, 0.95, sqrt(min(y, 1.0))),
          a = smoothstep(wide, 0.15 * wide, abs(vQ.x) + 0.5 * (q - 0.5)) * pow(clamp(1.0 - y, 0.0, 1.0), 1.4);
    y = max(y, 0.0);
    show(mix(fire(0.95 - 1.1 * y + 0.3 * q), vec3(0.16) * lit, smoothstep(0.25, 0.65, y)), a, vP);
    return;
  }
  if (kind == 26) {
    float l = length(vQ), an = atan(vQ.y, vQ.x),
          ray = pow(abs(sin(an * 3.0 + pc.g.time * 31.0)), 6.0) * pow(abs(sin(an * 2.0 - pc.g.time * 43.0)), 2.0),
          a = exp(-7.0 * l) + ray * exp(-3.5 * l) * 0.7;
    show(vec3(9.0, 5.0, 1.6), a * smoothstep(1.0, 0.6, l), vP);
    return;
  }
  if (kind >= 4 && kind <= 6) {
    if (!ball(A.xyz, R, d, t0, t1)) discard;
    vec3 col = kind == 4 ? vec3(0.45, 0.75, 1.0) : kind == 5 ? vec3(0.8, 0.45, 1.0) : vec3(0.35, 1.0, 0.75);
    float sum = 0.0;
    bool inside = t0 <= 0.0;
    for (int i = inside ? 1 : 0; i < 2; i++) {
      vec3 P = pc.g.cam + d * (i == 0 ? t0 : t1), n = (P - A.xyz) / R;
      if (buried(P)) {
        if (i == 0) discard;
        continue;
      }
      float rim = pow(1.0 - abs(dot(n, d)), 3.0), y = n.y + (kind == 5 ? 0.10 : -0.05) * pc.g.time,
            w = kind == 6 ? n3(n * 5.0 + 40.0 + 0.4 * pc.g.time) * 2.0 : y * 5.0 + 0.6 * n3(n * 3.0 + 40.0),
            band = smoothstep(0.75, 1.0, abs(fract(w) - 0.5) * 2.0),
            edge = inWin(P.xz) ? exp(-12.0 * max(0.0, P.y - sandAt(P.xz).x)) : 0.0;
      sum += (inside ? 0.35 : 1.0) * (0.04 + 0.55 * rim + 0.10 * band + 0.6 * edge);
    }
    show(col * 2.2 * mix(0.35, 1.0, clamp(dot(lit, vec3(0.3)), 0.0, 1.0)), sum * fade, pc.g.cam + d * max(t0, 0.5));
    return;
  }
  if (kind == 1) {
    // light bends round it: the ray is followed in steps through the disc of glowing matter
    float H = 0.42 * R * max(fade, 0.02), a = 0.0;
    vec3 p = pc.g.cam - A.xyz, v = d, sum = vec3(0.0), N = normalize(vec3(0.42, 1.0, 0.30));
    p += v * max(0.0, length(p) - 5.0 * R);
    bool fell = false;
    for (int i = 0; i < 64; i++) {
      float r = length(p);
      if (r < H) {
        fell = true;
        break;
      }
      if (r > 5.2 * R && dot(p, v) > 0.0) break;
      float st = clamp(0.16 * r, 0.03 * R, 0.5 * R);
      vec3 q = p + v * st;
      v = normalize(v - p / r * st * 1.72 * H / (r * r));
      float s0 = dot(p, N), s1 = dot(q, N);
      if (s0 * s1 < 0.0) {
        vec3 x = mix(p, q, s0 / (s0 - s1));
        float rr = length(x);
        if (rr > 1.9 * H && rr < 3.4 * R) {
          float an = atan(x.z, x.x) + 5.0 * pc.g.time / pow(rr / R + 0.3, 1.5),
                n = puff(vec3(cos(an) * 2.2, sin(an) * 2.2, rr / R * 5.0)),
                b = smoothstep(1.9 * H, 2.5 * H, rr) * pow(smoothstep(3.4 * R, H, rr), 1.6) * (0.35 + 1.1 * n),
                dop = 1.0 + 0.55 * dot(normalize(cross(N, x)), v);
          float cov = min(0.96, b * 2.2);
          sum += (1.0 - a) * mix(vec3(0.55, 0.06, 0.01), vec3(2.6, 1.25, 0.42), smoothstep(0.1, 0.9, b)) * (0.5 + 0.9 * n) * cov *
                 dop;
          a += (1.0 - a) * cov;
        }
      }
      p = q;
    }
    float c = length(cross(pc.g.cam - A.xyz, d)), ring = fell ? 0.0 : exp(-9.0 * max(0.0, c - 2.55 * H) / R) * fade * 0.35;
    sum += vec3(2.6, 1.7, 0.8) * ring;
    float cover = fell ? 1.0 : clamp(max(a, 0.9 * ring) + 0.55 * exp(-3.0 * max(0.0, c / H - 1.5)) * (1.0 - a), 0.0, 1.0);
    show(fell ? sum : sum / max(cover, 0.05), cover * smoothstep(5.0, 3.6, c / R), A.xyz);
    return;
  }
  if (kind == 2) {
    float H = 4.5 * R;
    vec3 q = pc.g.cam - A.xyz;
    float a = dot(d.xz, d.xz), b = dot(q.xz, d.xz), c = dot(q.xz, q.xz) - R * R * 0.9, h = b * b - a * c, sum = 0.0, sh = 0.0;
    if (h <= 0.0) discard;
    h = sqrt(h);
    t0 = max(0.0, (-b - h) / a);
    t1 = (-b + h) / a;
    if (t1 < 0.0) discard;
    if (d.y > 1e-3) t1 = min(t1, (H - q.y) / d.y);
    else if (d.y < -1e-3) t0 = max(t0, (H - q.y) / d.y);
    if (t1 <= t0) discard;
    float st = (t1 - t0) / 26.0;
    vec3 first = pc.g.cam + d * t0;
    for (int i = 0; i < 26 && sum < 0.97; i++) {
      vec3 P = pc.g.cam + d * (t0 + (float(i) + j) * st), e = P - A.xyz;
      if (e.y > H || buried(P)) continue;
      float y = max(e.y, 0.0) / H;
      vec2 bend = vec2(sin(3.0 * y + 1.3 * pc.g.time), cos(2.3 * y + 1.1 * pc.g.time)) * R * 0.16 * y, g = e.xz - bend;
      float l = length(g), core = R * (0.13 + 0.55 * y * y + 0.10 * exp(-9.0 * y)),
            w = atan(g.y, g.x) + 7.0 * mod(pc.g.time, 628.3) / (0.6 + l / R) - 9.0 * y,
            n = puff(vec3(cos(w) * 2.4, sin(w) * 2.4, y * 7.0 - 1.6 * mod(pc.g.time, 25.0)));
      float den = smoothstep(1.0, 0.55, l / core + 0.75 * (n - 0.5)) * smoothstep(1.0, 0.72, y) +
                  0.5 * smoothstep(0.9 * R, 0.1 * R, l) * exp(-14.0 * y) * n,
            da = (1.0 - sum) * (1.0 - exp(-den * st * 12.0 / R));
      sh += da * (0.45 + 0.75 * n + 0.2 * dot(normalize(e.xz + 1e-3), pc.g.sun.xz));
      sum += da;
    }
    show((sunlight() * 0.11 + ambient() * 0.34) * vec3(0.56, 0.47, 0.37) * sh / max(sum, 0.01), sum * fade, first);
    return;
  }
  if (kind == 21) {  // a shell of squeezed air: a pale rim that runs outwards
    float r = R * (1.0 + 8.0 * age / life);
    if (!ball(A.xyz, r, d, t0, t1)) discard;
    vec3 P = pc.g.cam + d * (t0 > 0.0 ? t0 : t1);
    if (buried(P)) {
      P = pc.g.cam + d * t1;
      if (buried(P)) discard;
    }
    float rim = pow(1.0 - abs(dot((P - A.xyz) / r, d)), 4.0);
    show(vec3(1.1, 1.0, 0.9) * (lit + 0.3), rim * 0.55 * pow(1.0 - age / life, 1.5), P);
    return;
  }
  // a ball of fire that cools to smoke, or the cloud of a great blast: stem, cap and skirt
  bool big = kind == 25;
  float k = age / life, sum = 0.0;
  vec3 col = vec3(0.0), C0 = A.xyz + vec3(0, big ? 1.1 * R : 0.45 * R, 0);
  if (!ball(C0, big ? 2.1 * R : 1.9 * R, d, t0, t1)) discard;
  int n = big ? 36 : 18;
  float st = (t1 - t0) / float(n), grown = 1.0 - exp(-age * (big ? 0.55 : 7.0));
  vec3 first = C0;
  for (int i = 0; i < n && sum < 0.98; i++) {
    vec3 P = pc.g.cam + d * (t0 + (float(i) + j) * st), e = (P - A.xyz) / R;
    if (buried(P)) break;
    float den, hot;
    if (big) {
      float y = e.y, up = 1.75 * grown, r = length(e.xz),
            cap = length(vec2(max(r - 0.42 * grown, 0.0), (y - up) * (y < up ? 1.5 : 1.15))) / (0.46 * grown + 0.03),
            stem = r / (0.13 + 0.10 * smoothstep(0.5, 0.0, y) + 0.06 * smoothstep(0.7 * up, up, y)) +
                   (y > up || y < 0.0 ? 9.0 : 0.0),
            skirt = length(vec2(r - 0.95 * grown, y * 3.2)) / (0.22 + 0.10 * grown);
      float nn = puff(vec3(e.x, e.y - 0.35 * age * (1.0 - 0.5 * grown), e.z) * 4.2 + C.w + 0.13 * age * (r - 0.42 * grown)),
            f = min(cap, min(stem, skirt + 0.25)) + 1.1 * (nn - 0.5);
      den = smoothstep(1.0, 0.6, f) * smoothstep(1.0, 0.65, k) * (skirt < min(cap, stem) ? 0.45 : 1.0);
      hot = exp(-age * 0.28) * (1.1 - 0.5 * min(cap, stem)) + 0.4 * (nn - 0.5);
    } else {
      e.y -= 0.55 * k;
      float r = length(e) / (0.25 + 1.0 * grown + 0.35 * k), nn = puff(e * 2.6 + C.w - vec3(0, 1.3 * k, 0));
      den = smoothstep(1.0, 0.55, r + 1.1 * (nn - 0.5)) * smoothstep(1.0, 0.35, k);
      hot = 1.25 - 3.1 * k - 0.6 * r + 1.0 * (nn - 0.4);
    }
    if (den <= 0.0) continue;
    if (sum == 0.0) first = P;
    float da = (1.0 - sum) * (1.0 - exp(-den * st * (big ? 9.0 : 7.0) / R)), up_ = 0.5 + 0.5 * dot(normalize(e + 1e-4), pc.g.sun);
    col += da * (fire(clamp(hot, 0.0, 1.0)) * smoothstep(0.02, 0.3, hot) +
                 vec3(0.30, 0.27, 0.24) * (sunlight() * 0.30 * up_ * up_ + ambient() * 0.55));
    sum += da;
  }
  show(col / max(sum, 0.01), sum, first);
}
