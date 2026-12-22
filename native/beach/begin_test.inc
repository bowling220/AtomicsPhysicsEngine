// --beach-shot terrain begin: how long the first start takes. The game begins as soon as it can, as it does for a player; the
// test takes a picture of what there is then and one when the driver is done. Rename bin\shaders.cache away first, or everything
// is there at once. Writes docs\begin_early.png, begin_full.png and what each pipeline took. Included by beachmap.cpp.
std::string testBegin(void (*pump)()) {
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char b[200];
  FILETIME made, x;
  GetProcessTimes(GetCurrentProcess(), &made, &x, &x, &x);
  auto sinceStart = [&] {
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    auto all = [](FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) * 1e-7; };
    return all(t) - all(made);
  };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto shoot = [&](const wchar_t* name) {
    G.shot = docs + L"\\" + name;
    run(1);
  };
  auto& B = *G.beach.builder;
  run(5);
  snprintf(b, sizeof b, "  the game runs after %.1f s, %d of %d of the rest are ready\n", sinceStart(),
           B.ready(vk::Builder::LATER), B.all(vk::Builder::LATER));
  log += b;
  run(300);
  shoot(L"begin_early.png");
  // how smooth it is meanwhile
  int frames = 0;
  double worst = 0, from = now();
  while (!B.finished()) {
    const double t = now();
    run(1);
    worst = std::max(worst, now() - t);
    frames++;
  }
  if (frames)
    snprintf(b, sizeof b, "  while the driver works: %.1f ms a frame, the longest %.0f ms\n", (now() - from) / frames * 1000,
             worst * 1000);
  else snprintf(b, sizeof b, "  the driver was done before the first picture\n");
  log += b;
  snprintf(b, sizeof b, "  everything is ready after %.1f s\n", sinceStart());
  log += b;
  run(120);
  shoot(L"begin_full.png");
  log += B.report();
  const bool good = G.beach.surface[0] && G.beach.surface[1] && G.beach.treeDraw && G.beach.bodyDraw[1] && G.beach.diveDraw;
  log += std::string("all of them arrived ") + (good ? "ok\n" : "FAILED\n");
  return log;
}
