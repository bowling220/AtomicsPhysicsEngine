# The planet's terrain: worn land and rock formations

Date: 2026-12-18. Owner's request, in their words: "we need better terrain somehow", "near photo realism", "add random procedural things", "this needs to be top of the line". Their reference is Olivier St-Laurent's "Ultimate Physics Engine" and "The Most Realistic Game" videos (C++/Vulkan/GLSL, everything from formulas, no assets, RTX 5080).

## Why

The coast already looks close to the reference. Inland and in the mountains it does not: the land is a flat green plain with soft lumps, and the mountains are smooth snow-covered mounds. Nothing has worn them, so there are no gullies, ledges, scree, cliffs, overhangs or arches. This is the first of two projects towards near-photo-real land; the second, light that bounces (ray-traced), comes after it and is not part of this design.

## Goals

1. **Worn land.** Mountains and hills look shaped by water and weather: branching gullies running downhill, sharp ridges between them, smooth valley floors, rock layers showing as ledges and steps on steep faces, and fans of loose stone (scree) at the foot of steep ground.
2. **Hills on the plain.** The land between the coast and the mountains, held at 9 to 15 m today, gets rolling hills, low ridges and shallow valleys of its own, rising from nothing near the coast (owner's call, 2026-12-18). Woods, rivers, waterfalls, dunes and the landing place are checked again after it.
3. **Rock formations.** Outcrops on ridges and hilltops, cliffs with real overhangs, sea stacks off headlands, and natural arches, placed by formula so that no two are the same and the same place always gets the same ones. They are solid: you, the bodies, sand and water meet them.
4. **Rock that looks like rock.** One rock surface for cliffs, formations and boulders alike: layered bands, cracks, colour that varies with the stone, lichen in sheltered places, darker where wet.
5. **Small procedural things** where the land calls for them, from formulas only: loose stones in gullies and below cliffs, driftwood on beaches after headlands (sticks, the existing `STICK` body type).

## Non-goals

- Build and smash (thousands of bodies, building pieces, fracture). Parked by the owner.
- Meshy models. Not used in this project.
- Ray-traced light. The next project.
- Simulated erosion stored per region (see Approaches).
- Caves dug into the ground, and any change to how digging works.
- The beaches, the sea, the moon (`LUNA`), the trees' look, the weather.

## Anti-goals (a failure even if it works)

- What you walk on differs from what you see: `planet.h` and the shaders must give the same ground, as they do today.
- Seams, popping or flicker where detail fades in with distance, or where a formation meets the ground.
- The coast getting worse. The beaches are the best part of the planet today.
- A big frame-rate loss. Budget on the reference machine (RTX 3050, 1600 x 900, High): at most 1 ms more on the beach view of `--beach-shot speed`, at most 2 ms more over mountains, compared on the same run.
- Any existing test failing: `planet`, `powers`, `loop`, `rocks`, `falls`, `scenery`, `peaks`, `speed`.

## Constraints from the engine (see `docs/DIRECTION.md`)

- The land is one formula, `earthAt()` in `shaders/planetground.glsl`, mirrored in double precision by `height()` in `planet.h`. Both return height and its slope (`o.g`, analytic gradient). Anything new in the land goes into both, with its slope.
- Detail fades out by distance through `seen(k, foot)`, one weight per noise octave. New octaves use the same mechanism.
- `strataAt()` decides what the ground is made of (sand, mud, gravel, moss) and must be called right after `earthAt()` for the same place.
- Things placed on the land read its height: trees (`planet::Wood`, `woodsAt`), waterfalls (`findFall` in `planet.h`), rivers (`riverAt`), snow line, boulders (`rockAt`, `body.comp` k = 5 to 7). They must still find sensible places after the change.
- The simulated ground near you is a grid of 5 cm columns (`S`, `M`), 38 x 38 m, following you. It cannot hold overhangs.
- Boulders are convex rocks with 12 faces (`cutRock`) and a weathered surface (`crag()` in `bodies.glsl`); 64 in the window have physics, the rest are drawn out to 95 m. Formations are too big and the wrong shape for that system.
- Changed ground is saved per tile in `saves/planet_3_5f3759df.bin`. Changing the land formula needs the next number (`planet_4_...`), so earlier digging on the planet does not carry over. The old file stays on disk, untouched.
- Since 2026-12-18 the simulation runs on its own queue beside the drawing; see the rules in `docs/DIRECTION.md` for any new buffer or pass.

## Approaches

- **A. Erosion inside the formula.** Each finer octave is bent by the slope of the coarser land above it, so its grooves run downhill and branch; ridges sharpen, valley floors smooth out. Ledges and scree come from the same slope information. Endless, no storage, no seams, both sides stay one formula. Limit: rivers do not form whole downhill networks, and nothing can overhang.
- **B. Simulated erosion, region by region.** Water and sediment run on a map of each region when you arrive, and it is stored. True drainage and deltas, but on a globe of 120 km radius it means simulating, storing and stitching thousands of regions, `planet.h` reading those maps, and a stall on first arrival. Rejected: too much risk and seams for the gain.
- **C. A, plus rock formations as shapes of their own.** Overhangs, stacks and arches come from solid shapes standing on the land, defined by a distance formula and placed by formula.

**Chosen: C** (the owner handed the "how" to Claude; this is Claude's call, and the owner saw A, B and C with this pick before this document).

## The design

### 1. Worn land (in `earthAt()` and `height()`)

- Erosion octaves: on hills and mountains, the detail octaves between roughly 200 m and 2 m are replaced by octaves whose grooves follow the downhill direction of the land above them, and whose strength falls on flat ground and rises with slope. The result: gullies that branch downhill, sharper ridges, smooth floors.
- Ledges: on steep ground above the beaches, height is stepped in bands a few metres high with a slope between steps, the bands' height varying by place so they do not look ruled.
- Scree: at the foot of steep ground the profile turns concave and `strataAt()` makes it gravel.
- The beach, the berm, the dunes, coves and the river beds keep today's shape; the new work fades in from about 6 m above the sea.
- The rock colour already used for steep high ground (`cragOf`) follows the new slopes and ledges.

### 2. Rock formations

- A formation is a solid shape defined by a distance formula: a few rock masses blended together, cut by bedding layers, with the weathered surface of `crag()` at small scale. Kinds: outcrop (ridges, hilltops), cliff block with overhang (steep faces), sea stack (in shallow sea off headlands), arch (headlands and ridges, rarer).
- Placement: one candidate per cell of a coarse grid fixed to the globe (like `planet::Wood`), kept or not by a hash and by the land there (slope, height, distance to the sea). The same place always gets the same formation. `planet.h` has the same placement, so the processor knows where they are.
- Drawing: near formations are drawn into the scene with correct depth, so bodies, water, trees and fog sort with them. From far off they must still read as rock on the land, not vanish; how they fade out with distance is left to the builder, within the frame budget.
- Solid: you and the bodies collide with the distance formula. In the simulated ground grid, a formation counts as solid in each column where it reaches the ground; where it spans over (under an arch, under an overhang), the column is open and water and sand pass beneath. Formations cannot be dug or broken in this project.
- You can stand on formations: on outcrops, stacks, an arch's span and on overhangs (Claude's call). The ground under you on the GPU (`interact.comp` k = 0) takes the formation's top into account; on the processor side, landing and `placeOn` never put you inside one (`planet::inFormation`).
- Trees, boulders and waterfalls are not placed inside formations.

### 3. Rock surface

- One shading function for cliffs, ledges, formations and boulders: bands following the bedding, cracks, stone colour varying by region and by layer, lichen on sheltered upward faces, darker and glossier when wet (rain, spray, tide). Detail fades by distance like the land's octaves.

### 4. Small procedural things

- Loose stones in gullies and below cliffs: more boulders from the existing system there (`rockAt` density raised by the new slope and scree information).
- Driftwood: `STICK` bodies placed by formula along beaches after headlands, like boulders.

## Checking it

- New test `--beach-shot terrain`, writing `docs/terrain.txt` and pictures: fixed views over mountains from 600 m and 120 m, on a ridge, in a gully, at a cliff foot, a headland with stacks, an arch, an overhang, before (old formula, kept switchable while the work is in progress) and after.
- Checks in it: GPU height against `planet.h` height at 1000 places, within 2 cm; you walk into a formation and stop; a rock dropped on an arch rests on it; water poured beside a sea stack flows round it; no tree or boulder stands inside a formation; trees, waterfalls and rivers are still found near the start.
- `--beach-shot speed` before and after, same run, against the budget above.
- All existing tests listed under Anti-goals.
- Screenshots to the owner after every step.

## Calls made after the review

- Formations stay a distance formula, drawn by marching it. The next project (ray-traced light) can take them as boxes with an intersection test, which Vulkan ray tracing supports, so nothing here is redone (Claude's call).
- Walkable tops, as above (Claude's call).

## Left to the builder

- The exact noise and its numbers, band heights, grid sizes, kinds' frequencies and sizes.
- How formations are drawn (raymarched into the scene, a mesh built from the formula, or both by distance) and how they fade with distance, within the budget.
- How the ground grid learns where formations stand.
- The order of the work and the steps between screenshots.
