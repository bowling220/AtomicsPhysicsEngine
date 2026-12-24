// Vulkan, DirectX 12 or OpenGL: what the player wants, and what is used when the choice is left to the game.
//
// Left alone, the game takes Vulkan, which is the faster one, and changes to the next one once Vulkan has let it down: the card
// gave up (saves\crash.txt), or the last start ended without a word, as it does when a driver itself falls over. Then the
// next, and round again. The file saves\graphics.txt keeps the choice, and while a start is under way what is being tried.
#pragma once
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

namespace graphics {

enum Api { AUTO, VULKAN, DX12, OPENGL };
constexpr int APIS = 4;

inline const char* const NAME[APIS] = { "Automatic", "Vulkan", "DirectX 12", "OpenGL" };

struct Choice {
  int want = AUTO;  // the player's
  int found = VULKAN;  // what automatic has come to
  int trying = 0;  // a start with this one is under way, or never came to an end
  int now = 0;  // what the game runs with
  std::string news;  // why automatic has changed its mind, for the player
  std::wstring file;

  void load(const std::wstring& saves) {
    file = saves + L"\\graphics.txt";
    if (FILE* f = _wfopen(file.c_str(), L"r")) {
      int a = 0, b = 0, c = 0;
      if (fscanf(f, "%d %d %d", &a, &b, &c) == 3 && a >= 0 && a < APIS && b >= 1 && b < APIS && c >= 0 && c < APIS)
        want = a, found = b, trying = c;
      fclose(f);
      return;
    }
    // the first start. A crash that an older version left behind, or an AMD card, where players
    // saw the game crash with Vulkan: DirectX 12
    if (GetFileAttributesW((saves + L"\\crash.txt").c_str()) != INVALID_FILE_ATTRIBUTES || amd()) found = DX12;
  }

  static bool amd() {
    DISPLAY_DEVICEW d{ sizeof d };
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &d, 0); i++, d.cb = sizeof d)
      if (d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
        return wcsstr(d.DeviceString, L"AMD") || wcsstr(d.DeviceString, L"Radeon");
    return false;
  }

  void save() const {
    if (file.empty()) return;
    if (FILE* f = _wfopen(file.c_str(), L"w")) {
      fprintf(f, "%d %d %d\nplayer's choice (0 automatic, 1 Vulkan, 2 DirectX 12, 3 OpenGL), what automatic uses, start under way\n", want,
              found, trying);
      fclose(f);
    }
  }

  // automatic goes on to the next one: Vulkan, DirectX 12, OpenGL, and round again
  void failed(int api) {
    if (found == api) {
      found = api % (APIS - 1) + 1;
      news = std::string(NAME[api]) + " did not hold last time, so this is " + NAME[found] + ". Settings, Picture: Graphics";
    }
    trying = 0;
    save();
  }

  // which one to start with. forced: from the command line, 0 for none
  int decide(int forced) {
    if (trying) failed(trying);
    if (forced || want) news.clear();
    return now = forced ? forced : want ? want : found;
  }

  void begin(int api) {
    trying = api;
    save();
  }

  void good() {
    if (!trying) return;
    trying = 0;
    save();
  }
};

inline Choice choice;

// "--dx12", "--opengl" or "--vulkan"
inline int fromCommandLine() {
  const wchar_t* c = GetCommandLineW();
  return wcsstr(c, L"--dx12") ? DX12 : wcsstr(c, L"--opengl") ? OPENGL : wcsstr(c, L"--vulkan") ? VULKAN : 0;
}

}  // namespace graphics
