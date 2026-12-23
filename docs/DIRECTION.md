# Engine direction

A whole planet, drawn and simulated by its own Vulkan engine, near photo realism, made by code and not by loaded files. The planet is the only map.

## Where things are

- `native/src`: the window and the start menu (`main.cpp`), OpenGL for it (`glload`), the menu itself (`start_menu.h`), what its What's new page says (`whats_new.h`: add a block for every version), the pictures behind it (`menu_shots.h`), the title made of sand (`title_sand.h`), the widgets both menus use (`ui.h`), the shader pack page (`shader_pack.h`), where the game may write (`data_dir.h`).
- `native/beach`: the engine. `game.h` is `struct Game`, everything known while the game runs; its large functions are in one file per topic (`frame.inc`, `moving.inc`, `hands.inc`, `space.inc`, `weather.inc`, `clouds.inc`, `shows.inc`, `menu.inc`, `panels.inc`, `editor.inc`, `charts.inc`, `dive.inc`); `beachmap.cpp` starts it, runs it and includes them all as one translation unit; `beach.h` buffers and passes; `vk.h` Vulkan; `planet.h` the land in double precision for the processor; `powers.inc` the powers; `settings.h`, `recorder.h`, `sound.h` and `synth.h` (every sound, as formulas), `dive.h` (the dive to the Planck length), `dlss.h`; `shaders/` everything the card does. Files named `*_test.inc` are the checks.
- There is no folder of assets. The game loads no model, picture or recording; everything is made in code.
- The maps before the planet (Day at the Beach, Mossbrook, the procedural world, the sandbox, the range and the village) and the OpenGL engine were deleted on 2026-12-20. Git has them up to 910f768.

## Rules we hold to

- No hitching: what takes long is spread over frames or done beside them.
- Work is only left out where nobody can see the difference.
- Every litre of ground and water is accounted for; the checks weigh it.
- Checks: `AtomicsVoxelEngine.exe --beach-shot <name>` writes `docs/<name>.txt` and pictures. The names are in `runTests` in `main.cpp`. Run one at a time.

## The ground and the hands

- The ground is made of sand, dirt, gravel and moss in any mix (buffer `M`, per cell).
- Hold LMB: a clump of ground or a ball of water comes out and floats in front of you. Let go to drop it, RMB to throw it. The wheel sets its size.
- 1 to 5 choose sand, dirt, gravel, moss or water; RMB piles it up. What you drop in a bucket or cup stays in, up to what fits.
- Tiles of 8 x 8 cells sleep when nothing happens there (`tiles.comp`, `asleep`, `wake` in `common.glsl`). Anything that changes the ground from outside a moving body must call `wake`.
- Foam and splashes run every second step. Rocks that lie still are solved every second step. Open water is shaded two pixels at a time on cards that can (`surfcoarse.vert`).
- Ferns, seedlings, clover, flowers and dead leaves: `shaders/small.glsl` says how each leaf bends, `shaders/smalllook.glsl` cuts out its outline and colours it.

## State on 2026-12-16: the planet
A whole globe of 120 km radius: walk on it, dig in it, swim, fly up to space and land anywhere.

**How it works**
- One set of formulas gives ground, materials, ocean, woods and air from a grain of sand to the view from space: `shaders/planet.glsl`, `shaders/planetground.glsl`, `shaders/planetfar.glsl`. `planet.h` has the same ground and woods in double precision for the processor. Change both sides together, or you walk above or below what you see.
- Near you everything is measured on a flat local map ("chart") of about 1.2 km that touches the globe; there are fixed charts, so dug ground is found again cell for cell. What you carry comes along when the chart changes.
- The simulated area is 38 x 38 m of water and ground (a setting makes it larger). It follows you in steps of 3.2 m and its grid wraps round, so nothing is copied. It closes above 45 m of height and opens again below 32 m. Along its edge the water is held to the ocean formula.
- Ground you change is handed back by the GPU when it leaves the area (`page.comp`) and saved in `saves/planet_5_5f3759df.bin` (the number goes up when the formulas of the land change, because old changes would no longer fit) when you go to the menu or close the map. Tests never touch that file.
- Trees stand on a grid fixed to the globe (`planet::Wood`), so they never move. They throw shadows from a map worked out a few rows a frame (`tree.comp`, k = 6). Trunks stop you and everything that rolls or flies.
- The mesh of rings gets its heights from `rings.comp`. Rings thinner than a pixel cost far more than anything else, so their number falls with height.

**Keys**: Space jumps and, pressed again in the air, takes off, the wheel sets the flight speed, K goes to the next weather, Q and E roll in space, F flies or lands, WASD flies where you look, Space and Ctrl go up and down, Shift is three times faster. Speed grows with height.

**Test**: `--beach-shot planet` (pictures and tools) or `--beach-shot planet tools`; report in `docs/planet.txt`, pictures `docs/planet_*.png`.

**Known limits**: what you leave lying more than 19 m away stands still until you come back, and landing more than 150 m from your tools lays out a new set beside you. Loose objects are not saved. Far shore foam is a formula and can differ from the simulated foam by some decimetres where the two meet.

## State on 2026-12-16, evening
- **Sand on rocks** (`cover.comp`): a clump you drop crumbles on the way down and bursts into grains and dust. What lands on a boulder lies there as a layer of its own (`TP`: thickness, dirt, gravel, moss), slides off steep sides and piles up at the foot. Water washes it off. Nothing is lost: what leaves the rock is added to the ground.
- **Boulders** (`body.comp` k = 5, 6, 7; `bodies.glsl` `crag()`): 512 slots. 0-127 have physics, the rest stand outside the simulated area and are only drawn. Boulders over 700 kg stay put until you dig them out, and you cannot walk through them.
- **Land**: coves (octave 22), dunes behind the beaches with beach grass, fields with grass and flowers, palms in groves, far fewer rivers and trees. `planet.h` `height()` and `planetground.glsl` `earthAt()` must stay the same; so must `Wood::density` and `woodsAt`.
- **Waterfalls** (`findFall`, `fallShape`): about one local map in twenty has one, at a river or from a headland into the sea. The water is simulated only within 75 m of you; from farther off it is a drawn strip. The cliff and the pool are bedrock and cannot be dug.
- **Picture quality** (key U, also in the editor; `upscale.comp`): Full, Quality, Balanced, Fast. The scene is drawn small and put together sharp from several frames. Physics does not change with it.

**Fixed**: ground changed in the wrong place at negative chart positions (GLSL `%` of a negative number is undefined; see `ring()`), bushes, ferns and flowers never drawn on the planet.

**Tests** (`--beach-shot` and then): `planet tools`, `planet`, `rocks`, `falls`, `scenery`, `picture`, `loop`, `trailer`. Each writes `docs/<name>.txt` and pictures. `docs/error.txt` exists only after an error.

## Props and sky (2026-12-16)

- Bucket, cup, stick, crate, shovel and can are code: their shapes in `shaders/things.glsl`, what they are made of in `shaders/thinglook.glsl`. Physics uses the simple shapes in `bodies.glsl`. `--beach-shot terrain things` pictures them all.
- The dive (`dive.h`, `dive.inc`, `shaders/dive.frag`): point at anything and shrink into it, in voxels that are always a power of two times the Planck length, down to one. No voxel is stored; each is a formula, asked only where a ray passes. The world stands still meanwhile. From the nucleus down it is a picture, not physics, and the words on screen say so.
- Clouds have a body when you look from below 700 m (`sky.comp` k = 5, a sixteenth of the sky per frame). Higher up they fade to the flat ones, which are also what you see from space. Their shade on the land comes from a map made every frame (k = 4, `cloudLight()`).
- `mist()` in `view.glsl`: low haze, thickest while the sun is low.
- `upscale.comp` k = 2 works out ambient occlusion, rays of light and mirror images of the land in water and wet sand, at a quarter of the scene's pixels. It only sees what is on the screen.
- At night `Globals.sun` is the moon and `Globals.day` the real sun. Anything about the sky must use `day`, anything lit must use `sun`.
- Test: `--beach-shot look` writes `docs/look.txt` and pictures.

## Settings, mountains, clouds and the showcase (2026-12-16)

- `native/beach/settings.h` lists every setting of the Esc menu with its range and its value at each level (Potato, Low, Medium, High, Ultra, Max). Add a row there and read it through `set_`; the shaders get it in `Globals.opt`. Saved in `saves/settings.txt`.
- Upscalers: temporal (the FSR 2 kind), single frame (the FSR 1 kind) and plain. Render scale 25 to 200 %. DLSS: see the next section.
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
- `--beach-shot terrain palm [trees|stones] [before]` takes the pictures, `docs/palm_*.png`.

## Status (2026-12-19, night): climates, plants from code, snow and ice

- **Climates**: `climeOf` in `planetground.glsl` and `clime` in `planet.h` (the same sums) give desert, jungle, cherry hills and cold land, 0 to 1 each, from latitude and two broad noises; all 0 is green fields. The deserts have tablelands, canyons, dunes and oases, wet land has creeks. `PL.clime` is the climate where you are, `eClime` the one `earthAt` looked at last.
- **Plants**: `broad.glsl` grows cherry (26), maple, broadleaf, jungle giant, birch, bush, fir, bamboo, cactus and the icy ledge (35). `broadCorner` in `tree.vert` draws them, `broadlook.glsl` colours them. A felled palm is its kind + 40 in the table of trees.
- **Ice** is part of the land formula: where the cold land lies lower than the sea, the ground is `ICE` (6 cm) over the sea, and `eIce` says how deep the water under it was. So everything walks, slides and lies on it without special cases. `iceCell` knows a cell of it by its first height. A cell cut lower than 10 cm under the sea becomes a hole, `water.comp` fills it, and `sand.comp` freezes it over again from the edge.
- **Snow** is the loose ground of the cold land: it sticks, packs under weight and feet, and falling snow fills the dents. `ice.glsl` has the look of both.
- **Icicles** hang on the trees of the cold land and on steep rock. They are worked out in the vertex shader alone: they grow, snap, fall and break by the clock, and `PL.knock` (the last blast) shakes them down. Nothing collides with them.
- The world file is now `saves/planet_5_...`, since the land has another shape; it keeps chopped palms too. The older files are left alone.
- `bin/shaders.cache` keeps what the driver made of the shaders. The first start after a shader change takes minutes, the others seconds. It can be deleted at any time.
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

- **Forests** cover nearly half of the mild land (`woodsFrom` in `planetground.glsl`, `Wood::density` in `planet.h`: the same sums); farmland is about a quarter of a percent of it, in a few broad valleys (`rural`). Oak, fir and birch stands, ferns under them, leaves and moss on the ground.
- **Relief** (`relief.glsl`): `RELIEF` follows the view into a height written as an expression, `RELIEFSUN` follows the sun out of it. Bark, driftwood and moss (`moss.glsl`) use both; fallen leaves are six layers that slide past each other. It costs only where it can be seen: the number of steps is fixed and the caller fades it out with distance.
- **Plants are drawn twice**: `treecover.frag` lays down depth and does the cutting out, `tree.frag` colours only what is left in front (depth equal). `gl_Position` is `invariant` for that.
- **Shared corners**: plants are drawn with an index list that `tree.comp` (k = 9) writes once after the draw commands in `TDR`. A plant with another grid of corners needs its place in `sharedCorner` and `listSize` (`broad.glsl`); one with more than 131072 corners needs a larger `EVERY`.
- **The land's answers are kept** (`landstore.glsl`): climate, forest, slope and nearness to water, in half-metre cells round you, filled by `lit.comp` (k = 5). `surface.frag` sets `eFine = false` on dry ground in the window, and `earthHere` then reads the grid. `landFor` in `surface.frag` decides which pixels need the formula itself: rock, ice, the edge of the window and the view from afar. Something new that needs `eF`, `eHere.y` or the ice must be added there. Asking the formula for one more kind of pixel costs up to 4 ms a frame.
- **Loading**: Windows took the window for dead while the shaders were made, and closed the game. The main thread now answers Windows and draws how far it is, and what is ready is saved every half minute.
- **Memory**: `--beach-shot terrain memory` plays the same round 24 times (travel, blasts, window sizes, pictures). Nothing grows. `Context::held` is the graphics memory in use.
- `--beach-shot terrain forest`: shares, pictures and times; `forest quick`: two places at every picture size.

What holds the code back, most important first: the land's formulas exist twice, in C++ and GLSL, and are kept the same by hand; source lines of a thousand characters and more, which make every change risky; minutes of shader building after each change, because every shader includes nearly everything and is compiled anew by the driver.

## Choosing the quality by itself (2026-12-20)

`native/beach/scan.h`. At every start the game reads the graphics card, its memory, the processor and the memory of the PC. A PC it does not know gets a guessed level; then the real frames are timed and the highest level that holds 60 frames a second is taken. `saves/system.txt` keeps the result, and the next start times it again.

- It asks Vulkan only and treats NVIDIA, AMD and Intel alike. It has been run on an RTX 3050 only; the other cards in `--beach-shot terrain scan` are worked out from that card's times.
- The table `COST` says what each level costs against Potato. When a level or the cost of a pass changes, run `--beach-shot terrain scan` and put the new numbers in.
- Settings the player made are never touched: changing any of them in the menu switches the choice off, and so does a settings file from before it was there.
- The recorder tries the encoder of the card's own maker first (NVENC, AMF, Quick Sync), then the others, then the processor. AMF and Quick Sync have not been tried on a real card.
- Open: on the RTX 3050 the levels cost about twice what `docs/speed.txt` says (High on the beach 24 ms against 12.7 ms). Why has not been looked into.

## The film tour (2026-12-20)

`--beach-shot tour` films 29 scenes with everything past Max in 4K at 60 frames a second (about two hours on an RTX 3050); numbers after it film only those scenes, `draft` makes quick small ones. `tools/tour_join.py` puts them together. The scenes are in `native/beach/tour.inc`.

## Status (2026-12-22): early start, breeds, props, a table of noise

- **Early start** (`vk_builder.h`, `Beach::makePipelines`): pipelines are NEEDED or LATER. The game runs as soon as the NEEDED ones are there; the rest are made on threads of low priority while you play. Until then `surffar.frag` draws all the land and `bodyplain.frag` the bodies, and plants and props are left out. First start on an RTX 3050 with an empty cache: 40 s until you can play and 101 s for everything, where it used to be about 23 minutes. `--beach-shot terrain begin` times it.
- **One copy of every long function.** The driver pastes a function in wherever it is called, and its time grows with the length of what comes out. A shader that asks for the land in many places defines `LAND(p)` empty before its includes and calls `earthHere` once itself (`view.glsl`); `LAYERS(p)` in `common.glsl` is the same for the layers of the ground.
- **The order of passes** is in `beach_frame.h`: `record` is the table of contents and each stage is a function.
- **Breeds of trees** (`breedOf` in `tree.glsl`): the table says which breed of its kind a tree is, `Wood::breed` in `planet.h` which one grows where. Shapes are in `broad.glsl`, leaves, bark and colours in `broadlook.glsl`. A new breed needs a case in each. `--beach-shot terrain trees` pictures them all.
- **Props** (`props.glsl`): torii, stone lantern, rowing boat, well, windmill, dolmen, ruined temple, igloo, lighthouse. Each is one distance function, as in the dive, with no mesh: `prop.frag` walks a ray to it inside a box, `tree.comp` throws its shadow, `body.comp` and `interact.comp` keep bodies and you out of it. `Wood::choose` places at most one in each 250 m square. A new one needs its box, its shape and a rule in `choose`. What you point at can be one (kind 7 in `pick`, `power.comp`). `--beach-shot terrain props`.
- **Behind hills** (`horizon.glsl`): trees and props that the land hides are not drawn. It reads the heights of the land mesh, so `rings.comp` has to run before `tree.comp`. On wooded slopes a half to six sevenths of the plants fall away. `--beach-shot speed hidden` measures it.
- **Noise from a table** (`NOISE_AT` in `common.glsl`, `n3` in `bodies.glsl`): 128 x 128 x 128 cells, 16 MB, made once at the start by `tree.comp`, k = 10. It repeats after 128 cells.
- **No moon, no waves**: when the moon has been blown up the sea comes to rest within half a minute (`seaPull` in `weather.inc`) and wakes when the moon is put back.
- **Sounds of the living world** (`synth_life.h`): birds, insects, frogs, leaves, steps on each kind of ground, falling trunks. All of them are formulas.
- **Willows** stand along streams and on low wet ground (`Wood::low`), acacias in the dry edge of the woods.
- **Meadows**: in some open grass up to half of the tufts are flowers (`tree.comp`, k = 5). Poppy, cornflower, buttercup, ox-eye daisy and lupin are sorts of one plant (kind 22 in `small.glsl`); the sort is the whole part of its third number.
- **Snow** starts where the ground gives way to it (`snowHere`), and trees ask the same function, so white trees no longer stand on bare ground.
- **Gas** (`gas.glsl`, `blast.glsl`, `fx.frag`): blasts, smoke and dust are volumes. A formula says how thick the gas is at a place, a ray adds it up, and a second short ray asks how much sun gets there. What one can see through is drawn after everything else (`beginOver` in `vk_frame.h`), reads the finished depth and so ends softly at trees and ground. It also writes `veil`, how much it hides, so that contact shade and mirrors behind it do not show on it. The strongest blast lights its surroundings (`Globals::boom`, `fireLit`).
- **Depth of field** (`throughLens` in `upscale.comp`): the eye is a lens 14 mm wide that focuses on the middle of the picture. The setting is on the Look page; 0 is sharp everywhere. Near things blur half as much as in a camera.
- `--beach-shot terrain gas` takes pictures of all of this in 40 seconds.

## What the players of 1.4 asked for (2026-12-22)

- **Crash on AMD cards** (RX 6600, RX 9060 XT: "VkResult -4", the driver gives up a few seconds after the start). The likely cause is mathematics that GLSL leaves undefined: `pow` of a number below 0, even to the power of 2, and `atan(0, 0)`. NVIDIA answers with something sensible, AMD may answer NaN, and one NaN in the ground goes on into the simulation. **Never write `pow` or `atan` with two arguments in a shader**: use `raised`, `square` and `bearing` from `common.glsl`. This was not tried on an AMD card.
- **Flight recorder** (`vk_flight.h`): when the driver gives up, `saves/crash.txt` says which card and driver it was, which passes were in the command buffers and, where the card can tell, how far it had come and which addresses were wrong. While that file exists the game starts in a careful way: one queue, and the extensions that note this down, which cost about 5 ms a frame. Delete the file to go back. `ATOMICS_CRASH=1` makes a crash on purpose, `ATOMICS_CHECK=1` switches the validation layers on.
- **Buffers that only the card writes** are cleared before their first use (`gpuOnly`, `loadOnce`).
- **Waves**: `chop` in `shade.glsl` adds the wind's waves between the swell and the ripples, 14 m to 1.7 m long, in gusts, as slopes only. The swell has sharper crests and runs in groups. `--beach-shot terrain sea` takes pictures.
- **Less popping**: a plant between two levels of detail is drawn in both, and the two share the pixels (`blendOf` in `tree.glsl`, `add` in `tree.comp`).
- **Sounds** (`synth_hits.h`): breaking stone, blasts and thuds are shaped noise now, without notes. In space everything is quiet and dull.
- **The moon**: the sea answers 1.3 s after it breaks, as long as its pull would take.

## The start menu (2026-12-22)

- Play, What's new, Settings, Quit. The rows of the settings pages are in `beach/settings_rows.h`, drawn by the start menu and by the Esc menu alike.
- The start menu writes `saves/settings.txt` itself; `beachmap::enter` reads it again if the planet is already there.
- The pictures behind it were taken by the game: `--beach-shot tour still [scenes]` writes `docs/still_*.png`, `tools/menu_shots.py` turns the chosen ones into `native/menu`, and the build puts them inside the program. They are the only pictures in it.
- Going back to the start menu keeps the planet; Continue is quick. Before, each return made a second planet and lost the first one's memory.
- `--shot` pictures the menu and its pages (`docs/native_menu*.png`); `--beach-shot menu` checks the way back into the planet.

## The menus of 1.8 (2026-12-23)

- **Units, not dots.** Everything in `ui.h` is laid out in units; `scale` turns them into dots of the screen and follows the window, the Windows display scaling and the setting Menu size. `ui.mx`, `ui.my` are the mouse in units, `ui.px`, `ui.py` in dots: a click in the world needs the second. When the scale changes, the letters are drawn anew (`letters`, `raster`).
- **One page, one rail.** `pageBegin`, `tab` and `pageEnd` make the frame of the start menu's pages and of the Esc menu. What a setting does stands in `beach/settings_about.inc`, in the order of the settings, and is shown at the bottom of the page.
- **The colours** are sand, sea foam and deep water, at the top of `ui.h`. Sand marks what is chosen, or the one thing to press.
- **The pictures of the two games** in the start menu are `native/menu/sandbox.jpg` and `survival.jpg`, 900 x 600, cut from the game's own pictures.
- `--shot` photographs every page of the start menu, `--beach-shot menu pages` those of the Esc menu.

## Starting on any PC (2026-12-23)

- **When a graphics API fails** the game starts itself again with the next one (`startAnew` in `beachmap.cpp`), twice at most: the Vulkan functions are bound for good, so the same process cannot change over. Too little memory on the card (VkResult -2) is not the API's fault: the quality goes down to Potato instead.
- **A folder that cannot be written to** (Program Files): saves, shader cache and packs go to `%LOCALAPPDATA%\AtomicsPhysicsEngine` (`data_dir.h`).
- **Automatic quality** aims at 70 frames a second where one stands, so that heavier places hold 60. At Potato the 3D scale may fall further by itself.
- **Beside the program** there must be `shaderc_shared.dll`, `nvngx_dlss.dll` and Microsoft's `msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`; `build.bat` puts them there.
- Windows 10 and 11, 64 bit. Tried on Windows 10 only.

## The card that hangs, Survival and the voxel planets (2026-12-23)

- **What the crash report of an RTX 5060 Ti said** (driver 621, release 1.6, VkResult -4): only addresses of kind 4, which are places in a shader. On the RTX 3050 a wild address gives kinds 6 and 1, and an endless loop gives kind 4 alone. So a shader hung, and no memory was misused; Windows gives the card up after two seconds. The same is likely, not proven, for the AMD reports.
- **The most likely place** is `tiles.comp`: every thread of a group looked for itself whether the tile slept, and left before a `barrier()` if so. If they do not agree, the rest wait for ever. **Never `return` before a `barrier()` on something each thread has read by itself**: let one thread read it into a `shared` variable. This was repaired but not tried on a card that crashed.
- **Repaired beside it**: a `return` after every `discard` (the helpers beside a pixel go on otherwise), no loops that count in floats, the shadow of the trees 128 rows a frame from the first frame on.
- **The flight recorder lied**: `begin()` did not look at what `vkWaitForFences` returned, so the notes of the guilty frame were written over by the next one and every pass read "not begun". Now the pass is marked "WAS AT WORK".
- **After a second crash** (`lookBack` in `vk_flight.h`) the game leaves out the long shaders for land, bodies and trees (`detailed` in `beach.h`). A crash file from another build is renamed to `crash_old.txt` and no longer heeded.
- **Survival** (`survival.h`, `survival.inc`, `survival_play.inc`, `cave.h`): the same engine and shaders on a planet of 3 km radius; `Game::mode()` swaps the planet's numbers and the saves. Its things are distance functions drawn in boxes (`gear.vert`, `gear.frag`, `life.glsl`, `carve.glsl`), handed over every frame in `GEAR`. Inside a cave (`cave.frag`) nothing of the world outside is simulated or drawn. It never goes past the High preset and lowers its own render scale to hold about 66 frames a second.
- **Rime and Ember** (`vox*.glsl`, `vox.frag`, `voxfar.frag`): columns of voxels at eight levels of size, walked by a ray.
- Tests: `--beach-shot terrain survival` with `land`, `play`, `quick`, `carve`, `fish`, `sites`, `cave`, `cost`, `owner`; `--beach-shot terrain worlds` with `walk`, `fly`, `space`; `--beach-shot menu modes`.

## Vulkan, DirectX 12 and OpenGL

- The game speaks Vulkan everywhere. `native/beach/dx12.cpp` answers the same calls with DirectX 12: `vulkan-1.dll` is loaded late, and the hook at the end of that file hands out its own functions while `dx12::on` is set. A Vulkan function that the game begins to use has to be added there, else the program says so and stops.
- `tools/dx12/translate.py` turns the shaders into DXIL (shader model 6.0) when the game is built and packs them into the program. HLSL has no buffer addresses: an address becomes a place in a table of buffers, `vkGetBufferDeviceAddress` returns that place. A new kind of block reached through `pc.g` needs a table of its own there and in `makeRoot`. The table checks every access, so a read past the end of a buffer gives 0, where Vulkan on some cards loses the device.
- Specialisation constant 0 (cells of the near field) is always 768 with DirectX 12; constant 1 (eye under water) is a second copy of the shaders listed in `UNDER`.
- `native/src/graphics_api.h` chooses. `saves/graphics.txt` holds the player's choice, what Automatic has come to, and the start under way: if that is still there at the next start, the last one died, and Automatic takes the other API. `--dx12` and `--vulkan` on the command line go before all of it, in tests too.
- `Globals` and `Planet` are constant buffers with DirectX 12 (`constant()` in the translator); all other blocks are byte buffers. `tools/dx12/bounds.py` makes shaders that count accesses past the end of a buffer. Compiled pipelines are kept in `native/bin/shaders12.cache`.
- OpenGL works the same way: `native/beach/gl.cpp` with `opengl::on`, and `tools/opengl/translate.py`, which uses the first step of the DirectX one and ends in SPIR-V for OpenGL 4.6. There an address is a place in one big buffer (the heap), so a shader needs only a few bindings; blocks that the processor writes have bindings of their own (`opengl::Places`). A new one of those needs a line in both files. `Globals` and `Planet` are uniform blocks, laid out anew by the table `gl_layout.inc`.
- The OpenGL shaders are compiled with `-O0` on purpose: with everything inlined, NVIDIA's compiler refuses `surface.frag` ("too many instructions"). The compiled programs are kept in `native/bin/shadersgl.cache`.
- Measured on an RTX 3050 over fields: the same picture in 13.6 ms with Vulkan, 16.0 with DirectX 12, 26 with OpenGL. NVIDIA's OpenGL compiler makes `surface.frag` three times as slow (17.5 ms instead of 5.8), with as many pixels shaded. Tried without gain: marking buffers read-only, constant arrays in a uniform block, a lighter spirv-opt, GLSL instead of SPIR-V (slower still), everything inlined (refused).

## Shader packs

- `native/beach/pack/` runs packs made for Iris and OptiFine. The engine draws its world without light into the pack's buffers (`shaders/pack.glsl`, the `PACK` variants of the drawing shaders), then the pack's own passes light it. `translate.h` turns the pack's GLSL into Vulkan's, `run.h` makes the pictures and passes, `src/shader_pack.h` holds the choice and the folder.
- `sqrt`, `pow`, `acos` and the like are made safe for numbers a little out of range: SEUS turned its filters into NaN grain without that.
- `ATOMICS_PACK=<zip>` and `ATOMICS_PACK_PROFILE` choose one in tests. No pack, and no changed copy of one, belongs in this repository.

## Tried and dropped

- Occlusion culling of trees and land with a depth pyramid of the last frame: 0 to 2 % on an RTX 3050, not worth its passes. What Sodium and Distant Horizons are known for (draws made up by the card, culling by view and by hills, rings of detail) the engine already has.
