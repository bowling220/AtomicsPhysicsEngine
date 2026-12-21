// The planet's plants: what kinds there are, where they stand, and how to read assets/beach/plants.bin (made by
// tools/bake_plants.py), which holds the ferns, seedlings, clover and flowers. Everything bigger is grown by palm.glsl,
// broad.glsl and field.glsl. Nothing is stored per plant: a cell of the land always grows the same thing, so the drawing, the
// shadows and the collisions agree.
const int KINDS = 40, SLOTS = 16384;  // kinds in the file, instances each mesh can have on screen
const float TREE_CELL = 4.8;

bool palm(int kind) { return kind == 24 || kind == 25; }  // 24 a tall coconut palm, 25 a young one

// 26 cherry, 27 maple, 28 green broadleaf, 29 jungle giant, 30 birch, 31 bush, 32 fir, 33 bamboo, 34 cactus, 35 a lip of ice with
// icicles: broad.glsl grows them
bool broad(int kind) { return kind >= 26 && kind < 36; }

bool trunked(int kind) { return kind < 8 || kind >= 24 && kind != 31 && kind < 35; }

// 36 driftwood, 37 hedge, 38 bale, 39 beach litter: field.glsl
bool laid(int kind) { return kind >= 36 && kind < 40; }

bool fineGrass(int kind) { return kind >= 15 && kind <= 18; }

int grassSegments(int detail) { return detail == 0 ? 5 : 3; }

int grassVertices(int detail) { return (detail == 0 ? 30 : 13) * grassSegments(detail) * 6; }

// kinds: 0-2 fir, 3 small broadleaf, 4-5 young fir, 6 linden, 7 birch, 8 fallen trunk, 9 stump, 10-11 bush, 12-13 fern, 14
// seedling, 15-18 grass, 19 clover, 20 daisies, 21 dandelion, 22 poppy, 23 dead leaves radius at chest height (m)
const float TRUNK[10] = float[](0.26, 0.22, 0.24, 0.11, 0.07, 0.06, 0.36, 0.17, 0.0, 0.38);

float trunkOf(int kind) {
  return palm(kind)   ? 0.17
         : kind == 26 ? 0.19
         : kind == 27 ? 0.14
         : kind == 28 ? 0.25
         : kind == 29 ? 0.36
         : kind == 30 ? 0.12
         : kind == 32 ? 0.17
         : kind == 33 ? 0.55
         : kind == 34 ? 0.22
                      : TRUNK[kind];
}

// kind -1: nothing grows here. cut: its place in PL.cuts, -1: nobody has touched it
struct Plant {
  vec3 p;
  float size, yaw;
  int kind;
  vec3 h;
  int cut, wood;
};

// first vertex, how many, height, radius
vec4 meshOf(int kind, int detail) { return pc.g.TREE.d[1 + kind * 3 + detail]; }

Plant woodAt(int n) {  // place n in the table of the planet's trees
  vec4 v = pc.g.WOOD.d[n];
  Plant t;
  t.kind = v.w < 0.5 ? -1 : int(v.w) - 1;
  t.size = 0.5 + 2.0 * fract(v.w);
  t.p = vec3(v.x, v.y + PL.sea - 0.08, v.z);
  t.h = fract(vec3(v.y * 91.7, v.y * 37.3, v.y * 53.9));
  t.yaw = fract(v.y * 127.1) * 6.2832;
  t.cut = -1;
  // 40: driftwood that is a body now
  if (t.kind == 76 || t.kind > 35 && t.kind < 60) {
    float f = fract(v.w) * 256.0;
    t.yaw = floor(f) / 256.0 * 6.2832;
    t.size = 0.5 + fract(f);
    t.p.y += 0.08;
    if (t.kind == 76) t.kind = 40;
    return t;
  }
  // 64 and 65: a tall and a young palm that was chopped
  if (t.kind > 60) {
    t.kind -= 40;
    for (int k = 0; k < 64; k++)
      if (int(PL.cuts[k].x) == n + 1) {
        t.cut = k;
        break;
      }
    if (t.cut < 0) t.kind = -1;
  }
  return t;
}

int woodCell(ivec2 c) {
  int n = int(pc.g.opt[4].w);
  return 2 * ((c.x & (n - 1)) + n * (c.y & (n - 1)));
}

vec4 plantPix(int m, vec2 uv, int l) {
  vec4 h = pc.g.TREE.d[97 + m];
  int T = int(h.y), n = T >> l;
  uint at = floatBitsToUint(h.w) + uint((T * T - n * n) / 3 * 4);
  vec2 q = uv * float(n) - 0.5;
  ivec2 a = ivec2(floor(q)), b = (a + 1) & (n - 1);
  vec2 f = q - vec2(a);
  a &= n - 1;
  return mix(mix(unpackUnorm4x8(pc.g.TPX.d[at + uint(a.y * n + a.x)]), unpackUnorm4x8(pc.g.TPX.d[at + uint(a.y * n + b.x)]), f.x),
             mix(unpackUnorm4x8(pc.g.TPX.d[at + uint(b.y * n + a.x)]), unpackUnorm4x8(pc.g.TPX.d[at + uint(b.y * n + b.x)]), f.x),
             f.y);
}

vec3 unocta(vec2 p) {
  vec3 n = vec3(p.x, 1.0 - abs(p.x) - abs(p.y), p.y);
  if (n.y < 0.0) n.xz = (1.0 - abs(n.zx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.z >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}
