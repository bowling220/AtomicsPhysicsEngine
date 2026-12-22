// Where the gas of a blast is and how far it reaches at most, for the square that covers it and for the ray through it. A: place,
// kind; B: radius, strength, age, seconds it lasts (powers.inc). Kind 20 is a ball of fire that turns to smoke, 25 the cloud of a
// great blast
float blastWide(vec4 B) {
  return B.x * (0.30 + 0.70 * (1.0 - exp(-9.0 * B.z / sqrt(max(B.x, 0.3)))) + 0.32 * (1.0 - exp(-0.7 * B.z)));
}

vec4 blastBall(vec4 A, vec4 B) {
  if (int(A.w) == 25) return vec4(A.xyz + vec3(0, 1.1 * B.x, 0), 2.1 * B.x);
  vec3 drift = vec3(pc.g.wind.x, 0.0, pc.g.wind.y) * pc.g.wind.z * 0.16 * B.z * (1.0 - exp(-B.z));
  return vec4(A.xyz + drift + vec3(0, B.x * (0.30 + 1.05 * (1.0 - exp(-0.45 * B.z))), 0), 1.28 * blastWide(B));
}
