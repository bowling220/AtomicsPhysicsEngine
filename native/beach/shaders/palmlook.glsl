// What a palm is made of, per pixel: bark, stalks, leaflets and coconuts (the parts of palmCorner in tree.vert). Included by tree.frag.
// the bark's height (m) at a place on the trunk: scars of fallen leaves, a few centimetres apart, broken and uneven, and cracks along the trunk
float barkAt(vec3 q, float s, out float scar, out float crack) {   // q: the place round the trunk and along it, in metres
  float bend = 0.030 * (n3(vec3(q.x * 5.0, s * 1.3, q.z * 5.0)) - 0.5) + 0.010 * (n3(vec3(q.x * 22.0, s * 4.0, q.z * 22.0)) - 0.5), k = (s + bend) / 0.072, r = fract(k), id = floor(k); float strong = smoothstep(0.22, 0.62, n3(vec3(q.x * 9.0 + id * 3.7, id * 5.1, q.z * 9.0)));
  scar = strong * exp(-pow(min(r, 1.0 - r) / 0.085, 2.0)); float lip = strong * exp(-pow((r - 0.20) / 0.10, 2.0)), c = 0.7 * n3(vec3(q.x * 120.0, s * 9.0, q.z * 120.0)) + 0.3 * n3(vec3(q.x * 260.0, s * 30.0, q.z * 260.0)); crack = smoothstep(0.60, 0.76, c) * smoothstep(0.30, 0.65, n3(vec3(q.x * 13.0, s * 3.0, q.z * 13.0) + 7.0));
  return 0.0040 * lip - 0.0045 * scar - 0.0030 * crack + 0.0034 * (n3(vec3(q.x * 80.0, s * 26.0, q.z * 80.0)) - 0.5) + 0.0060 * (n3(vec3(q.x * 24.0, s * 11.0, q.z * 24.0)) - 0.5);
}
vec4 palmLit() {
  vec3 V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN), alb; px = max(length(dFdx(vP)), length(dFdy(vP))); int part = vL.x; float age = vH.y, rnd = vH.z, thin = 0.0, shine = 0.03, rough = 24.0, open = vO, dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715))));
  vec2 du = vec2(dFdx(vT.x), dFdy(vT.x)), dw = vec2(dFdx(vT.y), dFdy(vT.y));
  if (part == 3) {                     // a sheet of leaflets: where are the gaps? Too small to see, they make the sheet thinner
    float a = vT.x * float(LEAFLETS), foot = max(length(du) * float(LEAFLETS), 1e-4), c = clamp(leafletWide(vT.y) * 0.80, 0.0, 1.0), o = abs(fract(a) - 0.5) * 2.0, sharp = clamp((c - o) / (2.0 * foot) + 0.5, 0.0, 1.0), cover = mix(sharp, min(1.0, c * 1.05), smoothstep(0.35, 0.9, foot));
    if (vT.y < 0.03) cover = 1.0; if (cover < 0.03 + 0.94 * dither) discard;
  }
  if (part == 2 || part == 3) {
    float n = distance(vP, pc.g.cam); if (n < 1.2 && smoothstep(0.2, 1.2, n) < dither) discard;   // nothing hangs in your face
    float one = part == 2 ? rnd : hash3(ivec2(int(vT.x * float(LEAFLETS)), int(rnd * 4096.0)), 906).x; if (dot(N, V) < 0.0) N = -N;
    alb = mix(vec3(0.110, 0.150, 0.030), vec3(0.050, 0.083, 0.022), smoothstep(0.02, 0.35, age)); alb = mix(alb, vec3(0.135, 0.130, 0.032), smoothstep(0.75, 1.0, age) * 0.5 * rnd); float dead = age > 1.0 ? 1.0 : 0.0;
    float burnt = max(dead, smoothstep(0.90, 0.62, 1.0 - vT.y + 0.45 * one + 1.10 * (1.0 - min(age, 1.0))) * 0.75); alb = mix(alb, mix(vec3(0.150, 0.098, 0.050), vec3(0.250, 0.185, 0.105), one), burnt);   // old leaves dry from the tips of their leaflets
    alb *= (0.74 + 0.52 * one) * mix(0.86, 1.12, vH.x); if (part == 3) N = normalize(N + (one - 0.5) * 0.5 * normalize(dFdx(vP) + dFdy(vP) + 1e-5)); thin = mix(0.85, 0.35, burnt); shine = mix(0.30, 0.03, burnt); rough = 26.0;
  } else if (part == 1) { alb = mix(vec3(0.165, 0.165, 0.048), vec3(0.110, 0.125, 0.036), vT.x); alb = mix(alb, vec3(0.185, 0.130, 0.072), clamp(age - 0.15, 0.0, 1.0) * 0.6 + (age > 1.0 ? 0.4 : 0.0)) * (0.8 + 0.4 * rnd); shine = 0.15; }
  else if (part == 4) { alb = age < 0.45 ? vec3(0.110, 0.135, 0.030) : age < 0.75 ? vec3(0.300, 0.165, 0.035) : vec3(0.130, 0.075, 0.035); float m = n3(N * 5.0 + rnd * 30.0); alb *= 0.7 + 0.6 * m; alb = mix(alb, vec3(0.10, 0.07, 0.04), smoothstep(0.75, 0.95, N.y)); shine = 0.25; rough = 40.0; }
  else {
    float a = vT.x * 2.0 * PI, s = vT.y, scar, crack; vec3 q = vec3(cos(a) * 0.14, s, sin(a) * 0.14) + vec3(vH.x, 0.0, rnd) * 9.0; float h = barkAt(q, s, scar, crack), seen = clamp(1.5 - px / 0.016, 0.0, 1.0), fine = clamp(1.5 - px / 0.0035, 0.0, 1.0);
    float tone = n3(vec3(q.x * 4.0, s * 1.6, q.z * 4.0)), grain = n3(vec3(q.x * 150.0, s * 34.0, q.z * 150.0)), lichen = smoothstep(0.60, 0.70, 0.65 * n3(vec3(q.x * 11.0, s * 9.0, q.z * 11.0) + 31.0) + 0.35 * n3(vec3(q.x * 55.0, s * 48.0, q.z * 55.0)));
    alb = mix(vec3(0.120, 0.098, 0.076), vec3(0.235, 0.205, 0.168), tone) * mix(1.0, 0.72 + 0.56 * grain, fine); alb *= mix(0.93, (1.0 - 0.50 * scar) * (1.0 - 0.55 * crack), seen); alb = mix(alb, vec3(0.31, 0.31, 0.26), 0.40 * lichen * mix(0.5, 1.0, seen)); alb = mix(alb, alb * vec3(0.62, 0.60, 0.55), smoothstep(0.5, 0.0, s + 0.25 * tone));
    if (seen > 0.0) {                  // the slope of the bark, from two more looks: round the trunk and up it
      const float e = 0.0022; float x1, x2; float h1 = barkAt(vec3(cos(a + e / 0.14) * 0.14, s, sin(a + e / 0.14) * 0.14) + vec3(vH.x, 0.0, rnd) * 9.0, s, x1, x2), h2 = barkAt(q + vec3(0.0, e, 0.0), s + e, x1, x2); vec3 P1 = dFdx(vP), P2 = dFdy(vP); float det = du.x * dw.y - du.y * dw.x;
      vec3 along = normalize(cross(N, vec3(N.z, 0.0, -N.x) + 1e-5)); if (along.y < 0.0) along = -along; vec3 round_ = (abs(det) > 1e-14 && vT.x > 0.02 && vT.x < 0.98) ? (P1 * dw.y - P2 * dw.x) / det : cross(along, N); round_ = normalize(round_ - N * dot(round_, N));
      N = normalize(N - ((h1 - h) * round_ + (h2 - h) * along) / e * 0.75 * seen); }
    open *= 1.0 - 0.45 * max(scar, crack) * seen; shine = 0.02;
  }
  cloudy = cloudLight(vP); vec2 lit = landLight(vP.xz); float d = dot(N, S), v = S.y > 0.01 ? vS * lit.x : 0.0, up = vP.y - vH.w; if (part == 0) v *= mix(1.0, woodShade(vP.xz), smoothstep(1.2, 0.2, up)); vec3 sunC = sunlight(), amb = ambient() * lit.y;
  vec3 ground = flatColour(vec3(0.0)) * (sunC * max(S.y, 0.0) * 0.75 * lit.x + amb) * 0.42 * max(0.0, 0.5 - 0.5 * N.y) * mix(1.0, 0.45, smoothstep(1.0, 9.0, up));   // light thrown up by the sand
  vec3 col = alb / PI * (sunC * v * max(d, 0.0) + amb * (0.22 + 0.78 * open) * (0.62 + 0.38 * N.y) + ground * open);
  if (thin > 0.0) col += alb * vec3(1.55, 1.50, 0.45) / PI * sunC * v * max(-d, 0.0) * thin + alb * vec3(1.2, 1.25, 0.5) / PI * amb * 0.16 * thin;   // the sun from behind shines through a leaf, warmer
  vec3 H = normalize(S + V), M = reflect(-V, N); float F = 0.04 + 0.96 * pow(1.0 - max(dot(N, V), 0.0), 5.0); col += sunC * v * shine * 0.16 * pow(max(dot(N, H), 0.0), rough) * step(0.0, d) + skyR(vec3(M.x, abs(M.y), M.z)) * F * shine * open * smoothstep(-0.3, 0.4, M.y);
  return vec4(finish(col, vP), 1.0);
}
