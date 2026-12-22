// The dive (dive.h) as a part of struct Game (game.h): which thing you point at, the keys, the numbers for the card and the
// words on screen.

void Game::diveInto() {
  const float *hit = beach.stateAt(18), *more = beach.stateAt(22);
  const int what = (int)hit[3], slot = (int)beach.stateAt(19)[3] - 1;
  if (what < 1 || more[0] > 6) dive.begin(Dive::AIR);  // nothing near: the air before your eyes
  else if (what == 1) dive.begin(more[2] > 0.45f ? Dive::PLANT : Dive::SAND);
  else if (what == 2) dive.begin(Dive::WATER);
  else if (what == 7) {  // a prop, by what the part is made of (props.glsl)
    switch ((int)more[3]) {
      case 1:
      case 2:
      case 3:
      case 6: dive.begin(Dive::WOOD); break;
      case 5: dive.begin(Dive::ICE); break;
      case 10: dive.begin(Dive::WATER); break;
      default: dive.begin(Dive::STONE);
    }
  } else if (what > 3) dive.begin(Dive::WOOD);
  else if (slot >= 0) {
    switch ((int)beach.stateAt(32 + slot)[3]) {
      case 1: dive.begin(more[1] > 0.5f ? Dive::ICE : Dive::STONE); break;
      case 3:
      case STICK:
      case 11: dive.begin(Dive::WOOD); break;
      case 4:
      case 5:
      case 8:
      case 9: dive.begin(Dive::METAL); break;
      default: dive.begin(Dive::SAND);
    }
  }
  pitch = std::clamp(pitch, -1.1f, -0.35f);
}

void Game::diveOn(float dt) {  // instead of control() for as long as you are inside
  const float turn = 0.0022f * set_[Settings::MOUSE];
  yaw -= in.dx * turn;
  pitch = std::clamp(pitch - in.dy * turn * (set_.on(Settings::INVERT) ? -1 : 1), -1.45f, -0.12f);
  const float deeper = in.key['W'] || in.left ? 1.f : 0.f, back = in.key['S'] || in.right ? 1.f : 0.f;
  if (in.hit['Y'] || in.use) dive.on = false;
  dive.pace += 1.2 * in.wheel;
  dive.move(deeper - back, dt);
  if (in.hit['P']) shot = docs + L"\\planet_screenshot.png";
  in.dx = in.dy = in.wheel = 0;
  in.use = false;
  using_ = true;  // the key that got you out must not take you in again
  memset(in.hit, 0, sizeof in.hit);
  panels();
  ui.end();
}

void Game::diveNumbers(Globals& g) {
  beach.inside = { dive.on, (float)dive.depth, dive.seconds, (int)dive.kind };
  if (!dive.on) return;
  if (!dive.still()) g.jit[0] = g.jit[1] = g.wasP[3] = 0;  // while it moves, no frame fits the one before
  // no contact shade, mirrors, rays of light, clouds or mist: they belong to the world
  g.opt[1][2] = g.opt[2][0] = g.opt[2][2] = g.opt[3][0] = g.opt[9][0] = g.lens[0] = 0;
}

void Game::diveWords(int W, int H) {
  std::string name;
  const float x = 0.05f * W, y = 0.87f * H, w = W * (float)dive.bar(2 * tan_() * W / H, name);
  ui.rect(x, y, w, 2, 0.95f, 0.96f, 0.95f, 0.95f);
  ui.text(x, y + 10, name.c_str(), 0.95f, 0.96f, 0.95f);
  ui.text(x, y + 14 + ui.lineH, dive.where(), 0.72f, 0.75f, 0.74f);
  if (dive.seconds < 9) ui.text(x, 0.05f * H, "W or LMB: deeper   S or RMB: back   mouse: turn   Y: out", 0.75f, 0.78f, 0.77f);
}
