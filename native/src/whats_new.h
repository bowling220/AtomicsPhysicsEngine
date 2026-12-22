// What the start menu says about the newest versions, newest first. A new version gets a new block at the top.
#pragma once

struct News {
  // without text: the heading of a version
  const char *title, *text;
};

static constexpr News NEWS[] = {
  { "Latest update", nullptr },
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
