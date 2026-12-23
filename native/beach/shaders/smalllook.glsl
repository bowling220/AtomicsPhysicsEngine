// The outline, colour and light of the small plants (small.glsl). vT: across (-1 to 1) and along (0 to 1) the leaf, vL: what it
// is and the kind of plant, vO: how open it stands, vH: the plant's own numbers and its height, vW: the leaf's own numbers and
// its side

// how much of the pixel lies inside an edge at 0, inside being above it; w: how fast f changes over a pixel
float inside(float f, float w) { return clamp(f / max(w, 1e-5) + 0.5, 0.0, 1.0); }

float leafWidth(float s) { return raised(max(sin(PI * raised(s, 0.80)), 0.0), 0.85); }

// into thirds round the middle: x across, y outwards
vec2 third(vec2 p) {
  float a = bearing(p.x, p.y), w = 2.0943951, r = length(p);
  a -= w * round(a / w);
  return r * vec2(sin(a), cos(a));
}

float frondCover(float x, float s) {
  const float MANY = 24.0;
  float ax = abs(x), wide = s < 0.10 ? 0.0 : (0.42 + 0.58 * smoothstep(0.10, 0.36, s)) * raised(max(1.0 - s, 0.0), 0.70);
  float u = s * MANY - 1.5 * ax, du = fwidth(s) * MANY + 1.5 * fwidth(ax), dx = fwidth(x);
  // leaflets, narrow towards their tips, with a saw edge
  float saw = 0.07 * abs(sin(ax * 30.0)) * clamp(1.0 - 12.0 * dx, 0.0, 1.0);
  float half_ = 0.47 * (1.0 - 0.75 * raised(ax / max(wide, 0.05), 2.5)) - saw, teeth = inside(half_ - abs(fract(u) - 0.5), du);
  teeth = mix(teeth, clamp(2.0 * half_, 0.0, 1.0), clamp(du * 1.6 - 0.4, 0.0, 1.0));  // too small to tell apart: their share
  return max(teeth * inside(wide - ax, dx), inside(0.030 * (1.2 - s) - ax, dx));
}

// the small flowers of a spike, in rows set between each other. x: from the middle of one, y: its random number, z: how high in
// it
vec3 florets(float x, float s) {
  float row = floor(s * 13.0), u = x * 1.5 + 0.5 * mod(row, 2.0) + 40.0, col = floor(u);
  vec3 h = hash3(ivec2(int(col), int(row) + 64 * int(vW.x * 900.0)), 941);
  vec2 p = vec2(u - col, fract(s * 13.0)) - 0.5 - 0.22 * (h.xy - 0.5);
  return vec3(length(p * vec2(1.0, 0.86)), h.z, p.y + 0.5);
}

float leafCover(int what, float x, float s) {
  vec2 p = vec2(x, 2.0 * s - 1.0);
  float r = length(p), dx = fwidth(x) + fwidth(s), a = bearing(p.x, p.y);
  switch (what) {
    case FROND: return frondCover(x, s);
    case STEM: return 1.0;
    case LEAF: return inside(leafWidth(s) - abs(x), dx);
    case CLOVER: {
      vec2 q = third(p);
      float notch = 0.30 * smoothstep(0.24, 0.0, abs(q.x)) * smoothstep(0.70, 1.0, q.y);
      return inside(1.0 - length((q - vec2(0.0, 0.53)) / vec2(0.47, 0.47)) - notch, 2.2 * dx);
    }
    case DAISY: {
      float petal = abs(fract(a * 17.0 / 6.2831853 + vW.x) - 0.5), w = 17.0 / 6.2831853 * dx / max(r, 0.2);
      float cut = mix(inside(0.45 * sqrt(max(1.0 - raised(r, 6.0), 0.0)) - petal, w), 0.85, clamp(w, 0.0, 1.0));
      return max(cut * inside(0.96 - r, dx), inside(0.36 - r, dx));
    }
    case DANDELION: return inside(0.86 + 0.10 * sin(a * 23.0 + 6.0 * vW.x) - r, dx);
    case SEEDS: {
      float rays = 0.5 + 0.5 * sin(a * 31.0 + 9.0 * r);
      return max(inside(0.16 - r, dx), (0.22 + 0.45 * rays * smoothstep(0.35, 0.95, r)) * inside(0.97 - r, dx));
    }
    case TOOTHED: {
      float tooth = fract(-s * 5.5), wide = (0.22 + 0.78 * smoothstep(0.0, 0.75, s)) * mix(0.30, 1.0, tooth);
      wide = mix(wide, 0.9, smoothstep(0.80, 0.86, s)) * sqrt(clamp((1.0 - s) * 8.0, 0.0, 1.0));
      return inside(wide - abs(x), dx);
    }
    case CORN: {  // a ring of trumpets with ragged mouths
      float t = abs(fract(a * 9.0 / 6.2831853 + vW.x) - 0.5) * 2.0;
      return inside((0.96 - 0.42 * t * t) * (0.93 + 0.07 * sin(a * 45.0)) - r, 1.5 * dx);
    }
    case BUTTER: return inside(0.97 - 0.30 * raised(abs(fract(a * 5.0 / 6.2831853 + vW.x) - 0.5) * 2.0, 5.0) - r, 1.3 * dx);
    case SPIKE: {  // whorls of small flowers, narrower to the tip
      float wide = (1.0 - 0.78 * s * s) * smoothstep(0.0, 0.06, s), see = clamp(1.6 - 26.0 * fwidth(s), 0.0, 1.0);
      vec3 f = florets(x / max(wide, 0.05), s);
      return max(inside(0.86 * wide - abs(x), fwidth(x)) * mix(0.80, inside(0.52 - f.x, 9.0 * fwidth(s)), see),
                 inside(0.07 - abs(x), fwidth(x)));
    }
    case PETAL: return inside(1.0 - length(vec2(x, (s - 0.52) / 0.50)) + 0.04 * sin(x * 13.0 + 20.0 * vW.x), 1.6 * dx);
  }
  float lobes = 0.80 + 0.20 * cos(s * 42.0 + abs(x) * 3.0) * step(0.5, vW.z);
  return inside(leafWidth(s) * lobes - abs(x), dx);
}

vec3 leafColour(int what, int kind, float x, float s, out float thin) {
  vec2 p = vec2(x, 2.0 * s - 1.0);
  float r = length(p), vein = abs(x), fine = clamp(1.0 - 6.0 * fwidth(s), 0.0, 1.0);
  // the green of the place, as for the grass: sourer in the jungle, paler among the cherries, dry in the desert
  vec3 green = mix(vec3(0.050, 0.088, 0.022), vec3(0.090, 0.125, 0.032), vW.x) *
               mix(vec3(0.86, 0.95, 0.88), vec3(1.16, 1.04, 0.88), vH.x);
  green *= mix(mix(vec3(1.0), vec3(0.68, 0.95, 0.70), PL.clime.y), vec3(0.95, 1.10, 0.85), PL.clime.z);
  thin = 1.0;
  switch (what) {
    case FROND: {
      if (kind == 22) return green * vec3(0.85, 0.95, 1.05);
      float old_ = smoothstep(0.80, 1.0, vW.y) * smoothstep(0.35, 0.9, s + 0.3 * vW.x);
      vec3 c = mix(green * mix(0.80, 1.15, s), vec3(0.210, 0.130, 0.045), 0.85 * old_);
      return mix(c, vec3(0.105, 0.075, 0.032), 0.8 * smoothstep(0.05, 0.02, vein));
    }
    case STEM: thin = 0.0; return kind == 14 ? vec3(0.105, 0.080, 0.050) : kind == 21 ? vec3(0.130, 0.120, 0.060) : green * 1.1;
    case CLOVER: {
      vec2 q = third(p);
      float mark = smoothstep(0.09, 0.03, abs(q.y - 0.62 + 0.55 * abs(q.x)));
      return mix(green * vec3(0.90, 1.12, 1.00), vec3(0.210, 0.270, 0.150), 0.55 * mark * fine) *
             (1.0 - 0.15 * smoothstep(0.03, 0.0, abs(q.x)));
    }
    case DAISY: {
      if (r < 0.36) return vec3(0.640, 0.400, 0.030) * (0.75 + 0.45 * n3(vec3(p * 13.0, vW.x)));
      return mix(vec3(0.60, 0.60, 0.57), vec3(0.75, 0.75, 0.73), smoothstep(0.35, 0.8, r));
    }
    case DANDELION: {
      float rays = 0.5 + 0.5 * sin(bearing(p.x, p.y) * 41.0 + 17.0 * r);
      return mix(vec3(0.640, 0.330, 0.010), vec3(0.760, 0.530, 0.020), 0.6 * rays * fine + 0.4 * smoothstep(0.2, 0.9, r));
    }
    case SEEDS: return r < 0.16 ? vec3(0.160, 0.120, 0.075) : vec3(0.62, 0.62, 0.60);
    case CORN:
      return mix(vec3(0.110, 0.030, 0.240), mix(vec3(0.035, 0.075, 0.470), vec3(0.090, 0.150, 0.620), vW.y),
                 smoothstep(0.25, 0.60, r));
    case BUTTER: return mix(vec3(0.420, 0.330, 0.020), vec3(0.740, 0.530, 0.015), smoothstep(0.10, 0.45, r));
    case SPIKE: {
      vec3 c = fract(vH.z) < 0.7 ? vec3(0.150, 0.070, 0.440) : vec3(0.500, 0.130, 0.330);
      vec3 f = florets(x / max((1.0 - 0.78 * s * s) * smoothstep(0.0, 0.06, s), 0.05), s);
      c = mix(c, mix(c * 0.55, c * 0.6 + vec3(0.20, 0.18, 0.22), smoothstep(0.25, 0.85, f.z)) * (0.75 + 0.5 * f.y), fine);
      return mix(c, green * 1.3, smoothstep(0.80, 1.0, s));
    }
    case PETAL: {
      vec3 c = mix(vec3(0.270, 0.012, 0.007), vec3(0.460, 0.048, 0.018), s) *
               (0.62 + 0.76 * n3(vec3(x * 14.0, s * 1.5, vW.x * 9.0)));
      return mix(c, vec3(0.018, 0.010, 0.014), smoothstep(0.24, 0.14, s));
    }
    case FALLEN: {
      vec3 c = vW.y < 0.45 ? vec3(0.150, 0.098, 0.052) : vW.y < 0.80 ? vec3(0.090, 0.062, 0.040) : vec3(0.250, 0.170, 0.070);
      thin = 0.3;
      return c * (0.75 + 0.5 * n3(vec3(x * 2.0, s * 7.0, 30.0 * vW.x))) * (1.0 - 0.30 * smoothstep(0.08, 0.02, vein));
    }
  }
  // a plain leaf: a pale middle vein, darker ones to the edge
  float ribs = smoothstep(0.35, 0.5, abs(fract(s * 8.0 - 1.6 * vein) - 0.5)) * fine;
  vec3 c = mix(green, green * vec3(1.55, 1.35, 1.30), smoothstep(0.09, 0.02, vein)) * (1.0 - 0.16 * ribs);
  return kind == 14 ? c * mix(vec3(1.0), vec3(1.45, 1.25, 0.90), smoothstep(0.5, 1.0, vW.y)) : c;
}

vec4 smallLit() {
  int what = vL.x, kind = vL.y;
  float x = vT.x, s = clamp(vT.y, 0.0, 1.0), cover = leafCover(what, x, s);
  px = max(length(dFdx(vP)), length(dFdy(vP)));
  float still = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715))));
  // nothing hangs in your face
  float near_ = distance(vP, pc.g.cam);
  if (near_ < 1.0 && kind < 15) cover *= smoothstep(0.15, 0.7, near_);
  CUT(cover < 0.04 + 0.92 * still)  // a half covered pixel is there in half of the frames
  CUTDONE;
#ifndef COVER
  float thin;
  vec3 alb = leafColour(what, kind, x, s, thin), V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN);
  if (dot(N, V) < 0.0) N = -N;
  vec2 lit = landLight(vP.xz);
  float sun = 0.0, through = 0.0;
  if (S.y > 0.01) {
    float v = lit.x * (0.35 + 0.65 * vO) * (near_ < 45.0 ? treeShadeAt(vP, 0.10) : treeShade1(vP, 0.2)), d = dot(N, S);
    packSeen(normalize(N + vec3(0.0, 1.5, 0.0)), v, 0.0);
    sun = v * max(d, 0.0);
    through = v * thin * max(-d, 0.0);
  }
  float sky = (0.30 + 0.70 * vO) * (0.60 + 0.40 * abs(N.y)) * lit.y;
  vec3 up = flatColour(vec3(0.3, 0.0, 0.6)) * (sunlight() * max(S.y, 0.0) * 0.5 + ambient());  // from the ground below
  vec3 col = alb / PI * (sunlight() * sun + ambient() * sky + up * 0.25 * (1.0 - 0.5 * vO) + fireLit(vP, N));
  bool flower = what == DAISY || what == PETAL || what == DANDELION || what == SEEDS || what >= CORN;
  col += alb * (flower ? vec3(1.0) : vec3(1.35, 1.45, 0.45)) / PI * sunlight() * through * 0.70;
  if (!flower && what != FALLEN) col += sunlight() * sun * 0.022 * raised(max(dot(N, normalize(S + V)), 0.0), 20.0);
  return vec4(col, 1.0);
#endif
}
