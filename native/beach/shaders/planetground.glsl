// What the planet is made of and how its sea moves. Included by common.glsl.
#define PL pc.g.PLN
#define WORN ((int(pc.g.res2.z) & 64) == 0)   // the worn land and the formations; planet::worn on the processor
const int O_HILL = 4, O_FINE = 7, O_BROAD = 11, O_DRAIN = 12, O_TUFT = 13, O_PEBBLE = 14, O_CLOUD = 15, O_RIVER = 21, O_COVE = 22, O_RIDGE = 23;
const uint OSEED[24] = uint[](0x5f3759dfu, 0xfd6ed398u, 0x9ba64d51u, 0x39ddc70au, 0xff049b4eu, 0x27c57884u, 0x417d0da2u, 0x5f3759d1u, 0x5f3759d2u, 0x5f3759d3u, 0x5f3759d4u,
  0x5f3759e4u, 0x5f3671f4u, 0x318de8c0u, 0x741c15a2u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x2f1b3c77u, 0x66d1a9e3u, 0x39c5e1b7u);
const float OAMP[7] = float[](170.667, 85.333, 42.667, 21.333, 28.0, 10.0, 3.0);

uint phash(uint v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
// value noise on a lattice fixed in the planet: .x value -1..1, .yzw its slope per step of one radius
vec4 latNoise(ivec3 I, vec3 q, float f, uint s) {   // I: whole cells, q: the rest, f: cells per radius
  vec3 b = floor(q), u = q - b; ivec3 i = I + ivec3(b);
  vec3 w = u * u * u * (u * (6.0 * u - 15.0) + 10.0), dw = 30.0 * u * u * (u - 1.0) * (u - 1.0);
  uint x0 = s ^ phash(uint(i.x) + 0x9e3779b9u), x1 = s ^ phash(uint(i.x + 1) + 0x9e3779b9u), y0 = phash(uint(i.y) + 0x85ebca6bu), y1 = phash(uint(i.y + 1) + 0x85ebca6bu), z0 = phash(uint(i.z) + 0xc2b2ae35u), z1 = phash(uint(i.z + 1) + 0xc2b2ae35u);
  const float S = 2.0 / 4294967295.0;
  vec4 a = vec4(phash(x0 ^ y0 ^ z0), phash(x1 ^ y0 ^ z0), phash(x0 ^ y1 ^ z0), phash(x1 ^ y1 ^ z0)) * S - 1.0, c = vec4(phash(x0 ^ y0 ^ z1), phash(x1 ^ y0 ^ z1), phash(x0 ^ y1 ^ z1), phash(x1 ^ y1 ^ z1)) * S - 1.0;
  vec4 m = mix(a, c, w.z), dz = (c - a) * dw.z; vec2 r = mix(m.xz, m.yw, w.x), rz = mix(dz.xz, dz.yw, w.x), rx = (m.yw - m.xz) * dw.x;
  return vec4(mix(r.x, r.y, w.y), f * vec3(mix(rx.x, rx.y, w.y), (r.y - r.x) * dw.y, mix(rz.x, rz.y, w.y)));
}
vec4 planetNoise(int k, vec3 dl) { return latNoise(PL.I[k], PL.F[k] + PL.f[k] * dl, PL.f[k], OSEED[k]); }
// gullies: stripes that run down the slope, on the lattice of octave k with a point jittered in each cell. across: unit, along the
// contour. .x -1..1, .yzw its slope per radius (the weights' own slope left out, in planet.h too). planet.h gully() is the same
vec4 gully(int k, vec3 dl, vec3 across) {
  float f = PL.f[k]; vec3 q = PL.F[k] + f * dl, b = floor(q), u = q - b; ivec3 i = PL.I[k] + ivec3(b); vec3 w = u * u * u * (u * (6.0 * u - 15.0) + 10.0); uint s = OSEED[k] ^ 0x6a09e667u;
  float v = 0.0; vec3 dv = vec3(0.0);
  for (int c = 0; c < 8; c++) {
    ivec3 o = ivec3(c & 1, (c >> 1) & 1, c >> 2); uint h = phash(s ^ phash(uint(i.x + o.x) + 0x9e3779b9u) ^ phash(uint(i.y + o.y) + 0x85ebca6bu) ^ phash(uint(i.z + o.z) + 0xc2b2ae35u));
    vec3 d = u - vec3(o) - vec3(float(h & 1023u), float((h >> 10) & 1023u), float((h >> 20) & 1023u)) / 1023.0; float wt = (o.x == 1 ? w.x : 1.0 - w.x) * (o.y == 1 ? w.y : 1.0 - w.y) * (o.z == 1 ? w.z : 1.0 - w.z);
    float ph = 6.2831853 * dot(d, across); v += wt * cos(ph); dv -= wt * sin(ph) * 6.2831853 * f * across;
  }
  return vec4(v, dv);
}
float seen(int k, float foot) { return clamp(PL.R / (PL.f[k] * 3.0 * foot) - 0.6, 0.0, 1.0); }   // an octave finer than the pixel would only flicker

// the step from where the chart touches to the point p of it
vec3 chartStep(vec2 p) { vec2 a = p / PL.R; float d2 = dot(a, a), s = sqrt(1.0 + d2); return (PL.X * a.x + PL.Z * a.y - PL.N * (d2 / (s + 1.0))) / s; }
// far away, p is a direction and a distance along the globe from the camera
vec3 stepAt(vec2 p) {
  vec2 d = p - pc.g.cam.xz; float r2 = dot(d, d); if (r2 < 360000.0) return chartStep(p);
  float r = sqrt(r2), t = r / PL.R, h = sin(0.5 * t); return PL.cd + (PL.cx * d.x + PL.cz * d.y) * (sin(t) / r) - PL.cn * (2.0 * h * h);
}
// where a point of height y over p stands, seen from the camera: the globe falls away with distance
vec3 placeAt(vec2 p, float y) {
  vec2 d = p - pc.g.cam.xz; float r = length(d), t = r / PL.R; if (r < 1.0) return vec3(p.x, y, p.y);
  float rho = PL.R + y - PL.sea, h = sin(0.5 * t); return pc.g.cam + vec3(d.x / r * rho * sin(t), y - pc.g.cam.y - 2.0 * rho * h * h, d.y / r * rho * sin(t));
}

// y: height over the sea, g: its slope per radius; m, mg: the same without the small bumps. near: how close a river is (1 at its banks),
// calm: 1 on a river's water, flow: which way it runs on the chart
// ---- waterfalls. planet.h finds their places and has the same shape
float ssmin(float a, float b, float k) { float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
float fallBend(float u, float v) { return v + 0.9 * sin(min(u, 0.0) * 0.28); }   // metres from the middle of the stream above
float fallShape(float y, float u, float v, float b1, float b2, float top, float run) {
  float uu = u - 0.016 * v * v + 1.3 * b1 + 0.45 * b2, side = 1.0 - smoothstep(15.0, 40.0, length(vec2(min(u, 0.0) * 0.8, v))), t = clamp(uu / 2.6, 0.0, 1.0);
  float ground = max(y, top + 0.5 * b1 + 0.02 * max(-u, 0.0)), up = mix(y, ground, side) - 0.50 * smoothstep(2.1, 0.8, abs(fallBend(u, v))) * smoothstep(-22.0, -15.0, u) * side;
  float a = max(0.0, length(vec2(u - clamp(u, 2.5, run), v)) - 2.2), low = ssmin(y, -1.6 + 0.09 * a * a, 0.6); return mix(low, up, 1.0 - 0.56 * smoothstep(0.0, 0.34, t) - 0.44 * smoothstep(0.62, 1.0, t));
}
bool fallHere(vec3 dl, out int i, out vec2 uv) { for (i = 0; i < PL.falls.x; i++) { vec3 d = dl - PL.fall[3 * i].xyz; if (dot(d, d) * PL.R * PL.R < 2116.0) { uv = vec2(dot(d, PL.fall[3 * i + 1].xyz), dot(d, PL.fall[3 * i + 2].xyz)) * PL.R; return true; } } uv = vec2(1e3); return false; }
// rock that neither slides nor is dug: the cliff, the bed above it and the pool. 0 to 1
float fallRock(vec2 uv, vec3 dl) { float uu = uv.x - 0.016 * uv.y * uv.y + 1.3 * planetNoise(9, dl).x + 0.45 * planetNoise(10, dl).x; return max(smoothstep(-1.3, -0.5, uu) * smoothstep(4.2, 3.0, uu) * smoothstep(31.0, 24.0, abs(uv.y)), max(smoothstep(2.7, 1.9, abs(fallBend(uv.x, uv.y))) * smoothstep(-18.0, -16.0, uv.x) * smoothstep(2.0, 0.5, uv.x), smoothstep(5.2, 3.8, length(vec2(uv.x - clamp(uv.x, 2.5, 7.0), uv.y))))); }
// the water on its way down: how much of it is here. x: from the spring to the foot of the cliff
float fallWater(vec2 uv) { float w = fallBend(uv.x, uv.y), b = uv.x < 0.0 ? 1.0 : 1.0 + 0.16 * uv.x; return clamp(1.0 - w * w / (1.9 * b * b), 0.0, 1.0) * smoothstep(-16.5, -15.0, uv.x) * smoothstep(4.6, 3.2, uv.x); }

// ---- the moon (planet.h has the same sums). Plains of old lava between highlands, and bowls of every size from 6 km to a hand's breadth.
// An octave of craters is a lattice of cells: a cell may hold one bowl, its middle, size and age out of the cell's numbers
#define LUNA (MAP == 2 && PL.falls.w == 1)
const float RMOON = 31700.0, MOONUP = 2200.0;   // radius, and how far the ground lies above it, so that nothing is ever below the level the sea would have
const int CRAT[11] = int[](4, 5, 6, 15, 16, 17, 18, 19, 20, 21, 22);
const float MF[24] = float[](3.52, 9.06, 24.4, 63.4, 1.585, 3.96, 9.9, 792.5, 2641.7, 6604.0, 26417.0, 191.0, 38.0, 11321.0, 4403.0, 24.77, 62.2, 154.6, 386.6, 960.6, 2438.0, 6096.0, 15095.0, 13.8);
float eMaria = 0.0, eFresh = 0.0, eSeen = 1.0;      // how much lava plain, how much bright young rubble, where moonAt looked last
float rise(float a, float b, float x, out float d) { float t = clamp((x - a) / (b - a), 0.0, 1.0); d = 6.0 * t * (1.0 - t) / (b - a); return t * t * (3.0 - 2.0 * t); }   // smoothstep and its slope
vec4 craters(ivec3 I, vec3 q, float f, uint seed) {
  vec3 b = floor(q - 0.5), u = q - b; ivec3 i = I + ivec3(b); vec4 r = vec4(0.0);
  uint X[2] = uint[](phash(uint(i.x) + 0x9e3779b9u), phash(uint(i.x + 1) + 0x9e3779b9u)), Y[2] = uint[](phash(uint(i.y) + 0x85ebca6bu), phash(uint(i.y + 1) + 0x85ebca6bu)), Z[2] = uint[](phash(uint(i.z) + 0xc2b2ae35u), phash(uint(i.z + 1) + 0xc2b2ae35u));
  for (int c = 0; c < 8; c++) {
    uint h = phash(seed ^ X[c & 1] ^ Y[c >> 1 & 1] ^ Z[c >> 2]), g = phash(h + 0x9e3779b9u); if ((g & 255u) > 150u) continue;
    vec3 d = u - vec3(c & 1, c >> 1 & 1, c >> 2) - vec3(h & 1023u, h >> 10 & 1023u, h >> 20 & 1023u) / 1023.0; float t = float(g >> 8 & 1023u) / 1023.0, age = 0.25 + 0.75 * float(g >> 18 & 1023u) / 1023.0, rr = 0.09 + 0.22 * t * t, s = dot(d, d) / (rr * rr); if (s >= 2.56) continue;
    float rad = rr * RMOON / f, big = smoothstep(400.0, 3000.0, rad), D = mix(0.28, 0.13, big), p, e;   // a bowl, a sharp rim, rubble that thins out; in the middle of a large one a peak
    if (s < 1.0) { float k = 0.07 * big * exp(-28.0 * s); p = (D + 0.06) * s - D + k; e = D + 0.06 - 28.0 * k; } else { float w = (2.56 - s) / 1.56; p = 0.06 * w * w; e = -0.12 * w / 1.56; }
    r.x += rad * age * p; r.yzw += d * (rad * age * e * 2.0 / (rr * rr) * f); eFresh += eSeen * smoothstep(0.84, 1.0, age) * (1.0 - s / 2.56);
  }
  return r;
}
struct Earth { float y; vec3 g; float m; vec3 mg; float near, calm; vec2 flow; float dune; };
float eO[7], eF[4], eBroad, eTuft;     // the noise the last call of earthAt worked out, each already faded by seen(): octaves 0 to 6, then O_FINE to O_FINE + 3. What follows at the same place takes it from here
vec4 moonNoise(bool ball, int k, vec3 a) { return ball ? latNoise(ivec3(0), a * MF[k], MF[k], OSEED[k]) : planetNoise(k, a); }
Earth moonAt(bool ball, vec3 a, float foot) {   // ball: a is a direction from the moon's middle, for the moon in the sky. Else a step from where the chart touches
  Earth o; o.near = o.calm = o.dune = 0.0; o.flow = vec2(0.0); eFresh = 0.0; vec4 n0 = moonNoise(ball, 0, a), n1 = moonNoise(ball, 1, a), n2 = moonNoise(ball, 2, a), n3 = moonNoise(ball, 3, a); for (int k = 0; k < 7; k++) eO[k] = 0.0; eO[0] = n0.x; eO[6] = n3.x; for (int k = 0; k < 4; k++) eF[k] = 0.0;
  vec4 w = n0 * 0.50 + n1 * 0.50 + n2 * 0.34 + n3 * 0.17; float dm, m = rise(-0.06, 0.34, w.x, dm); eMaria = m; vec4 y = n0 * 260.0 + n1 * 130.0 + (n2 * 55.0 + n3 * 18.0) * (1.0 - 0.7 * m); y -= vec4(260.0 * m, 260.0 * dm * w.yzw); o.m = y.x + MOONUP; o.mg = y.yzw;
  for (int c = 0; c < 11; c++) {
    int k = CRAT[c]; float f = ball ? MF[k] : PL.f[k], s = clamp(RMOON / (f * 9.0 * foot) - 0.6, 0.0, 1.0); if (s <= 0.0) break; eSeen = s;
    vec3 q = a * f; vec3 b = floor(q); y += (ball ? craters(ivec3(b), q - b, f, OSEED[k]) : craters(PL.I[k], PL.F[k] + q, f, OSEED[k])) * s * (c < 3 ? 1.0 - 0.75 * m : c < 5 ? 1.0 - 0.4 * m : 1.0); if (c < 7) { o.m = y.x + MOONUP; o.mg = y.yzw; }
  }
  if (!ball) { const float A[4] = float[](0.30, 0.09, 0.045, 0.012); for (int k = 0; k < 4; k++) { float s = seen(O_FINE + k, foot); if (s <= 0.0) break; vec4 n = planetNoise(O_FINE + k, a); eF[k] = n.x * s; y += n * A[k] * s; } }
  o.y = y.x + MOONUP; o.g = y.yzw; return o;
}
vec3 moonColour(float tiny) { return mix(vec3(0.300, 0.290, 0.272), vec3(0.150, 0.150, 0.152), eMaria) * (1.0 + 0.55 * min(eFresh, 1.0)) * (1.0 + 0.20 * tiny); }

// a river or creek along the zero line of an octave of noise. Its valley cuts into land up to about 11 m high; its water is the sea's
void riverAt(int k, vec3 dl, float foot, float deep, float dry, float y0, inout float y, inout vec3 g, inout Earth o) {   // dry: 1 where it has run out; y0: the land before any river
  float s = seen(k, foot); if (s <= 0.0 || y < -1.5 || y > 40.0) return; vec4 n = planetNoise(k, dl); float f = PL.f[k], l = max(length(n.yzw), 0.5 * f), d = abs(n.x) * PL.R / l, q = sqrt(d * d + 9.0), over = max(0.0, y - 11.0);
  float bed = -deep + 0.35 * (q - 3.0) + over * 1.1 + (1.0 - s + dry) * 30.0, gone = smoothstep(0.3, 2.0, y0) * s * smoothstep(0.12, 0.0, dry) * smoothstep(1.5, 0.0, over), c = smoothstep(8.5, 5.0, d + 2.2 * (1.1 - deep)) * gone; o.near = max(o.near, smoothstep(17.0, 6.0, d + 3.0 * (1.1 - deep)) * gone);
  vec3 gb = n.yzw * (sign(n.x) * 0.35 * d / q * PL.R / l) + (over > 0.0 ? 1.1 : 0.0) * g; float h = clamp(0.5 + 0.5 * (bed - y) / 0.8, 0.0, 1.0); y = mix(bed, y, h) - 0.8 * h * (1.0 - h); g = mix(gb, g, h);
  if (c > o.calm) { o.calm = c; vec2 t = vec2(dot(n.yzw, PL.X), dot(n.yzw, PL.Z)) / l; o.flow = vec2(-t.y, t.x); }
}
vec4 ridge(vec4 n) { float q = sqrt(n.x * n.x + 0.0025), r = 1.0 - q; return vec4(r * r, -2.0 * r * n.x / q * n.yzw); }   // a sharp crest along the zero line of the noise
Earth earthAt(vec3 dl, float foot) {
  if (LUNA) return moonAt(false, dl, foot);
  float raw = 0.0, crag = 1.0, mtn = 0.0; vec3 g = vec3(0.0); vec4 on[7]; for (int k = 0; k < 7; k++) on[k] = vec4(0.0);
  for (int k = 0; k < 7; k++) { float s = seen(k, foot); if (s <= 0.0) break; on[k] = planetNoise(k, dl) * s; vec4 n = on[k] * OAMP[k]; raw += n.x; g += n.yzw; }
  for (int k = 0; k < 7; k++) eO[k] = on[k].x; vec4 f0 = vec4(0.0); { float s = seen(O_FINE, foot); if (s > 0.0) f0 = planetNoise(O_FINE, dl); eF[0] = f0.x * s; }
  { float s = seen(O_COVE, foot); if (s > 0.0 && abs(raw) < 50.0) { vec4 n = planetNoise(O_COVE, dl); float q = sqrt(n.x * n.x + 0.01), c = 9.0 * s * (0.33 - q), ex = exp(-raw * raw / 300.0); g = g * (1.0 - c * ex * raw / 150.0) - 9.0 * s * ex * n.x / q * n.yzw; raw += c * ex; } }   // coves: round bays between headlands
  float v = raw * raw / 16.0, e = 1.2 * exp(-v); Earth o; o.y = raw * (1.0 + e); o.g = g * (1.0 + e * (1.0 - 2.0 * v)); o.near = o.calm = o.dune = 0.0; o.flow = vec2(0.0);   // a steeper beach face, then a level berm
  if (raw > 0.0) {                     // low plains a few metres over the sea, where water is never far, and here and there mountains
    float t = tanh(o.y / 8.0), up = (raw - 90.0) / 15.0, ex = exp(min(up, 40.0)), k = 1.0 - t * t; o.y = 8.0 * t + 0.06 * raw + 7.5 * log(1.0 + ex) - 0.0185676 * exp(-2.0 * raw); o.g = o.g * k + g * (0.06 + 0.5 * ex / (1.0 + ex) + 0.0371352 * exp(-2.0 * raw));   // the last part: no step where land meets sea
    if (raw > 12.0) { vec4 w = 0.85 * on[3] + 0.35 * on[2]; float d1, d2, k1 = rise(-0.06, 0.50, w.x, d1), k2 = rise(12.0, 48.0, raw, d2), m = k1 * k2; if (m > 0.0) {   // mountains
      vec4 a = ridge(planetNoise(O_RIDGE, dl)), b = ridge(on[4]), c = ridge(on[5]), d = ridge(on[6]); float h = 30.0 + 520.0 * a.x + 290.0 * a.x * b.x + 120.0 * b.x * c.x + 46.0 * c.x * d.x + 14.0 * d.x; vec3 gh = (520.0 + 290.0 * b.x) * a.yzw + (290.0 * a.x + 120.0 * c.x) * b.yzw + (120.0 * b.x + 46.0 * d.x) * c.yzw + (46.0 * c.x + 14.0) * d.yzw;
      o.y += m * h; o.g += m * gh + h * (d1 * k2 * w.yzw + k1 * d2 * g); crag = 1.0 + 3.5 * m; mtn = m; } }
    if (WORN && raw > 8.0) {          // hills on the plain, from nothing near the coast: never below it, so no sea inland. planet.h has the same
      float d, s = rise(8.0, 28.0, raw, d); vec4 a = on[4] + vec4(1, 0, 0, 0), b = on[5] + vec4(1, 0, 0, 0), c = on[6] + vec4(1, 0, 0, 0);
      float h = 26.0 * a.x * a.x + 10.0 * b.x * b.x + 3.0 * c.x * c.x; o.y += s * h; o.g += s * (52.0 * a.x * a.yzw + 20.0 * b.x * b.yzw + 6.0 * c.x * c.yzw) + h * d * g; }
    if (WORN) {                        // worn by water: each octave of gullies runs down the land above it, so the finer ones branch off the coarser
      // rounded crests, so the slope turns smoothly and the finer octaves follow it without steps; full depth only on mountains, and more here than there
      const int GK[4] = int[](6, 7, 8, 9); const float GA[4] = float[](16.0, 5.0, 1.6, 0.5); vec3 up = normalize(PL.N + dl); float amt = (0.35 + 0.65 * mtn) * (0.35 + 0.65 * smoothstep(-0.4, 0.4, planetNoise(O_BROAD, dl).x));
      for (int i = 0; i < 4; i++) { float s = seen(GK[i], foot); if (s <= 0.0) break; vec3 gt = o.g - up * dot(o.g, up); float sl = length(gt) / PL.R, st = s * amt * smoothstep(6.0, 20.0, o.y) * smoothstep(0.08, 0.35, sl); if (st <= 0.0) continue;
        vec4 n = gully(GK[i], dl, normalize(cross(up, gt))); float q = sqrt(n.x * n.x + 0.02); o.y += st * GA[i] * (0.5 - q); o.g -= st * GA[i] * (n.x / q) * n.yzw; }
    }
    float ry = o.y, y0 = o.y; vec3 rg = o.g, g0 = o.g; float gate = smoothstep(0.27, 0.41, 0.7 * on[2].x + 0.4 * on[3].x); if (gate > 0.0) riverAt(O_RIVER, dl, foot, 1.1, 1.0 - gate, o.y, ry, rg, o); o.y = ry; o.g = rg;
    if (y0 < 7.2 && o.y > 1.2) { float s = seen(O_FINE, foot), da, db, dc, a = rise(1.2, 3.0, o.y, da), b = 1.0 - rise(5.2, 7.2, y0, db); vec4 m = on[3] - 0.6 * on[2]; float c = rise(-0.30, 0.05, m.x, dc), w = a * b * c;
      if (w > 0.0) { vec4 n = f0; float q = sqrt(n.x * n.x + 0.004), r = 1.0 - q, e = s * (3.6 * r * r - 1.1); o.dune = w; o.g += e * (da * b * c * o.g - db * a * c * g0 + dc * a * b * m.yzw) - w * s * 7.2 * r * n.x / q * n.yzw; o.y += w * e; } }   // dunes: ridges with sharp crests, about 40 m apart
  }
  int fi; vec2 uv; if (PL.falls.x > 0 && foot < 12.0 && fallHere(dl, fi, uv)) {
    float top = PL.fall[3 * fi].w, run = PL.fall[3 * fi + 1].w, b1 = planetNoise(9, dl).x, b2 = planetNoise(10, dl).x * seen(10, foot), y0 = o.y; const float E = 0.10; o.y = fallShape(y0, uv.x, uv.y, b1, b2, top, run);
    float dy = (fallShape(y0 + E, uv.x, uv.y, b1, b2, top, run) - o.y) / E, du = (fallShape(y0, uv.x + E, uv.y, b1, b2, top, run) - o.y) / E, dv = (fallShape(y0, uv.x, uv.y + E, b1, b2, top, run) - o.y) / E; o.g = o.g * dy + (PL.fall[3 * fi + 1].xyz * du + PL.fall[3 * fi + 2].xyz * dv) * PL.R; o.near = max(o.near, 0.35 * smoothstep(12.0, 5.0, abs(uv.y)) * step(0.0, uv.x));
  }
  o.m = o.y; o.mg = o.g; float L = smoothstep(1.0, 6.0, o.y); float A[4] = float[](0.60 * L, 0.03 + 0.14 * L, 0.08, 0.015 + 0.01 * L);
  eF[1] = eF[2] = eF[3] = 0.0; for (int k = 0; k < 4; k++) { float s = seen(O_FINE + k, foot); if (s <= 0.0) break; vec4 n = k < 1 ? f0 : planetNoise(O_FINE + k, dl); eF[k] = n.x * s; n *= A[k] * s * (k < 1 ? crag : 1.0); o.y += n.x; o.g += n.yzw; }
  return o;
}
// the window is at most 8 m deep: deeper water looks the same and would only be slower to work out
void shelf(inout float y, inout vec3 g) { if (y < -6.0) { float e = exp((y + 6.0) * 0.5); y = -8.0 + 2.0 * e; g *= e; } }
vec2 chartSlope(vec3 g) { return vec2(dot(g, PL.X), dot(g, PL.Z)) / PL.R; }

// high up: bare rock where it is steep, and snow, which is sand to the physics and white to the eye
const vec3 SNOWC = vec3(0.66, 0.70, 0.77);
float snowHere(float y) { return LUNA ? 0.0 : smoothstep(290.0, 330.0, y); }
// soil does not stay on steep ground: bare rock from a slope of about 0.42 (23 degrees), all of it by 0.68. Before the land was worn, only high up
float cragOf(float y, float grade) { return LUNA ? 0.0 : WORN ? smoothstep(0.42, 0.68, grade) * smoothstep(8.0, 22.0, y) : smoothstep(0.55, 0.85, grade) * smoothstep(18.0, 40.0, y); }
// what the ground is made of, as sand, mud, gravel and moss. grade: its slope. top: the surface, deep: from half a metre down
// call it right after earthAt for the same place
void strataAt(vec3 dl, float foot, Earth e, float grade, out vec3 top, out vec3 deep) {
  if (LUNA) { eBroad = 0.0; eTuft = -9.0; top = vec3(0.0, 0.05 + 0.40 * smoothstep(0.40, 0.75, grade) + 0.35 * smoothstep(0.5, 1.2, eFresh), 0.0); deep = vec3(0.0, 0.35, 0.0); return; }   // dust that lies like dry sand, with stones in it
  float y = e.y, sp = seen(O_PEBBLE, foot), pebble = sp > 0.0 ? planetNoise(O_PEBBLE, dl).x * sp : 0.0, sb = seen(O_BROAD, foot), broad = sb > 0.0 ? planetNoise(O_BROAD, dl).x * sb : 0.0, shingle = smoothstep(0.30, 0.79, pebble + 0.17 * broad);
  eBroad = broad; eTuft = -9.0; if (y < 1.2 && e.near <= 0.0) { top = vec3(0.0, (0.01 + 0.12 * shingle) * smoothstep(-5.0, -0.3, y), 0.0); deep = vec3(0.0, (0.08 + 0.27 * shingle) * smoothstep(-12.0, -1.0, y), 0.0); return; }   // beach and sea floor, without the noise only the land needs
  float sd = seen(O_DRAIN, foot), drain = sd > 0.0 ? planetNoise(O_DRAIN, dl).x * sd : 0.0, st = seen(O_TUFT, foot), tuft = st > 0.0 ? planetNoise(O_TUFT, dl).x * st : 0.0;
  eTuft = tuft; float land = max(smoothstep(1.7, 4.2 + 1.2 * broad, y + 0.5 * tuft), e.near), high = smoothstep(365.0, 430.0, y + 30.0 * broad - 110.0 * max(0.0, grade - 0.55)), bare = max(smoothstep(190.0, 290.0, y + 25.0 * broad), 0.83 * smoothstep(0.30, 0.55, grade));
  float lat = abs(PL.N.y + dl.y), climate = 0.6 * eO[0] + 0.5 * eO[1] + 0.35 * eO[3] + 0.35 - 1.1 * smoothstep(0.1, 0.75, lat), arid = smoothstep(-0.05, 0.35, climate), lush = smoothstep(-0.05, -0.45, climate);   // whole dry and green regions: deserts round the middle, green land north and south
  float w = 0.55 * (1.0 - seen(O_BROAD, foot));   // from far off a patch is smaller than a pixel: show the share of the land it covers
  float bar = smoothstep(-0.05, 0.30, pebble + 0.5 * tuft + 0.2 * broad) * e.near, gravel = land * max(max(0.02 + 0.7 * bare, 0.85 * bar), 0.60 * smoothstep(0.50 - w, 0.78 + w, 0.65 * broad + 0.15 * pebble + 0.35 * drain + 0.12 * tuft));
  if (WORN) gravel = max(gravel, land * 0.9 * smoothstep(0.28, 0.38, grade) * smoothstep(0.62, 0.48, grade) * smoothstep(15.0, 25.0, y));   // scree: stones that fell off the rock above lie on the slope below it
  float mud = (1.0 - gravel) * land * max(0.92 * smoothstep(0.15, 0.75, e.near + 0.25 * tuft), 0.75 * smoothstep(0.48 - w, 0.74 + w, -0.75 * drain + 0.35 * broad + 0.10 * tuft + 0.05 * pebble - 0.30 * arid)) * (1.0 - 0.8 * bare);
  float moss = (1.0 - gravel - mud) * land * 0.94 * smoothstep(-0.62 - w, -0.34 + w, 0.40 * broad + 0.40 * drain + 0.16 * tuft + 0.07 * pebble - 0.85 * arid + 0.30 * lush) * (1.0 - bare) * smoothstep(1.4, 3.0, y);
  if (e.dune > 0.0) { float k = smoothstep(0.0, 0.25, e.dune) * (1.0 - e.near), marram = 0.36 * smoothstep(-0.12 - w, 0.42 + w, 0.6 * tuft + 0.5 * drain + 0.25 * broad) * smoothstep(1.8, 3.4, y); mud *= 1.0 - k; gravel *= 1.0 - k; moss = mix(moss, marram, k); }   // dunes are sand, with beach grass here and there
  { float bareSand = max(0.0, 1.0 - gravel - mud - moss) * smoothstep(22.0, 45.0, y); gravel += 0.45 * bareSand; mud += 0.55 * bareSand; }   // no beaches on the mountains
  if (high > 0.0) { mud *= 1.0 - high; gravel *= 1.0 - high; moss *= 1.0 - high; }
  top = vec3(mud, gravel, moss) * 0.999; float soil = min(1.0, mud + moss), pg = 0.12 + 0.5 * gravel + 0.15 * shingle; deep = vec3(max(soil, 0.15 * land) * (1.0 - pg), pg, 0.0) * 0.999;
}
vec3 strataDepth(vec3 top, vec3 deep, float d) {
  if (d <= 0.015) return top; float left = top.z * (1.0 - smoothstep(0.015, 0.045, d)); vec3 soil = vec3(top.x + top.z - left, top.y, left); return mix(soil, deep, smoothstep(0.25, 0.65, d));
}

// woods: how many of the places for a tree are taken. planet.h has the same sums and plants the trees
float climateAt(vec3 dl, float foot) { return planetNoise(1, dl).x + 0.45 * planetNoise(3, dl).x * seen(3, foot); }
float woodsAt(vec3 dl, float foot, float y) {
  if (y < 7.0) return 0.0;
  float g = planetNoise(5, dl).x * seen(5, foot) + 0.5 * planetNoise(6, dl).x * seen(6, foot), m = (1.0 - smoothstep(0.05, 0.30, climateAt(dl, foot))) * smoothstep(7.0, 9.0, y) * (1.0 - smoothstep(170.0, 250.0, y)); return m * (0.0016 + 0.095 * smoothstep(0.26, 0.62, g));
}
// the same right after earthAt for that place
float woodsHere(float y) {
  if (y < 7.0) return 0.0;
  float g = eO[5] + 0.5 * eO[6], m = (1.0 - smoothstep(0.05, 0.30, eO[1] + 0.45 * eO[3])) * smoothstep(7.0, 9.0, y) * (1.0 - smoothstep(170.0, 250.0, y)); return m * (0.0016 + 0.095 * smoothstep(0.26, 0.62, g));
}
float treesGone(float far, float steep) { far *= 550.0 / pc.g.opt[4].z; return max(smoothstep(470.0, 550.0, far), smoothstep(290.0, 340.0, far) * smoothstep(0.60, 0.80, steep)); }   // 1: no single trees drawn at this distance, the ground has their colour instead

// ---- the ocean: swell from the open sea that turns towards every coast, slows, rises and breaks there
struct Sea { float e; vec2 g, v; float foam; };   // height over the level sea, its slope and speed on the chart, how white it is
const float SHW[4] = float[](7.1, 5.6, 4.4, 3.1), SHA[4] = float[](0.150, 0.105, 0.070, 0.040), OPT[6] = float[](7.1, 5.6, 4.4, 3.5, 2.8, 2.2), OPA[6] = float[](0.17, 0.13, 0.09, 0.055, 0.035, 0.022);
Sea seaAt(vec3 dl, Earth land, float foot) {
  float y = land.m; vec2 slope = chartSlope(land.mg);   // of the sea floor, without its small bumps
  Sea o = Sea(0.0, vec2(0.0), vec2(0.0), 0.0); float d = -y; if (d < -0.6) return o; float dd = max(d, 0.05), open = smoothstep(2.0, 6.5, d), w = pc.g.sea.x * (1.0 - 0.93 * land.calm);
  if (open > 0.0) { const float c = 8.86; for (int i = 0; i < 6; i++) {
    float om = 2.0 * PI / OPT[i], s = clamp(c * OPT[i] / (foot * 4.0) - 0.5, 0.0, 1.0); if (s <= 0.0) break; float a = PL.ph[i] + PL.kR[i] * dot(PL.D[i], dl) - om * pc.t, A = OPA[i] * w * open * s; vec2 k = vec2(dot(PL.D[i], PL.X), dot(PL.D[i], PL.Z)); float e = A * sin(a);
    o.e += e; o.g += A * cos(a) * PL.kR[i] / PL.R * k; o.v += e * sqrt(G / dd) * k; } }
  if (open < 1.0) {                    // near a coast the crests follow the depth: the phase is the time a wave needs from here to the beach
    float sq = sqrt(dd / G), n = planetNoise(O_BROAD, dl).x + 0.35 * planetNoise(O_FINE, dl).x, gl = length(slope); vec2 up = gl > 1e-4 ? slope / gl : vec2(0.0); float A0 = (1.0 - open) * w * min(1.0, 1.15 * max(d, 0.0)), tau = 20.0 * sq;
    float sets = 0.92 + 0.24 * sin(0.135 * (pc.t + tau) + 2.0 * n), big = 0.0;
    for (int i = 0; i < 4; i++) {
      float om = 2.0 * PI / SHW[i], a = om * (pc.t + tau) + (2.4 + float(i)) * n + 1.7 * float(i), A = SHA[i] * A0 * sets, e = A * (sin(a) + 0.25 * sin(2.0 * a)), dphi = om * 10.0 / sqrt(G * dd);
      o.e += e; o.g -= A * (cos(a) + 0.5 * cos(2.0 * a)) * min(dphi * gl, 0.9) * up; o.v += e * sqrt(G / dd) * up; big += SHA[i] * sin(a - 0.5);
    }
    float s = (pc.t - pc.g.sea.y + tau - 13.0) / 0.9, a = 0.6 * max(1.0, pc.g.opt[8].z) * exp(-s * s) * min(1.0, d) * (1.0 - open); if (a > 0.001) { o.e += a; o.v += a * sqrt(G / dd) * up; }   // the big wave (key G)
    float surf = smoothstep(1.7, 0.8, d) * smoothstep(-0.02, 0.10, d); o.foam = surf * smoothstep(0.02, 0.22, big * sets * w) + 0.55 * smoothstep(0.34, 0.08, d) * smoothstep(-0.04, 0.03, d);
  }
  float blow = smoothstep(8.0, 20.0, pc.g.wind.z); if (blow > 0.0 && open > 0.0) o.foam = max(o.foam, open * blow * smoothstep(0.55, 1.35, o.e / (0.45 * max(w, 0.1)) + 0.75 * blow * planetNoise(O_PEBBLE, dl).x + 0.45 * planetNoise(O_FINE + 2, dl).x) * 0.8);   // white caps
  o.foam *= 1.0 - land.calm; o.v += 0.5 * land.calm * land.flow;   // a river flows
  return o;
}
