// Day at the Beach, as a map of this engine.
//
// The beach is its own renderer and simulation in Vulkan (beach.h, vk.h, shaders/): every grain, wave and sound is computed,
// nothing is loaded. The rest of the engine draws with OpenGL, so the beach gets a child window that covers the engine's
// window while the map is played. Leaving to the menu hides it and stops its clock; coming back goes on where it was.
// All of it lives in one namespace: both engines have names such as Sound and Vec3.

#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <psapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <condition_variable>
#include <mutex>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <map>
#include <memory>
#include <semaphore>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>
#include "beachmap.h"
#include <functional>
#include <deque>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "vulkan-1.lib")
#pragma comment(lib, "delayimp.lib")

namespace beachgame {
#include "beach.h"
#include "sound.h"
#define UI_NO_GL
#include "../src/ui.h"

#include "settings.h"

static double filmClock = -1;   // the time in a film that is being recorded, for what shakes by the clock
static double now() { using C = std::chrono::steady_clock; static const auto t0 = C::now(); return std::chrono::duration<double>(C::now() - t0).count(); }
struct Input { bool key[256] = {}, hit[256] = {}, left = false, right = false, look = false, turn = false, loose = false, use = false; float dx = 0, dy = 0, wheel = 0; } in;
static bool testing = false, wantMenu = false, ready = false; static vk::Context ctx; static HWND hwnd, parent; static std::wstring docs; static UI ui; static bool editing = false, menuOpen = false; static int menuPage = 0;   // menuOpen: the Esc menu (settings.h). editing: Delete frees the mouse and opens the panels, as in the room

static void capture(bool on) {
  if (in.look == on) return; in.look = on; ShowCursor(!on);
  if (on) { RECT r; GetClientRect(hwnd, &r); MapWindowPoints(hwnd, nullptr, (POINT*)&r, 2); ClipCursor(&r); } else { ClipCursor(nullptr); in.left = in.right = in.use = false; }
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_SIZE) { ctx.resized = true; return 0; }
  if (m == WM_ERASEBKGND) return 1;
  if (testing) return DefWindowProcW(h, m, w, l);   // a test run ignores the mouse and keyboard
  switch (m) {
  case WM_KILLFOCUS: capture(false); in.turn = false; if (ui.mDown) { ui.mDown = false; ui.mReleased = true; } memset(in.key, 0, sizeof in.key); return 0;
  case WM_KEYDOWN: if (w < 256) { if (!in.key[w]) in.hit[w] = true; in.key[w] = true; } return 0;
  case WM_KEYUP: if (w < 256) in.key[w] = false; return 0;
  case WM_SYSKEYDOWN: if (w == VK_MENU) { if (!in.key[w]) in.hit[w] = true; in.key[w] = true; return 0; } break;   // Alt is a key of the game
  case WM_SYSKEYUP: if (w == VK_MENU) { in.key[w] = false; return 0; } break;
  case WM_MOUSEMOVE: ui.mx = GET_X_LPARAM(l) - ctx.boxX; ui.my = GET_Y_LPARAM(l) - ctx.boxY; return 0;
  case WM_LBUTTONDOWN: SetFocus(h); if (editing || menuOpen || in.loose) { ui.mx = GET_X_LPARAM(l) - ctx.boxX; ui.my = GET_Y_LPARAM(l) - ctx.boxY; ui.mDown = ui.mPressed = true; SetCapture(h); return 0; } if (in.look) in.left = true; else capture(true); return 0;
  case WM_RBUTTONDOWN: if (menuOpen) return 0; if (editing) { in.turn = true; SetCapture(h); return 0; } if (in.look) in.right = true; return 0;
  case WM_MBUTTONDOWN: if (in.look && !editing && !menuOpen) in.use = true; return 0;
  case WM_MBUTTONUP: in.use = false; return 0;
  case WM_LBUTTONUP: in.left = false; if (ui.mDown) { ui.mDown = false; ui.mReleased = true; if (!in.turn) ReleaseCapture(); } return 0;
  case WM_RBUTTONUP: in.right = false; if (in.turn) { in.turn = false; if (!ui.mDown) ReleaseCapture(); } return 0;
  case WM_MOUSEWHEEL: in.wheel += GET_WHEEL_DELTA_WPARAM(w) / 120.0f; return 0;
  case WM_INPUT: { RAWINPUT r; UINT n = sizeof r; if ((in.look || in.turn) && GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) != (UINT)-1 && r.header.dwType == RIM_TYPEMOUSE) { in.dx += r.data.mouse.lLastX; in.dy += r.data.mouse.lLastY; } break; }
  }
  return DefWindowProcW(h, m, w, l);
}

// a PNG without compression: enough for screenshots, and no library
static void writePng(const std::wstring& path, const uint8_t* px, uint32_t w, uint32_t h) {
  static uint32_t T[256]; if (!T[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; T[i] = c; }
  FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return; auto be = [](std::vector<uint8_t>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back(uint8_t(x >> s)); };
  auto chunk = [&](const char* id, const std::vector<uint8_t>& d) { std::vector<uint8_t> o; be(o, (uint32_t)d.size()); o.insert(o.end(), id, id + 4); o.insert(o.end(), d.begin(), d.end()); uint32_t c = ~0u; for (size_t i = 4; i < o.size(); i++) c = T[(c ^ o[i]) & 255] ^ (c >> 8); be(o, ~c); fwrite(o.data(), 1, o.size(), f); };
  const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 }; fwrite(sig, 1, 8, f); std::vector<uint8_t> hd; be(hd, w); be(hd, h); hd.insert(hd.end(), { 8, 2, 0, 0, 0 }); chunk("IHDR", hd);
  std::vector<uint8_t> z = { 0x78, 1 }; uint32_t a = 1, b = 0; for (uint32_t y = 0; y < h; y++) { uint32_t n = w * 3 + 1; z.push_back(y + 1 == h); z.insert(z.end(), { uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8) }); size_t s = z.size(); z.push_back(0); for (uint32_t x = 0; x < w; x++) { const uint8_t* p = px + 4 * (x + (size_t)w * y); z.insert(z.end(), { p[0], p[1], p[2] }); } for (size_t i = s; i < z.size(); i++) { a = (a + z[i]) % 65521; b = (b + a) % 65521; } }
  be(z, b << 16 | a); chunk("IDAT", z); chunk("IEND", {}); fclose(f);
}

// How the picture is made (key U, or the editor). Below full size the scene is drawn with fewer pixels and put together again over several
// frames (upscale.comp). The simulation runs in its own fixed steps and never sees any of this.
struct Picture {
  static constexpr int N = 5; static constexpr const char* NAME[N + 1] = { "Auto", "Full", "Quality", "Balanced", "Fast", "Esc menu" }; static constexpr float SIZE[N] = { 0, 1, 0.77f, 0.67f, 0.5f };
  static constexpr float LEAST = 0.77f, LEAST_TEMPORAL = 0.5f;   // Auto goes no lower: below this you begin to see pixels. Frames put together over time (temporal, DLSS) hide them down to half
  int mode = 0; float now = LEAST, sharpen = 1, target = 100; double wait = 0; std::wstring file;
  void load(const std::wstring& f) { file = f; if (FILE* h = _wfopen(f.c_str(), L"r")) { int m = 0; if (fscanf(h, "%d", &m) == 1 && m >= 0 && m < N) mode = m; fclose(h); } }
  void set(int m) { mode = (m + N) % N; if (file.empty()) return; if (FILE* h = _wfopen(file.c_str(), L"w")) { fprintf(h, "%d\n", mode); fclose(h); } }
  // Auto: as many pixels as fit into the time of a frame
  float size(double dt, double gpuMs) {
    if (mode == N) return set_[Settings::SCALE]; if (mode) return SIZE[mode]; wait += dt; if (wait > 0.4 && gpuMs > 0.5) { wait = 0; const float left = float(1000 / target / gpuMs); if (left < 0.97f || left > 1.12f) { const float u = set_[Settings::UPSCALER], least = u < 0.5f || u > 2.5f ? LEAST_TEMPORAL : LEAST; now = std::clamp(now * std::clamp(std::sqrt(left), 0.90f, 1.05f), least, 1.0f); } } return now;
  }
};
static Picture picture;
#include "recorder.h"
static Recorder filmer; static FilmPlace filmPlace; static bool filmAsked = false;   // the button was pressed: the next frame starts the film

struct Game {
  Beach beach; float eyeWide = 0; int map = 0, clump = 0, stuff = 0; bool clickHold = false, prevL = false, prevR = false; float loadMat[4] = {}; Vec3 eye{ 29.5f, 2.2f, 12 }; float yaw = -1.35f, pitch = -0.22f, brush = 0.35f, sunAngle = 0.75f, waves = 1, bigWave = -100, exposure = 1, stride = 0; bool fly = false, leftFoot = false, soak = true, walls = false;
  double last = 0, fps = 0; float tool[2] = {}; bool stamp = false, held = false, mute = false; std::wstring shot; vk::Buffer* film = nullptr; bool cine = false; Sound sound; int slot = 97; float spawn[4] = {}, spawnV[4] = {}, grab = 0; float seen[3] = {}; float discBest = -1.f; int discStatus = 0;
  // ---- the editor: the Delete key frees the mouse and opens the panels
  int place = 0, editorPage = 0, editorOffsets[4] = {}; float tip = 0, sizes[11] = { 0, 0.16f, 0.19f, 0.24f, 0.0785f, 0.30f, 0.135f, 0, 0.15f, 0.048f, 0.36f }, aim[3] = {}, speedOfTime = 1, hint = 15; bool wasFly = false, painting = false, dragging = false, reset = false, openAdd = true, openSea = true, openLook = true, openPicture = true, openInsp = true, openScene = true;
  bool morphPickup = false, editorBlob = false, blobDrag = false, blobRotate = false;
  int blobMouseX=0,blobMouseY=0;
  float blobShape = 0.f, blobRoll=0.f,blobPitch=0.f;
  void morphWheel(float ticks) { blobShape = std::clamp(blobShape + 0.16f*ticks,-1.f,1.f); }
  static constexpr const char* NAME[11] = { "", "Rock", "Ball", "Crate", "Monster can", "Shovel", "Flying disc", "Clump", "Bucket", "Cup", "Tracing stick" };
  static constexpr int STICK = 10;
  bool traceDrag = false;
  float traceMode = 0.f;
  bool onPlanet() const { return map == Beach::PLANET; }
  const char* label() const { return onPlanet() ? "The Planet" : map == 1 ? "Mossbrook" : "Day at the Beach"; }
  bool hasStick() const { return beach.stateAt(2)[3] == STICK; }
  static constexpr const char* STUFF[5] = { "Sand", "Dirt", "Gravel", "Moss", "Water" };   // what the brush piles up (keys 1 to 5, also on the number pad; water only on the planet)
  void setEdit(bool on) {
    if (on == editing) return;
    const bool haveBlob = beach.stateAt(2)[3] == 7.f;
    editorBlob = on && haveBlob; blobDrag = blobRotate = false;
    if (editorBlob && !morphPickup) blobShape = 0.f;
    morphPickup = false; clickHold = false;
    editing = on; in.turn = in.loose = keepOrb = strand = pulling = false; in.left = in.right = false; ui.mDown = ui.mPressed = ui.mReleased = false;
    if (!editorBlob && (held || haveBlob)) grab = 4;
    dragging = painting = false;
    if (on) { capture(false); POINT p; GetCursorPos(&p); ScreenToClient(hwnd, &p); ui.mx = p.x - ctx.boxX; ui.my = p.y - ctx.boxY; wasFly = fly; fly = true; } else { fly = wasFly; if (!testing) capture(true); }
  }
  void nextSlot() { slot = slot == 119 ? 128 : slot >= 223 ? 98 : slot + 1; }   // 120 to 127 are the clumps
  void put(int type, Vec3 p) { spawn[0] = p.x; spawn[1] = p.y; spawn[2] = p.z; spawn[3] = (float)type; spawnV[0] = spawnV[1] = spawnV[2] = 0; spawnV[3] = sizes[type]; nextSlot(); }
  bool has(int type) const { return type < 4 || type > 5 || beach.hasProp[type - 4]; }
  void order(int what, float with = 0) { grab = (float)what; spawnV[3] = with; }

  // ---- the Esc menu. Some of its numbers live in the game, where the editor changes them too: take() fetches those, give() hands all of them out
  bool lockSettings = false;
  void take() { float* v = set_.v; v[Settings::WAVES] = waves; v[Settings::SPEED] = speedOfTime; v[Settings::SOAK] = soak; v[Settings::BRIGHT] = exposure; v[Settings::SHARP] = picture.sharpen; v[Settings::AUTO] = picture.mode == 0; if (picture.mode > 0 && picture.mode < Picture::N) v[Settings::SCALE] = Picture::SIZE[picture.mode]; }
  void give() {
    const Settings& s = set_; waves = s[Settings::WAVES]; speedOfTime = s[Settings::SPEED]; soak = s.on(Settings::SOAK); exposure = s[Settings::BRIGHT]; picture.sharpen = s[Settings::SHARP]; picture.mode = s.on(Settings::AUTO) ? 0 : Picture::N; picture.target = s[Settings::TARGET];
  }
  void setMenu(bool on) {
    if (on == menuOpen) return; menuOpen = on; in.loose = endHeld = false; ui.mDown = ui.mPressed = ui.mReleased = false; in.left = in.right = in.turn = false;
    if (on) { take(); capture(false); POINT p; GetCursorPos(&p); ScreenToClient(hwnd, &p); ui.mx = p.x - ctx.boxX; ui.my = p.y - ctx.boxY; } else { give(); set_.save(); if (!editing && !testing) capture(true); }
  }
  float tan_() const { return std::tan(0.5f * set_[Settings::FOV] * 0.017453293f); }
  void options(Globals& g) {
    const Settings& s = set_; using S = Settings; const float steps = std::max(1.f, s[S::SHADOWS]), reach = onPlanet() ? s[S::GRASS] : std::min(s[S::GRASS], 60.f); const float o[8][4] = {
      { grav(), s[S::SLOPE], s[S::DUST], s[S::THROW] }, { s[S::SHADOWS], std::pow(1.45f, 12 / steps), s[S::AO], s[S::AOQ] }, { s[S::REFLECT], s[S::REFLECTQ], s[S::RAYS], s[S::RAYSQ] }, { s[S::MIST], cover(), s[S::CLOUDQ], s[S::UPSCALER] > 2.5f ? 0.f : s[S::UPSCALER] },
      { s[S::VIEW], s[S::MESH], s[S::TREES], 256 }, { reach, s[S::BUSHES], s[S::BOUNCE], s[S::WATERQ] }, { blastAt.x, blastAt.y, blastAt.z, blast }, { s[S::CONTRAST], s[S::COLOUR], s[S::WARM], s[S::VIGNETTE] } };
    memcpy(g.opt, o, sizeof o); g.opt[8][2] = waveHigh; g.opt[8][3] = s[S::CLOUDS]; blast = 0; if (pulling) { g.opt[6][0] = pullAt.x; g.opt[6][1] = pullAt.y; g.opt[6][2] = pullAt.z; g.opt[6][3] = -1; } cloudNumbers(g); skyNumbers(g);
    beach.SEG = (int)s[S::MESH]; beach.maxSteps = (int)s[S::STEPS]; beach.treesTo = s[S::TREES]; beach.grassGroups = (int)std::ceil(reach / (onPlanet() ? 0.28f : 0.4f) / 4); beach.bushGroups = (int)std::ceil(s[S::BUSHES] / 0.8f / 4);
  }
  // what pulls at you: the number from the menu, less on the moon
  float grav() const { return bubble ? 0.f : set_[Settings::GRAVITY] * (onPlanet() && planet::body ? (float)planet::MOONG : 1.f); }
  // ---- weather. Each kind is a handful of numbers; what is now runs slowly after them. By itself it goes from one to the next after a minute or more
  struct Sky { float cover, gloom, rain, wind; }; static constexpr Sky SKIES[5] = { { 0, 0, 0, 5 }, { 0, 0, 0, 5 }, { 0.80f, 0.20f, 0, 7 }, { 1.70f, 0.70f, 0.55f, 10 }, { 2.10f, 1, 1, 18 } };
  Sky sky = SKIES[1]; float damp = 0, blown = 0, flash = 0, flashT = 9, strikeIn = 5, bolt[4] = {}, saidSky = 0; int kind = 1; double skyFor = 100; struct Clap { double at; float power; }; std::vector<Clap> claps;
  float high(double a, double b) const { return onPlanet() && !planet::body ? (float)(1 - planet::step(a, b, eye.y + W.datum)) : 0.f; }   // weather is below you when you are up here
  float cover() const { return std::clamp(set_[Settings::CLOUDCOVER] + sky.cover * high(8000, 40000), -1.f, 2.6f); }
  void strike(float away, float side) { const float a = yaw + side; bolt[0] = std::sin(a); bolt[1] = std::cos(a); bolt[2] = float(rand() % 4000); bolt[3] = away; flashT = 0; claps.push_back({ beach.simTime + away / 343, std::clamp(1.15f - away / 5200, 0.2f, 1.f) }); }
  void weather(float dt) {
    const int want = std::clamp((int)set_[Settings::WEATHER], 0, 4); if (want) { kind = want; skyFor = 60; } else if (testing) kind = 1; else if ((skyFor -= dt) <= 0) { static const int next[5][3] = { { 1, 1, 1 }, { 2, 2, 2 }, { 1, 3, 3 }, { 2, 4, 2 }, { 3, 3, 2 } }; kind = next[kind][rand() % 3]; skyFor = kind == 1 ? any(150, 360) : any(70, 170); }
    const Sky& t = SKIES[kind]; const float k = 1 - std::exp(-dt / 7); sky = { sky.cover + (t.cover - sky.cover) * k, sky.gloom + (t.gloom - sky.gloom) * k, sky.rain + (t.rain - sky.rain) * k, sky.wind + (t.wind - sky.wind) * k }; if (sky.rain < 0.004f && t.rain == 0) sky.rain = 0;
    damp = std::clamp(damp + dt * (sky.rain > 0.05f ? 0.07f * sky.rain : -0.012f), 0.f, std::max(damp, std::min(1.f, 0.35f + sky.rain))); blown += windy() * dt; saidSky -= dt;
    W.drift = W.drift + planet::D3{ 0.6, 0.35, 0.7 } * (dt * (4.5 + 0.9 * sky.wind * set_[Settings::WIND]) / planet::RPLANET);
    if (sky.gloom > 0.85f && set_.on(Settings::FLASHES) && high(1500, 3500) > 0 && !testing && (strikeIn -= dt) <= 0) { strikeIn = any(3, 14); strike(400 + 4800 * std::pow(any(0, 1), 1.4f), rand() % 3 ? any(-0.6f, 0.6f) : any(-3.1f, 3.1f)); }
    flashT += dt; flash = flashT < 0.75f ? std::exp(-flashT * 9) + 0.8f * std::exp(-std::fabs(flashT - 0.16f) * 30) + 0.5f * std::exp(-std::fabs(flashT - 0.34f) * 24) : 0; if (flashT >= 0.75f) bolt[3] = 0;
    for (size_t i = 0; i < claps.size();) if (claps[i].at <= beach.simTime) { if (!mute) sound.thunder = set_[Settings::VOLUME] * claps[i].power * high(1500, 6000); claps.erase(claps.begin() + i); } else i++;
  }
  float windy() const { return !onPlanet() ? 5.f : planet::body || bubble ? 0.f : sky.wind * set_[Settings::WIND]; }   // metres per second
  void skyNumbers(Globals& g) {
    g.wind[0] = 0.8f; g.wind[1] = 0.6f; if (onPlanet()) { const planet::D3 d{ -0.6, -0.35, -0.7 }; const float x = (float)planet::dot(d, W.chart.X), z = (float)planet::dot(d, W.chart.Z), l = std::max(1e-4f, std::hypot(x, z)); g.wind[0] = x / l; g.wind[1] = z / l; }   // the way the clouds go, level with the ground
    g.wind[2] = windy(); g.wind[3] = blown; const float low = high(1200, 1700); const float frost = onPlanet() && !planet::body ? (float)planet::step(0.4, 0.7, planet::clime(under()).cold) : 0.f, flurry = frost * std::max(0.f, 0.22f + 0.30f * std::sin(blown * 0.006f)); g.weather[0] = std::max(sky.rain, flurry) * low;   // in the cold land it snows most of the time, now more, now less
    g.weather[1] = sky.gloom * high(1500, 3500); g.weather[2] = onPlanet() && !planet::body ? damp : 0; g.weather[3] = set_.on(Settings::FLASHES) ? flash * high(1500, 4000) : 0;
    g.drift[0] = (float)W.drift.x; g.drift[1] = (float)W.drift.y; g.drift[2] = (float)W.drift.z; g.drift[3] = set_[Settings::RAINQ]; memcpy(g.bolt, bolt, 16);
    if (onPlanet() && !planet::body) g.sea[0] *= 0.75f + 0.05f * g.wind[2];
  }
  Vec3 blastAt; float blast = 0, jolt = 0, waveHigh = 1;
  // ---- blasts, and things that come one after another: towers are built and rocks fall one a frame
  struct Job { double at; int type; float size; Vec3 p, v; bool upright; }; std::deque<Job> jobs;   // type 0: a blast of strength size
  void boom(Vec3 p, float power) { blastAt = p; blast = power; if (onPlanet()) { blastSeen(p, power); float* k = beach.pg.knock; k[0] = p.x; k[1] = p.y; k[2] = p.z; k[3] = (float)beach.simTime; } const float d = std::hypot(p.x - eye.x, std::hypot(p.y - eye.y, p.z - eye.z)); jolt = std::min(1.5f, jolt + set_[Settings::SHAKE] * power * 2.2f / (1 + 0.5f * d)); if (!mute) sound.boom = std::min(1.f, set_[Settings::VOLUME] * power * 2.f / (1 + 0.25f * d)); }
  void play() {
    if (!playable()) { jobs.clear(); return; } if (jobs.empty() || jobs.front().at > beach.simTime) return; const Job j = jobs.front(); if (j.type == 0) { if (blast == 0) { jobs.pop_front(); boom(j.p, j.size); } return; }
    if (spawn[3] != 0 || grab != 0) return; jobs.pop_front(); nextSlot(); spawn[0] = j.p.x; spawn[1] = j.p.y; spawn[2] = j.p.z; spawn[3] = j.type + (j.upright ? 0.25f : 0.f); spawnV[0] = j.v.x; spawnV[1] = j.v.y; spawnV[2] = j.v.z; spawnV[3] = j.size;
  }
#include "powers.inc"
  // the spot you look at: water or ground, no further than 25 m
  bool looksAt(Vec3& p) const { const float *w = beach.stateAt(9), *s = beach.stateAt(0); const float* q = w[3] > 0 ? w : s; if (q[3] <= 0) return false; p = { q[0], q[1], q[2] }; return std::hypot(p.x - eye.x, p.z - eye.z) < 25; }
  static float any(float a, float b) { return a + (b - a) * (rand() % 10000) / 10000.f; }
  enum Show { BLASTS, TOWER, WALL, ROCKRAIN, BALLRAIN, TIDE, CLEARALL };
  void show(int what) {
    Vec3 p; const Vec3 f{ std::sin(yaw), 0, std::cos(yaw) }, r{ -f.z, 0, f.x }; if (!looksAt(p)) p = { eye.x + f.x * 6, beach.stateAt(1)[3], eye.z + f.z * 6 }; double t = beach.simTime; const float S = 0.24f, X = 0.8f * S;   // half the height of a crate
    if (what == BLASTS) for (int i = 0; i < 7; i++) later({ t + 0.22 * i, 0, set_[Settings::BLAST], { p.x + f.x * 2.2f * i, p.y, p.z + f.z * 2.2f * i }, {}, false });
    if (what == TOWER) for (int y = 0; y < 10; y++) for (int k = 0; k < 4; k++) jobs.push_back({ t, 3, S, { p.x + (k & 1 ? 0.265f : -0.265f), p.y + X * 1.01f + y * 2.01f * X, p.z + (k & 2 ? 0.31f : -0.31f) }, {}, true });
    if (what == WALL) for (int y = 0; y < 7; y++) for (int k = 0; k < 8 - (y & 1); k++) jobs.push_back({ t, 3, S, { p.x, p.y + X * 1.01f + y * 2.01f * X, p.z + (k - 3.5f + 0.5f * (y & 1)) * 0.60f }, {}, true });
    if (what == ROCKRAIN || what == BALLRAIN) for (int i = 0; i < 90; i++) { const float a = any(0, 6.283f), d = 5 * std::sqrt(any(0, 1)); later({ t + 0.05 * i, what == ROCKRAIN ? 1 : 2, what == ROCKRAIN ? 0.08f + 0.26f * std::pow(any(0, 1), 2.f) : any(0.10f, 0.28f), { p.x + d * std::cos(a), p.y + 14, p.z + d * std::sin(a) }, { any(-1, 1), -6, any(-1, 1) }, false }); }
    if (what == TIDE) { bigWave = (float)beach.simTime; waveHigh = 2.6f; }
    if (what == CLEARALL) { jobs.clear(); order(6); }
  }
  // ---- Alt with a ball of water or earth in your hand: the mouse comes free, and you draw the ball out by its ends. Alt again puts the mouse back; a click drops it
  bool keepOrb = false, strand = false, endHeld = false; Vec3 endA, endB, endOff; float orbBase = 0.1f;   // the two ends as the camera sees them: right, up, ahead
  void stretchOrb(float) {
    const bool orb = held && beach.stateAt(2)[3] == 7 && !editing && !shovel; if (in.loose && (!orb || menuOpen || editing)) { in.loose = endHeld = false; if (!menuOpen && !editing && !testing) capture(true); } if (!orb) { if (strand || keepOrb) { keepOrb = strand = false; } return; }
    if (in.hit[VK_MENU]) {
      in.hit[VK_MENU] = false; in.loose = !in.loose; endHeld = false; ui.mDown = ui.mPressed = false;
      if (in.loose) { keepOrb = true; capture(false); POINT q; GetCursorPos(&q); ScreenToClient(hwnd, &q); ui.mx = q.x - ctx.boxX; ui.my = q.y - ctx.boxY; if (!strand) { orbBase = std::cbrt(std::max(0.01f, beach.stateAt(12)[0]) * 0.001f / 4.19f); const float z = 0.85f + 2 * orbBase; strand = true; morphPickup = false; endA = { 0, -0.16f - orbBase, z }; endB = { 0, -0.16f + orbBase, z }; } } else if (!testing) capture(true);
    }
    if (!in.loose) return; if (!ui.mDown) endHeld = false; auto under = [&](float z) { const float t = tan_(), w = (float)std::max(1u, ctx.box.width), h = (float)std::max(1u, ctx.box.height); return Vec3{ (2 * ui.mx / w - 1) * t * w / h * z, (1 - 2 * ui.my / h) * t * z, z }; };
    if (ui.mPressed) {
      const Vec3 C = add(endA, add(endB, endA, -1), 0.5f), ax = add(endB, endA, -1); const float L = std::sqrt(ax.x * ax.x + ax.y * ax.y + ax.z * ax.z); Vec3 m = under(C.z); const float k = std::clamp(((m.x - endA.x) * ax.x + (m.y - endA.y) * ax.y) / std::max(1e-5f, ax.x * ax.x + ax.y * ax.y), 0.f, 1.f), gap = std::hypot(m.x - endA.x - ax.x * k, m.y - endA.y - ax.y * k);
      if (gap < 1.5f * orbBase + 0.03f) { endHeld = true; if (L < 2.6f * orbBase) { Vec3 q{ m.x - C.x, m.y - C.y, 0 }; const float l = std::hypot(q.x, q.y); q = l > 0.1f * orbBase ? Vec3{ q.x / l, q.y / l, 0 } : Vec3{ 1, 0, 0 }; endA = add(C, q, -orbBase); endB = add(C, q, orbBase); } else if (k < 0.5f) std::swap(endA, endB); m = under(endB.z); endOff = add(endB, m, -1); }
    }
    if (endHeld) {
      if (in.wheel != 0) endB.z = std::clamp(endB.z * std::pow(1.08f, in.wheel), 0.4f, 12.f); const Vec3 m = under(endB.z); Vec3 to{ m.x + endOff.x, m.y + endOff.y, endB.z }, d = add(to, endA, -1); const float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), least = 1.1f * orbBase, most = 2 * orbBase * std::exp(2 * std::log(orbBase / 0.006f)); if (l > 1e-4f) endB = add(endA, d, std::clamp(l, least, most) / l);
    }
    in.wheel = 0;
  }
  // ---- clouds: the pass that goes through them, and the ones you moved. Their places ride along with the wind, like the noise they are made of
  struct Moved { planet::D3 from, to; double r; }; std::vector<Moved> moved; int cloudHeld = -1, cloudOdd = 0; double cloudWide = 900;
  planet::D3 wind() const { return W.drift; }
  void cloudNumbers(Globals& g) {
    const float q = set_[Settings::CLOUDQ], part = q < 36 ? 5.f : q < 70 ? 4.f : q < 110 ? 3.f : 2.5f; float w = std::ceil(ctx.size.width / part), h = std::ceil(ctx.size.height / part); if (const float k = w * h / 520000; k > 1) { w = std::floor(w / std::sqrt(k)); h = std::floor(h / std::sqrt(k)); }
    const float a = onPlanet() ? (float)(eye.y + W.datum) : 0, show = onPlanet() && !planet::body && set_.on(Settings::CLOUDS) ? std::clamp((a - 440) / 120, 0.f, 1.f) * std::clamp((13500 - a) / 2500, 0.f, 1.f) : 0; cloudOdd ^= 1;
    g.opt[8][0] = w; g.opt[8][1] = h; g.opt[9][0] = show; g.opt[9][1] = (float)cloudOdd; g.opt[9][2] = onPlanet() ? (float)moved.size() : 0; g.opt[9][3] = cloudHeld >= 0;
    if (onPlanet()) for (size_t i = 0; i < moved.size(); i++) { const planet::D3 o = W.chart.N + wind(), f = moved[i].from - o, t = moved[i].to - o; const float A[4] = { (float)f.x, (float)f.y, (float)f.z, (float)moved[i].r }, B[4] = { (float)t.x, (float)t.y, (float)t.z, 0 }; memcpy(g.cloudA[i], A, 16); memcpy(g.cloudB[i], B, 16); }
  }
  // the place among the clouds that the mouse points at
  bool cloudAt(planet::D3& q) const {
    if (!onPlanet() || planet::body) return false; const double H = eye.y + W.datum, O = planet::R + H, C = planet::R + 1850, b = aim[1] * O, c = O * O - C * C, d = b * b - c; double t = 1200; if (H < 1500) { if (aim[1] < 0.03) return false; t = -b + std::sqrt(d); } else if (H > 2400) { if (d < 0 || b > 0) return false; t = -b - std::sqrt(d); } if (t > 40000) return false;
    const planet::D3 n = under(); planet::D3 cx, cz; W.chart.axes(n, cx, cz); q = planet::unit(n * (O + aim[1] * t) + cx * (aim[0] * t) + cz * (aim[2] * t)) + wind(); return true;
  }
  static double cloudCover(planet::D3 q, double cover) { double n = 0.5 + 0.42 * planet::noise(15, q), a = 0.36; for (int i = 1; i < 4; i++) { n += planet::noise(15 + i, q) * a; a *= 0.52; } return n + 0.35 * cover; }
  bool grabCloud() {
    planet::D3 q; if (!cloudAt(q)) return false; auto gap = [&](planet::D3 a) { const planet::D3 d = a - q; return std::sqrt(planet::dot(d, d)) * planet::R; }; for (int i = (int)moved.size() - 1; i >= 0; i--) if (gap(moved[i].to) < moved[i].r) { cloudHeld = i; cloudOff = moved[i].to - q; return true; }
    if (cloudCover(q, cover()) < 0.62) return false; if (moved.size() >= 8) moved.erase(moved.begin()); moved.push_back({ q, q, cloudWide }); cloudHeld = (int)moved.size() - 1; cloudOff = {}; return true;
  }
  planet::D3 cloudOff;
  void dragCloud() {
    if (!ui.mDown || cloudHeld >= (int)moved.size()) { cloudHeld = -1; return; } planet::D3 q; if (cloudAt(q)) moved[cloudHeld].to = planet::unit(q + cloudOff - wind()) + wind(); if (ui.wheel) cloudWide = moved[cloudHeld].r = std::clamp(moved[cloudHeld].r * std::pow(1.12, ui.wheel), 250.0, 4000.0);
  }
  void menu(int W, int H) {
    using S = Settings; Settings& s = set_; const int w = std::min(700, W - 16), h = std::min(21 * (ui.lineH + 7) + 34, H - 16), x = 8, y = std::max(8, (H - h) / 2), rail = 150; ui.panel(x, y, w, h); ui.rect((float)x + rail, (float)y + 14, 1, h - 28.f, UI::LINE.r, UI::LINE.g, UI::LINE.b); bool changed = false;
    ui.text(x + 16.f, y + 13.f, "SETTINGS", 0.95f, 0.97f, 0.99f, 1, 1.2f, 1); ui.divider(x + 16.f, y + 43.f, rail - 32.f); for (int p = 0; p < S::PAGES; p++) { ui.cx = x + 14; ui.cy = y + 58 + p * (ui.lineH + 11); if (ui.button(S::PAGE[p], p == menuPage, rail - 28)) menuPage = p; }
    ui.cx = x + 14; ui.cy = y + h - 2 * (ui.lineH + 11) - 10; if (ui.button("Main menu", false, rail - 28)) { setMenu(false); capture(false); wantMenu = true; return; } ui.cx = x + 14; ui.cy = y + h - (ui.lineH + 11) - 10; if (ui.button("Resume (Esc)", true, rail - 28)) { setMenu(false); return; }
    ui.panelX = x + rail + 4; ui.cx = ui.cx0(); ui.cw = w - rail - 36; ui.cy = y + 16; ui.labelW = 214; const int l = s.level(), bw = std::min(82, (ui.cw - 36) / 6);
    for (int k = 0; k < S::LEVELS; k++) if (ui.button(S::LEVEL[k], k == l, bw)) { s.preset(k); changed = true; } ui.newline(); ui.labelf("%s   %u x %u shown at %u x %u   %.0f fps   card %.1f ms", l < 0 ? "Your own mixture" : S::LEVEL[l], ctx.low.width, ctx.low.height, ctx.size.width, ctx.size.height, fps, ctx.ms[0] + ctx.ms[1] + ctx.ms[2] + ctx.ms[3] + ctx.ms[4]); ui.cy += 6;
    if (menuPage == S::PICTURE) { int m = std::clamp((int)s[S::UPSCALER], 0, 3); static const std::vector<std::string> names(S::UPNAME, S::UPNAME + 4); if (ui.choice("Upscaler", m, names)) { s.v[S::UPSCALER] = (float)m; changed = true; }
      if (m == 3) ui.label(ctx.dlss.ready ? "DLSS by NVIDIA. Native is DLAA; it draws no larger than the window." : ("No DLSS: " + ctx.dlss.why + ". Using the first kind.").c_str());
      for (int k = 0; k < S::MODES; k++) { if (k == 4) ui.newline(); const bool is = !s.on(S::AUTO) && std::fabs(s[S::SCALE] - S::MODESCALE[k]) < 0.004f; if (ui.button(S::MODE[k], is, 118)) { s.v[S::SCALE] = S::MODESCALE[k]; s.v[S::AUTO] = 0; changed = true; } } ui.newline(); ui.cy += 2; }
    if (menuPage == S::WEATHERPAGE) { for (int k = 0; k < 5; k++) { if (ui.button(S::SKIES[k], (int)s[S::WEATHER] == k, k ? 84 : 150)) { s.v[S::WEATHER] = (float)k; changed = true; } } ui.newline(); ui.cy += 4; }
    if (menuPage == S::DISTANCE) { if (ui.button("ULTRA RENDER DISTANCE", false, 230)) { for (int i = 0; i < S::COUNT; i++) if (S::D[i].page == S::DISTANCE) s.v[i] = S::D[i].level[5]; changed = true; } if (ui.button("Back to usual", false, 130)) { s.normal(S::DISTANCE); changed = true; } ui.newline(); }
    for (int i = 0; i < S::COUNT; i++) { const S::Def& d = S::D[i]; if (d.page != menuPage || d.kind == S::CHOICE) continue; float& v = s.v[i];
      if (d.kind == S::CHECK) { bool b = v > 0.5f; if (ui.checkbox(d.name, b)) changed = true; v = b; ui.cy += 3; }
      else if (d.kind == S::PERCENT) { float p = v * 100; ui.keyFor = &v; if (ui.sliderF(d.name, p, d.lo * 100, d.hi * 100, "%.0f %%")) { v = std::round(p) / 100; changed = true; if (i == S::SCALE) s.v[S::AUTO] = 0; } ui.keyFor = nullptr; }
      else { float p = v; ui.keyFor = &v; if (ui.sliderF(d.name, p, d.lo, d.hi, d.kind == S::WHOLE ? "%.0f" : "%.2f")) { v = d.kind == S::WHOLE ? std::round(p) : p; changed = true; } ui.keyFor = nullptr; }
      if (i == S::AREA) { const int n = S::cellsFor(v); ui.labelf(n == (onPlanet() ? beach.N : 768) ? "  %.1f m: %d x %d cells, about %.0f MB on the card" : "  %.1f m from the next start: %d x %d cells, about %.0f MB on the card, frames cost more", n * 0.05f, n, n, n * (double)n * 16 * 15 / 1e6 + 25.0 * n * n * 4 / 1e6); } }
    if (menuPage == S::RECORDPAGE) {
      int q = (int)s[S::RECRATE], z = (int)s[S::RECSIZE]; static const std::vector<std::string> rates{ "24", "30", "60", "120" }, sizes(Recorder::SIZE, Recorder::SIZE + Recorder::SIZES);
      if (ui.choice("Frames a second", q, rates)) { s.v[S::RECRATE] = (float)q; changed = true; } if (ui.choice("Size of the film", z, sizes)) { s.v[S::RECSIZE] = (float)z; changed = true; }
      { int at = filmPlace.now_(); if (ui.dropdown("Save to", at, filmPlace.names, filmPlace.open) && !testing) { filmPlace.pick(hwnd, at); ui.mDown = ui.mPressed = ui.mReleased = false; } ui.labelf("  %s   %.0f GB free", FilmPlace::shown(filmPlace.at).c_str(), filmPlace.freeGB); } ui.cy += 6;
      if (ui.button(filmer.busy ? "Finishing the last film..." : "RECORD (F9)", true, 230) && !filmer.busy) { setMenu(false); filmAsked = true; return; } if (ui.button("Open the folder", false, 150)) { const std::wstring& d = filmPlace.at; CreateDirectoryW(d.c_str(), nullptr); ShellExecuteW(nullptr, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL); } ui.newline();
      ui.label("The game slows down while it records, and waits for every picture."); ui.label("The film plays at full speed and never stutters. F9 or Esc stops."); ui.label("You hear nothing meanwhile: the sound is in the film."); if (const std::string t = filmer.said(); !t.empty()) { ui.cy += 4; ui.label(t.c_str()); } }
    if (menuPage == S::LOOK) changed |= ui.sliderF("Time of day", sunAngle, onPlanet() ? 0.f : -0.05f, onPlanet() ? 6.28f : 3.19f);
    if (menuPage == S::PHYSICS) { const struct { const char* n; float g; } P[] = { { "Earth", 9.81f }, { "Moon", 1.62f }, { "Mars", 3.71f }, { "Jupiter", 24.8f }, { "None", 0 } }; for (auto& p : P) if (ui.button(p.n, std::fabs(s[S::GRAVITY] - p.g) < 0.02f, 76)) { s.v[S::GRAVITY] = p.g; changed = true; } ui.newline(); }
    if (menuPage == S::WEATHERPAGE) { ui.labelf("Now: %s, wind %.0f m/s", S::SKIES[kind], windy()); ui.label("K goes to the next kind of weather while you play."); }
    if (menuPage == S::SHOWCASE) showcase(); else if (menuPage == S::POWERPAGE) powerPage(); else if (menuPage != S::DISTANCE) { ui.cy += 4; if (ui.button("Put this page back to normal", false)) { s.normal((S::Page)menuPage); changed = true; } }
    ui.labelW = 130; if (changed) { s.dirty = true; give(); }
  }
  void showcase() {
    if (!beach.live()) { ui.label("Come down to the ground first."); return; } ui.label("These happen at the spot you look at."); auto go = [&](const char* n, int what) { if (ui.button(n, true, 168)) { setMenu(false); show(what); } };
    go("Row of blasts", BLASTS); go("Giant wave", TIDE); ui.newline(); go("Crate tower", TOWER); go("Crate wall", WALL); ui.newline(); go("Rain of rocks", ROCKRAIN); go("Rain of balls", BALLRAIN); ui.newline(); go("Clear it all away", CLEARALL); ui.newline();
    Settings& s = set_; bool c = false; ui.label("Time:"); const struct { const char* n; float v; } T[] = { { "Normal", 1 }, { "Slow", 0.25f }, { "Very slow", 0.08f } }; for (auto& t : T) if (ui.button(t.n, std::fabs(speedOfTime - t.v) < 0.01f, 96)) { s.v[Settings::SPEED] = t.v; c = true; } ui.newline();
    ui.label("Gravity:"); const struct { const char* n; float v; } Gv[] = { { "Earth", 9.81f }, { "Moon", 1.62f }, { "None", 0 } }; for (auto& t : Gv) if (ui.button(t.n, std::fabs(s[Settings::GRAVITY] - t.v) < 0.02f, 96)) { s.v[Settings::GRAVITY] = t.v; c = true; } ui.newline();
    ui.sliderF("Blast strength", s.v[Settings::BLAST], 0.2f, 3); ui.label("H blast   B ball   C crate   R rock   G wave"); ui.label("Alt with a clump in your hand: pull it out long"); if (c) { s.dirty = true; give(); }
  }

  float saidFilm = 0;   // seconds the news of a finished film stays
  bool plain = false;   // nothing over the picture, for taking one
  void panels() {
    const int W = ctx.box.width, H = ctx.box.height; ui.begin(W, H); if (plain) return;
    if (set_.on(Settings::SHOWFPS) || menuOpen) { char t[64]; snprintf(t, sizeof t, "%.0f fps", fps); const float x = W - ui.textW(t) - 20.f, y = float(editing ? 60 : 8); ui.chip(x, y, ui.textW(t) + 14.f, ui.lineH + 6.f, 0.6f); ui.text(x + 7, y + 3, t, 0.75f, 1.0f, 0.85f); }
    if (menuOpen) { menu(W, H); return; }
    if (filmer.on && !set_.on(Settings::RECWORDS) || saidFilm > 0) {   // only on your screen, not in the film
      char t[200]; if (filmer.on) snprintf(t, sizeof t, "REC  %.1f s of film   F9 = stop", filmer.seconds()); else snprintf(t, sizeof t, "%s", filmer.said().c_str()); const float x = (W - ui.textW(t)) / 2.f, y = ui.lineH + 22.f; ui.chip(x - 22, y, ui.textW(t) + 32.f, ui.lineH + 8.f, 0.7f); if (filmer.on) ui.rect(x - 14, y + ui.lineH / 2.f, 8, 8, 0.95f, 0.15f, 0.12f, 1); ui.text(x, y + 4, t, 1, 0.95f, 0.92f); }
    if (!editing && (in.look || testing)) {   // a small crosshair, brighter over something you can take
      const float *t = beach.stateAt(10), *w = beach.stateAt(9); const bool can = !shovel && !held && t[3] < 3.6f, wet = can && w[3] > 0; const float x = std::floor(W / 2.f), y = std::floor(H / 2.f), a = can ? 0.95f : 0.50f, r = wet ? 0.55f : 1.f, g = wet ? 0.88f : 1.f;
      if (!held) { const float L[5][4] = { { -1, -1, 2, 2 }, { -8, -1, 4, 2 }, { 4, -1, 4, 2 }, { -1, -8, 2, 4 }, { -1, 4, 2, 4 } }; for (int k = 0; k < (can ? 5 : 1); k++) ui.rect(x + L[k][0] - 1, y + L[k][1] - 1, L[k][2] + 2, L[k][3] + 2, 0, 0, 0, 0.35f * a); for (int k = 0; k < (can ? 5 : 1); k++) ui.rect(x + L[k][0], y + L[k][1], L[k][2], L[k][3], r, g, 1, a); }
      else if (hasStick()) {
        const char* s = "Hold LMB and aim at dry ground to trace   E put stick down";
        ui.chip(6, H - ui.lineH - 12.f, ui.textW(s) + 12.f, ui.lineH + 8.f, 0.55f);
        ui.text(12, H - ui.lineH - 8.f, s, 1, 0.94f, 0.80f);
        ui.rect(x - 2, y - 2, 4, 4, 0, 0, 0, 0.5f);
        ui.rect(x - 1, y - 1, 2, 2, 1, 1, 1, 0.8f);
      }
      else if (clickHold && !shovel) { const char* s = beach.stateAt(2)[3] >= 8 ? "Hold RMB = pour   Let go = put down" : morphPickup && beach.stateAt(2)[3] == 7 ? "Wheel: flatten / stretch   Release: drop   RMB: throw" : in.loose ? "Drag an end of it as far as you like   Wheel: nearer or further   Alt: mouse back" : keepOrb ? "Click = drop   RMB = throw   Alt = pull it longer" : "Let go = drop   RMB = throw   Alt = pull it out long with the mouse"; ui.text(W / 2.f - ui.textW(s) / 2.f, H - 2.f * ui.lineH - 18.f, s, 1, 1, 1, 0.8f); }
    }
    if (note > 0 && !editing) { char t[120]; snprintf(t, sizeof t, "Picture: %s   drawn at %u x %u, shown at %u x %u   %.0f fps   U = next", Picture::NAME[picture.mode], ctx.low.width, ctx.low.height, ctx.size.width, ctx.size.height, fps); const float x = W - ui.textW(t) - 20.f, y = set_.on(Settings::SHOWFPS) ? 8.f + ui.lineH + 10 : 8.f; ui.chip(x, y, ui.textW(t) + 14.f, ui.lineH + 8.f, 0.7f); ui.text(x + 7, y + 4, t, 0.9f, 0.96f, 1.0f); }
    if (onPlanet() && !editing) {
      char t[240]; const double alt = eye.y + this->W.datum - (planet::body ? std::max(0.0, planet::height(under(), true)) : 0), v = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
const char* at = planet::body ? "Moon   " : ""; char how[32]; if (alt > 2000) snprintf(how, sizeof how, "%.1f km up", alt / 1000); else snprintf(how, sizeof how, "%.0f m up", alt); char go[32]; if (v > 2000) snprintf(go, sizeof go, "%.1f km/s", v / 1000); else snprintf(go, sizeof go, "%.0f m/s", v);
      if (bubble) snprintf(t, sizeof t, "%s%s   no gravity   WASD, Space, Ctrl: float   Shift faster   F: fly on", at, how); else if (!fly) snprintf(t, sizeof t, "%sGravity %.2f m/s2   Space: jump   Space again in the air: fly", at, grav()); else if (inSpace) snprintf(t, sizeof t, "%s%s   %s   speed x%.1f (wheel)   WASD fly   Space / Ctrl up, down   Q / E roll   Shift faster", at, how, go, pace); else snprintf(t, sizeof t, "%s%s   %s   speed x%.1f (wheel)   WASD fly   Space / Ctrl up, down   Shift faster   F land", at, how, go, pace);
      if (fly || hint > 0 || planet::body) { ui.chip(6, 8, ui.textW(t) + 14.f, ui.lineH + 8.f, 0.6f); ui.text(13, 12, t, 0.9f, 0.96f, 1.0f); }
    }
    if (onPlanet() && !editing && saidSky > 0) { char t[120]; snprintf(t, sizeof t, "Weather: %s   wind %.0f m/s   K = next", Settings::SKIES[(int)set_[Settings::WEATHER]], windy()); ui.chip(6, 14.f + ui.lineH + 8, ui.textW(t) + 14.f, ui.lineH + 8.f, 0.6f); ui.text(13, 18.f + ui.lineH + 8, t, 0.9f, 0.96f, 1.0f); }
    if (onPlanet() && !editing && inSpace) marker(W, H); if (!editing) powerPanels(W, H);
    if (!editing) {
      if (crouching()) { ui.chip(6,H-2.0f*ui.lineH-24,72,ui.lineH+6,0.77f); ui.text(13,H-2.0f*ui.lineH-21,"CROUCH",0.77f,0.94f,0.86f); }
      const float* disc = beach.stateAt(8); const int result = (int)disc[0];
      if (result == 2 && (discBest < 0.f || disc[1] < discBest)) discBest = disc[1];
      discStatus = result;
      if (map == 0 && (in.look || testing) && !shovel && (result != 0 || hint > 0.f)) {
        char text[150];
        if (result == 1) snprintf(text, sizeof text, "Flying disc  |  in flight  %.1f s", disc[2]);
        else if (result == 2) snprintf(text, sizeof text, "Flying disc  |  %s  %.2f m from center  |  Best %.2f m  |  T retry", disc[1] <= 1.2f ? "Inside the ring!" : "Landed", disc[1], discBest);
        else if (result == 3) snprintf(text, sizeof text, "Flying disc  |  Splash! Aim for the inland ring  |  T retry");
        else snprintf(text, sizeof text, "T throw a flying disc  |  Find the orange ring inland near the shovel");
        ui.chip(6, 8, ui.textW(text) + 14.f, ui.lineH + 8.f, 0.74f); ui.text(13, 12, text, 1.0f, 0.94f, 0.80f);
      }
      const char* s = shovel ? (load > 0 ? "LMB tip the sand out   RMB fling it   E put the shovel down" : "LMB scoop sand   E put the shovel down") : "LMB take clump   Shift+LMB + wheel reshape   RMB pile   E pick up   Ctrl crouch   Delete editor   Esc settings"; const float a = std::clamp(hint, 0.f, 1.f);
      if (a > 0 && !hasStick()) { ui.chip(6, H - ui.lineH - 12.f, ui.textW(s) + 12.f, ui.lineH + 8.f, 0.45f * a); ui.text(12, H - ui.lineH - 8.f, s, 1, 1, 1, a); }
      if (!in.look && !testing) { s = "Click to play   (Delete = editor, Esc = settings)"; ui.chip(W / 2.f - ui.textW(s) / 2.f - 10, H / 2.f + 25, ui.textW(s) + 20.f, ui.lineH + 9.f, 0.7f); ui.text(W / 2.f - ui.textW(s) / 2.f, H / 2.f + 30, s, 1, 1, 1); } return;
    }
    const int chosen = (int)beach.stateAt(2)[2];
    const UI::Workbench pane{W,H}; const int wasPage=editorPage;
    ui.editorShell(pane,onPlanet() ? "PLANET EDITOR" : map ? "MOSSBROOK EDITOR" : "BEACH EDITOR","Shoreline tools  /  RMB-drag to look",editorPage);
    if (editorPage!=wasPage) { place=0; painting=false; }
    ui.cx=W-334; ui.cy=9;
    if (ui.button("Main menu", false, 84)) wantMenu = true;
    if (ui.button("Screenshot", false, 94)) shot = docs + L"\\beach_screenshot.png";
    if (ui.button("Play (Delete)", true, 134)) { setEdit(false); return; }
    static const char* titles[]={"INSPECTOR","PROP LIBRARY","GROUND SCULPT","SEA & LIGHT"};
    ui.editorDock(pane,titles[editorPage],editorOffsets[editorPage]);
    if (editorPage==1 && ui.header("Add things", openAdd)) {
      ui.label("Spawn: puts one in front of you."); ui.label("Place: then click the ground.");
      for (int t : { 5, 4, 3, 2, 1, 8, 9 }) { ui.cx = ui.cx0(); ui.text((float)ui.cx, ui.cy + 4.f, NAME[t], 0.86f, 0.89f, 0.93f); ui.cx = ui.cx0() + ui.cw - 132;
        if (has(t)) { if (ui.button("Place", place == t + 2, 62)) place = place == t + 2 ? 0 : t + 2; if (ui.button("Spawn", true, 62)) { Vec3 d = fwd(); put(t, { eye.x + d.x * 1.6f, eye.y + d.y * 1.6f, eye.z + d.z * 1.6f }); } } else ui.text((float)ui.cx, ui.cy + 4.f, "file missing", 0.9f, 0.5f, 0.4f); ui.newline(); }
      ui.cx = ui.cx0(); ui.sliderF("Rock size (m)", sizes[1], 0.04f, 0.6f); ui.sliderF("Ball size (m)", sizes[2], 0.05f, 0.6f); ui.sliderF("Crate size (m)", sizes[3], 0.08f, 0.6f);
      if (ui.button("Remove all added", false)) order(6); ui.newline();
    }
    if (editorPage==2 && ui.header("Brush tools", openScene)) {
      if (ui.button("Dig",place==1)) place=1;
      if (ui.button("Pile",place==2)) place=2;
      if (ui.button("Pull",place==PULL)) place=PULL;
      if (ui.button("Select",place==0)) place=0;
      ui.newline(); ui.label("Pile up:"); for (int k = 0; k < (onPlanet() ? 5 : 4); k++) if (ui.button(STUFF[k], stuff == k)) { stuff = k; place = 2; } ui.newline();
      ui.sliderF("Brush (m)",brush,0.1f,2.5f);
      ui.label(place==PULL ? "Take the ground with LMB and drag it." : "Hold LMB to shape the ground.");
    }
    if (editorPage==0 && ui.header("Selected prop", openInsp)) {
      if (!chosen) ui.label("LMB something on the beach to select it.");
      else {
        const float* b = beach.stateAt(6); ui.label(NAME[std::clamp((int)b[0],0,10)],0.92f,0.96f,1.0f);
        ui.labelf("Mass      %.2f kg",b[1]); ui.labelf("Speed     %.1f m/s",b[2]); ui.labelf("Height    %.0f cm",b[3]*200);
        if (ui.button("Bigger", false)) order(7, 1.15f); if (ui.button("Smaller", false)) order(7, 1 / 1.15f); if (ui.button("Lift 1 m", false)) order(8); if (ui.button("Delete")) order(5); ui.newline();
      }
    }
    if (editorPage==3 && ui.header("Sea and time", openSea)) {
      ui.sliderF("Wave height", waves, 0, 2); ui.sliderF("Speed of time", speedOfTime, 0, 1); ui.checkbox("Sand soaks up water", soak);
      if (ui.button("Big wave (G)")) { bigWave = (float)beach.simTime; waveHigh = 1; } if (ui.button(map ? "Reset the land" : "Reset the beach", false)) reset = true; ui.newline();
    }
    if (editorPage==3 && ui.header("Picture", openPicture)) {
      for (int k = 0; k < Picture::N; k++) { if (k == 3) ui.newline(); if (ui.button(Picture::NAME[k], picture.mode == k, 84)) picture.set(k); } ui.newline(); ui.labelf("Drawn at %u x %u", ctx.low.width, ctx.low.height); ui.sliderF("Sharpness", picture.sharpen, 0, 1.5f);
    }
    if (editorPage==3 && ui.header("Light and sound", openLook)) {
      ui.sliderF("Sun", sunAngle, -0.05f, 3.19f); ui.sliderF("Brightness", exposure, 0.3f, 2.5f); bool on = !mute; ui.checkbox("Sound (N)", on); mute = !on;
    }
    ui.editorDockEnd(pane,editorOffsets[editorPage]);
    char timing[140]; snprintf(timing,sizeof timing,"FRAME  %.1f ms   |   SIM  %.1f ms   |   DRAW  %.1f ms   |   %.0f FPS",fps>0 ? 1000/fps : 0,ctx.ms[1],ctx.ms[3],fps);
    ui.editorFooter(pane,timing,editorBlob ? "Blob: LMB move   Shift+LMB rotate   Wheel shape   E drop" : place==PULL ? "Hold LMB on the ground and drag: up, down or sideways   Wheel how wide" : place==0 ? "LMB drag   Wheel distance   RMB look" : place<3 ? "Hold LMB to sculpt   Wheel brush size" : "LMB on the sand to place the selected prop");
  }
  // in space: where the other body is, with its distance; at the edge of the picture if it is out of sight
  void marker(int w, int h) {
    const double far_ = std::sqrt(planet::dot(other(), other())) - (planet::body ? planet::RPLANET : planet::RMOON); const planet::D3 o = planet::unit(other()), n = under(); planet::D3 cx, cz; W.chart.axes(n, cx, cz); const Vec3 d{ (float)planet::dot(o, cx), (float)planet::dot(o, n), (float)planet::dot(o, cz) }, F = fwd(), R = right(), U = cross(R, F);
    auto on = [&](Vec3 a) { return a.x * d.x + a.y * d.y + a.z * d.z; }; const float T = tan_(), z = on(F); float x = on(R) / T * h / w, y = on(U) / T; const bool seen_ = z > 0.01f && std::fabs(x / z) < 0.96f && std::fabs(y / z) < 0.92f; if (seen_) { x /= z; y /= z; } else { const float m = std::max(std::fabs(x) / 0.92f, std::fabs(y) / 0.86f) + 1e-6f; x /= m; y /= m; }
    char t[64]; snprintf(t, sizeof t, "%s%s  %.0f km", planet::body ? "Planet" : "Moon", gone() ? " (in pieces)" : "", far_ / 1000); const float r = std::asin(std::min(1.0, (planet::body ? planet::RPLANET : planet::RMOON) / (far_ + 1))) / T * h * 0.5f, px = (x + 1) * 0.5f * w, py = (1 - y) * 0.5f * h, tw = (float)ui.textW(t); if (seen_ && r > h * 0.3f) return; const float tx = std::clamp(px - tw / 2, 8.f, w - tw - 8), ty = std::clamp(py + (seen_ ? r + 8 : 0), 40.f, (float)h - ui.lineH - 8); ui.chip(tx - 6, ty - 3, tw + 12, ui.lineH + 6.f, 0.55f); ui.text(tx, ty, t, 0.9f, 0.96f, 1.0f);
  }
  // ---- the Pull tool: the ground you took hold of follows the mouse, in the upright plane that faces you
  static constexpr int PULL = 20; bool pulling = false; Vec3 pullAt;
  void pull(float dt) {
    const Vec3 f{ std::sin(yaw), 0, std::cos(yaw) }; const float n = aim[0] * f.x + aim[2] * f.z; if (n < 0.03f) return; const float t = ((pullAt.x - eye.x) * f.x + (pullAt.z - eye.z) * f.z) / n; const Vec3 to{ eye.x + aim[0] * t, eye.y + aim[1] * t, eye.z + aim[2] * t }; const float dx = to.x - pullAt.x, dz = to.z - pullAt.z, l = std::hypot(dx, dz), k = l > 1e-4f ? std::min(1.f, 2.5f * dt / l) : 0; pullAt.x += dx * k; pullAt.z += dz * k; pullAt.y = std::min(to.y, 12.f);
  }
  // what the mouse does outside the panels
  void editWorld() {
    const float x = 2.f * ui.mx / std::max(1u, ctx.box.width) - 1, y = 1 - 2.f * ui.my / std::max(1u, ctx.box.height), tanV = tan_(), asp = (float)ctx.box.width / std::max(1u, ctx.box.height);
    Vec3 d = fwd(), r{ -std::cos(yaw), 0, std::sin(yaw) }, u{ r.y * d.z - r.z * d.y, r.z * d.x - r.x * d.z, r.x * d.y - r.y * d.x }; float a[3] = { d.x + r.x * x * tanV * asp + u.x * y * tanV, d.y + r.y * x * tanV * asp + u.y * y * tanV, d.z + r.z * x * tanV * asp + u.z * y * tanV }, n = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    for (int i = 0; i < 3; i++) aim[i] = a[i] / n;
    tool[0] = 0;
    if (editorBlob) {
      if (beach.stateAt(2)[3] != 7.f || in.hit['E']) { order(4); editorBlob = blobDrag = blobRotate = false; return; }
      if (!ui.mDown || ui.wantsMouse || in.turn) blobDrag = blobRotate = false;
      if (ui.mPressed && !ui.wantsMouse && !in.turn && grab == 0) {
        blobRotate = in.key[VK_SHIFT]; blobDrag = !blobRotate;
        blobMouseX = ui.mx; blobMouseY = ui.my;
        if (blobDrag) order(13);
      }
      if (blobRotate && grab==0 && (ui.mx!=blobMouseX || ui.my!=blobMouseY)) {
        const float k=4.5f/std::max(1u,ctx.box.height);
        blobRoll=std::clamp((ui.mx-blobMouseX)*k,-0.8f,0.8f);
        blobPitch=std::clamp((ui.my-blobMouseY)*k,-0.8f,0.8f);
        blobMouseX=ui.mx; blobMouseY=ui.my; order(14);
      }
      if (ui.wheel && !ui.wantsMouse) morphWheel((float)ui.wheel);
      return;
    }
    if (cloudHeld >= 0) { dragCloud(); return; }
    if (ui.mPressed && !ui.wantsMouse && !in.turn && place == 0 && !(beach.live() && beach.stateAt(0)[3] > 0.5f) && grabCloud()) return;   // nothing but sky: a cloud
    if (ui.mPressed && !ui.wantsMouse && grab == 0 && spawn[3] == 0) {
      const float* hit = beach.stateAt(0);
      if (place == PULL) { if (hit[3] > 0.5f) { pulling = true; pullAt = { hit[0], hit[1], hit[2] }; } } else if (place == 0) { order(3); dragging = true; } else if (place < 3) painting = true; else if (hit[3] > 0.5f) put(place - 2, { hit[0], hit[1] + (place == 7 ? 0.08f : sizes[place - 2] * 1.3f), hit[2] });
    }
    if (!ui.mDown) pulling = false; if (pulling) { pull(1 / 60.f); tool[0] = 3; }
    if (!ui.mDown) { if (dragging && grab == 0) { order(4); dragging = false; } painting = false; }
    if (painting) tool[0] = place == 1 ? 1.f : 2.f;
    if (ui.wheel && !ui.wantsMouse) { if (dragging) { if (grab == 0) order(9, std::pow(1.1f, (float)ui.wheel)); } else brush = std::clamp(brush * std::pow(1.12f, (float)ui.wheel), 0.1f, 2.5f); }
  }

  // ---- the shovel. E picks it up; LMB drives the blade into the sand you look at and lifts a load, LMB again tips the load
  // out there, RMB flings it. The load leaves as flying grains, so every litre that was dug lands somewhere again.
  static constexpr float BITE = 0.13f, DEEP = 0.10f, DIG = 0.16f, GRAINS = 160;   // radius and depth of one bite (m), seconds in the sand, grains in a load
  enum Act { REST, SCOOP, TIP, FLING }; Act act = REST; bool shovel = false, wasL = false, wasR = false; float load = 0, loadWet = 0, shake = 0, actT = 0, poured = 0, from = 0, pour[4] = {}, pourV[4] = {}, holdP[4] = {}, holdQ[4] = { 0, 0, 0, 1 }, dig = 0; Vec3 mark;
  static Vec3 add(Vec3 a, Vec3 b, float k = 1) { return { a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; } static Vec3 mix(Vec3 a, Vec3 b, float t) { return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t }; }
  static Vec3 cross(Vec3 a, Vec3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; } static Vec3 unit(Vec3 a) { float n = std::max(1e-6f, std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z)); return { a.x / n, a.y / n, a.z / n }; }
  static float ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
  void useShovel(float dt) {
    const float* st = beach.stateAt(2); const bool have = held && st[3] == 5 && !editing; if (have && !shovel) { act = REST; load = 0; hint = 12; } dig = 0; pour[3] = 0;
    const bool l = in.left && !wasL, r = in.right && !wasR; wasL = in.left; wasR = in.right; const Vec3 H{ std::sin(yaw), 0, std::cos(yaw) }, R{ -std::cos(yaw), 0, std::sin(yaw) }; const Vec3 d = fwd();
    if (!have) { if (shovel && load > 0) spill(add(eye, H, 0.6f), { 0, 0, 0 }, (int)std::lround((1 - poured) * GRAINS)); shovel = false; if (pour[3] == 0) load = 0; return; }
    shovel = true; tool[0] = 0; const float* hit = beach.stateAt(0); const Vec3 at{ hit[0], hit[1], hit[2] }; const float reach = std::hypot(at.x - eye.x, std::hypot(at.y - eye.y, at.z - eye.z)); const bool near_ = hit[3] > 0.5f && reach < 2.7f;
    if (act == REST) { if (l && load == 0 && near_) { act = SCOOP; actT = 0; mark = at; } else if (l && load > 0) { act = TIP; actT = 0; from = poured; mark = near_ ? at : add(add(eye, H, 1.1f), { 0, -0.9f, 0 }); } else if (r && load > 0) { act = FLING; actT = 0; from = poured; } }
    actT += dt;
    // where the middle of the shovel is, where its blade points, and the side the blade opens to
    Vec3 C = add(add(add(eye, H, 0.60f), R, 0.20f), { 0, -0.30f + 0.38f * std::sin(pitch), 0 }), D = unit(add(H, { 0, load > 0 ? 0.04f : 0.6f * std::sin(pitch) - 0.10f, 0 })), U{ 0, 1, 0 };
    auto pose = [&](Vec3 tip, Vec3 dir, Vec3& c) { c = add(tip, dir, -0.30f); };
    if (act == SCOOP) {                // down to the sand, in and forward, then up with the blade level
      const Vec3 in1 = unit(add(H, { 0, -1.1f, 0 })), in2 = unit(add(H, { 0, -0.25f, 0 })); Vec3 a, b, e; pose(add(mark, { 0, 0.02f, 0 }), in1, a); pose(add(add(mark, H, 0.10f), { 0, -0.05f, 0 }), in2, b); pose(add(add(mark, H, 0.08f), { 0, 0.18f, 0 }), unit(add(H, { 0, 0.08f, 0 })), e); const float t1 = 0.18f, t2 = t1 + DIG, t3 = t2 + 0.16f, t4 = t3 + 0.22f;
      if (actT < t1) { float k = ease(actT / t1); C = mix(C, a, k); D = unit(mix(D, in1, k)); }
      else if (actT < t2) { float k = (actT - t1) / DIG; C = mix(a, b, k); D = unit(mix(in1, in2, k)); dig = std::min(dt, t2 - actT + dt) ; }
      else if (actT < t3) { float k = ease((actT - t2) / 0.16f); C = mix(b, e, k); D = unit(mix(in2, unit(add(H, { 0, 0.08f, 0 })), k)); }
      else { float k = ease((actT - t3) / 0.22f); C = mix(e, C, k); D = unit(mix(unit(add(H, { 0, 0.08f, 0 })), D, k)); }
      const float done = std::clamp((actT - t1) / DIG, 0.f, 1.f); if (done > load) { tool[0] = 1; dig = done - load; if (load == 0) for (int k = 0; k < 3; k++) loadMat[k] = beach.stateAt(10)[k]; load = done; loadWet = beach.stateAt(1)[2]; }   // dig: the part of the bite taken this frame
      if (actT >= t4) { act = REST; load = 1; }
    } else if (act == TIP) {           // over the spot, roll the blade over, come back
      Vec3 over; pose(add(add(mark, H, 0.10f), { 0, 0.22f, 0 }), H, over); const float k = ease(actT / 0.22f) * (1 - ease((actT - 0.75f) / 0.25f)), roll = 2.4f * ease((actT - 0.18f) / 0.28f) * (1 - ease((actT - 0.75f) / 0.2f)); C = mix(C, over, k); D = unit(mix(D, H, k)); U = add(Vec3{ 0, std::cos(roll), 0 }, R, std::sin(roll));
      if (actT > 0.30f) spill(add(C, D, 0.2f), { 0, -0.2f, 0 }, (int)(GRAINS * std::min(1.f, from + (1 - from) * (actT - 0.30f) / 0.30f) + 0.5f) - (int)std::lround(poured * GRAINS)); if (actT >= 1.0f) act = REST;
    } else if (act == FLING) {         // back, then a fast swing forward and up
      const float back = ease(actT / 0.16f) * (1 - ease((actT - 0.16f) / 0.12f)), out = ease((actT - 0.16f) / 0.14f) * (1 - ease((actT - 0.42f) / 0.25f)); C = add(add(add(C, H, 0.35f * out - 0.22f * back), { 0, 1, 0 }, 0.26f * out - 0.10f * back), R, -0.1f * out); D = unit(add(D, { 0, 1, 0 }, 0.8f * out - 0.2f * back));
      if (actT > 0.24f) { const Vec3 v = add(Vec3{ d.x * 5.2f, d.y * 5.2f, d.z * 5.2f }, { 0, 1, 0 }, 1.6f); spill(add(C, D, 0.25f), v, (int)(GRAINS * std::min(1.f, from + (1 - from) * (actT - 0.24f) / 0.08f) + 0.5f) - (int)std::lround(poured * GRAINS)); } if (actT >= 0.68f) act = REST;
    }
    // loose grains roll off the heap while you carry it: the faster you move or turn, the more. They are part of the load
    if (act == REST && load > 0) { const float go = std::hypot(C.x - holdP[0], std::hypot(C.y - holdP[1], C.z - holdP[2])) / std::max(dt, 1e-3f); shake += dt * std::min(go, 4.f) * 2.5f; if (shake > 1) { shake = 0; spill(add(add(C, D, 0.16f + 0.10f * (rand() % 100) / 100), { R.x * (rand() % 2 ? 0.07f : -0.07f), 0.02f, R.z * (rand() % 2 ? 0.07f : -0.07f) }), { 0, 0, 0 }, 1); } } else shake = 0;
    if (act == REST && poured >= 0.999f) { load = 0; poured = 0; }
    // axes of the model: the blade is at -x, it opens to +y
    const Vec3 X{ -D.x, -D.y, -D.z }, Z = unit(cross(X, U)), Y = cross(Z, X); const float m[9] = { X.x, Y.x, Z.x, X.y, Y.y, Z.y, X.z, Y.z, Z.z }, tr = m[0] + m[4] + m[8]; float* q = holdQ;
    if (tr > 0) { float s = std::sqrt(tr + 1) * 2; q[3] = s / 4; q[0] = (m[7] - m[5]) / s; q[1] = (m[2] - m[6]) / s; q[2] = (m[3] - m[1]) / s; } else if (m[0] > m[4] && m[0] > m[8]) { float s = std::sqrt(1 + m[0] - m[4] - m[8]) * 2; q[3] = (m[7] - m[5]) / s; q[0] = s / 4; q[1] = (m[1] + m[3]) / s; q[2] = (m[2] + m[6]) / s; }
    else if (m[4] > m[8]) { float s = std::sqrt(1 + m[4] - m[0] - m[8]) * 2; q[3] = (m[2] - m[6]) / s; q[0] = (m[1] + m[3]) / s; q[1] = s / 4; q[2] = (m[5] + m[7]) / s; } else { float s = std::sqrt(1 + m[8] - m[0] - m[4]) * 2; q[3] = (m[3] - m[1]) / s; q[0] = (m[2] + m[6]) / s; q[1] = (m[5] + m[7]) / s; q[2] = s / 4; }
    holdP[0] = C.x; holdP[1] = C.y; holdP[2] = C.z;
  }
  // n grains leave the blade this frame (64 at most: the rest follows in the next ones)
  void spill(Vec3 p, Vec3 v, int n) {
    n = std::clamp(n, 0, 64); pour[0] = p.x; pour[1] = p.y; pour[2] = p.z; pour[3] = (float)n; pourV[0] = v.x; pourV[1] = v.y; pourV[2] = v.z; pourV[3] = 3.14159265f * BITE * BITE / 2 * DEEP / (0.05f * 0.05f) / GRAINS; poured += n / GRAINS;   // amounts are heights in a 5 cm cell
  }

  void toss(int type, float size, float speed) { Vec3 d = fwd(); spawn[0] = eye.x + d.x * 0.8f; spawn[1] = eye.y + d.y * 0.8f - 0.1f; spawn[2] = eye.z + d.z * 0.8f; spawn[3] = (float)type; if (type != 6) speed *= set_[Settings::THROW]; spawnV[0] = d.x * speed; spawnV[1] = d.y * speed + 1; spawnV[2] = d.z * speed; spawnV[3] = size; if (type != 6) nextSlot(); }
  Vec3 fwd() const { return { std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw) }; }
  void lookAt(Vec3 e, Vec3 t) { eye = e; float x = t.x - e.x, y = t.y - e.y, z = t.z - e.z; yaw = std::atan2(x, z); pitch = std::atan2(y, std::hypot(x, z)); }

  bool crouching() const { return !fly && !editing && in.key[VK_CONTROL]; }
  void control(float dt) {
    if (in.hit[VK_ESCAPE]) { in.hit[VK_ESCAPE] = false; setMenu(!menuOpen); } if (in.hit[VK_TAB] && onPlanet() && !editing) { in.hit[VK_TAB] = false; const bool on = !menuOpen; menuPage = Settings::POWERPAGE; setMenu(on); }
    stretchOrb(dt); jolt *= std::exp(-4.5f * dt); play();
    if (menuOpen) { ui.wheel += (int)std::lround(in.wheel); in.wheel = in.dx = in.dy = 0; in.left = in.right = false; memset(in.key, 0, sizeof in.key); memset(in.hit, 0, sizeof in.hit); }
    { const float d = set_[Settings::DAYSPEED]; if (d > 0) sunAngle += d * 0.021f * dt; }
    hint -= dt; note -= dt; if (in.hit[VK_DELETE] && bubble) tell("The editor needs ground. The keys work here."); else if (in.hit[VK_DELETE] && (beach.live() || editing)) setEdit(!editing); if (editing) { ui.wheel += (int)std::lround(in.wheel); in.wheel = 0; }
    weather(dt); powers(dt); if (in.hit['F'] && !editing) { if (bubble) { bubble = false; tell("You fly on", 2); } else { fly = !fly; airborne = false; } }
    if (inSpace && !bubble && !editing) { bool want = in.right; for (char k : { 'R', 'B', 'C', 'V', 'X', 'Z' }) want = want || in.hit[k]; if (want) openBubble(); } if (onPlanet() && in.hit['K'] && !editing) { set_.v[Settings::WEATHER] = float(((int)set_[Settings::WEATHER] + 1) % 5); set_.dirty = true; saidSky = 4; if (set_[Settings::WEATHER] < 0.5f) skyFor = 60; }
    if (in.hit[VK_SPACE] && !fly && !editing) { if (!airborne) { airborne = true; jump = 3; } else if (onPlanet()) { fly = true; airborne = false; vel.y = std::max(vel.y, jump); hint = 0; } } if (beach.live() && in.hit['G']) { bigWave = (float)beach.simTime; waveHigh = 1; } if (in.hit['P']) shot = docs + (onPlanet() ? L"\\planet_screenshot.png" : L"\\beach_screenshot.png"); if (in.hit['M']) { capture(false); wantMenu = true; } if (in.hit['N']) mute = !mute; if (in.hit['U']) { picture.set(picture.mode + 1); take(); set_.dirty = true; note = 4; }
    held = beach.stateAt(2)[0] > 0.5f; if (in.hit['E'] && !editing && (!inSpace || bubble)) grab = 1; if (beach.live() && in.hit['H']) { Vec3 p; if (looksAt(p)) boom(p, set_[Settings::BLAST]); } if (beach.live() && in.hit['V'] && has(4)) toss(4, sizes[4], 7); if (beach.live() && in.hit['R']) toss(1, 0.08f + 0.16f * (float)(rand() % 100) / 100, 7); if (beach.live() && in.hit['B']) toss(2, 0.19f, 7); if (beach.live() && in.hit['C']) toss(3, 0.24f, 5); if (beach.live() && in.hit['X']) toss(8, sizes[8], 1.5f); if (beach.live() && in.hit['Z']) toss(9, sizes[9], 1.0f);
    if (beach.live() && in.hit['T'] && !editing && (!held || beach.stateAt(2)[3] == 6)) toss(6, 0.135f, 13.0f);
    for (int k = 0; k < (onPlanet() ? 5 : 4); k++) if ((in.hit['1' + k] || in.hit[VK_NUMPAD1 + k]) && !editing) { stuff = k; char t[80]; snprintf(t, sizeof t, "%s. RMB pours it, the wheel sets how much.", STUFF[k]); tell(t, 2.5f); }
    // LMB: take hold of what you point at, for as long as you press: a loose thing, or a clump of the ground or the water. RMB throws it
    const bool press = in.left && !prevL, pressR = in.right && !prevR; prevL = in.left; prevR = in.right;
    const bool bin = held && (beach.stateAt(2)[3] == 8 || beach.stateAt(2)[3] == 9); tip += (bin && in.right && !editing ? 1.f : -2.f) * dt * 1.1f; tip = std::clamp(tip, 0.f, 1.f);   // a bucket or cup in your hands: RMB tips it
    const bool stick = held && hasStick();
    traceMode = 0.f;
    if (!editing && stick && (in.look || testing) && !in.hit['E']) {
      if (press && !clickHold) traceDrag = true;
      if (!in.left) traceDrag = false;
      if (traceDrag) traceMode = press ? 1.f : 2.f;
    } else traceDrag = false;
    if (stick) clickHold = false; // LMB may pick up a stick, but the next press starts the stroke
    if (!editing && !shovel && !stick) {
      if (clickHold && keepOrb) { if (press) keepOrb = false; else if (pressR) { grab = 12; clickHold = keepOrb = strand = false; in.right = false; } }
      else if (clickHold && !in.left) { if (beach.stateAt(2)[3] != 5) grab = 11; clickHold = false; }
      else if (clickHold && pressR && !bin) { grab = 12; clickHold = false; in.left = in.right = prevL = false; }
      else if (held && press && !clickHold && beach.stateAt(2)[3] != 5) { grab = 2; in.left = false; }
      else if (press && !held && beach.live()) { grab = 10; clump = (clump + 1) % 8; clickHold = true; morphPickup = in.key[VK_SHIFT]; blobShape = 0.f; }
    } else clickHold = false;
    if (!clickHold) morphPickup = false;
    if (morphPickup && (grab == 10 || beach.stateAt(2)[3] == 7.f)) morphWheel(in.wheel);
    else if (onPlanet() && fly && !editing && !beach.live()) pace = std::clamp(pace * std::pow(1.15f, in.wheel), 0.1f, 5.f);
    else if (grab != 11 && grab != 12) brush = std::clamp(brush * std::pow(1.12f, in.wheel), 0.1f, 2.5f);
    { const float m = 0.0016f * set_[Settings::MOUSE] * std::min(1.f, tan_() / 0.58f); turnX = in.dx * m; turnY = -in.dy * m * (set_.on(Settings::INVERT) ? -1 : 1); if (!(inSpace = deep())) { yaw -= turnX; pitch = std::clamp(pitch + turnY, -1.5f, 1.5f); roll *= std::exp(-2.5f * dt); if (std::fabs(roll) < 1e-4f) roll = 0; } }
    if (in.key[VK_OEM_4]) sunAngle -= 0.25f * dt; if (in.key[VK_OEM_6]) sunAngle += 0.25f * dt; if (onPlanet()) { if (sunAngle < 0) sunAngle += 6.2831853f; if (sunAngle > 6.2831853f) sunAngle -= 6.2831853f; } else sunAngle = std::clamp(sunAngle, -0.05f, 3.19f);
    float f = float(in.key['W']) - float(in.key['S']), r = float(in.key['D']) - float(in.key['A']), sp = (crouching() ? 0.78f : in.key[VK_SHIFT] ? 5.5f : 1.8f) * (fly ? 2.f : 1.f), n = std::hypot(f, r); Vec3 d = fwd(); if (n > 0) { f /= n; r /= n; }
    float cx = std::sin(yaw), cz = std::cos(yaw); if (inSpace) spaceMove(dt, f, r); else if (onPlanet()) { planetMove(dt, f, r, sp); } else { if (fly) eye.y += (d.y * f + float(in.key[VK_SPACE]) - float(in.key[VK_CONTROL]) + (editing ? float(in.key['E']) - float(in.key['Q']) : 0.f)) * sp * dt;
    eye.x += (cx * f - cz * r) * sp * dt; eye.z += (cz * f + cx * r) * sp * dt; eye.x = std::clamp(eye.x, -60.f, 130.f); if (map == 1 && !fly) { const float* t = beach.stateAt(14); const float x = eye.x - t[0], z = eye.z - t[1], l = std::hypot(x, z), gap = t[2] + 0.30f - l; if (t[2] > 0 && gap > 0 && l > 1e-3f) { eye.x += x / l * gap; eye.z += z / l * gap; } } }   // a trunk is in the way
    const bool low = crouching(); const float* gr = beach.stateAt(1); if (airborne && !fly) { const float g0 = onPlanet() && !(beach.live() && beach.liveFrames > 4) ? float(std::max(planet::height(under()), -1.4) - W.datum) : std::max(gr[0], gr[1] - 1.48f), floor_ = g0 + 1.6f; jump -= grav() * dt; eye.y += jump * dt; if (jump <= 0 && eye.y <= floor_) { if (jump < -1.5f) iceBlow(eye.x, eye.z, 12 * jump * jump); eye.y = floor_; airborne = false; stride = 9; } }
    else if (onPlanet() && !(beach.live() && beach.liveFrames > 4)) { planetGround(dt, low); } else { float target = fly ? gr[0]+0.15f : low ? gr[0]+0.60f : std::max(gr[0]+1.60f,gr[1]+0.12f);
    if (fly) eye.y = std::max(eye.y,target); else eye.y += (target-eye.y)*(1.0f-std::exp(-dt*(low?12.0f:9.0f))); }
    stride += fly || airborne ? 0 : std::min(n,1.0f)*sp*dt; stamp = false; if (stride > (low?0.47f:0.72f)) { stride = 0; sound.stepWet = gr[2] > 0.75f; sound.step = low?0.24f:0.5f; leftFoot = !leftFoot; stamp = true; }
    tool[0] = beach.live() && in.right && !clickHold && !held ? 2.f : 0.f; floatIn -= dt; if (tool[0] > 0 && bubble) { tool[0] = 0; if (floatIn <= 0) { floatIn = 0.35f; clump = (clump + 1) % 8; deed[0] = 5; deed[1] = std::clamp(0.18f * brush / 0.35f, 0.075f, 0.34f); deed[2] = 120.f + clump; deed[3] = (float)stuff; } } if (tool[0] > 0 && stuff == 4) poured_(); { Vec3 q = fwd(); aim[0] = q.x; aim[1] = q.y; aim[2] = q.z; } panels(); if (editing && !menuOpen) editWorld(); ui.end(); useShovel(dt); in.dx = in.dy = in.wheel = 0; memset(in.hit, 0, sizeof in.hit);
  }

  // ---- jumping, and flying far out, where there is no up: the mouse turns you about your own axes, Q and E roll, and you go where you look
  bool airborne = false, inSpace = false; float jump = 0, roll = 0, pace = 1, turnX = 0, turnY = 0;
  Vec3 right() const { const Vec3 a{ -std::cos(yaw), 0, std::sin(yaw) }; if (roll == 0) return a; const Vec3 u = cross(a, fwd()); const float c = std::cos(roll), s = std::sin(roll); return { a.x * c + u.x * s, a.y * c + u.y * s, a.z * c + u.z * s }; }
  bool deep() const { if (!onPlanet() || !fly || editing) return false; if (bubble) return true; if (beach.live()) return false; return eye.y + W.datum > (planet::body ? 7000 : 20000); }
  // the moon keeps about 105 degrees from the sun: up at night, more than half of it lit, and seen from there the planet is a wide crescent
  planet::D3 moonWay() const { const double t = 0.45, a = sunAngle; const planet::D3 s{ -std::cos(a) * std::cos(t), std::sin(a), std::cos(a) * std::sin(t) }, side = planet::unit({ std::sin(t) + 0.2, 0.12, std::cos(t) }), m = planet::unit(s * -0.26 + side * 0.94 + planet::D3{ 0, 0.25, 0 }); return planet::unit(home[0] * m.x + home[1] * m.y + home[2] * m.z); }
  planet::D3 standAt() const { return under() * (planet::R + eye.y + W.datum); }   // from the middle of the body you are at
  planet::D3 other() const { return moonWay() * (planet::body ? -planet::MOONWAY : planet::MOONWAY) - standAt(); }   // from you to the middle of the other one
  struct Frame3 { planet::D3 F, U, R, V; };
  Frame3 frame3() const { const planet::D3 n = under(); planet::D3 cx, cz; W.chart.axes(n, cx, cz); auto out = [&](Vec3 a) { return cx * a.x + n * a.y + cz * a.z; }; const Vec3 f = fwd(), r = right(); return { out(f), out(cross(r, f)), out(r), out(vel) }; }
  void settle(planet::D3 p, const Frame3& q) {   // stand at p, looking along q.F with q.U up
    const double l = std::sqrt(planet::dot(p, p)); const planet::D3 n = p * (1 / l); double x, z; if (planet::dot(n, W.chart.N) < 0.5) W.chart = planet::Chart::of(n); W.chart.at(n, x, z); eye = { (float)x, float(l - planet::R - W.datum), (float)z }; planet::D3 cx, cz; const planet::D3 m = under(); W.chart.axes(m, cx, cz);
    auto in_ = [&](planet::D3 a) { return Vec3{ (float)planet::dot(a, cx), (float)planet::dot(a, m), (float)planet::dot(a, cz) }; }; const Vec3 f = in_(q.F), u = in_(q.U); vel = in_(q.V); pitch = std::asin(std::clamp(f.y, -1.f, 1.f)); yaw = std::atan2(f.x, f.z); const Vec3 r0{ -std::cos(yaw), 0, std::sin(yaw) }, u0 = cross(r0, fwd()); roll = std::atan2(-(u.x * r0.x + u.y * r0.y + u.z * r0.z), u.x * u0.x + u.y * u0.y + u.z * u0.z);
  }
  void spaceMove(float dt, float f, float r) {
    using planet::D3; Frame3 q = frame3(); auto turn = [](D3& a, D3& b, double t) { const double c = std::cos(t), s = std::sin(t); const D3 x = a * c + b * s; b = b * c - a * s; a = x; }; turn(q.F, q.R, turnX); turn(q.F, q.U, turnY); turn(q.U, q.R, ((bubble ? 0.f : float(in.key['E'])) - float(in.key['Q'])) * 1.1 * dt); q.F = planet::unit(q.F); q.R = planet::unit(q.R - q.F * planet::dot(q.R, q.F)); q.U = planet::cross(q.R, q.F);
    if (bubble) {                      // slowly, in metres of the small piece of world that is open here
      settle(standAt(), q); const Vec3 F = fwd(), R = right(), U = cross(R, F); const float sp = in.key[VK_SHIFT] ? 14.f : 4.f, up = float(in.key[VK_SPACE]) - float(in.key[VK_CONTROL]); const Vec3 to{ (F.x * f + R.x * r + U.x * up) * sp, (F.y * f + R.y * r + U.y * up) * sp, (F.z * f + R.z * r + U.z * up) * sp }; vel = mix(vel, to, 1 - std::exp(-dt * 3.5f)); eye = add(eye, vel, dt); return;
    }
    const D3 p = standAt(), o = other(); const double near_ = std::max(50.0, std::min(std::sqrt(planet::dot(p, p)) - planet::R - (planet::body ? 2500 : 0), std::sqrt(planet::dot(o, o)) - (planet::body ? planet::RPLANET : planet::RMOON + 2500))), most = 0.4 * near_ / std::max(dt, 1e-3f), sp = std::min(std::clamp(0.8 * near_, 100.0, 120000.0) * pace * (in.key[VK_SHIFT] ? 3 : 1), most);
    const D3 want = (q.F * f + q.R * r + q.U * (double(in.key[VK_SPACE]) - double(in.key[VK_CONTROL]))) * sp; q.V = q.V + (want - q.V) * (1 - std::exp(-dt * 3.5)); if (const double v = std::sqrt(planet::dot(q.V, q.V)); v > most) q.V = q.V * (most / v); settle(p + q.V * dt, q);
  }
  // over to the other body when you are near it. Where you look and how fast you go stay the same
  void nextBody() {
    if (beach.live() || gone()) return; const planet::D3 o = other(); if (planet::body ? eye.y + W.datum < 450000 : std::sqrt(planet::dot(o, o)) - planet::RMOON > 400000) return; const Frame3 q = frame3(); goTo(1 - planet::body); settle(o * -1.0, q);
  }
  void goTo(int b) {                   // the numbers of that body; the caller says where you stand
    if (b == planet::body) return; if (beach.world && beach.live()) closeWindow(); planet::toBody(b); W.fallsAt = { 9, 9, 9 }; W.datum = 0; W.chart = planet::Chart::of({ 0, 1, 0 }); tooled = false; hadFrame = hadWorld = false; beach.sunDone = { 9, 9, 9 }; beach.altDone = -1e7f; beach.turned = true; moonTurn = true; jobs.clear(); bubble = false;
  }
  bool moonTurn = false, hadWorld = false; planet::D3 wasAt; Frame3 wasTo;

  // ---- the planet. eye is on the chart W.chart, its height over the sea is eye.y + W.datum
  planet::World W; Vec3 vel; planet::D3 home[3]; bool tooled = false; planet::D3 toolsAt; int visits = 0;
  planet::D3 under() const { return W.chart.dir(eye.x, eye.z); }
  void startPlanet() { goTo(0); roll = 0; airborne = false;   // on the beach, the sea in front of you, late in the day
    sunAngle = 0.30f;
    planet::D3 up; const planet::D3 n0 = planet::landing(up); planet::D3 n = n0; for (int i = 0; i < 400 && planet::height(n) < 1.2; i++) n = planet::unit(n + up * (0.25 / planet::R)); placeOn(n, up * -1.0 + planet::cross(n, up) * 0.9, 1.6); pitch = -0.16f; home[1] = n0; home[0] = planet::unit(up * -1.0); home[2] = planet::cross(home[0], n0);
  }
  void placeOn(planet::D3 n, planet::D3 look, double above) {
    if (beach.world && beach.live()) closeWindow(); W.chart = planet::Chart::of(n); double x, z; W.chart.at(n, x, z); planet::D3 cx, cz; W.chart.axes(n, cx, cz); W.datum = 0; eye = { (float)x, float(std::max(planet::height(n), 0.0) + above), (float)z }; yaw = (float)std::atan2(planet::dot(look, cx), planet::dot(look, cz)); vel = {}; roll = 0; airborne = false; hadWorld = false; fly = above > 3;
  }
  void closeWindow() { beach.wetMoon = false; fx.clear(); fuses.clear(); jobs.clear(); beach.flush(); beach.pg.win[2] = 0; beach.liveFrames = 0; W.save(); }
  void planetMove(float dt, float f, float r, float sp) {
    const Vec3 d = fwd(); const float h = std::hypot(d.x, d.z), cx = std::sin(yaw), cz = std::cos(yaw); Vec3 want{ (cx * f * (fly ? h : 1) - cz * r), 0, (cz * f * (fly ? h : 1) + cx * r) };
    if (fly) { const double alt = eye.y + W.datum, agl = std::max(0.0, alt - std::max(0.0, planet::height(under(), true))); sp = float(std::clamp(3.6 + agl * 0.8, 3.6, 60000.0)) * (in.key[VK_SHIFT] ? 3.f : 1.f) * (beach.live() ? 1.f : pace); if (editing) sp = std::min(sp, 8.f); want.y = d.y * f + float(in.key[VK_SPACE]) - float(in.key[VK_CONTROL]) + (editing ? float(in.key['E']) - float(in.key['Q']) : 0.f); }
    if (!fly && beach.live() && beach.liveFrames > 4) { const float* w = beach.stateAt(13); const float l = std::hypot(w[0], w[1]); if (l > 0.01f) { const float nx = w[0] / l, nz = w[1] / l, into = std::min(0.f, want.x * nx + want.z * nz); want.x -= nx * into; want.z -= nz * into; if (sp > 0) { want.x += nx * 0.4f / sp; want.z += nz * 0.4f / sp; } } }   // a boulder: slide along it
    const bool ice = !fly && beach.live() && beach.liveFrames > 4 && std::fabs(beach.stateAt(1)[0] + W.datum - planet::ICE) < 0.004 && planet::clime(under()).cold > 0.5;   // on ice you get going slowly and slide on
    const float k = fly ? 1 - std::exp(-dt * 3.5f) : ice ? 1 - std::exp(-dt * 2.0f) : 1.f; vel = { vel.x + (want.x * sp - vel.x) * k, vel.y + (want.y * sp - vel.y) * k, vel.z + (want.z * sp - vel.z) * k }; const float over = float(planet::R / (planet::R + std::max(0.0, eye.y + W.datum))); eye.x += vel.x * over * dt; eye.z += vel.z * over * dt; if (fly) eye.y += vel.y * dt; else vel.y = 0; if (!fly && beach.live() && beach.liveFrames > 4) { const float* t = beach.stateAt(14); const float x = eye.x - t[0], z = eye.z - t[1], l = std::hypot(x, z), gap = t[2] + 0.30f - l; if (t[2] > 0 && gap > 0 && l > 1e-3f) { eye.x += x / l * gap; eye.z += z / l * gap; } }   // a trunk is in the way
  }
  void planetGround(float dt, bool low) {   // nothing is simulated here yet: the formula says where the ground is
    const float g = float(std::max(planet::height(under()), fly ? 0.0 : -1.4) - W.datum); if (fly) { if (eye.y < g + 0.4f) { eye.y = g + 0.4f; vel.y = std::max(vel.y, 0.f); } return; }
    const float target = g + (low ? 0.6f : 1.6f), gap = target - eye.y, most = dt * std::max(8.f, std::fabs(gap) * 1.4f); eye.y += std::clamp(gap * (1 - std::exp(-dt * 9.f)), -most, most);   // you come down fast from high up and gently at the end
  }
  // before every frame: which chart, how high its zero is, and where the window lies
  void planetFrame() {
    planet::Gpu& p = beach.pg; memcpy(p.old, p.win, 16); p.win[3] = 0; p.turn = p.shift = 0; beach.turned = false; nextBody(); if (moonTurn) { moonTurn = false; beach.turned = true; } planet::D3 n = under(); if (eye.y + W.datum < 6000) W.lookForFalls(n); const bool was = beach.live();
    const double ground = planet::height(n), agl = eye.y + W.datum - std::max(ground, 0.0), v = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z); const bool on = bubble || (was && !bubbled ? agl < 45 && v < 60 : agl < 32 && v < 45); if (bubbled && !bubble) tooled = false;
    const planet::Chart best = planet::Chart::of(n); bool drop = false;
    if (best.id != W.chart.id && (!was || std::hypot(eye.x, eye.z) > 950)) {
      if (was) { closeWindow(); drop = true; } planet::D3 cx, cz, dx, dz; W.chart.axes(n, cx, cz); const planet::D3 ahead = cx * std::sin(yaw) + cz * std::cos(yaw); p.from[0] = eye.x; p.from[1] = eye.z; W.chart = best; best.axes(n, dx, dz); double x, z; best.at(n, x, z); eye.x = (float)x; eye.z = (float)z; p.from[2] = eye.x; p.from[3] = eye.z;
      const float y1 = (float)std::atan2(planet::dot(ahead, dx), planet::dot(ahead, dz)); p.turn = y1 - yaw; yaw = y1; const float c = std::cos(p.turn), s = std::sin(p.turn); vel = { vel.x * c + vel.z * s, vel.y, vel.z * c - vel.x * s }; aim[0] = aim[1] = aim[2] = 0; beach.turned = true; cameraTurned(p.turn, p.from[0], p.from[1]); ((float*)beach.state.map)[15 * 4 + 3] = 0;
    }
    if (was && !on && !drop) { if (held || clickHold) { grab = 4; } closeWindow(); }
    const bool open = on && (!was || drop); double datum = W.datum; const double local = ground - datum; if (!on) datum = 0; else if (open || local < -7.5 && datum > 0 || local > 8.5) datum = ground < 6 ? 0 : std::floor(ground - 2); if (bubble) datum = std::floor(bubbleAt); else if (on && !planet::falls.empty()) { const planet::D3 q = planet::falls[0].n - n; if (std::sqrt(planet::dot(q, q)) * planet::R < 75) datum = 0; }   // a waterfall and its pool in one piece
   
    if (datum != W.datum) { const float s = float(W.datum - datum); vkDeviceWaitIdle(ctx.dev); float* st = (float*)beach.state.map; for (int i : { 1, 37, 4, 5, 7, 62 }) if (st[i] > -60.f || i != 5) st[i] += s; p.shift = s; eye.y += s; lastCam[3].y += s; holdP[1] += s; if (spawn[3] > 0) spawn[1] += s; pour[1] += s; W.datum = datum; for (auto& e : fx) { e.p.y += s; if (e.kind == BEAM || e.kind == BOLT) e.c.y += s; } for (auto& j : jobs) j.p.y += s; }
    bubbled = bubble; if (on) {
      const int c[2] = { (int)std::floor(eye.x / 0.05f), (int)std::floor(eye.z / 0.05f) }; for (int i = 0; i < 2; i++) { if (open) p.win[i] = (int)std::floor((c[i] - beach.N / 2) / 8.0) * 8; else { const int o = c[i] - p.win[i] - 384; if (std::abs(o) > 72) p.win[i] += o / 64 * 64; } } p.win[2] = 1;
      if (open) { beach.fresh = true; beach.liveFrames = 0; const planet::D3 q = toolsAt - n; if (!bubble && (!tooled || !drop && std::sqrt(planet::dot(q, q)) * planet::R > 150)) { tooled = beach.toolsNew = true; toolsAt = n; held = false; } }
    }
    if (beach.toolsNew) { p.spot[0] = eye.x; p.spot[1] = eye.z; p.spot[2] = yaw; p.spot[3] = float(++visits * 40); float bestY = -1; for (int k = 0; k < 24; k++) for (int q = 0; q < 2; q++) { const double a = yaw + k * 0.2618, d = q * 4.0, x = eye.x + d * std::sin(a), z = eye.z + d * std::cos(a), y = std::min(2.0, planet::height(W.chart.dir(x + 2 * std::sin(yaw), z + 2 * std::cos(yaw)))); if (y > bestY + 0.4 * (q > 0)) { bestY = (float)y; p.spot[0] = (float)x; p.spot[1] = (float)z; } } }   // on dry ground, if there is some
    W.fill(p, eye.x, eye.z, eye.y + W.datum, 0);
  }
  // the last frame's camera, for putting frames together. A chart that changes under you takes it along
  Vec3 lastCam[4]; bool hadFrame = false; uint32_t shiftNo = 0; float note = 0;
  void cameraTurned(float turn, float x0, float z0) { const float c = std::cos(turn), s = std::sin(turn); lastCam[3].x -= x0; lastCam[3].z -= z0; for (Vec3& v : lastCam) v = { v.x * c + v.z * s, v.y, v.z * c - v.x * s }; lastCam[3].x += eye.x; lastCam[3].z += eye.z; }
  void picturePart(Globals& g, double dt) {
    const double gpu = ctx.gpuMs(); const bool nv = set_[Settings::UPSCALER] > 2.5f, had = ctx.useDlss; ctx.choose(cine ? 1.f : picture.size(dt, gpu), nv, picture.mode == 0); if (ctx.useDlss != had) hadFrame = false; ctx.frameMs = float(dt * 1000); const float lw = (float)ctx.low.width, lh = (float)ctx.low.height, W = (float)ctx.size.width, H = (float)ctx.size.height;
    auto halton = [](int i, int b) { float f = 1, r = 0; while (i > 0) { f /= b; r += f * (i % b); i /= b; } return r; }; shiftNo++; const int n = 1 + shiftNo % (ctx.useDlss && ctx.scale < 0.45f ? 80 : 32);
    g.jit[0] = halton(n, 2) - 0.5f; g.jit[1] = halton(n, 3) - 0.5f; g.jit[2] = 0.8f * lw / W / set_[Settings::GROUND]; g.jit[3] = float(shiftNo % 64); if (set_[Settings::UPSCALER] > 0.5f && !nv) g.jit[0] = g.jit[1] = g.jit[3] = 0; g.res[0] = lw; g.res[1] = lh; g.res[2] = W; g.res[3] = H; g.res2[0] = picture.sharpen * (0.10f + 0.10f * (1 - lw / W)); g.res2[1] = nv && ctx.useDlss ? 0.f : 1.f;
    const Vec3 d{ lastCam[3].x - eye.x, lastCam[3].y - eye.y, lastCam[3].z - eye.z }; const bool same = hadFrame && !ctx.histNew && std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z) < 3 + 0.3f * float(std::fabs(eye.y)); float* to_[4] = { g.wasR, g.wasU, g.wasF, g.wasP }; const Vec3 v[4] = { lastCam[0], lastCam[1], lastCam[2], d }; bool true_ = false; if (onPlanet()) {   // higher up the flat chart is no good for this: take the last camera from its place in space
      const Frame3 q = frame3(); const planet::D3 p = standAt(), n = under(); if (!beach.live() && hadWorld && hadFrame && !ctx.histNew) { planet::D3 cx, cz; this->W.chart.axes(n, cx, cz); const planet::D3 m[4] = { wasTo.R, wasTo.U, wasTo.F, wasAt - p }; for (int i = 0; i < 4; i++) { to_[i][0] = (float)planet::dot(m[i], cx); to_[i][1] = (float)planet::dot(m[i], n); to_[i][2] = (float)planet::dot(m[i], cz); } g.wasP[3] = 1; true_ = true; } wasTo = q; wasAt = p; hadWorld = true; }
    if (!true_) for (int i = 0; i < 4; i++) { to_[i][0] = v[i].x; to_[i][1] = v[i].y; to_[i][2] = v[i].z; } if (!true_) g.wasP[3] = same ? 1.f : 0.f;
    lastCam[0] = g.right; lastCam[1] = g.up; lastCam[2] = g.fwd; lastCam[3] = eye; hadFrame = true;
  }
  Vec3 planetSun(Vec3 s) const { const planet::D3 w = home[0] * s.x + home[1] * s.y + home[2] * s.z, n = under(); planet::D3 cx, cz; W.chart.axes(n, cx, cz); return { (float)planet::dot(w, cx), (float)planet::dot(w, n), (float)planet::dot(w, cz) }; }

  // hand the GPU's sums to the synthesiser
  void hear() {
    const float *a = beach.stateAt(3), *e = beach.stateAt(4), *h = beach.stateAt(5); const float on = mute ? 0.f : set_[Settings::VOLUME]; auto lev = [&](float v, float k) { return on * (1 - std::exp(-v * k)); };
    sound.crashL = lev(a[0], 0.10f); sound.crashR = lev(a[1], 0.10f); sound.fizzL = lev(a[2], 0.05f); sound.fizzR = lev(a[3], 0.05f); sound.hissL = lev(e[0], 0.07f); sound.hissR = lev(e[1], 0.07f); const bool moon = onPlanet() && planet::body; sound.under = moon ? 0.75f : eye.y < beach.stateAt(1)[1] ? 1.f : 0.f; { const float w = onPlanet() ? windy() * high(3000, 14000) : 0; sound.wind = on * std::min(1.f, std::pow(std::max(0.f, w - 2) / 17, 1.2f)); sound.rain = on * (onPlanet() ? sky.rain * high(1200, 1700) : 0); } sound.dig = on * (tool[0] > 0 ? 0.5f : 0.f);
    const float ev[3] = { e[2], e[3], h[0] }; std::atomic<float>* to[3] = { &sound.rock, &sound.thud, &sound.splash }; for (int i = 0; i < 3; i++) { if (ev[i] > seen[i] + 0.02f) *to[i] = on * std::min(1.f, ev[i]); seen[i] = std::max(ev[i], seen[i] * 0.85f); }   // a level that jumps up is a new hit
  }

  void frame(double dt) {
    { const float want = cine ? 1.f : picture.mode == Picture::N ? std::min(set_[Settings::SCALE], std::min(3830.f / std::max(1u, ctx.size.width), 2170.f / std::max(1u, ctx.size.height))) : 1.f, big = want > 1.001f ? want : 1.f; if (std::fabs(big - ctx.big) > 0.004f && !ui.mDown) { ctx.big = big; ctx.resized = true; } const bool sync = !testing && set_.on(Settings::VSYNC); if (sync != ctx.vsync) { ctx.vsync = sync; ctx.resized = true; } }
    ctx.serial = beach.profile || (beach.old & 32); VkCommandBuffer c = ctx.begin(); if (!c) { Sleep(5); return; }   // serial: one queue, when each pass is timed on its own
    if (reset) { if (onPlanet()) { beach.forget(beach.pg.win, nullptr); beach.toolsNew = true; } reset = false; beach.fresh = true; bigWave = -100; slot = 97; load = 0; clickHold = morphPickup = editorBlob = blobDrag = blobRotate = keepOrb = strand = false; blobShape = 0.f; jobs.clear(); }
    { float* o = (float*)beach.UIV[ctx.frame % vk::Context::FRAMES].map; beach.uiN = (uint32_t)std::min<size_t>(ui.verts.size() / 8, beach.UIMAX); for (uint32_t i = 0; i < beach.uiN; i++) { const float* v = &ui.verts[i * 8]; o[0] = v[0] / ui.screenW * 2 - 1; o[1] = v[1] / ui.screenH * 2 - 1; memcpy(o + 2, v + 2, 24); o += 8; } }
    if (cine) beach.uiN = 0;   // a film without writing on it
    if (onPlanet()) planetFrame();
    const float yaw0 = yaw, pitch0 = pitch; if (jolt > 0.002f) { const float t = (float)(filmClock >= 0 ? filmClock : now()); yaw += 0.016f * jolt * (std::sin(61 * t) + 0.6f * std::sin(97 * t + 1)); pitch += 0.020f * jolt * (std::sin(73 * t + 2) + 0.6f * std::sin(113 * t)); }   // a blast shakes you
    Globals g{}; g.cam = eye; g.time = (float)beach.simTime; Vec3 d = fwd(); g.fwd = d; g.right = right(); g.up = { g.right.y * d.z - g.right.z * d.y, g.right.z * d.x - g.right.x * d.z, g.right.x * d.y - g.right.y * d.x };
    const float aspect = (float)ctx.size.width / ctx.size.height, tanV = tan_(); g.fy = 1 / tanV; g.fx = g.fy / aspect;
    // the fan of the mesh covers the directions on screen; looking steeply down or up it goes all the way round
    float half = 0; for (int i = 0; i < 4; i++) { const float x = (i & 1 ? 1 : -1) / g.fx, y = (i & 2 ? 1 : -1) / g.fy, ex = d.x + g.right.x * x + g.up.x * y, ez = d.z + g.right.z * x + g.up.z * y, along = ex * std::sin(yaw) + ez * std::cos(yaw), side = ez * std::sin(yaw) - ex * std::cos(yaw); half = std::max(half, along <= 0.05f ? 3.1416f : std::atan2(std::fabs(side), along)); } if (std::fabs(roll) > 0.3f) half = 3.1416f;
    g.azMid = yaw; g.azHalf = half > 1.5f ? 3.14159265f : std::min(3.14159265f, half + 0.05f);
    const float t = 0.45f; g.sun = { -std::cos(sunAngle) * std::cos(t), std::sin(sunAngle), std::cos(sunAngle) * std::sin(t) }; { float n = std::sqrt(g.sun.x * g.sun.x + g.sun.y * g.sun.y + g.sun.z * g.sun.z); g.sun = { g.sun.x / n, g.sun.y / n, g.sun.z / n }; } if (onPlanet()) g.sun = planetSun(g.sun);
    g.day[0] = g.sun.x; g.day[1] = g.sun.y; g.day[2] = g.sun.z; if (onPlanet()) {   // once the sun is well down it gives the light
      const planet::D3 o = other(), n = under(), w = planet::unit(o); planet::D3 cx, cz; W.chart.axes(n, cx, cz); const Vec3 m{ (float)planet::dot(w, cx), (float)planet::dot(w, n), (float)planet::dot(w, cz) }; g.moon[0] = m.x; g.moon[1] = m.y; g.moon[2] = m.z; g.moon[3] = float((planet::body ? planet::RPLANET : planet::RMOON) / std::sqrt(planet::dot(o, o)));
      if (g.sun.y < -0.10f && m.y > 0.04f) { g.day[3] = std::clamp((-0.10f - g.sun.y) / 0.10f, 0.f, 1.f) * std::clamp((m.y - 0.04f) / 0.12f, 0.f, 1.f); g.sun = m; } }
    g.brush[0] = tool[0]; g.brush[1] = brush; g.brush[2] = 0.55f; g.brush[3] = (float)std::min(dt, 0.05); if (shovel && tool[0] > 0) { g.brush[1] = BITE; g.brush[2] = DEEP * dig; g.brush[3] = 1; }
    if (shovel) memcpy(g.paint, loadMat, 12); else if (stuff) g.paint[stuff - 1] = 1; powerNumbers(g, (float)std::min(dt, 0.05) * timeRate()); g.grab[0] = 120.f + clump; g.grab[1] = std::clamp(0.18f * brush / 0.35f, 0.075f, 0.34f); g.grab[2] = 0.70f * g.grab[1]; g.grab[3] = tip * tip * (3 - 2 * tip);
    float side = leftFoot ? 0.11f : -0.11f; g.foot[0] = eye.x - g.right.x * side; g.foot[1] = eye.z - g.right.z * side; g.foot[2] = yaw; g.foot[3] = stamp ? 1.f : 0.f; stamp = false;
    for (int i = 0; i < 4; i++) { g.spawn[i] = spawn[i]; g.spawnV[i] = spawnV[i]; } g.ctl[0] = grab; g.ctl[1] = (float)slot; g.ctl[2] = fly || testing ? 0.f : 1.f; g.ctl[3] = editing ? 1.f : 0.f; if (aim[0] == 0 && aim[1] == 0 && aim[2] == 0) { aim[0] = d.x; aim[1] = d.y; aim[2] = d.z; } for (int i = 0; i < 3; i++) g.aim[i] = aim[i]; g.tool[0] = shovel ? 1.f : 0.f; g.tool[1] = std::max(0.f, load - poured); g.tool[2] = loadWet; for (int i = 0; i < 4; i++) { g.pour[i] = pour[i]; g.pourV[i] = pourV[i]; g.holdP[i] = holdP[i]; g.holdQ[i] = holdQ[i]; } g.aim[3] = (morphPickup || editorBlob) ? 2.f + blobShape : 0.f; g.holdP[3] = editorBlob ? (blobDrag ? 2.f : 1.f) : 0.f;
    if (strand && !editorBlob) { auto world = [&](Vec3 v) { return Vec3{ g.right.x * v.x + g.up.x * v.y + g.fwd.x * v.z, g.right.y * v.x + g.up.y * v.y + g.fwd.y * v.z, g.right.z * v.x + g.up.z * v.y + g.fwd.z * v.z }; }; const Vec3 C = add(eye, world(add(endA, endB)), 0.5f), hf = world(add(endB, endA, -1)); g.aim[3] = 0; g.holdP[0] = C.x; g.holdP[1] = C.y; g.holdP[2] = C.z; g.holdP[3] = 3; g.holdQ[0] = 0.5f * hf.x; g.holdQ[1] = 0.5f * hf.y; g.holdQ[2] = 0.5f * hf.z; g.holdQ[3] = 0; }
    g.tool[3] = traceMode;
    if (grab==14) { g.holdQ[0]=blobRoll; g.holdQ[1]=blobPitch; }
    pour[3] = 0; spawn[3] = grab = 0; hear();
    float shade = 0;                   // under trees the eye opens wider, and closes again in the open or looking up at the sky
    if (onPlanet() && planet::body == 0) { const planet::D3 n = under(); const double y = planet::height(n, true), up = eye.y + W.datum - y; if (up < 12) shade = float(std::min(1.0, planet::Wood::density(n, y) / 0.24) * planet::step(12, 5, up)) * (1 - 0.8f * std::clamp(d.y, 0.f, 1.f)); }
    eyeWide += (shade - eyeWide) * float(1 - std::exp(-std::min(dt, 0.1) / 0.8));
    const float light = exposure * (1 + 0.45f * eyeWide); g.sea[0] = waves; g.sea[1] = bigWave; g.sea[2] = soak ? 1.f : 0.f; g.sea[3] = walls ? -light : light;
    options(g); picturePart(g, dt); yaw = yaw0; pitch = pitch0; beach.record(c, g, dt * timeRate()); vk::Buffer s; if (!shot.empty()) s = ctx.buffer((VkDeviceSize)ctx.size.width * ctx.size.height * 4, false); auto sz = ctx.size; ctx.end(c, film ? film : shot.empty() ? nullptr : &s);
    if (!shot.empty()) { vkDeviceWaitIdle(ctx.dev); writePng(shot, (uint8_t*)s.map, sz.width, sz.height); ctx.destroy(s); shot.clear(); }
  }
};

static Game *game = nullptr, *maps[3] = {}; static bool started = false;

static void mouseTo(HWND h) { RAWINPUTDEVICE rd{ 1, 2, 0, h }; RegisterRawInputDevices(&rd, 1, sizeof rd); }
static void fit() { RECT r; GetClientRect(parent, &r); if (r.right > 0 && r.bottom > 0) MoveWindow(hwnd, 0, 0, r.right, r.bottom, FALSE); }
}  // namespace beachgame

namespace beachmap {
using namespace beachgame;

bool loaded(int map) { return map >= 0 && map < 3 && maps[map] != nullptr; }

static bool startContext(HWND engineWindow, const std::wstring& docsDir, bool test, std::string& err) {
  parent = engineWindow; docs = docsDir; testing = test; wantMenu = false;
  if (!started) {
    if (!LoadLibraryW(L"vulkan-1.dll")) { err = "Day at the Beach needs Vulkan: install a current graphics driver."; return false; }
    HINSTANCE hi = GetModuleHandleW(nullptr); static bool reg = false;
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = L"AVEBeach"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); reg = true; }
    RECT r; GetClientRect(parent, &r);
    hwnd = CreateWindowExW(0, L"AVEBeach", L"", WS_CHILD, 0, 0, std::max(1L, r.right), std::max(1L, r.bottom), parent, nullptr, hi, nullptr);
    if (!hwnd) { err = "Could not create the shared terrain window"; return false; }
    try { ctx.init(hi, hwnd, false, false); }
    catch (const std::exception& e) { err = std::string("Day at the Beach could not start: ") + e.what(); DestroyWindow(hwnd); hwnd = nullptr; return false; }
    started = true; filmPlace.load(docsDir + L"\\..", docsDir + L"\\..\\saves"); if (test) picture.mode = 3; else { const std::wstring saves = docsDir + L"\\..\\saves"; CreateDirectoryW(saves.c_str(), nullptr); picture.load(saves + L"\\picture.txt"); HDC dc = GetDC(hwnd); set_.v[Settings::TARGET] = (float)std::clamp(GetDeviceCaps(dc, VREFRESH), 60, 165); ReleaseDC(hwnd, dc); set_.v[Settings::AUTO] = picture.mode == 0; if (picture.mode) set_.v[Settings::SCALE] = Picture::SIZE[picture.mode]; set_.load(saves + L"\\settings.txt"); }
  }
  return true;
}

static void showGame(Game* g) {
  if (!testing && game != g) g->give(); game = g; editing = menuOpen = false; ready = true;
  fit(); ShowWindow(hwnd, SW_SHOW); SetFocus(hwnd); in = {}; ui.mDown=ui.mPressed=ui.mReleased=false;
  if (!testing) { mouseTo(hwnd); capture(true); game->sound.load(docs + L"\\..\\assets\\sound"); game->sound.start(); }
  game->last = now();
}

// While the shaders are made: the window answers, and says how far it is
static bool quit = false; void closing() { quit = true; }
static void loading(int done, int all) {
  static ULONGLONG shown = 0; MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) quit = true; TranslateMessage(&m); DispatchMessageW(&m); }
  if (quit) { ctx.saveMade(); ExitProcess(0); } if (GetTickCount64() - shown < 250) return; shown = GetTickCount64();
  wchar_t s[120]; swprintf(s, 120, L"Preparing the world: %d of %d", done, all); SetWindowTextW(parent, s); RECT r; GetClientRect(hwnd, &r); ShowWindow(hwnd, SW_SHOWNA);
  HDC dc = GetDC(hwnd); HBRUSH back = CreateSolidBrush(RGB(16, 20, 24)), bar = CreateSolidBrush(RGB(150, 185, 120)), slot = CreateSolidBrush(RGB(42, 50, 56)); FillRect(dc, &r, back);
  const int cx = r.right / 2, cy = r.bottom / 2, w = std::min(220, cx - 10); RECT a{ cx - w, cy + 24, cx + w, cy + 32 }, b = a; b.right = b.left + 2 * w * done / std::max(1, all); FillRect(dc, &a, slot); FillRect(dc, &b, bar);
  HFONT f = CreateFontW(-22, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); HGDIOBJ was = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(225, 228, 222)); RECT t{ 0, cy - 50, r.right, cy - 20 }; DrawTextW(dc, s, -1, &t, DT_CENTER | DT_SINGLELINE);
  SetTextColor(dc, RGB(150, 158, 160)); RECT t2{ 0, cy - 18, r.right, cy + 12 }; DrawTextW(dc, L"After an update this takes a few minutes, later only seconds", -1, &t2, DT_CENTER | DT_SINGLELINE); SelectObject(dc, was); DeleteObject(f); DeleteObject(back); DeleteObject(bar); DeleteObject(slot); ReleaseDC(hwnd, dc);
}

bool enter(HWND engineWindow, const std::wstring& docsDir, bool test, std::string& err, int map) {
  if (map < 0 || map > 2) { err = "There is no such map"; return false; }
  if (!startContext(engineWindow, docsDir, test, err)) return false;
  if (!maps[map]) {
    try { Game* g = new Game; g->map = map; if (map == 1) { g->eye = { 33.0f, 3.2f, 22.0f }; g->yaw = 1.2f; g->pitch = -0.08f; } if (map == 2) { g->startPlanet(); g->beach.world = &g->W; const std::wstring saves = docs + L"\\..\\saves"; CreateDirectoryW(saves.c_str(), nullptr); if (!test) g->W.load(saves + L"\\planet_5_5f3759df.bin" /* the number goes up when the land changes its shape: what was dug in the old land does not fit the new one */); } if (map == 2 && !test) g->beach.cells = Settings::cellsFor(set_[Settings::AREA]); fit(); g->beach.waiting = loading; g->beach.init(ctx, map); /* the tests keep 768 */ HDC dc = GetDC(hwnd); g->beach.assets(docs + L"\\..\\assets\\beach\\", ui.raster(dc)); ReleaseDC(hwnd, dc); g->beach.loadTrees(docs + L"\\..\\assets\\beach\\trees.bin"); maps[map] = g; }
    catch (const std::exception& e) { err = std::string(map == 2 ? "The planet" : map == 1 ? "Mossbrook" : "Day at the Beach") + " could not start: " + e.what(); return false; }
  }
  showGame(maps[map]); return true;
}

static void record(bool on);           // further down, with the film
void leave() {
  if (!ready) return; record(false); filmer.close(); capture(false); menuOpen = false; set_.save(); if (game->onPlanet()) { game->beach.flush(); game->W.save(); } game->sound.stop(); vkDeviceWaitIdle(ctx.dev); ShowWindow(hwnd, SW_HIDE); SetFocus(parent); mouseTo(parent); ready=false; game=nullptr;
}

void resize() { if (ready && IsWindowVisible(hwnd) && !game->cine) fit(); }

// ---- the Record button and F9. What you set yourself comes back when the film ends
static Settings kept; static int keptMode = 0; static double filmNext = 0;
static void record(bool on) {
  using S = Settings; if (on == filmer.on || on && filmer.busy) return; Game& G = *game;
  if (on) {
    const int z = (int)set_[S::RECSIZE]; const uint32_t high = Recorder::HIGH[z], w = high ? high * 16 / 9 : ctx.size.width & ~1u, h = high ? high : ctx.size.height & ~1u; if (!filmer.start(ctx, testing ? filmPlace.own : filmPlace.at, w, h, Recorder::RATE[(int)set_[S::RECRATE]])) { G.saidFilm = 8; return; }
    G.saidFilm = 0; filmPlace.open = false; G.sound.stop(); G.take(); set_.save(); kept = set_; keptMode = picture.mode; if (set_.on(S::RECBEST)) { set_.beyond(); picture.mode = Picture::N; } set_.v[S::AUTO] = set_.v[S::VSYNC] = 0; set_.v[S::STEPS] = std::max(set_[S::STEPS], std::ceil(120.f / filmer.rate) + 1); set_.dirty = false; G.give();
    ctx.forced = { w, h }; ctx.resized = true; filmClock = 0; for (int i = 0; i < 12; i++) G.frame(0); filmNext = now();   // what builds up over several pictures is there from the first
  } else {
    filmer.finish(); ctx.clean = nullptr; G.film = nullptr; set_ = kept; picture.mode = keptMode; G.give(); ctx.forced = {}; ctx.resized = true; filmClock = -1; G.saidFilm = 8; if (!testing) G.sound.start(); G.last = now();
  }
}
// one picture of the film: the world moves on by exactly 1/rate s
static void filmFrame() {
  if (IsIconic(parent)) { Sleep(20); return; } const double dt = 1.0 / filmer.rate; Game& G = *game; if (!testing) G.control((float)dt);
  vk::Buffer* to = filmer.next(); (set_.on(Settings::RECWORDS) ? G.film : ctx.clean) = to; const auto was = ctx.frame; filmClock += dt; G.frame(dt); ctx.clean = G.film = nullptr; if (ctx.frame == was) return;   // nothing was drawn: the window is changing
  if (!filmer.push(G.sound)) { record(false); return; } filmNext = std::max(filmNext + dt, now() - dt); while (filmNext - now() > 0.001) Sleep(1);   // never faster than life
  static double shown = 0; if (now() - shown > 0.5) { shown = now(); char b[160]; snprintf(b, sizeof b, "AtomicsVoxelEngine - recording, %.1f s of film", filmer.seconds()); SetWindowTextA(parent, b); }
}

bool frame() {
  if (!testing) { if (filmer.on && in.hit[VK_ESCAPE]) { in.hit[VK_ESCAPE] = false; record(false); menuPage = Settings::RECORDPAGE; game->setMenu(true); } else if (in.hit[VK_F9] || filmAsked) { filmAsked = false; in.hit[VK_F9] = false; if (menuOpen) game->setMenu(false); record(!filmer.on); } }
  if (filmer.on) { filmFrame(); return !wantMenu; }
  if (game->saidFilm > 0 && !filmer.busy) game->saidFilm -= (float)std::min(now() - game->last, 0.1);
  static double shown = 0; static int n = 0; double t = now(), dt = t - game->last; game->last = t;
  if (!testing) game->control((float)std::min(dt, 0.05));
  game->frame(dt); n++;
  if (const float cap = set_[Settings::CAP]; cap >= 10) { const double till = t + 1.0 / cap; while (true) { const double left = till - now(); if (left <= 0) break; if (left > 0.0025) Sleep(1); else YieldProcessor(); } }
  if (t - shown > 0.5) { char b[160]; game->fps = n / (t - shown); snprintf(b, sizeof b, "AtomicsVoxelEngine - %s   %.0f fps   simulation %.1f ms   drawing %.1f ms", game->label(), n / (t - shown), ctx.ms[1], ctx.ms[3]); SetWindowTextA(parent, b); shown = t; n = 0; }
  return !wantMenu;
}

// runs the simulation for `seconds` at 60 frames a second, whatever the clock says, then takes a picture
double test(double seconds, const wchar_t* picture, void (*pump)()) {
  double t0 = now(); int k = 0; for (double s = 0; s < seconds; s += 1 / 60.0, k++) { pump(); game->frame(1 / 60.0); }
  double ms = (now() - t0) * 1000 / std::max(1, k); if (ms > 0) game->fps = 1000.0 / ms; if (picture) { game->shot = docs + L"\\" + picture + L".png"; game->frame(0); } return ms;
}

// Exercise the actual hold-Ctrl control, including walking speed and the rise after release.
static bool checkCrouch(Game& G, Vec3 pos, void (*pump)()) {
  const Vec3 eye0=G.eye; const float yaw0=G.yaw,pitch0=G.pitch; const bool fly0=G.fly;
  auto run=[&](int n){for(int i=0;i<n;++i){pump();G.control(1/60.f);G.frame(1/60.f);}};
  G.fly=false; G.lookAt(pos,{pos.x+2,pos.y,pos.z}); run(35);
  in.key[VK_CONTROL]=true; run(35); const Vec3 low=G.eye;
  const bool lowOK=std::abs(low.y-G.beach.stateAt(1)[0]-0.60f)<0.08f;
  in.key['W']=true; run(30); in.key['W']=false;
  const float travel=std::hypot(G.eye.x-low.x,G.eye.z-low.z);
  in.key[VK_CONTROL]=false; run(40); const bool stood=G.eye.y-G.beach.stateAt(1)[0]>1.47f;
  G.eye=eye0; G.yaw=yaw0; G.pitch=pitch0; G.fly=fly0;
  return lowOK && stood && travel>0.35f && travel<0.43f;
}

// throws cans, works the editor with made-up mouse clicks, then digs with the shovel and weighs the sand. Returns a report
std::string testPlay(void (*pump)()) {
  std::string log; char b[300]; Game& G = *game; const Vec3 eye0 = G.eye; const float yaw0 = G.yaw, pitch0 = G.pitch, waves0 = G.waves; auto say = [&](const char* what, bool good) { snprintf(b, sizeof b, "%-48s %s\n", what, good ? "ok" : "FAILED"); log += b; };
  auto run = [&](int n) { for (int i = 0; i < n; i++) { pump(); G.control(1 / 60.f); G.frame(1 / 60.0); } }; auto pic = [&](const wchar_t* n) { G.shot = docs + L"\\" + n + L".png"; run(1); };
  auto click = [&](int x, int y) { ui.mx = x; ui.my = y; run(4); ui.mDown = ui.mPressed = true; run(3); ui.mDown = false; ui.mReleased = true; run(4); }; auto bodies = [&] { return ctx.read(G.beach.B[G.beach.b]); };
  // Look along the periodic axis, then verify the actual indirect draw buffer contains only one slot per body.
  G.fly = true; G.lookAt({ 28.0f, 7.5f, 0.0f }, { 24.0f, 0.5f, 15.0f }); run(12);
  const auto draws = ctx.read(G.beach.DRW); bool uniqueDraws = draws.size() == G.beach.ROCKS * 4; int visible = 0;
  for (size_t i = 0; uniqueDraws && i < (size_t)G.beach.BODIES; ++i) {
    uint32_t vertices, instance; memcpy(&vertices, &draws[4 * i], 4); memcpy(&instance, &draws[4 * i + 3], 4);
    visible += vertices != 0; uniqueDraws = instance == i;
  }
  say("shore draws at most one instance per physics body", uniqueDraws && visible > 0); pic(L"beach_unique_shore");
  say("can and shovel files loaded", G.beach.hasProp[0] && G.beach.hasProp[1]); G.hint = 0; G.fly = true; G.lookAt({ 29.5f, 1.9f, 11 }, { 27.6f, 0.75f, 11.0f }); run(5);
  for (int i = 0; i < 5; i++) { G.yaw += 0.12f * (i - 2); G.toss(4, G.sizes[4], 1.5f); run(12); G.yaw -= 0.12f * (i - 2); } run(150); pic(L"beach_can_1");
  std::vector<float> B = bodies(); float p[3] = {}; int n = 0; for (int i = 97; i < 128; i++) { float* q = &B[i * 20]; if ((int)q[3] == 4) { n++; memcpy(p, q, 12); snprintf(b, sizeof b, "  can %d at %.2f %.2f %.2f, speed %.3f m/s, %.3f kg\n", i, q[0], q[1], q[2], std::sqrt(q[8] * q[8] + q[9] * q[9] + q[10] * q[10]), q[19]); log += b; } } say("five cans on the beach", n == 5);
  G.lookAt({ p[0] + 0.26f, p[1] + 0.16f, p[2] + 0.14f }, { p[0], p[1], p[2] }); run(6); pic(L"beach_can_2");
  // the editor
  G.lookAt({ 30.0f, 2.3f, 12 }, { 27.0f, 0.8f, 12.0f }); run(3); in.hit[VK_DELETE] = true; run(2); say("Delete opens the editor", editing && !in.look); const int W = ctx.size.width, H = ctx.size.height;
  const UI::Workbench pane{W,H};
  click(48,pane.top+12+38+8); say("Place tab opens the prop library",G.editorPage==1);
  click(W - 122, pane.top+41 + ui.lineH+10 + ui.lineH+2 + ui.lineH+12 + 10); say("Place button picks the can", G.place == 6);
  click(W / 2 - 200, H / 2 + 120); run(40); const int sel = (int)G.beach.stateAt(2)[2]; say("a click on the sand places and selects a can", sel > 97 && (int)G.beach.stateAt(6)[0] == 4); run(30); pic(L"beach_editor_1"); if (sel < 1) return log;
  B = bodies(); float a[3]; memcpy(a, &B[(sel - 1) * 20], 12); snprintf(b, sizeof b, "  placed at %.2f %.2f %.2f\n", a[0], a[1], a[2]); log += b;
  click(48,pane.top+12+8); say("Select tab restores inspection mode",G.editorPage==0 && G.place==0);
  B = bodies(); memcpy(a, &B[(sel - 1) * 20], 12);   // where it is now: the surf may have rolled it
  { Vec3 d = G.fwd(), r{ -std::cos(G.yaw), 0, std::sin(G.yaw) }, u = Game::cross(r, d), v{ a[0] - G.eye.x, a[1] - G.eye.y, a[2] - G.eye.z }; float z = v.x * d.x + v.y * d.y + v.z * d.z, t = std::tan(0.525f); ui.mx = int((1 + (v.x * r.x + v.y * r.y + v.z * r.z) / (z * t * W / H)) * W / 2); ui.my = int((1 - (v.x * u.x + v.y * u.y + v.z * u.z) / (z * t)) * H / 2); }
  run(4); ui.mDown = ui.mPressed = true; run(6); say("pressing on the can takes hold of it", (int)G.beach.stateAt(2)[0] == sel); for (int i = 0; i < 30; i++) { ui.mx += 8; ui.my -= 4; run(1); } run(20); pic(L"beach_editor_2"); ui.mDown = false; ui.mReleased = true; run(60);
  B = bodies(); float* e = &B[(sel - 1) * 20]; snprintf(b, sizeof b, "  dragged to %.2f %.2f %.2f\n", e[0], e[1], e[2]); log += b; say("dragging moved it and let go", std::hypot(e[0] - a[0], e[2] - a[2]) > 0.3f && G.beach.stateAt(2)[0] < 0.5f);
  G.order(5); run(4); B = bodies(); say("Delete removes it", B[(sel - 1) * 20 + 3] < 0.5f && G.beach.stateAt(2)[2] < 0.5f); G.order(6); run(4); B = bodies(); n = 0; for (int i = 97; i < 128; i++) n += B[i * 20 + 3] > 0.5f; say("Remove all added leaves none", n == 0);
  in.hit[VK_DELETE] = true; run(2); say("Delete goes back to the game", !editing);
  // the shovel, on a sea without waves so that nothing else moves the sand where you dig
  B = bodies(); float* s = &B[96 * 20]; snprintf(b, sizeof b, "  shovel at %.2f %.2f %.2f, %.2f kg\n", s[0], s[1], s[2], s[19]); log += b; const float sx = s[0], sy = s[1], sz = s[2]; G.fly = false; G.lookAt({ sx + 1.1f, sy + 1.6f, sz + 0.2f }, { sx, sy, sz }); run(30); G.lookAt(G.eye, { sx, sy, sz }); run(4); pic(L"beach_shovel_1"); in.hit['E'] = true; run(10); say("E picks the shovel up", G.shovel); G.waves = 0; G.lookAt({ 32.5f, 2.6f, 15 }, { 31.2f, 1.1f, 15 }); run(900);
  auto sandAtGrid = [&](float x0, float x1, float z0, float z1) { std::vector<float> S = ctx.read(G.beach.S[G.beach.s]); double v = 0; for (int z = (int)(z0 / 0.05f); z < (int)(z1 / 0.05f); z++) for (int x = (int)(x0 / 0.05f); x < (int)(x1 / 0.05f); x++) v += S[((size_t)z * G.beach.N + x) * 4] * 0.0025 * 1000; return v; };   // litres
  const float gx = 31.2f, gz = 15.0f; G.lookAt({ gx + 1.3f, 2.6f, gz }, { gx, 1.0f, gz }); run(40); pic(L"beach_shovel_2"); const double v0 = sandAtGrid(29.5f, 35, 11, 19); in.left = true; run(18); pic(L"beach_shovel_3"); run(40); in.left = false; run(20); pic(L"beach_shovel_4"); const double v1 = sandAtGrid(29.5f, 35, 11, 19); snprintf(b, sizeof b, "  one scoop takes %.2f litres of sand\n", v0 - v1); log += b; say("LMB lifts a load of sand", G.load == 1 && v0 - v1 > 0.8);
  for (int k = 0; k < 5; k++) { G.yaw += 0.35f; run(8); in.left = true; run(26); if (k == 0) pic(L"beach_shovel_5"); run(50); in.left = false; run(10); G.yaw -= 0.35f; run(8); if (k < 4) { in.left = true; run(60); in.left = false; run(10); } } run(60); const double v2 = sandAtGrid(29.5f, 35, 11, 19); snprintf(b, sizeof b, "  after tipping everything out: %.3f litres missing\n", v0 - v2); log += b; say("tipping puts all of it back", G.load == 0 && std::fabs(v0 - v2) < 0.15); pic(L"beach_shovel_6"); { const Vec3 e0 = G.eye; const float y0 = G.yaw, p0 = G.pitch; in.hit['E'] = true; run(60); B = bodies(); const float* q = &B[96 * 20]; G.fly = true; G.lookAt({ q[0] + 0.12f, q[1] + 0.42f, q[2] + 0.15f }, { q[0], q[1], q[2] }); run(5); pic(L"beach_shovel_9"); in.hit['E'] = true; run(10); G.fly = false; G.eye = e0; G.yaw = y0; G.pitch = p0; run(10); } { const double w = sandAtGrid(29.5f, 35, 11, 19); run(400); const double w2 = sandAtGrid(29.5f, 35, 11, 19); snprintf(b, sizeof b, "  drift without digging, same time: %.3f litres\n", w - w2); log += b; } G.lookAt({ gx + 0.55f, 1.75f, gz - 0.2f }, { gx, 1.1f, gz - 0.4f }); run(2); pic(L"beach_shovel_8"); G.lookAt({ gx + 1.3f, 2.6f, gz }, { gx, 1.0f, gz }); run(30);
  in.left = true; run(60); in.left = false; run(5); G.pitch = 0.1f; run(5); in.right = true; run(22); pic(L"beach_shovel_7"); run(40); in.right = false; run(5); say("RMB flings the load", G.load == 0); in.hit['E'] = true; run(10); say("E puts the shovel down", !G.shovel && !G.held);
  G.fly = true; G.lookAt({ 25.0f, 2.20f, 12.0f }, { 35.0f, 0.65f, 12.0f });
  run(15); in.hit['T'] = true; run(9); B = bodies(); const float* discBody = &B[97 * 20];
  say("T launches one spinning 175 g disc", (int)discBody[3] == 6 && std::abs(discBody[19] - 0.175f) < 0.002f && std::abs(discBody[13]) > 20.f && G.discStatus == 1);
  pic(L"beach_disc_flight");
  double frames[100]; for (int i = 0; i < 100; ++i) { const double t0 = now(); run(1); frames[i] = (now() - t0) * 1000; }
  std::sort(frames, frames + 100); const float* disc = G.beach.stateAt(8);
  snprintf(b, sizeof b, "  disc result %d, %.2f m from center, %.2f s in flight; 100 frames p50 %.2f ms, p95 %.2f ms\n", (int)disc[0], disc[1], disc[2], frames[50], frames[95]); log += b;
  say("disc reaches the sand and returns a landing score", (int)disc[0] == 2 && std::isfinite(disc[1]) && disc[2] > 0.30f);
  B = bodies(); discBody = &B[97 * 20]; G.lookAt({ discBody[0] - 0.7f, discBody[1] + 0.85f, discBody[2] + 0.65f }, { discBody[0], discBody[1], discBody[2] }); run(5); pic(L"beach_disc_landing");
  // Retry from the tee, not from the steep screenshot camera looking down at the sand.
  G.lookAt({ 25.0f, 2.20f, 12.0f }, { 35.0f, 0.65f, 12.0f }); run(3);
  in.hit['T'] = true; run(6); B = bodies(); int discs = 0; for (int i = 0; i < 128; ++i) discs += (int)B[i * 20 + 3] == 6;
  say("retry reuses the same disc slot", discs == 1 && G.discStatus == 1 && B[97 * 20] < 29.0f);
  G.order(6); run(4);
  say("Beach crouch slows and releases",checkCrouch(G,{33.0f,2.4f,12.f},pump));
  G.eye = eye0; G.yaw = yaw0; G.pitch = pitch0; G.waves = waves0; G.fly = false; G.hint = 15; run(2); ui.verts.clear(); return log;
}

// tests only: the surf from a few places, and one wave coming in
std::string testSurf(void (*pump)()) {
  Game& G = *game; const float f0 = 1 / 60.f; auto run = [&](int n) { for (int i = 0; i < n; i++) { pump(); G.control(f0); G.frame(f0); } }; std::string log; char b[200];
  G.fly = true; G.hint = -1; struct View { Vec3 e, t; float sun; }; const View V[] = { { { 24, 1.7f, 20 }, { 6, 0.6f, 14 }, 0.75f }, { { 14, 0.75f, 12 }, { 6, 0.35f, 24 }, 0.75f }, { { 29, 3, 8 }, { 17, 0, 24 }, 0.45f }, { { 24, 1.6f, 30 }, { 0, 1.0f, 20 }, 0.12f }, { { 12, -0.45f, 16 }, { 18, -0.35f, 24 }, 0.9f } };
  run(900); int k = 0; for (auto& v : V) { G.sunAngle = v.sun; G.lookAt(v.e, v.t); run(80); G.shot = docs + L"\\beach_surf_" + std::to_wstring(++k) + L".png"; run(2); snprintf(b, sizeof b, "surf_%d: simulation %.2f ms, drawing %.2f ms\n", k, ctx.ms[1], ctx.ms[3]); log += b; }
  G.sunAngle = 0.6f; G.lookAt({ 21, 1.2f, 18 }, { 8, 0.2f, 24 }); for (int i = 0; i < 6; i++) { run(40); G.shot = docs + L"\\beach_wave_" + std::to_wstring(i + 1) + L".png"; run(2); }
  G.fly = false; return log;
}

// tests only: looks at Mossbrook from a few places, and times each pass there
std::string testLand(void (*pump)()) {
  Game& G = *game; std::string log; char b[300]; const float f0 = 1 / 60.f; auto run = [&](int n) { for (int i = 0; i < n; i++) { pump(); G.control(f0); G.frame(f0); } };
  struct View { const wchar_t* name; Vec3 e, t; float sun; }; const View V[] = { { L"moss_1", { 33, 3.0f, 22 }, { 45, 2.2f, 27 }, 0.75f }, { L"moss_2", { 49, 3.6f, 25 }, { 57, 1.4f, 30 }, 0.75f }, { L"moss_3", { 44, 2.4f, 29 }, { 52, 1.4f, 30.5f }, 0.75f }, { L"moss_4", { 62, 3.6f, 37 }, { 52, 1.6f, 28 }, 0.75f }, { L"moss_5", { 60, 3.6f, 44 }, { 95, 6, 60 }, 0.75f }, { L"moss_6", { 47, 2.1f, 36 }, { 48.6f, 0.9f, 37.2f }, 0.75f }, { L"moss_7", { 20, 9, 5 }, { 60, 2, 30 }, 0.75f }, { L"moss_8", { 49, 3.2f, 22 }, { 62, 3.4f, 33 }, 0.22f }, { L"moss_9", { 72, 5, 20 }, { 90, 6, 28 }, 1.2f } };
  G.fly = true; G.hint = -1; run(600); for (auto& v : V) { G.sunAngle = v.sun; G.lookAt(v.e, v.t); run(30); const float gr = G.beach.stateAt(1)[0]; if (G.eye.y < gr + 1.2f && v.e.y < 8) G.eye.y = gr + 1.2f; run(50); snprintf(b, sizeof b, "%ls: simulation %.2f ms, drawing %.2f ms, eye on %.2f\n", v.name, ctx.ms[1], ctx.ms[3], gr); log += b; G.shot = docs + L"\\beach_" + v.name + L".png"; run(2); }
  G.lookAt(V[2].e,V[2].t); run(5);
  const auto plants=ctx.read(G.beach.TDR), stems=ctx.read(G.beach.INST); uint32_t grass=0, other=0; bool countsOK=true;
  Vec3 close{}; float nearest=99;
  for (size_t k=0;k<120;++k) {
    uint32_t count,verts; memcpy(&count,&plants[k*5+1],4); memcpy(&verts,&plants[k*5],4);
    if(k/3>=15 && k/3<=18) {
      grass+=count; countsOK=countsOK && (count==0 || verts>0);
      for(uint32_t i=0;i<count && i<4096u;++i){size_t at=(k*4096+i)*8; if(at+3>=stems.size())break;
        const float range=std::hypot(stems[at]-G.eye.x,stems[at+2]-G.eye.z);
        if(stems[at+3]>0.40f && range<nearest){nearest=range;close={stems[at],stems[at+1],stems[at+2]};}
      }
    } else other+=count;
  }
  const float* trunk=G.beach.stateAt(14);
  snprintf(b,sizeof b,"Open meadow and fine blades: %s (%u grass instances, %u other plants)\n", grass>0 && other==0 && trunk[2]==0 && countsOK ? "ok":"FAILED",grass,other); log+=b;
  if(nearest<99){G.lookAt({close.x-0.47f,close.y+0.24f,close.z-0.55f},{close.x+0.10f,close.y+0.075f,close.z+0.09f});run(12);G.shot=docs+L"\\moss_fine_grass.png";run(2);}
  log += checkCrouch(G,{43.f,3.0f,24.f},pump) ? "Mossbrook crouch slows and releases: ok\n" : "Mossbrook crouch FAILED\n";
  G.sunAngle = 0.75f; for (int k : { 0, 4 }) { G.lookAt(V[k].e, V[k].t); run(5); G.beach.profile = true; run(90); std::vector<std::pair<VkPipeline, double>> sum; for (size_t i = 0; i < G.beach.names.size(); i++) { auto it = std::find_if(sum.begin(), sum.end(), [&](auto& x) { return x.first == G.beach.names[i]; }); if (it == sum.end()) sum.push_back({ G.beach.names[i], ctx.ms[i] }); else it->second += ctx.ms[i]; }
    auto& B = G.beach; std::pair<const char*, VkPipeline> N[] = { { "water", B.water }, { "sand", B.sand }, { "foam", B.foam }, { "splash", B.splash }, { "particles", B.part }, { "bodies", B.body }, { "body map", B.splat }, { "derive", B.derive }, { "sound", B.sound }, { "sky", B.sky_ }, { "plants", B.treeC }, { "you", B.interact }, { "tiles", B.tiles } }; snprintf(b, sizeof b, "passes at %ls:", V[k].name); log += b; for (auto& n : N) for (auto& s : sum) if (s.first == n.second) { snprintf(b, sizeof b, " %s %.2f", n.first, s.second); log += b; }
    const size_t m = G.beach.names.size(); const char* D[] = { "draw bodies", "draw plants", "draw land and water", "draw sky", "draw particles" }; for (int i = 0; i < 5; i++) { snprintf(b, sizeof b, " | %s %.2f", D[i], ctx.ms[m + i]); log += b; } log += "\n"; G.beach.profile = false; run(5); }
  G.fly = false; run(2); { std::vector<float> t = ctx.read(G.beach.TILE); const uint32_t now_ = (uint32_t)(G.beach.simTime * 120 + 0.5); size_t n = t.size() / 2, on = 0; for (size_t i = 0; i < n; i++) { uint32_t u; memcpy(&u, &t[i], 4); on += u >= now_; } snprintf(b, sizeof b, "awake: %.1f %% of the land\n", 100.0 * on / n); log += b; }
  return log;
}

// --beach-shot trace [moss]: use actual controls and read the Vulkan height field.
std::string testTrace(void (*pump)()) {
  Game& G = *game; auto& B = G.beach; std::string log; char buf[384];
  auto say = [&](const char* what, bool good) { snprintf(buf, sizeof buf, "%-54s %s\n", what, good ? "ok" : "FAILED"); log += buf; };
  auto run = [&](int n, bool advance = true) { for (int i = 0; i < n; ++i) { pump(); G.control(advance ? 1 / 60.f : 0.f); G.frame(advance ? 1 / 60.0 : 0.0); } vkDeviceWaitIdle(ctx.dev); };
  auto S = [&]() { return ctx.read(B.S[B.s]); };
  auto index = [&](int x, int z) { return 4 * (x + ((z + B.W) % B.W) * B.N); };
  auto pic = [&](const wchar_t* suffix) { G.shot = docs + (G.map ? L"\\moss_trace_" : L"\\beach_trace_") + suffix + L".png"; run(1, false); };
  const Vec3 start = G.eye; G.waves = 0; G.fly = true; run(12);
  auto bodies = ctx.read(B.B[B.b]); const float* stick = &bodies[93 * 20];
  int count = 0; for (int k = 0; k < B.BODIES; ++k) count += bodies[k * 20 + 3] == 10;
  const float distance = std::hypot(stick[0] - start.x, stick[2] - start.z);
  snprintf(buf, sizeof buf, "  stick %.2f kg, %.2f m from spawn\n", stick[19], distance); log += buf;
  say("One light wooden stick within 2 m of spawn", count == 1 && stick[3] == 10 && stick[19] > 0 && stick[19] < 1.5f && distance < 2);
  const Vec3 p{stick[0], stick[1], stick[2]};
  G.lookAt({p.x + 0.48f, p.y + 0.68f, p.z - 0.29f}, p); run(4); pic(L"pickup");
  in.hit['E'] = true; run(4);
  say("E picks up the stick, not the shovel or a clump", G.hasStick() && !G.shovel && B.stateAt(2)[0] == 94);
  const auto initial = S(), M = ctx.read(B.M[B.s]), U = ctx.read(B.U[B.u]);
  int x0 = -1, z0 = -1;
  const int startX = G.map ? 745 : 650, startZ = G.map ? 220 : 390;
  double soil = 0;
  for (int z = startZ; z < startZ + (G.map ? 380 : 90) && x0 < 0; ++z) for (int x = startX; x < startX + (G.map ? 530 : 85) && x0 < 0; ++x) {
    bool ok = true; double mixedSoil = 0;
    for (int i = x - 2; i < x + 28 && ok; ++i) for (int j = z - 2; j <= z + 5; ++j) {
      const int q = index(i, j);
      ok &= U[q] < 0.001f && initial[q + 1] < 0.57f && M[q + 1] + M[q + 2] < 0.71f;
      if (j == z && i >= x && i <= x + 24) mixedSoil += M[q] / 25.0;
    }
    if (ok && (!G.map || mixedSoil > 0.42)) { x0 = x; z0 = z; soil = mixedSoil; }
  }
  if (x0 >= 0) { snprintf(buf, sizeof buf, "  fixture %.2f, %.2f; exposed earth %.0f %%\n", x0 * 0.05f, z0 * 0.05f, soil * 100.0); log += buf; }
  say(G.map ? "Found exposed, dry native soil" : "Found dry native sand", x0 >= 0);
  if (x0 < 0) return log;
  const Vec3 fixed{(x0 - 13.5f) * 0.05f, initial[index(x0, z0)] + 1.45f, (z0 + 0.5f) * 0.05f};
  auto aim = [&](int x, int z) {
    const float h = initial[index(x, z)], px = (x + 0.5f) * 0.05f, pz = (z + 0.5f) * 0.05f;
    G.lookAt(fixed, {px, h, pz});
  };
  G.sunAngle = 0.35f; aim(x0 + 12, z0); run(4); pic(L"before"); const auto before = S();
  // Isolate exactly what the stroke changes: no erosion or incidental footprints.
  in.left = true; for (int x = x0; x <= x0 + 12; ++x) { aim(x, z0); run(1, false); }
  for (int x = x0 + 16; x <= x0 + 24; x += 4) { aim(x, z0); run(1, false); }
  const auto line = S(); int slow = 0, fast = 0, shoulders = 0; double net = 0, local = 0, moved = 0, peak = 0;
  for (size_t i = 0; i < line.size(); i += 4) { const double d = double(line[i]) - before[i]; net += d * 2.5; if (d < 0) moved -= d * 2.5; peak = std::max(peak, -d); }
  for (int x = x0 + 1; x <= x0 + 23; ++x) {
    const int c = index(x, z0), a = index(x, z0 - 1), b = index(x, z0 + 1);
    (x <= x0 + 12 ? slow : fast) += line[c] < before[c] - 0.008f;
    shoulders += line[a] > before[a] + 0.004f && line[b] > before[b] + 0.004f;
  }
  for (int x = x0 - 2; x <= x0 + 27; ++x) for (int z = z0 - 2; z <= z0 + 2; ++z) { const int i = index(x,z); local += (double(line[i]) - before[i]) * 2.5; }
  snprintf(buf, sizeof buf, "  slow %d/12; fast %d/11; paired shoulders %d/23; max cut %.1f mm; moved %.4f L; local %.9f L; global %.9f L\n", slow, fast, shoulders, peak * 1000, moved, local, net); log += buf;
  say("Continuous shallow groove and two raised shoulders", slow >= 11 && fast >= 10 && shoulders >= 21 && peak < 0.030);
  say("Volume exactly conserved across the whole height field", moved > 0.50 && local == 0.0 && net == 0.0);
  auto heightChanges = [](const std::vector<float>& a, const std::vector<float>& b) {
    int changed = 0; for (size_t i = 0; i < a.size(); i += 4) changed += a[i] != b[i]; return changed;
  };
  run(6, false); const auto still = S(); say("Holding steady does not dig a hole", heightChanges(line, still) == 0);
  in.left = false; aim(x0 + 12, z0); pic(L"after");
  aim(x0 + 24, z0 + 4); run(4, false);
  const auto released = S(); say("Releasing LMB stops all tracing writes", heightChanges(still, released) == 0);
  in.left = true; run(2, false); const auto next = S();
  say("New press starts a mark without joining old stroke", heightChanges(next, released) > 0 && next[index(x0 + 24, z0 + 2)] == released[index(x0 + 24, z0 + 2)]);
  in.left = false; aim(x0 + 12, z0); run(8); pic(L"settled");
  // Compare the same stationary scene, with and without the actual trace dispatch.
  auto timeAt = [&](bool active) {
    in.left = active; run(12); double stamps = 0;
    for (int i = 0; i < 42; ++i) { run(1); stamps += ctx.ms[0]; }
    return stamps / 42.0;
  };
  const double idle = timeAt(false), active = timeAt(true), idle2 = timeAt(false);
  snprintf(buf, sizeof buf, "  interaction GPU interval: idle %.3f / %.3f ms, active %.3f ms (same camera)\n", idle, idle2, active); log += buf;
  // Same wrapped world cells, but aim into the unwrapped copy of the shore.
  const auto seam0 = S(); int seamX = -1;
  for (int x = G.map ? 780 : 650; x < (G.map ? 1020 : 735) && seamX < 0; ++x) {
    bool ok = true;
    for (int z = -5; z <= 5; ++z) for (int a = x - 2; a <= x + 2; ++a) { const int q = index(a,z); ok &= U[q] < 0.001f && seam0[q+1] < 0.55f && M[q+1] + M[q+2] < 0.55f; }
    if (ok) seamX = x;
  }
  if (seamX >= 0) {
    const float x = (seamX + 0.5f) * 0.05f, h = seam0[index(seamX,0)];
    auto seamAim = [&](int z) { G.lookAt({x, h + 1.20f, -0.58f}, {x, seam0[index(seamX,z)], (z + 0.5f) * 0.05f}); };
    seamAim(-4); run(3, false); in.left = true; run(1, false); seamAim(3); run(1, false); in.left = false;
    const auto seam1 = S(); int n = 0; double sum = 0;
    for (int z = -4; z <= 3; ++z) { n += seam1[index(seamX,z)] < seam0[index(seamX,z)] - 0.008f;
      for (int a = seamX - 2; a <= seamX + 2; ++a) { const int q = index(a,z); sum += (double(seam1[q]) - seam0[q]) * 2.5; } }
    snprintf(buf, sizeof buf, "  seam %d/8 center cells; local %.9f L\n", n, sum); log += buf;
    say("Fast drag crosses the periodic seam conservatively", n == 8 && sum == 0.0);
  } else say("Dry periodic seam fixture found", false);
  // Use the sea, far from the creek/pond and existing props, for a wet rejection check.
  G.lookAt({3.65f, 0.75f, 21.f}, {3.1f, -1.4f, 21.f}); run(8, false);
  const auto wet = S(); in.left = true; run(5, false);
  say("No height edit over submerged ground", B.stateAt(15)[3] == 0 && wet == S());
  in.left = false; in.hit['E'] = true; run(4);
  say("E puts down the stick", !G.held && !G.hasStick());
  return log;
}

std::string testGround(void (*pump)()) {
  std::string log; char b[300]; Game& G = *game; const Vec3 eye0 = G.eye; const float yaw0 = G.yaw, pitch0 = G.pitch, waves0 = G.waves; auto say = [&](const char* what, bool good) { snprintf(b, sizeof b, "%-48s %s\n", what, good ? "ok" : "FAILED"); log += b; };
  auto run = [&](int n) { for (int i = 0; i < n; i++) { pump(); G.control(1 / 60.f); G.frame(1 / 60.0); } }; const std::wstring tag = G.map ? L"moss_" : L"beach_"; auto pic = [&](const wchar_t* n) { G.shot = docs + L"\\" + tag + n + L".png"; run(1); };
  auto litres = [&](const vk::Buffer& what, float x0, float x1, float z0, float z1) { std::vector<float> S = ctx.read(what); double v = 0; for (int z = (int)(z0 / 0.05f); z < (int)(z1 / 0.05f); z++) for (int x = (int)(x0 / 0.05f); x < (int)(x1 / 0.05f); x++) v += S[((size_t)z * G.beach.N + x) * 4] * 2.5; return v; };
  auto earth = [&](float x0, float x1, float z0, float z1) { return litres(G.beach.S[G.beach.s], x0, x1, z0, z1); };
  struct BlobCheck { int id=-1; float x=0,y=0,z=0,rx=0,ry=0,rz=0,kg=0,units=0,water=0,q[4]={}; double product() const { return double(rx)*ry*rz; } };
  auto blob = [&]() { BlobCheck a; const int i=int(G.beach.stateAt(2)[0])-1; if(i<120 || i>=128) return a;
    const auto bodies=ctx.read(G.beach.B[G.beach.b]), payload=ctx.read(G.beach.RK); const size_t j=i*20,k=i*48;
    if(bodies[j+3]!=7.f) return a; a.id=i; a.x=bodies[j]; a.y=bodies[j+1]; a.z=bodies[j+2];
    a.rx=bodies[j+16]; a.ry=bodies[j+17]; a.rz=bodies[j+18]; a.kg=bodies[j+19]; for(int kq=0;kq<4;++kq)a.q[kq]=bodies[j+4+kq]; a.water=payload[k+3]; a.units=payload[k+4]; return a; };
  auto sameBlob = [](BlobCheck a, BlobCheck b) { return a.id>=120 && a.id==b.id && a.units>0.f && a.units==b.units && a.kg==b.kg && a.water==b.water && std::abs(a.product()-b.product()) < a.product()*0.0001; };
  auto morph = [&](bool water) { const float brush=G.brush; BlobCheck start=blob();
    in.wheel=-100.f; run(30); BlobCheck flat=blob(); if(water)pic(L"blob_water_flat");
    in.wheel=100.f; run(30); BlobCheck tall=blob(); pic(water?L"blob_water_stretch":L"blob_soil_stretch");
    say(water?"Water morph preserves held payload and mass":"Soil morph preserves held payload and mass",sameBlob(start,flat) && sameBlob(start,tall) && start.water==(water?1.f:0.f) && flat.ry<flat.rx*0.55f && tall.ry>tall.rx*1.9f && G.brush==brush);
  };
  const float gx = G.map ? 44.0f : 33.0f, gz = G.map ? 14.0f : 21.0f; G.hint = 0; G.waves = 0; G.fly = true; G.lookAt({ gx - 1.5f, 0, gz }, { gx, 0, gz }); run(3); const float gy = G.beach.stateAt(1)[3] + 0.1f; G.lookAt({ gx - 1.5f, gy + 1.6f, gz }, { gx, gy, gz }); run(120);
  const char* names[4] = { "sand", "dirt", "gravel", "moss" }; pic(L"clump_0");
  for (int k = G.map ? 1 : 0; k < 4; k++) {   // a pile of each, a clump out of it, let go
    G.stuff = k; G.lookAt({ gx - 1.5f, gy + 1.6f, gz + 1.6f * k }, { gx, gy, gz + 1.6f * k }); run(4); const double v00 = earth(gx - 3, gx + 3, gz - 3, gz + 8); G.brush = 0.4f; in.right = true; run(30); in.right = false; run(60); const double v0 = earth(gx - 3, gx + 3, gz - 3, gz + 8); in.key[VK_SHIFT] = k==1; in.left = true; run(1); in.key[VK_SHIFT] = false; run(49); if(k==1) morph(false);
    const float* st = G.beach.stateAt(2); const bool has = st[3] == 7; const double v1 = earth(gx - 3, gx + 3, gz - 3, gz + 8); const std::wstring w(names[k], names[k] + strlen(names[k])); pic((L"clump_" + w + L"_1").c_str()); in.left = false; run(9); pic((L"clump_" + w + L"_2").c_str()); run(10); pic((L"clump_" + w + L"_3").c_str()); run(240); const double v2 = earth(gx - 3, gx + 3, gz - 3, gz + 8);
    snprintf(b, sizeof b, "  %s: piled %.1f litres, the clump is %.2f, %.4f litres missing after it fell\n", names[k], v0 - v00, v0 - v1, v0 - v2); log += b; say("LMB takes a clump and letting go drops it", has && v0 - v1 > 1.5 && std::fabs(v0 - v2) < 0.1 && G.beach.stateAt(2)[0] < 0.5f);
  }
  G.stuff = 0; G.lookAt({ gx - 1.5f, gy + 1.6f, gz + 2.4f }, { gx + 0.6f, gy, gz + 2.4f }); run(30); pic(L"clump_piles");
  // water: the pond, or the sea
  const float wx = G.map ? 57.0f : 20.5f, wz = G.map ? 30.0f : 21.0f, wy = G.map ? 1.42f : 0.0f; G.brush = 0.35f; G.lookAt({ wx + (G.map ? -1.4f : 1.4f), wy + 1.3f, wz }, { wx, wy, wz }); run(200); in.key[VK_SHIFT]=true; in.left = true; run(1); in.key[VK_SHIFT]=false; run(44); { const float *st = G.beach.stateAt(2), *l = G.beach.stateAt(12); snprintf(b, sizeof b, "  a ball of %.2f litres of water\n", l[0]); log += b; say("LMB takes a clump of water", st[3] == 7 && l[1] == 2); }
  morph(true); pic(L"water_1"); const Vec3 e = G.eye; G.lookAt({ gx - 1.2f, gy + 1.5f, gz - 1.6f }, { gx + 0.2f, gy, gz - 1.6f }); run(170); pic(L"water_2");
  const auto carried=blob(); in.hit[VK_DELETE]=true; run(12); const auto pinned=blob();
  ui.mx=ctx.size.width/2; ui.my=ctx.size.height/2; run(2); ui.mPressed=ui.mDown=true; run(3); ui.mx+=int(ctx.size.width)*12/100; run(22);
  in.wheel=-100.f; run(30); ui.mDown=false; ui.mReleased=true; run(3); const auto moved=blob(); pic(L"blob_editor");
  say("Delete keeps blob held; mouse drags and morphs",G.editorBlob && sameBlob(carried,pinned) && sameBlob(carried,moved) && std::hypot(moved.x-pinned.x,moved.z-pinned.z)>0.07f && moved.ry<moved.rx*0.55f);
  ui.mx=ctx.size.width/2; ui.my=ctx.size.height/2; run(3); in.key[VK_SHIFT]=true; ui.mDown=ui.mPressed=true; run(2);
  ui.mx+=int(ctx.size.height)*15/100; ui.my+=int(ctx.size.height)*6/100; run(8); in.key[VK_SHIFT]=false; ui.mDown=false; ui.mReleased=true; run(3);
  const auto turned=blob(); float qdot=0.f; for(int k=0;k<4;++k)qdot+=moved.q[k]*turned.q[k];
  say("Shift drag rotates in place without changing payload",sameBlob(moved,turned) && std::abs(qdot)<0.97f && std::hypot(moved.x-turned.x,moved.z-turned.z)<0.025f);
  pic(L"blob_editor_rotated");
  in.hit['E']=true; run(3); say("E drops the editor blob",!G.editorBlob && G.beach.stateAt(2)[3]!=7.f); in.hit[VK_DELETE]=true; run(10); pic(L"water_3"); run(6); pic(L"water_4"); run(40); pic(L"water_5"); say("letting go splats it", G.beach.stateAt(2)[0] < 0.5f);
  in.key[VK_SHIFT]=true; in.left = true; run(1); in.key[VK_SHIFT]=false; run(39); in.wheel=5.f; run(20); in.right = true; run(6); in.right = in.left = false; run(6); pic(L"clump_throw"); run(120); say("RMB throws a clump", G.beach.stateAt(2)[0] < 0.5f); (void)e;
  // a bucket and a cup: drop earth into the bucket, a handful into the cup, carry the bucket, dip it in the water, pour it out
  { auto in_ = [&](int slot) { std::vector<float> v = ctx.read(G.beach.BIN); double n[6] = {}; for (int k = 0; k < 5; k++) { uint32_t u; memcpy(&u, &v[slot * 8 + k], 4); n[k] = u / 1048576.0 * 2.5; n[5] += n[k]; } return std::vector<double>(n, n + 6); };
    const float bx = gx, bz = gz - 4.0f; G.lookAt({ bx - 1.5f, gy + 1.5f, bz }, { bx, gy, bz }); run(10); const float by = G.beach.stateAt(0)[1]; G.put(8, { bx, by + 0.16f, bz }); const int bucket = G.slot; run(5); G.put(9, { bx, by + 0.08f, bz + 0.5f }); const int cup = G.slot; run(60);
    G.stuff = 1; G.lookAt({ bx - 1.5f, gy + 1.5f, bz - 1.2f }, { bx, by, bz - 1.2f }); G.brush = 0.5f; run(3); in.right = true; run(40); in.right = false; run(60); G.brush = 0.35f; const double e0 = earth(bx - 3, bx + 3, bz - 3, bz + 3);
    G.lookAt({ bx - 1.2f, gy + 1.5f, bz - 1.2f }, { bx, by + 0.1f, bz - 1.2f }); run(4); in.left = true; run(40); G.lookAt({ bx - 0.95f, by + 1.15f, bz }, { bx, by + 0.45f, bz }); run(100); pic(L"bucket_1"); in.left = false; run(12); pic(L"bucket_2"); run(80); pic(L"bucket_3"); auto n = in_(bucket); double e1 = earth(bx - 3, bx + 3, bz - 3, bz + 3);
    snprintf(b, sizeof b, "  the bucket holds %.2f litres (%.2f dirt); %.4f litres missing in all\n", n[5], n[2], e0 - e1 - n[5]); log += b; say("a clump dropped over the bucket is in the bucket", n[5] > 4 && std::fabs(e0 - e1 - n[5]) < 0.05);
    G.brush = 0.11f; G.lookAt({ bx - 0.7f, by + 1.0f, bz - 1.2f }, { bx, by + 0.1f, bz - 1.2f }); run(5); in.left = true; run(40); G.lookAt({ bx - 0.75f, by + 0.85f, bz + 0.5f }, { bx, by + 0.28f, bz + 0.5f }); run(80); pic(L"cup_1"); in.left = false; run(80); n = in_(cup); snprintf(b, sizeof b, "  the cup holds %.3f litres\n", n[5]); log += b; say("a handful dropped over the cup is in the cup", n[5] > 0.1); G.lookAt({ bx - 0.35f, by + 0.45f, bz + 0.45f }, { bx, by + 0.05f, bz + 0.4f }); run(4); pic(L"cup_2"); G.brush = 0.35f;
    G.lookAt({ bx - 1.2f, by + 1.0f, bz }, { bx, by + 0.12f, bz }); run(5); in.left = true; run(50); say("LMB picks the bucket up", (int)G.beach.stateAt(2)[0] == bucket + 1); n = in_(bucket); const double had = n[5]; G.lookAt({ bx - 1.5f, by + 1.2f, bz - 2.0f }, { bx, by + 0.5f, bz - 2.0f }); run(80); n = in_(bucket); say("carried level it keeps what is in it", std::fabs(n[5] - had) < 0.3); in.right = true; run(50); pic(L"bucket_4"); run(140); pic(L"bucket_5"); in.right = false; run(60); n = in_(bucket); e1 = earth(bx - 3, bx + 3, bz - 5, bz + 3); snprintf(b, sizeof b, "  %.2f litres left in it after pouring\n", n[5]); log += b; say("RMB pours it out", n[5] < 0.2);
    G.lookAt({ wx + (G.map ? -1.2f : 1.2f), wy + 0.75f, wz }, { wx, wy - 0.25f, wz }); run(400); pic(L"bucket_6"); n = in_(bucket); G.lookAt({ bx - 1.5f, by + 1.4f, bz + 2.0f }, { bx, by + 0.9f, bz + 2.0f }); run(250); auto n2 = in_(bucket); snprintf(b, sizeof b, "  dipped: %.2f litres of water, %.2f after the way back\n", n[0], n2[0]); log += b; say("dipped in the water it fills", n2[0] > 4); pic(L"bucket_7"); G.pitch -= 0.3f; in.right = true; run(60); pic(L"bucket_8"); run(60); in.right = false; run(30); in.left = false; run(60); say("letting go puts it down", G.beach.stateAt(2)[0] < 0.5f); pic(L"bucket_9"); }
  G.stuff = 0; G.eye = eye0; G.yaw = yaw0; G.pitch = pitch0; G.waves = waves0; G.fly = false; G.hint = 15; run(2); ui.verts.clear(); return log;
}

#include "planet_test.inc"
#include "loop_test.inc"
#include "picture_test.inc"
#include "rocks_test.inc"
#include "fall_test.inc"
#include "land_test.inc"
#include "look_test.inc"
#include "menu_test.inc"
#include "trailer.inc"
#include "weather_test.inc"
#include "powers_test.inc"
#include "speed_test.inc"
#include "palms_test.inc"
#include "ground_test.inc"
#include "chop_test.inc"
#include "field_test.inc"
#include "forest_test.inc"
#include "memory_test.inc"
#include "record_test.inc"
#include "grass_test.inc"
#include "clime_test.inc"
#include "fire_test.inc"
#include "ice_test.inc"
#include "moon_test.inc"
#include "terrain_test.inc"

}  // namespace beachmap
