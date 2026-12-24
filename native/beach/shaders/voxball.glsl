// A voxel world as a ball: what is seen of it from high up and from other worlds. It asks for the same columns as the ground,
// one level that fits the pixel, and takes the slope from two neighbours.
#include "voxland.glsl"

// n: the place, S: the sun, both in the axes of the worlds. foot: metres a pixel covers there. Gives the light of the sun, of the
// sky, and what glows
void voxBall(int world, vec3 n, vec3 S, float foot, out vec3 alb, out vec3 N, out vec3 glow) {
  int k = clamp(int(ceil(log2(max(foot, 0.48) / 0.48))), 0, 12), z = 1 << k;
  ivec3 c = voxCellOf(n);
  int face = c.z, ax = face >> 1;
  ivec2 at = (c.xy >> k << k) + (z >> 1), other = ivec2(at.x + z > VOXN - 1 ? -z : z, at.y + z > VOXN - 1 ? -z : z);
  VoxCol v;
  float high[3];
  [[dont_unroll]] for (int i = 0; i < 3; i++) {
    VoxCol u = voxColumn(world, face, at.x + (i == 1 ? other.x : 0), at.y + (i == 2 ? other.y : 0), k);
    if (i == 0) v = u;
    high[i] = max(u.h, u.hi);
  }
  float wide = float(z) * 0.44, gx = clamp((high[1] - high[0]) / wide * sign(float(other.x)), -1.4, 1.4),
        gy = clamp((high[2] - high[0]) / wide * sign(float(other.y)), -1.4, 1.4);
  vec3 e1 = vec3(0.0), e2 = vec3(0.0);
  e1[(ax + 1) % 3] = 1.0;
  e2[(ax + 2) % 3] = 1.0;
  N = normalize(n - (e1 - n * dot(e1, n)) * gx - (e2 - n * dot(e2, n)) * gy);
  int m = v.hi > 0.0 ? v.over : v.mat;
  glow = vec3(0.0);
  alb = vec3(0.80, 0.85, 0.92);
  if (m == M_ICEBLUE) alb = vec3(0.34, 0.60, 0.75);
  else if (m == M_LAKE) alb = vec3(0.10, 0.27, 0.36);
  else if (m == M_GREYROCK) alb = mix(vec3(0.30), vec3(0.80, 0.85, 0.92), 0.45);
  else if (m == M_PINE) alb = vec3(0.22, 0.28, 0.27);
  else if (m == M_BASALT) alb = vec3(0.055, 0.050, 0.050);
  else if (m == M_ASH) alb = vec3(0.135, 0.115, 0.105);
  else if (m == M_OBSIDIAN || m == M_CHARRED) alb = vec3(0.02);
  else if (m == M_LAVA || m == M_CRYSTAL) {
    alb = vec3(0.03);
    glow = vec3(5.0, 1.15, 0.14);
  }
}
