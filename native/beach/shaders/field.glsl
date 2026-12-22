// What people and the sea left behind, grown from numbers: 36 driftwood, 37 a stretch of hedge, 38 a round bale of straw, 39
// small things on the beach (shells, starfish, weed). Driftwood is a LOG that lies still until somebody touches it (palm.glsl,
// wakeDrift in power.comp). Metres in the thing's own frame.
const ivec2 SMALL = ivec2(12, 10);

int hedgeCards(int d) { return d == 0 ? 3200 : d == 1 ? 900 : 260; }

ivec2 hedgeCore(int d) { return d == 0 ? ivec2(8, 10) : d == 1 ? ivec2(4, 6) : ivec2(2, 4); }

ivec2 baleSide(int d) { return d == 0 ? ivec2(8, 36) : ivec2(2, 16); }

ivec2 baleEnd(int d) { return d == 0 ? ivec2(4, 36) : ivec2(1, 16); }

int fieldCorners(int kind, int d) {
  if (kind == 36) return corners(logGrid(d == 0)) + 2 * corners(capGrid(d == 0));
  if (kind == 37) return corners(hedgeCore(d)) + 6 * hedgeCards(d);
  if (kind == 38) return corners(baleSide(d)) + 2 * corners(baleEnd(d));
  return corners(SMALL);
}

// height, half width and half length of what holds it
vec3 fieldBox(int kind) {
  return kind == 36   ? vec3(0.5, 0.4, 2.7)
         : kind == 37 ? vec3(1.9, 0.7, 2.7)
         : kind == 38 ? vec3(1.4, 0.7, 0.7)
                      : vec3(0.1, 0.3, 0.3);
}

// the outline of a hedge across: a from 0 to PI over the top; w: the place along it in the world, so that stretches meet
vec2 hedgeSide(float a, float w) {
  float lump = n3(vec3(w * 0.9, a * 1.3, 4.0)), fine = n3(vec3(w * 3.1, a * 4.0, 9.0)), c = cos(a), s = sin(a),
        wide = 0.40 + 0.20 * lump + 0.08 * fine, high = 1.28 + 0.34 * n3(vec3(w * 0.45, 2.0, 1.0)) + 0.14 * fine;
  return vec2(wide * sign(c) * raised(abs(c), 0.50), high * raised(max(s, 0.0), 0.42));
}
