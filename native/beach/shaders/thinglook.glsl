// What the made things are made of, worked out for every pixel: sawn pine, weathered branches, painted aluminium, galvanised
// steel and enamel. x: the place in half sizes, y: in metres, both in the body's own frame. The shapes are in things.glsl.

struct Finish {
  vec3 alb, n;
  float metal, shine;
};  // n: in the body's frame

// 1 when a detail of this size (m) can be seen, 0 when it is lost between pixels
float thingFine(float size) { return clamp(1.6 - px / size, 0.0, 1.0); }

// Sawn pine. w: metres, x along the grain, measured from the board's middle; key: which board. The rings are those of a trunk
// whose heart lies outside the board, so flat faces show long arches and the ends show arcs. ring: 0 pale spring wood to 1 dark
// summer wood
vec3 pine(vec3 w, float key, out float ring) {
  vec3 h = hash3(ivec2(int(key), 19), 83);
  vec2 heart = vec2(0.035 + 0.05 * h.x, (h.y - 0.5) * 0.09);
  float knot = 0.0, dark = 0.0;
  for (int k = 0; k < 2; k++) {  // knots push the rings aside
    vec3 e = hash3(ivec2(int(key), 20 + k), 84);
    vec2 d = vec2(w.x - (e.x - 0.5) * 0.9, w.z - (e.y - 0.5) * 0.10);
    float l = length(d * vec2(0.6, 1.0)), size = 0.008 + 0.010 * e.z;
    knot += size * exp(-l * l / (size * size * 6.0));
    dark = max(dark, step(0.35, e.z) * smoothstep(size, 0.6 * size, l));
  }
  float r = length(w.yz - heart) + 0.012 * n3(vec3(w.x * 1.7, w.yz * 5.0) + h * 40.0) + 1.4 * knot, k = r / 0.0052, f = fract(k),
        seen = thingFine(0.004);
  ring = mix(0.35, smoothstep(0.15, 0.85, f) * smoothstep(1.0, 0.93, f), seen);
  float grain = mix(0.5, n3(vec3(w.x * 14.0, w.yz * 420.0) + h * 9.0), thingFine(0.0022)),
        broad = n3(w * vec3(2.0, 14.0, 14.0) + h * 21.0);
  vec3 c = mix(vec3(0.560, 0.405, 0.235), vec3(0.340, 0.190, 0.085), 0.62 * ring) * (0.82 + 0.36 * grain) * (0.86 + 0.28 * h.z);
  // greyed by the weather in places
  c = mix(c, vec3(0.330, 0.300, 0.260), 0.45 * smoothstep(0.35, 0.75, broad));
  return mix(c, vec3(0.120, 0.060, 0.028), 0.85 * dark);
}

Finish crateLook(Body b, vec3 x, vec3 y, vec3 n, float part) {
  bool single = isBoard(b.r);
  int k = single ? 0 : part < -0.5 ? boardAt(x, b.r) : int(part + 0.5), along;
  vec3 lo = vec3(-1.0), hi = vec3(1.0);
  if (single) along = longSide(b.r);
  else crateBoard(k, b.r, lo, hi, along);
  vec3 mid = 0.5 * (lo + hi) * b.r, half_ = 0.5 * (hi - lo) * b.r, q = y - mid, room = half_ - abs(q);
  int c1 = (along + 1) % 3, c2 = (along + 2) % 3;
  int flat_ = half_[c1] < half_[c2] ? c1 : c2, wide = flat_ == c1 ? c2 : c1;
  vec3 w = vec3(q[along], q[flat_], q[wide]);
  float ring, key = float(k) + b.seed * 7.0;
  Finish o;
  o.alb = pine(w, key, ring);
  o.metal = 0.0;
  o.shine = 0.03;
  o.n = n;
  float edge = 1.0;
  for (int c = 0; c < 3; c++)
    if (abs(n[c]) < 0.7) {
      // worn edges: the light turns round them, and they are paler
      float e = clamp(room[c] / 0.006, 0.0, 1.0);
      edge = min(edge, e);
      o.n[c] += sign(q[c]) * (1.0 - e) * 0.9 * thingFine(0.006);
    }
  o.alb *= mix(1.16, 1.0, edge);
  o.n[wide] += (ring - 0.4) * 0.10 * thingFine(0.004);
  if (!single) {
    // dirt between the planks
    if (k % SIDE_BOARDS < PLANKS) o.alb *= mix(0.35, 1.0, smoothstep(0.0, 0.012, room[wide]));
    // two nails at each end
    vec2 nail = vec2(half_[along] - 0.6 * half_[wide] - abs(w.x), abs(w.z) - 0.45 * half_[wide]);
    float d = length(nail), head = smoothstep(0.0048, 0.0036, d) * thingFine(0.005);
    if (abs(n[flat_]) > 0.7) {
      o.alb = mix(o.alb * mix(1.0, 0.62, smoothstep(0.020, 0.004, d) * thingFine(0.01)), vec3(0.16, 0.115, 0.085), head);
      o.metal = 0.45 * head;
    }
  }
  return o;
}

Finish stickLook(Body b, vec3 y, vec3 n) {
  vec3 q = y + b.seed * vec3(1.7, 0.3, 0.9);
  float a = atan(y.z, y.y), seen = thingFine(0.0030), long_ = n3(vec3(q.x * 11.0, q.yz * 330.0)),
        broad = n3(q * vec3(9.0, 40.0, 40.0));
  float split = smoothstep(0.10, 0.0, abs(n3(vec3(q.x * 5.0, q.yz * 130.0) + 5.0) - 0.5)) * smoothstep(0.45, 0.65, broad) * seen,
        bark = smoothstep(0.52, 0.60, n3(vec3(q.x * 13.0, q.yz * 70.0) + 11.0));
  Finish o;
  o.alb = mix(vec3(0.300, 0.262, 0.215), vec3(0.455, 0.415, 0.355), 0.5 * broad + 0.5 * long_) * (1.0 - 0.70 * split);
  o.metal = 0.0;
  o.shine = 0.03;
  // scraps of bark still on it
  o.alb = mix(o.alb, vec3(0.135, 0.092, 0.060) * (0.7 + 0.6 * long_), 0.85 * bark);
  vec3 round_ = vec3(0.0, -sin(a), cos(a));
  o.n = normalize(n + round_ * ((long_ - 0.5) * 0.55 + (split > 0.0 ? 0.3 * split : 0.0)) * seen +
                  vec3(0.25 * (broad - 0.5), 0, 0));
  return o;
}

// bare metal that has been handled: fine scratches every way, and dents that bend what is mirrored in it
vec3 scuffed(vec3 q, vec3 n, float much) {
  float seen = thingFine(0.0016);
  vec3 d = vec3(n3(q * 34.0), n3(q * 34.0 + 17.0), n3(q * 34.0 + 41.0)) - 0.5,
       s = vec3(n3(q * vec3(900.0, 60.0, 900.0)), n3(q * vec3(60.0, 900.0, 300.0)), n3(q * vec3(300.0, 900.0, 60.0))) - 0.5;
  return normalize(n + much * (0.10 * d + 0.16 * seen * s));
}

// how far something has spread over a surface, 0 to 1: patches with ragged edges and specks round them
float blooms(vec3 y, float seed) {
  vec3 q = y + 0.006 * (vec3(n3(y * 130.0 + seed), n3(y * 130.0 + seed + 31.0), n3(y * 130.0 + seed + 67.0)) - 0.5);
  return 0.42 * n3(q * 26.0 + seed) + 0.30 * n3(q * 75.0 + seed) + 0.17 * n3(q * 230.0 + seed) + 0.11 * n3(q * 700.0 + seed);
}

Finish canLook(Body b, vec3 x, vec3 y, vec3 n) {
  float r = length(x.xz), a = atan(x.z, x.x), aa = max(px / b.r.x, 0.004);
  Finish o;
  o.n = scuffed(y, n, 0.6);
  o.alb = vec3(0.78, 0.79, 0.80);
  o.metal = 0.92;
  o.shine = 0.10;
  if (x.y > 0.94 && r < 0.84) {
    // the lid: a pressed ring, the tongue, and the ring one pulls
    vec2 p = x.xz;
    float groove = smoothstep(0.03, 0.0, abs(r - 0.70)), mouth = abs(length((p - vec2(0.0, 0.36)) * vec2(1.0, 0.92)) - 0.27),
          tab = length((p - vec2(0.0, -0.10)) * vec2(1.7, 1.0)), hole = length((p - vec2(0.0, -0.24)) * vec2(1.25, 1.0));
    o.alb *= (1.0 - 0.45 * groove) * (1.0 - 0.70 * smoothstep(0.02 + aa, 0.0, mouth));
    if (tab < 0.33) o.alb = hole < 0.11 ? vec3(0.22) : vec3(0.86, 0.87, 0.88) * (1.0 - 0.5 * smoothstep(0.04, 0.0, 0.33 - tab));
    return o;
  }
  if (abs(x.y) > 0.90 || r < 0.93) return o;
  // the print: evening over the sea. It leaves the metal bare in thin lines
  float h = x.y, sun = length(vec2(a * 0.62, (h - 0.18) * b.r.y / b.r.x * 0.62)), far = abs(a) > 1.571 ? 1.0 : 0.0;
  vec3 c = mix(vec3(0.930, 0.420, 0.095), vec3(0.035, 0.105, 0.245), smoothstep(0.02, 0.80, h));
  c = mix(c, vec3(0.960, 0.800, 0.330), smoothstep(0.40 + aa, 0.40, sun));
  float line = 0.0;
  for (int k = 0; k < 5; k++) {
    float y0 = -0.02 - 0.17 * float(k), wave = y0 + 0.030 * sin(a * (5.0 + float(k)) + 1.7 * float(k));
    if (h < wave) c = mix(vec3(0.030, 0.330, 0.390), vec3(0.012, 0.075, 0.165), float(k) / 4.0);
    line = max(line, smoothstep(0.012 + aa, 0.006, abs(h - wave)));
  }
  float bands = smoothstep(0.010 + aa, 0.006, abs(abs(h) - 0.84));
  line = max(line, bands);
  if (abs(h) > 0.86) c = vec3(0.035, 0.105, 0.245);
  float worn = smoothstep(0.70, 0.76, blooms(y * 1.8, b.seed) + 0.10 * smoothstep(0.70, 0.90, abs(h)));
  o.alb = mix(mix(c, vec3(0.80), line), o.alb, 0.8 * worn);
  o.metal = mix(0.42, 0.92, max(line, worn));
  return o;
}

// galvanised steel: the zinc sets in crystals as large as a fingernail, each of which mirrors a little to its own side
Finish zincLook(vec3 y, vec3 n) {
  vec3 u, e;
  float edge = cellsAt(y / 0.017 + 0.35 * n3(y * 90.0), u, e), seen = thingFine(0.012), dull = n3(y * 21.0);
  Finish o;
  o.alb = vec3(0.40, 0.42, 0.435) * mix(1.0, 0.78 + 0.44 * e.x, seen) * (0.80 + 0.32 * dull);
  o.alb *= 1.0 - 0.10 * seen * smoothstep(0.06, 0.0, edge);
  // white rust, a thin bloom
  float white = smoothstep(0.56, 0.86, blooms(y, 9.0));
  o.alb = mix(o.alb, vec3(0.50, 0.51, 0.50), 0.45 * white);
  o.n = normalize(scuffed(y, n, 0.5) + (e - 0.5) * 0.13 * seen);
  o.metal = mix(0.82, 0.30, white);
  o.shine = 0.12;
  return o;
}

Finish bucketLook(vec3 x, vec3 y, vec3 n, float part) {
  // the wooden grip, dark from hands
  if (part > 3.5 && part < 4.5) {
    float ring;
    Finish o;
    o.alb = pine(vec3(y.x, y.y, y.z), 5.0, ring) * vec3(0.62, 0.50, 0.42);
    o.n = n;
    o.metal = 0.0;
    o.shine = 0.10;
    return o;
  }
  Finish o = zincLook(y, n);
  if (part > 2.5) {
    o.alb *= 0.72;
    return o;
  }
  // where the sheet is folded together
  float a = atan(x.z, x.x), seam = abs(a) * length(y.xz);
  if (part < 0.5 && abs(x.y) < 0.90) {
    o.alb *= 1.0 - 0.40 * smoothstep(0.0022, 0.0006, abs(seam - 0.004));
    o.n = normalize(o.n + 0.5 * vec3(0, 0, sign(a)) * smoothstep(0.004, 0.002, abs(seam - 0.004)));
  }
  // rust starts where water stands and where the zinc is folded or knocked off: at the foot, the rim and the seam. Its stain runs down
  float foot = smoothstep(-0.70, -1.0, x.y), rim = smoothstep(0.93, 1.0, x.y), fold = part < 0.5 ? smoothstep(0.012, 0.0, seam) : 0.0;
  float grows = blooms(y, 3.0) + 0.24 * foot + 0.17 * rim + 0.16 * fold, runs = n3(vec3(y.x * 150.0, y.y * 9.0, y.z * 150.0) + 5.0);
  float stain = smoothstep(0.56, 0.80, grows + 0.16 * (runs - 0.5)), rust = smoothstep(0.69, 0.80, grows);
  o.alb = mix(o.alb, o.alb * vec3(0.86, 0.62, 0.40), 0.65 * stain);
  o.alb = mix(o.alb, mix(vec3(0.110, 0.045, 0.022), vec3(0.260, 0.110, 0.040), n3(y * 260.0)), 0.9 * rust);
  o.metal *= (1.0 - rust) * (1.0 - 0.4 * stain);
  return o;
}

Finish cupLook(vec3 x, vec3 y, vec3 n, float part) {
  // enamel is never quite flat
  bool rim = part < 1.5 && x.y > 0.925;
  vec3 q = y + 3.1;
  Finish o;
  o.metal = 0.0;
  o.shine = 0.55;
  o.n = normalize(n + 0.035 * (vec3(n3(q * 70.0), n3(q * 70.0 + 9.0), n3(q * 70.0 + 23.0)) - 0.5));
  o.alb = rim ? vec3(0.020, 0.055, 0.170) : vec3(0.760, 0.755, 0.715) * (0.94 + 0.10 * n3(q * 55.0));
  float speck = 0.0;
  {
    vec3 u, e;
    cellsAt(q / 0.0062, u, e);
    speck = step(e.x, 0.30) * smoothstep(0.10 + 0.13 * e.y, 0.06 + 0.10 * e.y, length(u)) * thingFine(0.0022);
  }
  if (!rim) o.alb = mix(o.alb, vec3(0.030, 0.060, 0.150), 0.85 * speck);
  // chips, black iron with a rusty edge
  float chip = n3(q * 105.0) + 0.16 * smoothstep(0.90, 1.0, abs(x.y)), bare = smoothstep(0.835, 0.850, chip),
        ring = smoothstep(0.800, 0.835, chip) - bare;
  o.alb = mix(mix(o.alb, vec3(0.290, 0.130, 0.050), 0.7 * ring), vec3(0.035, 0.030, 0.028), bare);
  o.shine *= 1.0 - bare;
  return o;
}

Finish shovelLook(vec3 x, vec3 y, vec3 n, float part) {
  if (part < -0.5)
    part = x.x < -0.30   ? float(BLADE)
           : x.x < -0.12 ? float(SOCKET)
           : x.x < 0.61  ? float(SHAFT)
           : x.x > 0.87  ? float(CROSSBAR)
                         : float(ARM_LEFT);
  int p = int(part + 0.5);
  Finish o;
  float ring;
  // ash, oiled
  if (p == SHAFT || p == CROSSBAR) {
    vec3 w = p == SHAFT ? y : y.zyx;
    o.alb = pine(w * vec3(1.0, 1.6, 1.6), 31.0 + part, ring) * vec3(0.92, 0.80, 0.66);
    o.n = normalize(n + 0.05 * (ring - 0.4) * vec3(0, 1, 1));
    o.metal = 0.0;
    o.shine = 0.22;
    return o;
  }
  o.n = scuffed(y, n, 0.9);
  float rubbed = p == BLADE ? smoothstep(-0.45, -0.85, x.x + 0.25 * (n3(y * 30.0) - 0.5)) : 0.25 * n3(y * 60.0),
        rust = smoothstep(0.60, 0.74, n3(y * 44.0 + 13.0)) * (1.0 - 0.8 * rubbed);
  // green paint, gone where the sand rubs
  vec3 paint = vec3(0.045, 0.110, 0.075) * (0.8 + 0.4 * n3(y * 25.0));
  float bare = clamp(rubbed + step(0.74, n3(y * 190.0)), 0.0, 1.0);
  o.alb = mix(paint, vec3(0.50, 0.50, 0.49), bare);
  o.alb = mix(o.alb, vec3(0.200, 0.088, 0.036), 0.75 * rust);
  o.metal = 0.85 * bare * (1.0 - rust);
  o.shine = mix(0.30, 0.15, bare);
  return o;
}

Finish thingLook(Body b, vec3 x, vec3 y, vec3 n, float part) {
  switch (b.type) {
    case CRATE: return crateLook(b, x, y, n, part);
    case STICK: return stickLook(b, y, n);
    case CAN: return canLook(b, x, y, n);
    case SHOVEL: return shovelLook(x, y, n, part);
    case BUCKET: return bucketLook(x, y, n, part);
    default: return cupLook(x, y, n, part);
  }
}
