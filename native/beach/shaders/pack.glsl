// For shader packs (pack/translate.h): the same surfaces, without light. What the lighting below would have made of a white sky
// and no sun is their colour, and beside it goes which way they face, whether the sun reaches them, and how deep the water over
// them is. Compiled with PACK, as a second version of each shader that draws something of the world.
layout(location = 1) out vec4 packWay;  // the way it faces, how much of the sun reaches it
layout(location = 2) out vec4 packWet;  // metres of water before it as you look, kind (0 other, 1 leaves, 2 grass), fire, sky
vec3 packN = vec3(0.0, 1.0, 0.0);
float packSun = 1.0, packKind = 0.0, packFire = 0.0, packDeep = 0.0;

void packSeen(vec3 N, float sun, float kind) {
  packN = N;
  packSun = clamp(sun, 0.0, 1.0);
  packKind = kind;
}

// sun: already times how squarely it meets the surface
void packLit(vec3 N, float sun) { packSeen(N, sun / max(dot(N, pc.g.sun), 0.05), 0.0); }
