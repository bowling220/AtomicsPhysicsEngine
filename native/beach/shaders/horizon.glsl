// What stands behind a hill need not be drawn. The mesh of the land holds how high the land is in every direction and distance,
// so a few of its corners between the camera and a tree tell whether the land hides it.
#include "ringsize.glsl"

// is all of it hidden? foot: where it stands; high, wide: height and radius of what holds it. Only a yes has to be right
bool behindHill(vec3 foot, float high, float wide) {
  if ((int(pc.g.res2.z) & 64) != 0) return false;
  vec2 o = foot.xz - pc.g.cam.xz;
  float far = length(o);
  if (far < 20.0 + 2.0 * wide) return false;
  float top = (foot.y + high - far * far / (2.0 * PL.R) - pc.g.cam.y) / (far - wide);
  vec2 side = vec2(o.y, -o.x) * wide / far;
  for (int k = -1; k <= 1; k++) {
    vec2 q = o + side * float(k);
    float turn = bearing(q.x, q.y) - pc.g.azMid;
    turn -= 6.2831853 * round(turn / 6.2831853);
    float s = (turn / pc.g.azHalf * 0.5 + 0.5) * float(SEG);
    if (s < 0.0 || s >= float(SEG)) return false;
    bool hid = false;
    // rings that pass well in front of it
    for (int i = 24; i < 400; i += 5) {
      float r = radius(i);
      if (r > far - 1.5 * wide - 2.0) break;
      if (r < 4.0) continue;
      int at = MESH_AT + int(s) + (SEG + 1) * i;
      float y = min(uintBitsToFloat(pc.g.TSH.d[at]), uintBitsToFloat(pc.g.TSH.d[at + 1]));
      if ((y - r * r / (2.0 * PL.R) - pc.g.cam.y) / r > top + 0.004) {
        hid = true;
        break;
      }
    }
    if (!hid) return false;
  }
  return true;
}
