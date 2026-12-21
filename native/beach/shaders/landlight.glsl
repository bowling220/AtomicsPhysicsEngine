// The land's light on itself, out to the horizon: how much of the sun the land towards it leaves, and how much of the sky the
// land round it leaves (valleys and gullies see less). Three grids centred on you, 4, 24 and 144 m cells, 1, 6 and 37 km across,
// kept in TSH after the mesh's heights and filled by lit.comp. A cell holds its height over the sea, the key of the place it
// holds, and sun and sky in two halves. The grids roll with you: a cell is worked out again only when the place it holds changes,
// so walking on costs a row now and then.
const int LIT = 2621440, LITN = 256;  // where the grids start in TSH (after 10 MiB), cells along a side
const float LITCELL[3] = float[](4.0, 24.0, 144.0);

ivec2 litOrigin(int c) { return ivec2(floor(pc.g.cam.xz / LITCELL[c])) - LITN / 2; }

int litSlot(int c, ivec2 w) {
  ivec2 s = ((w % LITN) + LITN) % LITN;
  return LIT + 3 * (c * LITN * LITN + s.y * LITN + s.x);
}

// which place a cell holds: its cell on this chart, the grid, the chart, the land (worn or not) and which body. Never 0
uint litKey(int c, ivec2 w) {
  uint h = uint(w.x) * 0x8da6b343u ^ uint(w.y) * 0xd8163841u ^ uint(c + 1) * 0xcb1ab31fu ^ floatBitsToUint(PL.N.x) ^
           floatBitsToUint(PL.N.z) * 0x9e3779b9u ^ uint(int(pc.g.res2.z) & 64) * 0x01000193u ^ (LUNA ? 0x55555555u : 0u);
  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;
  h *= 0x297a2d39u;
  h ^= h >> 15;
  return h | 1u;
}

// at p on the chart: x, the sun the land leaves; y, the sky it leaves; 0 to 1. The finest grid that holds p gives the near land,
// the coarser ones the far: their sun is the least of theirs and their sky the product, each fading out over the last 12 cells of
// its grid the last answer: the ground asks for its sun and its sky at the same point
vec2 litAt = vec2(1e9), litWas;

vec2 landLight(vec2 p) {
  if ((int(pc.g.res2.z) & 128) != 0) return vec2(1.0);
  if (p == litAt) return litWas;
  vec2 r = vec2(1.0);
  U1 b = pc.g.TSH;
  for (int c = 0; c < 3; c++) {
    vec2 u = p / LITCELL[c] - 0.5;
    ivec2 i = ivec2(floor(u)), a = i - litOrigin(c);
    vec2 t = u - vec2(i);
    float edge = float(min(min(a.x, a.y), min(LITN - 2 - a.x, LITN - 2 - a.y)));
    if (edge < 0.0) continue;
    // one corner is enough: a grid fills all at once after a jump, and row by row only at its faded edge
    int s = litSlot(c, i);
    if (b.d[s + 1] != litKey(c, i)) continue;
    vec2 v = vec2(0.0);
    for (int k = 0; k < 4; k++)
      v += unpackUnorm2x16(b.d[litSlot(c, i + ivec2(k & 1, k >> 1)) + 2]) * ((k & 1) == 1 ? t.x : 1.0 - t.x) *
           ((k >> 1) == 1 ? t.y : 1.0 - t.y);
    float f = clamp(edge / 12.0, 0.0, 1.0);
    r.x = min(r.x, mix(1.0, v.x, f));
    r.y *= mix(1.0, v.y, f);
  }
  litAt = p;
  litWas = r;
  return r;
}
