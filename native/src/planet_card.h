// The pictures of the start menu, made by the graphics card: the planet and its moon seen from space, slowly turning. One view
// is the card you click, the other fills the window behind it. Land and clouds are worked out once into maps wrapped round the
// globe, so a frame only looks them up and adds light and air. A driver that refuses these shaders gets a plain still picture
// made by the processor (paintStill).
#pragma once
#include "ui.h"

namespace planetcard {

// one triangle that covers the whole target
inline const char* const COVER = R"(#version 450
void main(){ gl_Position = vec4(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1, 0, 1); })";

inline const char* const NOISE = R"(#version 450
uvec3 scramble(uvec3 v){
  v = v * 1664525u + 1013904223u;
  v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
  v ^= v >> 16u;
  v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
  return v;
}
vec3 hash3(vec3 cell){ return vec3(scramble(uvec3(ivec3(cell)))) / 4294967295.0; }
float corner(vec3 i, vec3 f, vec3 c){ return dot(hash3(i + c) * 2.0 - 1.0, f - c); }
// smooth noise round 0, about -0.8 to 0.8
float noise(vec3 p){
  vec3 i = floor(p), f = p - i, u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  return mix(mix(mix(corner(i, f, vec3(0,0,0)), corner(i, f, vec3(1,0,0)), u.x), mix(corner(i, f, vec3(0,1,0)), corner(i, f, vec3(1,1,0)), u.x), u.y),
             mix(mix(corner(i, f, vec3(0,0,1)), corner(i, f, vec3(1,0,1)), u.x), mix(corner(i, f, vec3(0,1,1)), corner(i, f, vec3(1,1,1)), u.x), u.y), u.z);
}
// every octave is turned, or the grid of the noise shows
const mat3 TURN = mat3(0.00, 1.60, 1.20, -1.60, 0.72, -0.96, -1.20, -0.96, 1.28);
float fbm(vec3 p, int octaves, float keep){
  float sum = 0.0, a = 0.5;
  for (int i = 0; i < octaves; i++){ sum += a * noise(p); p = TURN * p + 17.3; a *= keep; }
  return sum;
}
vec3 fbm3(vec3 p, int octaves){ return vec3(fbm(p, octaves, 0.5), fbm(p + 31.7, octaves, 0.5), fbm(p + 74.1, octaves, 0.5)); }
)";

// both baking shaders: from a pixel of one face of the cube to the direction it stands for
inline const char* const FACE = R"(
uniform int uFace; uniform float uSize;
vec3 direction(){
  vec2 a = gl_FragCoord.xy / uSize * 2.0 - 1.0;
  vec3 d = uFace == 0 ? vec3(1, -a.y, -a.x) : uFace == 1 ? vec3(-1, -a.y, a.x) : uFace == 2 ? vec3(a.x, 1, a.y)
         : uFace == 3 ? vec3(a.x, -1, -a.y) : uFace == 4 ? vec3(a.x, -a.y, 1) : vec3(-a.x, -a.y, -1);
  return normalize(d);
}
)";

// first the height of the ground; 0 is the sea's edge
inline const char* const GROUND = R"(
out float o;
float ridges(vec3 p){
  float sum = 0.0, a = 0.5, w = 1.0;
  for (int i = 0; i < 8; i++){
    float n = 1.0 - abs(noise(p)) * 1.9;
    n *= n * w;
    w = clamp(n * 1.6, 0.0, 1.0);
    sum += n * a;
    a *= 0.52;
    p = TURN * p + 9.1;
  }
  return sum;
}
void main(){
  vec3 p = direction();
  vec3 bend = fbm3(p * 1.9 + 5.0, 5);
  float land = fbm(p * 1.25 + bend * 0.75 + 41.6, 10, 0.54) - 0.035;
  // mountains stand in chains, along the lines where a slow noise passes 0
  float chain = 1.0 - smoothstep(0.0, 0.13, abs(noise(p * 1.7 + bend * 0.9 + 13.0)));
  float inland = smoothstep(0.0, 0.10, land);
  o = land + inland * (0.03 + 0.75 * chain) * ridges(p * 8.0 + bend * 0.8) * 0.30;
}
)";

// then what the views look up. o0: colour of the ground as a square root, and how much of it is water.
// o1: the slope to the east and to the north, thick clouds, and thin high ones
inline const char* const MAPS = R"(
uniform samplerCube uGround;
layout(location = 0) out vec4 o0; layout(location = 1) out vec4 o1;

vec3 landColour(vec3 p, float h, float steep){
  float north = abs(p.y), wild = fbm(p * 5.0 + 60.0, 6, 0.55), fine = fbm(p * 38.0 + 8.0, 5, 0.6);
  float warm = 1.0 - pow(north, 1.6) * 1.15 - max(h, 0.0) * 1.5 + wild * 0.16;
  // rain falls at the equator and halfway to the poles; between them lie the deserts
  float wet = 0.66 + 0.42 * cos(north * 9.5) - 0.12 * north + fbm(p * 2.3 + 21.0, 5, 0.5) * 1.3 + fine * 0.22;
  vec3 sand = mix(vec3(0.43, 0.30, 0.145), vec3(0.32, 0.185, 0.080), smoothstep(-0.2, 0.3, wild + fine * 0.5));
  vec3 grass = mix(vec3(0.20, 0.165, 0.070), vec3(0.105, 0.120, 0.042), smoothstep(-0.25, 0.25, fine));
  vec3 forest = mix(vec3(0.030, 0.056, 0.012), vec3(0.066, 0.092, 0.022), smoothstep(-0.3, 0.3, fine + wild * 0.5));
  vec3 cold = mix(vec3(0.036, 0.050, 0.028), vec3(0.125, 0.122, 0.072), smoothstep(0.36, 0.18, warm));
  vec3 c = mix(mix(sand, grass, smoothstep(0.22, 0.44, wet)), forest, smoothstep(0.42, 0.66, wet));
  c = mix(cold, c, smoothstep(0.34, 0.52, warm));
  c = mix(c, vec3(0.175, 0.145, 0.105) * (1.0 + fine), smoothstep(0.14, 0.32, h + steep * 0.02) * 0.65);
  return mix(c, vec3(0.80, 0.84, 0.88), smoothstep(0.17, 0.07, warm + fine * 0.12));
}

vec3 seaColour(vec3 p, float h){
  float warm = 1.0 - pow(abs(p.y), 1.6);
  vec3 c = mix(vec3(0.0030, 0.0125, 0.0360), vec3(0.0050, 0.0230, 0.0480), smoothstep(-0.3, 0.3, fbm(p * 3.0, 5, 0.5)));
  c = mix(c, vec3(0.012, 0.060, 0.085), smoothstep(-0.085, -0.010, h));
  c = mix(c, vec3(0.045, 0.200, 0.200), smoothstep(-0.020, 0.0, h) * smoothstep(0.35, 0.8, warm));
  float ice = smoothstep(0.935, 0.965, abs(p.y) + fbm(p * 9.0 + 3.0, 7, 0.6) * 0.16);
  return mix(c, vec3(0.62, 0.70, 0.76), ice);
}

// great storms wind the air round themselves, the other way south of the equator
vec3 wound(vec3 p, out float storm){
  storm = 0.0;
  for (int i = 0; i < 16; i++){
    vec3 r = hash3(vec3(i, 7, 3));
    float side = (i & 1) == 0 ? 1.0 : -1.0, y = side * mix(0.22, 0.78, r.y), a = r.x * 6.2832, size = mix(0.10, 0.26, r.z);
    vec3 c = vec3(cos(a) * sqrt(1.0 - y * y), y, sin(a) * sqrt(1.0 - y * y));
    float d = distance(p, c) / size, turn = side * 4.4 * exp(-d * 2.2);
    p = p * cos(turn) + cross(c, p) * sin(turn) + c * dot(c, p) * (1.0 - cos(turn));
    storm += exp(-d * d * 1.3);
  }
  return p;
}

vec2 clouds(vec3 p){
  float storm;
  vec3 q = wound(p, storm);
  vec3 bend = fbm3(q * 2.6 + 90.0, 5);
  // drawn out along the wind, which blows east or west
  vec3 s = (q + bend * 0.42) * vec3(1.0, 1.5, 1.0);
  float cover = fbm(s * 1.9 + 12.0, 4, 0.5) * 1.15 + storm * 0.20;
  cover += 0.16 * exp(-pow(p.y * 9.0, 2.0)) - 0.13 * exp(-pow((abs(p.y) - 0.42) * 6.0, 2.0)) + 0.05 * smoothstep(0.5, 0.7, abs(p.y)) - 0.12 * smoothstep(0.75, 0.95, abs(p.y));
  float body = fbm(s * 7.0 + bend * 0.9 + 44.0, 9, 0.64);
  float puffs = fbm(q * 52.0 + bend * 4.0, 6, 0.62);
  float thick = smoothstep(0.10, 0.80, cover + body * 1.25 + puffs * 0.45);
  // fields of small fair weather clouds where the air is half dry
  thick = max(thick, smoothstep(0.12, 0.46, puffs + cover * 0.45) * 0.62 * smoothstep(-0.24, 0.02, cover));
  float veil = smoothstep(0.02, 0.60, fbm(s * vec3(3.0, 8.0, 3.0) + bend * 3.0 + 7.0, 8, 0.58) + cover * 0.9);
  return vec2(thick, veil);
}

void main(){
  vec3 p = direction(), east = normalize(vec3(p.z, 0, -p.x) + vec3(1e-5, 0, 0)), north = cross(p, east);
  float step_ = 2.2 / uSize, h = texture(uGround, p).r;
  vec2 slope = vec2(texture(uGround, p + east * step_).r - texture(uGround, p - east * step_).r,
                    texture(uGround, p + north * step_).r - texture(uGround, p - north * step_).r) / (2.0 * step_);
  float sea = 1.0 - smoothstep(-0.0015, 0.0015, h);
  vec3 c = mix(landColour(p, h, length(slope)), seaColour(p, h), sea);
  float frozen = smoothstep(0.35, 0.6, c.r);
  o0 = vec4(sqrt(c), sea * (1.0 - frozen));
  o1 = vec4(slope * (1.0 - sea) * 0.09 * 0.5 + 0.5, clouds(p));
}
)";

inline const char* const VIEW = R"(
uniform samplerCube uColour, uShape;
uniform vec2 uSize;
// the middle of the planet in the picture (0 is the middle, 1 half the height), its distance, and how much the lens widens
uniform vec4 uPlanet;
// the same place for the moon, and its size against the planet
uniform vec3 uMoon;
uniform vec3 uSun;
// how far the globe and its clouds have turned, how high the air reaches, and how bright the picture is
uniform vec4 uLook;
// how far the south pole is tipped towards the eye
uniform float uTip;
out vec4 o;

const float PI = 3.14159265;
// what the air scatters away on the way straight up: blue most. OZONE only swallows, which keeps the dusk from going green
const vec3 AIR = vec3(0.050, 0.118, 0.290), OZONE = vec3(0.014, 0.030, 0.003);
const float HAZE = 0.007;

// the air between a point and the sun against that straight up: grows towards the horizon, without end in the night
float airMass(float r, float up, float scale){
  // the air of a small picture is drawn too high; its shadow must not grow with it, or dusk covers half the globe
  float x = r / min(scale, 0.0035), c = sqrt(PI * 0.5 * x);
  if (up >= 0.0) return c / ((c - 1.0) * up + 1.0);
  float x0 = sqrt(max(0.0, 1.0 - up * up)) * x;
  return 2.0 * sqrt(PI * 0.5 * x0) * exp(min(x - x0, 60.0)) - c / ((c - 1.0) * -up + 1.0);
}
vec3 sunThrough(float r, float up, float scale){
  float m = airMass(r, up, scale) * exp(-(r - 1.0) / scale);
  return exp(-(AIR + OZONE + HAZE) * min(m, 400.0));
}

// light the air throws at the eye between two points of the ray, and what is left of what lies behind it
vec3 air(vec3 from, vec3 d, float t0, float t1, float scale, out vec3 left){
  const int N = 14;
  float low = clamp(-dot(from, d), t0, t1), mu = dot(d, uSun), depth = 0.0;
  vec3 sum = vec3(0), thin = vec3(0);
  // steps are short where the ray is lowest, because nearly all of the air is there
  float a = -pow((low - t0) / 1.0, 1.0 / 2.5), b = pow(t1 - low, 1.0 / 2.5), last = t0;
  float rayleigh = 0.0597 * (1.0 + mu * mu), g = 0.76, mie = 0.0796 * (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5);
  for (int i = 0; i < N; i++){
    float u = mix(a, b, (i + 1.0) / N), t = low + sign(u) * pow(abs(u), 2.5), len = t - last;
    vec3 p = from + d * (last + len * 0.5);
    last = t;
    float r = max(length(p), 1.0), part = exp(-(r - 1.0) / scale) * len / scale;
    vec3 seen = exp(-(AIR + OZONE + HAZE) * (depth + part * 0.5)) * sunThrough(r, dot(p, uSun) / r, scale) * part;
    sum += seen * (AIR * rayleigh + HAZE * mie);
    // light that bounced more than once: it has no direction and fills the dusk
    thin += seen * AIR * 0.030;
    depth += part;
  }
  left = exp(-(AIR + OZONE + HAZE) * depth);
  return sum + thin;
}

mat3 turned(float a){
  // the axis leans, as the real one does
  const float lean = 0.41;
  float c = cos(a), s = sin(a), C = cos(lean), S = sin(lean), n = cos(uTip), m = sin(uTip);
  return mat3(c, 0, s, 0, 1, 0, -s, 0, c) * mat3(C, S * n, S * m, -S, C * n, C * m, 0, -m, n);
}

float thickAt(vec3 p, vec3 dx, vec3 dy){
  vec2 c = textureGrad(uShape, p, dx, dy).ba;
  return min(1.0, c.x + c.y * 0.10);
}

// p: the place on the globe seen from the camera's side; dx, dy: how far it moves from pixel to pixel
vec3 surface(vec3 p, vec3 d, vec3 dx, vec3 dy, float scale){
  mat3 G = turned(uLook.x), K = turned(uLook.y);
  vec3 g = G * p, sun = G * uSun;
  vec4 colour = textureGrad(uColour, g, G * dx, G * dy);
  vec4 shape = textureGrad(uShape, g, G * dx, G * dy);
  colour.rgb *= colour.rgb;
  // closer than the maps are fine, noise goes on where they stop
  float close = smoothstep(0.0016, 0.0006, length(dx)), grain = close > 0.0 ? fbm(g * 420.0, 3, 0.6) * close : 0.0;
  vec3 east = normalize(vec3(g.z, 0, -g.x) + vec3(1e-5, 0, 0)), north = cross(g, east);
  vec2 slope = (shape.rg - 0.5) / 0.045 * 0.17;
  vec3 n = normalize(g - east * slope.x - north * slope.y);
  float up = dot(p, uSun);
  vec3 light = sunThrough(1.0, up, scale), sky = AIR * 0.55 * smoothstep(-0.12, 0.35, up);

  // clouds: how thick here, how much of them stands between this place and the sun, both on themselves and on the ground
  vec3 kx = K * dx, ky = K * dy, k = K * p, along = K * (uSun - p * up) / max(up, 0.16);
  vec2 cover = textureGrad(uShape, k, kx, ky).ba;
  float fine = close > 0.0 ? fbm(k * 300.0, 4, 0.65) * close : 0.0;
  cover.x = clamp(cover.x + fine * 0.34 * smoothstep(0.02, 0.3, cover.x), 0.0, 1.0);
  float shade = 0.0;
  for (int i = 1; i <= 4; i++) shade += max(0.0, thickAt(normalize(k + along * 0.0022 * float(i * i) * 0.6), kx, ky) - cover.x - 0.02 * i);
  float dark = thickAt(normalize(k + along * 0.0045), kx * 1.5, ky * 1.5);

  vec3 ground = colour.rgb * (1.0 + grain * 0.7 * (1.0 - colour.a));
  float lambert = max(0.0, mix(dot(n, sun), up, colour.a)) * smoothstep(-0.02, 0.06, up);
  vec3 c = ground * (light * lambert * (1.0 - 0.82 * dark) + sky);
  // the sun's path on the water, wide because the waves lean every way
  vec3 h = normalize(uSun - d);
  float nh = max(0.0, dot(p, h)), nv = max(0.02, -dot(p, d)), a2 = 0.014, q = nh * nh * (a2 - 1.0) + 1.0;
  float fresnel = 0.02 + 0.98 * pow(1.0 - max(0.0, dot(h, uSun)), 5.0);
  float glint = a2 / (PI * q * q) * fresnel * 0.25 / max(0.12, max(up, nv));
  c += colour.a * (light * glint * smoothstep(0.0, 0.10, up) * (1.0 - dark) * 3.0 + sky * (0.02 + 0.6 * pow(1.0 - nv, 5.0)));

  float alpha = 1.0 - exp(-5.0 * cover.x * cover.x - 0.6 * cover.x);
  float lit = max(0.0, up * 0.9 + 0.1 * smoothstep(-0.05, 0.1, up)) * exp(-0.65 * shade) * mix(0.72, 1.0, smoothstep(0.1, 0.8, cover.x));
  vec3 white = vec3(0.86, 0.87, 0.88) * light * lit + sky * 0.9;
  c = mix(c, white, alpha * 0.97);
  vec3 ice = vec3(0.75, 0.77, 0.80) * (light * max(0.0, up) + sky);
  return mix(c, ice, cover.y * cover.y * 0.34 * (1.0 - alpha)) / PI;
}

// one size of round holes with raised rims: how the ground leans there
vec3 craters(vec3 p, float size, float amount){
  vec3 lean = vec3(0), i = floor(p * size);
  for (int k = 0; k < 27; k++){
    vec3 cell = i + vec3(k % 3, k / 3 % 3, k / 9) - 1.0, r = hash3(cell + size);
    vec3 to = p * size - cell - 0.2 - r * 0.6;
    float wide = mix(0.16, 0.48, r.x * r.y), x = length(to) / wide;
    if (x < 1.5) lean += normalize(to) * (x < 1.0 ? x * x * 1.3 : -1.0 * (1.5 - x) * 1.6) * step(0.35, r.z);
  }
  return lean * amount;
}
vec3 moon(vec3 n, float pixel){
  vec3 p = n.zyx * vec3(1, 1, -1) + 4.0;
  vec3 lean = craters(p, 2.3, 0.30) + craters(p, 5.1, 0.30);
  if (pixel < 0.07) lean += craters(p, 11.0, 0.26);
  if (pixel < 0.03) lean += craters(p, 23.0, 0.20);
  float seas = smoothstep(-0.05, 0.22, fbm(p * 1.4 + 2.0, 4, 0.5)), fine = fbm(p * 9.0, 4, 0.6);
  float grey = mix(0.150, 0.062, seas) * (1.0 + fine * 0.6);
  // dust throws light back flatter than chalk does
  float up = dot(normalize(n - lean * 0.55), uSun), l = smoothstep(-0.02, 0.10, dot(n, uSun)) * pow(max(0.0, up), 0.75);
  return grey * vec3(1.0, 0.965, 0.92) * l / PI * 1.5;
}

vec3 stars(vec2 at){
  vec3 sum = vec3(0);
  for (int layer = 0; layer < 3; layer++){
    // in pixels, so a star is never a square nor falls between two of them
    float cell = 11.0 + 17.0 * layer;
    vec2 g = at / cell, i = floor(g);
    vec3 r = hash3(vec3(i, layer + 5)), t = hash3(vec3(i, layer + 25));
    if (r.z > 0.22) continue;
    vec2 off = (g - i - 0.22 - 0.56 * r.xy) * cell;
    float bright = 0.00045 * pow(max(t.x, 2e-4), -1.05) * (1.0 + 1.5 * layer);
    vec3 tint = mix(vec3(1.0, 0.76, 0.55), vec3(0.66, 0.79, 1.0), smoothstep(0.1, 0.7, t.y));
    sum += tint * min(bright, 1.6) * exp(-dot(off, off) * 1.5);
  }
  return sum;
}

vec3 film(vec3 c){
  c = max(vec3(0), mix(vec3(dot(c, vec3(0.21, 0.72, 0.07))), c, 1.18));
  return clamp(c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
}

void main(){
  vec2 at = (gl_FragCoord.xy * 2.0 - uSize) / uSize.y;
  float pixel = 2.0 / uSize.y * uPlanet.w, scale = uLook.z, top = 1.0 + scale * 9.0;
  vec3 d = normalize(vec3(at * uPlanet.w, -1.0));
  vec3 eye = -normalize(vec3(uPlanet.xy * uPlanet.w, -1.0)) * uPlanet.z;
  float middle = -dot(eye, d), miss = length(eye + d * middle), far = sqrt(max(0.0, 1.0 - miss * miss));
  vec3 p = normalize(eye + d * (middle - far)), dx = dFdx(p), dy = dFdy(p);
  float covered = clamp((1.0 - miss) / (pixel * middle) + 0.5, 0.0, 1.0);
  // beside the edge the neighbours are in space: guess from the slant instead
  float longest = pixel * middle / max(0.12, -dot(p, d));
  dx *= min(1.0, longest / max(length(dx), 1e-9)); dy *= min(1.0, longest / max(length(dy), 1e-9));

  vec3 c = vec3(0);
  if (covered < 1.0){
    vec3 m = normalize(vec3(uMoon.xy * uPlanet.w, -1.0));
    float size = uMoon.z * uPlanet.w, away = length(cross(d, m)), edge = clamp((size - away) / pixel + 0.5, 0.0, 1.0);
    c = stars(gl_FragCoord.xy) * (1.0 - edge);
    if (edge > 0.0){
      vec3 side = (d - m * dot(d, m)) / size;
      vec3 n = side - m * sqrt(max(0.0, 1.0 - dot(side, side)));
      c += moon(normalize(n), pixel / size) * edge;
    }
    c *= 1.0 - covered;
  }
  if (covered > 0.0) c += surface(p, d, dx, dy, scale) * covered;
  if (miss < top){
    float half_ = sqrt(top * top - miss * miss);
    vec3 left, glow = air(eye, d, max(0.0, middle - half_), miss < 1.0 ? middle - far : middle + half_, scale, left);
    c = c * left + glow;
  }
  c = pow(film(c * uLook.w), vec3(1.0 / 2.2));
  // a grain finer than one step of brightness, or the dark glow shows as bands
  o = vec4(c + (hash3(vec3(gl_FragCoord.xy, 1)) - 0.5) / 255.0, 1);
}
)";

// what a picture looks at. The same numbers serve the shader and the still picture
struct View {
  // middle of the planet in the picture (0 is the middle, 1 half the height), its distance from its centre, the width of the lens
  float x, y, distance, lens;
  float moonX, moonY, moonSize;
  float sun[3];
  // how high the air reaches (thinner when seen from close by), and the brightness
  float air, bright;
  // how far the south pole is tipped towards the eye, and the side of the globe that shows first
  float tip, start;
};

// the card: the whole globe on the right and the moon on the left, nearer together in a narrow card
inline View cardView(float aspect) {
  const float side = std::min(aspect, 2.4f);
  return {
    side * 0.24f, 0.0f, 8.5f, 0.1427f, side * -0.60f, 0.36f, 0.105f, { -0.80f, 0.36f, 0.48f }, 0.0065f, 5.4f, 0.28f, 1.75f
  };
}

// behind the menu: the rim of the globe from close by
inline View backView(float aspect) {
  const float side = std::min(aspect, 2.4f);
  return { 0.0f, -2.70f, 1.35f, 0.50f, side * -0.70f, 0.56f, 0.075f, { -0.76f, 0.55f, 0.34f }, 0.0045f, 5.0f, 0.64f, 2.25f };
}

// ---- without the shaders: a small globe with land, a lit side, blue air and stars
inline float stillNoise(float x, float y, float z) {
  auto at = [](int i, int j, int k) {
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)j * 668265263u + (uint32_t)k * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFF) / 65535.f;
  };
  auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
  const float X = std::floor(x), Y = std::floor(y), Z = std::floor(z);
  auto ease = [](float t) { return t * t * (3 - 2 * t); };
  const float u = ease(x - X), v = ease(y - Y), w = ease(z - Z);
  const int i = (int)X, j = (int)Y, k = (int)Z;
  auto sheet = [&](int m) { return mix(mix(at(i, j, m), at(i + 1, j, m), u), mix(at(i, j + 1, m), at(i + 1, j + 1, m), u), v); };
  return mix(sheet(k), sheet(k + 1), w) - 0.5f;
}

inline float stillClouds(float x, float y, float z, int octaves) {
  float sum = 0, a = 0.5f;
  for (; octaves > 0; octaves--, a *= 0.55f, x = x * 2 + 9, y = y * 2 + 5, z = z * 2 + 3) sum += a * stillNoise(x, y, z);
  return sum;
}

inline std::vector<uint8_t> paintStill(const View& v, int W, int H) {
  std::vector<uint8_t> out((size_t)W * H * 4);
  const float R = 1 / std::sqrt(v.distance * v.distance - 1) / v.lens;  // of the globe in the picture
  const float sl = std::sqrt(v.sun[0] * v.sun[0] + v.sun[1] * v.sun[1] + v.sun[2] * v.sun[2]);
  auto smooth = [](float a, float b, float t) {
    t = std::clamp((t - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
  };
  for (int j = 0; j < H; j++)
    for (int i = 0; i < W; i++) {
      const float X = (2 * i + 1.f - W) / H, Y = (2 * j + 1.f - H) / H, px = (X - v.x) / R, py = (Y - v.y) / R,
                  d = std::sqrt(px * px + py * py), pz = std::sqrt(std::max(0.f, 1 - d * d)),
                  up = (px * v.sun[0] + py * v.sun[1] + pz * v.sun[2]) / sl / std::max(1.f, d), day = smooth(-0.12f, 0.5f, up);
      float c[3] = {};
      if (d < 1) {
        const float land = smooth(-0.01f, 0.02f, stillClouds(px * 2.1f + 4, py * 2.1f + 7, pz * 2.1f, 6)),
                    cloud = smooth(0.02f, 0.28f, stillClouds(px * 3 + 31, py * 5, pz * 3 + 8, 6)), rim = std::pow(d, 7.f);
        const float sea[3] = { 0.05f, 0.18f, 0.36f }, ground[3] = { 0.33f, 0.34f, 0.20f }, sky[3] = { 0.42f, 0.66f, 0.95f };
        for (int k = 0; k < 3; k++) {
          c[k] = sea[k] + (ground[k] - sea[k]) * land;
          c[k] += (0.92f - c[k]) * cloud * 0.85f;
          c[k] = (c[k] + (sky[k] - c[k]) * rim * 0.75f) * day;
        }
      } else {
        const float glow = std::exp(-(d - 1) / (v.air * 3)) * day;
        const uint32_t h = (uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u, s = (h ^ (h >> 15)) * 2654435761u;
        const float star = (s >> 16) < 40 ? float(s & 255) / 255.f * (1 - glow) : 0.f;
        c[0] = 0.25f * glow + star;
        c[1] = 0.52f * glow + star;
        c[2] = 0.98f * glow + star;
        const float mx = (X - v.moonX) / v.moonSize, my = (Y - v.moonY) / v.moonSize, m = mx * mx + my * my;
        if (m < 1) {
          const float lit = std::max(0.f, (mx * v.sun[0] + my * v.sun[1] + std::sqrt(1 - m) * v.sun[2]) / sl);
          for (float& k : c) k = 0.62f * std::sqrt(lit) * (0.9f + stillClouds(mx * 4, my * 4, 2, 4));
        }
      }
      uint8_t* p = &out[((size_t)j * W + i) * 4];
      for (int k = 0; k < 3; k++) p[k] = (uint8_t)(255 * std::clamp(c[k], 0.f, 1.f));
      p[3] = 255;
    }
  return out;
}

// ---- the pictures and the maps behind them
struct Pictures {
  struct Picture {
    GLuint tex = 0;
    int w = 0, h = 0;
  } card, back;

  // compiles the shaders; if that fails the menu has still pictures
  void start() {
    std::string err;
    const std::string noise = NOISE;
    ground = compileProgram(COVER, (noise + FACE + GROUND).c_str(), err);
    maps = compileProgram(COVER, (noise + FACE + MAPS).c_str(), err);
    view = compileProgram(COVER, (noise + VIEW).c_str(), err);
    moving = ground && maps && view;
    if (!moving) OutputDebugStringA(("the planet of the menu stands still: " + err).c_str());
    glGenVertexArrays(1, &vao);
    glGenFramebuffers(1, &fbo);
  }

  // brings both pictures up to date. seconds: how long the menu has been looked at
  void draw(double seconds, int cardW, int cardH, int winW, int winH) {
    // a minimized window has no room for a card
    cardW = std::max(1, cardW);
    cardH = std::max(1, cardH);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(vao);
    if (moving && !colour) moving = bake();
    // more dots than this do not show behind the menu, but cost; the processor paints fewer
    const double fit = std::min(1.0, std::sqrt((moving ? BACK_DOTS : BACK_DOTS / 4) / ((double)winW * winH)));
    const int bw = std::max(1, int(winW * fit)), bh = std::max(1, int(winH * fit));
    picture(card, cardView(float(cardW) / cardH), cardW, cardH, seconds);
    // they take turns: at this speed nobody sees that the one behind moves every second frame
    if (!moving || back.w != bw || back.h != bh || (turn++ & 1)) picture(back, backView(float(winW) / winH), bw, bh, seconds);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindVertexArray(0);
  }

  // the planet needs the memory while it is played on; draw() makes the maps again
  void release() {
    glDeleteTextures(1, &colour);
    glDeleteTextures(1, &shape);
    colour = shape = 0;
    // or the driver keeps it a while longer
    glFinish();
  }

private:
  static constexpr int FACE_DOTS = 1536;
  static constexpr double BACK_DOTS = 1920.0 * 1080;
  GLuint ground = 0, maps = 0, view = 0, vao = 0, fbo = 0, colour = 0, shape = 0;
  bool moving = false;
  unsigned turn = 0;

  static GLuint cube(GLint kind, GLenum channels, GLenum number, bool mips) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_CUBE_MAP, t);
    for (int f = 0; f < 6; f++)
      glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, kind, FACE_DOTS, FACE_DOTS, 0, channels, number, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, mips ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // the globe is seen from the side at its rim
    if (mips) glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_ANISOTROPY, 8);
    return t;
  }

  static void set(GLuint prog, const char* name, float v) { glUniform1f(glGetUniformLocation(prog, name), v); }

  bool bakeFace(GLuint prog, int face, const std::array<GLuint, 2>& to) {
    static const GLenum BOTH[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    for (int k = 0; k < 2; k++) glFramebufferTexture2D(GL_FRAMEBUFFER, BOTH[k], GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, to[k], 0);
    glDrawBuffers(to[1] ? 2 : 1, BOTH);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    glUseProgram(prog);
    glUniform1i(glGetUniformLocation(prog, "uFace"), face);
    set(prog, "uSize", FACE_DOTS);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // piece by piece, so a slow card is not taken for a hung one
    glFlush();
    return true;
  }

  bool bake() {
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, FACE_DOTS, FACE_DOTS);
    GLuint height = cube(GL_R32F, GL_RED, GL_FLOAT, false);
    colour = cube(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    shape = cube(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    bool ok = true;
    for (int f = 0; f < 6 && ok; f++) ok = bakeFace(ground, f, { height, 0 });
    glBindTexture(GL_TEXTURE_CUBE_MAP, height);
    for (int f = 0; f < 6 && ok; f++) ok = bakeFace(maps, f, { colour, shape });
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, 0, 0);
    glDeleteTextures(1, &height);
    for (GLuint t : { colour, shape }) {
      glBindTexture(GL_TEXTURE_CUBE_MAP, t);
      glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    }
    if (!ok) release();
    return ok;
  }

  void picture(Picture& p, const View& v, int w, int h, double seconds) {
    const bool fresh = p.w != w || p.h != h;
    if (!fresh && !moving) return;
    glActiveTexture(GL_TEXTURE0);
    if (fresh) {
      if (!p.tex) glGenTextures(1, &p.tex);
      glBindTexture(GL_TEXTURE_2D, p.tex);
      const std::vector<uint8_t> still = moving ? std::vector<uint8_t>() : paintStill(v, w, h);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, moving ? nullptr : still.data());
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      p.w = w;
      p.h = h;
    }
    if (!moving) return;
    static const GLenum ONE = GL_COLOR_ATTACHMENT0;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, ONE, GL_TEXTURE_2D, p.tex, 0);
    glDrawBuffers(1, &ONE);
    glViewport(0, 0, w, h);
    glUseProgram(view);
    auto at = [this](const char* name) { return glGetUniformLocation(view, name); };
    const float l = std::sqrt(v.sun[0] * v.sun[0] + v.sun[1] * v.sun[1] + v.sun[2] * v.sun[2]);
    glUniform2f(at("uSize"), (float)w, (float)h);
    glUniform4f(at("uPlanet"), v.x, v.y, v.distance, v.lens);
    glUniform3f(at("uMoon"), v.moonX, v.moonY, v.moonSize);
    glUniform3f(at("uSun"), v.sun[0] / l, v.sun[1] / l, v.sun[2] / l);
    // once round in ten minutes, and the clouds a little faster than the ground
    const double turnBy = seconds * 6.283185307 / 600 + v.start;
    glUniform4f(at("uLook"), (float)std::fmod(turnBy, 6.283185307), (float)std::fmod(turnBy * 1.12, 6.283185307), v.air,
                v.bright);
    set(view, "uTip", v.tip);
    glUniform1i(at("uColour"), 0);
    glUniform1i(at("uShape"), 1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, colour);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, shape);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0);
  }
};
}  // namespace planetcard
