// What the powers do to loose things. powA: place and kind, powB: radius, strength, age and life in seconds, powC: a direction or
// far end, a random number. The first powN.x of them act here; the rest are only drawn (fx.frag). The kinds are numbered as in
// powers.inc.
const int HOLE = 1, TORNADO = 2, PULL = 3, FLOATS = 4, FLIP = 5, SHIELD = 6, WHIRL = 7, PARTING = 8, GEYSER = 9, VOLCANO = 10,
          HILL = 11, PIT = 12, FLOOD = 13, DRAIN = 14, QUAKE = 15, PUSH = 16;

bool anyPower() { return pc.g.powN.x > 0.5; }

// the wind inside a tornado standing at A: round it, towards it and up
vec3 twister(vec3 A, float R, float S, vec3 p) {
  vec2 d = A.xz - p.xz;
  float y = p.y - A.y, H = 4.5 * R, l = max(length(d), 0.05);
  if (y < -2.0 || y > H || l > 2.4 * R) return vec3(0.0);
  float core = R * (0.16 + 0.34 * max(y, 0.0) / H), q = l / core, around = S * (q < 1.0 ? q : 1.0 / q);
  vec2 u = d / l, t = vec2(-u.y, u.x);
  return vec3(0, S * 0.75 * exp(-0.18 * q * q) * smoothstep(H, 0.7 * H, y), 0) + vec3(t.x, 0, t.y) * around +
         vec3(u.x, 0, u.y) * S * 0.45 * smoothstep(0.8, 1.6, q) * smoothstep(0.6 * H, 0.0, y);
}

// light: 1 for a drop or a grain, less for heavy things. fall: what is left of gravity
vec3 powers(vec3 p, vec3 v, float light, inout float fall) {
  vec3 a = vec3(0.0);
  int n = int(pc.g.powN.x);
  for (int i = 0; i < n; i++) {
    vec4 A = pc.g.powA[i], B = pc.g.powB[i];
    vec3 C = pc.g.powC[i].xyz, d = A.xyz - p;
    float R = B.x, S = B.y, l = max(length(d), 0.02);
    int k = int(A.w);
    if (l > 12.0 * R + 4.0) continue;
    if (k == HOLE) {
      if (l < 8.0 * R) {
        vec3 u = d / l;
        float g = min(S * R * R / (l * l + 0.05 * R * R), 160.0) * smoothstep(8.0 * R, 5.0 * R, l);
        a += u * g + normalize(cross(vec3(0.15, 1, 0.1), u) + 1e-5) * 0.45 * g - v * 1.2 * smoothstep(2.5 * R, R, l);
        fall *= smoothstep(1.0 * R, 4.0 * R, l);
      }
    } else if (k == TORNADO) {
      vec3 w = twister(A.xyz, R, S, p);
      if (dot(w, w) > 0.01) a += (w - v) * mix(0.35, 5.0, light);
    } else if (k == PULL) {
      if (l < R) {
        a += d * 34.0 * min(1.0, 2.0 * light + 0.15) - v * 7.0;
        fall = 0.0;
      }
    } else if (k == FLOATS) {
      if (l < R) {
        fall = 0.0;
        a += vec3(0, 0.22, 0) - v * 0.25;
      }
    } else if (k == FLIP) {
      if (l < R) fall = -1.0;
    } else if (k == SHIELD) {
      if (l < R + 0.3 && l > 0.45 * R) {
        vec3 o = -d / l;
        a += o * max(0.0, 90.0 - 60.0 * dot(v, o));
      }
    } else if (k == WHIRL) {
      float q = length(d.xz);
      if (q < R && abs(d.y) < 2.0) {
        vec2 u = d.xz / max(q, 0.1), t = vec2(-u.y, u.x) * S * min(1.0, q / (0.25 * R)) + u * 0.35 * S;
        a.xz += (t - v.xz) * 1.4;
        a.y -= 3.0 * smoothstep(0.5 * R, 0.0, q);
      }
    } else if (k == QUAKE) {
      if (l < R) {
        vec3 h = hash3(ivec2(floor(p.xz * 1.5)), int(pc.t * 14.0));
        a += (h - vec3(0.5, 0.32, 0.5)) * S * vec3(1.5, 2.4, 1.5) * smoothstep(0.0, 0.4, B.z) * smoothstep(B.w, B.w - 1.0, B.z);
      }
    } else if (k == PUSH) {
      vec3 o = -d;
      if (l < R && dot(o, C) > 0.55 * l) a += (C + o / l * 0.35 + vec3(0, 0.15, 0)) * S * (1.0 - l / R) * max(light, 0.12);
    } else if (k == GEYSER) {
      if (length(d.xz) < 0.8 * R && d.y < 0.5 && d.y > -S * S / 22.0) a += vec3(2.0 * d.x, 34.0 * max(light, 0.3), 2.0 * d.z);
    }
  }
  return a;
}

bool swallowed(vec3 p) {
  for (int i = 0; i < int(pc.g.powN.x); i++)
    if (int(pc.g.powA[i].w) == HOLE && distance(pc.g.powA[i].xyz, p) < 0.30 * pc.g.powB[i].x) return true;
  return false;
}

// ---- marks cut into rock and ground. Each mark is one number: how deep (low half), and when it was burnt, in sixteenths of a
// second (high half, 0: cut cold) metres per mark on the ground, deepest mark (m); a rock has OCT x OCT marks over all its
// directions
const float FINE = 0.01, GROOVE = 0.04;
const int FN = NX * 5, OCT = 512, MAPS = 24, MAPW = OCT * OCT + 4;

int fineAt(ivec2 c) {
  c = (c + 100000 * FN) % FN;
  return c.x + FN * c.y;
}

uint markNow() { return uint(int(pc.g.time * 16.0) % 65535 + 1); }

uint mark(uint was, float deep, bool hot) {
  uint d = max(was & 65535u, uint(clamp(deep / GROOVE, 0.0, 1.0) * 65535.0));
  return d | (hot ? markNow() << 16 : was & 0xFFFF0000u);
}

float markHeat(uint m) {
  uint t = m >> 16;
  if (t == 0u) return 0.0;
  float age = float((int(markNow()) - int(t) + 65535) % 65535) / 16.0;
  return age > 30.0 ? 0.0 : exp(-age / 3.5);
}

// the ground of this cell has moved: its marks are gone
void unmark(ivec2 c) {
  for (int k = 0; k < 25; k++) pc.g.ETCH.d[fineAt(c * 5 + ivec2(k % 5, k / 5))] = 0u;
}

vec2 toOct(vec3 d) {
  d /= abs(d.x) + abs(d.y) + abs(d.z);
  vec2 q = d.y >= 0.0 ? d.xz : (1.0 - abs(d.zx)) * vec2(d.x >= 0.0 ? 1.0 : -1.0, d.z >= 0.0 ? 1.0 : -1.0);
  return q * 0.5 + 0.5;
}

vec3 fromOct(vec2 q) {
  q = q * 2.0 - 1.0;
  vec3 d = vec3(q.x, 1.0 - abs(q.x) - abs(q.y), q.y);
  if (d.y < 0.0) d.xz = (1.0 - abs(d.zx)) * vec2(d.x >= 0.0 ? 1.0 : -1.0, d.z >= 0.0 ? 1.0 : -1.0);
  return normalize(d);
}

// -1: nobody has cut this one
int rockMap(int id) {
  if (id >= 224) return -1;
  int s = int(pc.g.RK.d[id * 12 + 5].w) - 1;
  return s >= 0 && s < MAPS && pc.g.RMAP.d[s * MAPW] == uint(id + 1) ? s : -1;
}
