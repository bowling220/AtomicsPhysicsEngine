// The land mesh is a fan of rings round the camera. How large each is, for whoever builds the mesh (rings.glsl) and whoever looks
// up how high the land stands in it (horizon.glsl)
#define SEG int(pc.g.opt[4].y)
const int MESH_AT = 2097152;  // where in TSH the heights of the corners begin

// ring radii: every 5 cm near you, then 1.6 % apart to 60 m, then 3 % apart to the horizon. Triangles thinner than a pixel make
// the card shade that pixel again and again
float radius(int i) {
  float x = float(i) * PL.ring.w;
  return x <= 200.0 ? PL.ring.x * x / 200.0
                    : PL.ring.x * exp(PL.ring.y * (min(x, 290.0) - 200.0) + PL.ring.z * max(x - 290.0, 0.0));
}
