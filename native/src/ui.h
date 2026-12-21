// AtomicsVoxelEngine native — immediate-mode UI. Font glyphs are rasterised once with GDI into an atlas;
// everything else (panels, buttons, sliders, checkboxes, text) is batched quads in one draw call.
#pragma once
#ifndef UI_NO_GL  // the beach draws the same widgets with Vulkan: it takes the glyphs from raster() and the corners from verts
#include "glload.h"
#else
typedef unsigned GLuint;
#endif
#include <string>
#include <vector>
#include <cstdio>
#include <cstdarg>
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

#ifndef UI_NO_GL
inline GLuint compileProgram(const char* vs, const char* fs, std::string& err) {
  auto sh = [&](GLenum t, const char* s) -> GLuint {
    GLuint o = glCreateShader(t);
    glShaderSource(o, 1, &s, nullptr);
    glCompileShader(o);
    GLint ok;
    glGetShaderiv(o, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char log[4096];
      glGetShaderInfoLog(o, 4096, nullptr, log);
      err += log;
    }
    return o;
  };
  GLuint p = glCreateProgram(), a = sh(GL_VERTEX_SHADER, vs), b = sh(GL_FRAGMENT_SHADER, fs);
  glAttachShader(p, a);
  glAttachShader(p, b);
  glLinkProgram(p);
  glDeleteShader(a);
  glDeleteShader(b);
  GLint ok;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[4096];
    glGetProgramInfoLog(p, 4096, nullptr, log);
    err += log;
    glDeleteProgram(p);
    return 0;
  }
  return p;
}
#endif

struct UI {
  GLuint prog = 0, vao = 0, vbo = 0, fontTex = 0;
  int atlasW = 1024, atlasH = 512, lineH = 16, ascent = 12;

  struct Glyph {
    float u0, v0, u1, v1;
    int w;
  } g[96];

  std::vector<float> verts;  // x, y, u, v, r, g, b, a
  int screenW = 1, screenH = 1;

  struct Workbench {
    static constexpr int top = 46, bottom = 32, rail = 112;
    int w, h;

    int dockW() const { return std::clamp(w / 3, 254, 354); }

    int dockX() const { return w - dockW(); }

    int viewH() const { return std::max(64, h - top - bottom); }
  };

  bool clipped = false;
  float clipX0 = 0, clipY0 = 0, clipX1 = 0, clipY1 = 0;
  // input state (fed by the window)
  int mx = 0, my = 0;
  bool mDown = false, mPressed = false, mReleased = false;
  int wheel = 0;
  uintptr_t active = 0, hot = 0;
  bool wantsMouse = false;
  // layout
  int cx = 0, cy = 0, cw = 0;

  // ---- the look: dark glass with two thin frames, one cool accent, and a line with a glowing dot under every title
  struct Col {
    float r, g, b;
  };

  // the accent is the blue of the air round the planet, seen from space
  static constexpr Col ACCENT{ 0.42f, 0.80f, 1.00f }, WHITE{ 0.95f, 0.97f, 0.99f }, SOFT{ 0.70f, 0.76f, 0.82f },
      GLASS{ 0.030f, 0.048f, 0.070f }, LINE{ 0.24f, 0.31f, 0.38f };

  enum Font { BODY, SUB, HEAD, TITLE, FONTS };

  Glyph face[FONTS][96];
  int high[FONTS] = {};

  // disc, ring: a quarter of a round corner, filled and as a line
  enum Icon { CUBE, DOOR, BACK, TICK, GLOW, ICONS };

  struct Tile {
    int x, y, n;
  } icon[ICONS], disc[2], ring[2];

  std::vector<uint8_t> raster(HDC refDC) {
    // every size of letter is drawn once with GDI into one sheet, so a title is as sharp as small print
    HDC dc = CreateCompatibleDC(refDC);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = atlasW;
    bi.bmiHeader.biHeight = -atlasH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ was = SelectObject(dc, bmp);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    memset(bits, 0, (size_t)atlasW * atlasH * 4);
    const int px[FONTS] = { 15, 19, 27, 62 }, weight[FONTS] = { FW_NORMAL, FW_NORMAL, FW_SEMIBOLD, FW_BOLD };
    int x = 2, y = 2;
    for (int f = 0; f < FONTS; f++) {
      HFONT font = CreateFontA(-px[f], 0, 0, 0, weight[f], 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                               ANTIALIASED_QUALITY, VARIABLE_PITCH, "Bahnschrift");
      HGDIOBJ old = SelectObject(dc, font);
      char name[64] = "";
      // older Windows does not have it
      GetTextFaceA(dc, 64, name);
      if (_stricmp(name, "Bahnschrift")) {
        SelectObject(dc, old);
        DeleteObject(font);
        font = CreateFontA(-px[f], 0, 0, 0, weight[f], 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, VARIABLE_PITCH, "Segoe UI");
        old = SelectObject(dc, font);
      }
      TEXTMETRICA tm;
      GetTextMetricsA(dc, &tm);
      high[f] = tm.tmHeight + (f == BODY ? 3 : 0);
      if (f == BODY) {
        lineH = high[f];
        ascent = tm.tmAscent;
      }
      for (int c = 32; c < 128; c++) {
        // titles are capitals
        if (f == TITLE && !(c == 32 || c >= 'A' && c <= 'Z')) {
          face[f][c - 32] = face[HEAD][c - 32];
          continue;
        }
        char ch = (char)c;
        SIZE sz;
        GetTextExtentPoint32A(dc, &ch, 1, &sz);
        if (x + sz.cx + 3 >= atlasW) {
          x = 2;
          y += high[f] + 2;
        }
        TextOutA(dc, x, y, &ch, 1);
        face[f][c - 32] = { (float)x / atlasW, (float)y / atlasH, (float)(x + sz.cx) / atlasW, (float)(y + high[f]) / atlasH,
                            (int)sz.cx };
        x += sz.cx + 3;
      }
      x = 2;
      y += high[f] + 2;
      SelectObject(dc, old);
      DeleteObject(font);
    }
    memcpy(g, face[BODY], sizeof g);
    GdiFlush();
    std::vector<uint8_t> a((size_t)atlasW * atlasH);
    const uint8_t* p = (const uint8_t*)bits;
    for (size_t i = 0; i < a.size(); i++) a[i] = std::max({ p[i * 4], p[i * 4 + 1], p[i * 4 + 2] });
    SelectObject(dc, was);
    DeleteObject(bmp);
    DeleteDC(dc);
    // corners and signs, worked out from distances
    auto tile = [&](int n, auto&& f) {
      if (x + n + 2 >= atlasW) {
        x = 2;
        y += 34;
      }
      const Tile t{ x, y, n };
      for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
          if (y + j < atlasH) a[size_t(y + j) * atlasW + x + i] = (uint8_t)(255 * std::clamp(f(i + 0.5f, j + 0.5f), 0.f, 1.f));
      x += n + 2;
      return t;
    };
    for (int k = 0; k < 2; k++) {
      const int n = k ? 9 : 5;
      auto from = [n](float i, float j) { return std::hypot(n - i, n - j); };
      disc[k] = tile(n, [&](float i, float j) { return n - from(i, j) + 0.5f; });
      ring[k] = tile(n, [&](float i, float j) { return 1 - std::fabs(n - 0.5f - from(i, j)); });
    }
    auto lines = [](float i, float j, std::initializer_list<std::array<float, 4>> l, float w) {
      float best = 99;
      for (auto& s : l) {
        const float dx = s[2] - s[0], dy = s[3] - s[1],
                    t = std::clamp(((i - s[0]) * dx + (j - s[1]) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f);
        best = std::min(best, std::hypot(i - s[0] - dx * t, j - s[1] - dy * t));
      }
      return w * 0.5f + 0.5f - best;
    };
    icon[CUBE] = tile(28, [&](float i, float j) {
      return lines(i, j,
                   { { 14, 2, 25, 8 },
                     { 25, 8, 25, 20 },
                     { 25, 20, 14, 26 },
                     { 14, 26, 3, 20 },
                     { 3, 20, 3, 8 },
                     { 3, 8, 14, 2 },
                     { 3, 8, 14, 14 },
                     { 25, 8, 14, 14 },
                     { 14, 14, 14, 26 } },
                   1.5f);
    });
    icon[DOOR] = tile(28, [&](float i, float j) {
      return lines(i, j, { { 6, 2, 22, 2 }, { 22, 2, 22, 26 }, { 22, 26, 6, 26 }, { 6, 26, 6, 2 }, { 11, 14, 17, 14 } }, 1.6f);
    });
    icon[BACK] =
        tile(28, [&](float i, float j) { return lines(i, j, { { 8, 4, 22, 14 }, { 22, 14, 8, 24 }, { 8, 24, 8, 4 } }, 1.6f); });
    icon[TICK] =
        tile(14, [&](float i, float j) { return lines(i, j, { { 3, 7.5f, 6, 10.5f }, { 6, 10.5f, 11.5f, 3.5f } }, 1.8f); });
    icon[GLOW] = tile(32, [&](float i, float j) {
      const float d = std::hypot(i - 16, j - 16) / 16;
      return d >= 1 ? 0.f : 0.55f * (1 - d) * (1 - d);
    });
    a[0] = 255;  // solid texel at (0,0) for untextured quads
    return a;
  }
#ifndef UI_NO_GL
  GLuint cardTex = 0;

  void loadCardStrip(const std::wstring& path) {
    // the card picture of the planet, and under it a 16:9 one for behind the menu
    constexpr int W = 1536, H = 384 + 864;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return;
    std::vector<uint8_t> data(W * H * 3);
    size_t n = fread(data.data(), 1, data.size(), f);
    fclose(f);
    if (n != data.size()) return;
    glGenTextures(1, &cardTex);
    glBindTexture(GL_TEXTURE_2D, cardTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }

  // the picture behind the menu, filling the window, cut to its shape
  void backdrop(int W, int H) {
    if (!cardTex) return;
    const float c[4] = { 1, 1, 1, 1 }, a = float(W) / std::max(1, H) / (16.f / 9), su = std::min(1.f, a),
                sv = std::min(1.f, 1 / a), top = 384.f / 1248, k = 1 - top;
    quad(0, 0, (float)W, (float)H, 2.5f - 0.5f * su, top + k * (0.5f - 0.5f * sv), 2.5f + 0.5f * su, top + k * (0.5f + 0.5f * sv),
         c);
  }

  // the picture of a place to go to. True when clicked
  bool sceneCard(int x, int y, int w, int h, int image) {
    const bool hover = over(x, y, w, h);
    uintptr_t id = 0x1530u + image;
    if (hover && mPressed) active = id;
    const bool click = hover && mReleased && active == id;
    // as much of the picture as fits the shape of the card
    if (cardTex) {
      const float c[4] = { 1, 1, 1, 1 }, want = float(w) / std::max(1, h) / 4.0f, su = std::min(1.0f, want),
                  sv = std::min(1.0f, 1 / want), k = 384.f / 1248, inset = 0.5f / 1248;
      quad(x, y, x + w, y + h, 2.5f - 0.5f * su, k * (0.5f - 0.5f * sv) + inset, 2.5f + 0.5f * su, k * (0.5f + 0.5f * sv) - inset,
           c);
    } else rect(x, y, w, h, 0, 0, 0);
    edge(x, y, w, h, ACCENT, hover ? 1.f : 0.45f, 0);
    if (hover) edge(x - 1.f, y - 1.f, w + 2.f, h + 2.f, ACCENT, 0.45f, 0);
    return click;
  }

  bool init(HDC refDC) {
    std::vector<uint8_t> a = raster(refDC);
    glGenTextures(1, &fontTex);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, atlasW, atlasH, 0, GL_RED, GL_UNSIGNED_BYTE, a.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    const char* vs = R"(#version 450
layout(location=0) in vec2 aP; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aC; uniform vec2 uScreen; out vec2 vUV; out vec4 vC;
void main(){ vUV = aUV; vC = aC; gl_Position = vec4(aP.x/uScreen.x*2.0-1.0, 1.0-aP.y/uScreen.y*2.0, 0.0, 1.0); })";
    const char* fs = R"(#version 450
in vec2 vUV; in vec4 vC; uniform sampler2D uTex, uCards; out vec4 o; void main(){ o = vUV.x >= 2.0 ? vec4(texture(uCards, vUV - vec2(2,0)).rgb, 1.0) : vec4(vC.rgb, vC.a*texture(uTex, vUV).r); })";
    std::string err;
    prog = compileProgram(vs, fs, err);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 32, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 32, (void*)8);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 32, (void*)16);
    glBindVertexArray(0);
    return err.empty();
  }
#endif
  void begin(int W, int H) {
    screenW = W;
    screenH = H;
    verts.clear();
    hot = 0;
    wantsMouse = false;
    clipped = false;
  }

  void end() {
    if (!mDown) active = 0;
    mPressed = mReleased = false;
    wheel = 0;
#ifndef UI_NO_GL
    if (verts.empty()) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenW, screenH);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog);
    glUniform2f(glGetUniformLocation(prog, "uScreen"), (float)screenW, (float)screenH);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, cardTex);
    glUniform1i(glGetUniformLocation(prog, "uCards"), 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * 4, verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size() / 8);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
#endif
  }

  void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const float* c) {
    if (clipped) {
      if (x1 <= clipX0 || x0 >= clipX1 || y1 <= clipY0 || y0 >= clipY1 || x1 <= x0 || y1 <= y0) return;
      float a = std::max(x0, clipX0), b = std::max(y0, clipY0), z = std::min(x1, clipX1), w = std::min(y1, clipY1);
      float du = (u1 - u0) / (x1 - x0), dv = (v1 - v0) / (y1 - y0);
      u1 -= (x1 - z) * du;
      v1 -= (y1 - w) * dv;
      u0 += (a - x0) * du;
      v0 += (b - y0) * dv;
      x0 = a;
      y0 = b;
      x1 = z;
      y1 = w;
    }
    float q[6][4] = { { x0, y0, u0, v0 }, { x1, y0, u1, v0 }, { x1, y1, u1, v1 },
                      { x0, y0, u0, v0 }, { x1, y1, u1, v1 }, { x0, y1, u0, v1 } };
    for (auto& v : q) {
      verts.insert(verts.end(), v, v + 4);
      verts.insert(verts.end(), c, c + 4);
    }
  }

  void rect(float x, float y, float w, float h, float r, float gg, float b, float a = 1) {
    float c[4] = { r, gg, b, a };
    float t = 0.5f / atlasW;
    quad(x, y, x + w, y + h, t, t, t, t, c);
  }

  void sheet(const Tile& t, float x, float y, bool fx, bool fy, const float* c) {
    float u0 = (float)t.x / atlasW, u1 = (float)(t.x + t.n) / atlasW, v0 = (float)t.y / atlasH, v1 = (float)(t.y + t.n) / atlasH;
    if (fx) std::swap(u0, u1);
    if (fy) std::swap(v0, v1);
    quad(x, y, x + t.n, y + t.n, u0, v0, u1, v1, c);
  }

  void sign(Icon i, float x, float y, Col c, float a = 1) {
    const float q[4] = { c.r, c.g, c.b, a };
    sheet(icon[i], std::floor(x), std::floor(y), false, false, q);
  }

  // a filled shape with round corners, and the same as a line one pixel wide. big: 0 small corners, 1 large ones
  void round(float x, float y, float w, float h, Col k, float a = 1, int big = 0) {
    x = std::floor(x);
    y = std::floor(y);
    w = std::floor(w);
    h = std::floor(h);
    const float n = (float)disc[big].n, c[4] = { k.r, k.g, k.b, a };
    if (w < 2 * n || h < 2 * n) {
      rect(x, y, w, h, k.r, k.g, k.b, a);
      return;
    }
    for (int i = 0; i < 4; i++) sheet(disc[big], i & 1 ? x + w - n : x, i & 2 ? y + h - n : y, i & 1, i & 2, c);
    if (w > 2 * n) {
      rect(x + n, y, w - 2 * n, n, k.r, k.g, k.b, a);
      rect(x + n, y + h - n, w - 2 * n, n, k.r, k.g, k.b, a);
    }
    rect(x, y + n, w, h - 2 * n, k.r, k.g, k.b, a);
  }

  void edge(float x, float y, float w, float h, Col k, float a = 1, int big = 0) {
    x = std::floor(x);
    y = std::floor(y);
    w = std::floor(w);
    h = std::floor(h);
    const float n = (float)ring[big].n, c[4] = { k.r, k.g, k.b, a };
    if (w < 2 * n || h < 2 * n) return;
    for (int i = 0; i < 4; i++) sheet(ring[big], i & 1 ? x + w - n : x, i & 2 ? y + h - n : y, i & 1, i & 2, c);
    rect(x + n, y, w - 2 * n, 1, k.r, k.g, k.b, a);
    rect(x + n, y + h - 1, w - 2 * n, 1, k.r, k.g, k.b, a);
    rect(x, y + n, 1, h - 2 * n, k.r, k.g, k.b, a);
    rect(x + w - 1, y + n, 1, h - 2 * n, k.r, k.g, k.b, a);
  }

  void dot(float x, float y, Col c) {
    x = std::floor(x);
    y = std::floor(y);
    sign(GLOW, x - 16, y - 16, c, 1);
    const float q[4] = { c.r, c.g, c.b, 1 };
    for (int i = 0; i < 4; i++) sheet(disc[0], i & 1 ? x : x - 5, i & 2 ? y : y - 5, i & 1, i & 2, q);
  }

  void divider(float x, float y, float w, float at = 0.5f) {
    rect(std::floor(x), std::floor(y), w, 1, LINE.r, LINE.g, LINE.b, 1);
    dot(x + w * at, y, ACCENT);
  }

  // dark glass with two frames, for whatever lies over the picture
  void glass(float x, float y, float w, float h, float a = 0.90f, float gap = 6) {
    round(x, y, w, h, GLASS, a * 0.80f, 1);
    edge(x, y, w, h, LINE, 0.95f, 1);
    round(x + gap, y + gap, w - 2 * gap, h - 2 * gap, GLASS, a * 0.75f, 0);
    edge(x + gap, y + gap, w - 2 * gap, h - 2 * gap, LINE, 0.45f, 0);
  }

  // a line of news over the game
  void chip(float x, float y, float w, float h, float a = 0.6f) {
    round(x, y, w, h, GLASS, std::min(1.f, a + 0.12f));
    edge(x, y, w, h, LINE, std::min(1.f, a + 0.1f));
  }

  static Font faceFor(float scale) { return scale > 2.6f ? TITLE : scale > 1.5f ? HEAD : scale > 1.02f ? SUB : BODY; }

  int textW(const char* s, float scale = 1, int track = 0) const {
    const Glyph* G = face[faceFor(scale)];
    int w = 0;
    for (; *s; s++) {
      int c = (unsigned char)*s;
      if (c >= 32 && c < 128) w += G[c - 32].w + track;
    }
    return w;
  }

  // scale picks the size of letter: over 1 subtitles, over 1.5 headings, over 2.6 the title. track: pixels added between letters
  void text(float x, float y, const char* s, float r = 0.90f, float gg = 0.93f, float b = 0.96f, float a = 1, float scale = 1,
            int track = 0) {
    // on whole pixels, or the letters blur
    float c[4] = { r, gg, b, a };
    const Font f = faceFor(scale);
    x = std::floor(x);
    y = std::floor(y);
    const float x0 = x;
    for (; *s; s++) {
      int ch = (unsigned char)*s;
      if (ch == '\n') {
        y += high[f];
        x = x0;
        continue;
      }
      if (ch < 32 || ch >= 128) continue;
      const Glyph& G = face[f][ch - 32];
      const float h = (G.v1 - G.v0) * atlasH;
      quad(x, y, x + G.w, y + h, G.u0, G.v0, G.u1, G.v1, c);
      x += G.w + track;
    }
  }

  bool over(float x, float y, float w, float h) const {
    return (!clipped || (mx >= clipX0 && mx < clipX1 && my >= clipY0 && my < clipY1)) && mx >= x && mx < x + w && my >= y &&
           my < y + h;
  }

  void editorShell(const Workbench& pane, const char* name, const char* detail, int& tab) {
    static const char* const tabs[] = { "Select", "Place", "Sculpt", "World" };
    rect(0, 0, pane.w, Workbench::top, GLASS.r, GLASS.g, GLASS.b);
    rect(0, Workbench::top, Workbench::rail, pane.viewH(), GLASS.r, GLASS.g, GLASS.b, 0.96f);
    rect(Workbench::rail - 1, Workbench::top, 1, pane.viewH(), LINE.r, LINE.g, LINE.b);
    divider(0, Workbench::top - 1, pane.w, (Workbench::rail * 0.5f) / std::max(1, pane.w));
    text(12, 12, name, WHITE.r, WHITE.g, WHITE.b, 1, 1.18f);
    if (pane.w >= 960) text(248, 15, detail, SOFT.r, SOFT.g, SOFT.b);
    for (int i = 0; i < 4; ++i) {
      cx = 10;
      cy = Workbench::top + 12 + i * 38;
      if (button(tabs[i], i == tab, Workbench::rail - 20)) {
        tab = i;
        active = 0;
      }
    }
    if (over(0, 0, pane.w, Workbench::top) || over(0, Workbench::top, Workbench::rail, pane.viewH())) wantsMouse = true;
  }

  void editorDock(const Workbench& pane, const char* title, int scroll) {
    rect(pane.dockX(), Workbench::top, pane.dockW(), pane.viewH(), GLASS.r, GLASS.g, GLASS.b, 0.96f);
    rect(pane.dockX(), Workbench::top, 1, pane.viewH(), LINE.r, LINE.g, LINE.b);
    if (over(pane.dockX(), Workbench::top, pane.dockW(), pane.viewH())) wantsMouse = true;
    panelX = pane.dockX();
    cx = panelX + 10;
    cw = pane.dockW() - 20;
    text(cx, Workbench::top + 7, title, WHITE.r, WHITE.g, WHITE.b, 1, 1.04f, 1);
    rect(pane.dockX() + 10, Workbench::top + 32, pane.dockW() - 20, 1, LINE.r, LINE.g, LINE.b);
    clipped = true;
    clipX0 = pane.dockX() + 1.f;
    clipY0 = Workbench::top + 36.f;
    clipX1 = pane.w;
    clipY1 = pane.h - Workbench::bottom;
    cy = Workbench::top + 41 - scroll;
  }

  void editorDockEnd(const Workbench& pane, int& scroll) {
    clipped = false;
    const int limit = std::max(0, cy + scroll + 9 - (pane.h - Workbench::bottom));
    if (wheel && over(pane.dockX(), Workbench::top + 36, pane.dockW(), pane.viewH() - 36)) scroll -= wheel * 54;
    scroll = std::clamp(scroll, 0, limit);
    if (limit > 0) {
      float h = pane.viewH() - 36.f, thumb = std::max(18.f, h * h / (h + limit));
      rect(pane.w - 4, Workbench::top + 36 + (h - thumb) * scroll / limit, 3, thumb, ACCENT.r, ACCENT.g, ACCENT.b, 0.8f);
    }
  }

  void editorFooter(const Workbench& pane, const char* timing, const char* help) {
    rect(0, pane.h - Workbench::bottom, pane.w, Workbench::bottom, GLASS.r, GLASS.g, GLASS.b);
    rect(0, pane.h - Workbench::bottom, pane.w, 1, LINE.r, LINE.g, LINE.b);
    text(12, pane.h - 24, timing, ACCENT.r, ACCENT.g, ACCENT.b);
    if (textW(timing) + textW(help) + 38 < pane.w)
      text((float)pane.w - textW(help) - 12, pane.h - 24, help, SOFT.r, SOFT.g, SOFT.b);
    if (over(0, pane.h - Workbench::bottom, pane.w, Workbench::bottom)) wantsMouse = true;
  }

  // ---- panel layout widgets
  void panel(int x, int y, int w, int h) {
    glass((float)x, (float)y, (float)w, (float)h);
    if (over((float)x, (float)y, (float)w, (float)h)) wantsMouse = true;
    panelX = x;
    cx = x + 10;
    cy = y + 8;
    cw = w - 20;
  }

  void label(const char* s, float r = SOFT.r, float gg = SOFT.g, float b = SOFT.b) {
    text((float)cx, (float)cy, s, r, gg, b);
    cy += lineH + 2;
  }

  void labelf(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    label(buf);
  }

  bool header(const char* s, bool& open) {
    uintptr_t id = (uintptr_t)&open;
    bool h = over((float)cx - 10, (float)cy, (float)cw + 20, (float)lineH + 6);
    if (h) rect((float)cx - 10, (float)cy, (float)cw + 20, (float)lineH + 6, ACCENT.r, ACCENT.g, ACCENT.b, 0.08f);
    rect((float)cx, (float)cy + lineH + 6, (float)cw, 1, LINE.r, LINE.g, LINE.b, 0.8f);
    text((float)cx, (float)cy + 3, open ? "-" : "+", ACCENT.r, ACCENT.g, ACCENT.b);
    text((float)cx + 14, (float)cy + 3, s, WHITE.r, WHITE.g, WHITE.b);
    if (h && mPressed) {
      open = !open;
      active = id;
    }
    cy += lineH + 10;
    return open;
  }

  // primary: the one to press, or the one that is chosen. A sign and more height are for the main menu
  bool button(const char* s, bool primary = true, int w = 0, int tall = 0, int pic = -1) {
    const float size = tall ? 1.1f : 1.f;
    const int tw = textW(s, size), full = tw + (pic >= 0 ? 42 : 0);
    int bw = w ? w : full + 20, bh = tall ? tall : lineH + 6;
    uintptr_t id = (uintptr_t)s ^ (uintptr_t)cy;
    bool h = over((float)cx, (float)cy, (float)bw, (float)bh), clicked = false;
    if (h && mPressed) active = id;
    if (h && mReleased && active == id) clicked = true;
    const float down = h && mDown && active == id ? 0.10f : 0.f, x = (float)cx + std::max(4, (bw - full) / 2), y = (float)cy;
    round((float)cx, y, (float)bw, (float)bh,
          primary ? Col{ ACCENT.r * 0.20f, ACCENT.g * 0.24f, ACCENT.b * 0.28f } : Col{ 0.07f, 0.10f, 0.14f }, 0.85f);
    if (h) round((float)cx, y, (float)bw, (float)bh, ACCENT, 0.12f + down);
    edge((float)cx, y, (float)bw, (float)bh, primary || h ? ACCENT : LINE, primary ? h ? 1.f : 0.80f : h ? 0.75f : 1.f);
    if (pic >= 0) sign((Icon)pic, x, y + (bh - 28) / 2, WHITE);
    text(x + full - tw, y + (bh - (tall ? high[SUB] : lineH - 3)) / 2, s, primary || h ? WHITE.r : 0.80f,
         primary || h ? WHITE.g : 0.85f, primary || h ? WHITE.b : 0.90f, 1, size);
    cx += bw + 6;
    return clicked;
  }

  void newline() {
    cx = cx0();
    cy += lineH + 12;
  }

  int cx0() const { return panelX + 10; }

  int panelX = 0;
  // room for the names beside sliders; keyFor: what a slider belongs to when its number is a copy
  int labelW = 130;
  const void* keyFor = nullptr;

  bool sliderD(const char* name, double& v, double a, double b, const char* fmt = "%.2f", uintptr_t key = 0) {
    uintptr_t id = keyFor ? (uintptr_t)keyFor : key ? key : (uintptr_t)&v;
    int lw = labelW, sw = std::max(24, cw - lw - 52), y = cy, x = cx + lw;
    text((float)cx, (float)y, name, SOFT.r, SOFT.g, SOFT.b);
    bool h = over((float)x, (float)y, (float)sw, (float)lineH);
    if (h && mPressed) active = id;
    bool changed = false;
    if (active == id && mDown) {
      double t = std::clamp((mx - x) / (double)sw, 0.0, 1.0);
      double nv = a + (b - a) * t;
      if (nv != v) {
        v = nv;
        changed = true;
      }
    }
    const float t = std::clamp(float((v - a) / (b - a)), 0.f, 1.f), my_ = std::floor(y + lineH * 0.5f - 1),
                kx = std::floor(x + sw * t), q[4] = { WHITE.r, WHITE.g, WHITE.b, 1 };
    const bool held = h || active == id;
    rect((float)x, my_ - 1, (float)sw, 3, LINE.r, LINE.g, LINE.b);
    rect((float)x, my_ - 1, sw * t, 3, ACCENT.r, ACCENT.g, ACCENT.b);
    if (held) sign(GLOW, kx - 16, my_ - 16, ACCENT, 1);
    for (int i = 0; i < 4; i++) sheet(disc[0], i & 1 ? kx : kx - 5, i & 2 ? my_ : my_ - 5, i & 1, i & 2, q);
    char buf[64];
    snprintf(buf, sizeof buf, fmt, v);
    text((float)(x + sw + 10), (float)y, buf, WHITE.r, WHITE.g, WHITE.b);
    cy += lineH + 6;
    return changed;
  }

  bool sliderF(const char* name, float& v, float a, float b, const char* fmt = "%.2f") {
    double d = v;
    bool c = sliderD(name, d, a, b, fmt, (uintptr_t)&v);
    v = (float)d;
    return c;
  }

  bool checkbox(const char* name, bool& v) {
    bool h = over((float)cx, (float)cy, (float)cw, (float)lineH), clicked = false;
    if (h && mPressed) {
      v = !v;
      clicked = true;
    }
    const float by = (float)cy + 1;
    round((float)cx, by, 16, 16, v ? ACCENT : Col{ 0.07f, 0.10f, 0.14f }, v ? 1.f : 0.85f);
    edge((float)cx, by, 16, 16, v || h ? ACCENT : LINE);
    if (v) sign(TICK, (float)cx + 1, by + 1, GLASS);
    text((float)cx + 24, (float)cy, name, h ? WHITE.r : 0.84f, h ? WHITE.g : 0.88f, h ? WHITE.b : 0.92f);
    cy += lineH + 4;
    return clicked;
  }

  // cycles through options on click
  bool choice(const char* name, int& v, const std::vector<std::string>& opts) {
    int lw = labelW;
    text((float)cx, (float)cy, name, SOFT.r, SOFT.g, SOFT.b);
    int x = cx + lw, bw = cw - lw;
    bool h = over((float)x, (float)cy - 2, (float)bw, (float)lineH + 4), ch = false;
    round((float)x, (float)cy - 2, (float)bw, (float)lineH + 4, { 0.07f, 0.10f, 0.14f }, 0.85f);
    edge((float)x, (float)cy - 2, (float)bw, (float)lineH + 4, h ? ACCENT : LINE);
    const bool left = h && mx <= x + bw / 2, right = h && !left;
    text((float)x + 8, (float)cy, "<", left ? ACCENT.r : SOFT.r, left ? ACCENT.g : SOFT.g, left ? ACCENT.b : SOFT.b);
    text((float)x + bw - 16, (float)cy, ">", right ? ACCENT.r : SOFT.r, right ? ACCENT.g : SOFT.g, right ? ACCENT.b : SOFT.b);
    text((float)x + (bw - textW(opts[v].c_str())) / 2, (float)cy, opts[v].c_str(), WHITE.r, WHITE.g, WHITE.b);
    if (h && mPressed) {
      v = (v + (mx > x + bw / 2 ? 1 : (int)opts.size() - 1)) % (int)opts.size();
      ch = true;
    }
    cy += lineH + 8;
    return ch;
  }

  // a box that opens into a list under itself and pushes what follows down. True when one was picked
  bool dropdown(const char* name, int& v, const std::vector<std::string>& opts, bool& open) {
    text((float)cx, (float)cy, name, SOFT.r, SOFT.g, SOFT.b);
    const float x = float(cx + labelW), w = float(cw - labelW), h = float(lineH + 4);
    const bool on = over(x, cy - 2.f, w, h);
    bool picked = false;
    round(x, cy - 2.f, w, h, { 0.07f, 0.10f, 0.14f }, 0.85f);
    edge(x, cy - 2.f, w, h, on || open ? ACCENT : LINE);
    text(x + 8, (float)cy, opts[std::clamp(v, 0, (int)opts.size() - 1)].c_str(), WHITE.r, WHITE.g, WHITE.b);
    text(x + w - 16, (float)cy, open ? "-" : "+", ACCENT.r, ACCENT.g, ACCENT.b);
    const bool press = mPressed;
    if (on && press) open = !open;
    cy += lineH + 5;
    if (!open || on && press) {
      cy += 3;
      return false;
    }
    round(x, cy - 2.f, w, h * opts.size(), { 0.05f, 0.075f, 0.105f }, 0.95f);
    for (int i = 0; i < (int)opts.size(); i++) {
      const float y = cy - 2.f;
      const bool here = over(x, y, w, h);
      if (here) rect(x + 1, y, w - 2, h, ACCENT.r, ACCENT.g, ACCENT.b, 0.22f);
      const Col c = i == v ? ACCENT : here ? WHITE : SOFT;
      text(x + 8, (float)cy, opts[i].c_str(), c.r, c.g, c.b);
      if (here && press) {
        v = i;
        picked = true;
      }
      cy += lineH + 4;
    }
    edge(x, cy - 2.f - h * opts.size(), w, h * opts.size(), LINE);
    if (press) open = false;
    cy += 4;
    return picked;
  }
};
