// The pages of the Hollow Survey's journal, in the order they are found. Each teaches something the game has.
static constexpr struct {
  const char* title;
  const char* text;
} LORE[] = {
  { "Day 3, the landing",
    "The ship came down on the flat ground by the river, and the first thing we did was count. Four "
    "of us, one ship, and a list of things to map. Before the first night we built a shelter of "
    "sticks and fern, leaning it against a fallen trunk so the rain runs off. It is not a house. It "
    "keeps the wind off the fire, and that is enough for tonight. Tomorrow we start the proper work." },
  { "Day 5, the knife",
    "The flint on the gravel bar breaks with a sharp edge if you strike it at the right angle. I made "
    "a knife from one and bound the grip with fibre cord. The knife cuts cord, skins animals and "
    "shapes wood. For a spear, take a straight young sapling and cut it to length. Shave the shaft "
    "slowly, always along the grain and never across it. A spear that follows the grain does not snap "
    "at the first hard thrust. I learned that the hard way." },
  { "Day 6, water and meat",
    "The river is clean. We drank from our hands, and nobody was ill. The meat is another matter: raw, it "
    "keeps you on your feet and little more. Held over the fire until it darkens and drips, it feeds a "
    "person for most of a day. So the fire comes first, on dry ground, with stones round it. I keep it "
    "small. A small fire needs little wood, and you sit closer to each other round it." },
  { "Day 9, the deer",
    "Deer come down to the water at dusk, and they hear everything. I learned to walk slowly, one "
    "step, then stop and listen. Always come at them from downwind, so the wind carries your smell "
    "away from them. The surveyor says patience is a tool like any other. I think he is right, though "
    "my legs disagree. When the deer lifts its head, freeze. When it lowers its head again, move. "
    "Some days I came home with meat." },
  { "Day 12, the bow",
    "A bow is slower to make than a spear, but it kills from far enough away to keep you safe. We cut "
    "a stave from a supple branch, scraped it smooth, and strung it with twisted fibre. Let the stave "
    "rest a day before you test it, because green wood bends and then forgets its shape. Draw to the "
    "same length each time. An arrow flies true only when the hand returns to the same place." },
  { "Day 15, the hide",
    "Hide from the deer will rot within three days if we leave it in the sun. Stretch it on the rack "
    "we built from two forked posts and a pole, flesh side toward the air, and scrape it every "
    "morning. When it has dried stiff and pale, rub it with fat and work it soft by hand. Then it is "
    "leather, and leather keeps out the rain. Do not hurry the drying. Hurried hide cracks, and "
    "cracked hide is no use to anyone." },
  { "Day 19, charcoal",
    "Logs burned in the open pit turn to ash, but logs covered with turf and starved of air turn to "
    "charcoal instead. Charcoal burns hotter and cleaner, and it is light enough to carry. We stacked "
    "the logs in the pit, sealed the top with wet earth, and waited two days. When we opened it, the "
    "wood was black and light in the hand. The furnace will need charcoal, and it will need a great "
    "deal of it." },
  { "Day 22, the clay",
    "Down by the river bank the earth is grey and sticky. It is clay, and it is everywhere if you "
    "know where to dig. I dug under the roots where the water had cut into the bank and carried the "
    "clay up in baskets. Work it with water until it holds its shape and has no stones in it. Clay "
    "makes pots, bricks and the walls of the furnace. The swamp has clay too, but it is wetter and "
    "harder to shape." },
  { "Day 27, green stone",
    "The cave walls are not all grey. In the first chambers there are streaks of green in the rock, like "
    "moss under clear water. The surveyor says it is copper ore. A stone pick is enough to break it out. "
    "Heated hard enough it gives up a red metal, soft and bright, but a camp fire is not hot enough, and "
    "so we have to build something better. I had not expected the caves to be this beautiful." },
  { "Day 31, the furnace",
    "The furnace is built of stone and clay. The stone is laid in a ring, and the clay is packed "
    "between the stones into a wall that holds heat. It needs an opening at the base to let air in "
    "and a lip at the front for the metal to run out. Build it on level, dry ground, away from the "
    "wind. Fill it with charcoal and ore, and keep air moving through the base. It takes most of a "
    "day to reach the heat we need." },
  { "Day 36, copper bites",
    "A copper pick bites into the rock where a stone pick only slides off. The edge holds, and the "
    "handle stays true. A copper axe makes a clean cut through a tree that a stone axe would only "
    "chew. I made the first one in three days and was surprised how little force it needed. Copper "
    "does not last as long as iron, but for now it does the work. Do not push copper hard against "
    "stone, or the edge bends." },
  { "Day 41, deeper red",
    "Iron lies deeper than the copper, in the rock below the green streaks. You will know it by its "
    "colour, a dull rust red that stains the fingers. The surveyor says we need a copper pick to "
    "break it, and I believe him. Carry a lantern when you go down, because the dark is thick and the "
    "floor drops away without warning. Mark every turn you take, so you can find the way back to the "
    "light." },
  { "Day 48, the glowing iron",
    "Iron must be struck while it glows. Heat it in the furnace until it shows orange, then bring it "
    "to the anvil quickly, before it cools. Each blow shapes it a little, the way the knife shapes "
    "the wood. Strike too softly and nothing moves. Strike too late and it cracks. When it goes dark, "
    "heat it again and continue. I have made a knife, a spear point and a nail this way. It is slow "
    "work, but every blow stays." },
  { "Day 55, the house",
    "A house begins with stone below, because timber laid on wet ground rots. Set the stones level, "
    "then set the posts on them and raise the frame before anything else. Only when the frame stands "
    "and holds its own weight do we lay the planks above. Support first, then cover. Overlap the "
    "planks on the walls so the rain runs down and out. The roof comes last. We built our first house "
    "in a week, and it has not moved since." },
  { "Day 62, the far hall",
    "Far in, past the iron, there is a hall where the lantern light does not reach the roof. I "
    "carried the lantern down. The roof is pale stone, and beneath it lies a pool of water so still "
    "that it holds the lantern like a second flame. The surveyor says it is fresh and cold. We filled "
    "a bottle there and drank. For a long time nobody spoke. Light the lantern before you go down, "
    "and keep it lit." },
  { "Day 70, the cave mouth",
    "We are at a cave mouth on the hill, the four of us, and the light falls a few metres in and stops. "
    "The ship could still take us home. We talked about it once, quietly, and then nobody spoke of it "
    "again. I leave the pages where we camped, under a stone each, for whoever comes looking. We have the "
    "lantern, the iron knife and food for some days. What lies below is beautiful, and we chose to go "
    "down." }
};
