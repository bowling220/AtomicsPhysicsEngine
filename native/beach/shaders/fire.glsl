// What burns, and how it is kept. Every 5 cm cell of the ground has two numbers: how hot it is (from 1 on it is in flames) and how much of what
// grew there is burnt. A loose piece of wood keeps its fire in RK 8 and 9, a standing tree in PL.burn. fire.comp moves all of it; the drawing only reads.
// After the cells come 32 numbers for the drawing (two sets of draw arguments, then counters) and the list of flames and puffs of smoke.
const int FLAMES = 4096, SMOKES = 1024, FIRE_N = 2 * NX * NZ, FIRE_L = FIRE_N + 32; const float FIREMARK = 77.0;
uint fireKey(ivec2 c) { return uint(c.x * 73856093 ^ c.y * 19349663) | 1u; }
vec2 scorchCell(ivec2 c) { int i = idx(c); return pc.g.FIR.d[2 * i + 1] == fireKey(c) ? unpackHalf2x16(pc.g.FIR.d[2 * i]) : vec2(0.0); }
vec2 scorchAt(vec2 p) { return MAP == 2 && PL.fire.y > 0.5 && inWin(p) ? scorchCell(ivec2(floor(p / DX))) : vec2(0.0); }
vec2 scorch(vec2 p) { if (MAP != 2 || PL.fire.y < 0.5 || !inWin(p)) return vec2(0.0); vec2 q = p / DX - 0.5; ivec2 i = ivec2(floor(q)); vec2 t = q - vec2(i); return mix(mix(scorchCell(i), scorchCell(i + ivec2(1, 0)), t.x), mix(scorchCell(i + ivec2(0, 1)), scorchCell(i + ivec2(1, 1)), t.x), t.y); }
// the fire of tree n: place, how hard it burns, how much of it is burnt, how far up the flames have got
vec4 burnOf(int n) { if (MAP == 2) for (int k = 0; k < int(PL.fire.w); k++) if (int(PL.burn[k].x) == n + 1) return PL.burn[k]; return vec4(0.0); }
// is this leaf burnt away? part: how far up the tree it grows, 0 to 1; rnd: its own number
float leafLeft(float done, float part, float rnd) { return 0.12 + 0.45 * part + 0.28 * rnd - 1.25 * done; }   // below 0: gone
// the fire of a loose piece of wood: how hot, how much is burnt, seconds it lasts, how far the fire has got from where it caught (metres)
bool wooden(int type) { return type == CRATE || type == STICK || type == LOG; }
vec4 bodyFire(int id, int type) { return MAP == 2 && wooden(type) && int(pc.g.RK.d[id * 12 + 9].w) == int(FIREMARK) + type ? pc.g.RK.d[id * 12 + 8] : vec4(0.0); }
