// What the start menu says about the newest versions, newest first. A new version gets a new block at the top.
#pragma once

struct News {
  // without text: the heading of a version
  const char *title, *text;
};

static constexpr News NEWS[] = {
  { "Version 1.10: the Construction Update", nullptr },
  { "Furnish your house",
    "33 new things to build in Survival: chairs and beds, shelves and tool racks that show what is on them, rugs, jugs, lanterns, "
    "ceiling beams, curtains, shutters and glass windows. Small things stand on tables, shelves and the mantel." },
  { "A hearth of your own",
    "Stone, with a chimney that smokes over the roof. It warms the room, roasts meat and heats a pot of stew. Sit by it for a "
    "while in a furnished room and you are rested: hunger, thirst and cold come slower." },
  { "Carve your walls", "Hang up a panel or set down a figure, take the knife and carve it, eight patterns in all." },
  { "A new crafting screen", "Planks, sticks and scrap, with a picture of everything you can make. Press Tab." },
  { "Bring the Survey home", "Take their drums, crates and tents apart for the house. Their map table shows caves, camps and ruins near you." },
  { "Crash repaired", "Changing the interface size or the size of the window could end the game." },
  { "Version 1.9.2", nullptr },
  { "The Sandbox planet is back to its old size",
    "120 km in radius, as before 1.9, with everything nearer. The world you had before 1.9 is there again." },
  { "Version 1.9.1", nullptr },
  { "Window or full screen", "Under Settings, Picture: play in a window, in a borderless window or in full screen." },
  { "Version 1.9: Survival grows up", nullptr },
  { "Ore and iron",
    "Mine copper, coal and iron in the caves, smelt them in a furnace of stone and clay, and hammer the glowing bar into shape "
    "on an anvil. Tools and weapons of copper and iron, a crossbow and a lantern." },
  { "Building",
    "Press B. Shelters of sticks, leaves or canvas for the first night; then walls of wattle, planks, logs and stone, floors, stairs, "
    "roofs and foundations that follow a slope. The hammer raises a wall to a better one." },
  { "Real caves", "Ways in through outcrops of rock, layered walls, veins of ore, crystals, a great hall." },
  { "Hunting", "Deer, stags, hares, foxes and boar live on the planet. Hides dry to leather on a rack." },
  { "Your mark", "Cut notches into a handle you carved. Every tool is held and swung in its own way." },
  { "Creative mode", "Under Settings, Cheats: everything in Survival is free, nothing hurts, and you can fly." },
  { "A lost survey crew", "Pages of their journal lie in camps and caves, and tell what happened and how things are made." },
  { "Sandbox: dig and carry",
    "Press F2 to dig with the left mouse button and place with the right one. F3 picks what you place, F4 crafts. By favasur." },
  { "Version 1.8.1", nullptr },
  { "Real sounds",
    "Recordings of wind, trees, breaking ice, fire, axes, falling rock, thunder, birds, crickets and frogs. In the cold you may "
    "hear a frozen lake call. Steps on gravel, grass and moss are silent." },
  { "Version 1.8", nullptr },
  { "New menus",
    "A new start menu, and the settings and the Esc menu made anew: larger letters that grow with the window, and a line that "
    "says what each setting does." },
  { "DirectX 12 and OpenGL",
    "The game can now run on either of them as well as on Vulkan. Choose under Settings, Picture: Graphics. Left on "
    "Automatic, it takes DirectX 12 on AMD cards, and changes over by itself after a crash." },
  { "Shader packs",
    "Packs for Iris and OptiFine light the planet. The new page Shader packs shows how in three steps. With Vulkan only." },
  { "Starts on more PCs",
    "If the graphics do not start, the game starts again by itself with another kind. The window fits small screens, and the "
    "quality is chosen with more to spare." },
  { "Better water", "Breakers and foam run on smoothly from the water near you into the sea beyond." },
  { "Version 1.7", nullptr },
  { "Survival", "A second game on a small, dense planet: gather, craft, hunt, fish, build a house and mine in caves." },
  { "Carving", "A knife takes the wood off a stick stroke by stroke, until it is a spear or a bow." },
  { "Two new planets", "Rime, all ice, and Ember, all heat, both made of small voxels." },
  { "Crash at the start",
    "Another repair for the crash that ends in VkResult -4. If it still happens twice, the game starts with simpler "
    "shaders, and saves\\crash.txt now names the exact culprit: please send it." },
  { "Version 1.6", nullptr },
  { "AMD graphics cards",
    "A likely fix for the crash at the start. If the game still stops, it writes saves\\crash.txt: please "
    "send that file with your report on GitHub." },
  { "Livelier sea", "Waves of the wind run between the swell and the ripples, and the swell comes in groups." },
  { "Calmer distance", "Trees and plants blend from one level of detail to the next instead of popping." },
  { "New sounds", "Breaking stone, blasts and thuds are made anew. In space everything is dull and quiet." },
  { "Moon and tides", "When the moon is gone, the sea hears of it 1.3 seconds later, as light would tell it." },
  { "New start menu", "With settings you can change before you play, and this page." },
  { "Version 1.5", nullptr },
  { "A living planet", "Forests, jungle, cherry woods, desert, canyons, meadows, snow and ice lakes, each in its own climate." },
  { "Explosions and smoke with depth", "Fireballs roll and turn to soot, and big blasts make a mushroom cloud." },
  { "Fire", "Campfires, burning wood, grass and trees. Laser eyes set things alight." },
  { "Chop and break", "Fell trees and driftwood with the axe, crack ice, break rocks." },
  { "Dive into things", "From the surface of an object down to its molecules." },
  { "Recorder", "F9 films the game with smooth frames and more detail than it can play live." },
  { "Chooses its own quality", "The game looks at your PC and picks settings that suit it." },
};
