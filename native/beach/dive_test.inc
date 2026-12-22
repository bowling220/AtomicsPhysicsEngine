// The dive (dive.h): a picture of every scene for each kind of thing, how long a frame takes there, and that it ends at the
// Planck length and lets you out again. Included by beachmap.cpp.
std::string testDive(void (*pump)()) {
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char line[240];
  auto run = [&](int frames, float dt = 1 / 60.f) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(dt);
      G.frame(dt);
    }
  };
  auto say = [&](const char* what, bool good) {
    snprintf(line, sizeof line, "%-66s %s\n", what, good ? "ok" : "FAILED");
    log += line;
  };
  run(60);

  static const wchar_t* const KIND[Dive::KINDS] = { L"stone", L"metal", L"wood", L"ice", L"sand", L"water", L"leaf", L"air" };
  const double AT[] = { 0, 3.6, 5.05, 6.8, 8.2, 9.1, 9.95, 12.0, 14.0, 15.5, 25.0, 33.3, Dive::DEEPEST };
  G.yaw = 0.7f;
  for (int kind = 0; kind < Dive::KINDS; kind++)
    for (int i = 0; i < (int)std::size(AT); i++) {
      if (AT[i] > 0 && AT[i] < Dive::TOP[kind] || kind != Dive::PLANT && i > 6) continue;  // further down they are all alike
      G.dive.begin((Dive::Kind)kind);
      G.dive.depth = std::max(AT[i], Dive::TOP[kind]);
      G.pitch = -0.55f;
      run(24);
      vkDeviceWaitIdle(ctx.dev);
      const double t0 = now();
      run(30);
      vkDeviceWaitIdle(ctx.dev);
      std::string bar;
      G.dive.bar(2, bar);
      snprintf(line, sizeof line, "  %-6ls 10^-%-5.2f m %6.2f ms   %s. %s\n", KIND[kind], G.dive.depth, (now() - t0) / 30 * 1000,
               bar.c_str(), G.dive.where());
      log += line;
      G.shot = docs + L"\\dive_" + KIND[kind] + L"_" + std::to_wstring(i) + L".png";
      run(1);
    }

  G.dive.begin(Dive::PLANT);
  in.key['W'] = true;
  int frames = 0;
  while (G.dive.depth < Dive::DEEPEST && frames++ < 6000) G.diveOn(1 / 60.f);
  snprintf(line, sizeof line, "  from a leaf to the Planck length in %.0f s\n", frames / 60.0);
  log += line;
  say("W takes you to voxels of one Planck length, and no further", G.dive.depth == Dive::DEEPEST);
  in.key['W'] = false;
  in.key['S'] = true;
  for (frames = 0; G.dive.on && frames < 6000; frames++) G.diveOn(1 / 60.f);
  in.key['S'] = false;
  say("S brings you out again", !G.dive.on);
  run(30);
  return log;
}
