// The plants of Mossbrook: where they stand, and how to read assets/beach/trees.bin (made by tools/bake_trees.py).
// Nothing is stored per plant: a cell of the land always grows the same thing, so the drawing, the shadows and the collisions agree.
const int KINDS = 40, SLOTS = 16384;     // kinds in the file, instances each mesh can have on screen
const float TREE_CELL = 4.8, UNDER_CELL = 1.6, GRASS_CELL = 0.4;
bool palm(int kind) { return kind == 24 || kind == 25; }   // 24 a tall coconut palm, 25 a young one
bool broad(int kind) { return kind >= 26 && kind < 36; }   // 26 cherry, 27 maple, 28 green broadleaf, 29 jungle giant, 30 birch, 31 bush, 32 fir, 33 bamboo, 34 cactus, 35 a lip of ice with icicles: broad.glsl grows them
bool trunked(int kind) { return kind < 8 || kind >= 24 && kind != 31 && kind < 35; }
bool laid(int kind) { return kind >= 36 && kind < 40; }   // 36 driftwood, 37 hedge, 38 bale, 39 beach litter: field.glsl
bool fineGrass(int kind) { return kind >= 15 && kind <= 18; }
int grassSegments(int detail) { return detail == 0 ? 5 : 3; }
int grassVertices(int detail) { return (detail == 0 ? 30 : 13) * grassSegments(detail) * 6; }
// kinds: 0-2 fir, 3 small broadleaf, 4-5 young fir, 6 linden, 7 birch, 8 fallen trunk, 9 stump, 10-11 bush, 12-13 fern, 14 seedling, 15-18 grass, 19 clover, 20 daisies, 21 dandelion, 22 poppy, 23 dead leaves
const float TRUNK[10] = float[](0.26, 0.22, 0.24, 0.11, 0.07, 0.06, 0.36, 0.17, 0.0, 0.38);   // radius at chest height (m)
float trunkOf(int kind) { return palm(kind) ? 0.17 : kind == 26 ? 0.19 : kind == 27 ? 0.14 : kind == 28 ? 0.25 : kind == 29 ? 0.36 : kind == 30 ? 0.12 : kind == 32 ? 0.17 : kind == 33 ? 0.55 : kind == 34 ? 0.22 : TRUNK[kind]; }
struct Plant { vec3 p; float size, yaw; int kind; vec3 h; int cut, wood; };   // kind -1: nothing grows here. cut: its place in PL.cuts, -1: nobody has touched it

vec4 meshOf(int kind, int detail) { return pc.g.TREE.d[1 + kind * 3 + detail]; }   // first vertex, how many, height, radius

Plant treeAt(ivec2 c) {
  int per = NZ / 96; ivec2 k = ivec2(c.x, (c.y + 1000 * per) % per); Plant t; t.kind = -1; t.cut = -1; t.h = hash3(k, 301); vec3 h = hash3(k, 302); vec2 p = (vec2(c) + 0.5 + (t.h.xy - 0.5) * 0.72) * TREE_CELL; t.p = vec3(p.x, 0.0, p.y); t.yaw = h.x * 6.2832; t.size = 0.82 + 0.36 * h.y;
  if (p.x < 39.5 || p.x > 330.0) return t; float wood = smoothstep(72.0, 96.0, p.x), group = pnoise(p / 19.2 + vec2(11.0, 0.0), NZ / 384); if (t.h.z > mix(0.16 + 0.50 * smoothstep(0.35, 0.75, group), 0.86, wood)) return t;
  if (pondOff(p) < 8.3 || creekOff(p) < 2.3) return t; float r = h.z;
  t.kind = r < mix(0.28, 0.08, wood) ? 7 : r < mix(0.46, 0.14, wood) ? 6 : r < mix(0.62, 0.19, wood) ? 3 : r < mix(0.72, 0.36, wood) ? 4 + int(fract(r * 37.0) * 2.0) : r < mix(0.80, 0.40, wood) ? 8 + int(fract(r * 41.0) * 2.0) : int(fract(r * 53.0) * 3.0); return t;
}
Plant woodAt(int n) {                  // place n in the table of the planet's trees
  vec4 v = pc.g.WOOD.d[n]; Plant t; t.kind = v.w < 0.5 ? -1 : int(v.w) - 1; t.size = 0.5 + 2.0 * fract(v.w); t.p = vec3(v.x, v.y + PL.sea - 0.08, v.z); t.h = fract(vec3(v.y * 91.7, v.y * 37.3, v.y * 53.9)); t.yaw = fract(v.y * 127.1) * 6.2832; t.cut = -1;
  if (t.kind == 76 || t.kind > 35 && t.kind < 60) { float f = fract(v.w) * 256.0; t.yaw = floor(f) / 256.0 * 6.2832; t.size = 0.5 + fract(f); t.p.y += 0.08; if (t.kind == 76) t.kind = 40; return t; }   // 40: driftwood that is a body now
  if (t.kind > 60) { t.kind -= 40; for (int k = 0; k < 64; k++) if (int(PL.cuts[k].x) == n + 1) { t.cut = k; break; } if (t.cut < 0) t.kind = -1; }   // 64 and 65: a tall and a young palm that was chopped
  return t;
}
int woodCell(ivec2 c) { int n = int(pc.g.opt[4].w); return 2 * ((c.x & (n - 1)) + n * (c.y & (n - 1))); }
float landAt(vec2 p) { return p.x < LEN ? pc.g.M[pc.s].d[idx(ivec2(floor(p / DX)))].w : sand0(p); }   // the untouched ground: a tree stays up when you dig beside it

vec4 plantPix(int m, vec2 uv, int l) {
  vec4 h = pc.g.TREE.d[97 + m]; int T = int(h.y), n = T >> l; uint at = floatBitsToUint(h.w) + uint((T * T - n * n) / 3 * 4); vec2 q = uv * float(n) - 0.5; ivec2 a = ivec2(floor(q)), b = (a + 1) & (n - 1); vec2 f = q - vec2(a); a &= n - 1;
  return mix(mix(unpackUnorm4x8(pc.g.TPX.d[at + uint(a.y * n + a.x)]), unpackUnorm4x8(pc.g.TPX.d[at + uint(a.y * n + b.x)]), f.x), mix(unpackUnorm4x8(pc.g.TPX.d[at + uint(b.y * n + a.x)]), unpackUnorm4x8(pc.g.TPX.d[at + uint(b.y * n + b.x)]), f.x), f.y);
}
vec3 unocta(vec2 p) { vec3 n = vec3(p.x, 1.0 - abs(p.x) - abs(p.y), p.y); if (n.y < 0.0) n.xz = (1.0 - abs(n.zx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.z >= 0.0 ? 1.0 : -1.0); return normalize(n); }
