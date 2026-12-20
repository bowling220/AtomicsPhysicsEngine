// Shared by every shader: the frame's globals, the simulation grid, and the maths that defines the world.
// All data is reached through buffer addresses (no descriptor sets): the push constant holds one pointer to Globals.
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
layout(buffer_reference, scalar) buffer V4 { vec4 d[]; };
layout(buffer_reference, scalar) buffer U1 { uint d[]; };

#include "planet.glsl"
layout(buffer_reference, scalar) buffer Store { uint n, a, b, c; uint d[]; };   // per tile: its place (x, z), then for each cell its height over the sea and what it is made of

layout(buffer_reference, scalar) buffer Globals {
  vec3 cam; float time;        // camera position (m), seconds since start
  vec3 right; float fx;        // camera basis and focal lengths: no matrices are needed
  vec3 up; float fy;
  vec3 fwd; float azHalf;      // half angle of the mesh fan round the camera
  vec3 sun; float azMid;
  vec4 brush;                  // mode (1 dig, 2 pile), radius, metres per second, frame seconds
  vec4 foot;                   // x, z, yaw, 1 = press a footprint this frame
  vec4 sea;                    // wave height factor, start time of a big wave, soaking on/off, exposure
  vec4 spawn;                  // something new: position, type (0: nothing)
  vec4 spawnV;                 // its velocity and size
  vec4 ctl;                    // 1 pick up or let go, 2 throw; place in the body list for something new; 1 = you are walking; 1 = the editor is open
  vec4 aim;                    // where you point: the middle of the picture, or the mouse in the editor
  vec4 tool;                   // the shovel in your hands: 1 = held by its handle, how full, how wet that sand is; w: stick stroke (1 start, 2 continue)
  vec4 pour, pourV;            // sand leaving the shovel this frame: where, how many grains; their velocity, how much sand in each
  vec4 holdP, holdQ;           // where your hands put the shovel
  vec4 paint;                  // what the brush piles up, or what lies on the shovel: how much of it is dirt, gravel, moss (the rest is sand)
  vec4 grab;                   // a clump out of the ground: its place in the body list, radius, depth of the bite; seconds in a step of time
  vec4 jit;                    // this frame's shift, in pixels of the scene's picture; size of those against the window's, for detail; frame number, for patterns that average out
  vec4 res, res2;              // size of the scene's picture, size of the window's; how much to sharpen
  vec4 wasR, wasU, wasF, wasP; // the last frame's camera: its axes, and where it stood from this one; w: 1 = there was one
  V4 U[2];                     // water: depth h, momentum hu, hw, unused
  V4 S[2];                     // sand: height, wetness 0..1, thickness of solid bodies standing in the water here, how fast that grows
  V4 F[2];                     // foam: amount, first pattern drift x, z (m), unused; then, NX * NZ further on, the second drift x, z
  V4 DS, DW;                   // derived for drawing: (sand height, slope x, slope z, wetness), (depth, surface slope x, z, speed)
  V4 SKY;                      // sky radiance table, then ambient light, then sunlight at the ground
  V4 ST;                       // [0] picked point, [1] where you stand, water level, wetness, sand height, [2] body in your hands, how far away (editor), body chosen in the editor, its type; [3..5] sound levels, [6] chosen body: type, mass, speed, half height, [7] editor: from the grabbed point to its middle
  V4 B[2];                     // rigid bodies (bodies.glsl)
  U1 MT, MB;                   // body map: top height and number, bottom height
  V4 PT;                       // flying particles: (position, kind), (velocity, amount)
  U1 DEP;                      // water and sand that have just landed, per cell, in steps of 2^-20 m
  U1 CNT;                      // [0] next particle, [1..] sums for the sound
  V4 SKC;                      // sky with clouds, for reflections
  V4 RK;                       // the 12 faces of every rock
  U1 DRW;                      // draw commands for the bodies, four numbers each
  V4 PROP[6]; U1 PIX[6];       // can, shovel, bucket, cup, stick, crate: mesh and picture (tools/bake_prop.py, tools/bake_mesh.py)
  V4 UIV; U1 FONT;             // the editor's panels: corners, letters
  V4 M[2];                     // what the ground is made of at its surface: dirt, gravel, moss (the rest is sand), and the height it had untouched
  U1 BSH;                      // which bodies can throw a shadow on each 0.8 m tile, one bit each (splat.comp)
  U1 TILE;                     // per 8 x 8 cells: the step up to which it is awake; then, for all tiles again, the step in which something last happened there
  U1 BIN;                      // what is in a bucket or a cup: 8 numbers per body, water, sand, dirt, gravel, moss in steps of 2^-20 m over one cell
  V4 TREE; U1 TPX, TSH; V4 INST; U1 TDR;   // trees: meshes and leaf picture, the shadow they throw, the ones in view, draw commands
  Planet PLN;                  // map 2, the planet: where its formulas start from (planet.glsl)
  V4 WOOD;                     // map 2: the trees round you, two places for every 4.8 m square: x, height over the sea, z, kind + size
  Store OUTP, INP;             // tiles of changed ground on their way to the program and back (page.comp)
  V4 CLD;                      // the planet's clouds: what they let through of the sun, seen from above (CSN x CSN), then the clouds over the sky (CDW x CDH), light and cover
  V4 FX;                       // for every 2 x 2 pixels of the scene: how open the place is, rays of light, what water mirrors (upscale.comp)
  vec4 day, moon;              // where the sun is; w: 1 = the moon gives the light, and `sun` above is the moon. Where the other body is, the moon or from there the planet; w: sine of half its width in the sky
  V4 TP[2]; U1 TDEP;           // what lies on top of rocks, per cell: thickness, dirt, gravel, moss (cover.comp); what has just landed there: sand, dirt, gravel, moss in steps of 2^-20 m
  // the Esc menu (settings.h). 0: gravity, how steep sand stands, dust, throwing strength. 1: shadow steps, their growth, contact shade, its samples.
  // 2: mirror strength, mirror steps, sun rays, their samples. 3: mist, more clouds, cloud steps, upscaler (0 many frames, 1 one frame, 2 plain).
  // 4: how much farther than usual full detail goes, segments of the land mesh, trees out to (m), squares along the side of the tree table.
  // 5: grass and plants out to (m), bounce, cheap far water. 6: a blast this frame: where, how strong. 7: contrast, colour, warmth, dark corners
  vec4 opt[10];                // 8: the cloud pass (upscale.comp, k = 3): width, height, spare, clouds have a body. 9: how much of it shows, odd or even frame, clouds moved by hand, one is being moved now
  vec4 cloudA[8], cloudB[8];   // clouds moved by hand: from where (steps of one radius from PL.N), how wide; to where
  vec4 wind;                   // the one wind of everything that moves in it: its way on the chart (x, z), metres per second, how far it has blown so far
  vec4 weather;                // rain, how dark the clouds are, how wet the ground has got, light of a lightning flash
  vec4 drift;                  // how far the clouds have drifted over the planet; w: how many raindrops are drawn
  vec4 bolt;                   // a lightning stroke: which way (x, z), its number, how far away (0: none)
  U1 ETCH, RMAP;               // marks cut into the ground and into rocks (powers.glsl)
  vec4 powA[24], powB[24], powC[24];   // powers at work and what is seen of them (powers.glsl)
  vec4 powN;                   // how many of them act, how many there are, seconds in this frame, 1 = something has been cut somewhere
  vec4 etch;                   // cutting: 1 chisel, 2 laser; how wide and how deep (m); 1 = goes on from the last frame
  vec4 act;                    // on what you point at: 1 hammer, 2 grow, 3 shrink, 5 a floating ball; its strength or size, its place in the body list, what the ball is made of
  U1 SHD;                      // the ground's own shadow, one number per cell, sun visible 0..1 (shadow.comp)
  vec4 gone;                   // the other body in the sky has been blown up: seconds since then (0: it is whole), a random number, light of the flash
  U1 GRS, FIR;                 // how the grass leans, four numbers per cell (grass.comp); what burns (fire.glsl)
};
layout(push_constant, scalar) uniform PC { Globals g; uint u, s, f, k, b; float t, dt; } pc;

layout(constant_id = 0) const int NZ = 768;   // cells along the shore
layout(constant_id = 2) const int MAP = 0;    // 0: Day at the Beach. 1: Mossbrook, a creek, pond and grassy banks. 2: the planet
const bool MOSS_TREES = false;                // Mossbrook is an open meadow; keep the grass, not the grove
const int NX = MAP == 2 ? NZ : (MAP == 0 ? 768 : 1536), NP = 65536;   // cells from sea to dunes, flying particles
const float DX = 0.05;                 // cell size (m)
#define LENZ (float(NZ) * DX)
#define LEN (float(NX) * DX)
#define GRAV pc.g.opt[0].x              // what pulls things down (Esc menu); G is what the waves of the open sea were made for
const float G = 9.81, OFFSHORE = 1.6;  // gravity, water depth at the seaward edge
const float PI = 3.14159265;
vec4 shifted(vec4 c) { c.xy += pc.g.jit.xy * 2.0 / pc.g.res.xy * c.w; return c; }   // every vertex of the scene goes through here (upscale.comp)
ivec2 speckle(vec2 at) { return ivec2(at) + int(pc.g.jit.w) * ivec2(37, 113); }        // where to look up noise for a pixel: another place every frame
const int SKW = 256, SKH = 128, SCW = 1024, SCH = 256, CSN = 256, CDW = 1536, CDH = 384; const float CSM = 48.0;

// x runs from the open sea (0) to the dunes (LEN). z runs along the shore and repeats, so the beach has no side walls.
// (the large offset keeps the left side positive: % with a negative number is undefined in GLSL)
// On the planet the simulated window travels with you. Cell c always lives in the same place of the grid, c modulo its size, so when
// the window moves nothing has to be copied: the cells that fall out on one side are the ones that come in on the other.
int ring(ivec2 c) { c = (c + 1000000 * NZ) % NZ; return c.x + NX * c.y; }
int idx(ivec2 c) { if (MAP == 2) return ring(clamp(c, pc.g.PLN.win.xy, pc.g.PLN.win.xy + NZ - 1)); return clamp(c.x, 0, NX - 1) + NX * ((c.y + 1000 * NZ) % NZ); }
ivec2 cellOf(uvec2 at) { return MAP == 2 ? pc.g.PLN.win.xy + ivec2(at) : ivec2(at); }   // the cell a shader thread works on
bool cellIn(ivec2 c) { if (MAP == 2) { c -= pc.g.PLN.win.xy; return c.x >= 0 && c.x < NX && c.y >= 0 && c.y < NZ; } return c.x >= 0 && c.x < NX; }
vec2 winLo() { return MAP == 2 ? vec2(pc.g.PLN.win.xy) * DX : vec2(0.0); }
bool insidePatch(vec2 p, float guard) { vec2 a = p - winLo(); return (MAP != 2 || pc.g.PLN.win.z == 1) && all(greaterThanEqual(a, vec2(guard))) && all(lessThan(a, vec2(LEN, LENZ) - guard)); }
bool inWin(vec2 p) { return MAP == 2 ? insidePatch(p, 0.0) : p.x > 0.0 && p.x < LEN; }   // is there a simulated cell here?
bool inWinBy(vec2 p, float lo, float hi) { return MAP == 2 ? insidePatch(p, max(lo, hi)) : p.x > lo && p.x < LEN - hi; }
float edgeOf(vec2 p) { vec2 a = p - winLo(), b = vec2(LEN, LENZ) - a; return min(min(a.x, a.y), min(b.x, b.y)); }   // metres to the edge of the window
vec2 localDelta(vec2 d) { if (MAP != 2) d.y -= LENZ * round(d.y / LENZ); return d; }

// Tiles of 8 x 8 cells where nothing moves go to sleep and cost nothing: no water on them, both copies of their ground the same.
// While a tile is awake its neighbours two tiles away are too, farther than anything gets in one frame (tiles.comp). Whoever changes
// something outside that wakes the place first.
uint stepNow() { return uint(pc.t * 120.0 + 0.5); }
int tileOf(ivec2 t) { const int w = NX / 8, h = NZ / 8; return MAP == 2 ? (t.x + 1000000 * w) % w + w * ((t.y + 1000000 * h) % h) : t.x + w * t.y; }
int tileHere(uvec2 group) { return tileOf(MAP == 2 ? pc.g.PLN.win.xy / 8 + ivec2(group) : ivec2(group)); }
bool asleep(uvec2 group) { return pc.g.TILE.d[tileHere(group)] < stepNow(); }
bool asleepAt(vec2 p) { ivec2 t = ivec2(floor(p / (8.0 * DX))); if (MAP != 2) t.y = (t.y + 1000 * (NZ / 8)) % (NZ / 8); return pc.g.TILE.d[tileOf(t)] < stepNow(); }
// steep mountain sides are rock under whatever lies on them: how much of the cell c is, from the slope the ground was made with (M.w)
float cragCell(ivec2 c, float over) { ivec2 x = ivec2(cellIn(c + ivec2(1, 0)) ? 1 : 0, 0), y = ivec2(0, cellIn(c + ivec2(0, 1)) ? 1 : 0); if (x.x == 0 || y.y == 0) return 0.0; float w = pc.g.M[pc.s].d[idx(c)].w; vec2 g = vec2(pc.g.M[pc.s].d[idx(c + x)].w - w, pc.g.M[pc.s].d[idx(c + y)].w - w) / DX; return smoothstep(0.60, 0.80, length(g)) * smoothstep(0.04, 0.0, over); }
void wake(vec2 p) { ivec2 c = ivec2(floor(p / (8.0 * DX))); int w = NX / 8, h = NZ / 8; uint till = stepNow() + 12u; for (int z = -2; z <= 2; z++) for (int x = -2; x <= 2; x++) if (MAP == 2 || c.x + x >= 0 && c.x + x < w) pc.g.TILE.d[MAP == 2 ? tileOf(c + ivec2(x, z)) : c.x + x + w * ((c.y + z + 1000 * h) % h)] = till; }

// Heights and everything that is exchanged are whole steps of 2^-20 m (about a micrometre). Sums of such numbers have no
// rounding error in a float below 8 m, so what one cell gives is exactly what the next one gets.
float whole(float x) { return round(x * 1048576.0) / 1048576.0; }

uvec3 pcg(uvec3 v) { v = v * 1664525u + 1013904223u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; v ^= v >> 16u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; return v; }
vec3 hash3(ivec2 c, int seed) { return vec3(pcg(uvec3(c, seed)) >> 8u) / 16777216.0; }
// the first number of pcg(v) for v whose first step (times 1664525 plus 1013904223) is done already: neighbours on a lattice share that step
float pcgOne(uint x, uint y, uint z) { x += y * z; y += z * x; z += x * y; return float((x ^ x >> 16u) + (y ^ y >> 16u) * (z ^ z >> 16u) >> 8u) / 16777216.0; }
float vnoise(vec2 p) {
  ivec2 i = ivec2(floor(p)); vec2 f = p - vec2(i); f = f * f * (3.0 - 2.0 * f); uvec2 a = uvec2(i) * 1664525u + 1013904223u, b = a + 1664525u; const uint z = 1013904223u;
  return mix(mix(pcgOne(a.x, a.y, z), pcgOne(b.x, a.y, z), f.x), mix(pcgOne(a.x, b.y, z), pcgOne(b.x, b.y, z), f.x), f.y);
}
float pnoise(vec2 p, int per) {        // the same, repeating every `per` units along the shore
  ivec2 i = ivec2(floor(p)); vec2 f = p - vec2(i); f = f * f * (3.0 - 2.0 * f); int a = (i.y + 1000 * per) % per, b = (a + 1) % per;
  return mix(mix(hash3(ivec2(i.x, a), 7).x, hash3(ivec2(i.x + 1, a), 7).x, f.x), mix(hash3(ivec2(i.x, b), 7).x, hash3(ivec2(i.x + 1, b), 7).x, f.x), f.y);
}
// The bubble pattern rides the water by remembering how far the water has drifted. Left alone, shear would smear it into
// streaks, so there are two drifts, each starting over every DRIFT seconds, half a period apart; x, y: how settled each is.
const float DRIFT = 1.7;
vec2 driftAge(float t) { vec2 a = fract(t / DRIFT + vec2(0.0, 0.5)); return 1.0 - abs(2.0 * a - 1.0); }
float splus(float x, float w) { return x > 20.0 * w ? x : w * log(1.0 + exp(max(x / w, -40.0))); }   // a ramp with a soft corner

// ---- the land of map 1
const vec2 POND = vec2(57.0, 30.0); const float PONDY = 1.42;   // middle of the pond, height of its water (m)
const vec2 SPRING = vec2(61.5, 31.5);  // water wells up here, fills the pond and runs down the creek to the sea
float alongZ(float z) { return z - LENZ * round(z / LENZ); }
float creekZ(float x) { return 30.0 + 3.2 * sin((x - 52.0) * 0.21) + 1.3 * sin((x - 52.0) * 0.47); }
float creekOff(vec2 p) { return p.x > 18.0 && p.x < 54.0 ? abs(alongZ(p.y - creekZ(p.x))) / sqrt(1.0 + 0.5 * pow(0.67 * cos((p.x - 52.0) * 0.21) + 0.61 * cos((p.x - 52.0) * 0.47), 2.0)) : 100.0; }   // metres from the middle of the creek
float creekBed(float x) { return mix(-0.35, PONDY - 0.11, clamp((x - 20.0) / 31.0, 0.0, 1.0)); }
float pondOff(vec2 p) { vec2 d = vec2(p.x - POND.x, alongZ(p.y - POND.y)); float a = atan(d.y, d.x); return length(d) / (1.0 + 0.16 * sin(2.0 * a + 0.6) + 0.07 * sin(3.0 * a + 2.0)); }

// gusts: patches of faster and slower air that travel over the land with the wind. About 0.3 to 1.6, 0.9 on average
float gustAt(vec2 p) { vec2 q = p - pc.g.wind.xy * pc.g.wind.w; return 0.35 + 0.85 * vnoise(q / 23.0 + 40.0) + 0.35 * vnoise(q / 6.5); }
// how far the grass at p leans over (radians, along x and z): from the solver in the window, outside it from the wind alone
vec2 grassAt(vec2 p) {
  vec2 far = pc.g.wind.xy * pc.g.wind.z * gustAt(p); float l = length(far); far *= 0.055 * l / (1.0 + 0.16 * l); far *= min(1.0, 1.2 / max(length(far), 0.01)); if (!inWinBy(p, DX, DX)) return far;
  vec2 u = p / DX - 0.5; ivec2 c = ivec2(floor(u)); vec2 t = u - vec2(c), a = unpackHalf2x16(pc.g.GRS.d[4 * idx(c)]), b = unpackHalf2x16(pc.g.GRS.d[4 * idx(c + ivec2(1, 0))]), d = unpackHalf2x16(pc.g.GRS.d[4 * idx(c + ivec2(0, 1))]), e = unpackHalf2x16(pc.g.GRS.d[4 * idx(c + 1)]);
  return mix(far, mix(mix(a, b, t.x), mix(d, e, t.x), t.y), smoothstep(0.1, 1.5, edgeOf(p)));
}
vec2 windAt(vec2 p) { return pc.g.wind.xy * pc.g.wind.z * gustAt(p); }

#include "planetground.glsl"
float SEA() { return MAP == 2 ? PL.sea : 0.0; }   // height of the still sea
bool iceCell(float made) { return MAP == 2 && !LUNA && PL.clime.w > 0.2 && abs(made - PL.sea - ICE) < 1e-3; }   // made: the height this cell had at first (M.w). Ice, or the hole somebody made in it

// the untouched land. Sea level is y = 0, on the planet SEA().
float sand0(vec2 p) {
  if (MAP == 2) { Earth e = earthAt(chartStep(p), DX); shelf(e.y, e.g); return e.y + PL.sea; }
  if (MAP == 0) {                      // a flat sea floor, a 1:11 beach face, a berm, then dunes
    float b = -OFFSHORE + 0.094 * splus(p.x - 7.0, 1.2) - 0.052 * splus(p.x - 31.0, 1.5) - 0.042 * splus(p.x - 140.0, 10.0);
    b += 0.16 * (pnoise(p / 4.8, NZ / 96) - 0.5) + 0.03 * (pnoise(p / 1.2, NZ / 24) - 0.5);
    float dune = smoothstep(42.0, 75.0, p.x);
    if (dune > 0.0) b += dune * (5.0 * pow(pnoise(p / 19.2 + vec2(3.0, 0.0), NZ / 384), 2.0) + 1.6 * pnoise(p / 6.4, NZ / 128));
    return b;
  }
  // the same shore, then a low bank of earth, a rolling meadow with a pond, and wooded hills
  float n = pnoise(p / 4.8, NZ / 96), b = -OFFSHORE + 0.094 * splus(p.x - 7.0, 1.2) - 0.058 * splus(p.x - 31.0, 1.5) - 0.022 * splus(p.x - 190.0, 20.0);
  b += 0.16 * (n - 0.5) + 0.03 * (pnoise(p / 1.2, NZ / 24) - 0.5); if (p.x < 30.0 && creekOff(p) > 3.0) return b;
  float roll = pnoise(p / 12.8 + vec2(3.0, 0.0), NZ / 256);
  b += 0.50 * smoothstep(-0.45, 0.45, p.x - 35.5 - 3.4 * (roll - 0.5) - 1.6 * (n - 0.5)) + smoothstep(38.0, 52.0, p.x) * (1.5 * (roll - 0.45) + 0.35 * (n - 0.5));
  float hill = smoothstep(68.0, 150.0, p.x);
  if (hill > 0.0) b += hill * (17.0 * pow(pnoise(p / 38.4 + vec2(1.0, 0.0), NZ / 768), 1.5) + 4.0 * pnoise(p / 19.2 + vec2(5.0, 0.0), NZ / 384) + 1.0 * (roll - 0.5));
  if (p.x > 18.0 && p.x < 75.0) {
    float r = pondOff(p); b = mix(b, max(b, PONDY + 0.30 + 0.25 * (n - 0.5)), smoothstep(13.0, 8.5, r));
    float o = creekOff(p), bed = creekBed(p.x) + 0.05 * (pnoise(p / 0.6, NZ / 12) - 0.5), v = bed + 0.75 * max(0.0, o - 0.42) + 0.10 * min(o * o, 1.0); b = b - splus(b - v, 0.06);
    float bowl = PONDY - 1.15 + 1.15 * pow(r / 5.6, 2.5) + 0.06 * (n - 0.5); if (r < 9.0) b = b - splus(b - bowl, 0.08);
  }
  return b;
}
// what the untouched ground is made of, `depth` metres below its surface: dirt, gravel, moss; the rest is sand
vec3 ground0(vec2 p, float depth) {
  if (MAP == 2) { vec3 dl = chartStep(p), top, deep; Earth e = earthAt(dl, DX); strataAt(dl, DX, e, length(chartSlope(e.mg)), top, deep); return strataDepth(top, deep, depth); }
  if (MAP == 0 || p.x < 30.0 && creekOff(p) > 2.5) return vec3(0.0);
  float n = pnoise(p / 4.8, NZ / 96), f = pnoise(p / 0.8, NZ / 16), roll = pnoise(p / 12.8 + vec2(3.0, 0.0), NZ / 256);
  float earth = smoothstep(-0.5, 0.35, p.x - 35.3 - 3.4 * (roll - 0.5) - 1.6 * (n - 0.5) - 1.4 * (f - 0.5)), o = creekOff(p), r = pondOff(p);
  float sand = smoothstep(0.70, 0.80, pnoise(p / 9.6 + vec2(5.0, 0.0), NZ / 192) + 0.10 * (f - 0.5) - 0.10 * smoothstep(50.0, 66.0, p.x)), pond = smoothstep(6.5, 5.6, r + 1.3 * (f - 0.5) + 0.8 * (n - 0.5));
  float gravel = max(max(smoothstep(1.10, 0.55, o + 0.8 * (f - 0.5)), pond * 0.85), smoothstep(0.76, 0.84, pnoise(p / 6.4 + vec2(17.0, 0.0), NZ / 128) + 0.16 * (f - 0.5) - 0.12 * smoothstep(62.0, 80.0, p.x)) * earth);
  earth *= 1.0 - 0.95 * sand;
  float moss = smoothstep(0.34, 0.54, 0.16 * smoothstep(60.0, 85.0, p.x) + n * 0.55 + pnoise(p / 2.4 + vec2(9.0, 0.0), NZ / 48) * 0.45 + 0.22 * (f - 0.5)) * smoothstep(0.045, 0.015, depth);
  if (depth > 0.35) gravel = max(gravel, 0.30 * earth);   // stony further down
  vec3 m = vec3(earth * (1.0 - moss), 0.0, earth * moss) * (1.0 - gravel); m.y = gravel * (depth > 0.6 ? 0.5 : 1.0); return m;
}
// the ground keeps track of what its top few centimetres are: what lands on it mixes in, what leaves it uncovers what was below
const float SKIN = 0.04;
void gained(inout vec4 m, vec3 what, float d) { m.xyz = mix(m.xyz, what, clamp(d / SKIN, 0.0, 1.0)); }
void lost(inout vec4 m, float y, float d, vec2 p) { if (d > 0.0 && y < m.w - 0.002) m.xyz = mix(m.xyz, ground0(p, m.w - y), clamp(d / SKIN, 0.0, 1.0)); }
#define BLAST_R(p) (1.15 * pow(p, 0.6))   // how wide the crater of a blast of strength p is (m)
// flying particles. kinds: 1 water, 2 sand, 3 dirt, 4 gravel, 5 moss carry what their cell lost; 6 (and a fraction for the colour) is dust: it carries nothing and fades
float kindOf(vec3 m, float r) { return r < m.x ? 3.0 : r < m.x + m.y ? 4.0 : r < m.x + m.y + m.z ? 5.0 : 2.0; }
float dustLife(uint i) { return 1.3 + 2.2 * hash3(ivec2(int(i), 4), 8).x; }
void dust(vec3 p, vec3 v, vec3 m) {
  float many = pc.g.opt[0].z; if (many < 1.0 && hash3(ivec2(floor(p.xz * 900.0)), 9).y > many) return;
  for (int k = 0; k < 4; k++) { uint i = atomicAdd(pc.g.CNT.d[0], 1u) % uint(NP); if (pc.g.PT.d[2u * i].w < 0.5) { pc.g.PT.d[2u * i] = vec4(p, 6.0 + 0.3 * m.x + 0.6 * m.y + 0.2 * m.z); pc.g.PT.d[2u * i + 1u] = vec4(v, dustLife(i)); return; } }
}

// fine spray that hangs in the air and drifts: lives like dust, but white
void mist(vec3 p, vec3 v) { uint i = atomicAdd(pc.g.CNT.d[0], 1u) % uint(NP); if (pc.g.PT.d[2u * i].w > 0.5) return; pc.g.PT.d[2u * i] = vec4(p, 6.95); pc.g.PT.d[2u * i + 1u] = vec4(v, 0.55 * dustLife(i)); }

// the swell that arrives from the open sea: long waves at the shallow-water speed sqrt(g d), periodic along the shore
float swell(vec2 p, float t, out vec2 vel) {
  const float c = sqrt(G * OFFSHORE);
  const vec4 W[5] = vec4[](vec4(7.1, 0, 0.115, 0.0), vec4(5.6, 1, 0.085, 1.7), vec4(4.4, -1, 0.06, 4.1), vec4(3.3, 2, 0.035, 2.2), vec4(2.5, -3, 0.02, 5.0));   // period (s), waves along z, amplitude (m), phase
  float e = 0.0, sets = 0.92 + 0.24 * sin(0.135 * (t - p.x / c)); vel = vec2(0.0);   // sets: a few big ones, then a lull
  for (int i = 0; i < 5; i++) {
    float w = 2.0 * PI / W[i].x, k = w / c, kz = W[i].y * 2.0 * PI / 38.4, kx = sqrt(max(k * k - kz * kz, 1e-4));
    float a = W[i].z * sets * pc.g.sea.x * sin(kx * p.x + kz * p.y - w * t + W[i].w);
    e += a; vel += a * sqrt(G / OFFSHORE) * vec2(kx, kz) / k;
  }
  float s = (p.x + 7.0 - c * (t - pc.g.sea.y)) / 2.6, a = 0.55 * max(1.0, pc.g.opt[8].z) * exp(-s * s);   // the big wave (key G)
  e += a; vel.x += a * sqrt(G / OFFSHORE);
  return e;
}
