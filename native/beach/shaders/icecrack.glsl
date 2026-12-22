// How ice breaks. Every blow has a centre, a seed, how far its cracks have run and how wide the hole is. Cracks run out from the
// centre and are joined by rings of straight cracks, which cuts the ice into shards: the same shards for the drawing, the hole
// and the slabs that float in it. PL.ice[2k] = x, z, radius of the hole, how far the cracks have run. PL.ice[2k + 1] = seed,
// seconds since the blow, radius of the hole before the last break, seconds since that break
const float ICE_MARK = 917.0;  // stands in RK[4].w of a body that is ice

bool iceBody(int id) { return id >= 64 && id < 224 && pc.g.RK.d[id * 12 + 4].w == ICE_MARK; }

float iceHash(int a, int b, float seed) { return hash3(ivec2(a, b), 1201 + int(seed)).x; }

// from ring to ring the number of rays doubles, up to 96
int ringLevel(int j) { return min((j + 1) / 2, 4); }

float ringBase(int j) { return 0.13 * raised(1.62, float(j)); }

// the two rays sector s of level L lies between, in turns. A new ray splits the sector of the level below it, not quite in the
// middle
vec2 sectorRays(int s, int L, float seed) {
  int b = s >> L;
  float a0 = (float(b) + 0.55 * (iceHash(b, 50, seed) - 0.5)) / 6.0,
        a1 = (float(b + 1) + 0.55 * (iceHash((b + 1) % 6, 50, seed) - 0.5)) / 6.0;
  for (int l = 1; l <= L; l++) {
    int up = s >> (L - l + 1);
    float m = mix(a0, a1, 0.5 + 0.36 * (iceHash(up, 60 + l, seed) - 0.5));
    if (((s >> (L - l)) & 1) == 0) a1 = m;
    else a0 = m;
  }
  return vec2(a0, a1);
}

// the straight crack that closes ring j in sector s: which way it faces and how far it is from the centre
vec3 ringChord(int j, int s, float seed) {
  vec2 a = sectorRays(s, ringLevel(j), seed);
  float mid = 3.14159265 * (a.x + a.y) + 0.35 * (iceHash(s, 80 + j, seed) - 0.5);
  return vec3(cos(mid), sin(mid), ringBase(j) * (0.80 + 0.40 * iceHash(s, 90 + j, seed)) * cos(3.14159265 * (a.y - a.x)));
}

// its four sides (unit normal, distance); far_: how far its middle is from the centre
struct Shard {
  int j, s;
  vec3 side[4];
  float far_;
};

Shard shardOf(int j, int s, float seed) {
  Shard o;
  o.j = j;
  o.s = s;
  int L = ringLevel(j);
  vec2 a = sectorRays(s, L, seed) * 6.2831853;
  o.side[0] = vec3(sin(a.x), -cos(a.x), 0.0);
  o.side[1] = vec3(-sin(a.y), cos(a.y), 0.0);
  o.side[2] = ringChord(j, s, seed);
  if (j > 0) {
    vec3 c = ringChord(j - 1, s >> (L - ringLevel(j - 1)), seed);
    o.side[3] = -c;
    o.far_ = 0.5 * (c.z + o.side[2].z);
  } else {
    o.side[3] = vec3(-o.side[2].xy, 0.0);
    o.far_ = 0.5 * o.side[2].z;
  }
  return o;
}

Shard shardAt(vec2 q, float seed) {
  float a = fract(bearing(q.y, q.x) / 6.2831853 + 1.0);
  int b = int(a * 6.0);
  {
    vec2 r = sectorRays(b, 0, seed);
    if (a < r.x) b = (b + 5) % 6;
    else if (a >= r.y) b = (b + 1) % 6;
  }
  int s = b, L = 0;
  for (int j = 0; j < 10; j++) {
    int want = ringLevel(j);
    if (want > L) {
      L = want;
      vec2 r = sectorRays(2 * s + 1, L, seed);
      float x = a;
      if (x - r.x > 0.5) x -= 1.0;
      if (r.x - x > 0.5) x += 1.0;
      s = 2 * s + (x >= r.x ? 1 : 0);
    }
    vec3 c = ringChord(j, s, seed);
    if (dot(q, c.xy) < c.z || j == 9) return shardOf(j, s, seed);
  }
  return shardOf(9, s, seed);
}

// it has come loose
bool shardOut(Shard h, float hole, float seed) { return h.far_ < hole * (0.82 + 0.36 * iceHash(h.s, 110 + h.j, seed)); }
