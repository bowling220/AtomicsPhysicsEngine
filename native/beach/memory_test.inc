// --beach-shot terrain memory: does the game keep asking for more memory? The same round again and again: places all over the
// globe, digging, pouring, blasts, a window that changes its size, a picture saved. After the first rounds the process must stay
// as big as it is. Included by beachmap.cpp.
std::string testMemory(void (*pump)()) {
  using planet::D3;
  std::string log;
  char b[300];
  Game& G = *game;
  G.hint = -1;
  G.give();
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };

  struct Size {
    double mine, card;
  };

  auto size = [] {
    vkDeviceWaitIdle(ctx.dev);
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof m);
    return Size{ m.PrivateUsage / 1048576.0, ctx.held / 1048576.0 };
  };
  RECT full;
  GetWindowRect(parent, &full);
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  const int ROUNDS = 24;
  std::vector<Size> s;
  for (int r = 0; r < ROUNDS; r++) {
    for (int k = 0; k < 4; k++) {
      const double a = k * 1.57;
      const D3 p = planet::unit(home + (cx * std::cos(a) + cz * std::sin(a)) * ((2000.0 + 900 * k) / planet::R));
      G.placeOn(p, cx, 2);
      G.fly = true;
      run(45);
      G.boom({ G.eye.x + 4, G.eye.y - 2, G.eye.z }, 1.5f);
      run(20);
    }
    SetWindowPos(parent, nullptr, 0, 0, r & 1 ? full.right - full.left : 1100, r & 1 ? full.bottom - full.top : 700,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    run(15);
    G.shot = docs + L"\\memory.png";
    run(3);
    s.push_back(size());
    snprintf(b, sizeof b, "  round %2d: %.0f MB of its own, %.0f MB on the card, ground kept %zu\n", r + 1, s.back().mine,
             s.back().card, G.W.kept.size());
    log += b;
  }
  SetWindowPos(parent, nullptr, 0, 0, full.right - full.left, full.bottom - full.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  run(5);
  // the window is small in odd rounds: compare like with like, and only once the drivers have filled their own stores
  const double more = (s[ROUNDS - 1].mine - s[9].mine) / 14, card = s[ROUNDS - 1].card - s[9].card;
  snprintf(b, sizeof b, "  %.2f MB more a round after the tenth\n", more);
  log += b;
  snprintf(b, sizeof b, "%-60s %s\n%-60s %s\n", "the process does not grow", more < 2 ? "ok" : "FAILED",
           "nor does what it holds on the card", card < 1 ? "ok" : "FAILED");
  log += b;
  return log;
}
