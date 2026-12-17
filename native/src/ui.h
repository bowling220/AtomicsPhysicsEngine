// AtomicsVoxelEngine native — immediate-mode UI. Font glyphs are rasterised once with GDI into an atlas;
// everything else (panels, buttons, sliders, checkboxes, text) is batched quads in one draw call.
#pragma once
#ifndef UI_NO_GL   // the beach draws the same widgets with Vulkan: it takes the glyphs from raster() and the corners from verts
#include "glload.h"
#else
typedef unsigned GLuint;
#endif
#include <string>
#include <vector>
#include <cstdio>
#include <cstdarg>
#include <algorithm>

struct UI {
  GLuint prog = 0, vao = 0, vbo = 0, fontTex = 0;
  int atlasW = 512, atlasH = 128, lineH = 16, ascent = 12;
  struct Glyph { float u0, v0, u1, v1; int w; } g[96];
  std::vector<float> verts;                      // x, y, u, v, r, g, b, a
  int screenW = 1, screenH = 1;
  struct Workbench {
    static constexpr int top = 46, bottom = 32, rail = 112;
    int w, h;
    int dockW() const { return std::clamp(w / 3, 254, 354); }
    int dockX() const { return w - dockW(); }
    int viewW() const { return std::max(64, dockX() - rail); }
    int viewH() const { return std::max(64, h - top - bottom); }
  };
  bool clipped = false; float clipX0 = 0, clipY0 = 0, clipX1 = 0, clipY1 = 0;
  // input state (fed by the window)
  int mx = 0, my = 0; bool mDown = false, mPressed = false, mReleased = false; int wheel = 0;
  uintptr_t active = 0, hot = 0;
  bool wantsMouse = false;
  // layout
  int cx = 0, cy = 0, cw = 0;

  std::vector<uint8_t> raster(HDC refDC) {
    // glyph atlas with GDI
    HDC dc = CreateCompatibleDC(refDC);
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = atlasW; bi.bmiHeader.biHeight = -atlasH; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr; HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject(dc, bmp);
    HFONT font = CreateFontA(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, "Segoe UI");
    SelectObject(dc, font); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    TEXTMETRICA tm; GetTextMetricsA(dc, &tm); lineH = tm.tmHeight + 2; ascent = tm.tmAscent;
    memset(bits, 0, (size_t)atlasW * atlasH * 4);
    int x = 1, y = 1;
    for (int c = 32; c < 128; c++) {
      char ch = (char)c; SIZE sz; GetTextExtentPoint32A(dc, &ch, 1, &sz);
      if (x + sz.cx + 2 >= atlasW) { x = 1; y += lineH + 1; }
      TextOutA(dc, x, y, &ch, 1);
      g[c - 32] = { (float)x / atlasW, (float)y / atlasH, (float)(x + sz.cx) / atlasW, (float)(y + lineH) / atlasH, (int)sz.cx };
      x += sz.cx + 2;
    }
    GdiFlush();
    std::vector<uint8_t> a((size_t)atlasW * atlasH);
    const uint8_t* p = (const uint8_t*)bits;
    for (size_t i = 0; i < a.size(); i++) a[i] = std::max({ p[i * 4], p[i * 4 + 1], p[i * 4 + 2] });
    a[0] = 255;   // solid texel at (0,0) for untextured quads
    DeleteObject(font); DeleteObject(bmp); DeleteDC(dc); return a;
  }
#ifndef UI_NO_GL
  GLuint cardTex = 0;
  void loadCardStrip(const std::wstring& path) {
    constexpr int W = 1536, H = 384 + 864;   // the card picture of the planet, and under it a 16:9 one for behind the menu
    FILE* f = _wfopen(path.c_str(), L"rb"); if (!f) return;
    std::vector<uint8_t> data(W * H * 3); size_t n = fread(data.data(), 1, data.size(), f); fclose(f);
    if (n != data.size()) return;
    glGenTextures(1, &cardTex); glBindTexture(GL_TEXTURE_2D, cardTex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  // the picture behind the menu, filling the window, cut to its shape
  void backdrop(int W, int H) {
    if (!cardTex) return; const float c[4] = {1,1,1,1}, a = float(W) / std::max(1, H) / (16.f / 9), su = std::min(1.f, a), sv = std::min(1.f, 1 / a), top = 384.f / 1248, k = 1 - top;
    quad(0, 0, (float)W, (float)H, 2.5f - 0.5f * su, top + k * (0.5f - 0.5f * sv), 2.5f + 0.5f * su, top + k * (0.5f + 0.5f * sv), c);
  }
  bool sceneCard(int x, int y, int w, int h, int image, const char* title, const char* desc) {
    const bool hover = over(x, y, w, h); uintptr_t id = 0x1530u + image;
    if (hover && mPressed) active = id;
    bool click = hover && mReleased && active == id;
    rect(x,y,w,h,hover ? 0.34f : 0.15f,hover ? 0.77f : 0.25f,hover ? 0.71f : 0.32f);
    rect(x+1,y+1,w-2,h-2,0.08f,0.14f,0.19f);
    int art = h - 55;
    if (cardTex) {
      (void)image; const float c[4] = {1,1,1,1}, want = float(w-4)/std::max(1, art-2)/4.0f, su = std::min(1.0f, want), sv = std::min(1.0f, 1/want), inset = 0.5f/1536;   // as much of the picture as fits the shape of the card
      const float k = 384.f / 1248;   // the card picture is the top part
      quad(x+2,y+2,x+w-2,y+art,2.5f-0.5f*su+inset,k*(0.5f-0.5f*sv),2.5f+0.5f*su-inset,k*(0.5f+0.5f*sv),c);
    } else rect(x+2,y+2,w-4,art-2,0.11f,0.25f,0.30f);
    text(x+13,y+art+7,title,0.95f,0.98f,1,1,1.12f);
    if(textW(desc)+26<w) text(x+13,y+art+32,desc,0.64f,0.74f,0.81f);
    return click;
  }
  bool init(HDC refDC) {
    std::vector<uint8_t> a = raster(refDC);
    glGenTextures(1, &fontTex); glBindTexture(GL_TEXTURE_2D, fontTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, atlasW, atlasH, 0, GL_RED, GL_UNSIGNED_BYTE, a.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    const char* vs = R"(#version 450
layout(location=0) in vec2 aP; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aC; uniform vec2 uScreen; out vec2 vUV; out vec4 vC;
void main(){ vUV = aUV; vC = aC; gl_Position = vec4(aP.x/uScreen.x*2.0-1.0, 1.0-aP.y/uScreen.y*2.0, 0.0, 1.0); })";
    const char* fs = R"(#version 450
in vec2 vUV; in vec4 vC; uniform sampler2D uTex, uCards; out vec4 o; void main(){ o = vUV.x >= 2.0 ? vec4(texture(uCards, vUV - vec2(2,0)).rgb, 1.0) : vec4(vC.rgb, vC.a*texture(uTex, vUV).r); })";
    std::string err;
    prog = compileProgram(vs, fs, err);
    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 32, nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 32, (void*)8);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 32, (void*)16);
    glBindVertexArray(0);
    return err.empty();
  }
#endif
  void begin(int W, int H) { screenW = W; screenH = H; verts.clear(); hot = 0; wantsMouse = false; clipped = false; }
  void end() {
    if (!mDown) active = 0;
    mPressed = mReleased = false; wheel = 0;
#ifndef UI_NO_GL
    if (verts.empty()) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, screenW, screenH);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog); glUniform2f(glGetUniformLocation(prog, "uScreen"), (float)screenW, (float)screenH);
    glActiveTexture(GL_TEXTURE0 + 1); glBindTexture(GL_TEXTURE_2D, cardTex); glUniform1i(glGetUniformLocation(prog, "uCards"), 1);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fontTex); glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, verts.size() * 4, verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size() / 8);
    glDisable(GL_BLEND); glBindVertexArray(0);
#endif
  }
  void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const float* c) {
    if (clipped) {
      if (x1 <= clipX0 || x0 >= clipX1 || y1 <= clipY0 || y0 >= clipY1 || x1 <= x0 || y1 <= y0) return;
      float a = std::max(x0,clipX0), b = std::max(y0,clipY0), z = std::min(x1,clipX1), w = std::min(y1,clipY1);
      float du = (u1-u0)/(x1-x0), dv = (v1-v0)/(y1-y0);
      u1 -= (x1-z)*du; v1 -= (y1-w)*dv; u0 += (a-x0)*du; v0 += (b-y0)*dv;
      x0=a; y0=b; x1=z; y1=w;
    }
    float q[6][4] = { {x0,y0,u0,v0},{x1,y0,u1,v0},{x1,y1,u1,v1},{x0,y0,u0,v0},{x1,y1,u1,v1},{x0,y1,u0,v1} };
    for (auto& v : q) { verts.insert(verts.end(), v, v + 4); verts.insert(verts.end(), c, c + 4); }
  }
  void rect(float x, float y, float w, float h, float r, float gg, float b, float a = 1) { float c[4] = { r, gg, b, a }; float t = 0.5f / atlasW; quad(x, y, x + w, y + h, t, t, t, t, c); }
  int textW(const char* s) { int w = 0; for (; *s; s++) { int c = (unsigned char)*s; if (c >= 32 && c < 128) w += g[c - 32].w; } return w; }
  void text(float x, float y, const char* s, float r = 0.86f, float gg = 0.89f, float b = 0.93f, float a = 1, float scale = 1) {
    float c[4] = { r, gg, b, a }; const float x0 = x;
    for (; *s; s++) {
      int ch = (unsigned char)*s; if (ch == '\n') { y += lineH * scale; x = x0; continue; } if (ch < 32 || ch >= 128) continue;
      Glyph& G = g[ch - 32]; quad(x, y, x + G.w * scale, y + lineH * scale, G.u0, G.v0, G.u1, G.v1, c); x += G.w * scale;
    }
  }
  void textf(float x, float y, const char* fmt, ...) { char buf[2048]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap); text(x, y, buf); }
  bool over(float x, float y, float w, float h) const { return (!clipped || (mx >= clipX0 && mx < clipX1 && my >= clipY0 && my < clipY1)) && mx >= x && mx < x + w && my >= y && my < y + h; }

  void editorShell(const Workbench& pane, const char* name, const char* detail, int& tab) {
    static const char* const tabs[] = {"Select", "Place", "Sculpt", "World"};
    rect(0,0,pane.w,Workbench::top,0.06f,0.10f,0.15f);
    rect(0,Workbench::top-1,pane.w,1,0.19f,0.36f,0.40f);
    rect(0,Workbench::top,Workbench::rail,pane.viewH(),0.05f,0.09f,0.13f,0.98f);
    text(12,11,name,0.94f,0.98f,1,1,1.18f);
    if (pane.w >= 960) text(248,14,detail,0.55f,0.70f,0.75f);
    for (int i=0;i<4;++i) {
      cx=10; cy=Workbench::top+12+i*38;
      if (button(tabs[i],i==tab,Workbench::rail-20)) { tab=i; active=0; }
    }
    if (over(0,0,pane.w,Workbench::top) || over(0,Workbench::top,Workbench::rail,pane.viewH())) wantsMouse=true;
  }
  void editorDock(const Workbench& pane,const char* title,int scroll) {
    panel(pane.dockX(),Workbench::top,pane.dockW(),pane.viewH());
    rect(pane.dockX(),Workbench::top,1,pane.viewH(),0.19f,0.33f,0.38f);
    text(cx,Workbench::top+11,title,0.40f,0.86f,0.78f,1,1.04f);
    rect(pane.dockX()+10,Workbench::top+32,pane.dockW()-20,1,0.16f,0.27f,0.33f);
    clipped=true; clipX0=pane.dockX()+1.f; clipY0=Workbench::top+36.f; clipX1=pane.w; clipY1=pane.h-Workbench::bottom;
    cy=Workbench::top+41-scroll;
  }
  void editorDockEnd(const Workbench& pane,int& scroll) {
    clipped=false; const int limit=std::max(0,cy+scroll+9-(pane.h-Workbench::bottom));
    if (wheel && over(pane.dockX(),Workbench::top+36,pane.dockW(),pane.viewH()-36)) scroll-=wheel*54;
    scroll=std::clamp(scroll,0,limit);
    if(limit>0){ float h=pane.viewH()-36.f, thumb=std::max(18.f,h*h/(h+limit)); rect(pane.w-4,Workbench::top+36+(h-thumb)*scroll/limit,3,thumb,0.36f,0.65f,0.67f); }
  }
  void editorFooter(const Workbench& pane,const char* timing,const char* help) {
    rect(0,pane.h-Workbench::bottom,pane.w,Workbench::bottom,0.06f,0.10f,0.15f);
    rect(0,pane.h-Workbench::bottom,pane.w,1,0.19f,0.36f,0.40f);
    text(12,pane.h-24,timing,0.69f,0.89f,0.85f);
    if(textW(timing)+textW(help)+38 < pane.w) text((float)pane.w-textW(help)-12,pane.h-24,help,0.65f,0.73f,0.79f);
    if(over(0,pane.h-Workbench::bottom,pane.w,Workbench::bottom)) wantsMouse=true;
  }
  // ---- panel layout widgets
  void panel(int x, int y, int w, int h) { rect((float)x, (float)y, (float)w, (float)h, 0.075f, 0.125f, 0.17f, 0.98f); if (over((float)x, (float)y, (float)w, (float)h)) wantsMouse = true; panelX = x; cx = x + 10; cy = y + 8; cw = w - 20; }
  void label(const char* s, float r = 0.75f, float gg = 0.8f, float b = 0.86f) { text((float)cx, (float)cy, s, r, gg, b); cy += lineH + 2; }
  void labelf(const char* fmt, ...) { char buf[1024]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap); label(buf, 0.62f, 0.7f, 0.78f); }
  bool header(const char* s, bool& open) {
    uintptr_t id = (uintptr_t)&open; bool h = over((float)cx - 10, (float)cy, (float)cw + 20, (float)lineH + 6);
    rect((float)cx - 10, (float)cy, (float)cw + 20, (float)lineH + 6, h ? 0.2f : 0.17f, h ? 0.23f : 0.19f, h ? 0.28f : 0.23f);
    text((float)cx, (float)cy + 3, open ? "v " : "> ", 0.6f, 0.7f, 0.85f); text((float)cx + 14, (float)cy + 3, s, 1, 1, 1);
    if (h && mPressed) { open = !open; active = id; }
    cy += lineH + 10; return open;
  }
  bool button(const char* s, bool primary = true, int w = 0) {
    int bw = w ? w : textW(s) + 20, bh = lineH + 6; uintptr_t id = (uintptr_t)s ^ (uintptr_t)cy;
    bool h = over((float)cx, (float)cy, (float)bw, (float)bh), clicked = false;
    if (h && mPressed) active = id;
    if (h && mReleased && active == id) clicked = true;
    float lift = h ? 0.06f : 0.0f;
    rect((float)cx, (float)cy, (float)bw, (float)bh, (primary ? 0.13f : 0.11f) + lift, (primary ? 0.31f : 0.19f) + lift, (primary ? 0.34f : 0.25f) + lift);
    text((float)cx + 10, (float)cy + 3, s, 1, 1, 1);
    cx += bw + 6; return clicked;
  }
  void newline() { cx = cx0(); cy += lineH + 12; }
  int cx0() const { return panelX + 10; }
  int panelX = 0;
  int labelW = 130; const void* keyFor = nullptr;   // room for the names beside sliders; keyFor: what a slider belongs to when its number is a copy
  bool sliderD(const char* name, double& v, double a, double b, const char* fmt = "%.2f", uintptr_t key = 0) {
    uintptr_t id = keyFor ? (uintptr_t)keyFor : key ? key : (uintptr_t)&v; int lw = labelW, sw = std::max(24, cw - lw - 52), y = cy, x = cx + lw;
    text((float)cx, (float)y, name, 0.75f, 0.8f, 0.86f);
    bool h = over((float)x, (float)y, (float)sw, (float)lineH);
    if (h && mPressed) active = id;
    bool changed = false;
    if (active == id && mDown) { double t = std::clamp((mx - x) / (double)sw, 0.0, 1.0); double nv = a + (b - a) * t; if (nv != v) { v = nv; changed = true; } }
    rect((float)x, (float)y + lineH / 2 - 2, (float)sw, 4, 0.25f, 0.28f, 0.33f);
    float t = float((v - a) / (b - a)); rect((float)x, (float)y + lineH / 2 - 2, sw * t, 4, 0.3f, 0.55f, 0.85f);
    rect(x + sw * t - 4, (float)y + 2, 8, (float)lineH - 4, 0.85f, 0.9f, 1);
    char buf[64]; snprintf(buf, sizeof buf, fmt, v); text((float)(x + sw + 8), (float)y, buf, 0.62f, 0.75f, 0.88f);
    cy += lineH + 6; return changed;
  }
  bool sliderI(const char* name, int& v, int a, int b) { double d = v; bool c = sliderD(name, d, a, b, "%.0f", (uintptr_t)&v); int nv = (int)std::lround(d); if (nv != v) { v = nv; return true; } return c && false; }
  bool sliderF(const char* name, float& v, float a, float b, const char* fmt = "%.2f") { double d = v; bool c = sliderD(name, d, a, b, fmt, (uintptr_t)&v); v = (float)d; return c; }
  bool checkbox(const char* name, bool& v) {
    bool h = over((float)cx, (float)cy, (float)cw, (float)lineH), clicked = false;
    if (h && mPressed) { v = !v; clicked = true; }
    rect((float)cx, (float)cy + 2, 12, 12, 0.25f, 0.28f, 0.33f); if (v) rect((float)cx + 3, (float)cy + 5, 6, 6, 0.4f, 0.7f, 1);
    text((float)cx + 20, (float)cy, name, 0.8f, 0.84f, 0.9f); cy += lineH + 4; return clicked;
  }
  // cycles through options on click
  bool choice(const char* name, int& v, const std::vector<std::string>& opts) {
    int lw = labelW; text((float)cx, (float)cy, name, 0.75f, 0.8f, 0.86f);
    int x = cx + lw, bw = cw - lw; bool h = over((float)x, (float)cy - 2, (float)bw, (float)lineH + 4), ch = false;
    rect((float)x, (float)cy - 2, (float)bw, (float)lineH + 4, h ? 0.22f : 0.18f, h ? 0.25f : 0.2f, h ? 0.3f : 0.24f);
    std::string s = "< " + opts[v] + " >"; text((float)x + 6, (float)cy, s.c_str(), 0.9f, 0.92f, 1);
    if (h && mPressed) { v = (v + (mx > x + bw / 2 ? 1 : (int)opts.size() - 1)) % (int)opts.size(); ch = true; }
    cy += lineH + 8; return ch;
  }
};
