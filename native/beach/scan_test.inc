// --beach-shot terrain scan: what each quality level costs this card (the table in scan.h), whether the timing ends at the same
// fitting level from below and from above, and what would be chosen on PCs with other cards. Included by beachmap.cpp.
std::string testScan(void (*pump)()) {
  using S = Settings;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  G.waves = 0;
  double last = now();
  auto turn = [&] {
    pump();
    const double t = now(), dt = std::min(t - last, 0.1);
    last = t;
    G.control((float)dt);
    G.frame(dt);
    return dt;
  };
  auto say = [&](const char* what, bool ok) {
    snprintf(b, sizeof b, "%-74s %s\n", what, ok ? "ok" : "FAILED");
    log += b;
  };
  Scan s;
  s.look(ctx);
  log += s.words() + ", made by " + s.maker + "\n";
  for (int i = 0; i < 300; i++) turn();
  double ms[S::LEVELS];
  const uint64_t px = (uint64_t)ctx.size.width * ctx.size.height;
  for (int l = 0; l < S::LEVELS; l++) {
    set_.preset(l);
    G.give();
    for (int i = 0; i < 100; i++) turn();
    double sum = 0, t0 = now();
    for (int i = 0; i < 120; i++) {
      turn();
      sum += ctx.gpuMs();
    }
    ms[l] = sum / 120;
    snprintf(b, sizeof b, "  %-7s %6.2f ms of the card, %4.0f fps, cost %.2f (the table says %.2f)\n", S::LEVEL[l], ms[l],
             120 / (now() - t0), ms[l] / ms[0], Scan::COST[l]);
    log += b;
  }
  int found[2] = {};
  for (int k = 0; k < 2; k++) {
    Scan t = s;
    int l = k ? t.most() : 0;
    set_.preset(l);
    G.give();
    t.begin(l);
    const double t0 = now();
    while (t.on && now() - t0 < 40)
      if (const int n = t.tick(turn(), ctx.gpuMs(), px); n >= 0) {
        l = n;
        set_.preset(l);
        G.give();
      }
    found[k] = t.level;
    snprintf(b, sizeof b, "  from %s: %s after %.1f s. \"%s\"\n", k ? "above" : "below",
             t.level < 0 ? "nothing" : S::LEVEL[t.level], now() - t0, t.said.c_str());
    log += b;
  }
  say("a level is found from below and from above, at most one apart",
      found[0] >= 0 && found[1] >= 0 && std::abs(found[0] - found[1]) <= 1);
  const int l = std::max(0, found[1]);
  say("the card has time left there for 60 frames a second", l == 0 || ms[l] < 1000 / 60.0);

  // speed: against this card
  struct Pc {
    const char* card;
    uint32_t maker;
    bool own;
    float vram, ram;
    int threads;
    double speed;
  };

  static const Pc PCS[] = { { "Radeon Vega 8 (in the processor)", 0x1002, false, 2, 8, 8, 0.2 },
                            { "Radeon RX 580", 0x1002, true, 8, 16, 12, 0.75 },
                            { "Radeon RX 6600", 0x1002, true, 8, 16, 12, 1.45 },
                            { "Radeon RX 7900 XTX", 0x1002, true, 24, 32, 16, 5 },
                            { "GeForce GTX 1050", 0x10DE, true, 2, 8, 4, 0.35 },
                            { "GeForce RTX 4070", 0x10DE, true, 12, 32, 16, 3.6 },
                            { "Arc A750", 0x8086, true, 8, 16, 12, 1.5 },
                            { "Radeon RX 6600, 4 GB memory", 0x1002, true, 8, 4, 12, 1.45 } };
  for (const Pc& p : PCS) {  // the same steps with times worked out from this card's
    Scan t;
    t.card = p.card;
    t.maker = Scan::makerOf(p.maker);
    t.own = p.own;
    t.vram = p.vram;
    t.ram = p.ram;
    t.threads = p.threads;
    int n = t.guess();
    const int first = n;
    t.begin(n);
    for (int i = 0; i < 20000 && t.on; i++)
      if (const int c = t.tick(0.016, ms[n] / p.speed, px); c >= 0) n = c;
    // the highest level this PC would hold
    int right = 0;
    for (int i = 0; i <= t.most(); i++)
      if (ms[i] / p.speed < 1000 / 60.0) right = i;
    snprintf(b, sizeof b, "  %-34s %-7s first guess %-7s found %-7s %5.0f fps", p.card, t.maker.c_str(), S::LEVEL[first],
             S::LEVEL[n], 1000 * p.speed / ms[n]);
    say(b, !t.on && n <= right && n >= right - 1 && (n == 0 || ms[n] / p.speed < 1000 / 60.0));
  }
  {
    Scan t = s;
    const std::wstring f = docs + L"\\scan_test.txt";
    t.file = f;
    t.level = 3;
    t.area = 1440000;
    t.save();
    Scan u = s;
    const bool same = u.load(f) && u.level == 3 && u.area == 1440000;
    Scan v = s;
    v.card = "Another card";
    const bool other = !v.load(f) && v.level < 0;
    DeleteFileW(f.c_str());
    say("the same PC is known again, another card is not", same && other);
  }
  {
    Settings a;
    const std::wstring f = docs + L"\\scan_test.txt";
    if (FILE* h = _wfopen(f.c_str(), L"w")) {
      fputs("scale 0.67\nshadows 24\n", h);
      fclose(h);
    }
    a.load(f);
    DeleteFileW(f.c_str());
    Settings c;
    c.load(docs + L"\\no_such_file.txt");
    say("settings from before this are taken for the player's own, none are not", a.old && !c.old && c.on(S::AUTOPICK));
  }
  G.shot = docs + L"\\scan_said.png";
  scan.look(ctx);
  scan.say(s.words() + ".  Trying the quality for a few seconds", 5);
  turn();
  scan.saidFor = 0;
  G.setMenu(true);
  menuPage = S::PICTURE;
  turn();
  G.shot = docs + L"\\scan_menu.png";
  turn();
  G.setMenu(false);
  set_ = keep;
  G.give();
  return log;
}
