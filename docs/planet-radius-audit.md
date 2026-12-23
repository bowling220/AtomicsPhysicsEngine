# Planet Radius Audit and `R = 600000.0` m Plan

Read-only audit. No project files were changed. This document records every
reference to the planet radius, the C++/GLSL terrain comparison, and the plan
to raise `R` from `120000.0` m to `600000.0` m.

---

## 1. Reference audit

### 1.1 Hard radius and moon constants (`120000`, `31700`, `RPLANET`, `RMOON`, `MOONWAY`, `MOONUP`, `MOONG`)

| File:line | Expression |
|---|---|
| `native/beach/planet.h:30` | `constexpr double RPLANET = 120000, RMOON = 31700, MOONUP = 2200, MOONWAY = RMOON / 0.015, MOONG = 1.62 / 9.81;` |
| `native/beach/planet.h:31` | `inline double R = RPLANET;` |
| `native/beach/planet.h:181` | `rad = G[3] * RMOON;` (`greatCraters`) |
| `native/beach/planet.h:1104` | `R = b ? RMOON : RPLANET;` (`toBody`) |
| `native/beach/planet.h:28-29` | comment that `MOONUP`, `MOONWAY`, `MOONG` are shared with shaders |
| `native/beach/weather.inc:34` | `W.drift = W.drift + D3{...} * (dt * (...) / planet::RPLANET);` |
| `native/beach/powers.inc:408` | `std::asin(std::min(1.0, (planet::body ? planet::RPLANET : planet::RMOON) / l))` |
| `native/beach/panels.inc:239` | `const double far_ = sqrt(dot(other(), other())) - (planet::body ? planet::RPLANET : planet::RMOON);` |
| `native/beach/panels.inc:259` | `asin(min(1.0, (planet::body ? planet::RPLANET : planet::RMOON) / (far_ + 1))) ...` |
| `native/beach/frame.inc:262` | `g.moon[3] = float((planet::body ? planet::RPLANET : planet::RMOON) / sqrt(dot(o, o)));` |
| `native/beach/space.inc:85` | `sqrt(dot(o, o)) - (planet::body ? planet::RPLANET : planet::RMOON + 2500)` |
| `native/beach/space.inc:87` | `std::clamp(0.8 * near_, 100.0, 120000.0)` — a speed clamp, not a radius |
| `native/beach/space.inc:98` | `planet::body ? eye.y + W.datum < 450000 : sqrt(dot(o, o)) - planet::RMOON > 400000` |
| `native/beach/game.h:556` | `moonWay() * (planet::body ? -planet::MOONWAY : planet::MOONWAY) - standAt()` |
| `native/beach/game.h:80` | `planet::body ? (float)planet::MOONG : 1.f` |
| `native/beach/shaders/planetground.glsl:139` | `const float RMOON = 31700.0, MOONUP = 2200.0;` (second copy of the moon radius) |
| `native/beach/shaders/planetground.glsl:170` | `rad = rr * RMOON / f` |
| `native/beach/shaders/planetground.glsl:221` | `rad = G.w * RMOON` |
| `native/beach/shaders/planetground.glsl:240` | `see = clamp(G.w * RMOON * q * 0.12 / foot, ...)` |
| `native/beach/shaders/planetground.glsl:279` | `s = clamp(RMOON / (f * 9.0 * foot) - 0.6, ...)` |
| `native/beach/shaders/planetground.glsl:275,289,303` | `+ MOONUP` |
| `native/beach/shaders/sky.frag:16` | `moonAt(true, w, t * angle * RMOON / facing)` |
| `native/beach/shaders/sky.frag:17` | `e.g / RMOON` |

Documentation that states the old radius:
- `README.md:29` — "planet of 120 km radius".
- `docs/DIRECTION.md:29` — "A whole globe of 120 km radius".
- `docs/superpowers/specs/2026-12-18-terrain-design.md:48` — "globe of 120 km radius".
- `native/beach/shaders/planet.glsl:3` — comment "globe of 120 km to a millimetre".

### 1.2 `planet::R` accesses

Engine code (non-test):

| File:line | Expression / use |
|---|---|
| `native/beach/charts.inc:13` | `n = planet::unit(n + up * (0.25 / planet::R));` |
| `native/beach/charts.inc:113` | `sqrt(dot(q, q)) * planet::R < 75` |
| `native/beach/charts.inc:150` | `sqrt(dot(q, q)) * planet::R > 150` |
| `native/beach/clouds.inc:33` | `O = planet::R + H, C = planet::R + 1850` (`cloudAt`) |
| `native/beach/clouds.inc:64` | `sqrt(dot(d, d)) * planet::R` |
| `native/beach/frame.inc:142` | `const double q = planet::dot(d, d) * planet::R * planet::R;` |
| `native/beach/game.h:553` | `standAt() { return under() * (planet::R + eye.y + W.datum); }` |
| `native/beach/moving.inc:278` | `const float over = float(planet::R / (planet::R + max(0.0, eye.y + W.datum)));` |
| `native/beach/powers.inc:80` | `l = sqrt(dot(d, d)) * planet::R` |
| `native/beach/powers.inc:108` | `float(sqrt(dot(d, d)) * planet::R) - (b.lit ? 400.f : 0.f)` |
| `native/beach/powers.inc:145` | `sqrt(dot(d, d)) * planet::R < max(0.45f, 0.8f * o.hole)` |
| `native/beach/powers.inc:188` | `l = sqrt(dot(d, d)) * planet::R` |
| `native/beach/powers.inc:301` | `dot(d, d) > 9 / (planet::R * planet::R)` |
| `native/beach/powers.inc:304` | `t.n + D3{t.along...} * (1 / planet::R)` |
| `native/beach/powers.inc:348` | `const double r = 1.7 * R / planet::R;` |
| `native/beach/space.inc:44` | `eye = { (float)x, float(l - planet::R - W.datum), (float)z };` |
| `native/beach/space.inc:84` | `sqrt(dot(p, p)) - planet::R - (planet::body ? 2500 : 0)` |
| `native/beach/space.inc:98` | see 1.1 |
| `native/beach/chop_test.inc:39,106,234`; `clime_test.inc:34,45,180`; `fall_test.inc:25,39,63,72`; `field_test.inc:44,48,55`; `fire_test.inc:85,94,239,249`; `forest_test.inc:77,80,114`; `grass_test.inc:42,50`; `ground_test.inc:43`; `ice_test.inc:39,48`; `land_test.inc:21,111`; `look_test.inc:31`; `loop_test.inc:81,85`; `memory_test.inc:40`; `menu_test.inc:108,306,327,338,354,384,385,431,452,583,610,611,616,617,700`; `picture_test.inc:18`; `planet_test.inc:69,226,319`; `plants_test.inc:28,108,128,144,148`; `powers_test.inc:50`; `record_test.inc:30`; `rocks_test.inc:25`; `sea_test.inc:18`; `speed_test.inc:177,184,226,234`; `terrain_test.inc:51,56,86,111,132,209`; `trees_test.inc:39,132,137`; `weather_test.inc:67`; `palms_test.inc:56,76,107` | test helpers, mostly `planet::unit(n + f*(m / planet::R) + r*(m / planet::R))`, `sqrt(dot(d, d)) * planet::R`, or `m / planet::R` |
| `native/beach/planet.h:422,425,426` | `Chart::dir`, `Chart::at`, `Chart::axes` divide/multiply by global `R` |
| `native/beach/planet.h` ground code | all `height()`, `noise()`, `findFall()`, `Wood::update()` distances use global `R` and `FREQ` |
| `native/sandbox/adapter.cpp:64,112,123` (untracked PR 1 files) | `return planet::R;`, `planet::R + a.height`, `2.0 * planet::R * asin(...)` |

### 1.3 `Chart` references

Definition: `native/beach/planet.h:396-437`
- `396` `struct Chart { D3 X, N, Z; uint64_t id; }`
- `400` `static Chart of(D3 n)`
- `403` comment "squares of about 980 m on both"; `393` comment "about 1.2 km squares"
- `406` `const int M = body ? 51 : 192;`
- `418` `k.id = uint64_t(face) << 32 | uint64_t(i) << 16 | uint64_t(j) | 1ull << 40 | uint64_t(body) << 41;`
- `422` `D3 dir(double x, double z) const { return unit(N + X*(x/R) + Z*(z/R)); }`
- `424-428` `void at(D3 n, double& x, double& z) const { q = R/dot(n,N); x = dot(n,X)*q; z = dot(n,Z)*q; }`
- `431-434` `void axes(D3 n, D3& cx, D3& cz) const`

Other type uses:
- `native/beach/planet.h:677` `near12(const Chart& c, ...)`; `971` `table(const Chart& c, ...)`; `1032` `findFall(const Chart& c)`; `1051,1088` `Chart::of(n).id != c.id`; `1129` `Chart chart;` in `World`; `1165` `Chart::of(unit(n + x*(i*1000/R) + z*(j*1000/R)))`; `1187-1189` `const D3 n = chart.dir(x, z); chart.axes(n, cx, cz);`
- `native/beach/charts.inc:23-29` `const planet::Chart to = Chart::of(n); ... W.chart = to; W.chart.at(n, x, z); W.chart.axes(n, cx, cz);`
- `native/beach/charts.inc:70-82` `const planet::Chart best = Chart::of(n);` and `if (best.id != W.chart.id && (!was || std::hypot(eye.x, eye.z) > 950))`
- `native/beach/charts.inc:167` `planet::height(W.chart.dir(...))`
- `native/beach/space.inc:42` `W.chart = planet::Chart::of(n);`; `110` `W.chart = planet::Chart::of({0,1,0});`
- `native/beach/tour.inc:127,253,683,701,712,735,758,800,858` `planet::Chart::of(...).axes(...)` / `const planet::Chart c = ...`
- Tests: `clime_test.inc:30,33`; `fall_test.inc:33`; `field_test.inc:43,236`; `fire_test.inc:81,84`; `forest_test.inc:89`; `grass_test.inc:37,40`; `ice_test.inc:35,38`; `memory_test.inc:34`; `plants_test.inc:23`; `record_test.inc:24`; `speed_test.inc:173,221`; `terrain_test.inc:50,54,84,106`; `trees_test.inc:35` — all `planet::Chart::of(...).axes(...)`.

`W.chart` / `.chart` member uses (engine):
- `charts.inc:24,25,27,29,72,78,82,167`
- `space.inc:32,42,43,47,110`
- `frame.inc:44,75,145,257`
- `game.h:316,573,581` (`W.chart.dir` in `groundAt`, `under()`)
- `clouds.inc:22,45`
- `panels.inc:242`; `weather.inc:57`
- `planet.h:1115,1120,1279,1323` (save `Key.chart` compare, hash, read/write)
- `beach_frame.h:70,89`; `beach.h:232,244`
- Tests/helpers: `chop_test.inc:110,150`; `clime_test.inc:198,203`; `fall_test.inc:92,99`; `field_test.inc:66`; `fire_test.inc:254`; `forest_test.inc:133`; `ground_test.inc:64`; `menu_test.inc:505`; `moon_test.inc:45,198,218`; `palms_test.inc:81,148`; `planet_test.inc:90,275,287,306,316,462`; `plants_test.inc:44`; `props_test.inc:65,67,71,110,127`; `terrain_test.inc:136,182,187`; `trees_test.inc:68,76`; `weather_test.inc:390,408`.
- GLSL has no `Chart` type. The shader equivalent is the `Planet` buffer (`PL.X/N/Z`, `PL.R`, `PL.turn`, `PL.from`, `PL.cd`, `PL.sea`, `PL.alt`; `shaders/planet.glsl:7-34`, `shaders/common.glsl`) plus `chartStep`, `stepAt`, `placeAt` in `planetground.glsl:64-86`.
- Untracked sandbox files use `ChartFrame` / `planet::Chart` in `native/sandbox/adapter.h`, `adapter.cpp`, and tests.

### 1.4 Hardcoded scale values tied to the radius / circumference

| File:line | Constant | Meaning |
|---|---|---|
| `planet.h:37-41` | `FPLANET[28]` / `FMOON[28]` | octave cells per radius; wavelengths scale with `R` |
| `planet.h:406` | `M = body ? 51 : 192` | chart cells per quarter turn; gives the ~980 m chart squares |
| `planet.h:33` | `OCT = 28, CELLS = 768` | octave count and simulation cells |
| `planet.h:525` | tree square "4.8 m" | tree grid physical spacing |
| `planet.h:573-575` | `Wood::M = 39000`, `SIDE = 256`, `reach = 590` | tree places per quarter turn; at 120 km this is `π/2*R/39000 ≈ 4.83 m` |
| `planet.h:598` | `LOT = 52, LOTS = M/LOT` | prop grid |
| `planet.h:1240-1247` | `v = (chart.N + drift) * FREQ[k]`, `g.I/g.F/g.f` | CPU double octave origin sent to shaders |
| `planet.h:1251-1264` | `kR = 2π/(T*8.86)*R`; ring reach `far_ = min(R*(acos(R/(R+top)) + acos(R/(R+(body?3400:1100)))), 3R)` | wave count and terrain mesh reach depend on `R` |
| `shaders/planetground.glsl:9` | `OAMP[7]` | amplitudes (not radius, unchanged) |
| `shaders/planetground.glsl:141` | `MF[24]` | copy of moon frequencies |
| `shaders/planetground.glsl:591-600` | `PLOT`, `SQUARE = 4.83`, `39000 squares to a quarter turn`, `24828.171` | farm grid; `24828.171 ≈ 39000·2/π` |
| `shaders/sky.frag:28-29` | `F[7] = (3,6,12,24,118,257,598)`, `A[7]` | hardcoded planet frequencies for the planet ball seen from the moon |
| `shaders/sky.frag:44-46` | cloud frequencies `14.0`, `80.0`, `161.0` | hardcoded cloud octaves |
| `shaders/tree.glsl:16`; `shaders/body.comp:34` | `TREE_CELL = 4.8`, `ROCK_CELL = 4.8` | local metre cells |
| `shaders/planet.glsl:8` | `float R;` | 32-bit GPU copy of planet radius |
| `shaders/planetground.glsl:139` | `RMOON = 31700.0`, `MOONUP = 2200.0` | second copy of moon constants |

GLSL `PL.R` uses (all 43 matches):
- `cloud.glsl:8,22`; `horizon.glsl:11,27`; `landstore.glsl:66`; `lit.comp:49`; `prop.frag:25`; `prop.vert:26`; `rock.glsl:70`; `shade.glsl:1329`
- `view.glsl:119,192,199,206`; `sky.comp:61,62,73`; `upscale.comp:296,297,311,344`; `tree.vert:218,445,583,621,656`
- `planetfar.glsl:4,87,117`
- `planetground.glsl:61,65,75,82,84,111,112,331,336,448,478,532,572,846`

---

## 2. `planet::height()` vs GLSL `earthAt()` side by side

Both compute the same analytic land, but not in the same type or detail path.

- C++ `planet::height(D3 n, bool broad, bool bare)` is `native/beach/planet.h:237-393`. It uses `double` for noise (`noise()` line 56, `gully()` line 79), `FPLANET`/`FMOON` double, and amplitudes double.
- GLSL `Earth earthAt(vec3 dl, float foot)` is `native/beach/shaders/planetground.glsl:367-560`. It uses `float` for `latNoise` (`20-32`), `planetNoise` (`34`), `seen` (`61`), and all heights/slopes. The octave cell origin is computed in double on the CPU in `World::fill` (`planet.h:1239-1247`): `v = (chart.N + drift) * FREQ[k]`; `I = floor(v)` (int32), `F = v - floor(v)` (cast to float), `f = FREQ[k]` (cast to float). Shaders then evaluate `PL.F[k] + PL.f[k] * dl` in float.
- GLSL adds a distance fade `seen(k, foot)` (`61`) and returns extra fields (`Earth` struct: slope, near river, calm, flow, dune). C++ `height()` has no distance fade; it always computes all detail. `broad=true` skips fine bumps `7..10` (`planet.h:385-390`); `bare=true` skips waterfalls (`377-384`).
- `LUNA` (`planetground.glsl:370`) routes the moon to `moonAt()` (`planet.h` uses `moonHeight()` at line 238); moon constants are duplicated (`FMOON` vs `MF`, `RMOON`).

### 2.1 Octave table (`FPLANET`, `planet.h:37-39`)

| k | F (cells/radius) | Role | C++ `height()` use | GLSL `earthAt()` use | Type in C++ / GLSL |
|---|---:|---|---|---|---|
| 0 | 3 | continents / broad land-sea | `A[0]=170.667` raw sum, `planet.h:241-246` | `OAMP[0]` loop, `planetground.glsl:9,375-382` | double / float |
| 1 | 6 | broad continents | `A[1]=85.333` | `OAMP[1]` | double / float |
| 2 | 12 | regional hills, mountain mask, river gate, dune mask | `A[2]=42.667`; `w = 0.85*o3 + 0.35*o2` (`274`); `riverGate` (`159`); dunes (`371`) | `OAMP[2]`; `on[2]` mountain mask `416`; gate `488`; dunes `509` | double / float |
| 3 | 24 | regional hills, tablelands, mountain mask, river gate | `A[3]=21.333`; tableland `gt` `306`; dunes `371` | `OAMP[3]`; `on[3]`; `gt` `441`; gate `488` | double / float |
| 4 | 118 | hills on plain, sub-ridges, tableland | `A[4]=28`; ridges `279`; hills `296-302`; tableland `306` | `OAMP[4]`; ridges `417`; hills `430-437` | double / float |
| 5 | 257 | hills, ridges, tableland, canyon weight | `A[5]=10`; ridges; hills; canyon `313` | `OAMP[5]`; hills; canyon `449` | double / float |
| 6 | 598 | small hills, ridges, dunes, gully lattice start | `A[6]=3`; hills; dunes; `GK[0]=6` (`331`) | `OAMP[6]`; hills; `GK[0]=6` (`470`) | double / float |
| 7 | 3000 | fine bumps, dune ridge, gully | `B[0]=0.60*L` * crag (`388-390`); noise(7) dunes (`373`); `GK[1]=7` | `f0 = planetNoise(O_FINE)` (`385-388`); fine loop `537-549`; dunes `510-518`; gully `470` | double / float |
| 8 | 10000 | fine bumps, gully | `B[1]=0.03+0.14*L`; `GK[2]=8` | fine loop `O_FINE+1`; gully `470` | double / float |
| 9 | 25000 | fine bumps, gully, waterfall rock | `B[2]=0.08`; `GK[3]=9`; `fallShape` noise(9) (`380`) | fine loop; gully; `fallRock`/`fallHere` (`120-128`) | double / float |
| 10 | 100000 | finest bumps, waterfall rock | `B[3]=0.015+0.01*L`; `fallShape` noise(10) (`380`) | fine loop; `fallHere` `b2`; `seen(10)` | double / float |
| 11 | 720 | gully amount / material broadcast | `noise(11, n)` in gully `amt` (`332`) | `O_BROAD = 11`; gully amount `476`; `strataAt` broad noise `686-690` | double / float |
| 12 | 144 | soil/strata drain | not in `height()` | `O_DRAIN = 12`; `strataAt` (`692-695`) | — / float |
| 13 | 42857 | soil/strata tufts | not in `height()` | `O_TUFT = 13`; `strataAt`; `planetfar` | — / float |
| 14 | 16667 | pebbles / shingle | not in `height()` | `O_PEBBLE = 14`; `strataAt` (`685-690`) | — / float |
| 15-20 | 14, 80, 161, 327, 660, 1330 | clouds | not in `height()`; `Game::cloudCover` uses `noise(15..18)` | `O_CLOUD=15`; `view.glsl:206+`, `sky`/`upscale`; `World::fill` drifts origin (`k=15..20`, `planet.h:1240`) | double / float |
| 21 | 150 | rivers | `k=21` river loop (`345-356`); `riverGate` uses 2,3 | `O_RIVER=21`; `riverAt` (`489`) | double / float |
| 22 | 330 | coves | `noise(22, n, &gc)` (`251-257`) | `O_COVE=22`; coves `390-397` | double / float |
| 23 | 52 | mountain ridge crest | `noise(23, n, &g23)` (`279`) | `O_RIDGE=23`; ridge `417` | double / float |
| 24 | 13 | warmth / climate | `clime()` `noise(24, n)` (`~222`), `frozen`/oasis | `O_WARM=24`; `climeOf` (`349-354`) | double / float |
| 25 | 17 | rain / climate | `clime()` `noise(25, n)` | `O_RAIN=25`; `climeOf` | double / float |
| 26 | 410 | creeks and oases | river loop `k=26` (`345-356`); `oasis()` `noise(26, n) + 0.12*noise(6, n)` (`~206`); oasis (`359-368`) | `O_CREEK=26`; `riverAt` (`492`); oasis `495-507` | double / float |
| 27 | 88 | canyons | `noise(27, n, &gc)` (`309-318`) | `O_CANYON=27`; canyon code `443-464` | double / float |

Other shared stages:
- Coves: C++ `249-260`, GLSL `390-399`.
- Beach/sea transition: C++ `260-271`, GLSL `401-412`.
- Low plain smoothing: C++ `263-267`, GLSL `409-411`.
- Mountains: C++ `272-293`, GLSL `413-428` (ridge at `362-366`).
- Hills on plain: C++ `295-302`, GLSL `430-437`.
- Tablelands, canyons, dunes: C++ `303-327`, GLSL `438-465`, `509-524`.
- Gullies: C++ `329-342` (`GK = {6,7,8,9}`, `GA = {16,5,1.6,0.5}`), GLSL `467-486`.
- Rivers/creeks: C++ `345-356`, GLSL `488-493` + `riverAt` (`318-347`).
- Oasis: C++ `358-368`, GLSL `495-507`.
- Waterfalls: C++ `377-384` + `fallShape` (`130-140`), GLSL `526-535` + `fallShape` (`90-118`).
- Lakes / freezing: C++ `385-390` + `frozen` (`383`), GLSL `550-559`.
- Ice value `ICE = 0.06` in both (`planet.h:232`, `planetground.glsl:365`).

---

## 3. Plan for `R = 600000.0` m

### 3.1 One shared constant

Add one macro-only file that is valid C++ and GLSL:

`native/beach/shaders/planet_scale.glsl` (new)
```
#ifndef ATOMICS_PLANET_SCALE
#define ATOMICS_PLANET_SCALE
#define ATOMICS_PLANET_RADIUS 600000.0
#define ATOMICS_PLANET_REF_RADIUS 120000.0
#define ATOMICS_MOON_RADIUS 31700.0
#define ATOMICS_MOON_UP 2200.0
#define ATOMICS_MACRO_GROWTH 1.5
#define ATOMICS_DETAIL_GROWTH (ATOMICS_PLANET_RADIUS / ATOMICS_PLANET_REF_RADIUS)
#endif
```
- `planet.h` includes `"shaders/planet_scale.glsl"` and sets `RPLANET = ATOMICS_PLANET_RADIUS`, `RMOON = ATOMICS_MOON_RADIUS`, `MOONUP = ATOMICS_MOON_UP`. `MOONWAY`/`MOONG` derive from these.
- Shaders include `"planet_scale.glsl"` through `common.glsl` (the build already passes `-I beach\shaders` in `native/build.bat`).
- To change the radius, only `ATOMICS_PLANET_RADIUS` changes. All frequency factors derive from it.
- Moon stays `RMOON = 31700`; `FMOON`, `MF`, and moon crater amplitudes do not change.

### 3.2 Frequency scaling

Keep the baseline numbers in a `FPLANET_BASE[28]` table. Build `FPLANET[k]` at compile time:
- **Macro continent / biome group**: `k = 0..3, 21, 22, 24, 25` → multiply F by `ATOMICS_MACRO_GROWTH` (start with `1.5`, tune `1.25..2.0`).
  - Linear region size grows by `5 / 1.5 = 3.33×`. Continents, rivers, coves, and climate belts feel large, but not empty.
  - Keep amplitudes and thresholds unchanged.
- **Mountain / ridge / detail group**: `k = 4..20, 23, 26, 27` → multiply F by `ATOMICS_DETAIL_GROWTH = R / 120000 = 5`.
  - Physical wavelength `2πR/F` stays the same in metres. Mountain ridges, hills, gullies, fine bumps, strata patches, cloud cells, creeks, and canyons keep their current metre size and steepness.
  - LOD fade stays consistent: `seen()` uses `R / (f * 3 * foot)`, so scaled detail layers fade at the same ground distance in metres. Macro layers fade at 3.33× larger patches.
- Update `FREQ` pointer in `toBody()` to the scaled tables.
- Fix hardcoded GLSL tables so they match:
  - `sky.frag:28-29` `F[7]`: use the new scaled planet frequencies, not literals.
  - `sky.frag:44-46` cloud `14, 80, 161`: scale by `ATOMICS_DETAIL_GROWTH` (or read them from `PL`).
  - Best single source: upload the planet-ball frequencies and cloud frequencies from `World::fill` into new fields of `Planet` (`shaders/planet.glsl`) and `Gpu` (`planet.h`), and update the `static_assert(sizeof(Gpu) ...)` check. Then `PL.f` (already uploaded per octave at `planet.h:1239-1247`) drives all ground shaders, and `sky.frag` uses the new planet fields when standing on the moon.

### 3.3 Synchronized files to change

1. **New** `native/beach/shaders/planet_scale.glsl` — the single shared constant set above.
2. `native/beach/planet.h`
   - include shared header; replace `RPLANET`, `RMOON`, `MOONUP` literals.
   - split `FPLANET` into base + scaled table; update `toBody()` pointer switch.
   - scale `Chart::M` for the planet (see 3.4) or derive the switch threshold.
   - scale tree/farm grid `Wood::M` to keep 4.8 m squares (see 3.5).
   - keep double-precision octave origin in `World::fill:1239-1247`.
3. `native/beach/shaders/planetground.glsl`
   - remove `const float RMOON = 31700.0, MOONUP = 2200.0`; use shared macros.
   - keep `MF[24]` for moon; verify `FMOON` and `MF` stay equal.
   - update `SQUARE` / `24828.171` if tree grid `M` changes; better derive both from one constant.
4. `native/beach/shaders/sky.frag` — replace `F[7]` (line 28) and cloud frequencies (44-46) with scaled values or `Planet` fields.
5. `native/beach/shaders/planet.glsl` + `native/beach/shaders/common.glsl` — only if new `Planet` fields are added (update layout and `static_assert` in `planet.h`).
6. `native/beach/charts.inc` — chart switch threshold at line 72; see 3.4.
7. `native/beach/beachmap.cpp:270` — new save file name (`saves\planet_6_5f3759df.bin`); keep old file.
8. Docs/comments: `README.md:29`, `docs/DIRECTION.md:29,35,135`, `shaders/planet.glsl:3`.

No existing shader formulas for land shape need rewriting; only the frequency inputs, shared constants, and the two hardcoded shader tables change.

### 3.4 Precision and behaviour risks

**A. 32-bit GLSL noise**
- Octave origin is computed in `double` on the CPU (`planet.h:1239-1247`), then sent as `int32 I`, `float F` (fraction), `float f`. This is the main protection against float precision loss; keep it.
- Shaders add `PL.F[k] + PL.f[k] * dl` in `float` (`planetground.glsl:34`). Because detail `f` is multiplied by 5 and `R` by 5, `f * dl` at the same chart metres is unchanged (`5f * (m / 5R) = f * m / R`). Noise phase precision therefore stays about the same **if the chart physical span stays about 1 km**.
- If `Chart::M` stays `192`, chart squares grow to ~4.9 km and chart-local `dl` grows 5×, raising the float phase values by 5–10× at chart edges. Still small for fine amplitudes, but it grows with any future radius increase.
- `PL.f` values reach `500000` for octave 10. `int32 I` stays safe at this radius; add a comment/static check that `FPLANET[k] * max |chart.N|` fits `int32` and `float` has enough precision for the fractional cell.
- `sky.frag` `F[7]` is per-radius without `R`, so it must be updated exactly with the C++ table; otherwise the planet ball from the moon will not match the ground.
- `g.R_` is float (`planet.h:1197`); `600000.0` is exactly representable in float.

**B. `charts.inc` chart switching (currently 950 m)**
- Current planet chart size: `M = 192` gives half-width `R * tan(π/(4M))`:
  - at `R = 120000`: `≈ 491 m`; the `950 m` switch threshold in `charts.inc:72` is `1.94 ×` the half-width.
  - at `R = 600000` with `M = 192` unchanged: half-width `≈ 2454 m`. `chart.at`/`Chart::of` then only changes id at `2454 m`, while `hypot(eye.x, eye.z) > 950` is already true. The player would stay on one chart to its edge, with float chart coordinates up to `~2454 m` (eye ULP `~0.24 mm`), instead of switching at `950 m`.
- **Recommended fix:** derive `M` from the shared radius so chart squares stay ~980 m:
  - `M_planet = round(192 * R / 120000) = 960`. `Chart::id` packs `i, j` into 16 bits each (`planet.h:418`), so 960 fits.
  - Then the `950 m` switch remains valid and chart-local float precision stays as today. Still replace the literal `950` with a named value derived from chart half-width or add a `static_assert`/check so it cannot drift.
- If you keep `M = 192` instead: change `950` to `950.0 * R / 120000` (`4750 m`), audit float chart coordinates, and expect fewer chart transitions.
- Either way, changing `M` changes `Chart::id` values and therefore save keys.

**C. Depth-buffer range from orbit to ground**
- Current depth is reversed-Z, float32 (`vk_pipelines.h:32` `DEPTH = VK_FORMAT_D32_SFLOAT`), compare `VK_COMPARE_OP_GREATER_OR_EQUAL` (`vk_pipelines.h:178`).
- Vertex shaders write `z_clip = 0.015`, `w = dot(v, fwd)` (`surface_vert.glsl:27`; `body.vert:24`, `tree.vert:209` etc.); `prop.frag:166` writes `gl_FragDepth = clamp(0.015 / max(t * dot(D, fwd), 1e-4), 0, 1)`. So depth = `0.015 / distance`; near plane is ~1.5 cm, far plane is infinite. `upscale.comp:10,64,69` and `gas.glsl:3,16` convert back with `0.015 / z`.
- Raising `R` does not break reversed-Z itself (no far plane), but it enlarges the far mesh reach in `World::fill` (`planet.h:1257-1259`):
  - at ground, `far_` includes `R * acos(R/(R+1100))`, which grows with `sqrt(2*R*1100)`: from roughly 0.5–1 km at 120 km to roughly 36–38 km at 600 km.
  - from orbit (`alt` up to `450000` in `space.inc:98`), `far_` grows to roughly `638 km` (capped at `3R = 1.8e6 m`).
- Float depth at 38 km still resolves ~2 mm; at ~640 km it resolves only ~4–8 cm. Float vertex positions at 640 km have ~6 cm steps. Expect distant terrain/object depth sorting to get coarser at orbit.
- Float atmosphere/cloud quadratics are the bigger risk: `view.glsl:119` (`b*b - c`, `c = (alt - AIRTOP)*(2*Rp + alt + AIRTOP)`), `view.glsl:206`, `sky.comp:61-62`, `upscale.comp:296-311`. At `R = 600000` and `alt ≈ 450000`, terms are ~`1e12`; float32 cannot keep metre-scale cancellation there. Check these formulas, use a relative/stable form, or compute orbit ray geometry in double on the CPU / rebase heights.
- `far_` ring reach changes mesh extent and cost (`surface.vert` rings, `ringCount`, `closeRings` in `beach.h:203-218`); check frame time and horizon tests.
- Keep `0.015` in sync everywhere if the near plane ever changes.

**D. Save files (`saves/planet_5_5f3759df.bin`)**
- Loaded at `native/beach/beachmap.cpp:270`: `g->W.load(saves + L"\\planet_5_5f3759df.bin")`.
- Format in `planet.h:1268-1345`:
  - header: `"AVP2"` (`0x32505641`), `SEED[0] = 0x5f3759df`, tile count (`1275`, `1320`);
  - per tile: `Key.chart` (uint64), `k.x, k.z` (int32 tile indices), `Tile` (128 uint32);
  - then `"CUTS"` (`0x53545543`) with chopped-palm records keyed by `{face, i, j}` and `Cut`;
  - then `"BURN"` (`0x4E525542`).
- No radius or terrain version is stored in the file. Only the filename encodes the land version.
- After `R = 600000` and frequency scaling, every ground height and every chart tile means different terrain. If the format is left unchanged, old tile data would either attach to the wrong chart ids or silently become wrong terrain. Old `CUTS`/`BURN` keys also refer to a tree grid that changes with `Wood::M`.
- **Plan:** bump to `saves\planet_6_5f3759df.bin` (and/or change magic to `"AVP3"` with a radius/version check); update `beachmap.cpp:270` and `docs/DIRECTION.md:35,135`. Leave the old `planet_5` file untouched. This matches the existing rule in `DIRECTION.md` ("the number goes up when the land changes").

**E. Other scale constants to keep in sync**
- `Wood::M = 39000` (`planet.h:573`) makes 4.8 m tree squares at `R = 120000`. With `R = 600000` and `M` unchanged, trees and farms become 24 m apart. To keep them, scale `M` by `R / 120000` (`195000`) and update:
  - `Wood::M`, tree-grid indexing, `LOT/LOTS`;
  - `planetground.glsl:596-600` (`39000 squares to a quarter turn`, `24828.171`) and `SQUARE = 4.83` (or derive from `PL.R` and the shared grid size);
  - save `CUTS`/`BURN` keys (invalidated by the version bump).
- `TREE_CELL = 4.8` (`tree.glsl:16`) and `ROCK_CELL = 4.8` (`body.comp:34`) are local metre cells and stay 4.8 m; only the global grid count needs scaling.
- `Chart::M = 51` for the moon stays; `findFall` search distances (`960/900 m`), waterfall limits (`42/46 m`), sound/weather distances are absolute metres and stay valid.
- `MOONWAY = RMOON / 0.015` (`planet.h:30`) gives ~2.11 million m between planet and moon centers. At `RPLANET = 600000` the planet is 3.3× larger relative to the same orbit; check `space.inc` `nextBody` thresholds (`450000`/`400000`), sky size `g.moon[3]` (`frame.inc:262`), `panels.inc:239,259`, and `powers.inc:408`. Decide whether to keep the moon orbit or move it outward.

### 3.5 Suggested verification order after approval

1. Change only the shared radius and run the existing `--beach-shot` tests (`terrain_test` compares CPU `planet::height` with GPU `stateAt`; `clime_test`, `moon_test`, `fall_test`, `trees_test`, `menu_test` cover charts, trees, and flight).
2. Add a small check that scaled frequencies are applied identically in C++ and `sky.frag`/`planetground.glsl`.
3. Check chart switching distance and chart-local float precision at the new radius.
4. Check ground horizon, orbit view, and far mesh reach (`far_`) for depth artifacts and frame time.
5. Confirm the new save name is used and old `planet_5_5f3759df.bin` is untouched.
