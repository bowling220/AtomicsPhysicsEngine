// Which shader pack is used: packs for Iris and OptiFine lie in the folder shaderpacks, next to Play.bat, as they were
// downloaded. The settings pages of the start menu and of the Esc menu choose one; the game reads it (beach/pack/).
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "graphics_api.h"

namespace shaderpack {

struct Choice {
  std::string name;  // of the file or folder, UTF-8; empty: none
  std::string profile;  // one of the pack's own quality levels; empty: as it comes
  std::vector<std::string> there, profiles;  // packs in the folder; levels of the one in use
  std::string news;  // how it stands with it
  int turn = 0;  // goes up with every change
  std::filesystem::path folder, file;

  static std::string utf8(const std::filesystem::path& p) {
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
  }

  static std::wstring wide(const std::string& s) {
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size());
    return w;
  }

  std::filesystem::path path() const { return folder / wide(name); }

  void load(const std::filesystem::path& saves) {
    folder = saves / ".." / "shaderpacks";
    file = saves / "shaderpack.txt";
    std::error_code e;
    std::filesystem::create_directories(folder, e);
    if (FILE* f = _wfopen(file.c_str(), L"rb")) {
      char b[1024];
      std::string* to[2] = { &name, &profile };
      for (std::string* s : to)
        if (fgets(b, sizeof b, f)) {
          *s = b;
          while (!s->empty() && (s->back() == '\n' || s->back() == '\r')) s->pop_back();
        }
      fclose(f);
    }
    look();
  }

  void look() {
    there.clear();
    std::error_code e;
    for (auto& x : std::filesystem::directory_iterator(folder, e)) {
      const bool zip = x.is_regular_file(e) && _wcsicmp(x.path().extension().c_str(), L".zip") == 0;
      if (zip || std::filesystem::is_directory(x.path() / "shaders", e)) there.push_back(utf8(x.path().filename()));
      else if (x.is_directory(e))  // unpacked into a folder of its own name
        for (auto& y : std::filesystem::directory_iterator(x.path(), e))
          if (std::filesystem::is_directory(y.path() / "shaders", e))
            there.push_back(utf8(x.path().filename()) + "/" + utf8(y.path().filename()));
    }
    std::sort(there.begin(), there.end());
    if (!name.empty() && std::find(there.begin(), there.end(), name) == there.end()) take("", "");
  }

  void take(const std::string& n, const std::string& p) {
    if (n != name) profiles.clear();
    name = n;
    profile = p;
    news = "";
    turn++;
    save();
  }

  void save() const {
    if (file.empty()) return;
    if (FILE* f = _wfopen(file.c_str(), L"wb")) {
      fprintf(f, "%s\n%s\n", name.c_str(), profile.c_str());
      fclose(f);
    }
  }
};

inline Choice choice;

inline void show(const wchar_t* what) { ShellExecuteW(nullptr, L"open", what, nullptr, nullptr, SW_SHOWNORMAL); }

// the page of the settings, in the start menu and in the Esc menu, which draw with different kinds of UI
template <class U>
void page(U& ui, bool vulkan) {
  Choice& c = choice;
  static ULONGLONG looked = 0;
  if (GetTickCount64() - looked > 1000) {
    looked = GetTickCount64();
    c.look();
  }
  auto tell = [&](int y, const char* text) {
    if (ui.over(ui.cx0() - 10.f, (float)y, ui.cw + 20.f, float(ui.cy - y))) ui.tip = text;
  };
  if (!vulkan) {
    const int y = ui.cy, h = 58;
    ui.round((float)ui.cx, (float)y, (float)ui.cw, (float)h, U::SHELF);
    ui.text(ui.cx + 16.f, y + (h - ui.lineH + 3) / 2.f, "Shader packs work with Vulkan only.", U::WHITE);
    ui.cx += ui.cw - 156;
    ui.cy += 13;
    if (ui.button("Use Vulkan", true, 140)) {
      graphics::choice.want = graphics::VULKAN;
      graphics::choice.save();
    }
    ui.cx = ui.cx0();
    ui.cy = y + h + 12;
  }
  if (graphics::choice.now && graphics::choice.now != graphics::VULKAN && graphics::choice.want == graphics::VULKAN)
    ui.label("Vulkan is chosen. Close the game and start it again.", U::ACCENT);

  ui.heading("Get a pack");
  // text beside a number, with a button at its right end
  auto step = [&](const char* number, const char* text, const char* does, int sign) {
    const int y = ui.cy, bw = does ? 190 : 0,
              h = std::max(44, ui.paragraph(0, 0, ui.cw - 44 - (bw ? bw + 20 : 0), text, U::WHITE, 1, false) + 12);
    ui.ball(ui.cx + 14.f, y + 16.f, U::PILL, U::RAISED);
    ui.text(ui.cx + 14.f - ui.textW(number) / 2.f, y + 16 - (ui.lineH - 3) / 2.f, number, U::ACCENT);
    ui.paragraph(ui.cx + 44, y + 7, ui.cw - 44 - (bw ? bw + 20 : 0), text, U::mix(U::SOFT, U::WHITE, 0.6f));
    bool go = false;
    if (does) {
      ui.cx += ui.cw - bw;
      go = ui.button(does, false, bw, 34, sign);
      ui.cx = ui.cx0();
    }
    ui.cy = y + h;
    return go;
  };
  if (step("1", "Download a shader pack made for Iris or OptiFine. It comes as a .zip file.", "Find packs", U::LINK))
    show(L"https://modrinth.com/shaders");
  if (step("2", "Put the .zip into the packs folder. Leave it zipped.", "Open packs folder", U::FOLDER))
    show(c.folder.lexically_normal().c_str());
  step("3", "Click it in the list below. It shows up here by itself.", nullptr, 0);

  ui.heading("Your packs");
  auto entry = [&](const char* name, bool on) {
    const float x = (float)ui.cx, y = (float)ui.cy, w = (float)ui.cw, h = 42;
    const bool here = ui.over(x, y, w, h);
    ui.round(x, y, w, h, on ? U::ACCENT : here ? U::RAISED : U::SHELF, on ? 1.f : 0.85f);
    ui.sign(on ? U::TICK : U::SPARK, x + 12, y + 9, on ? U::INK : U::SOFT);
    ui.text(x + 48, y + (h - ui.lineH + 3) / 2, name, on ? U::INK : U::WHITE);
    ui.cy += 48;
    return here && ui.mPressed;
  };
  if (entry("None: the light of the game itself", c.name.empty()) && !c.name.empty()) c.take("", "");
  for (size_t k = 0; k < c.there.size(); k++) {
    std::string n = c.there[k];
    if (n.size() > 4 && _stricmp(n.c_str() + n.size() - 4, ".zip") == 0) n.resize(n.size() - 4);
    while (n.size() > 8 && ui.textW(n.c_str()) > ui.cw - 70) n.pop_back();
    if (entry(n.c_str(), c.there[k] == c.name) && c.there[k] != c.name) {
      const std::string all = c.there[k];
      c.take(all, "");
      break;
    }
  }
  if (c.there.empty()) ui.words("No pack in the folder yet. Follow the three steps above.");
  if (!c.name.empty() && vulkan) {
    if (!c.profiles.empty()) {
      std::vector<std::string> p{ "As it comes" };
      int at = 0;
      for (auto& n : c.profiles) {
        if (n == c.profile) at = (int)p.size();
        p.push_back(n);
      }
      ui.labelW = 236;
      ui.rowH = 40;
      const int y = ui.cy;
      if (ui.choice("Quality of the pack", at, p)) c.take(c.name, at ? c.profiles[at - 1] : "");
      tell(y, "The pack's own quality levels. Take a lower one if the game gets slow.");
      ui.labelW = 130;
      ui.rowH = 28;
    }
    if (!c.news.empty()) ui.words(c.news.c_str(), U::ACCENT);
  }
  ui.cy += 6;
  ui.words("Tried and working: Complementary Reimagined, Complementary Unbound, SEUS PTGI HRR. A pack costs frame rate.");
}

}  // namespace shaderpack
