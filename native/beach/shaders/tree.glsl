// The planet's plants: what kinds there are and where they stand. They are grown by palm.glsl, broad.glsl, field.glsl and
// small.glsl. Nothing is stored per plant: a cell of the land always grows the same thing, so the drawing, the shadows and the
// collisions agree.
const int KINDS = 40, SLOTS = 16384;  // kinds, and how many of each at each of three levels of detail can be on screen
// A plant between two levels of detail is in the list of both. Which pixels each of them gets is added to its size as BLENDS
// times q (the finer one, that leaves q / 16 of them) or 16 + q (the coarser one, that takes them)
const float BLENDS = 64.0;

// takes that out of a size again: 0 for the whole plant, below 0 for the finer one, above for the coarser one
float blendOf(inout float size) {
  int b = int(size / BLENDS);
  size -= BLENDS * float(b);
  return b == 0 ? 0.0 : b < 16 ? -float(b) / 16.0 : float(b - 16) / 16.0;
}

const float TREE_CELL = 4.8;

bool palm(int kind) { return kind == 24 || kind == 25; }  // 24 a tall coconut palm, 25 a young one

// 26 cherry, 27 maple, 28 green broadleaf, 29 jungle giant, 30 birch, 31 bush, 32 fir, 33 bamboo, 34 cactus, 35 a lip of ice with
// icicles: broad.glsl grows them
bool broad(int kind) { return kind >= 26 && kind < 36; }

bool trunked(int kind) { return kind >= 24 && kind != 31 && kind < 35; }

// 36 driftwood, 37 hedge, 38 bale, 39 beach litter: field.glsl
bool laid(int kind) { return kind >= 36 && kind < 40; }

bool fineGrass(int kind) { return kind >= 15 && kind <= 18; }

int grassSegments(int detail) { return detail == 0 ? 5 : 3; }

int grassVertices(int detail) { return (detail == 0 ? 30 : 13) * grassSegments(detail) * 6; }

// 12-14 and 19-23: small.glsl, 15-18 grass
// radius at chest height (m)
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
                      : 0.20;
}

// kind -1: nothing grows here. cut: its place in PL.cuts, -1: nobody has touched it
struct Plant {
  vec3 p;
  float size, yaw;
  int kind;
  vec3 h;
  int cut, wood;
};

// Most kinds have breeds, which share the build of their kind and differ in its numbers. The breed is the whole part of the
// plant's first random number, 0 for the common one:
//   26  cherry: 1 white plum, 2 jacaranda            27  maple: 1 ginkgo
//   28  oak: 1 weeping willow, 2 poplar, 3 umbrella acacia, 4 beech in autumn, 5 a dead tree, 6 baobab, 7 olive
//   30  birch: 1 aspen in autumn                     32  fir: 1 redwood, 2 Scots pine, 3 cypress, 4 larch in autumn
int breedOf(vec3 h) { return int(h.x); }

// fifty metres and more, in the old groves
bool redwood(int kind, vec3 h) { return kind == 32 && breedOf(h) == 1; }

float trunkAt(Plant t) {
  int b = breedOf(t.h);
  float k = t.kind == 32   ? b == 1   ? 6.6
                             : b == 2 ? 1.25
                                      : 0.95
            : t.kind == 28 ? b == 6   ? 4.6
                             : b == 1 ? 1.25
                             : b == 2 ? 0.85
                             : b == 3 ? 0.80
                                      : 1.0
                           : 1.0;
  return trunkOf(t.kind) * t.size * k;
}

Plant woodAt(int n) {  // place n in the table of the planet's trees
  vec4 v = pc.g.WOOD.d[n];
  float breed = floor(v.w * 0.01);
  v.w -= 100.0 * breed;
  Plant t;
  t.kind = v.w < 0.5 ? -1 : int(v.w) - 1;
  t.size = 0.5 + 2.0 * fract(v.w);
  t.p = vec3(v.x, v.y + PL.sea - 0.08, v.z);
  t.h = fract(vec3(v.y * 91.7, v.y * 37.3, v.y * 53.9));
  t.h.x = min(t.h.x, 0.999) + breed;
  t.yaw = fract(v.y * 127.1) * 6.2832;
  t.cut = -1;
  if (t.kind == 32 && t.size > 1.7) {
    t.h.x += 1.0;
    t.size = 0.85 + 0.7 * (t.size - 2.0);
  }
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
