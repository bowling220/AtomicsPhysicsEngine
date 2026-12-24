// the rings of the mesh round the camera: shared by the vertex shader and, on the planet, by the pass that works out their
// heights
#include "ringsize.glsl"

// The mesh is denser than the ground or the screen can use in two places, and triangles that thin make the card shade the same
// pixels again and again. Near you the corners round a ring stand closer than the cells of the ground: there a triangle spans
// several segments, so its corners are no closer than a cell. Far off on level ground a ring is thinner on screen than a pixel:
// there pairs of rings become one, and round them a triangle spans two segments. Where a corner goes depends only on its own
// ring, so the strips on either side share it and meet without cracks; the triangles that come out flat cost nothing
float thinPx(int ring) {
  float r = radius(ring), h = max(pc.g.cam.y - pc.g.ST.d[1].x, 1.0);
  return h * (radius(ring + 1) - r) / max(r * r, 1e-4) * pc.g.fy * pc.g.res.y * 0.5;
}

int ringOf(int ring) {
  return (int(pc.g.res2.z) & 4) == 0 && ring > 1 && radius(ring) > 3.0 && thinPx(ring) < 0.5 ? ring & ~1 : ring;
}

int across(int ring) {
  float r = radius(ring), w = r * 2.0 * pc.g.azHalf / float(SEG);
  int f = 1;
  while (f < 8 && w * float(2 * f) <= DX * 1.01) f *= 2;
  if (r > 3.0 && thinPx(ring) < 0.7) f = max(f, 2);
  return f;
}

int segOf(int s, int ring) {
  if ((int(pc.g.res2.z) & 4) != 0) return s;
  int f = across(ring);
  return s >= SEG ? SEG : s / f * f;
}

// k = 1: the sea floor only
float height(vec2 p) {
  if (!inWin(p) || edgeOf(p) < SEAM) earthHere(p);
  float b = sandAt(p).x;
  return pc.k == 1u ? b : b + waterAt(p, b).x;
}

// far rings are wider than a steep wave front: average, or it turns into a saw. d: which way the ring looks, wide: how wide it is
float heightOver(vec2 p, vec2 d, float r, float wide) {
  int n = r > 6.0 && r < 60.0 && inWin(p) ? 3 : 1;
  float y = 0.0;
  [[dont_unroll]] for (int i = 0; i < n; i++)
    y += (n == 1 ? 1.0 : i == 0 ? 0.5 : 0.25) * height(p + d * 0.5 * wide * float(i == 2 ? -1 : i));
  return y;
}
