// What grows where, worked out once. The shape of the land and its climate change over tens of metres, so the ground near you
// does not ask the long formula (earthAt) at every pixel: a grid of half-metre cells centred on you keeps its answers, in TSH
// after the grids of landlight.glsl. It rolls with you in the same way, and lit.comp fills a cell when the place it holds
// changes. Only for what is smooth: not the height itself, nor the last few octaves of it, the ice or the layers of rock. Those
// still come from the formula. a cell: key | m | slope of m | climate xy | climate zw | near, calm | octaves 3 and 4 | octaves 5
// and 6
const int STORE = 3211264, STOREN = 256, STOREW = 8;
const float STORECELL = 0.5;

ivec2 storeOrigin() { return ivec2(floor(pc.g.cam.xz / STORECELL)) - STOREN / 2; }

int storeSlot(ivec2 w) {
  ivec2 s = w & (STOREN - 1);
  return STORE + STOREW * (s.y * STOREN + s.x);
}

uint storeKey(ivec2 w) {
  // the cell, the chart, the land (worn or not), which body, and the waterfalls it has been told of. Never 0
  uint h = uint(w.x) * 0x8da6b343u ^ uint(w.y) * 0xd8163841u ^ floatBitsToUint(PL.N.x) ^ floatBitsToUint(PL.N.z) * 0x9e3779b9u ^
           uint(int(pc.g.res2.z) & 64) * 0x01000193u ^ (LUNA ? 0x55555555u : 0u);
  for (int i = 0; i < int(PL.falls.x); i++)
    h = (h ^ floatBitsToUint(PL.fall[3 * i].x) ^ floatBitsToUint(PL.fall[3 * i].z)) * 0x01000193u;
  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;
  h *= 0x297a2d39u;
  h ^= h >> 15;
  return h | 1u;
}

void storeEarth(ivec2 w, Earth e) {  // right after earthAt for the middle of that cell
  int s = storeSlot(w);
  U1 b = pc.g.TSH;
  b.d[s] = storeKey(w);
  b.d[s + 1] = floatBitsToUint(e.m);
  b.d[s + 2] = packHalf2x16(chartSlope(e.mg));
  b.d[s + 3] = packHalf2x16(eClime.xy);
  b.d[s + 4] = packHalf2x16(eClime.zw);
  b.d[s + 5] = packHalf2x16(vec2(e.near, e.calm));
  b.d[s + 6] = packHalf2x16(vec2(eO[3], eO[4]));
  b.d[s + 7] = packHalf2x16(vec2(eO[5], eO[6]));
}

bool storedEarth(vec2 p, out Earth e) {  // sets eClime and eO[3..6] too, as earthAt does
  e = Earth(0.0, vec3(0.0), 0.0, vec3(0.0), 0.0, 0.0, vec2(0.0), 0.0);
  vec2 u = p / STORECELL - 0.5;
  ivec2 i = ivec2(floor(u)), a = i - storeOrigin();
  U1 b = pc.g.TSH;
  // one corner is enough: all of it is filled before the drawing starts
  if (min(a.x, a.y) < 0 || max(a.x, a.y) > STOREN - 2 || b.d[storeSlot(i)] != storeKey(i)) return false;
  vec2 t = u - vec2(i), g = vec2(0.0), q = g, o3 = g, o5 = g;
  vec4 c = vec4(0.0);
  float m = 0.0;
  for (int k = 0; k < 4; k++) {
    ivec2 d = ivec2(k & 1, k >> 1);
    int s = storeSlot(i + d);
    float w = (d.x == 1 ? t.x : 1.0 - t.x) * (d.y == 1 ? t.y : 1.0 - t.y);
    m += w * uintBitsToFloat(b.d[s + 1]);
    g += w * unpackHalf2x16(b.d[s + 2]);
    c += w * vec4(unpackHalf2x16(b.d[s + 3]), unpackHalf2x16(b.d[s + 4]));
    q += w * unpackHalf2x16(b.d[s + 5]);
    o3 += w * unpackHalf2x16(b.d[s + 6]);
    o5 += w * unpackHalf2x16(b.d[s + 7]);
  }
  e.y = e.m = m;
  e.mg = (PL.X * g.x + PL.Z * g.y) * PL.R;
  e.g = e.mg;
  e.near = q.x;
  e.calm = q.y;
  eClime = c;
  eO[3] = o3.x;
  eO[4] = o3.y;
  eO[5] = o5.x;
  eO[6] = o5.y;
  return true;
}
