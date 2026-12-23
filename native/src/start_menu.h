// The start menu: over pictures of the world a column of buttons on the left, and beside it the page that is open: what is
// new, or the settings. Included by main.cpp.
#pragma once
#include "ui.h"
#include "whats_new.h"
#include "../beach/settings.h"
#include "../beach/settings_rows.h"

struct StartMenu {
  enum Choice { NONE = -1, PLAY, SURVIVAL, NEWS_PAGE, SETTINGS_PAGE, QUIT, CHOICES };

  // NEWS_PAGE, SETTINGS_PAGE, or NONE: only the picture
  int page = NONE;
  // a key pressed since the last picture
  int key = 0;
  // the game must read the settings again
  bool changed = false;
  // empty in a test run: then nothing is read or written
  std::wstring settingsFile;
  int screenHz = 60;

  struct Box {
    int x, y, w, h;
  };

  // where the parts stand. In a narrow window an open page takes the place of the buttons
  struct Layout {
    int left, top, tall, wide;
    bool narrow;
    Box page;

    Layout(int W, int H) {
      narrow = W < 900;
      left = narrow ? 20 : std::clamp(W / 20, 40, 110);
      wide = std::min(300, W - 2 * left);
      tall = std::clamp(std::min(H / 13, (H - TITLE - 50) / CHOICES - GAP), 24, 58);
      top = std::max(6, (H - TITLE - CHOICES * (tall + GAP) - 50) * 2 / 5);
      const int x = narrow ? 8 : left + wide + 36, edge = narrow ? 8 : 40;
      page = { x, edge, std::min(W - x - edge, 780), std::min(H - 2 * edge, 700) };
      page.y = (H - page.h) / 2;
    }

    Box button(int i) const { return { left, top + TITLE + i * (tall + GAP), wide, tall }; }
  };

  void open(int p) {
    page = p;
    opened = seconds;
    scroll = 0;
    if (p != SETTINGS_PAGE || settingsFile.empty()) return;
    set_ = Settings();
    set_.v[Settings::TARGET] = (float)std::clamp(screenHz, 60, 165);
    set_.load(settingsFile);
    // a file from before the game chose by itself: those numbers are yours
    if (set_.old) set_.v[Settings::AUTOPICK] = 0;
  }

  // draws everything; what was chosen: PLAY, SURVIVAL, QUIT or NONE. trouble: what went wrong, or null. place: what the
  // picture behind shows
  int draw(UI& ui, int W, int H, double now, bool started, const char* trouble, const char* place) {
    const float dt = (float)std::clamp(now - seconds, 0.0, 0.1);
    seconds = now;
    const Layout l(W, H);
    const bool nav = !l.narrow || page == NONE;
    // darker towards the buttons, so they can be read over any picture
    ui.shade(0, 0, std::min((float)W, l.left + l.wide * 1.9f), (float)H, 0.80f, 0);
    int go = NONE;
    if (key == VK_ESCAPE) page = NONE;
    if (nav) {
      title(ui, l);
      go = buttons(ui, l, dt, started);
    }
    if (page != NONE) panel(ui, l);
    // the credit NVIDIA's DLSS licence asks for
    const auto S = UI::SOFT, R = UI::ACCENT;
    const float foot = (float)H - ui.lineH - 10;
    if (nav) ui.text((float)l.left, foot, "NVIDIA DLSS by NVIDIA", S.r * 0.85f, S.g * 0.85f, S.b * 0.85f);
    if (page == NONE && !l.narrow && *place) {
      const float x = (float)W - l.left - ui.textW(place);
      ui.chip(x - 12, foot - 6, ui.textW(place) + 24.f, ui.lineH + 12.f, 0.4f);
      ui.text(x, foot, place, UI::WHITE.r, UI::WHITE.g, UI::WHITE.b);
    }
    if (trouble) {
      const float w = (float)ui.textW(trouble) + 24, y = foot - ui.lineH - 16;
      ui.chip(l.left - 12.f, y - 6, w, ui.lineH + 12.f, 0.85f);
      ui.text((float)l.left, y, trouble, R.r, R.g, R.b);
    }
    key = 0;
    if (go == NEWS_PAGE || go == SETTINGS_PAGE) {
      if (page == go) page = NONE;
      else open(go);
      return NONE;
    }
    return go;
  }

private:
  // the height of the name and the line under it, and the room between two buttons
  static constexpr int TITLE = 148, GAP = 10;
  int picked = PLAY, mouseX = -1, mouseY = -1, settingsPage = Settings::PICTURE;
  int scroll = 0;
  float lit[CHOICES] = {};
  double seconds = 0, opened = 0;

  static void title(UI& ui, const Layout& l) {
    const auto T = UI::WHITE, A = UI::ACCENT;
    const float x = (float)l.left;
    ui.text(x - 3, (float)l.top, "ATOMICS", T.r, T.g, T.b, 1, 3, 6);
    ui.text(x, l.top + 76.f, "PHYSICS SANDBOX", A.r, A.g, A.b, 1, 1.2f, 5);
    ui.divider(x, l.top + 116.f, (float)l.wide, 0);
  }

  int buttons(UI& ui, const Layout& l, float dt, bool started) {
    const char* const names[CHOICES] = { "Sandbox", "Survival", "What's new", "Settings", "Quit" };
    const char* const about[] = { started ? "Back to where you were" : "Planets, powers and physics", "Craft, hunt, build and dig" };
    int go = NONE;
    if (key == VK_DOWN) picked = (picked + 1) % CHOICES;
    if (key == VK_UP) picked = (picked + CHOICES - 1) % CHOICES;
    if (key == VK_RETURN) go = picked;
    // the mouse takes over only when it moves
    const bool moved = ui.mx != mouseX || ui.my != mouseY;
    mouseX = ui.mx;
    mouseY = ui.my;
    for (int i = 0; i < CHOICES; i++) {
      const Box b = l.button(i);
      const float x = (float)b.x, y = (float)b.y, w = (float)b.w, h = (float)b.h;
      const bool over = ui.over(x, y, w, h);
      const uintptr_t id = 0x1530u + i;
      if (over && moved) picked = i;
      if (over && ui.mPressed) ui.active = id;
      const bool held = over && ui.mDown && ui.active == id;
      if (over && ui.mReleased && ui.active == id) go = i;
      lit[i] += ((i == picked || i == page ? 1.f : 0.f) - lit[i]) * std::min(1.f, dt * 14);
      const float g = lit[i];
      const auto A = UI::ACCENT, T = UI::WHITE;
      if (i <= SURVIVAL) {
        const float k = 0.80f + 0.20f * g - (held ? 0.12f : 0.f);
        // the wild one is green
        const UI::Col C = i == PLAY ? A : UI::Col{ 0.56f, 0.80f, 0.42f };
        ui.round(x, y, w, h, { C.r * k, C.g * k, C.b * k }, 1, 1);
        const float two = ui.high[UI::HEAD] + (float)ui.lineH;
        const bool room = h > two + 2 && ui.textW(about[i]) < w - 30;
        ui.text(x + 24, y + (h - (room ? two : ui.high[UI::HEAD])) / 2, names[i], 0.02f, 0.05f, 0.08f, 1, 2);
        if (room) ui.text(x + 24, y + (h + two) / 2 - ui.lineH - 1, about[i], 0.03f, 0.08f, 0.10f, 0.85f);
        continue;
      }
      ui.round(x, y, w, h, UI::GLASS, 0.72f, 1);
      ui.round(x, y, w, h, A, 0.16f * g + (held ? 0.10f : 0.f), 1);
      ui.edge(x, y, w, h, UI::LINE, 0.8f, 1);
      ui.edge(x, y, w, h, A, 0.85f * g, 1);
      ui.text(x + 24 + 6 * g, y + (h - ui.high[UI::SUB]) / 2, names[i], T.r, T.g, T.b, 0.86f + 0.14f * g, 1.2f);
    }
    return go;
  }

  // text broken into lines of at most w dots; moves ui.cy below it
  static void paragraph(UI& ui, const char* text, int w) {
    std::string line, word;
    auto put = [&] {
      const std::string longer = line.empty() ? word : line + " " + word;
      if (!line.empty() && ui.textW(longer.c_str()) > w) {
        ui.label(line.c_str());
        line = word;
      } else line = longer;
      word.clear();
    };
    for (const char* c = text; *c; c++)
      if (*c == ' ') put();
      else word += *c;
    put();
    ui.label(line.c_str());
  }

  void panel(UI& ui, const Layout& l) {
    // slides in from the right
    const float in = std::min(1.f, float(seconds - opened) / 0.22f), late = (1 - in) * (1 - in);
    Box b = l.page;
    b.x += int(late * 40);
    const auto T = UI::WHITE;
    ui.panel(b.x, b.y, b.w, b.h);
    ui.text(b.x + 26.f, b.y + 20.f, page == NEWS_PAGE ? "What's new" : "Settings", T.r, T.g, T.b, 1, 2);
    ui.divider(b.x + 26.f, b.y + 62.f, b.w - 52.f, 0);
    ui.cx = b.x + b.w - 26 - 70;
    ui.cy = b.y + 22;
    if (ui.button("Back", false, 70)) {
      page = NONE;
      return;
    }
    ui.panelX = b.x + 16;
    ui.cx = ui.cx0();
    ui.cw = b.w - 60;
    ui.cy = b.y + 76;
    if (page == SETTINGS_PAGE) settingsTabs(ui);
    // what does not fit is reached with the mouse wheel
    const int from = ui.cy, till = b.y + b.h - 16;
    ui.clipped = true;
    ui.clipX0 = b.x + 8.f;
    ui.clipX1 = b.x + b.w - 8.f;
    ui.clipY0 = (float)from;
    ui.clipY1 = (float)till;
    ui.cy = from + 6 - scroll;
    if (page == NEWS_PAGE) news(ui);
    else settings(ui);
    ui.clipped = false;
    const int most = std::max(0, ui.cy + scroll + 8 - till);
    scroll = std::clamp(scroll - ui.wheel * 60, 0, most);
    if (most) {
      const float h = float(till - from), bar = std::max(24.f, h * h / (h + most));
      ui.rect(b.x + b.w - 14.f, from + (h - bar) * scroll / most, 3, bar, UI::ACCENT.r, UI::ACCENT.g, UI::ACCENT.b, 0.8f);
    }
  }

  static void news(UI& ui) {
    const int x = ui.cx0();
    const auto T = UI::WHITE, A = UI::ACCENT;
    bool first = true;
    for (const News& n : NEWS) {
      ui.cx = x;
      if (!n.text) {
        if (!first) ui.cy += 14;
        ui.text((float)x, (float)ui.cy, n.title, A.r, A.g, A.b, 1, 1.2f, 1);
        ui.cy += ui.high[UI::SUB] + 8;
      } else {
        ui.rect((float)x, ui.cy + 3.f, 3, ui.lineH - 6.f, A.r, A.g, A.b);
        ui.cx = x + 16;
        ui.label(n.title, T.r, T.g, T.b);
        paragraph(ui, n.text, ui.cw - 16);
        ui.cy += 8;
      }
      first = false;
    }
    ui.cx = x;
  }

  void settingsTabs(UI& ui) {
    for (int p = 0; p <= Settings::CONTROLS; p++) {
      const int w = ui.textW(Settings::PAGE[p]) + 24;
      if (ui.cx > ui.cx0() && ui.cx + w > ui.cx0() + ui.cw) ui.newline();
      if (ui.button(Settings::PAGE[p], p == settingsPage, w)) {
        settingsPage = p;
        scroll = 0;
      }
    }
    ui.newline();
  }

  void settings(UI& ui) {
    Settings& s = set_;
    const Settings was = s;
    ui.labelW = 214;
    ui.label("Quality of everything together:");
    bool now = levelRow(ui, s);
    now |= settingsRows(ui, s, settingsPage, 0, "DLSS by NVIDIA. It needs an RTX card; on others the first kind is used.");
    if (settingsPage != Settings::DISTANCE) {
      ui.cy += 4;
      if (ui.button("Put this page back to normal", false)) {
        s.normal((Settings::Page)settingsPage);
        now = true;
      }
      ui.newline();
    }
    ui.labelW = 130;
    if (now) {
      // your own choice stays
      if (s.graded(was)) s.v[Settings::AUTOPICK] = 0;
      s.dirty = true;
    }
    if (s.dirty && !ui.mDown && !settingsFile.empty()) {
      s.save();
      changed = true;
    }
  }
};
