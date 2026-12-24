// The way into a cave: boulders grown together, a hole between them that leads in along -z and is lost in the dark. Part of
// life.glsl. The box is that of lifeHalf; it stands on the ground, a little sunk in.
void lifeMouth(vec3 p, float seed) {
  float d = 1e3;
  vec3 q = p + 0.16 * (vec3(n3(p * 1.7 + seed), n3(p * 1.7 + seed + 31.0), n3(p * 1.7 + seed + 57.0)) - 0.5);
  [[dont_unroll]] for (int i = 0; i < 6; i++) {
    vec3 r = lifeRand(seed, 60 + i) - 0.5;
    vec3 c = i == 0 ? vec3(-1.85, 0.55, 0.0) : i == 1 ? vec3(1.85, 0.6, -0.1) : i == 2 ? vec3(-0.9, 2.15, -0.5) : i == 3 ? vec3(1.0, 2.2, -0.7)
             : i == 4 ? vec3(0.1, 1.2, -1.9) : vec3(0.0, 2.45, -0.2);
    vec3 s = i < 2 ? vec3(0.95, 1.55, 1.75) : i == 4 ? vec3(2.35, 1.75, 0.95) : vec3(1.35, 0.72, 1.45);
    vec3 e = q - c - 0.35 * r;
    e.xz = turned(e.xz, 1.2 * r.y);
    float b = lifeEgg(e, s * (0.92 + 0.22 * r.x));
    float k = clamp(0.5 + 0.5 * (d - b) / 0.22, 0.0, 1.0);
    d = mix(d, b, k) - 0.22 * k * (1.0 - k);
  }
  // beds and breaks in the rock
  float bed = p.y * 3.1 + 0.5 * n3(p * 0.9 + seed);
  if (d < 0.25) {
    d += 0.10 * (n3(p * 3.7 + seed) - 0.5) + 0.05 * abs(2.0 * fract(bed) - 1.0) * n3(p * vec3(2.0, 0.6, 2.0) + 9.0) - 0.02;
    d += 0.030 * (n3(p * 11.0 + seed) - 0.5) + 0.012 * (n3(p * 31.0) - 0.5);
  }
  // the hole: wider at the foot, and it bends a little
  vec3 h = p - vec3(0.10 * sin(1.7 * p.z + seed), 0.88, 0.0);
  float hole = length(vec2(h.x * (1.0 + 0.16 * h.y), h.y * 0.84)) - 0.98 + 0.12 * (n3(p * 2.9 + 5.0) - 0.5);
  hole = max(hole, -1.75 - p.z);
  float k = clamp(0.5 - 0.5 * (d + hole) / 0.12, 0.0, 1.0);
  d = mix(d, -hole, k) + 0.12 * k * (1.0 - k);
  lifeAdd(d * 0.72, LIFE_CLIFF, p);
}
