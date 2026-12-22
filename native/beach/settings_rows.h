// The rows of the settings pages: the same in the Esc menu (menu.inc) and in the start menu (src/start_menu.h), which draw with
// different kinds of UI.
#pragma once

// the six quality levels. True when one was pressed
template <class U>
bool levelRow(U& ui, Settings& s) {
  bool changed = false;
  const int l = s.level(), w = std::min(82, (ui.cw - 36) / Settings::LEVELS);
  for (int k = 0; k < Settings::LEVELS; k++)
    if (ui.button(Settings::LEVEL[k], k == l, w)) {
      s.preset(k);
      changed = true;
    }
  ui.newline();
  return changed;
}

// everything of one page that is a number. cells: how wide the simulated ground is now, 0 before it is there. dlss: what to say
// when DLSS is chosen. True when something changed
template <class U>
bool settingsRows(U& ui, Settings& s, int page, int cells, const char* dlss) {
  using S = Settings;
  bool changed = false;
  // a button that begins a new row when this one is full
  auto button = [&](const char* name, bool is, int w) {
    if (ui.cx > ui.cx0() && ui.cx + w > ui.cx0() + ui.cw) ui.newline();
    const bool press = ui.button(name, is, w);
    changed |= press;
    return press;
  };
  if (page == S::PICTURE) {
    int m = std::clamp((int)s[S::UPSCALER], 0, 3);
    static const std::vector<std::string> names(S::UPNAME, S::UPNAME + 4);
    if (ui.choice("Upscaler", m, names)) {
      s.v[S::UPSCALER] = (float)m;
      changed = true;
    }
    if (m == 3) ui.label(dlss);
    for (int k = 0; k < S::MODES; k++) {
      const bool is = !s.on(S::AUTO) && std::fabs(s[S::SCALE] - S::MODESCALE[k]) < 0.004f;
      if (button(S::MODE[k], is, 118)) {
        s.v[S::SCALE] = S::MODESCALE[k];
        s.v[S::AUTO] = 0;
      }
    }
    ui.newline();
    ui.cy += 2;
  }
  if (page == S::WEATHERPAGE) {
    for (int k = 0; k < 5; k++)
      if (button(S::SKIES[k], (int)s[S::WEATHER] == k, k ? 84 : 150)) s.v[S::WEATHER] = (float)k;
    ui.newline();
    ui.cy += 4;
  }
  if (page == S::DISTANCE) {
    if (button("ULTRA RENDER DISTANCE", false, 230))
      for (int i = 0; i < S::COUNT; i++)
        if (S::D[i].page == S::DISTANCE) s.v[i] = S::D[i].level[5];
    if (button("Back to usual", false, 130)) s.normal(S::DISTANCE);
    ui.newline();
  }
  for (int i = 0; i < S::COUNT; i++) {
    const S::Def& d = S::D[i];
    if (d.page != page || d.kind == S::CHOICE) continue;
    float& v = s.v[i];
    if (d.kind == S::CHECK) {
      bool b = v > 0.5f;
      if (ui.checkbox(d.name, b)) changed = true;
      v = b;
      ui.cy += 3;
    } else {
      const bool percent = d.kind == S::PERCENT;
      const float by = percent ? 100.f : 1.f;
      float p = v * by;
      ui.keyFor = &v;
      if (ui.sliderF(d.name, p, d.lo * by, d.hi * by, percent ? "%.0f %%" : d.kind == S::WHOLE ? "%.0f" : "%.2f")) {
        v = d.kind == S::SLIDER ? p : std::round(p) / by;
        changed = true;
        if (i == S::SCALE) s.v[S::AUTO] = 0;
      }
      ui.keyFor = nullptr;
    }
    if (i == S::AREA) {
      const int n = S::cellsFor(v);
      ui.labelf(n == cells || !cells ? "  %.1f m: %d x %d cells, about %.0f MB on the card"
                                     : "  %.1f m from the next start: %d x %d cells, about %.0f MB on the card, frames cost more",
                n * 0.05f, n, n, n * (double)n * 16 * 15 / 1e6 + 25.0 * n * n * 4 / 1e6);
    }
  }
  if (page == S::PHYSICS) {
    static constexpr struct {
      const char* n;
      float g;
    } P[] = { { "Earth", 9.81f }, { "Moon", 1.62f }, { "Mars", 3.71f }, { "Jupiter", 24.8f }, { "None", 0 } };

    for (auto& p : P)
      if (button(p.n, std::fabs(s[S::GRAVITY] - p.g) < 0.02f, 76)) s.v[S::GRAVITY] = p.g;
    ui.newline();
  }
  return changed;
}
