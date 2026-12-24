// The start menu: over pictures of the world the name of the game, the two games as cards, and a row of buttons. The settings,
// the shader packs and what is new open as a page in their place. Included by main.cpp.
#pragma once
#include "graphics_api.h"
#include "title_sand.h"
#include "ui.h"
#include "whats_new.h"
#include "../beach/settings.h"
#include "../beach/settings_rows.h"

struct StartMenu {
  enum Choice { NONE = -1, PLAY, SURVIVAL, SETTINGS_PAGE, PACKS_PAGE, NEWS_PAGE, QUIT, CHOICES };

  // SETTINGS_PAGE, PACKS_PAGE, NEWS_PAGE, or NONE: the two games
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

  // where the parts stand, for a window of W x H units
  struct Layout {
    int W, H, left, title, cards, cardW, cardH, row, bw;
    bool two;  // the buttons stand in two rows

    Layout(int W, int H) : W(W), H(H) {
      left = std::clamp(W / 15, 28, 120);
      cardW = std::min(350, (W - 2 * left - GAP) / 2);
      cardH = std::clamp(H / 4, 100, 224);
      two = cardW < 280;
      const int all = TITLE + cardH + GAP + (two ? 2 : 1) * (TALL + 12) + 50;
      title = std::max(8, (H - all) * 2 / 5);
      cards = title + TITLE;
      row = cards + cardH + GAP;
      const int n = two ? 2 : 4;
      bw = (2 * cardW + GAP - (n - 1) * 12) / n;
    }

    Box button(int i) const {
      if (i <= SURVIVAL) return { left + i * (cardW + GAP), cards, cardW, cardH };
      const int k = i - SETTINGS_PAGE, n = two ? 2 : 4;
      return { left + k % n * (bw + 12), row + k / n * (TALL + 12), bw, TALL };
    }

    UI::Page open() const {
      const int edge = std::clamp(H / 22, 12, 44), x = std::min(left, 64);
      return { x, edge, std::min(W - 2 * x, 1060), std::min(H - 2 * edge, 860) };
    }
  };

  void open(int p) {
    page = p;
    scroll = 0;
    if (p == PACKS_PAGE) settingsPage = Settings::PACKPAGE;
    else if (settingsPage == Settings::PACKPAGE) settingsPage = Settings::PICTURE;
    read();
  }

  // the settings as they lie on the disk
  void read() {
    if (settingsFile.empty()) return;
    set_ = Settings();
    set_.v[Settings::TARGET] = (float)std::clamp(screenHz, 60, 165);
    set_.load(settingsFile);
    // a file from before the game chose by itself: those numbers are yours
    if (set_.old) set_.v[Settings::AUTOPICK] = 0;
  }

  // draws everything; what was chosen: PLAY, SURVIVAL, QUIT or NONE. trouble: what went wrong, or null. place: what the
  // picture behind shows
  int draw(UI& ui, double now, bool started, const char* trouble, const char* place) {
    const int W = ui.wide(), H = ui.tall();
    const Layout l(W, H);
    int go = NONE;
    if (key == VK_ESCAPE) page = NONE;
    if (page == NONE) {
      // darker towards the name and the buttons, so they can be read over any picture
      ui.shade(0, 0, l.left + 2.7f * l.cardW + GAP, (float)H, 0.80f, 0);
      sand.draw(ui, "ATOMICS", l.left - 4.f, l.title - 14.f, now);
      ui.text((float)l.left, l.title + 104.f, "A whole planet of sand, water and stone. Dig it, build on it, blow it up.", UI::WHITE, 1, 1.1f);
      go = buttons(ui, l, started);
      footer(ui, l, place);
    } else if (page == NEWS_PAGE) news(ui, l.open());
    else settings(ui, l.open());
    if (trouble) {
      const int w = std::min(620, W - 60), h = ui.paragraph(0, 0, w - 74, trouble, UI::WHITE, 1, false);
      const float x = (W - w) / 2.f, y = (float)H - h - 60;
      ui.glass(x, y, (float)w, h + 30.f, 1);
      ui.sign(UI::BLAST, x + 18, y + 14, UI::CORAL);
      ui.paragraph((int)x + 54, (int)y + 16, w - 74, trouble, UI::WHITE);
    }
    key = 0;
    if (go == NEWS_PAGE || go == SETTINGS_PAGE || go == PACKS_PAGE) {
      open(go);
      return NONE;
    }
    return go;
  }

private:
  // the height of the name with the line under it, the room between the cards, and the height of a button
  static constexpr int TITLE = 158, GAP = 18, TALL = 50;
  TitleSand sand;
  int picked = PLAY, mouseX = -1, mouseY = -1, settingsPage = Settings::PICTURE, version = 0;
  bool keys = false;  // the arrows were used last, not the mouse
  int scroll = 0;

  int buttons(UI& ui, const Layout& l, bool started) {
    static constexpr const char* names[CHOICES] = { "Sandbox", "Survival", "Settings", "Shader packs", "What's new", "Quit" };
    static constexpr UI::Icon signs[CHOICES] = { UI::PLAY, UI::PLAY, UI::GEAR, UI::SPARK, UI::NEWS, UI::DOOR };
    const char* const about[] = { started ? "Back to where you were" : "Every power, every planet, no limits",
                                  "A small wild planet. Craft, hunt, build" };
    int go = NONE;
    if (const int step = key == VK_DOWN || key == VK_RIGHT || key == VK_TAB ? 1 : key == VK_UP || key == VK_LEFT ? CHOICES - 1 : 0) {
      picked = (picked + step) % CHOICES;
      keys = true;
    }
    if (key == VK_RETURN || key == VK_SPACE) go = picked;
    // the mouse takes over only when it moves
    const bool moved = ui.mx != mouseX || ui.my != mouseY;
    mouseX = ui.mx;
    mouseY = ui.my;
    if (moved) keys = false;
    for (int i = 0; i < CHOICES; i++) {
      const Box b = l.button(i);
      const float x = (float)b.x, w = (float)b.w, h = (float)b.h;
      const bool over = ui.over(x, (float)b.y, w, h);
      const uintptr_t id = 0x1530u + i;
      if (over && moved) picked = i;
      if (over && ui.mPressed) ui.active = id;
      const bool held = over && ui.mDown && ui.active == id;
      if (over && ui.mReleased && ui.active == id) go = i;
      const float g = ui.ease(id, over || keys && i == picked), y = b.y + (held ? 1.f : 0.f);
      if (i <= SURVIVAL) {
        // comes a little closer under the mouse
        const float zoom = 0.5f - 0.03f * g, high = zoom * std::min(1.f, 1.5f * h / w);
        if (ui.backTex[2 + i]) ui.roundPicture(x, y, w, h, 2 + i, 0.5f - zoom, 0.5f - high, 0.5f + zoom, 0.5f + high);
        else ui.round(x, y, w, h, UI::SHELF, 1, UI::LARGE);
        ui.roundPicture(x, y, w, h, -1, 0, 0, 1, 1, 0.92f);
        ui.edge(x, y, w, h, UI::mix(UI::LINE, UI::ACCENT, g), 0.7f + 0.3f * g, UI::LARGE);
        const bool room = ui.textW(about[i]) < w - 34;
        const float base = y + h - (room ? 72 : 52);
        ui.text(x + 18, base, names[i], UI::WHITE, 1, 2);
        if (room) ui.text(x + 18, base + 38, about[i], UI::WHITE, 0.92f);
        ui.ball(x + w - 36, base + 16, UI::PILL, UI::mix(UI::WHITE, UI::ACCENT, g));
        ui.ball(x + w - 36, base + 16, UI::PILL, UI::mix(UI::WHITE, UI::ACCENT, g));
        ui.sign(UI::RIGHT, x + w - 48, base + 4, UI::INK);
      } else {
        ui.round(x, y, w, h, UI::mix(UI::GLASS, UI::RAISED, g), 0.90f);
        ui.edge(x, y, w, h, UI::mix(UI::LINE, UI::ACCENT, g), 0.7f + 0.3f * g);
        const int tw = ui.textW(names[i]);
        const float from = x + std::max(10.f, (w - tw - 34) / 2);
        ui.sign(signs[i], from, y + (h - 24) / 2, UI::mix(UI::SOFT, UI::ACCENT, g));
        ui.text(from + 34, y + (h - ui.lineH + 3) / 2, names[i], UI::WHITE);
      }
      if (keys && i == picked) ui.edge(x - 4, y - 4, w + 8, h + 8, UI::WHITE, 1, UI::LARGE);
    }
    return go;
  }

  static void footer(UI& ui, const Layout& l, const char* place) {
    const float y = float(l.H - ui.lineH - 16);
    // the credit NVIDIA's DLSS licence asks for
    const std::string credit = std::string(NEWS[0].title) + "     NVIDIA DLSS by NVIDIA";
    ui.text((float)l.left, y, credit.c_str(), UI::WHITE, 0.8f);
    if (*place) {
      const float x = (float)l.W - l.left - ui.textW(place);
      ui.chip(x - 40, y - 7, ui.textW(place) + 54.f, ui.lineH + 13.f, 0.56f);
      ui.sign(UI::PEAKS, x - 32, y - 3, UI::ACCENT);
      ui.text(x, y, place, UI::WHITE);
    }
  }

  // the way back, in the lower corner of the rail
  void back(UI& ui, const UI::Page& p) {
    ui.cx = p.x + 14;
    ui.cy = p.y + p.h - 56;
    if (ui.button("Back (Esc)", false, p.rail - 28, 40, UI::BACK)) page = NONE;
  }

  void news(UI& ui, const UI::Page& p) {
    // the versions are the tabs
    std::vector<int> from;
    for (int i = 0; i < (int)std::size(NEWS); i++)
      if (!NEWS[i].text) from.push_back(i);
    ui.pageBegin(p, NEWS[from[version]].title, scroll);
    ui.cy += 4;
    for (int i = from[version] + 1; i < (int)std::size(NEWS) && NEWS[i].text; i++) {
      ui.text((float)ui.cx, (float)ui.cy, NEWS[i].title, UI::ACCENT, 1, 1.1f);
      ui.cy += ui.high[UI::SUB] + 4;
      ui.words(NEWS[i].text, UI::mix(UI::SOFT, UI::WHITE, 0.6f));
      ui.cy += 16;
    }
    ui.pageEnd(p, scroll, "README.md, beside Play.bat, explains every key and power.");
    ui.cy = p.y + 24;
    for (int k = 0; k < (int)from.size(); k++) {
      ui.cx = p.x + 14;
      if (ui.tab(NEWS[from[k]].title, UI::NEWS, k == version, p.rail - 28, 40)) {
        version = k;
        scroll = 0;
      }
    }
    back(ui, p);
  }

  void settings(UI& ui, const UI::Page& p) {
    using S = Settings;
    S& s = set_;
    const S was = s;
    const auto& api = graphics::choice;
    const int runs = api.want ? api.want : api.now ? api.now : api.found;
    ui.pageBegin(p, S::PAGE[settingsPage], scroll);
    const bool now = settingsPage == S::PACKPAGE
                         ? (shaderpack::page(ui, runs == graphics::VULKAN), false)
                         : settingsRows(ui, s, settingsPage, 0, "DLSS by NVIDIA. It needs an RTX card; on others the first kind is used.");
    ui.pageEnd(p, scroll, "Point at a setting to read what it does. Changes are saved at once.");
    static constexpr int LIST[] = { S::PICTURE, S::PACKPAGE, S::DETAIL, S::DISTANCE, S::LOOK, S::WEATHERPAGE, S::PHYSICS, S::CONTROLS, S::CHEATS };
    ui.cy = p.y + 24;
    const int tall = std::min(42, (p.h - 100) / (int)std::size(LIST) - 2);
    for (int k : LIST) {
      ui.cx = p.x + 14;
      if (ui.tab(S::PAGE[k], pageSign<UI>(k), k == settingsPage, p.rail - 28, tall)) {
        settingsPage = k;
        scroll = 0;
      }
    }
    back(ui, p);
    if (now) {
      // your own choice stays
      if (s.graded(was) && s.on(S::AUTOPICK) == was.on(S::AUTOPICK)) s.v[S::AUTOPICK] = 0;
      s.dirty = true;
    }
    if (s.dirty && !ui.mDown && !settingsFile.empty()) {
      s.save();
      changed = true;
    }
  }
};
