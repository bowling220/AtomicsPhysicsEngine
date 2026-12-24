// What the branching trees of broad.glsl are made of, per pixel: bark, and cards that each show seven leaves or blossoms.
// Included by tree.frag. five round petals with a notch
float petals(vec2 q, float r, out float in_) {
  float l = length(q), a = bearing(q.y, q.x), w = abs(cos(2.5 * a));
  in_ = l / r;
  return r * (0.50 + 0.50 * sqrt(w)) * (1.0 - 0.10 * smoothstep(0.96, 1.0, w)) - l;
}

// a maple leaf
float lobes(vec2 q, float r) {
  float l = length(q), a = bearing(q.x, q.y), k = 0.62, n = clamp(floor(a / k + 0.5), -2.0, 2.0), d = abs(a - n * k) / (0.5 * k),
        long_ = 1.0 - 0.17 * abs(n);
  return r * long_ * mix(1.0, 0.36, raised(min(d, 1.6), 0.8)) - l;
}

// a pointed leaf
float blade_(vec2 q, float r, float slim) {
  float t = clamp(q.y / r * 0.5 + 0.5, 0.0, 1.0);
  return abs(q.y) > r ? -1.0 : slim * r * sqrt(t) * (1.0 - t) * 2.6 - abs(q.x);
}

// with round lobes
float oakLeaf(vec2 q, float r) {
  float t = clamp(q.y / r * 0.5 + 0.5, 0.0, 1.0);
  return abs(q.y) > r ? -1.0 : 0.46 * r * sqrt(t) * (1.0 - t) * 2.6 * (1.0 + 0.24 * cos(t * 23.0)) - abs(q.x);
}

// a spray of fir: a stem, twigs to both sides of it, and needles on all of them. Returns how much of the pixel it covers. foot:
// size of the pixel on the card
float firSpray(vec2 u, int key, float foot, out float tone) {
  const float GAP = 0.118, NEEDLE = 0.016;
  vec2 q = vec2(abs(u.x), u.y);
  float side = u.x > 0.0 ? 0.5 : 0.0, most = 0.0;
  tone = 0.5;
  for (int k = 0; k < 2; k++) {
    float along, off, len, id;
    if (k == 0) {
      along = q.y + 1.0;
      off = q.x;
      len = 1.96;
      id = 99.0;
    } else {
      float y0 = q.y - q.x * 0.78;
      id = floor(y0 / GAP + side);
      float at = (id + 0.5 - side) * GAP;
      off = (y0 - at) * 0.79;
      along = q.x * 1.27;
      len = 0.95 * (1.0 - 0.80 * smoothstep(-1.0, 1.0, at)) * (0.78 + 0.22 * hash3(ivec2(int(id), key + int(side * 4.0)), 935).y);
      if (at < -0.98 || at > 0.92) continue;
    }
    float reach = (k == 0 ? 0.052 : 0.046 * (0.80 + 0.35 * fract(id * 0.618))) * smoothstep(len, len - 0.10, along);
    if (along > len || reach <= 0.0) continue;
    float o = abs(off), n = along / NEEDLE - o / NEEDLE * 0.9 + (off > 0.0 ? 0.5 : 0.0),
          comb = (0.40 * (1.0 - 0.7 * o / reach) - abs(fract(n) - 0.5) + 0.10) * NEEDLE,
          cut = clamp((reach * (0.82 + 0.18 * hash3(ivec2(int(floor(n)), key), 933).x) - o) / foot + 0.5, 0.0, 1.0);
    float c = max(mix(clamp(comb / foot + 0.5, 0.0, 1.0), 0.62, smoothstep(0.25, 0.9, foot / NEEDLE)) * cut,
                  clamp(((k == 0 ? 0.007 : 0.0035) - o) / foot + 0.5, 0.0, 1.0));
    if (c > most) {
      most = c;
      tone = o < (k == 0 ? 0.007 : 0.0035) ? -1.0 : 0.25 + 0.75 * o / reach;
    }
  }
  return most;
}

// bark: plates between fissures that run up the trunk. w: the place in cells, as barkCells gives it. The height, 0 in a fissure
// to 1 on a plate
vec3 barkCells(vec3 q, vec3 squash) {
  return q * squash + 1.10 * (vec3(n3(q * 11.0), n3(q * 6.0 + 7.0), n3(q * 11.0 + 21.0)) - 0.5) +
         0.35 * (vec3(n3(q * 41.0), n3(q * 30.0 + 7.0), n3(q * 41.0 + 21.0)) - 0.5);
}

float barkPlates(vec3 w, out vec3 id) {
  vec3 u;
  return smoothstep(0.0, 0.26, cellsAt(w, u, id));
}

// the same step along the surface in the tree's own frame q as D is in the world. Found from the pixels beside this one
vec3 inFrame(vec3 D, vec3 q) {
  vec3 a = dFdx(vP), b = dFdy(vP);
  float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), da = dot(D, a), db = dot(D, b), det = max(aa * bb - ab * ab, 1e-18);
  vec3 r = (dFdx(q) * (da * bb - db * ab) + dFdy(q) * (db * aa - da * ab)) / det;
  return r * min(1.0, 1.3 * length(D) / max(length(r), 1e-6));
}

vec3 bumped(vec3 N, vec3 P, float h) {
  vec3 dx = dFdx(P), dy = dFdy(P), q1 = cross(dy, N), q2 = cross(N, dx);
  float det = dot(dx, q1);
  vec3 g = (q1 * dFdx(h) + q2 * dFdy(h)) * sign(det) / max(abs(det), 1e-9);
  return normalize(N - g * min(1.0, 1.4 / max(length(g), 1e-4)));
}

vec4 broadLit() {
  vec3 V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN), alb;
  px = max(length(dFdx(vP)), length(dFdy(vP)));
  int style = vL.y - 26, breed = int(vH.x);
  bool tall_ = style == 6 && breed == 1;  // a redwood
  float tint = fract(vH.x);
  float dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715)))), open = vO,
        thin = 0.0, shine = 0.04, rnd = vH.z, far = distance(vP, pc.g.cam),
        snowy = snowHere(vH.w - PL.sea + 25.0);  // it lies on trees where it lies on the ground, and a little lower
#ifdef COVER
  if (vL.x == 0 || vL.x == 2) CUTDONE;
#endif
  if (vL.x == 2) {  // icicles and the ice they hang from
    cloudy = cloudLight(vP);
    vec2 lit = landLight(vP.xz);
    float v = S.y > 0.01 ? vS * lit.x : 0.0;
    vec3 sunC = sunlight(), amb = ambient() * lit.y, c = iceRod(N, V, S, vW.xyz, 2.0 * vW.w, sunC, v, amb);
    if (style == 9)
      c = mix(mix(c,
                  mix(vec3(0.36, 0.54, 0.62), vec3(0.66, 0.78, 0.84), n3(vW.xyz * vec3(3.0, 11.0, 3.0))) / PI *
                      (sunC * v * (0.35 + 0.65 * max(dot(N, S), 0.0)) + amb * (0.7 + 0.3 * N.y)),
                  0.72),
              snowCol(SNOWC * 1.15, N, V, S, vP.xz, sunC, v, amb), smoothstep(0.05, 0.45, N.y + 0.3 * (n3(vW.xyz * 9.0) - 0.5)));
    return vec4(c, 1.0);
  }
  if (vL.x == 0) {
    float fine = clamp(1.5 - px / 0.004, 0.0, 1.0), seen = clamp(1.5 - px / 0.02, 0.0, 1.0);
    vec3 q = vec3(vW.xyz);
    float broad = n3(q * 3.0), h;
    // cherry: dark satin skin with pale level stripes
    if (style == 0) {
      alb = mix(vec3(0.085, 0.055, 0.045), vec3(0.175, 0.125, 0.105), broad);
      h = smoothstep(0.60, 0.78, n3(vec3(q.x * 5.0, q.y * 46.0, q.z * 5.0)));
      alb = mix(alb, vec3(0.30, 0.22, 0.17), 0.55 * h * seen);
      shine = 0.12;
    }
    // birch
    else if (style == 4) {
      alb = mix(vec3(0.43, 0.40, 0.35), vec3(0.62, 0.60, 0.56), 0.6 * broad + 0.4 * n3(q * vec3(9.0, 30.0, 9.0)));
      if (seen > 0.0) alb *= 1.0 - 0.42 * seen * smoothstep(0.64, 0.74, n3(q * vec3(16.0, 125.0, 16.0)));
      h = smoothstep(0.64, 0.70, 0.75 * n3(vec3(q.x * 7.0, q.y * 24.0, q.z * 7.0) + 5.0) + 0.25 * n3(q * 60.0));
      float foot_ = smoothstep(1.4, 0.1, vP.y - vH.w);
      h = max(h, smoothstep(0.50, 0.62, 0.55 * foot_ + 0.45 * n3(q * vec3(26.0, 9.0, 26.0))));
      alb = mix(alb, vec3(0.050, 0.044, 0.040) * (0.6 + 0.8 * n3(q * 90.0)), h * vW.w);
      alb = mix(alb, vec3(0.10, 0.07, 0.055), 1.0 - vW.w);
    }
    // bamboo: smooth, with a pale ring under every joint
    else if (style == 7) {
      float k = abs(fract(vW.w * 22.0 + 0.5) - 0.5);
      alb = mix(vec3(0.135, 0.190, 0.045), vec3(0.270, 0.250, 0.085), smoothstep(0.35, 0.95, rnd + 0.2 * broad));
      alb *= 1.0 - 0.45 * smoothstep(0.05, 0.02, k);
      alb = mix(alb, vec3(0.42, 0.44, 0.34), 0.5 * smoothstep(0.10, 0.04, k) * smoothstep(0.02, 0.05, k));
      shine = 0.45;
    } else if (style == 8) {
      float rib = 0.5 + 0.5 * cos(vT.y * 6.2832 * 14.0);
      alb = mix(vec3(0.058, 0.092, 0.040), vec3(0.120, 0.165, 0.070), rib) * (0.85 + 0.3 * broad);
      alb = mix(alb, vec3(0.20, 0.155, 0.095), smoothstep(0.55, 0.0, vP.y - vH.w - 0.25 * broad));
      open *= 0.55 + 0.45 * rib;
      float spot = step(0.90, rib) * smoothstep(0.30, 0.18, abs(fract(vW.y * 17.0 + floor(vT.y * 14.0) * 0.5) - 0.5));
      alb = mix(alb, vec3(0.58, 0.52, 0.38), spot * seen);
      shine = 0.12;
    } else {  // oak and the giants: deep fissures; fir: small reddish scales
      bool fir = style == 6;
      vec3 id, n = normalize(vN),
               squash = 1.0 / (tall_               ? vec3(0.085, 1.30, 0.085)
                               : fir && breed == 2 ? vec3(0.036, 0.130, 0.036)
                               : fir               ? vec3(0.022, 0.066, 0.022)
                                                   : vec3(0.034, 0.24, 0.034)),
               w = barkCells(q, squash);
      float tall = tall_ ? 0.045 : fir ? 0.005 : 0.020, deepen = clamp(1.7 - px / 0.0035, 0.0, 1.0);
      if (deepen > 0.0) {  // the ray goes down into the fissures
        vec3 at, go = inFrame(slideOf(n, V), q), sunny = inFrame(slideOf(n, S), q);
        float down;
        tall *= deepen;
        RELIEF(10, go, tall, barkPlates(w + at * squash, id))
        if (dot(n, S) > 0.05) {
          RELIEFSUN(4, at, sunny, tall, barkPlates(w + at * squash, id)) reliefSun = mix(1.0, reliefSun, deepen);
        }
        q += at;
        w += at * squash;
      }
      float big = barkPlates(w, id), grain = 0.5, see = clamp(1.6 - px / 0.010, 0.0, 1.0);
      if (see > 0.0) grain = 0.6 * n3(q * vec3(95.0, 21.0, 95.0)) + 0.4 * n3(q * vec3(210.0, 90.0, 210.0) + 9.0);
      h = mix(0.48, big * (0.50 + 0.50 * grain), see);
      // grey green lichen
      vec3 low = fir ? vec3(0.054, 0.037, 0.028) : vec3(0.026, 0.021, 0.017),
           top = fir ? mix(vec3(0.078, 0.053, 0.041), vec3(0.112, 0.088, 0.073), 0.5 * id.x + 0.5 * broad)
                     : mix(vec3(0.072, 0.062, 0.051), vec3(0.116, 0.106, 0.092), 0.35 * id.x + 0.65 * broad);
      if (style == 2 && breed == 5) {  // long dead: the bark is off, the wood silver
        low = vec3(0.060, 0.052, 0.045);
        top = mix(vec3(0.200, 0.188, 0.172), vec3(0.290, 0.278, 0.260), broad);
      } else if (style == 2 && breed == 6) {  // a baobab's smooth hide
        low = vec3(0.110, 0.088, 0.076);
        top = mix(vec3(0.175, 0.145, 0.128), vec3(0.235, 0.205, 0.185), broad);
      } else if (style == 2 && breed == 4) {  // a beech is smooth and grey
        low = vec3(0.090, 0.088, 0.080);
        top = mix(vec3(0.130, 0.130, 0.120), vec3(0.185, 0.185, 0.172), broad);
      } else if (style == 6 && breed == 2) {  // a pine: grey plates below, thin orange flakes further up
        float high = smoothstep(2.5, 6.0, vP.y - vH.w), flake = n3(q * vec3(26.0, 9.0, 26.0) + 3.0);
        low = mix(low, vec3(0.085, 0.040, 0.022), high);
        top = mix(top, mix(vec3(0.190, 0.092, 0.050), vec3(0.265, 0.150, 0.090), 0.5 * id.x + 0.5 * flake), high);
      }
      if (tall_) {  // long fibres, cinnamon red where they are fresh, grey where they weathered
        broad = n3(q * vec3(2.6, 0.16, 2.6) + 9.0);
        float thread = n3(q * vec3(38.0, 1.6, 38.0));
        low = vec3(0.034, 0.016, 0.010);
        top = mix(mix(vec3(0.120, 0.056, 0.032), vec3(0.185, 0.098, 0.062), 0.5 * id.x + 0.5 * thread), vec3(0.128, 0.092, 0.072),
                  0.8 * smoothstep(0.45, 0.80, broad));
      }
      alb = mix(low, top, h) * (0.80 + 0.40 * mix(0.5, grain, see));
      alb = mix(alb, vec3(0.150, 0.165, 0.130), (tall_ ? 0.10 : 0.35) * smoothstep(0.58, 0.72, n3(q * 5.0 + 60.0)) * h);
      open *= mix(1.0, 0.40 + 0.60 * big, see);
      if (see > 0.0) {
        const float e = 0.0025;
        vec3 t1 = normalize(cross(n, abs(n.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), t2 = cross(n, t1), o;
        vec2 g = vec2(barkPlates(w + inFrame(t1 * e, vW.xyz) * squash, o), barkPlates(w + inFrame(t2 * e, vW.xyz) * squash, o)) -
                 big;
        g *= (tall_ ? 0.022 : fir ? 0.005 : 0.013) / e;
        g *= min(1.0, 1.6 / max(length(g), 1e-4));
        N = normalize(mix(N, normalize(bumped(N, vP, 0.0026 * grain) - t1 * g.x - t2 * g.y), see));
      }
    }
    if (fine > 0.0) alb *= mix(1.0, 0.75 + 0.5 * n3(q * 140.0), fine);
    if (seen > 0.0 && (style < 2 || style == 4 || style == 7 || style == 8))
      N = normalize(N + 0.45 * seen *
                            (vec3(n3(q * vec3(30.0, 9.0, 30.0)), n3(q * vec3(30.0, 9.0, 30.0) + 7.0),
                                  n3(q * vec3(30.0, 9.0, 30.0) + 13.0)) -
                             0.5));
    if (style != 5 && style != 7 && style != 8 && px < 0.06) {
      // moss: a thick boot round the foot of the trunk, higher up only on the side away from the sun
      float up = vP.y - vH.w, damp = (1.0 - PL.clime.x) * (1.0 - 0.85 * PL.clime.w) * (style < 2 ? 0.7 : 1.0),
            boot = smoothstep(1.5, 0.05, up),
            side = smoothstep(0.0, 0.8, dot(normalize(vN), vec3(0.48, 0.12, 0.87))) * smoothstep(8.0, 2.5, up);
      vec3 x = vec3(vP.x, up, vP.z);
      // where it cannot grow the noise of its edge is not asked for
      float want = damp <= 0.05 ? 0.0
                                : clamp(damp * (0.85 * boot + 0.62 * side + 0.35 * smoothstep(0.45, 0.95, N.y)) +
                                            (0.55 * (n3(x * 2.6) - 0.5) + 0.35 * (n3(x * 9.0) - 0.5)) * damp,
                                        0.0, 1.0) *
                                      smoothstep(0.05, 0.2, damp) * smoothstep(0.06, 0.04, px);
      want = mix(want, want * want * 1.1, 1.0 - boot);
      if (want > 0.01) {
        gritSun = S;
        float bark = reliefSun;
        Moss g = mossAt(x, V, normalize(vN), want, 0.5 * pc.g.weather.z);
        alb = mix(alb, g.alb, g.cover);
        N = normalize(mix(N, g.n, g.cover));
        open *= mix(1.0, g.open, g.cover);
        reliefSun = mix(bark, g.sun, g.cover);
        shine *= 1.0 - g.cover;
      }
    }
  } else {
    CUT(far < 1.1 && smoothstep(0.2, 1.1, far) < dither) vec2 u = vT;
    float foot = max(length(dFdx(u)), length(dFdy(u))), best = -1.0, pick = 0.0, in_ = 1.0;
    bool found = false;
    int key = int(vW.x * 65535.0);
    vec2 bq = vec2(0.0);
    if (style == 6) {
      if (foot < 0.42) {
        best = firSpray(u, key, foot, pick);
        found = best > 0.02;
      }
    } else if (foot < 0.42) {
      // no leaf reaches farther from its middle than this
      float reach = (style == 0   ? 0.40
                     : style == 1 ? 0.52
                     : style == 2 ? breed == 1 ? 0.60 : 0.50
                     : style == 3 ? 0.56
                     : style == 7 ? 0.66
                                  : 0.46) +
                    0.13 + 0.5 * foot;
      for (int k = 6; k >= 0; k--) {  // the leaves on this card, from the top one down to the first that is met
        vec3 h = hash3(ivec2(k, key), 931);
        vec2 c = k == 0 ? vec2(0.0) : 0.62 * vec2(cos(float(k) * 1.0472 + h.x), sin(float(k) * 1.0472 + h.x));
        float a = h.y * 6.2832;
        vec2 q = u - c;
        if (dot(q, q) > reach * reach) continue;
        q = vec2(cos(a) * q.x - sin(a) * q.y, sin(a) * q.x + cos(a) * q.y);
        q.y /= 0.65 + 0.35 * h.z;
        float i1 = 0.0, d = style == 0                 ? petals(q, 0.40, i1)
                            : style == 1               ? lobes(q + vec2(0.0, 0.12), 0.52)
                            : style == 2 && breed == 0 ? oakLeaf(q, 0.48)
                            : style == 2 && breed == 1 ? blade_(q, 0.60, 0.15)
                            : style == 2 && breed == 3 ? blade_(q, 0.34, 0.50)
                            : style == 2 && breed == 7 ? blade_(q, 0.50, 0.20)
                                                       : blade_(q,
                                                                style == 3   ? 0.56
                                                                : style == 7 ? 0.66
                                                                             : 0.46,
                                                                style == 4   ? 0.55
                                                                : style == 7 ? 0.17
                                                                             : 0.44);
        if (d > -0.5 * foot) {
          float cov = clamp(d / foot + 0.5, 0.0, 1.0);
          if (cov > 0.25) {
            found = true;
            best = cov;
            pick = h.x;
            in_ = i1;
            bq = q;
            break;
          }
        }
      }
    }
    float flat_ = smoothstep(0.22, 0.42, foot), blob = 0.0;
    if (flat_ > 0.0) blob = smoothstep(1.0, 0.75, length(u) + 0.45 * (vnoise(u * 2.6 + vW.x * 50.0) - 0.5)) * 0.72;
    float cover = mix(found ? best : 0.0, style == 6 ? blob * smoothstep(1.05, 0.35, abs(u.x) + 0.45 * u.y) * 1.2 : blob, flat_);
    bool wood_ = style == 6 && pick < 0.0;
    if (wood_) pick = 0.0;
    CUT(cover < 0.04 + 0.92 * dither)
#ifdef COVER
    CUTDONE;
#endif
    pick = mix(pick, 0.5, flat_);
    // here and there the first bronze leaves
    if (style == 0) {
      alb = mix(vec3(0.84, 0.50, 0.60), vec3(0.93, 0.74, 0.79), pick);
      alb = mix(alb, vec3(0.80, 0.42, 0.53), 0.45 * tint * tint);
      alb = mix(alb, mix(vec3(0.62, 0.12, 0.24), alb, smoothstep(0.10, 0.42, in_)), 1.0 - flat_);
      if (in_ < 0.11 && flat_ < 0.5) alb = vec3(0.80, 0.62, 0.16);
      if (breed == 1) alb = mix(alb, vec3(0.88, 0.87, 0.84) * (0.85 + 0.2 * pick), 0.88);  // plum: white
      if (breed == 2) alb = mix(vec3(0.260, 0.170, 0.560), vec3(0.440, 0.330, 0.760), pick) * (0.8 + 0.4 * tint);  // jacaranda
      if (rnd > 0.93) alb = mix(vec3(0.17, 0.12, 0.045), vec3(0.16, 0.20, 0.05), pick);
      thin = 0.80;
    } else if (style == 1) {
      alb = mix(vec3(0.330, 0.030, 0.016), vec3(0.560, 0.115, 0.020), pick);
      alb = mix(alb, vec3(0.600, 0.270, 0.035), smoothstep(0.55, 1.0, tint) * 0.8);
      if (breed == 1) alb = mix(vec3(0.640, 0.420, 0.030), vec3(0.800, 0.600, 0.075), pick);  // ginkgo
      thin = 0.95;
    }
    // snow lies on it in the cold land
    else if (style == 6) {
      alb = mix(vec3(0.020, 0.038, 0.018), vec3(0.052, 0.078, 0.032), pick);
      alb *= mix(vec3(0.85, 0.98, 1.05), vec3(1.10, 1.02, 0.82), tint);
      thin = 0.18;
      if (breed == 2) alb *= vec3(0.95, 1.12, 1.25);  // a pine is bluer
      if (breed == 3) alb *= vec3(0.62, 0.74, 0.62);  // a cypress nearly black
      if (breed == 4) {  // a larch before it drops its needles
        alb = mix(vec3(0.300, 0.165, 0.022), vec3(0.480, 0.300, 0.040), pick) * (0.75 + 0.5 * tint);
        thin = 0.60;
      }
      if (wood_) {
        alb = vec3(0.052, 0.038, 0.026);
        thin = 0.0;
      }
      shine = 0.2;
      if (snowy > 0.0) {
        float s = smoothstep(0.52, 0.80, n3(vP * 1.7) * 0.55 + 0.40 * N.y + 0.25 * rnd) * 0.9 * snowy;
        alb = mix(alb, SNOWC, s);
        thin *= 1.0 - s;
      }
    } else if (style == 7) {
      alb = mix(vec3(0.075, 0.130, 0.024), vec3(0.155, 0.205, 0.045), pick);
      if (rnd > 0.93) alb = vec3(0.30, 0.25, 0.10);
      thin = 0.95;
      shine = 0.2;
    }
    // azaleas in the cherry hills, grey scrub in the desert
    else if (style == 5) {
      alb = mix(vec3(0.026, 0.045, 0.018), vec3(0.046, 0.068, 0.026), pick) *
            mix(vec3(1.04, 0.98, 0.82), vec3(0.85, 1.0, 0.95), tint);
      alb = mix(alb, mix(vec3(0.150, 0.140, 0.080), vec3(0.230, 0.200, 0.120), pick), PL.clime.x * 0.85);
      if (PL.clime.z > 0.4 && vH.y < 0.30 && rnd < 0.45) alb = mix(vec3(0.62, 0.10, 0.28), vec3(0.80, 0.35, 0.50), pick);
      thin = 0.32;
    } else {
      alb = style == 2   ? mix(vec3(0.036, 0.066, 0.018), vec3(0.078, 0.112, 0.030), pick)
            : style == 3 ? mix(vec3(0.022, 0.058, 0.014), vec3(0.060, 0.112, 0.024), pick)
                         : mix(vec3(0.062, 0.096, 0.026), vec3(0.108, 0.140, 0.042), pick);
      if (style == 2) {
        if (breed == 1) alb = mix(vec3(0.095, 0.130, 0.030), vec3(0.165, 0.195, 0.055), pick);
        if (breed == 2) alb = mix(vec3(0.050, 0.085, 0.020), vec3(0.115, 0.145, 0.040), pick);
        if (breed == 3) alb = mix(vec3(0.062, 0.082, 0.024), vec3(0.118, 0.130, 0.045), pick);
        if (breed == 4)
          alb = mix(mix(vec3(0.270, 0.095, 0.018), vec3(0.460, 0.210, 0.030), pick), vec3(0.200, 0.180, 0.035), 0.5 * tint);
        if (breed == 7) alb = mix(vec3(0.095, 0.112, 0.070), vec3(0.200, 0.215, 0.165), pick);
      } else if (style == 4 && breed == 1) alb = mix(vec3(0.560, 0.330, 0.025), vec3(0.740, 0.520, 0.060), pick);
      alb *= mix(vec3(0.88, 0.95, 1.0), vec3(1.12, 1.03, 0.84), tint);
      thin = 0.62;
      if (flat_ < 0.5) {
        float see = 1.0 - 2.0 * flat_, rib = smoothstep(0.030 + foot, 0.0, abs(bq.x)),
              vein = smoothstep(0.35, 0.0, abs(fract(bq.y * 7.0 - abs(bq.x) * 5.0) - 0.5) * 2.0);
        alb *= 1.0 + see * (0.45 * rib - 0.16 * vein * clamp(1.5 - foot * 12.0, 0.0, 1.0));
      }
      shine = style == 3 ? 0.35 : 0.16;
    }
    if (style != 6 && snowy > 0.0) {
      float s = smoothstep(0.45, 0.75, n3(vP * 2.3) * 0.5 + 0.5 * abs(N.y) + 0.2 * rnd) * snowy;
      alb = mix(alb, SNOWC, s);
      thin *= 1.0 - s;
    }
    alb *= 0.86 + 0.28 * rnd;
    if (dot(N, V) < 0.0 && dot(N, vec3(0, 1, 0)) < 0.2) N = normalize(N + 0.6 * V);
    N = normalize(N + 0.35 * (hash3(ivec2(int(pick * 997.0), key), 932) - 0.5));
  }
  if (vL.x == 0 && snowy > 0.0) alb = mix(alb, SNOWC * 1.1, smoothstep(0.35, 0.65, N.y + 0.3 * (n3(vP * 12.0) - 0.5)) * snowy);
  vec3 coal = treeBurnt(vL.x == 0 ? -1.0 : rnd, alb, N, thin);
  shine *= 1.0 - min(vB.x * 3.0, 1.0);
  cloudy = cloudLight(vP);
  vec2 lit = landLight(vP.xz);
  float d = dot(N, S), v = S.y > 0.01 ? vS * lit.x : 0.0, up = vP.y - vH.w;
  if (vL.x == 0 && up < 1.2) v *= mix(1.0, woodShade(vP.xz), smoothstep(1.2, 0.2, up));
  if (vL.x == 0) v *= smoothstep(-0.10, 0.12, dot(normalize(vN), S));  // the walls of fissures do not catch it round the corner
  v *= reliefSun;
  packSeen(N, v, vL.x == 0 ? 0.0 : 1.0);
  vec3 sunC = sunlight(), amb = ambient() * lit.y;
  float wrap = vL.x == 0 ? max(d, 0.0) : clamp((d + 0.30) / 1.30, 0.0, 1.0);
  vec3 ground = flatColour(vec3(0.2, 0.0, 0.7)) * (sunC * max(S.y, 0.0) * 0.6 * lit.x + amb) * 0.5 * max(0.0, 0.5 - 0.5 * N.y);
  vec3 col = alb / PI * (sunC * v * wrap + amb * (0.25 + 0.75 * open) * (0.62 + 0.38 * N.y) + ground * open);
  if (thin > 0.0) {
    vec3 glow = style == 0   ? vec3(1.02, 0.92, 0.95)
                : style == 1 ? vec3(1.5, 1.0, 0.6)
                : style == 6 ? vec3(0.70, 1.10, 0.50)
                             : vec3(1.05, 1.28, 0.46);
    if (style == 0 && breed == 2) glow = vec3(0.95, 0.85, 1.25);
    if (style == 1 && breed == 1 || style == 2 && breed == 4 || style == 4 && breed == 1 || style == 6 && breed == 4)
      glow = vec3(1.35, 1.10, 0.45);  // yellow leaves let yellow light through
    col += alb * glow / PI *
           (sunC * v * (0.20 + 0.80 * max(-d, 0.0)) * (0.5 + 0.5 * square(max(dot(-V, S), 0.0))) + amb * 0.22 * open) * thin;
  }
  vec3 H = normalize(S + V);
  col += sunC * v * shine * 0.10 * raised(max(dot(N, H), 0.0), 22.0);
  return vec4(col + coal + alb / PI * fireLit(vP, N), 1.0);
}
