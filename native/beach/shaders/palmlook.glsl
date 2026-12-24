// What a palm is made of, per pixel: bark, stalks, leaflets and coconuts (the parts of palmCorner in tree.vert). Included by
// tree.frag.
vec4 palmLit() {
  vec3 V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN), alb;
  px = max(length(dFdx(vP)), length(dFdy(vP)));
  int part = vL.x;
  float age = vH.y, rnd = vH.z, thin = 0.0, shine = 0.03, rough = 24.0, open = vO,
        dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715))));
  vec2 du = vec2(dFdx(vT.x), dFdy(vT.x)), dw = vec2(dFdx(vT.y), dFdy(vT.y));
  if (part == 3) {
    // a sheet of leaflets: where are the gaps? Too small to see, they make the sheet thinner
    float a = vT.x * float(LEAFLETS), foot = max(length(du) * float(LEAFLETS), 1e-4),
          c = clamp(leafletWide(vT.y) * 0.80, 0.0, 1.0), o = abs(fract(a) - 0.5) * 2.0,
          sharp = clamp((c - o) / (2.0 * foot) + 0.5, 0.0, 1.0),
          cover = mix(sharp, min(1.0, c * 1.05), smoothstep(0.35, 0.9, foot));
    if (vT.y < 0.03) cover = 1.0;
    CUT(cover < 0.03 + 0.94 * dither)
  }
#ifdef COVER
  if (part == 2 || part == 3) {
    float n = distance(vP, pc.g.cam);
    CUT(n < 1.2 && smoothstep(0.2, 1.2, n) < dither)
  }
  CUTDONE;
#endif
  if (part == 2 || part == 3) {
    // nothing hangs in your face
    float n = distance(vP, pc.g.cam);
    CUT(n < 1.2 && smoothstep(0.2, 1.2, n) < dither)
    float one = part == 2 ? rnd : hash3(ivec2(int(vT.x * float(LEAFLETS)), int(rnd * 4096.0)), 906).x;
    if (dot(N, V) < 0.0) N = -N;
    alb = mix(vec3(0.110, 0.150, 0.030), vec3(0.050, 0.083, 0.022), smoothstep(0.02, 0.35, age));
    alb = mix(alb, vec3(0.135, 0.130, 0.032), smoothstep(0.75, 1.0, age) * 0.5 * rnd);
    float dead = age > 1.0 ? 1.0 : 0.0;
    // old leaves dry from the tips of their leaflets
    float burnt = max(dead, smoothstep(0.90, 0.62, 1.0 - vT.y + 0.45 * one + 1.10 * (1.0 - min(age, 1.0))) * 0.75);
    alb = mix(alb, mix(vec3(0.150, 0.098, 0.050), vec3(0.250, 0.185, 0.105), one), burnt);
    alb *= (0.74 + 0.52 * one) * mix(0.86, 1.12, vH.x);
    if (part == 3) N = normalize(N + (one - 0.5) * 0.5 * normalize(dFdx(vP) + dFdy(vP) + 1e-5));
    thin = mix(0.85, 0.35, burnt);
    shine = mix(0.30, 0.03, burnt);
    rough = 26.0;
  } else if (part == 1) {
    alb = mix(vec3(0.165, 0.165, 0.048), vec3(0.110, 0.125, 0.036), vT.x);
    alb = mix(alb, vec3(0.185, 0.130, 0.072), clamp(age - 0.15, 0.0, 1.0) * 0.6 + (age > 1.0 ? 0.4 : 0.0)) * (0.8 + 0.4 * rnd);
    shine = 0.15;
  } else if (part == 4) {
    alb = age < 0.45 ? vec3(0.110, 0.135, 0.030) : age < 0.75 ? vec3(0.300, 0.165, 0.035) : vec3(0.130, 0.075, 0.035);
    float m = n3(N * 5.0 + rnd * 30.0);
    alb *= 0.7 + 0.6 * m;
    alb = mix(alb, vec3(0.10, 0.07, 0.04), smoothstep(0.75, 0.95, N.y));
    shine = 0.25;
    rough = 40.0;
  } else {
    barkLook(normalize(vN), V, vec3(0, 1, 0), vT.x, vT.y, vH.x, alb, N, open);
    shine = 0.02;
    float cut = smoothstep(0.002, 0.010, vW.w);
    if (cut > 0.0) {
      vec3 n = normalize(vN);
      alb = mix(alb, woodLook(vec3(vW.z, vW.xy), smoothstep(0.4, 0.9, abs(n.y)), 0.16), cut);
      N = normalize(mix(N, n, cut));
    }
  }
  vec3 coal = treeBurnt(part == 0 ? -1.0 : rnd, alb, N, thin);
  shine *= 1.0 - min(vB.x * 3.0, 1.0);
  cloudy = cloudLight(vP);
  vec2 lit = landLight(vP.xz);
  float d = dot(N, S), v = S.y > 0.01 ? vS * lit.x * reliefSun : 0.0, up = vP.y - vH.w;
  if (part == 0) v *= mix(1.0, woodShade(vP.xz), smoothstep(1.2, 0.2, up));
  packSeen(N, v, part == 2 || part == 3 ? 1.0 : 0.0);
  vec3 sunC = sunlight(), amb = ambient() * lit.y;
  // light thrown up by the sand
  vec3 ground = flatColour(vec3(0.0)) * (sunC * max(S.y, 0.0) * 0.75 * lit.x + amb) * 0.42 * max(0.0, 0.5 - 0.5 * N.y) *
                mix(1.0, 0.45, smoothstep(1.0, 9.0, up));
  vec3 col = alb / PI * (sunC * v * max(d, 0.0) + amb * (0.22 + 0.78 * open) * (0.62 + 0.38 * N.y) + ground * open);
  // the sun from behind shines through a leaf, warmer
  if (thin > 0.0)
    col += alb * vec3(1.55, 1.50, 0.45) / PI * sunC * v * max(-d, 0.0) * thin +
           alb * vec3(1.2, 1.25, 0.5) / PI * amb * 0.16 * thin;
  vec3 H = normalize(S + V), M = reflect(-V, N);
  float F = 0.04 + 0.96 * raised(1.0 - max(dot(N, V), 0.0), 5.0);
  col += sunC * v * shine * 0.16 * raised(max(dot(N, H), 0.0), rough) * step(0.0, d) +
         skyR(vec3(M.x, abs(M.y), M.z)) * F * shine * open * smoothstep(-0.3, 0.4, M.y);
  return vec4(col + coal + alb / PI * fireLit(vP, N), 1.0);
}
