// Pictures of the sea: from the beach, from a boat's height far out, from the air, towards a low sun and in a storm, and what the
// view from the beach costs. "terrain sea". Included by beachmap.cpp.
std::string testSea(void (*pump)()) {
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char line[160];
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  const planet::D3 start = G.home[1], sea = G.home[0];
  auto out = [&](double metres) {
    const planet::D3 f = planet::unit(sea - start * planet::dot(sea, start));
    return planet::unit(start + f * (metres / planet::R));
  };
  auto pic = [&](const wchar_t* name, double metres, double up, float pitch, int frames) {
    G.placeOn(out(metres), sea, up);
    G.fly = true;
    G.pitch = pitch;
    run(frames);
    G.shot = docs + L"\\sea_" + name + L".png";
    run(1);
  };
  set_.preset(3);
  set_.v[Settings::WEATHER] = 1;
  G.give();
  pic(L"beach", 0, 1.7, -0.10f, 200);
  vkDeviceWaitIdle(ctx.dev);
  const double a = now();
  run(120);
  vkDeviceWaitIdle(ctx.dev);
  snprintf(line, sizeof line, "  from the beach, High: %6.2f ms a frame\n", (now() - a) * 1000 / 120);
  log += line;
  pic(L"out", 400, 3, -0.10f, 120);
  pic(L"air", 500, 60, -0.35f, 120);
  pic(L"high", 800, 600, -0.45f, 120);
  const float sun = G.sunAngle;
  G.sunAngle = 3.1415927f - 0.16f;
  pic(L"evening", 400, 4, -0.06f, 150);
  G.sunAngle = sun;
  set_.v[Settings::WEATHER] = 4;
  G.give();
  pic(L"storm", 400, 4, -0.08f, 400);
  return log;
}
