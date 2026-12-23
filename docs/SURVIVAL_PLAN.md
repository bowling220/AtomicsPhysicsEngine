# Survival overhaul: what everyone must know

The owner's words: "make the survival mode 5x better … I really like the wood carving and the tools … come up with survival things
that apply to this survival's lore … cave entrances done better, the rock detail too, proper AAA tools … makeshift survival
shelters … I really like the floor we have, maybe much better construction but still feel like a good survival … enjoy the beauty
and base build, carve awesome weapons, hunt, mine in the caves for ore, make a furnace to smelt metal to make metal tools."
Look: near photo realism, everything written in code. No assets, no pictures, no sound files.

## The engine in short
C++17/20, Vulkan and GLSL, Windows. Read `docs/DIRECTION.md` (survival part), `native/beach/survival.h` (state),
`survival.inc` (places, building), `survival_play.inc` (hands, animals, caves, drawing), `cave.h` + `shaders/cave.frag`,
`shaders/gear.glsl`, `shaders/life.glsl`, `shaders/gearwalk.glsl`, `shaders/gearbox.glsl`, `shaders/gear_family.glsl`.
Things are signed distance formulas walked in a box (gearwalk.glsl). A thing is `{at, kind, quaternion, size, seed, pose, glow}`.
Kinds by family, each its own pipeline: 0-99 gear/life, 100-199 `build.glsl`, 200-299 `metal.glsl`, 300-399 `beast.glsl`.
Items, kinds and their numbers are fixed in `survival.h` (enums Item, Build, Metal, Beast). Do not renumber. New items go to the
end only, and tell the coordinator.
`glow < 0` means a ghost of a piece about to be built (-1 fits, -2 does not). `glow >= 0` is heat or fire.

## Rules of the shaders
- After every `discard` write `return`. Never `return` before a `barrier()`. No `pow` and no two-argument `atan` (use what
  shade.glsl/props.glsl/planet.glsl offer: raised, square, …). Loops count in ints with a fixed end. No float loop counters.
- Formulas are walked with steps of 0.8 of the distance: a formula may never claim more than the true distance by much.
  Cheap first: when p is well outside a part's own box, return the box distance. Only a few parts per kind may be costly.
- It must run on an RTX 3050 at 60 fps with a whole village in view, so detail that is under a pixel must fade (`foot`, `px`).
- Windows defines `small`, `near`, `far` as macros in C++.
- The same shaders are translated for DirectX 12 and OpenGL: plain GLSL 4.6, no new extensions, no new buffers, no new members
  in buffer blocks.

## Rules of the code
- Match the style around you: 128 columns, two spaces, short plain names, comments that say why, in simple English prose.
- Write original code. Do not copy from any other project.
- Other agents work at the same time in other working copies; all are merged afterwards. Stay inside the files you own. If you
  need a line in a file you do not own, make it as small as possible and list it in your report.
- Old saves must load. Unknown keys end the loading, so new keys are written after all old ones.
- Never touch `F:\AtomicsPhysicsEngine-repo` outside your own worktree. Do not push, do not merge, do not delete anything you did
  not make, do not install or download anything. Do not spawn agents.
- Commit in your worktree on its branch when something works (identity through environment variables:
  GIT_AUTHOR_NAME=GIT_COMMITTER_NAME=ncmmusicproductionz-del,
  GIT_AUTHOR_EMAIL=GIT_COMMITTER_EMAIL=333858076+ncmmusicproductionz-del@users.noreply.github.com). End messages with
  `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Stage only files you mean to.

## Tools (Git Bash; ROOT is your worktree, like /f/AtomicsPhysicsEngine-repo/.worktrees/NAME)
`W=/c/Users/micha/AppData/Local/Temp/claude/s/538157479198/scratchpad/w`
- `bash $W/shaders.sh ROOT gear_build.frag gear_build.vert` compiles shaders (seconds). Needed before the program sees a change.
- `bash $W/build.sh ROOT [main]` builds `native/bin/AtomicsDev.exe` (30 to 60 s; `main` only the first time or when src/ changed).
  It waits for other builds.
- `bash $W/look.sh ROOT SECONDS terrain survival WORDS…` runs a test when the graphics card is free, prints its log and the names of
  small pictures it made; look at them with Read. Only one test runs on the card at a time, so waits of many minutes are normal:
  run it with run_in_background and keep writing meanwhile. After a change of shaders the driver needs a minute or two at the start:
  use SECONDS 300.
- Tests: `gallery KIND[:pose[:glow]] …` shows things from the front (a), the side (b) and close by (c); `play` (hands, crafting,
  building), `carve`, `sites` (ruins, camps, cave mouths), `cave`, `cost`. See `survival_test.inc`; add your own part there.
- Never run the game or tests any other way, and never kill a process you did not start.

## The world and its story
Forty years ago the Hollow Survey landed on this small planet to map it: concrete stations, camps, drums and rifles are theirs.
They found that the planet is hollow in places, dug for ore, and one by one walked into the caves. You are the search party, alone.
Their journal pages lie at camps, ruins and cave mouths. Each page tells a little and teaches something useful. Calm, a little
sad, never horror. No jokes, no real names of people, companies or other games.

## Progress (stone, copper, iron)
1. Hands: sticks, stones, flint, fibre. Flint knife, club, stone axe and pick, a lean-to for the first night.
2. Clay from the river bank and the swamp. A furnace of stone and clay. Charcoal from logs in a fire. Copper ore from the first
   chambers of the caves (green in the rock). Copper bar, hammer, copper axe and pickaxe.
3. Iron ore lies deeper and needs a copper pickaxe. An anvil. Iron is hammered by hand while it glows: every blow shapes it, as the
   knife shapes the wood. Iron knife, axe, pickaxe, sword, spear, nails, lantern.
4. Building by material: sticks (wattle), logs, planks, stone. The hammer raises a piece to the next material. Hunting gives meat,
   hide, bone; hides dry on a rack to leather.
