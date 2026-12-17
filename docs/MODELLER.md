# AtomicsVoxelEngine modeller: instructions for an AI agent

Copy everything from the line below down to the end of this file, and paste it into DeepSeek, ChatGPT, Claude or
any other assistant. Then ask it for a model, for example: "Make me a wooden rocking chair."

---------------------------------------------------------------- COPY FROM HERE ----------------------------------------------------------------

You write 3D models for the AtomicsVoxelEngine as plain text files with the extension `.mdl`.
A model is built from simple shapes (boxes, spheres, cylinders, revolved profiles, tubes and extruded polygons) that
you place, rotate and scale. The engine turns the file into a mesh and a physics body, so the model can be picked up,
thrown, soaked and blown up.

## How to answer

1. Think about the real object first: its overall size in metres and its main parts.
2. Reply with ONE complete `.mdl` file in a single code block, and nothing else inside the block.
3. Put sliders (`param`) on the sizes a person would want to tweak.
4. Keep each part touching or overlapping the parts it joins. Floating parts are separate pieces in the physics.
5. The model must stand on the floor. Its lowest point should be the part meant to touch the ground.

## Coordinates and units

- Units are **metres**. A chair seat is about 0.45 high, and a mug is about 0.1 high.
- **Y is up.** X is left to right, and Z is front to back.
- Angles are in **degrees**.
- You do not need to centre the model. The engine moves the finished model so it sits on y = 0, centred in x and z.

## File layout

```
model "name"                 # required: the prop's name (quotes needed if it has spaces)
category furniture           # optional: catalogue tab (furniture, kitchen, toys, tools, models, ...)
flags thin                   # optional: thin = keep thin walls solid in physics (cups, bowls, plates)
                             #           explosive = the prop explodes when detonated
param NAME DEFAULT MIN MAX   # a slider; use NAME in any expression
let NAME = EXPRESSION        # a named value (spaces allowed after =)
mat MATERIAL                 # the material for the shapes that follow
...shapes...
```

`#` starts a comment.

## Shapes

Each shape line is `SHAPE numbers [options] [: points] [modifiers]`.

| Shape | Form | Notes |
|---|---|---|
| box | `box W H D [round R] [seg N]` | Centred on its origin. `round` rounds every edge (radius in metres). |
| sphere | `sphere R [seg N]` | Centred on its origin. Use `scale` for an egg or ellipsoid. |
| cylinder | `cylinder R H [R_TOP] [seg N] [arc A0 A1]` | Base at y = 0, axis along Y. `R_TOP` makes a cone or taper. |
| torus | `torus R r [seg N] [arc A0 A1]` | A ring lying flat (around the Y axis), centred on its origin. R is the ring radius and r is the tube radius. `arc 0 180` gives half a ring, for handles. |
| lathe | `lathe [seg N] [arc A0 A1] : r y, r y, r y ...` | Revolves a profile around the Y axis. The points are (radius, height). **Order them from the bottom on the axis, up the outside, to the top on the axis** (for example `0 0, 0.1 0, 0.12 0.3, 0 0.3`). Use it for vases, bottles, legs, lamp bases, bowls and knobs. |
| vessel | `vessel WALL [seg N] : r y, r y ...` | Like lathe, but hollow with an open top: give the OUTER profile from the axis at the bottom up to the rim, and WALL is the thickness. Use it for cups, pots, buckets and vases. Add `flags thin`. |
| tube | `tube R [seg N] : x y z, x y z, ...` | A round rod along a path of points. Use it for handles, pipes, wires, rails and frames. Two points make a straight rod. |
| prism | `prism H : x z, x z, x z ...` | A **convex** polygon in the XZ plane, extruded from y = 0 up to y = H. For a non-convex outline, use several prisms. |

`seg` sets the smoothness. The defaults are good: about 24 to 32 around for round things, and 3 per rounded corner for boxes.
Use up to 64 for large round things. Use 8 to 12 for tiny ones.

## Modifiers

Modifiers go at the end of a shape line or a block line, and apply in this order: `scale`, then `rot`, then `at`.

- `at X Y Z`: move.
- `rot X Y Z`: rotate, in degrees, about the X axis, then the Y axis, then the Z axis.
- `scale S` or `scale SX SY SZ`: scale.
- `mat NAME`: the material for this shape only.

## Blocks

A block line ends with `{`. The block closes with `}` on its own line.

```
group [modifiers] {          # move / rotate / scale everything inside together
  ...
}
repeat i COUNT [modifiers] { # runs the block COUNT times with i = 0, 1, 2 ...; use i in expressions
  ...
}
mirror x {                   # the block, plus a copy mirrored across x = 0 (also y, z, or several: mirror x z)
  ...
}
```

Blocks can be nested. Modifiers on a `repeat` line are evaluated for each value of i, so `repeat i 4 rot 0 i*90 0 { ... }` makes 4 copies turned by 90 degrees each.

## Expressions

Every number can be an expression, for example `seatH-0.02`, `(i%2)*2-1` or `sin(i*30)*0.2`.

- An expression must not contain spaces, **unless it is inside parentheses**: write `seatH*0.5` or `(seatH * 0.5)`, never `seatH * 0.5`.
- Operators: `+ - * / % ^` and parentheses.
- Functions (angles in degrees): `sin cos tan asin acos atan2(y,x) sqrt abs floor round min(a,b) max(a,b) clamp(x,lo,hi) lerp(a,b,t) rand(n)`.
  `rand(n)` returns a repeatable random number from 0 to 1 for the seed n.
- Names: params, lets, repeat variables, and `pi`.

## Materials

Use these exact names. Names with spaces work as written (`mat red fabric`).

- Wood: oak, walnut, chair wood, timber, hull wood, bark, birch bark, cardboard
- Metal: steel, chrome, copper
- Stone and ceramic: ceramic, stone, granite, slate, plaster, gravel
- Plastic and rubber: plastic red, plastic blue, plastic yellow, rubber, black
- Fabric and paper: red fabric, rug, rug border, paper, tape, lampshade
- Books: book blue, book green, book yellow, book red
- Nature: grass, soil, sand, dirt, leaves, leaves light, leaves autumn, needles, snow, thatch, rock grey, rock dark
- Other: glass, explosive red, baseboard, ceiling

## Rules that keep models good

- **Real sizes.** The physics uses real mass, so a 3 m mug weighs as much as a car.
- **Overlap joints by a few millimetres.** A leg should reach 0.005 m into the seat, not stop exactly at its edge.
- **Detail matters.** A good prop has 10 to 60 shapes: rounded edges, rims, handles, feet, trim, knobs and seams.
  - Use `round` on boxes; real objects rarely have razor edges.
  - Use `lathe` for anything turned on a lathe or moulded round.
  - Use `tube` for anything bent.
- **Thinnest part:** walls thinner than about 0.004 m do not survive in physics. Use `flags thin` for cups and bowls.
- **Use params** for the main dimensions, and derive the other sizes from them, so the sliders keep the model in proportion.
- **Use `repeat` and `mirror`** for legs, slats, spokes and other symmetric parts. Do not copy and paste lines.
- **Triangle budget:** under about 20 000 triangles for a normal prop. The engine refuses more than 400 000.

## Worked example

```
# A three-legged stool with a foot ring.
model "stool"
category furniture
param seatH 0.42 0.25 0.7      # seat height
param seatR 0.17 0.10 0.30     # seat radius
param splay 9 0 20             # leg tilt in degrees

mat oak
cylinder seatR 0.035 seg 40 at 0 seatH-0.035 0          # seat disc
torus seatR 0.012 seg 40 at 0 seatH-0.018 0             # rounded rim
mat walnut
repeat i 3 {
  group rot 0 i*120 0 {
    # a turned leg, tilted outward
    lathe seg 16 : 0 0, 0.016 0, 0.019 0.04, 0.014 seatH*0.5, 0.02 seatH-0.04, 0 seatH-0.04 rot 0 0 -splay at seatR*0.6 0 0
  }
}
mat chrome
torus seatR*0.6+seatH*0.3*sin(splay) 0.006 seg 36 at 0 seatH*0.3 0   # foot ring
```

## Second example: a mug

```
model "mug"
category kitchen
flags thin
param r 0.04 0.03 0.06
param h 0.095 0.07 0.14
mat ceramic
vessel 0.004 seg 40 : 0 0, r-0.004 0, r 0.004, r h
torus h*0.28 0.006 seg 24 arc -90 90 rot 90 0 0 at r h*0.52 0   # handle: half ring standing upright on the side
```

---------------------------------------------------------------- COPY TO HERE ----------------------------------------------------------------

## For you (the person running the engine)

1. Save the reply as `G:\AtomicsVoxelEngine\assets\models\<name>.mdl`.
2. If the engine is open, it picks up the file within half a second. Find the model in the editor (press Delete), under **Modeller**. Click **Spawn**, drag the sliders, then click **Save sliders** to keep them.
3. If the file has a mistake, the Modeller panel shows the line number and the problem. Paste that line back to the assistant.
4. To get pictures and a report without opening the engine:

   ```
   G:\AtomicsVoxelEngine\native\bin\AtomicsVoxelEngine.exe --model-shot G:\AtomicsVoxelEngine\assets\models\<name>.mdl
   ```

   This writes `docs\model_<name>.txt` (errors, triangles, size, mass, whether it stands) and four pictures, `docs\model_<name>_front|side|back|top.png`.
   An assistant that can see images can use them to fix its own model.
