// Driftwood, hedges, bales and beach litter per pixel (field.glsl). Included by tree.frag after broadlook.glsl.
vec4 fieldLit() {
  vec3 V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN), alb = vec3(0.3);
  px = max(length(dFdx(vP)), length(dFdy(vP)));
  float open = vO, thin = 0.0, shine = 0.03,
        dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715)))),
        fine = clamp(1.5 - px / 0.004, 0.0, 1.0);
#ifdef COVER
  if (vL.y != 37 || vL.x == 0) CUTDONE;
#endif
  if (vL.y == 36) {
    vec3 n = N;
    driftLook(n, V, normalize(vW.yzw), vT.x, vT.y, vH.x, alb, N, open);
    if (dot(N, V) < 0.0 && dot(n, V) < 0.0) N = -N;
  } else if (vL.y == 37) {
    if (vL.x == 0) {
      alb = vec3(0.036, 0.042, 0.018);
      open = max(open, 0.5);
    } else {
      vec2 u = vT;
      float foot = max(length(dFdx(u)), length(dFdy(u))), best = 0.0, pick = 0.5;
      int key = int(vW.x * 65535.0);
      if (foot < 0.42)
        for (int k = 0; k < 7; k++) {
          vec3 h = hash3(ivec2(k, key), 931);
          vec2 c = k == 0 ? vec2(0.0) : 0.60 * vec2(cos(float(k) * 1.0472 + h.x), sin(float(k) * 1.0472 + h.x));
          float a = h.y * 6.2832;
          vec2 q = u - c;
          q = vec2(cos(a) * q.x - sin(a) * q.y, sin(a) * q.x + cos(a) * q.y);
          float w = 0.20 * sqrt(max(0.0, 1.0 - q.y * q.y / 0.16)) * (1.0 - 0.6 * q.y),
                cov = clamp((w - abs(q.x)) / foot + 0.5, 0.0, 1.0);
          if (cov > 0.25 && abs(q.y) < 0.4) {
            best = cov;
            pick = h.x;
          }
        }
      float flat_ = smoothstep(0.22, 0.42, foot),
            blob = smoothstep(1.0, 0.75, length(u) + 0.45 * (vnoise(u * 2.6 + vW.x * 50.0) - 0.5)) * 0.75;
      CUT(mix(best, blob, flat_) < 0.04 + 0.92 * dither)
#ifdef COVER
      CUTDONE;
#endif
      pick = mix(pick, 0.5, flat_);
      alb = mix(vec3(0.040, 0.078, 0.018), vec3(0.098, 0.148, 0.034), pick) *
            mix(vec3(0.90, 0.98, 1.0), vec3(1.20, 1.02, 0.78), vH.x);
      if (vH.z > 0.90) alb = mix(alb, vec3(0.135, 0.175, 0.045), 0.8);
      float l = length(u);
      // here and there a flower, or berries
      thin = 0.7;
      if (vH.z > 0.955 && l < 0.5) {
        alb = vH.x < 0.55 ? mix(vec3(0.74, 0.72, 0.66), vec3(0.70, 0.50, 0.12), step(l, 0.13)) : vec3(0.42, 0.028, 0.020);
        thin = 0.3;
      }
      alb *= (0.82 + 0.36 * vH.z) * mix(1.0, 0.72, flat_);
      if (dot(N, V) < 0.0 && N.y < 0.2) N = normalize(N + 0.6 * V);
      N = normalize(N + 0.35 * (hash3(ivec2(int(pick * 997.0), key), 932) - 0.5));
      shine = 0.14;
    }
  } else if (vL.y == 38) {
    vec2 q = vT;
    float a, b;
    if (vL.x == 0) {
      a = n3(vec3(q.x * 260.0, q.y * 14.0, vH.x * 40.0));
      b = n3(vec3(q.x * 60.0, q.y * 5.0, 7.0));
      alb = mix(vec3(0.20, 0.150, 0.070), vec3(0.46, 0.365, 0.185), 0.6 * mix(0.5, a, fine) + 0.4 * b);
      float net = smoothstep(0.012, 0.004, abs(fract(q.x * 7.0) - 0.5) / 7.0);
      alb *= 1.0 - 0.35 * net * fine;
    }
    // rolled up layer on layer
    else {
      float r = length(q), an = bearing(q.y, q.x), k = r * 15.0 + an / 6.2832 + 0.35 * n3(vec3(q * 9.0, 2.0));
      a = n3(vec3(q * 190.0, 3.0));
      b = fract(k);
      alb = mix(vec3(0.17, 0.125, 0.058), vec3(0.48, 0.385, 0.200), 0.35 + 0.35 * b + 0.45 * (mix(0.5, a, fine) - 0.5));
      open *= 0.65 + 0.35 * smoothstep(0.0, 0.25, min(b, 1.0 - b) + 1.0 - fine);
    }
    N = normalize(N + 0.5 * fine * (vec3(n3(vP * 170.0), n3(vP * 170.0 + 9.0), n3(vP * 170.0 + 17.0)) - 0.5));
    thin = 0.15;
  } else {
    if (dot(N, V) < 0.0) N = -N;
    if (vL.x == 0) {
      float rib = 0.5 + 0.5 * cos(vT.x * 44.0), band = n3(vec3(vT.y * 9.0, vH.x * 60.0, 1.0));
      alb = mix(mix(vec3(0.62, 0.50, 0.40), vec3(0.56, 0.30, 0.22), vH.x), vec3(0.74, 0.70, 0.62), 0.55 * band + 0.25 * rib);
      shine = 0.35;
    } else if (vL.x == 1) alb = mix(vec3(0.46, 0.155, 0.055), vec3(0.64, 0.34, 0.16), smoothstep(0.45, 0.75, n3(vP * 420.0)));
    else {
      alb = mix(vec3(0.026, 0.022, 0.010), vec3(0.095, 0.070, 0.026), n3(vec3(vT.x * 30.0, vT.y * 3.0, vH.x * 50.0))) *
            mix(vec3(1.0), vec3(0.75, 1.15, 0.70), step(0.75, vH.x));
      shine = 0.45;
      thin = 0.35;
    }
  }
  // asked beside the thing, towards the sun: it has a patch of its own in the map of shadows
  cloudy = cloudLight(vP);
  vec2 lit = landLight(vP.xz);
  float d = dot(N, S), v = S.y > 0.01 ? vS * lit.x *
                                            (vL.y == 37 ? 1.0
                                                        : woodShade(vP.xz + S.xz / max(length(S.xz), 1e-3) *
                                                                                (vL.y == 36   ? 0.7
                                                                                 : vL.y == 38 ? 1.4
                                                                                              : 0.0)))
                                      : 0.0;
  vec3 sunC = sunlight(), amb = ambient() * lit.y, H = normalize(S + V);
  bool leaf = vL.y == 37 && vL.x == 1;
  packSeen(N, v, leaf ? 1.0 : 0.0);
  float wrap = leaf ? clamp((d + 0.30) / 1.30, 0.0, 1.0) : max(d, 0.0);
  vec3 ground = (vL.y == 36 || vL.y == 39 ? SANDC : flatColour(vec3(0.2, 0.0, 0.7))) *
                (sunC * max(S.y, 0.0) * 0.6 * lit.x + amb) * 0.5 * max(0.0, 0.5 - 0.5 * N.y);
  vec3 col = alb / PI *
             (sunC * v * wrap * mix(1.0, open, 0.5) + amb * (0.25 + 0.75 * open) * (0.62 + 0.38 * N.y) + ground * open);
  col += alb * vec3(1.35, 1.40, 0.50) / PI * sunC * v * max(-d, 0.0) * thin * open +
         sunC * v * shine * 0.12 * raised(max(dot(N, H), 0.0), 26.0) + alb / PI * fireLit(vP, N);
  return vec4(col, 1.0);
}
