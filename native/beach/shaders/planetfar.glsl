// The planet from farther than the grains, ripples and bubbles can be seen, up to all of it from space. Included by surface.frag.
vec3 moonFar(vec2 p, out vec3 at) {
  earthHere(p);
  vec3 up = normalize(PL.N + eDl), g = eHere.g / PL.R, S = pc.g.day.xyz, U = toEye(up);
  g -= up * dot(g, up);
  at = placeAt(p, eHere.y + PL.sea);
  vec3 N = toEye(normalize(up - g));
  float mu = dot(U, S);
  return moonColour(0.5 * eF[0] + 0.5 * eF[1] + 0.4 * eF[2]) / PI *
         (litSun(mu + 0.02) * max(dot(N, S), 0.0) *
              dustShine(dot(N, S), dot(N, normalize(pc.g.cam - at)), dot(S, normalize(pc.g.cam - at))) +
          litAmb(mu) * (0.6 + 0.4 * dot(N, U)));
}

// A forest from farther than its trees are drawn: crowns side by side, each a dome with its own green, dark where they meet
void crowns(vec2 p, float k, inout vec3 alb, inout vec3 N) {
  k *= 0.80 * clamp(1.6 - px / 1.6, 0.0, 1.0);
  if (k <= 0.0) return;
  vec2 q = mat2(0.82, 0.57, -0.57, 0.82) * p / 6.4;
  q += 1.3 * (vec2(vnoise(p / 17.0), vnoise(p / 17.0 + 40.0)) - 0.5);
  ivec2 b = ivec2(floor(q)) - 1;
  float best = 0.0;
  vec2 tilt = vec2(0.0);
  vec3 tag = vec3(0.5);
  for (int i = 0; i < 9; i++) {
    ivec2 c = b + ivec2(i % 3, i / 3);
    vec3 h = hash3(c, 971);
    vec2 d = q - vec2(c) - 0.5 - (h.xy - 0.5) * 0.95;
    float r = 0.36 + 0.50 * h.z * h.z, rest = r * r - dot(d, d);
    if (rest <= 0.0) continue;
    float y = sqrt(rest) * (0.7 + 0.6 * h.x);
    if (y > best) {
      best = y;
      tilt = d / r;
      tag = h;
    }
  }
  float leaf = vnoise(p * 1.1) - 0.5, lit = smoothstep(0.0, 0.55, best);
  alb *= mix(1.0, (0.30 + 0.95 * lit) * (0.72 + 0.56 * tag.y) * (1.0 + 0.5 * leaf), k);
  alb *= mix(vec3(1.0), mix(vec3(0.82, 1.0, 1.08), vec3(1.16, 1.02, 0.80), tag.z), k);
  N = normalize(N + k * vec3(tilt.x, 0.0, tilt.y) * 0.75);
}

// The sea at p from afar, right after planetFar's earthHere(p). up: straight up there, h: how deep it is, alb: colour of its
// floor, mu: how high the sun S stands, at: where its surface is
vec3 seaFar(vec3 up, vec2 p, Sea s, float h, vec3 alb, vec3 S, float mu, vec3 sunC, vec3 amb, vec3 at) {
  // ripples fade by themselves when a pixel is wider than they are
  vec3 V = normalize(pc.g.cam - at), U = toEye(up);
  vec2 rg;
  vec3 H;
  vec2 q = p;
  ripples(q, 0.9, rg, H);
  // what the pixel no longer shows of the waves spreads the glint
  vec2 sl = s.g + rg;
  vec3 W = normalize(U - vec3(sl.x, 0.0, sl.y));
  float nv = max(dot(W, V), 0.02), rough = clamp(0.10 + 0.10 * smoothstep(0.05, 3.0, px), 0.0, 0.2);
  float F = 0.02 + 0.98 * pow(1.0 - nv, 5.0) / (1.0 + 10.0 * rough), down = 1.0 / max(sqrt(1.0 - (1.0 - nv * nv) * 0.5625), 0.3),
        t = h * down;
  vec3 scat = vec3(0.008, 0.044, 0.060) * (sunC * max(mu, 0.0) * 0.30 + amb * 0.45),
       under = alb / PI * (sunC * max(mu, 0.0) * 0.9 + amb) * exp(-ABSORB * (t + h)) + scat * (1.0 - exp(-1.1 * t));
  vec3 R = reflect(-V, W), lowSky = amb / PI * mix(vec3(1.0), vec3(0.75, 0.95, 1.25), 0.5), mirror;
  float ru = dot(R, U);
  R = normalize(R + U * max(0.0, 0.03 - ru) * 2.0);
  mirror = mix(skyR(vec3(R.x, abs(R.y), R.z)), lowSky, smoothstep(0.004, 0.05, 1.0 - U.y + PL.dark));
  vec3 hv = normalize(S + V);
  float a2 = rough * rough + 0.0006, nh = max(dot(W, hv), 0.0), dd = nh * nh * (a2 - 1.0) + 1.0, D = a2 / (PI * dd * dd),
        fh = 0.02 + 0.98 * pow(1.0 - max(dot(hv, V), 0.0), 5.0);
  vec3 col = mix(under, mirror, F) + sunC * D * fh * 0.25 / max(nv, 0.12) * smoothstep(-0.02, 0.08, mu) * max(dot(W, S), 0.0);
  if (s.foam > 0.0) {
    float tiny = seen(O_TUFT, footG);
    if (tiny > 0.0) tiny *= planetNoise(O_TUFT, eDl).x;
    float tear = 0.5 + 0.5 * tiny + 0.25 * eF[1], foam = smoothstep(0.10, 0.75, s.foam * (0.65 + 0.7 * tear));
    vec3 fc = vec3(0.82) / PI * (sunC * max((dot(U, S) + 0.35) / 1.35, 0.0) + amb);
    col = mix(col, fc, foam * 0.85);
  }
  return col;
}

vec3 planetFar(vec2 p, out vec3 at) {
  if (LUNA) return moonFar(p, at);
  earthHere(p);
  vec3 up = normalize(PL.N + eDl), S = pc.g.day.xyz;
  bool moonlit = pc.g.day.w > 0.0 && PL.dark < 0.3;
  float y = eHere.y, depth = max(0.0, -y);
  vec2 slope = chartSlope(eHere.mg);
  vec3 g = eHere.g / PL.R;
  g -= up * dot(g, up);
  float grade = length(g), mu = dot(toEye(up), S);
  vec3 amb = litAmb(mu), sunC = litSun(mu);
  if (moonlit) {
    S = pc.g.sun;
    mu = dot(toEye(up), S);
    sunC = sunlight();
  }
  sunC *= cloudLight(placeAt(p, max(y, 0.0) + PL.sea));
  if (eIce > 0.0) {
    vec2 l = landLight(p);
    at = placeAt(p, y + PL.sea);
    return iceCol(p, normalize(pc.g.cam - at), toEye(up), S, sunC, smoothstep(-0.02, 0.06, mu) * woodShade(p) * l.x, amb * l.y,
                  eIce, SANDC * 0.5);
  }
  // open water, where nothing of the land shows but the light its floor sends up
  Sea s;
  float h = 0.0, shore = 0.0;
  if (y <= 0.25) {
    s = seaHere(p);
    h = s.e - y;
    shore = smoothstep(-0.7 * px, 0.7 * px, h / max(length(slope), 0.02));
    // from 80 m not even that: a part in 100000 is left of the last colour, blue
    if (shore >= 1.0 && h > 80.0) {
      at = placeAt(p, max(y, s.e) + PL.sea);
      return seaFar(up, p, s, h, vec3(0.0), S, mu, sunC, amb, at);
    }
  }
  vec3 top, deep;
  strataAt(eDl, footG, eHere, length(eHere.mg) / PL.R, top, deep);
  float big = eBroad, mid = eF[1], tiny = eTuft;
  if (tiny < -2.0) {
    tiny = seen(O_TUFT, footG);
    if (tiny > 0.0) tiny *= planetNoise(O_TUFT, eDl).x;
  }
  coldUp = eClime.w;
  float snow = snowHere(y), crag = cragOf(y, grade + 0.12 * mid);
  vec3 alb =
      (flatColour(top) * climeTint(top, y, eClime) + (SNOWC * 1.12 - SANDC) * snow * max(0.0, 1.0 - top.x - top.y - top.z)) *
      (1.0 + 0.16 * big + 0.12 * mid + 0.14 * tiny);
  alb *= mix(vec3(1.0), vec3(0.80, 1.06, 0.72), top.z * smoothstep(20.0, 300.0, px));
  float woods = woodsHere(y), canopy = 0.0;
  alb = mix(alb, vec3(0.088, 0.058, 0.034) * (1.0 + 0.25 * tiny), 0.9 * smoothstep(0.04, 0.16, woods) * top.x * (1.0 - eClime.x));
  at = placeAt(p, y + PL.sea);
  {
    vec3 d = pc.g.cam - at;
    float l = length(d);
    alb =
        mix(alb,
            mix(mix(vec3(0.046, 0.074, 0.021), vec3(0.026, 0.062, 0.016), eClime.y), vec3(0.270, 0.160, 0.175), 0.55 * eClime.z) *
                (1.0 + 0.5 * tiny + 0.3 * mid),
            min(0.88, 4.0 * woods) * treesGone(l, d.y / l));
    canopy = min(1.0, 5.0 * woods) * treesGone(l, d.y / l);
  }
  // fields, and hedges as lines where they are no longer drawn
  {
    Farm f = farmOf(eDl, eClime, eO[5] + 0.5 * eO[6], eHere.m, length(slope));
    float k = smoothstep(0.40, 0.60, f.in_ * (1.0 - eHere.near));
    if (k > 0.0) {
      float off = distance(at, pc.g.cam), near_ = f.crop == 3 ? 1.0 : smoothstep(0.45, 0.95, off / max(pc.g.opt[5].x, 4.0));
      alb = mix(alb, cropAlb(f, px) * (1.0 + 0.10 * mid + 0.10 * tiny), k * near_ * smoothstep(0.4, 1.2, f.edge));
      alb = mix(alb, vec3(0.034, 0.056, 0.016),
                k * clamp((0.75 + 0.5 * px - f.edge) / max(px, 0.3), 0.0, 1.0) * min(1.0, 1.5 / max(px, 0.1)) *
                    smoothstep(250.0, 330.0, off));
    }
  }
  if (eClime.z > 0.2) {
    float under = underCherries(p);
    alb = mix(alb, vec3(0.86, 0.58, 0.66),
              eClime.z * (0.01 + 0.42 * under) * 0.55 * smoothstep(0.25, 0.7, vnoise(p * 0.9 + 3.0) + 0.5 * under) *
                  (1.0 - crag) * (1.0 - snow));
  }
  float wet = max(smoothstep(0.45, 0.0, y), 0.35 * pc.g.weather.z * (1.0 - snow));
  if (shore >= 1.0) {  // nor does the light on it, nor woods and rock, which do not grow in the sea
    alb = mix(alb, alb * alb * vec3(0.95, 0.92, 0.86) + alb * 0.10, smoothstep(0.1, 0.8, wet));
    at = placeAt(p, max(y, s.e) + PL.sea);
    return seaFar(up, p, s, h, alb, S, mu, sunC, amb, at);
  }
  vec3 N = toEye(normalize(up - g));
  float rockOpen = 1.0;
  crowns(p, canopy * (1.0 - crag), alb, N);
  if (crag > 0.0 && !OLDROCK) {
    vec3 c, Nr = N;
    float o, lie = 0.55 * snow * smoothstep(1.25, 0.75, grade);
    rockFace(eDl, up, y, footG, Nr, c, o);
    alb = mix(alb, mix(c, SNOWC, lie), crag);
    N = normalize(mix(N, Nr, crag * (1.0 - 0.6 * lie)));
    rockOpen = mix(1.0, o, crag);
  } else if (crag > 0.0) {
    float bed = smoothstep(0.2, 0.8, 0.5 + 0.35 * eF[0] + 0.30 * big + 0.12 * sin(y * 0.23 + 4.0 * big)),
          lie = 0.55 * snow * smoothstep(1.25, 0.75, grade);
    alb = mix(alb, mix(mix(vec3(0.17, 0.155, 0.14), vec3(0.31, 0.275, 0.235), bed) * (1.0 + 0.25 * tiny + 0.2 * mid), SNOWC, lie),
              crag);
  }
  alb = mix(alb, alb * alb * vec3(0.95, 0.92, 0.86) + alb * 0.10, smoothstep(0.1, 0.8, wet));
  // the land shades itself: mountains throw shadows, valleys see less sky
  vec2 lit = landLight(p);
  lit.y *= rockOpen;
  if (crag > 0.0 && !OLDROCK) lit.y *= mix(1.0, skySide(N, S), crag);
  float sun = max(dot(N, S), 0.0) * mix(1.0, rockOpen, 0.5) * smoothstep(-0.02, 0.06, mu) * woodShade(p) * lit.x;
  vec3 land =
      alb / PI *
      (sunC * sun + amb * (0.55 + 0.45 * dot(N, toEye(up))) * lit.y + bounceOn(dot(N, toEye(up)), sunC * max(mu, 0.0), amb));
  at = placeAt(p, max(y, 0.0) + PL.sea);
  if (PL.falls.x > 0) {
    int fi;
    vec2 uv;
    if (fallHere(eDl, fi, uv)) {
      float rock = fallRock(uv, eDl);
      land = mix(land, vec3(0.28, 0.255, 0.22) * (0.8 + 0.3 * mid + 0.3 * tiny) / PI * (sunC * sun + amb * 0.8), rock);
      if (y > 0.25)
        return mix(land, vec3(0.85) / PI * (sunC * 0.5 + amb * 0.8), 0.85 * fallWater(uv) * smoothstep(0.3, 1.2, grade));
    }
  }
  if (y > 0.25) return land;
  at = placeAt(p, max(y, s.e) + PL.sea);
  if (shore <= 0.0) return land;
  return mix(land, seaFar(up, p, s, h, alb, S, mu, sunC, amb, at), shore);
}
