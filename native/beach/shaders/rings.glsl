// the rings of the mesh round the camera: shared by the vertex shader and, on the planet, by the pass that works out their heights
#define SEG int(pc.g.opt[4].y)
// ring radii: every 5 cm near you, then 1.6 % apart to 60 m, then 3 % apart to the horizon. Triangles thinner than a pixel make the card shade that pixel again and again
float radius(int i) { if (MAP == 2) { float x = float(i) * PL.ring.w; return x <= 200.0 ? PL.ring.x * x / 200.0 : PL.ring.x * exp(PL.ring.y * (min(x, 290.0) - 200.0) + PL.ring.z * max(x - 290.0, 0.0)); } return i <= 200 ? 0.05 * float(i) : i <= 312 ? 10.0 * exp(0.016 * float(i - 200)) : 60.0 * exp(0.03 * float(i - 312)); }
// The mesh is denser than the ground or the screen can use in two places, and triangles that thin make the card shade the same pixels again and
// again. Near you the corners round a ring stand closer than the cells of the ground: there a triangle spans several segments, so its corners are
// no closer than a cell. Far off on level ground a ring is thinner on screen than a pixel: there pairs of rings become one, and round them a
// triangle spans two segments. Where a corner goes depends only on its own ring, so the strips on either side share it and meet without cracks;
// the triangles that come out flat cost nothing
float thinPx(int ring) { float r = radius(ring), h = max(pc.g.cam.y - pc.g.ST.d[1].x, 1.0); return h * (radius(ring + 1) - r) / max(r * r, 1e-4) * pc.g.fy * pc.g.res.y * 0.5; }
int ringOf(int ring) { return (int(pc.g.res2.z) & 4) == 0 && ring > 1 && radius(ring) > 3.0 && thinPx(ring) < 0.5 ? ring & ~1 : ring; }
int across(int ring) { float r = radius(ring), w = r * 2.0 * pc.g.azHalf / float(SEG); int f = 1; while (f < 8 && w * float(2 * f) <= DX * 1.01) f *= 2; if (r > 3.0 && thinPx(ring) < 0.7) f = max(f, 2); return f; }
int segOf(int s, int ring) { if ((int(pc.g.res2.z) & 4) != 0) return s; int f = across(ring); return s >= SEG ? SEG : s / f * f; }
float height(vec2 p) { float b = inWin(p) ? bil(pc.g.DS, p).x : MAP == 2 ? sandAt(p).x : sand0(p); return pc.k == 1u ? b : b + waterAt(p, b).x; }   // k = 1: the sea floor only
