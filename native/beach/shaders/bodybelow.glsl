// A body seen through the surface of the water: the colour and roughness that ripples and a few decimetres of water let through,
// for a small part of what bodyLit (shade.glsl) costs. That one is for bodies seen through air, or by an eye that is itself under
// water.
vec3 rockBelow(Body b, vec3 y, vec3 N) {
  vec3 h = hash3(ivec2(int(b.seed), 5), 6), o = y + h * 17.0, c;
  float broad = n3(o * 2.6 / max(raised(b.r.x * b.r.y * b.r.z, 1.0 / 3.0), 0.12)), blot = n3(o * 9.0), pits = n3(o * 38.0);
  switch (stoneOf(b.seed)) {
    case LIMESTONE:
      c = mix(vec3(0.345, 0.300, 0.230), vec3(0.440, 0.400, 0.325), h.y);
      c = mix(c, vec3(0.190, 0.180, 0.158), 0.75 * smoothstep(0.42, 0.66, 0.6 * broad + 0.4 * blot + 0.16 * N.y));
      break;
    case SANDSTONE:
      c = mix(vec3(0.440, 0.325, 0.205), vec3(0.530, 0.430, 0.295), n3(vec3(dot(o, bedAxis(b.seed)) * 18.0)));
      break;
    default: c = mix(vec3(0.078, 0.080, 0.084), vec3(0.165, 0.160, 0.150), 0.5 * h.y + 0.5 * broad);
  }
  return c * vec3(0.62, 0.66, 0.58) * (0.62 + 0.3 * blot + 0.5 * pits);  // darker and greener by the weed on it
}

vec3 colourBelow(Body b, int id, vec3 y, vec3 N) {
  switch (b.type) {
    case ROCK: return iceBody(id) ? vec3(0.42, 0.55, 0.62) : rockBelow(b, y, N);
    case BALL: return fract(bearing(y.z, y.y) * 0.955) < 0.5 ? vec3(0.85, 0.83, 0.78) : vec3(0.70, 0.10, 0.06);
    case LOG: return vec3(0.20, 0.17, 0.14) * (0.7 + 0.6 * n3(y * vec3(9.0, 60.0, 60.0)));
    case CLUMP: return flatColour(clumpOf(id).xyz);
    case CAN: return y.y > 0.0 ? vec3(0.60, 0.40, 0.16) : vec3(0.02, 0.18, 0.26);
    case BUCKET: return vec3(0.42, 0.44, 0.45);
    case CUP: return vec3(0.72);
    case SHOVEL: return y.x < -0.3 * b.r.x ? vec3(0.08, 0.13, 0.10) : vec3(0.44, 0.30, 0.17);
  }
  return vec3(0.44, 0.31, 0.18) * (0.7 + 0.6 * n3(y * vec3(12.0, 70.0, 70.0)));
}

vec3 bodyBelow(Body b, int id, vec3 x, vec3 P, float depth) {
  vec3 y = x * b.r, N = normalize(rot(b.q) * (gauge(b, x).xyz / b.r)), alb = colourBelow(b, id, y, N), sunC, amb;
  alb = alb * alb + alb * 0.28;  // wet
  lightAt(P.xz, depth, sunC, amb);
  float sun = max(dot(N, pc.g.sun), 0.0);
  if (sun > 0.0) sun *= sunVisible(P.xz + N.xz * 0.04, P.y + 0.02, id);
  return alb / PI * (sunC * sun + amb * (0.55 + 0.45 * N.y));
}
