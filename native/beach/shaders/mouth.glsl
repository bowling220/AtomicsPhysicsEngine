// The way into a cave: an outcrop of bedded rock that stands out of the hillside, fallen blocks and rubble before it, and in its
// face an opening with a passage whose floor falls away into the dark. Part of life.glsl. It looks along +z, down the hill; 0 is
// the ground at its middle, and the ground falls by `slope` for each metre towards +z (the thing's pose). Three forms by seed:
// 0 a low wide slot under a ledge, 1 a tall arch in a cliff, 2 a hollow with steps of rock going down.
//
// The hill goes on behind the opening and would cover the passage. gearwalk.glsl therefore says of what is seen through the
// opening that it lies no farther than the opening itself (mouthPortal), so that the ground behind cannot be drawn over it.

float mouthSmin(float a, float b, float k) {
  float h = max(k - abs(a - b), 0.0) / k;
  return min(a, b) - h * h * k * 0.25;
}

int mouthForm(float seed) { return int(seed) % 3; }

// half the width of the opening, its height, how high and how broad the rock stands
vec4 mouthSize(int form) {
  return form == 0 ? vec4(2.6, 2.1, 3.7, 4.4) : form == 1 ? vec4(2.0, 3.3, 4.9, 4.4) : vec4(1.9, 2.8, 3.7, 4.4);
}

// the floor of the passage
float mouthFloor(float z, int form, float slope) {
  if (form != 2) return max(min(0.04 - slope * max(z, 0.0), (z - 0.2) * 0.34), -1.9);
  // steps: the first at the ground in front, each a hand and a half lower than the last
  float top = 0.06 - slope * 3.8, u = (3.8 - z) * 1.5;
  if (u <= 0.0) return top;
  return max(top - 0.22 * (floor(u) + min(fract(u) * 3.0, 1.0)), -1.7);
}

// the air of the passage: under 0 inside it
float mouthHole(vec3 p, float seed, int form, float slope) {
  vec4 S = mouthSize(form);
  float back = max(-p.z, 0.0), x = p.x - 0.11 * back * back * (fract(seed * 0.37) < 0.5 ? -1.0 : 1.0);
  float narrow = 1.0 - 0.06 * clamp(0.5 - p.z, 0.0, 5.0);
  float fy = mouthFloor(p.z, form, slope), y = p.y - fy;
  float w = S.x * narrow, h = S.y * narrow;
  if (form == 0) w *= 1.0 - 0.10 * smoothstep(0.5, 2.0, y);
  vec2 q = vec2(x / w, max(y - 0.30 * h, 0.0) / (0.70 * h));
  if (form == 2) q.y *= smoothstep(2.4, 0.4, p.z);  // towards the front a trench, open to the sky
  // the slot is nearly square cornered, the arch round
  float l = form == 0 ? sqrt(length(q * q)) : length(q);
  float sec = (l - 1.0) * min(w, 0.75 * h);
  return max(max(sec, -y), max(-4.9 - p.z, p.z - (form == 2 ? 4.0 : 2.9)));
}

// which bed of the rock a place lies in
float mouthBed(vec3 p, float seed) { return p.y * 1.75 + 0.20 * p.x - 0.09 * p.z + 1.2 * n3(p * vec3(0.45, 0.8, 0.45) + seed); }

// a fallen block: its corners broken off
float mouthBlock(vec3 e, float size, vec3 r) {
  e.xz = turned(e.xz, 6.28 * r.x);
  e.xy = turned(e.xy, 0.9 * (r.y - 0.5));
  float k = boxTo(e, size * vec3(1.0, 0.58, 0.78), 0.035);
  k = max(k, dot(e, normalize(r - 0.5)) - size * 0.62);
  return max(k, dot(e, normalize(r.zxy - vec3(0.4, 0.2, 0.6))) - size * 0.70);
}

// roots that hang from the lip
float mouthRoots(vec3 p, vec4 S, float seed, float front) {
  const float EVERY = 0.40;
  float cell = floor(p.x / EVERY), top = S.y + 0.42;
  vec3 r = hash3(ivec2(int(cell) + 40, int(seed)), 1453);
  // no step may carry the ray past the next place's root
  float border = min(p.x - cell * EVERY, (cell + 1.0) * EVERY - p.x) + 0.07;
  if (r.x < 0.4 || abs((cell + 0.5) * EVERY) > S.x * 0.95) return border;
  float len = 0.25 + 1.25 * r.y * r.y, down = top - p.y;
  float x = (cell + 0.5) * EVERY + 0.07 * sin(down * 6.0 + r.z * 6.28) + 0.04 * sin(down * 17.0 + r.x * 6.28), z = front - 0.22 + 0.08 * r.z + 0.06 * sin(down * 4.3 + r.y * 9.0);
  float thick = (0.004 + 0.011 * r.z) * (1.0 - 0.7 * clamp(down / len, 0.0, 1.0));
  float d = length(vec3(p.x - x, max(max(-down, down - len), 0.0), p.z - z)) - thick;
  return min(d * 0.8, border);
}

void lifeMouth(vec3 p, float seed, float pose) {
  int form = mouthForm(seed);
  float slope = clamp(pose, 0.0, 0.8);
  vec4 S = mouthSize(form);
  float ow = S.x, oh = S.y, H = S.z, W = S.w;
  float g = -slope * p.z;  // the ground here
  // well clear of all of it: nothing more to ask
  float clear_ = max(max(p.y - (max(H, oh + 1.25) + 0.45), abs(p.x) - (ow + 4.9)), max(p.z - 5.0, -6.9 - p.z));
  if (clear_ > 0.3) {
    lifeAdd(clear_ * 0.70, LIFE_CLIFF, p);
    return;
  }
  // ---- the rock that stands out of the hill. The two flanks are one, mirrored and made unlike
  bool left = p.x < 0.0;
  vec3 r0 = lifeRand(seed, 50), r1 = lifeRand(seed, left ? 51 : 52);
  float d = lifeEgg(p - vec3(0.6 * r0.x - 0.3, 0.12 * H, -2.8), vec3(W, 0.84 * H, 2.9));
  d = mouthSmin(d, lifeEgg(vec3(abs(p.x), p.y, p.z) - vec3(ow + 1.28, 0.05 * H, -0.5 - 0.6 * r1.x),
                           vec3(1.72, H * (0.53 + 0.23 * r1.y), 1.95)), 0.5);
  d = mouthSmin(d, lifeEgg(p - vec3(1.8 * (r0.z - 0.5), 0.72 * H, -1.8), vec3(0.62 * W, 0.36 * H, 1.8)), 0.4);
  // round the hollow the rock comes forward on both sides, lower the farther out: the rim of the pit
  if (form == 2) {
    float out_ = clamp(p.z / 3.8, 0.0, 1.0);
    vec3 rim = vec3(abs(p.x) - (ow + 0.75), p.y - g, p.z - 1.7);
    d = mouthSmin(d, boxTo(rim, vec3(0.55 + 0.25 * r1.y, mix(1.35, 0.35, out_) + 0.2 * (r1.z - 0.5), 2.0), 0.3), 0.3);
  }
  // the lip: a slab that juts over the opening
  float jut = form == 0 ? 1.65 : form == 1 ? 1.25 : 1.15;
  d = mouthSmin(d, boxTo(p - vec3(0.3 * (r0.x - 0.5), oh + 0.62 + 0.10 * (r0.y - 0.5) * p.x, -0.45),
                         vec3(ow + 0.95, form == 0 ? 0.50 : 0.36, jut), 0.22), 0.25);
  // the neck that carries it: from the ground up into the lip, behind the opening, so that nothing of it can hang free
  d = mouthSmin(d, boxTo(p - vec3(0.0, 0.5 * (oh + 0.62) - 0.3, -1.55), vec3(ow + 0.75, 0.5 * (oh + 0.62) + 0.3, 0.95), 0.45), 0.35);
  // shoulders to both sides and a tail up the hill, half in the ground
  d = mouthSmin(d, lifeEgg(vec3(abs(p.x) - (ow + 2.0), p.y + slope * -0.8 - 0.05, p.z + 0.9 + 0.8 * r1.z),
                           vec3(2.0 + 0.5 * r1.y, 0.85 + 0.75 * r1.x, 2.3)), 0.7);
  d = mouthSmin(d, lifeEgg(p - vec3(1.2 * (r0.y - 0.5), slope * 4.0 + 0.15, -4.0), vec3(3.6, 1.25 + 0.8 * r0.z, 2.6)), 0.8);
  // ---- beds, joints and breaks: only near the rock, for they cost
  if (d < 0.30) {
    float bed = mouthBed(p, seed), lay = floor(bed), fr = bed - lay;
    float hard = fract(lay * 0.618 + seed * 0.137);
    float edge = smoothstep(0.0, 0.36, fr) * smoothstep(1.0, 0.64, fr);
    d -= (hard - 0.42) * 0.24 * edge;
    d += 0.022 * smoothstep(0.18, 0.0, min(fr, 1.0 - fr));
    float a = n3(p * 1.9 + seed);
    float u = p.x * 0.80 + p.z * 0.50 + 0.35 * a + hard * 3.0;
    float joint = abs(fract(u) - 0.5);
    // each block between two joints stands a little in or out; at the partings all come together again
    d += (0.065 * smoothstep(0.18, 0.0, joint) -
          0.10 * (fract(floor(u + 0.5) * 0.73 + lay * 0.41) - 0.5) * smoothstep(0.0, 0.25, joint)) * edge;
    d += 0.10 * (a - 0.5);
    // (finer breaks only from near by; farther off they are shading alone, mouthLook)
    if (d < 0.09 && px < 0.008) {
      d += 0.032 * (0.5 - abs(n3(p * 5.3) - 0.5) * 2.0);
      if (px < 0.004) d += 0.008 * (n3(p * 17.0) - 0.5);
    }
  } else d -= 0.19;  // no relief reaches farther than this
  // ---- earth and rubble banked against it, sunk into the ground at the edge
  float fall = length(vec2(p.x * 0.74, p.z + 0.9));
  float bank = (p.y - g - 0.62) * 0.7;
  if (bank < 0.15 && fall < 6.3) {
    float high = 0.95 * smoothstep(6.0, 2.8, fall) - 0.62 - 0.45 * max(fall - 4.2, 0.0);
    high -= 0.40 * smoothstep(ow + 0.7, ow - 0.6, abs(p.x)) * smoothstep(-1.2, 0.2, p.z);
    high += 0.30 * (n3(vec3(p.xz * 1.7, seed)) - 0.5) + 0.20 * max(n3(vec3(p.xz * 4.1, 3.0)) - 0.45, 0.0);
    d = mouthSmin(d, max(max((p.y - g - high) * 0.7, g - 1.1 - p.y), fall - 6.0), 0.18);
  } else d = min(d, max(max(bank, fall - 6.0), 0.1));
  // below the ground, where the passage runs
  float lid = form == 2 ? -0.10 : -0.03, under = max(max(abs(p.x) - (ow + 0.5), p.y - (min(g, 0.0) + lid)), max(-3.6 - p.z, -2.3 - p.y));
  if (under < d) {
    float front = form == 2 ? 3.6 : 0.5 + 1.1 * (n3(vec3(p.x * 1.7, seed, 0.5)) - 0.5);
    d = min(d, max(under, p.z - front));
  }
  // ---- what has broken off and lies before it: three blocks to a side
  if (p.y < g + 1.5 && p.z > -1.0 && abs(p.x) > ow * 0.72 - 0.7) {
    float side = left ? -1.0 : 1.0;
    float fallen = 1e3;
    [[dont_unroll]] for (int i = 0; i < 3; i++) {
      vec3 r = lifeRand(seed, (left ? 70 : 76) + i);
      float size = 0.22 + 0.55 * r.x * r.x;
      vec3 at = vec3(side * (ow * 0.72 + 0.25 + 2.2 * r.z), 0.0, 0.1 + 1.1 * float(i) + 0.9 * r.y);
      at.y = -slope * at.z + size * 0.30;
      vec3 q = p - at;
      float far = length(q) - size * 1.5;
      fallen = min(fallen, far > 0.25 ? far : mouthBlock(q, size, r));
    }
    if (fallen < 0.1 && px < 0.012) fallen += 0.05 * (n3(p * 7.0) - 0.5) + 0.015 * (n3(p * 23.0) - 0.5);
    // (the other side's blocks are beyond the middle)
    d = min(d, min(fallen, abs(p.x) + ow * 0.72 - 0.7));
  } else
    d = min(d, max(max(p.y - g - 1.0, max(-0.75 - p.z, ow * 0.72 - 0.6 - abs(p.x))), 0.12));
  // ---- scree: stones of all sizes strewn before it, one to a square, thinner the farther out
  float over = p.y - g;
  if (over < 0.45 && px < 0.035) {
    const float EACH = 0.62;
    vec2 cell = floor(p.xz / EACH);
    vec3 r = hash3(ivec2(cell) + ivec2(64 + int(seed) % 97, 64), 1459);
    vec2 in_ = p.xz - (cell + 0.5) * EACH;
    // (no step may carry the ray past the next square's stone)
    float stone = min(EACH * 0.5 - max(abs(in_.x), abs(in_.y)) + 0.08, 0.3);
    vec2 at = (cell + 0.5) * EACH;
    float amt = smoothstep(6.2, 2.0, length(vec2(at.x * 0.8, at.y - 0.3)));
    if (r.z < 0.75 * amt) {
      float size = 0.05 + 0.15 * r.x * r.x + 0.04 * amt;
      vec3 q = vec3(in_.x - (r.y - 0.5) * 0.18, p.y + slope * at.y - size * 0.22, in_.y - (r.x - 0.5) * 0.18);
      stone = min(stone, length(q) > size * 1.5 ? length(q) - size * 1.2 : mouthBlock(q, size, r.zxy));
    }
    d = min(d, stone);
  } else if (over >= 0.45)
    d = min(d, over - 0.37);
  // ---- the way in
  if (abs(p.x) < ow + 2.5 && p.y < oh + 1.0 && p.z < 4.5) {  // (only there is any of the passage)
    float hole = mouthHole(p, seed, form, slope);
    if (hole < 0.3 && hole > -0.5) hole += 0.28 * (n3(p * 1.7 + 5.0) - 0.5);
    d = max(d, -hole);
  }
  lifeAdd(d * 0.70, LIFE_CLIFF, p);
  if (px < 0.022 && p.y > oh - 1.6 && p.y < oh + 0.6 && abs(p.z - (jut - 0.67)) < 0.5 && abs(p.x) < ow + 0.4)
    lifeAdd(mouthRoots(p, S, seed, jut - 0.45), LIFE_CHAR, vec3(p.y, p.x, p.z));
}

// what is seen through the opening lies no farther than the opening, as far as the ground behind is concerned. c, d: the ray
// in the thing's frame, t: where it met something (or left the box). Returns the way along it that is to be written as its depth
float mouthPortal(vec3 c, vec3 d, float t, float seed, float pose) {
  int form = mouthForm(seed);
  float slope = clamp(pose, 0.0, 0.8);
  vec4 S = mouthSize(form);
  const float ZP = 0.7;  // the plane of the opening
  if (d.z < -1e-4 && c.z > ZP) {
    float tp = (ZP - c.z) / d.z, xx = c.x + d.x * tp;
    tp = (ZP + 0.35 * sin(xx * 3.3 + seed) + 0.22 * sin(xx * 8.1) - c.z) / d.z;
    if (tp < t && mouthHole(c + d * tp, seed, form, slope) < 0.12) t = tp;
  } else if (c.z <= ZP && mouthHole(c, seed, form, slope) < 0.3) t = min(t, 0.05);
  if (form == 2) {  // the hollow opens upwards too: through the ground before it
    float over = c.y + slope * c.z - 0.45, falls = d.y + slope * d.z;
    if (over > 0.0 && falls < -1e-4) {
      float tp = -over / falls;
      vec3 q = c + d * tp;
      if (tp < t && q.z > 0.0 && mouthHole(q - vec3(0.0, 0.45, 0.0), seed, form, slope) < 0.0) t = tp;
    }
  }
  return t;
}

// what the rock there looks like
void mouthLook(vec3 p, vec3 n, float seed, float pose, float foot, inout GearLook g, out float soil, out float mossy) {
  int form = mouthForm(seed);
  float slope = clamp(pose, 0.0, 0.8);
  vec4 S = mouthSize(form);
  float bed = mouthBed(p, seed), lay = floor(bed), fr = bed - lay;
  float hard = fract(lay * 0.618 + seed * 0.137), kin = fract(lay * 0.414 + seed * 0.071);
  vec3 w = p + seed;
  float a = n3(w * 2.3), b = n3(w * 7.3), fine = gearFine(w, 34.0, foot), grain = gearFine(w, 110.0, foot);
  // the same stone as below: beds of pale buff, ochre, grey and dark shale
  vec3 pale = kin < 0.42 ? vec3(0.36, 0.325, 0.26) : kin < 0.62 ? vec3(0.31, 0.23, 0.135) : vec3(0.245, 0.24, 0.225);
  vec3 col = mix(vec3(0.155, 0.14, 0.115), pale, smoothstep(0.2, 0.8, a * 0.5 + hard * 0.6));
  col = mix(col, vec3(0.085, 0.075, 0.062), smoothstep(0.30, 0.16, hard));
  col *= 0.60 + 0.50 * b + 0.45 * (fine - 0.5) + 0.35 * (grain - 0.5);
  col *= 1.0 - 0.45 * smoothstep(0.09, 0.0, min(fr, 1.0 - fr));
  col *= 1.0 - 0.18 * smoothstep(0.3, 0.0, abs(fract(bed * 4.0 + b) - 0.5)) * clamp(1.6 - foot * 40.0, 0.0, 1.0);
  // rust and black where water comes out of the partings and runs down
  float streak = n3(vec3(w.x * 4.5 + 0.7 * a, w.y * 0.35, w.z * 4.5));
  col = mix(col, vec3(0.25, 0.15, 0.075), 0.45 * smoothstep(0.58, 0.82, n3(w * vec3(1.3, 0.4, 1.3) + 9.0)));
  float damp = smoothstep(0.56, 0.74, streak) * smoothstep(0.6, -0.2, n.y);
  col = mix(col, vec3(0.045, 0.040, 0.032), 0.65 * damp);
  // lichen on the weathered faces: pale crusts and ochre freckles
  col = mix(col, vec3(0.36, 0.38, 0.31), 0.55 * smoothstep(0.60, 0.70, n3(w * 3.7 + 3.0)) * smoothstep(0.35, 0.65, grain));
  col = mix(col, vec3(0.30, 0.22, 0.06), 0.3 * smoothstep(0.72, 0.82, n3(w * 9.0 + 41.0)) * fine);
  g.alb = col;
  g.rough = 0.86;
  if (foot < 0.03) {  // small breaks, as shading (asked once, where the ray met the rock)
    vec3 q = w * 5.3, k_ = q + 0.0;
    float here = abs(n3(q) - 0.5);
    vec3 grad = vec3(abs(n3(k_ + vec3(0.2, 0, 0)) - 0.5), abs(n3(k_ + vec3(0, 0.2, 0)) - 0.5), abs(n3(k_ + vec3(0, 0, 0.2)) - 0.5)) - here;
    g.bump = (grad - n * dot(grad, n)) * 2.2;
  }
  // earth and pale stones at its foot
  float low = smoothstep(0.55, 0.15, p.y + slope * p.z + 0.25 * (a - 0.5));
  float stone = smoothstep(0.55, 0.66, n3(w * 11.0));
  g.alb = mix(g.alb, mix(vec3(0.075, 0.050, 0.030) * (0.6 + 0.8 * fine), col * 1.05, stone), low * smoothstep(0.2, 0.7, n.y));
  soil = 0.45 * smoothstep(0.55, 0.8, a) + 0.3 * low;
  // moss lies on the ledges and tops, and creeps down the damp streaks
  float cover = smoothstep(0.30, 0.75, n.y + 0.9 * (n3(w * 1.9) - 0.5) + 0.3 * (b - 0.5)) + 0.6 * damp * smoothstep(0.45, 0.65, a);
  mossy = clamp(cover, 0.0, 1.0) * smoothstep(0.30, 0.55, n3(w * 0.9 + 17.0));
  g.wet = max(damp * 0.7, 0.0);
  // the way in: ever darker the further it goes, nothing is left of the day after a few steps
  float hole = mouthHole(p, seed, form, slope);
  float in_ = smoothstep(0.75, 0.15, hole) * smoothstep(3.0, 1.6, p.z);
  if (in_ > 0.0) {
    float deep = max(0.4 - p.z + 1.3 * (n3(w * vec3(2.3, 1.0, 1.1)) - 0.5), 0.0) + 0.6 * max(-p.y - 0.2, 0.0);
    float dark = 1.0 - smoothstep(0.0, 4.4, deep);
    dark = mix(1.0, 0.012 + 0.988 * dark * dark, in_);
    g.alb *= dark;
    g.rough = 1.0;
    mossy *= smoothstep(0.35, 0.9, dark);
    soil *= dark;
    g.wet = mix(g.wet, 0.6, in_) * dark;
  }
}
