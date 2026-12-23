// Where the game keeps what it writes: beside the program, or, when that folder may not be written to (Program Files), in the
// folder Windows has for the player's own data.
#pragma once
#include <windows.h>
#include <string>

struct DataDir {
  // root holds saves, docs and shaderpacks; cache what the drivers made of the shaders
  std::wstring root, cache;

  DataDir() {
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s = p;
    s = s.substr(0, s.find_last_of(L"\\/"));
    cache = s + L"\\";
    for (int i = 0; i < 2; i++) s = s.substr(0, s.find_last_of(L"\\/"));  // native\bin
    root = s;
    const std::wstring probe = cache + L"can_write.tmp";
    const HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      CloseHandle(h);
      return;
    }
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", p, MAX_PATH)) return;
    root = std::wstring(p) + L"\\AtomicsPhysicsEngine";
    CreateDirectoryW(root.c_str(), nullptr);
    CreateDirectoryW((root + L"\\saves").c_str(), nullptr);
    cache = root + L"\\";
  }

  static const DataDir& get() {
    static const DataDir d;
    return d;
  }
};
