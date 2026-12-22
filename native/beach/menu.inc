// The Esc menu: opening and closing it, its pages, what its numbers do to the picture, and the showcase. The numbers themselves
// are in settings.h. Part of struct Game (game.h).

// ---- the Esc menu. Some of its numbers live in the game, where the editor changes them too: take() fetches those, give()
// hands all of them out
void Game::take() {
  float* v = set_.v;
  v[Settings::WAVES] = waves;
  v[Settings::SPEED] = speedOfTime;
  v[Settings::SOAK] = soak;
  v[Settings::BRIGHT] = exposure;
  v[Settings::SHARP] = picture.sharpen;
  v[Settings::AUTO] = picture.mode == 0;
  if (picture.mode > 0 && picture.mode < Picture::N) v[Settings::SCALE] = Picture::SIZE[picture.mode];
}

void Game::give() {
  const Settings& s = set_;
  waves = s[Settings::WAVES];
  speedOfTime = s[Settings::SPEED];
  soak = s.on(Settings::SOAK);
  exposure = s[Settings::BRIGHT];
  picture.sharpen = s[Settings::SHARP];
  picture.mode = s.on(Settings::AUTO) ? 0 : Picture::N;
  picture.target = s[Settings::TARGET];
}

void Game::setMenu(bool on) {
  if (on == menuOpen) return;
  menuOpen = on;
  in.loose = endHeld = false;
  ui.mDown = ui.mPressed = ui.mReleased = false;
  in.left = in.right = in.turn = false;
  if (on) {
    take();
    capture(false);
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(hwnd, &p);
    ui.mx = p.x - ctx.boxX;
    ui.my = p.y - ctx.boxY;
  } else {
    give();
    set_.save();
    if (!editing && !testing) capture(true);
  }
}

void Game::options(Globals& g) {
  const Settings& s = set_;
  using S = Settings;
  const float steps = std::max(1.f, s[S::SHADOWS]), reach = s[S::GRASS];
  const float o[8][4] = { { grav(), s[S::SLOPE], s[S::DUST], s[S::THROW] },
                          { s[S::SHADOWS], std::pow(1.45f, 12 / steps), s[S::AO], s[S::AOQ] },
                          { s[S::REFLECT], s[S::REFLECTQ], s[S::RAYS], s[S::RAYSQ] },
                          { s[S::MIST], cover(), s[S::CLOUDQ], s[S::UPSCALER] > 2.5f ? 0.f : s[S::UPSCALER] },
                          { s[S::VIEW], s[S::MESH], s[S::TREES], 256 },
                          { reach, s[S::BUSHES], s[S::BOUNCE], s[S::WATERQ] },
                          { blastAt.x, blastAt.y, blastAt.z, blast },
                          { s[S::CONTRAST], s[S::COLOUR], s[S::WARM], s[S::VIGNETTE] } };
  memcpy(g.opt, o, sizeof o);
  g.lens[0] = 0.014f * s[S::FOCUS];
  g.opt[8][2] = waveHigh;
  g.opt[8][3] = s[S::CLOUDS];
  blast = 0;
  if (pulling) {
    g.opt[6][0] = pullAt.x;
    g.opt[6][1] = pullAt.y;
    g.opt[6][2] = pullAt.z;
    g.opt[6][3] = -1;
  }
  cloudNumbers(g);
  skyNumbers(g);
  beach.SEG = (int)s[S::MESH];
  beach.maxSteps = (int)s[S::STEPS];
  beach.treesTo = s[S::TREES];
  beach.grassGroups = (int)std::ceil(reach / 0.28f / 4);
  beach.bushGroups = (int)std::ceil(s[S::BUSHES] / 0.8f / 4);
}

void Game::menu(int W, int H) {
  using S = Settings;
  Settings& s = set_;
  const Settings was = s;
  const int w = std::min(700, W - 16), h = std::min(21 * (ui.lineH + 7) + 34, H - 16), x = 8, y = std::max(8, (H - h) / 2),
            rail = 150;
  ui.panel(x, y, w, h);
  ui.rect((float)x + rail, (float)y + 14, 1, h - 28.f, UI::LINE.r, UI::LINE.g, UI::LINE.b);
  bool changed = false;
  ui.text(x + 16.f, y + 13.f, "SETTINGS", 0.95f, 0.97f, 0.99f, 1, 1.2f, 1);
  ui.divider(x + 16.f, y + 43.f, rail - 32.f);
  for (int p = 0; p < S::PAGES; p++) {
    ui.cx = x + 14;
    ui.cy = y + 58 + p * (ui.lineH + 11);
    if (ui.button(S::PAGE[p], p == menuPage, rail - 28)) menuPage = p;
  }
  ui.cx = x + 14;
  ui.cy = y + h - 2 * (ui.lineH + 11) - 10;
  if (ui.button("Main menu", false, rail - 28)) {
    setMenu(false);
    capture(false);
    wantMenu = true;
    return;
  }
  ui.cx = x + 14;
  ui.cy = y + h - (ui.lineH + 11) - 10;
  if (ui.button("Resume (Esc)", true, rail - 28)) {
    setMenu(false);
    return;
  }
  ui.panelX = x + rail + 4;
  ui.cx = ui.cx0();
  ui.cw = w - rail - 36;
  ui.cy = y + 16;
  ui.labelW = 214;
  const int l = s.level(), bw = std::min(82, (ui.cw - 36) / 6);
  for (int k = 0; k < S::LEVELS; k++)
    if (ui.button(S::LEVEL[k], k == l, bw)) {
      s.preset(k);
      changed = true;
    }
  ui.newline();
  ui.labelf("%s   %u x %u shown at %u x %u   %.0f fps   card %.1f ms", l < 0 ? "Your own mixture" : S::LEVEL[l], ctx.low.width,
            ctx.low.height, ctx.size.width, ctx.size.height, fps, ctx.ms[0] + ctx.ms[1] + ctx.ms[2] + ctx.ms[3] + ctx.ms[4]);
  ui.cy += 6;
  if (menuPage == S::PICTURE) {
    ui.label(scan.words().c_str());
    int m = std::clamp((int)s[S::UPSCALER], 0, 3);
    static const std::vector<std::string> names(S::UPNAME, S::UPNAME + 4);
    if (ui.choice("Upscaler", m, names)) {
      s.v[S::UPSCALER] = (float)m;
      changed = true;
    }
    if (m == 3)
      ui.label(ctx.dlss.ready ? "DLSS by NVIDIA. Native is DLAA; it draws no larger than the window."
                              : ("No DLSS: " + ctx.dlss.why + ". Using the first kind.").c_str());
    for (int k = 0; k < S::MODES; k++) {
      if (k == 4) ui.newline();
      const bool is = !s.on(S::AUTO) && std::fabs(s[S::SCALE] - S::MODESCALE[k]) < 0.004f;
      if (ui.button(S::MODE[k], is, 118)) {
        s.v[S::SCALE] = S::MODESCALE[k];
        s.v[S::AUTO] = 0;
        changed = true;
      }
    }
    ui.newline();
    ui.cy += 2;
  }
  if (menuPage == S::WEATHERPAGE) {
    for (int k = 0; k < 5; k++) {
      if (ui.button(S::SKIES[k], (int)s[S::WEATHER] == k, k ? 84 : 150)) {
        s.v[S::WEATHER] = (float)k;
        changed = true;
      }
    }
    ui.newline();
    ui.cy += 4;
  }
  if (menuPage == S::DISTANCE) {
    if (ui.button("ULTRA RENDER DISTANCE", false, 230)) {
      for (int i = 0; i < S::COUNT; i++)
        if (S::D[i].page == S::DISTANCE) s.v[i] = S::D[i].level[5];
      changed = true;
    }
    if (ui.button("Back to usual", false, 130)) {
      s.normal(S::DISTANCE);
      changed = true;
    }
    ui.newline();
  }
  for (int i = 0; i < S::COUNT; i++) {
    const S::Def& d = S::D[i];
    if (d.page != menuPage || d.kind == S::CHOICE) continue;
    float& v = s.v[i];
    if (d.kind == S::CHECK) {
      bool b = v > 0.5f;
      if (ui.checkbox(d.name, b)) changed = true;
      v = b;
      ui.cy += 3;
    } else if (d.kind == S::PERCENT) {
      float p = v * 100;
      ui.keyFor = &v;
      if (ui.sliderF(d.name, p, d.lo * 100, d.hi * 100, "%.0f %%")) {
        v = std::round(p) / 100;
        changed = true;
        if (i == S::SCALE) s.v[S::AUTO] = 0;
      }
      ui.keyFor = nullptr;
    } else {
      float p = v;
      ui.keyFor = &v;
      if (ui.sliderF(d.name, p, d.lo, d.hi, d.kind == S::WHOLE ? "%.0f" : "%.2f")) {
        v = d.kind == S::WHOLE ? std::round(p) : p;
        changed = true;
      }
      ui.keyFor = nullptr;
    }
    if (i == S::AREA) {
      const int n = S::cellsFor(v);
      ui.labelf(n == (beach.N) ? "  %.1f m: %d x %d cells, about %.0f MB on the card"
                               : "  %.1f m from the next start: %d x %d cells, about %.0f MB on the card, frames cost more",
                n * 0.05f, n, n, n * (double)n * 16 * 15 / 1e6 + 25.0 * n * n * 4 / 1e6);
    }
  }
  if (menuPage == S::RECORDPAGE) {
    int q = (int)s[S::RECRATE], z = (int)s[S::RECSIZE];
    static const std::vector<std::string> rates{ "24", "30", "60", "120" },
        sizes(Recorder::SIZE, Recorder::SIZE + Recorder::SIZES);
    if (ui.choice("Frames a second", q, rates)) {
      s.v[S::RECRATE] = (float)q;
      changed = true;
    }
    if (ui.choice("Size of the film", z, sizes)) {
      s.v[S::RECSIZE] = (float)z;
      changed = true;
    }
    {
      int at = filmPlace.now_();
      if (ui.dropdown("Save to", at, filmPlace.names, filmPlace.open) && !testing) {
        filmPlace.pick(hwnd, at);
        ui.mDown = ui.mPressed = ui.mReleased = false;
      }
      ui.labelf("  %s   %.0f GB free", FilmPlace::shown(filmPlace.at).c_str(), filmPlace.freeGB);
    }
    ui.cy += 6;
    if (ui.button(filmer.busy ? "Finishing the last film..." : "RECORD (F9)", true, 230) && !filmer.busy) {
      setMenu(false);
      filmAsked = true;
      return;
    }
    if (ui.button("Open the folder", false, 150)) {
      const std::wstring& d = filmPlace.at;
      CreateDirectoryW(d.c_str(), nullptr);
      ShellExecuteW(nullptr, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    ui.newline();
    ui.label("The game slows down while it records, and waits for every picture.");
    ui.label("The film plays at full speed and never stutters. F9 or Esc stops.");
    ui.label("You hear nothing meanwhile: the sound is in the film.");
    if (const std::string t = filmer.said(); !t.empty()) {
      ui.cy += 4;
      ui.label(t.c_str());
    }
  }
  if (menuPage == S::LOOK) changed |= ui.sliderF("Time of day", sunAngle, 0.f, 6.28f);
  if (menuPage == S::PHYSICS) {
    const struct {
      const char* n;
      float g;
    } P[] = { { "Earth", 9.81f }, { "Moon", 1.62f }, { "Mars", 3.71f }, { "Jupiter", 24.8f }, { "None", 0 } };

    for (auto& p : P)
      if (ui.button(p.n, std::fabs(s[S::GRAVITY] - p.g) < 0.02f, 76)) {
        s.v[S::GRAVITY] = p.g;
        changed = true;
      }
    ui.newline();
  }
  if (menuPage == S::WEATHERPAGE) {
    ui.labelf("Now: %s, wind %.0f m/s", S::SKIES[kind], windy());
    ui.label("K goes to the next kind of weather while you play.");
  }
  if (menuPage == S::SHOWCASE) showcase();
  else if (menuPage == S::POWERPAGE) powerPage();
  else if (menuPage != S::DISTANCE) {
    ui.cy += 4;
    if (ui.button("Put this page back to normal", false)) {
      s.normal((S::Page)menuPage);
      changed = true;
    }
  }
  ui.labelW = 130;
  if (changed) {
    if (s.graded(was)) {
      s.v[S::AUTOPICK] = 0;
      scan.on = false;
    } else if (s.on(S::AUTOPICK) != was.on(S::AUTOPICK)) {
      scan.on = false;
      if (s.on(S::AUTOPICK)) {
        const int from = std::max(0, scan.level >= 0 ? scan.level : scan.guess());
        s.preset(from);
        s.v[S::AREA] = S::D[S::AREA].normal; /* the widest ground costs more than any level gives back */
        scan.begin(from);
      }
    }
    s.dirty = true;
    give();
  }
}

void Game::showcase() {
  if (!beach.live()) {
    ui.label("Come down to the ground first.");
    return;
  }
  ui.label("These happen at the spot you look at.");
  auto go = [&](const char* n, int what) {
    if (ui.button(n, true, 168)) {
      setMenu(false);
      show(what);
    }
  };
  go("Row of blasts", BLASTS);
  go("Giant wave", TIDE);
  ui.newline();
  go("Crate tower", TOWER);
  go("Crate wall", WALL);
  ui.newline();
  go("Rain of rocks", ROCKRAIN);
  go("Rain of balls", BALLRAIN);
  ui.newline();
  go("Clear it all away", CLEARALL);
  ui.newline();
  Settings& s = set_;
  bool c = false;
  ui.label("Time:");

  const struct {
    const char* n;
    float v;
  } T[] = { { "Normal", 1 }, { "Slow", 0.25f }, { "Very slow", 0.08f } };

  for (auto& t : T)
    if (ui.button(t.n, std::fabs(speedOfTime - t.v) < 0.01f, 96)) {
      s.v[Settings::SPEED] = t.v;
      c = true;
    }
  ui.newline();
  ui.label("Gravity:");

  const struct {
    const char* n;
    float v;
  } Gv[] = { { "Earth", 9.81f }, { "Moon", 1.62f }, { "None", 0 } };

  for (auto& t : Gv)
    if (ui.button(t.n, std::fabs(s[Settings::GRAVITY] - t.v) < 0.02f, 96)) {
      s.v[Settings::GRAVITY] = t.v;
      c = true;
    }
  ui.newline();
  ui.sliderF("Blast strength", s.v[Settings::BLAST], 0.2f, 3);
  ui.label("H blast   B ball   C crate   R rock   G wave");
  ui.label("Alt with a clump in your hand: pull it out long");
  if (c) {
    s.dirty = true;
    give();
  }
}
