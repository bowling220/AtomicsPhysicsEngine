// What stands behind the start menu: pictures the game took of its own world (native\menu, inside the program as menu.rc says),
// each moving slowly and fading into the next. Included by main.cpp.
#pragma once
#include "ui.h"
#include <objidl.h>
#include <algorithm>

namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus

#include <gdiplus.h>
#include <shlwapi.h>
#include <future>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shlwapi.lib")

struct MenuShots {
  // in the order of the numbers in menu.rc, from 1 on
  static constexpr const char* PLACE[] = MENU_PLACES;
  static constexpr int COUNT = (int)std::size(PLACE);
  // seconds a picture stands, and of these the ones it fades in
  static constexpr double STANDS = 9, FADES = 1.6;

  // first: the picture to begin with
  void start(int first) {
    Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    next = first % COUNT;
    for (int k = 0; k < 2; k++) cards[k] = std::async(std::launch::async, unpack, 30 + k);
    ask();
  }

  // to be called with the UI begun
  void draw(UI& ui, double now) {
    const int W = ui.screenW, H = ui.screenH;
    for (int k = 0; k < 2; k++)
      if (cards[k].valid() && cards[k].wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        if (const Dots d = cards[k].get(); !d.bgra.empty()) ui.backTex[2 + k] = texture(d);
    if (now - since > STANDS || !shot[1].tex) take(now);
    for (int k = 0; k < 2; k++) {
      const Shot& s = shot[k];
      ui.backTex[k] = s.tex;
      if (!s.tex) continue;
      const float in = k ? (float)std::clamp((now - since) / FADES, 0.0, 1.0) : 1.f;
      // fills the window whatever its shape, comes closer, and drifts to one side, the next one to the other
      const double age = (now - s.shown) / (STANDS + FADES), wide = double(W) * s.h / (double(H) * s.w), zoom = 1.03 + 0.05 * age;
      const float w = float(std::min(1.0, wide) / zoom), h = float(std::min(1.0, 1 / wide) / zoom),
                  x = 0.5f - w / 2 + float((s.n & 1 ? 1 : -1) * (age - 0.5) * 0.02), y = 0.5f - h / 2;
      ui.backdrop(k, x, y, x + w, y + h, in * in * (3 - 2 * in));
    }
  }

  // the name of what is seen
  const char* place() const { return shot[1].tex ? PLACE[shot[1].n] : ""; }

  // the planet needs the memory while it is played on; draw() brings the pictures back
  void release() {
    for (Shot& s : shot) {
      glDeleteTextures(1, &s.tex);
      s = {};
    }
    since = -1e9;
    glFinish();
  }

private:
  struct Dots {
    int n = 0, w = 0, h = 0;
    std::vector<uint8_t> bgra;
  };

  struct Shot {
    GLuint tex = 0;
    int n = 0, w = 1, h = 1;
    double shown = 0;
  };

  // [1] fades in over [0]
  Shot shot[2];
  double since = -1e9;
  int next = 0;
  ULONG_PTR token = 0;
  // unpacked beside the menu, so that it does not stop for it
  std::future<Dots> coming, cards[2];  // cards: the pictures of the two games, 31 and 32 in menu.rc

  static Dots unpack(int n) {
    Dots d;
    d.n = n;
    const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(n + 1), MAKEINTRESOURCEW(10));
    if (!r) return d;
    IStream* s = SHCreateMemStream((const BYTE*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
    if (!s) return d;
    {
      Gdiplus::Bitmap b(s);
      Gdiplus::BitmapData to;
      const Gdiplus::Rect all(0, 0, b.GetWidth(), b.GetHeight());
      if (b.GetLastStatus() == Gdiplus::Ok &&
          b.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &to) == Gdiplus::Ok) {
        d.w = all.Width;
        d.h = all.Height;
        d.bgra.resize((size_t)d.w * d.h * 4);
        for (int y = 0; y < d.h; y++)
          memcpy(d.bgra.data() + (size_t)y * d.w * 4, (const uint8_t*)to.Scan0 + (ptrdiff_t)y * to.Stride, (size_t)d.w * 4);
        b.UnlockBits(&to);
      }
    }
    s->Release();
    return d;
  }

  void ask() {
    coming = std::async(std::launch::async, unpack, next);
    next = (next + 1) % COUNT;
  }

  // the picture that has been waiting goes on top
  void take(double now) {
    if (!coming.valid()) ask();
    if (coming.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    const Dots d = coming.get();
    ask();
    if (d.bgra.empty()) return;
    glDeleteTextures(1, &shot[0].tex);
    shot[0] = shot[1];
    Shot& s = shot[1];
    s = { 0, d.n, d.w, d.h, now };
    s.tex = texture(d);
    since = now;
  }

  static GLuint texture(const Dots& d) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, d.w, d.h, 0, GL_BGRA, GL_UNSIGNED_BYTE, d.bgra.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
  }
};
