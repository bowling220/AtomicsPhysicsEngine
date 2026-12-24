// Where the crafting screen keeps its pictures: behind the cave (pc.g.CAVE), one number for each dot, red in the lowest byte. The
// things first, each 256 x 256 and then smaller by halves three times; after them the board, as wide as its first number says.
// Beach::Crafting in beach.h knows the same numbers. What is asked for stands behind the corners of the panels (pc.g.UIV).
const int CRAFT_AT = 16 + 192 * 96 * 192 / 2, CRAFT_SIDE = 256, CRAFT_ONE = 256 * 256 + 128 * 128 + 64 * 64 + 32 * 32,
          CRAFT_MANY = 112, CRAFT_BOARD = CRAFT_AT + CRAFT_MANY * CRAFT_ONE, CRAFT_ASK = 2 * 40000;

// where the picture that is `m` times halved begins
int craftLevel(int m) { return m == 0 ? 0 : m == 1 ? 65536 : m == 2 ? 81920 : 86016; }
