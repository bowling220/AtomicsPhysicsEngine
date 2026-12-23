// Wood under the knife. Part of life.glsl. A stick is a round of bark that flat cuts take away one stroke at a time: six faces,
// three rounds of them. pose = strokes made so far, the fraction being how far the present one has come, + 64 x what it becomes
// (0 a point, 1 a bow, 2 a thin shaft, 3 a club, 4 a handle, 5 notches in a handle). Survival::STROKES in survival.h and the hands in survival_play.inc count the same way.
const float BLANK_R = 0.0185, BLANK_TIP = 0.60;

// which way the face of stroke i looks (x, z), and from where to where the knife runs
vec2 carveFace(int i) {
  float a = 1.0472 * float(i % 6) + 0.35 * float(i / 6);
  return vec2(cos(a), sin(a));
}
vec2 carveRun(int what, int i) {
  float late = 0.030 * float((i * 5) % 3);
  if (what >= 4) return vec2(-0.20 + late, 0.20 + late);
  return what == 0 ? vec2(BLANK_TIP - 0.12 - 0.075 * float(i / 6) - late, BLANK_TIP + 0.01) : vec2(-0.42 + late, 0.42 + late);
}

// how far from the middle the face lies after round k = 1, 2, 3
float carveDepth(int what, int k, int i, float y) {
  float r = BLANK_R * (0.97 + 0.035 * sin(float(i) * 4.7));
  if (what == 0) return min(r * 1.02, r * clamp((BLANK_TIP + 0.055 * float(3 - k) - y) / 0.25, 0.0, 1.0) + 0.0007);
  if (what == 1) return r * (0.98 - (0.05 + 0.13 * smoothstep(0.06, 0.45, abs(y))) * float(k));
  // a club keeps its head: the cuts thin the grip
  if (what == 3) return r * (1.0 - 0.17 * float(k) * smoothstep(0.30, 0.0, y));
  if (what == 4) return r * (1.0 - (0.05 + 0.04 * smoothstep(0.02, 0.16, abs(y))) * float(k));
  if (what == 5) return r * 0.85;
  return r * (1.0 - 0.14 * float(k));
}

void lifeBlank(vec3 p, float seed, float pose) {
  int what = int(pose / 64.0);
  float done = pose - 64.0 * float(what), part = fract(done);
  int now_ = int(done);
  float y = p.y;
  vec3 q = p - vec3(0.004 * sin(y * 6.0 + seed), 0.0, 0.003 * sin(y * 8.3 + 2.0 * seed));
  // the club is a log's limb: thick towards its far end. The distance stays short of the truth
  float fat = what == 3 ? 1.0 + 1.3 * smoothstep(0.02, 0.38, y) : 1.0;
  q.xz /= fat;
  float knot = 0.0028 * max(1.0 - square((y + 0.16) / 0.022), 0.0) + 0.0024 * max(1.0 - square((y - 0.27) / 0.018), 0.0);
  float bark = length(q.xz) - BLANK_R - knot;
  if (bark < 0.01) bark += 0.0022 * (n3(p * vec3(260.0, 30.0, 260.0)) - 0.5);
  float cut = -1.0;
  [[dont_unroll]] for (int f = 0; f < 6; f++) {  // each face as deep as the last stroke on it left it
    [[dont_unroll]] for (int k = 0; k < 2; k++) {
      // the stroke before the last on this face reaches to where the last one has not been
      int i = f + 6 * ((now_ - f + 6) / 6 - k);
      if (i < 0 || i > now_ || i >= 18) continue;
      vec2 run = carveRun(what, i), n = carveFace(i);
      float edge = i == now_ ? mix(run.x, run.y, part) : 2.0;
      if (i == now_ && part <= 0.0) continue;
      // it dips in at its start, and the hand is never quite steady
      float in_ = smoothstep(run.x - 0.004, run.x + 0.030, y);
      float deep = carveDepth(what, i / 6 + 1, i, y) + 0.0005 * sin(y * 105.0 + float(i) * 2.1);
      float plane = dot(q.xz, n) - mix(BLANK_R + 0.006, deep, in_);
      cut = max(cut, y < edge ? plane : max(plane - 0.006, edge - y - 1.0));
    }
  }
  if (what == 5) {  // a smooth grip, and one ring more for every third stroke
    cut = length(q.xz) - BLANK_R * 0.86;
    bark = cut + 0.002;
    float at = clamp(floor((y + 0.075) / 0.030 + 0.5), 0.0, min(floor(done / 3.0), 5.0)) * 0.030 - 0.075;
    cut = max(cut, -(length(vec2(length(q.xz) - BLANK_R * 0.86, y - at)) - 0.0042));
    bark = cut;
  }
  float d = max(max(bark, cut), max(-0.62 - y, y - BLANK_TIP));
  if (what >= 4) d = max(d, abs(y) - 0.24);
  int made = cut > bark - 0.0011 ? LIFE_PALE : GEAR_BARK;
  if (y > BLANK_TIP - 0.002 || y < -0.618) made = GEAR_ENDGRAIN;
  lifeAdd(d * 0.8, made, q);
  // the shaving: it stands up before the edge and rolls itself in as it grows
  if (part > 0.04 && now_ < 18 && what != 5) {
    vec2 run = carveRun(what, now_), n = carveFace(now_);
    float at = mix(run.x, run.y, part);
    vec2 v = vec2(y - at, dot(q.xz, n) - carveDepth(what, now_ / 6 + 1, now_, at));
    float R = 0.0055 + 0.0060 * part;
    v -= vec2(0.002, R);
    float a = bearing(-v.y, -v.x), turn = 1.2 + 5.6 * part, side = dot(q.xz, vec2(-n.y, n.x));  // from the edge upward
    a = a < 0.0 ? a + 2.0 * PI : a;
    float strip = max(abs(length(v) - R * (1.0 - 0.09 * a)) - 0.0007, abs(side) - 0.0062);
    strip = max(strip, (a - turn) * R * 0.5);
    lifeAdd(strip * 0.6, LIFE_PALE, q);
  }
}

// a shaving on its own: a strip rolled up, bark on its back
void lifeChip(vec3 p, float seed) {
  vec3 h = lifeRand(seed, 71);
  float R = 0.0065 + 0.0055 * h.x, a = bearing(p.y, p.x) + PI, long_ = 2.2 + 3.6 * h.y;
  float r = length(p.xy) - R * (1.0 - 0.08 * a);
  float d = max(abs(r) - 0.0007, abs(p.z - 0.004 * sin(a)) - 0.0035 - 0.004 * h.z);
  d = max(d, (a - long_) * R * 0.5);
  lifeAdd(d * 0.6, r > 0.0 && h.z > 0.45 ? GEAR_BARK : LIFE_PALE, p);
}
