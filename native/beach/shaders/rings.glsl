// the rings of the mesh round the camera: shared by the vertex shader and, on the planet, by the pass that works out their heights
#define SEG int(pc.g.opt[4].y)
// ring radii: every 5 cm near you, then 1.6 % apart to 60 m, then 3 % apart to the horizon. Triangles thinner than a pixel make the card shade that pixel again and again
float radius(int i) { if (MAP == 2) { float x = float(i) * PL.ring.w; return x <= 200.0 ? PL.ring.x * x / 200.0 : PL.ring.x * exp(PL.ring.y * (min(x, 290.0) - 200.0) + PL.ring.z * max(x - 290.0, 0.0)); } return i <= 200 ? 0.05 * float(i) : i <= 312 ? 10.0 * exp(0.016 * float(i - 200)) : 60.0 * exp(0.03 * float(i - 312)); }
float height(vec2 p) { float b = inWin(p) ? bil(pc.g.DS, p).x : MAP == 2 ? sandAt(p).x : sand0(p); return pc.k == 1u ? b : b + waterAt(p, b).x; }   // k = 1: the sea floor only
