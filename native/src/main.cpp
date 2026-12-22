// AtomicsVoxelEngine: the window, the start menu and the test runs. The planet itself is beach/beachmap.cpp, which draws with
// Vulkan in a window of its own over this one; this one draws the menu with OpenGL.
#include "glload.h"
#include "ui.h"
#include "planet_card.h"
#include "../beach/beachmap.h"
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

// on a laptop with two graphics cards: the strong one, please (the drivers of NVIDIA and AMD look for these names)
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

static double now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

static HWND hwnd;
static HDC hdc;
static int winW = 1600, winH = 900;
static UI ui;
static planetcard::Pictures pictures;
// testRun: your mouse and keys must not disturb it. playing: the planet covers this window
static bool running = true, testRun = false, enterPlanet = false, playing = false;
// what went wrong, at the foot of the menu
static std::string msg;
static double msgTill = 0;
// the planet on the menu turns from then on
static const double startedAt = now();
static const wchar_t* TITLE = L"AtomicsVoxelEngine";

// ---- screenshots: PNG, stored without packing
static uint32_t crc32b(const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFF) {
  static uint32_t T[256];
  static bool init = false;
  if (!init) {
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t k = i;
      for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320 ^ (k >> 1) : k >> 1;
      T[i] = k;
    }
    init = true;
  }
  for (size_t i = 0; i < n; i++) c = T[(c ^ d[i]) & 255] ^ (c >> 8);
  return c;
}

static void writePNG(const std::wstring& path, int W, int H, const std::vector<uint8_t>& rgba) {
  std::vector<uint8_t> raw;
  for (int y = H - 1; y >= 0; y--) {
    raw.push_back(0);
    for (int x = 0; x < W; x++) {
      const uint8_t* p = &rgba[((size_t)y * W + x) * 4];
      raw.insert(raw.end(), p, p + 3);
    }
  }
  std::vector<uint8_t> z = { 0x78, 0x01 };
  size_t pos = 0;
  uint32_t a = 1, b = 0;
  for (uint8_t c : raw) {
    a = (a + c) % 65521;
    b = (b + a) % 65521;
  }
  while (pos < raw.size()) {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    z.push_back(pos + n == raw.size() ? 1 : 0);
    z.push_back(n & 255);
    z.push_back(n >> 8);
    z.push_back(~n & 255);
    z.push_back((~n >> 8) & 255);
    z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
    pos += n;
  }
  uint32_t ad = (b << 16) | a;
  for (int i = 3; i >= 0; i--) z.push_back((ad >> (i * 8)) & 255);
  FILE* f = _wfopen(path.c_str(), L"wb");
  if (!f) return;
  auto be = [&](uint32_t v) {
    uint8_t q[4] = { uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) };
    fwrite(q, 1, 4, f);
  };
  auto chunk = [&](const char* t, const std::vector<uint8_t>& d) {
    be((uint32_t)d.size());
    std::vector<uint8_t> td(t, t + 4);
    td.insert(td.end(), d.begin(), d.end());
    fwrite(td.data(), 1, td.size(), f);
    be(crc32b(td.data(), td.size()) ^ 0xFFFFFFFF);
  };
  const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
  fwrite(sig, 1, 8, f);
  std::vector<uint8_t> ih = { uint8_t(W >> 24),
                              uint8_t(W >> 16),
                              uint8_t(W >> 8),
                              uint8_t(W),
                              uint8_t(H >> 24),
                              uint8_t(H >> 16),
                              uint8_t(H >> 8),
                              uint8_t(H),
                              8,
                              2,
                              0,
                              0,
                              0 };
  chunk("IHDR", ih);
  chunk("IDAT", z);
  chunk("IEND", {});
  fclose(f);
}

static std::wstring exeDir() {
  wchar_t p[MAX_PATH];
  GetModuleFileNameW(nullptr, p, MAX_PATH);
  std::wstring s = p;
  return s.substr(0, s.find_last_of(L"\\/"));
}

static std::wstring docsDir() {
  std::wstring d = exeDir() + L"\\..\\..\\docs";
  CreateDirectoryW(d.c_str(), nullptr);
  return d;
}

static void screenshot(const std::wstring& name) {
  std::vector<uint8_t> px((size_t)winW * winH * 4);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glReadPixels(0, 0, winW, winH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  writePNG(docsDir() + L"\\" + name + L".png", winW, winH, px);
}

// ---- the window
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (testRun && ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST)))
    return DefWindowProcW(h, m, w, l);
  switch (m) {
    case WM_CLOSE:
      running = false;
      beachmap::closing();
      return 0;
    case WM_SIZE:
      winW = std::max(1, (int)LOWORD(l));
      winH = std::max(1, (int)HIWORD(l));
      beachmap::resize();
      return 0;
    case WM_MOUSEMOVE:
      ui.mx = (short)LOWORD(l);
      ui.my = (short)HIWORD(l);
      return 0;
    case WM_LBUTTONDOWN:
      SetCapture(h);
      ui.mDown = ui.mPressed = true;
      return 0;
    case WM_LBUTTONUP:
      ReleaseCapture();
      ui.mDown = false;
      ui.mReleased = true;
      return 0;
    // as clicking its picture does
    case WM_KEYDOWN:
      if (w == VK_RETURN && !(l & (1 << 30))) enterPlanet = true;
      return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

typedef HGLRC(WINAPI* PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFNWGLSWAPINTERVALEXTPROC)(int);

static bool createWindow(HINSTANCE inst) {
  WNDCLASSEXW wc{ sizeof wc };
  wc.style = CS_OWNDC;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = L"AVE";
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  RegisterClassExW(&wc);
  RECT r{ 0, 0, winW, winH };
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  hwnd = CreateWindowExW(0, L"AVE", TITLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left,
                         r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  hdc = GetDC(hwnd);
  PIXELFORMATDESCRIPTOR pfd{ sizeof pfd, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
  pfd.cDepthBits = 24;
  pfd.cStencilBits = 8;
  SetPixelFormat(hdc, ChoosePixelFormat(hdc, &pfd), &pfd);
  HGLRC tmp = wglCreateContext(hdc);
  wglMakeCurrent(hdc, tmp);
  auto create = (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
  if (!create) return false;
  const int attr[] = { WGL_CONTEXT_MAJOR_VERSION_ARB,    4, WGL_CONTEXT_MINOR_VERSION_ARB, 5, WGL_CONTEXT_PROFILE_MASK_ARB,
                       WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0 };
  HGLRC ctx = create(hdc, nullptr, attr);
  if (!ctx) return false;
  // the menu waits for the screen: it needs no more
  wglMakeCurrent(hdc, ctx);
  wglDeleteContext(tmp);
  if (auto every = (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT")) every(testRun ? 0 : 1);
  return glLoadAll();
}

static void play() {
  std::string e;
  SetCursor(LoadCursor(nullptr, IDC_WAIT));
  // before, because the planet looks how much memory is free
  pictures.release();
  if (beachmap::enter(hwnd, docsDir(), testRun, e)) playing = true;
  else {
    msg = e;
    msgTill = now() + 8;
  }
}

static void stopPlaying() {
  beachmap::leave();
  playing = false;
  SetWindowTextW(hwnd, TITLE);
}

// ---- the start menu: one card in the middle. Low windows get a smaller picture
struct LaunchLayout {
  // in: from the outer frame to what is in it. REST, HEAD: height of everything but the picture, and of what stands above it
  static constexpr int in = 34, REST = 388, HEAD = 180;
  int w, h, x, y, pw, ph;

  LaunchLayout(int W, int H)
      : w(std::clamp(H * 7 / 10, std::min(400, W - 16), std::max(400, std::min(620, W - 16)))), pw(w - 2 * in) {
    ph = std::clamp(pw / 2, 60, std::max(60, H - 48 - REST));
    h = ph + REST;
    x = (W - w) / 2;
    y = std::max(4, (H - h) / 2 - 10);
  }

  int cardX() const { return x + in; }

  int cardY() const { return y + HEAD; }
};

static void menu() {
  const LaunchLayout m(winW, winH);
  pictures.draw(now() - startedAt, m.pw, m.ph, winW, winH);
  ui.cardTex = pictures.card.tex;
  ui.backTex = pictures.back.tex;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, winW, winH);
  glClearColor(0.04f, 0.05f, 0.07f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  ui.begin(winW, winH);
  ui.backdrop(winW, winH);
  ui.rect(0, 0, (float)winW, (float)winH, 0.01f, 0.02f, 0.03f, 0.25f);
  const float mid = m.x + m.w * 0.5f;
  const auto A = UI::ACCENT, S = UI::SOFT, T = UI::WHITE;
  ui.glass(m.x, m.y, m.w, m.h, 0.90f, 9);
  ui.text(mid - ui.textW("ATOMICS", 3, 2) * 0.5f, m.y + 22, "ATOMICS", T.r, T.g, T.b, 1, 3, 2);
  ui.text(mid - ui.textW("PHYSICS SANDBOX", 1.2f, 3) * 0.5f, m.y + 93, "PHYSICS SANDBOX", A.r, A.g, A.b, 1, 1.2f, 3);
  ui.divider(m.cardX(), m.y + 132, m.pw);
  ui.text(m.cardX(), m.y + 150, "One world, one moon", T.r, T.g, T.b, 1, 1.2f);
  const bool over = ui.over(m.cardX(), m.cardY(), m.pw, m.ph),
             go = ui.sceneCard(m.cardX(), m.cardY(), m.pw, m.ph, 2) || enterPlanet;
  enterPlanet = false;
  const int under = m.cardY() + m.ph;
  ui.text(m.cardX(), under + 14, beachmap::loaded() ? "Return to the Planet" : "The Planet", T.r, T.g, T.b, 1, 2);
  ui.text(m.cardX(), under + 51, "Beaches, forests, fields, storms and waterfalls:\nwalk, dig, build, or fly to the moon", S.r,
          S.g, S.b);
  ui.cx = m.cardX();
  ui.cy = under + 106;
  if (ui.button("Quit", false, m.pw, 54, UI::DOOR)) running = false;
  // the credit NVIDIA's DLSS licence asks for
  const char* t = now() < msgTill ? msg.c_str()
                  : over ? "Hold LMB pick up sand   Space twice take off, F land   K weather   U picture quality   Delete editor"
                         : "Enter or click the picture to play";
  const char* credit = "NVIDIA DLSS by NVIDIA";
  const float fy = winH - ui.lineH - 8.f;
  if (fy > m.y + m.h) {
    // clouds pass behind it
    ui.chip(6, fy - 5, ui.textW(t) + 16.f, ui.lineH + 8.f);
    ui.text(14, fy, t, S.r, S.g, S.b);
  }
  ui.text(mid - ui.textW(credit) * 0.5f, m.y + m.h - 9 - ui.lineH - 6.f, credit, S.r * 0.85f, S.g * 0.85f, S.b * 0.85f);
  ui.end();
  SwapBuffers(hdc);
  if (go) play();
}

static void pump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}

// ---- --beach-shot <name> ...: the planet is opened from the menu, tested by beach/*_test.inc, and the report goes to
// docs/<file>.txt
static void report(const wchar_t* name, const std::string& log) {
  if (FILE* f = _wfopen((docsDir() + L"\\" + name + L".txt").c_str(), L"wb")) {
    fwrite(log.data(), 1, log.size(), f);
    fclose(f);
  }
}

static void runTests(const wchar_t* line) {
  using namespace beachmap;
  auto frames = [](int n) {
    for (int i = 0; i < n && running; i++) {
      pump();
      menu();
    }
  };
  auto click = [&] {
    const LaunchLayout m(winW, winH);
    ui.mx = m.cardX() + m.pw / 2;
    ui.my = m.cardY() + m.ph / 2;
    ui.mDown = ui.mPressed = true;
    frames(1);
    ui.mDown = false;
    ui.mReleased = true;
    frames(1);
  };

  // the first word found in the command line decides
  struct Test {
    const wchar_t *word, *file;
    std::string (*run)(const wchar_t* rest);
  };

  static const Test TESTS[] = {
    { L" trailer", L"trailer",
      [](const wchar_t* r) {
        const std::wstring only = std::wstring(r) + L" ";
        return filmTrailer(pump, only.find_first_of(L"0123456789") == std::wstring::npos ? L"" : only.c_str());
      } },
    { L" tour", L"tour", [](const wchar_t*) { return filmTour(pump); } },
    { L" loop", L"loop", [](const wchar_t*) { return testLoop(pump, 12); } },
    { L" picture", L"picture", [](const wchar_t*) { return testPicture(pump); } },
    { L" screens", L"screens", [](const wchar_t*) { return testWeather(pump, L" art"); } },
    { L" weather", L"weather", [](const wchar_t* r) { return testWeather(pump, r); } },
    { L" powers", L"powers", [](const wchar_t* r) { return testPowers(pump, r); } },
    { L" rocks", L"rocks", [](const wchar_t*) { return testRocks(pump); } },
    { L" falls", L"falls", [](const wchar_t*) { return testFalls(pump); } },
    { L" look", L"look", [](const wchar_t*) { return testLook(pump); } },
    { L" peaks", L"peaks", [](const wchar_t*) { return testPeaks(pump); } },
    { L" force", L"force", [](const wchar_t*) { return testForce(pump); } },
    { L" terrain", L"terrain", [](const wchar_t*) { return testTerrain(pump); } },
    { L" speed", L"speed", [](const wchar_t*) { return testSpeed(pump); } },
    { L" menu", L"menu", [](const wchar_t*) { return testMenu(pump); } },
    { L" scenery", L"scenery", [](const wchar_t*) { return testScenery(pump); } },
    { L" planet", L"planet", [](const wchar_t* r) { return testPlanet(pump, !wcsstr(r, L" tools")); } }
  };
  for (const Test& t : TESTS)
    if (const wchar_t* at = wcsstr(line, t.word)) {
      frames(3);
      screenshot(L"screen_main");
      click();
      std::string log = playing ? t.run(at + wcslen(t.word)) : "The planet FAILED: " + msg;
      if (playing) stopPlaying();
      frames(3);
      screenshot(L"screen_back");
      report(t.file, log);
      return;
    }
  report(L"error", "No such test FAILED\n");
}

// something is broken at the start: say so; a test run writes it down instead of waiting for a click
static void complain(const char* text) {
  if (testRun) report(L"error", std::string(text) + " FAILED\n");
  else MessageBoxA(nullptr, text, "AtomicsVoxelEngine", MB_ICONERROR);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
  testRun = cmd && wcsstr(cmd, L"-shot");
  if (!createWindow(inst)) {
    complain("OpenGL 4.5 is not available.");
    return 1;
  }
  if (!ui.init(hdc)) {
    complain("The menu could not be drawn.");
    return 1;
  }
  pictures.start();
  try {
    if (const wchar_t* t = cmd ? wcsstr(cmd, L"--beach-shot") : nullptr) {
      runTests(t + 12);
      beachmap::end();
    }
    if (testRun) {
      for (int i = 0; i < 5; i++) {
        pump();
        menu();
      }
      screenshot(L"native_menu");
      return 0;
    }
    while (running) {
      pump();
      if (!running) break;
      if (!playing) menu();
      else if (!beachmap::frame()) stopPlaying();
    }
    if (playing) stopPlaying();
    beachmap::end();
  } catch (const std::exception& e) {
    complain((std::string("The game had to stop: ") + e.what()).c_str());
    ExitProcess(1);
  }  // the graphics card gave up, mostly
  return 0;
}
