# Engine direction (from 2026-12-14)

The owner's call: the engine keeps two maps only, and the open world stops looking like voxels.

## Maps
- **Original room**: deleted on 2026-12-20, with its tests (`--room-shot`, `--flood-shot`, `--vwater-shot`, `--editgrab-shot`). It is in git up to b9c3435.
- **Day at the Beach** (main map) and **Mossbrook** (new, see the last section) run on the beach engine in `native/beach`.
- **The Planet** (last section): a whole globe, also on the beach engine.
- **Procedural world**: off the menu since 2026-12-15; its code and tests are kept. Smooth, mesh-rendered, streamed in chunks.
- Removed: island village, shooting range, sandbox. Procedural villages are switched off (`kVillages = false` in
  `native/src/features.h`): no houses, paths, plots, plaza or boat; the terrain is left untouched.

## What the world is made of
- **Ground you see**: a heightmap terrain made of real triangle meshes, streamed in tiles around the camera, with
  distance LOD that blends between levels (no seams, no popping). Rolling hills, meadows.
- **Ground physics uses**: a hidden sparse voxel grid built from the same heightmap. It is never drawn. It exists so
  that every physics system works the same in both maps: rigid props, the GPU particle water, and the voxel water.
  One source of truth (the heightmap plus edits) feeds both, so what you see and what you collide with agree.
- **Terraforming**: brush edits change the height (a delta on top of the generated heightmap). Only the touched
  render tiles and collision columns rebuild, in the background. Caves and overhangs are not part of this map.
- **Water**: both waters work in both maps. Voxel (cellular) water and GPU particle water both collide with the
  hidden grid. Water painter with Shift + scroll to resize the brush.
- **Grass**: GPU blades on the heightmap, instanced, with per-tile frustum and horizon culling, per-blade culling in
  the vertex shader, smooth LOD falloff, soft circular edge, wind, and bending under the player.
- **Trees**: real meshes (not voxels), with wind sway.
- **Clouds**: raymarched volumetric clouds on the GPU (approach from shuya-tamaru/volmetric_cloud: noise-shaped
  density, light marching toward the sun). Not voxels, almost no CPU. You can fly up into them.
- **Props**: spawn as many as wanted with no hitching (GPU props and rigid bodies, as in the room).

## Rules we hold to
- No hitching: generation, meshing and rebuilds run on background threads; the frame thread only commits and uploads
  under fixed time budgets.
- Test with the built-in flags (`--world-shot`, `--terra-shot`, `--menu-shot`), which
  write reports and screenshots to `docs/`. Close Unreal Editor before trusting frame times.
- No backups or git: the owner edits this engine in place.

## Status (2026-12-15)
Done:
- Mesh terrain (`native/src/terrain.h`): quadtree tiles 1 km down to 16 m, 64 x 64 quads each, skirts, 2 builder
  threads, 2 ms upload budget, slope/height/moisture colouring with detail mottling. Visible to ~3 km.
  The world's voxel grid is plain heightmap terrain (no voxel trees or rocks) and is never meshed (`voxShow = false`).
- Grass (`native/src/grass.h`): works on the mesh terrain, 55 m radius. Fixed: GLSL `%` on negative coordinates, and
  the draw needing a bound VAO in the core profile.
- Both waters in the world: voxel water (window round the pour) and GPU water. The GPU water collides with a fine
  2 cm box placed at the pour plus a coarse 0.25 m height grid (128 m) outside it (`WaterField` in `main.cpp`,
  `Fd`/`Fe` uniforms in `fluid.h`). Both are prepared at load: no first-pour hitch (was 1 s).
- Clouds (`native/src/clouds.h`): raymarched slab 220-480 m, 96^3 Perlin-Worley noise, half-res, ~2-3 ms GPU.
- Tests: `--world-shot` (now also `_sky`, `_incloud`, `_abovecloud` views), `--wwater-shot` (new: pours both waters
  on the terrain).

Numbers (RTX 3050, Unreal Editor closed or not noted): world flight avg 6.4 ms, p99 8.6, max 9.1 with clouds on
(3.4 ms without). GPU water 120k particles: ~11-13 ms GPU. Room unchanged (idle 3.6 ms).

Known issues:
- Clouds look too blobby and blown out at the tops; need shape and lighting tuning.
- Some GPU water drops render as floating dots; under investigation.
- Terrain does not cast sun shadows yet (hills do not shadow valleys).
- Terraforming still edits the hidden voxel grid only; the mesh terrain does not show the edit yet.

## Status (2026-12-15, later)
Done:
- Frame-time pass (Unreal Editor closed): world flight avg 3.9 ms (~255 fps), p99 ~4.3 ms (was 6.3 / 8.6).
  - The HUD walked all 634k grid chunks every frame (`memoryStats`): now refreshed twice a second (UI 3 ms to 0.3 ms).
  - Grass horizon map uses slopes instead of `atan2` (CPU 1.3-2.4 ms to 0.5 ms).
  - Terrain builders: 4 threads at below-normal priority (were 2 at normal).
  - `--world-shot` logs every frame over 8 ms with a breakdown (pre, stream, select/terrain/grass parts, render, ui, swap).
- Sea and lakes are GPU compute water (`native/src/seawater.h`): shallow-water "virtual pipes" sim, 512 x 512 cells of
  25 cm (128 m) following the player, toroidal storage, ground from the terrain heightmap filled on background threads.
  Open-sea border with a swell, bottom friction, props float (buoyancy + drag on read-back depths) and push the water
  (volume-scaled displacement gives splashes and wakes). Drawn as a displaced grid with the sea shading; the analytic
  plane covers everything outside the window. Sim ~0.25 ms GPU. Key I: simulated sea / static plane.
  Test: `--sea-shot` (docs/native_sea.txt, native_sea_*.png).

## Status (2026-12-15, evening)
Done:
- Sea: distance LOD for the drawn grid, foam on it, poured GPU particles join the sea, GPU props float or sink in it by density.
- Voxel water can run in compute shaders (`native/src/voxelwater.h`) with the amount of water kept exactly.
- Terrain occlusion culling behind hills: the picture is identical in 12 views, but the gain is small
  (108 to 99 tiles, terrain GPU 0.41 to 0.39 ms on average).
- Prop physics fixes in `physics.h`.
- Runs with a `-shot` flag ignore mouse and keyboard, so touching the PC no longer spoils them.

Tests added: `--occl-shot`, `--foam-shot`, `--vwater-shot`, `--wwater-shot`.

Numbers (RTX 3050, s&box closed): sea tests avg 3.6 ms with p99 up to 5.0; 300 GPU props in the sea avg 4.0 ms, p99 5.0;
sea pass 0.22 to 0.31 ms GPU; foam views 2.9 to 3.5 ms. `--foam-shot` had one 63 ms frame in its first view, cause not looked into.

## Still to do (in order)
1. Cloud look pass; terrain shadows.
2. Terraform brush on the heightmap (mesh + collision together).
3. Mesh trees with wind.
4. Water painter (Shift + scroll brush size), MCP server for engine control.

## State on 2026-12-15 (Day at the Beach techniques in the world)
- Main menu: Day at the Beach, Procedural world, Original room. Beach extras: Monster can (V), editor (Delete), shovel (E, LMB scoop/tip, RMB fling). Their models are baked with `tools/bake_prop.py` into `assets/beach`.
- World sea (`seawater.h`): swell, breaking foam, run-up, wet sand, caustics, spray, underwater view. Key C: sound.
- World digging (`groundedit.h`): a 25 cm height offset inside `wg::heightAt`. Mesh, hidden voxels, grass, sea floor and loose water follow it. T tool, B/Q and blasts use it. Saved as `saves/world_<seed>.ground`; the old `.edits` files are no longer read. Test runs use `_test` files.
- Startup shader errors now stop the engine; test runs write them to `docs/error.txt`.
- Open: foam in a flooded trench stays solid white (`CS_FOAM`); faint dashed seam at the edge of the simulated sea; small foam specks on wet sand; waves do not move the world's sand.
- Not yet run after these changes: `--room`, `--occl`, `--vwater`, `--wwater`, flood and menu tests; sound, spray and underwater not checked by eye or ear.

## State on 2026-12-15, night (beach first, Mossbrook, buckets)
Menu: Day at the Beach, Mossbrook, Original room.

**Both beach-engine maps**
- The ground is made of sand, dirt, gravel and moss in any mix (buffer `M`, per cell). Every litre is accounted for; the tests weigh it.
- Hold LMB: a clump of ground or a ball of water comes out and floats in front of you. Let go to drop it, RMB to throw it. The wheel sets its size. Dry earth gives dust, water splats.
- 1 to 4 choose sand, dirt, gravel or moss; RMB piles it up. This works on every map of the beach engine.
- X bucket, Z cup. What you drop in stays in, up to what fits. Carry it with LMB, hold RMB to pour, dip it in water to fill it.
- E picks things up, T disc, R rock, B ball, C crate, V can, Delete editor, M menu.

**Mossbrook** (map 1): sea, creek with a spring, pond, hills, forest. `shaders/common.glsl` (`ground0`) shapes the land.
- 24 plants in `assets/beach/trees.bin` (232 MB), baked by `tools/bake_trees.py` from models exported with `tools/grok_export/*.py` into `F:\GrokExport`. The bake keeps finished plants in `F:\GrokExport\cache`.
- Sources: Poly Haven (CC0), Geo-Scatter plants, two trees from `F:\zaluskia`. Before giving the engine to others, check the Geo-Scatter licence: it does not cover passing on the raw plants.
- `tree.comp` places, culls and picks detail on the GPU; `tree.vert` adds wind; trunks stop bodies and you; grass goes where you dig.

**Speed** (RTX 3050, 1600 x 900): beach 83 to 89 fps (was 64 to 70), Mossbrook 64 fps (first version 34 without trees).
- Tiles of 8 x 8 cells sleep when nothing happens there (`tiles.comp`, `asleep`, `wake` in `common.glsl`). Anything that changes the ground from outside a moving body must call `wake`.
- Foam and splashes run every second step. Rocks that lie still are solved every second step. Bodies, foam and sand run side by side.
- Open water is shaded two pixels at a time on cards that can (`surfcoarse.vert`).

**Waves**: they come in sets; breakers let light through; mist at the crests; clearer water with light shafts below the surface.

**Tests**: `--beach-shot` (everything on the beach), `--beach-shot ground` (clumps and buckets only), `--beach-shot moss [ground]` (Mossbrook, `docs/mossbrook.txt`), `--beach-shot surf` (waves). All other flags were run after these changes and report no failure. Not checked: the sounds by ear, and play with a real mouse and keyboard.

## State on 2026-12-16: The Planet (map 2)
Third card on the menu. A whole globe of 120 km radius on the beach engine: walk on it, dig in it, swim, fly up to space and land anywhere. It replaces the OpenGL globe prototype, whose terrain was a placeholder; that code was never installed here.

**How it works**
- One set of formulas gives ground, materials, ocean, woods and air from a grain of sand to the view from space: `shaders/planet.glsl`, `shaders/planetground.glsl`, `shaders/planetfar.glsl`. `planet.h` has the same ground and woods in double precision for the processor. Change both sides together, or you walk above or below what you see.
- Near you everything is measured on a flat local map ("chart") of about 1.2 km that touches the globe; there are fixed charts, so dug ground is found again cell for cell. What you carry comes along when the chart changes.
- The simulated area is the same 38 x 38 m of water and ground as on the beach. It follows you in steps of 3.2 m and its grid wraps round, so nothing is copied. It closes above 45 m of height and opens again below 32 m. Along its edge the water is held to the ocean formula.
- Ground you change is handed back by the GPU when it leaves the area (`page.comp`) and saved in `saves/planet_3_5f3759df.bin` (the number goes up when the formulas of the land change, because old changes would no longer fit) when you go to the menu or close the map. Tests never touch that file.
- Trees stand on a grid fixed to the globe (`planet::Wood`), so they never move. They throw shadows from a map worked out a few rows a frame (`tree.comp`, k = 6). Trunks stop you but not yet rocks and other bodies.
- The mesh of rings gets its heights from `rings.comp`. Rings thinner than a pixel cost far more than anything else, so their number falls with height.

**Keys**: as on the beach, and Space jumps and, pressed again in the air, takes off, the wheel sets the flight speed, K goes to the next weather, Q and E roll in space, F flies or lands, WASD flies where you look, Space and Ctrl go up and down, Shift is three times faster. Speed grows with height.

**Test**: `--beach-shot planet` (pictures and tools) or `--beach-shot planet tools`; report in `docs/planet.txt`, pictures `docs/planet_*.png`.

**Known limits**: what you leave lying more than 19 m away stands still until you come back, and landing more than 150 m from your tools lays out a new set beside you. Loose objects are not saved. Far shore foam is a formula and can differ from the simulated foam by some decimetres where the two meet.

Backup from before this change: `backups/2026-12-16_before_planet`.

## State on 2026-12-16, evening: the planet is the one map
The menu has one card, The Planet. Day at the Beach and Mossbrook are off the menu; the planet uses their code, and the tests still open them.

**New on the planet**
- **Sand on rocks** (`cover.comp`): a clump you drop crumbles on the way down and bursts into grains and dust. What lands on a boulder lies there as a layer of its own (`TP`: thickness, dirt, gravel, moss), slides off steep sides and piles up at the foot. Water washes it off. Nothing is lost: what leaves the rock is added to the ground.
- **Boulders** (`body.comp` k = 5, 6, 7; `bodies.glsl` `crag()`): 512 slots. 0-127 have physics, the rest stand outside the simulated area and are only drawn. Boulders over 700 kg stay put until you dig them out, and you cannot walk through them.
- **Land**: coves (octave 22), dunes behind the beaches with beach grass, fields with grass and flowers, palms in groves, far fewer rivers and trees. `planet.h` `height()` and `planetground.glsl` `earthAt()` must stay the same; so must `Wood::density` and `woodsAt`.
- **Waterfalls** (`findFall`, `fallShape`): about one local map in twenty has one, at a river or from a headland into the sea. The water is simulated only within 75 m of you; from farther off it is a drawn strip. The cliff and the pool are bedrock and cannot be dug.
- **Picture quality** (key U, also in the editor; `upscale.comp`): Full, Quality, Balanced, Fast. The scene is drawn small and put together sharp from several frames. Physics does not change with it.
- The palms (kinds 24 and 25) were built by `tools/bake_trees.py` at this point; since 2026-12-19 the shaders grow them, see the last status.

**Fixed**: ground changed in the wrong place at negative chart positions (GLSL `%` of a negative number is undefined; see `ring()`), bushes, ferns and flowers never drawn on the planet.

**Tests** (`--beach-shot` and then): `planet tools`, `planet`, `rocks`, `falls`, `scenery`, `picture`, `loop planet` (also `loop sea`, `loop moss`), `trailer`. Each writes `docs/<name>.txt` and pictures. `docs/error.txt` exists only after an error.

Backup from before this change: `backups/2026-12-16_before_planet_only`.

## Props and sky (2026-12-16)

- Bucket, cup, stick and crate are Meshy models, cut down by `tools/bake_mesh.py` to `assets/beach/*.prop`. Physics still uses the simple shapes in `bodies.glsl`; only the drawing changed. Without a `.prop` file the old drawn shape comes back. A new prop needs a place in `propOf()` and in the name list in `beach.h`.
- Clouds have a body when you look from below 700 m (`sky.comp` k = 5, a sixteenth of the sky per frame). Higher up they fade to the flat ones, which are also what you see from space. Their shade on the land comes from a map made every frame (k = 4, `cloudLight()`).
- `mist()` in `view.glsl`: low haze, thickest while the sun is low.
- `upscale.comp` k = 2 works out ambient occlusion, rays of light and mirror images of the land in water and wet sand, at a quarter of the scene's pixels. It only sees what is on the screen.
- At night `Globals.sun` is the moon and `Globals.day` the real sun. Anything about the sky must use `day`, anything lit must use `sun`.
- Test: `--beach-shot look` writes `docs/look.txt` and pictures.

## Settings, mountains, clouds and the showcase (2026-12-16)

- `native/beach/settings.h` lists every setting of the Esc menu with its range and its value at each level (Potato, Low, Medium, High, Ultra, Max). Add a row there and read it through `set_`; the shaders get it in `Globals.opt`. Saved in `saves/settings.txt`.
- Upscalers: temporal (the FSR 2 kind), single frame (the FSR 1 kind) and plain. Render scale 25 to 200 %. There is no DLSS: that needs NVIDIA's own library.
- Mountains: `planet.h` and `planetground.glsl` have the same sums and must stay the same. Mesh rings and the view step use the height over the ground, not over the sea.
- `earthAt()` leaves its noise in `eO`, `eF`, so `strataAt()` and `woodsHere()` must be called right after it for the same place.
- The far, cheap shading takes over at 100 to 190 m, or where a pixel is wider than 7 to 13 cm. This is what keeps flying fast.
- Clouds near you: `cloud.glsl` and `upscale.comp` k = 3. Delete menu: drag a cloud, or use Pull on sand.
- H is a blast. While holding a lump, Alt frees the mouse to stretch it. The Showcase page in the Esc menu builds towers, walls, rains of rocks and the giant wave.
- 224 bodies (`NB` in the shaders, `BODIES` in `beach.h`) and 65536 grains in the air.
- Tests: `--beach-shot menu`, `menu cost` (card time per pass), `peaks`, `force`.

## NVIDIA DLSS (2026-12-16)

The Picture page of the Esc menu has a fourth upscaler, NVIDIA DLSS. `native/beach/dlss.h` starts it and runs it; the files from NVIDIA are in `native/dlss` and `build.bat` copies `nvngx_dlss.dll` next to the program. Without that file, or on a card from another maker, the menu says why and the engine's own upscaler is used.

- `upscale.comp` with k = 4 makes the two pictures DLSS reads: the scene with its dim places and mirrors, and how far each point moved (from where the camera was; things that move by themselves are not in it).
- DLSS writes into the history picture; the sharpening, clouds and rays after it are the same as before. Native size is DLAA.
- It costs 1 to 2 ms more than the engine's own upscaler on an RTX 3050. It is nearer to the full picture at the shore at 33 to 77 % and at 33 % on land, and a little further from it in the other cases. The engine's own stays the default.
- Test: `--beach-shot menu dlss`, and `menu dlss things` for dust, crates and spray.
- NVIDIA's licence (`native/dlss/LICENSE.txt`): the program has to credit NVIDIA, the credit is on the Picture page. NVIDIA has to be told before any commercial release: https://developer.nvidia.com/sw-notification. The DLL may only be passed on as part of the program.

## Frame rate: two queues and less work per frame (2026-12-18)

The beach engine draws 12 to 27 % more frames than before (RTX 3050, 1600 x 900, High: 76 to 96 fps on the beach, 65 to 72 facing the sea; Potato 144 to 181). Most of it comes from the rules below, so keep to them when you add a pass or a power.

**A frame is now two command buffers** (`Beach::record` in `beach.h`, `begin`/`end` in `vk.h`)
- The simulation is recorded into `vk->sim()`: on a card with a compute-only queue family it runs on that queue, beside the drawing of the frame before. The drawing is recorded into the buffer passed to `record` and waits for its own frame's simulation through a timeline semaphore. Nothing makes the next simulation wait for the drawing.
- At the end of the simulation the bodies and their map of the ground (`B`, `MT`, `MB`, `BSH`) are copied to `Bv`, `MTv`, `MBv`, `BSHv`, and on the planet the tree table goes to `WOODv`. Passes recorded after `viewing = true` get `globalsV`, which points at those copies.
- **A buffer that the simulation clears or builds again and the drawing reads needs a copy of its own in the same way**, or the drawing shows it half built. Buffers whose values are written whole, cell by cell (`U`, `S`, `F`, `DS`, `DW`, `PT`, `SHD`), are read live; the picture can then be up to half a step newer for the water than for the bodies.
- Passes that only serve the picture run on the drawing side: body culling (`body` k = 3), grass, bushes, trees and `rings`. They write `DRW`, `TDR`, `INST` and `TSH`. **No simulation pass may read those**: they are being written while it runs.
- One queue is used when passes are timed one by one (`profile`), when `Beach::old` has bit 32, and when `ATOMICS_SERIAL=1` is set. Cards without a spare queue fall back to one queue by themselves.
- `ctx.ms[]` has the simulation's stamps first, then the drawing's. `ctx.gpuMs()` is how long a frame keeps the card busy (the longer of the two queues); auto scale reads it.

**Work skipped when nothing changed**
- `mapBodies`, `power` k = 4, `derive` and `sound` run only on frames with a step, a camera move or a hand on things (`touched` in `record`). **A new power or tool that changes the ground or the bodies on a frame without a step must set one of the flags in `touched`**, or what it did is not seen until the next step.
- The sky is worked out a quarter of the rows a frame (`sky.comp` k = 6 to 9). Set `skyAll = 4` when it has to be redone whole (the sun table or the view jumped).
- The ground's own shadow is kept per cell in `SHD` (`shadow.comp`), a quarter of the rows a frame, all of it when the area moves or `shadeAll` is set. `sunVisibleOn(..., true)` in `shade.glsl` reads it for the ground near you; everything else still marches.
- The land mesh merges far rings and cuts corners where a strip is thinner than half a pixel (`ringOf`, `across`, `segOf` in `rings.glsl`).
- Sun rays in `upscale.comp` are worked out only when the sun is in front and you are below 1500 m.
- The `Beach::old` bits bring back the old way for a same-run comparison: 1 sky, 2 passes, 4 mesh, 8 shadow, 16 rays, 32 one queue.

**Settings**: target frame rate and cap go up to 500. Auto scale goes down to 77 % with the single-frame and plain upscalers, and to 50 % with the temporal one and DLSS.

**Tests**
- `--beach-shot speed` writes `docs/speed.txt` and `native/bin/speed_shots/*.png`: every preset, the upscalers, the land mesh, and an A/B of each change above on the same run. The card is shared with other programs, so only the A/B lines of one run can be compared; single numbers swing by up to 30 %.
- `--beach-shot powers` checks every power (24 checks, `docs/powers.txt`, `docs/powers_*.png`); `powers cut` and other words after it run one part only. Passed on 2026-12-18 with two queues, as did `loop` (6) and `planet` (13).
- **Give the words after `--beach-shot` as separate arguments, never in quotes.** A quoted `"powers cut"` matches no test: the program runs nothing and the old report stays, so check the report's time.
- Vulkan's validation layer (in the Vulkan SDK) can be switched on without changing code: set `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` and `VK_KHRONOS_VALIDATION_LOG_FILENAME=<file>`. It reported no errors on the speed and powers tests. Under it the game is far slower, and one check of the powers test (picking up a hammer piece) failed once.

The full `build.bat` was run afterwards on 2026-12-18, and `powers`, `planet tools` and `weather moon` passed on that build.

Pieces of a broken rock start inside each other, and the push that parts them used to break them again: one rock became 88 pieces. A piece now cannot break before the time in `RK[id * 12 + 7].w` (0.6 s after it was made, `shatter` in `power.comp`).

## Status (2026-12-19): towards a world without assets

The owner's reference is Olivier St-Laurent's engine (C++, Vulkan, GLSL, no files loaded). Anything loaded from a file may be deleted once a version made by code looks better. Order: palms, chopping them, fire, beach plants and litter, props and splash sounds. Branching gullies and rock formations come after that.

- **Palms** are grown in the shaders. `palm.glsl` has the shape: `palmOf` (measures from the plant's random numbers), `palmAxis` and `palmThick` (the trunk, a line with a thickness), `palmLeaf`, `leafRib` and `leaflet`, `palmShadow` (trunk and leaves on the ground). `palmCorner` in `tree.vert` draws it, `palmlook.glsl` colours it. Within 17 m every leaflet is geometry; further off each side of a leaf is a sheet whose gaps are worked out per pixel. Chopping cuts the same trunk line.
- **Loose rocks** are limestone with holes, sandstone in beds or basalt (`stoneOf` in `bodies.glsl`). `crag` gives the shape, `bodyLit` the surface. Collisions still use the plain convex shape. Pieces of a broken rock keep its kind (`sameStone`).
- `trees.bin` no longer holds palms (72 meshes). An older build runs with this file but draws no palms.
- `--beach-shot terrain palm [trees|stones] [before]` takes the pictures, `docs/palm_*.png`.

## Status (2026-12-19, night): climates, plants from code, snow and ice

- **Climates**: `climeOf` in `planetground.glsl` and `clime` in `planet.h` (the same sums) give desert, jungle, cherry hills and cold land, 0 to 1 each, from latitude and two broad noises; all 0 is green fields. The deserts have tablelands, canyons, dunes and oases, wet land has creeks. `PL.clime` is the climate where you are, `eClime` the one `earthAt` looked at last.
- **Plants**: `broad.glsl` grows cherry (26), maple, broadleaf, jungle giant, birch, bush, fir, bamboo, cactus and the icy ledge (35). `broadCorner` in `tree.vert` draws them, `broadlook.glsl` colours them. A felled palm is its kind + 40 in the table of trees.
- **Ice** is part of the land formula: where the cold land lies lower than the sea, the ground is `ICE` (6 cm) over the sea, and `eIce` says how deep the water under it was. So everything walks, slides and lies on it without special cases. `iceCell` knows a cell of it by its first height. A cell cut lower than 10 cm under the sea becomes a hole, `water.comp` fills it, and `sand.comp` freezes it over again from the edge.
- **Snow** is the loose ground of the cold land: it sticks, packs under weight and feet, and falling snow fills the dents. `ice.glsl` has the look of both.
- **Icicles** hang on the trees of the cold land and on steep rock. They are worked out in the vertex shader alone: they grow, snap, fall and break by the clock, and `PL.knock` (the last blast) shakes them down. Nothing collides with them.
- The world file is now `saves/planet_5_...`, since the land has another shape; it keeps chopped palms too. The older files are left alone.
- `bin/shaders.cache` keeps what the driver made of the shaders. The first start after a shader change takes minutes, the others seconds. It can be deleted at any time.
- `trees.bin` is still needed: Mossbrook's trees, and ferns, seedlings and meadow flowers everywhere.
- Checks: `--beach-shot terrain clime [cherry jungle dunes oasis canyon fields cold creek icelake ledge]`, `terrain chop`, `terrain grass`.

## Status (2026-12-20): fire, ice that breaks, floating balls, the moon, driftwood and fields

- **Fire** is worked out, nothing is loaded. `fire.comp` burns the ground on the grid of the window (heat and how much is burnt, two half floats per cell in `FIR`), loose wood (`RK[8]` to `RK[10]` of a body: heat, burnt, seconds it lasts, how far the flames have got, where it caught) and finds trees that catch. It also fills the list of flames and smoke (`flame.vert`, `flame.frag`, drawn indirectly) and gathers them into six lights (`ST[26]` to `ST[31]`, read by `fireLit` in `shade.glsl`).
- **Standing trees** burn in the program (`burn` in `powers.inc`), because only it knows them outside the window: `Wood::burns`, sent to the card as `PL.burn`, saved in the world file as section `BURN`. Fire jumps to trees near by, rain and water put it out, a burnt palm falls.
- **The laser** sets fire to grass, wood and trees. The power **Campfire** lays stones and five pieces of wood that burn for about five minutes.
- **Ice breaks**: `icecrack.glsl` divides the ice round a blow into shards by rays and straight ring cracks, from a seed. The same sums draw the cracks (`blowCracks` in `ice.glsl`), cut the hole (`sand.comp`) and make the slabs (`slabs` in `power.comp`), so the pieces fit the hole. The program keeps the blows (`iceBlow` in `powers.inc`, energy in joule): under 300 J cracks, above it a hole. Hammer, axe, blasts, the laser, falling bodies (`ST[256]`) and jumping cause blows.
- A slab is a body of type ROCK with `RK[4].w == ICE_MARK`: 880 kg per cubic metre, so it floats, and it breaks when hit.
- **Floating balls**: `clod` and `neck` in `bodies.glsl` give the shape, `moonOf` the drops and crumbs that go round it. Lumps are worked out in metres, so they do not stretch with the ball.
- The state the card hands back (`stateAt`) has 512 places now.
- **The moon** (`moonAt` in `planetground.glsl`, the same sums in `planet.h`) has 14 great craters at fixed places (`GREATS`): flat floors, walls in steps, a peak. The first seven threw bright streaks over the land (`eRay`). Dark plains differ in colour, and dust shines the way moon dust does (`dustShine`): bright with the sun behind you, as bright at the edge of a full moon as in the middle. The night side is lit by the planet.
- **The moon or the planet blown up** is drawn by `shaders/doom.glsl`, worked out from the seconds since: cracks run over it, then a ball of fire, a ring of gas, streaks of melt, 22 pieces with crust, mantle and melt inside, a glowing core, and later a ring of rubble.
- Check: `--beach-shot terrain moon [far near bang earth]`.
- Checks: `--beach-shot terrain fire [camp field palm_ fir_]`, `terrain ice x`, `terrain blobs`.
- **Driftwood, hedges, bales and beach litter** are kinds 36 to 39 of the table of plants; `field.glsl` gives their shape and `fieldlook.glsl` their look. The table packs the direction a thing lies in and its size into the fraction of the fourth number (`Wood::table`, `woodAt`).
- **Driftwood** (36) is a LOG that sleeps: the same trunk as a palm's (`logCorner` in `palm.glsl`), with its own thickness and skin (`Palm::drift`, size + 10 in `RK[1].w`). The first blow of the axe, the laser, a blast, a hand or a step against it makes it a body (`touchDrift` in `powers.inc`, `wakeDrift` in `power.comp`, deed 12); `Wood::cuts` remembers that it is gone. From then on `chop()` cuts it anywhere, it floats and it burns.
- **Farmland** lies 10 to 70 m up on gentle green land without woods (`farm` in `planet.h`, `farmOf` in `planetground.glsl`: change both). A plot is 12 by 16 squares of the table of trees. Wheat, lavender, young green, ploughed soil or stubble with bales; hedges stand on the edges, with a gap to get in. The crops are the blades of the grass, sown in rows by `tree.comp`; far off `cropAlb` gives their colour.
- Check: `--beach-shot terrain drift [beach] [fields]`.

## Recording (2026-12-20, evening)

Esc menu, page Record, or F9. `native/beach/recorder.h` films what is played: every picture moves the world on by exactly one frame of the film, however
long it takes to draw, so the game runs slower and the film never stutters (24 to 120 frames a second, up to 4K, with sound). "Beyond Max" sets everything
that is accuracy or distance to the end of its slider for the film only (`Settings::beyond`). ffmpeg does the encoding and has to be installed or lie beside
the program. The box "Save to" chooses the folder; it is remembered in `saves/recordings.txt`. `--beach-shot terrain record` films twice and checks the files
with ffprobe. The scene is never drawn at 3840 x 2160 exactly: the driver hangs there (`vk::Context::choose`).

## Status (2026-12-20, later): forests, moss, relief, less repeated work

- **Forests** cover nearly half of the mild land (`woodsFrom` in `planetground.glsl`, `Wood::density` in `planet.h`: the same sums); farming country is about 4 % of it, in a few broad valleys (`rural`). Oak, fir and birch stands, ferns under them, leaves and moss on the ground.
- **Relief** (`relief.glsl`): `RELIEF` follows the view into a height written as an expression, `RELIEFSUN` follows the sun out of it. Bark, driftwood and moss (`moss.glsl`) use both; fallen leaves are six layers that slide past each other. It costs only where it can be seen: the number of steps is fixed and the caller fades it out with distance.
- **Plants are drawn twice**: `treecover.frag` lays down depth and does the cutting out, `tree.frag` colours only what is left in front (depth equal). `gl_Position` is `invariant` for that.
- **Shared corners**: plants are drawn with an index list that `tree.comp` (k = 9) writes once after the draw commands in `TDR`. A plant with another grid of corners needs its place in `sharedCorner` and `listSize` (`broad.glsl`); one with more than 131072 corners needs a larger `EVERY`.
- **The land's answers are kept** (`landstore.glsl`): climate, forest, slope and nearness to water, in half-metre cells round you, filled by `lit.comp` (k = 5). `surface.frag` sets `eFine = false` on dry ground in the window, and `earthHere` then reads the grid. Rock, ice and everything near the sea call `earthFine`, the formula itself. Something new that needs `eF`, `eHere.y` or the ice must do so too.
- **Loading**: Windows took the window for dead while the shaders were made, and closed the game. The main thread now answers Windows and draws how far it is, and what is ready is saved every half minute.
- **Memory**: `--beach-shot terrain memory` plays the same round 24 times (travel, blasts, window sizes, pictures). Nothing grows. `Context::held` is the graphics memory in use.
- `--beach-shot terrain forest`: shares, pictures and times; `forest quick`: two places at every picture size.

What holds the code back, most important first: the land's formulas exist twice, in C++ and GLSL, and are kept the same by hand; source lines of a thousand characters and more, which make every change risky; minutes of shader building after each change, because every shader includes nearly everything; `assets/beach/trees.bin` (243 MB) is loaded for a few plants not yet grown by code; the older OpenGL engine is still built but cannot be reached from the menu.
