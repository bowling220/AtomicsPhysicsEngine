// AtomicsVoxelEngine native — the in-house modeller. A model is a small text file (assets/models/*.mdl) that an
// agent or a person writes; this file parses it and builds triangles (metres, Y up, base at y = 0, centred in x/z)
// with one engine material per triangle. props.h appends the result to the prop catalogue, so a model spawns,
// voxelizes, simulates and explodes like every other prop. The language is described in docs/MODELLER.md.
//
//   model "chair"                     category furniture     flags thin
//   param seatH 0.45 0.3 0.7          (name default min max: a slider in the editor's Modeller panel)
//   mat oak
//   box 0.44 0.035 0.42 round 0.006 at 0 seatH 0
//   repeat i 4 { cylinder 0.018 seatH at (i%2*2-1)*0.19 0 (floor(i/2)*2-1)*0.18 }
#pragma once
#include "mathx.h"
#include "materials.h"
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <algorithm>

namespace mdl {

struct Param { std::string name; double def = 0, mn = 0, mx = 1, value = 0; };
struct Model {
  std::string name, cat = "models", err;   // err: "line N: message" (empty when it built)
  int flags = 0;                           // 1 explosive, 2 thin
  bool keepOrigin = false;                 // "origin keep": coordinates are used as written (scenery placed in world metres)
  std::vector<Param> params;
  std::vector<float> pos;                  // 9 floats per triangle
  std::vector<uint8_t> mat;                // engine material id per triangle
  size_t tris() const { return mat.size(); }
};

inline uint8_t matId(const std::string& n) { auto& M = MATS(); for (size_t i = 1; i < M.size(); i++) if (M[i].name == n) return (uint8_t)i; return 0; }

// ---------------------------------------------------------------- 4x4 affine transform
struct Xf {
  double m[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };   // rows: x' = m0 x + m1 y + m2 z + m3 ...
  V3 apply(V3 p) const { return v3(m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]); }
  Xf operator*(const Xf& b) const {   // this after b
    Xf r; for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) r.m[i * 4 + j] = m[i * 4] * b.m[j] + m[i * 4 + 1] * b.m[4 + j] + m[i * 4 + 2] * b.m[8 + j];
      r.m[i * 4 + 3] = m[i * 4] * b.m[3] + m[i * 4 + 1] * b.m[7] + m[i * 4 + 2] * b.m[11] + m[i * 4 + 3]; }
    return r; }
  double det() const { return m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]); }
  static Xf T(double x, double y, double z) { Xf r; r.m[3] = x; r.m[7] = y; r.m[11] = z; return r; }
  static Xf S(double x, double y, double z) { Xf r; r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }
  static Xf R(int axis, double deg) { double a = deg * 3.14159265358979 / 180, c = std::cos(a), s = std::sin(a); Xf r;
    if (axis == 0) { r.m[5] = c; r.m[6] = -s; r.m[9] = s; r.m[10] = c; } else if (axis == 1) { r.m[0] = c; r.m[2] = s; r.m[8] = -s; r.m[10] = c; } else { r.m[0] = c; r.m[1] = -s; r.m[4] = s; r.m[5] = c; }
    return r; }
};

// ---------------------------------------------------------------- mesh building (local primitive space)
struct Mesh {
  std::vector<V3> t;   // 3 per triangle
  void tri(V3 a, V3 b, V3 c) { t.push_back(a); t.push_back(b); t.push_back(c); }
  void quad(V3 a, V3 b, V3 c, V3 d) { tri(a, b, c); tri(a, c, d); }
  void quadOut(V3 a, V3 b, V3 c, V3 d, V3 out) { if (dot(cross(b - a, c - a) + cross(c - a, d - a), out) < 0) quad(a, d, c, b); else quad(a, b, c, d); }
  void polyOut(const std::vector<V3>& p, V3 out) {   // fan (convex polygon) facing `out`
    if (p.size() < 3) return; V3 n{}; for (size_t i = 1; i + 1 < p.size(); i++) n = n + cross(p[i] - p[0], p[i + 1] - p[0]);
    bool flip = dot(n, out) < 0; for (size_t i = 1; i + 1 < p.size(); i++) { if (flip) tri(p[0], p[i + 1], p[i]); else tri(p[0], p[i], p[i + 1]); } }
};
static const double PI = 3.14159265358979;

// box w x h x d centred on the origin, edges rounded with radius r (r = half the smallest side makes a capsule/sphere)
inline void box(Mesh& M, double w, double h, double d, double r, int seg) {
  double hx = w / 2, hy = h / 2, hz = d / 2; r = std::clamp(r, 0.0, std::min({ hx, hy, hz }));
  auto coords = [&](double hh) {   // flat face from -hh to hh with `seg` arc steps inside each rounded band
    std::vector<double> c;
    if (r <= 1e-9) { c = { -hh, hh }; return c; }
    for (int k = 0; k <= seg; k++) c.push_back(-hh + r * (1 - std::cos(PI / 2 * k / seg)));
    if (hh - r > -hh + r + 1e-9) c.push_back(hh - r);
    for (int k = seg - 1; k >= 0; k--) c.push_back(hh - r * (1 - std::cos(PI / 2 * k / seg)));
    return c; };
  double H[3] = { hx, hy, hz };
  auto proj = [&](V3 p) { if (r <= 1e-9) return p; V3 q = v3(std::clamp(p.x, -hx + r, hx - r), std::clamp(p.y, -hy + r, hy - r), std::clamp(p.z, -hz + r, hz - r));
    V3 dd = p - q; double l = len(dd); return l > 1e-12 ? q + dd * (r / l) : p; };
  // face (axis n, sign s): u, v chosen so u x v = +n
  static const int UV[3][2] = { { 1, 2 }, { 2, 0 }, { 0, 1 } };
  for (int n = 0; n < 3; n++) for (int s = -1; s <= 1; s += 2) {
    int u = UV[n][0], v = UV[n][1]; if (s < 0) std::swap(u, v);
    auto cu = coords(H[u]), cv = coords(H[v]);
    auto P = [&](double a, double b) { double c[3]; c[n] = s * H[n]; c[u] = a; c[v] = b; return proj(v3(c[0], c[1], c[2])); };
    for (size_t i = 0; i + 1 < cu.size(); i++) for (size_t j = 0; j + 1 < cv.size(); j++)
      M.quad(P(cu[i], cv[j]), P(cu[i + 1], cv[j]), P(cu[i + 1], cv[j + 1]), P(cu[i], cv[j + 1]));
  }
}
// revolve a profile of (r, y) points around the Y axis; profile runs bottom -> outside -> top. a0..a1 in degrees
inline void lathe(Mesh& M, const std::vector<std::pair<double, double>>& pr, int seg, double a0 = 0, double a1 = 360) {
  bool full = std::fabs(a1 - a0 - 360) < 1e-6; int n = full ? seg : seg + 1;
  std::vector<std::vector<V3>> ring(pr.size());
  for (size_t i = 0; i < pr.size(); i++) for (int k = 0; k < n; k++) { double a = (a0 + (a1 - a0) * k / seg) * PI / 180; ring[i].push_back(v3(pr[i].first * std::cos(a), pr[i].second, pr[i].first * std::sin(a))); }
  for (size_t i = 0; i + 1 < pr.size(); i++) for (int k = 0; k < seg; k++) {
    int k1 = full ? (k + 1) % seg : k + 1;
    M.quad(ring[i][k], ring[i + 1][k], ring[i + 1][k1], ring[i][k1]);
  }
  if (!full) {   // end caps of a partial revolve
    std::vector<V3> c0, c1; for (size_t i = 0; i < pr.size(); i++) { c0.push_back(ring[i][0]); c1.push_back(ring[i][n - 1]); }
    double A0 = a0 * PI / 180, A1 = a1 * PI / 180;
    M.polyOut(c0, v3(std::sin(A0), 0, -std::cos(A0))); M.polyOut(c1, v3(-std::sin(A1), 0, std::cos(A1)));
  }
}
inline void tube(Mesh& M, const std::vector<V3>& pts, double r, int seg) {
  if (pts.size() < 2) return;
  std::vector<std::vector<V3>> rings; V3 up = v3(0, 1, 0);
  for (size_t i = 0; i < pts.size(); i++) {
    V3 d = pts[std::min(i + 1, pts.size() - 1)] - pts[i > 0 ? i - 1 : 0]; d = d * (1 / std::max(len(d), 1e-12));
    if (i == 0 && std::fabs(dot(d, up)) > 0.95) up = v3(1, 0, 0);
    V3 u = up - d * dot(up, d); u = u * (1 / std::max(len(u), 1e-12)); V3 w = cross(d, u); up = u;
    std::vector<V3> rg; for (int k = 0; k < seg; k++) { double a = 2 * PI * k / seg; rg.push_back(pts[i] + (u * std::cos(a) + w * std::sin(a)) * r); } rings.push_back(rg);
  }
  for (size_t i = 0; i + 1 < rings.size(); i++) { V3 c = (pts[i] + pts[i + 1]) * 0.5;
    for (int k = 0; k < seg; k++) { int k1 = (k + 1) % seg; V3 m = (rings[i][k] + rings[i + 1][k1]) * 0.5; M.quadOut(rings[i][k], rings[i][k1], rings[i + 1][k1], rings[i + 1][k], m - c); } }
  M.polyOut(rings.front(), pts[0] - pts[1]); M.polyOut(rings.back(), pts.back() - pts[pts.size() - 2]);
}
inline void prism(Mesh& M, const std::vector<std::pair<double, double>>& poly, double h) {   // convex (x, z) polygon, y 0..h
  std::vector<V3> b, t; V3 c{}; for (auto& p : poly) { b.push_back(v3(p.first, 0, p.second)); t.push_back(v3(p.first, h, p.second)); c = c + b.back(); }
  c = c * (1.0 / poly.size()); M.polyOut(b, v3(0, -1, 0)); M.polyOut(t, v3(0, 1, 0));
  for (size_t i = 0; i < poly.size(); i++) { size_t j = (i + 1) % poly.size(); M.quadOut(b[i], b[j], t[j], t[i], (b[i] + b[j]) * 0.5 - c); }
}

// ---------------------------------------------------------------- tokens and expressions
struct Tok { enum K { WORD, COMMA, COLON, LB, RB } k; std::string s; };
inline bool tokenize(const std::string& line, std::vector<Tok>& out, std::string& err) {
  size_t i = 0, n = line.size(); out.clear();
  while (i < n) {
    char c = line[i];
    if (c == '#') break;
    if (isspace((unsigned char)c)) { i++; continue; }
    if (c == ',') { out.push_back({ Tok::COMMA, "," }); i++; continue; }
    if (c == ':') { out.push_back({ Tok::COLON, ":" }); i++; continue; }
    if (c == '{') { out.push_back({ Tok::LB, "{" }); i++; continue; }
    if (c == '}') { out.push_back({ Tok::RB, "}" }); i++; continue; }
    if (c == '"') { size_t j = line.find('"', i + 1); if (j == std::string::npos) { err = "unclosed quote"; return false; } out.push_back({ Tok::WORD, line.substr(i + 1, j - i - 1) }); i = j + 1; continue; }
    std::string w; int depth = 0;   // a word or expression; spaces allowed inside parentheses
    while (i < n) { c = line[i]; if (c == '(') depth++; else if (c == ')') depth--;
      if (depth <= 0 && (isspace((unsigned char)c) || c == ',' || c == ':' || c == '{' || c == '}' || c == '#')) break; w += c; i++; }
    if (depth > 0) { err = "unclosed ("; return false; }
    out.push_back({ Tok::WORD, w });
  }
  return true;
}
struct Expr {   // recursive descent: + - * / % ^, unary -, ( ), functions, variables
  const std::string& s; size_t p = 0; const std::map<std::string, double>& vars; std::string err;
  Expr(const std::string& s_, const std::map<std::string, double>& v) : s(s_), vars(v) {}
  void ws() { while (p < s.size() && isspace((unsigned char)s[p])) p++; }
  double prim() {
    ws(); if (p >= s.size()) { err = "expression ends early"; return 0; }
    char c = s[p];
    if (c == '(') { p++; double v = add(); ws(); if (p < s.size() && s[p] == ')') p++; else err = "missing )"; return v; }
    if (c == '-') { p++; return -pow_(); }
    if (c == '+') { p++; return pow_(); }
    if (isdigit((unsigned char)c) || c == '.') { char* e; double v = strtod(s.c_str() + p, &e); p = e - s.c_str(); return v; }
    if (isalpha((unsigned char)c) || c == '_') {
      size_t q = p; while (p < s.size() && (isalnum((unsigned char)s[p]) || s[p] == '_')) p++;
      std::string id = s.substr(q, p - q); ws();
      if (p < s.size() && s[p] == '(') {
        p++; std::vector<double> a; ws();
        if (p < s.size() && s[p] == ')') p++;
        else for (;;) { a.push_back(add()); ws(); if (p < s.size() && s[p] == ',') { p++; continue; } if (p < s.size() && s[p] == ')') { p++; break; } err = "bad call to " + id; return 0; }
        auto need = [&](size_t k) { if (a.size() != k) { err = id + "() takes " + std::to_string(k) + " argument(s)"; return false; } return true; };
        const double D = PI / 180;
        if (id == "sin" && need(1)) return std::sin(a[0] * D); if (id == "cos" && need(1)) return std::cos(a[0] * D); if (id == "tan" && need(1)) return std::tan(a[0] * D);
        if (id == "asin" && need(1)) return std::asin(a[0]) / D; if (id == "acos" && need(1)) return std::acos(a[0]) / D; if (id == "atan2" && need(2)) return std::atan2(a[0], a[1]) / D;
        if (id == "sqrt" && need(1)) return std::sqrt(a[0]); if (id == "abs" && need(1)) return std::fabs(a[0]); if (id == "floor" && need(1)) return std::floor(a[0]);
        if (id == "round" && need(1)) return std::round(a[0]); if (id == "min" && need(2)) return std::min(a[0], a[1]); if (id == "max" && need(2)) return std::max(a[0], a[1]);
        if (id == "clamp" && need(3)) return std::clamp(a[0], a[1], a[2]); if (id == "lerp" && need(3)) return a[0] + (a[1] - a[0]) * a[2];
        if (id == "rand" && need(1)) { double x = std::sin(a[0] * 12.9898 + 78.233) * 43758.5453; return x - std::floor(x); }   // 0..1, repeatable
        if (err.empty()) err = "unknown function " + id + "()"; return 0;
      }
      if (id == "pi") return PI;
      auto it = vars.find(id); if (it == vars.end()) { err = "unknown name '" + id + "'"; return 0; } return it->second;
    }
    err = std::string("unexpected '") + c + "'"; return 0;
  }
  double pow_() { double v = prim(); ws(); if (p < s.size() && s[p] == '^') { p++; v = std::pow(v, pow_()); } return v; }
  double mul() { double v = pow_(); for (;;) { ws(); if (p >= s.size()) return v; char c = s[p];
    if (c == '*') { p++; v *= pow_(); } else if (c == '/') { p++; double d = pow_(); v = d != 0 ? v / d : 0; } else if (c == '%') { p++; double d = pow_(); v = d != 0 ? std::fmod(v, d) : 0; } else return v; } }
  double add() { double v = mul(); for (;;) { ws(); if (p >= s.size()) return v; char c = s[p]; if (c == '+') { p++; v += mul(); } else if (c == '-') { p++; v -= mul(); } else return v; } }
};

// ---------------------------------------------------------------- the interpreter
struct Builder {
  Model& m; std::vector<std::string> lines; std::map<std::string, double> vars; std::string err; int errLine = 0;
  const std::map<std::string, double>* overrides;
  Builder(Model& mm, const std::string& text, const std::map<std::string, double>* ov) : m(mm), overrides(ov) {
    size_t a = 0; while (a <= text.size()) { size_t b = text.find('\n', a); if (b == std::string::npos) b = text.size(); std::string l = text.substr(a, b - a); if (!l.empty() && l.back() == '\r') l.pop_back(); lines.push_back(l); a = b + 1; } }
  bool fail(int line, const std::string& e) { if (err.empty()) { err = e; errLine = line + 1; } return false; }
  bool num(int line, const std::string& s, double& v) { Expr e(s, vars); v = e.add(); e.ws(); if (e.err.empty() && e.p < s.size()) e.err = "junk after expression '" + s + "'"; if (!e.err.empty()) return fail(line, e.err); return true; }

  // block = range of lines; a '{' at a line end opens a block that ends at the matching '}' line
  int blockEnd(int open) {   // open: line whose last token is '{'; returns the line holding the matching '}'
    int depth = 0;
    for (int i = open; i < (int)lines.size(); i++) { std::vector<Tok> t; std::string e; if (!tokenize(lines[i], t, e)) continue;
      for (auto& k : t) { if (k.k == Tok::LB) depth++; else if (k.k == Tok::RB) { depth--; if (depth == 0) return i; } } }
    return -1;
  }
  // modifiers: at x y z | rot x y z | scale s | scale x y z | mat name ; returns index of the first unused token
  bool mods(int line, const std::vector<Tok>& t, size_t i, Xf& X, uint8_t& mat, size_t& end) {
    while (i < t.size() && t[i].k == Tok::WORD) {
      const std::string& w = t[i].s; double a, b, c;
      if (w == "at") { if (i + 3 >= t.size()) return fail(line, "at needs x y z");
        if (!num(line, t[i + 1].s, a) || !num(line, t[i + 2].s, b) || !num(line, t[i + 3].s, c)) return false; X = Xf::T(a, b, c) * X; i += 4; }
      else if (w == "rot") { if (i + 3 >= t.size()) return fail(line, "rot needs x y z (degrees)");
        if (!num(line, t[i + 1].s, a) || !num(line, t[i + 2].s, b) || !num(line, t[i + 3].s, c)) return false; X = Xf::R(2, c) * Xf::R(1, b) * Xf::R(0, a) * X; i += 4; }
      else if (w == "scale") { if (i + 1 >= t.size()) return fail(line, "scale needs 1 or 3 numbers");
        if (!num(line, t[i + 1].s, a)) return false; b = c = a; i += 2;
        if (i + 1 < t.size() && t[i].k == Tok::WORD && t[i + 1].k == Tok::WORD && !isMod(t[i].s) && !isMod(t[i + 1].s)) { if (!num(line, t[i].s, b) || !num(line, t[i + 1].s, c)) return false; i += 2; }
        X = Xf::S(a, b, c) * X; }
      else if (w == "mat") { if (i + 1 >= t.size()) return fail(line, "mat needs a material name");
        uint8_t id = 0; size_t used = 0;   // names may have spaces: try the longest run of words first
        for (size_t k = std::min<size_t>(3, t.size() - 1 - i); k >= 1 && !id; k--) { std::string n; bool ok = true; for (size_t j = 1; j <= k; j++) { if (t[i + j].k != Tok::WORD) { ok = false; break; } n += (j > 1 ? " " : "") + t[i + j].s; } if (ok && (id = matId(n))) used = k; }
        if (!id) return fail(line, "unknown material '" + t[i + 1].s + "' (see the list in docs/MODELLER.md)"); mat = id; i += 1 + used; }
      else break;
    }
    end = i; return true;
  }
  static bool isMod(const std::string& w) { return w == "at" || w == "rot" || w == "scale" || w == "mat" || w == "seg" || w == "round" || w == "arc"; }
  void emit(const Mesh& M, const Xf& X, uint8_t mat) {
    bool flip = X.det() < 0;
    for (size_t i = 0; i + 2 < M.t.size(); i += 3) {
      V3 a = X.apply(M.t[i]), b = X.apply(M.t[i + 1]), c = X.apply(M.t[i + 2]); if (flip) std::swap(b, c);
      for (V3 p : { a, b, c }) { m.pos.push_back((float)p.x); m.pos.push_back((float)p.y); m.pos.push_back((float)p.z); }
      m.mat.push_back(mat);
    }
  }
  // numbers before the first modifier / colon
  bool args(int line, const std::vector<Tok>& t, size_t& i, std::vector<double>& out, size_t mn, size_t mx, const char* what) {
    while (i < t.size() && t[i].k == Tok::WORD && !isMod(t[i].s)) { double v; if (!num(line, t[i].s, v)) return false; out.push_back(v); i++; }
    if (out.size() < mn || out.size() > mx) return fail(line, std::string(what) + " takes " + std::to_string(mn) + (mx != mn ? "-" + std::to_string(mx) : "") + " numbers, got " + std::to_string(out.size()));
    return true;
  }
  // shape options that come before ':' or the modifiers: seg N, round R, arc A0 A1
  bool opts(int line, const std::vector<Tok>& t, size_t& i, int& seg, double& round, double& a0, double& a1) {
    while (i < t.size() && t[i].k == Tok::WORD) {
      double v;
      if (t[i].s == "seg" && i + 1 < t.size()) { if (!num(line, t[i + 1].s, v)) return false; seg = std::clamp((int)v, 3, 256); i += 2; }
      else if (t[i].s == "round" && i + 1 < t.size()) { if (!num(line, t[i + 1].s, round)) return false; i += 2; }
      else if (t[i].s == "arc" && i + 2 < t.size()) { if (!num(line, t[i + 1].s, a0) || !num(line, t[i + 2].s, a1)) return false; i += 3; }
      else break;
    }
    return true;
  }
  // point list after ':' — groups separated by ',', each group of `dim` numbers
  bool points(int line, const std::vector<Tok>& t, size_t& i, int dim, std::vector<std::vector<double>>& out) {
    if (i >= t.size() || t[i].k != Tok::COLON) return fail(line, "expected ':' and a point list");
    i++; std::vector<double> cur;
    while (i < t.size()) {
      if (t[i].k == Tok::COMMA) { if ((int)cur.size() != dim) return fail(line, "each point needs " + std::to_string(dim) + " numbers"); out.push_back(cur); cur.clear(); i++; continue; }
      if (t[i].k != Tok::WORD || isMod(t[i].s)) break;
      double v; if (!num(line, t[i].s, v)) return false; cur.push_back(v); i++;
    }
    if (!cur.empty()) { if ((int)cur.size() != dim) return fail(line, "each point needs " + std::to_string(dim) + " numbers"); out.push_back(cur); }
    return true;
  }

  bool run(int a, int b, const Xf& X, uint8_t mat) {   // lines [a, b)
    for (int L = a; L < b; L++) {
      std::vector<Tok> t; std::string e; if (!tokenize(lines[L], t, e)) return fail(L, e);
      if (t.empty()) continue;
      if (t[0].k == Tok::RB) continue;
      if (t[0].k != Tok::WORD) return fail(L, "a line starts with a command word");
      const std::string& c = t[0].s; size_t i = 1;
      bool opens = t.back().k == Tok::LB;
      int close = opens ? blockEnd(L) : -1; if (opens && close < 0) return fail(L, "'{' without a matching '}'");
      if (c == "model") { if (t.size() < 2) return fail(L, "model needs a name"); m.name = t[1].s; continue; }
      if (c == "origin") { if (t.size() < 2 || t[1].s != "keep") return fail(L, "origin keep"); m.keepOrigin = true; continue; }
      if (c == "category") { if (t.size() < 2) return fail(L, "category needs a name"); m.cat = t[1].s; continue; }
      if (c == "flags") { for (size_t k = 1; k < t.size(); k++) { if (t[k].s == "thin") m.flags |= 2; else if (t[k].s == "explosive") m.flags |= 1; else return fail(L, "flags are: thin explosive"); } continue; }
      if (c == "param") {
        if (t.size() != 5) return fail(L, "param NAME DEFAULT MIN MAX");
        Param p; p.name = t[1].s; if (!num(L, t[2].s, p.def) || !num(L, t[3].s, p.mn) || !num(L, t[4].s, p.mx)) return false;
        p.value = p.def; if (overrides) { auto it = overrides->find(p.name); if (it != overrides->end()) p.value = it->second; }
        vars[p.name] = p.value; m.params.push_back(p); continue; }
      if (c == "let") { if (t.size() < 4 || t[2].s != "=") return fail(L, "let NAME = EXPR");
        std::string ex; for (size_t k = 3; k < t.size(); k++) ex += t[k].s + " ";
        double v; if (!num(L, ex, v)) return false; vars[t[1].s] = v; continue; }
      if (c == "mat") { std::string n; for (size_t k = 1; k < t.size(); k++) n += (k > 1 ? " " : "") + t[k].s;
        uint8_t id = matId(n); if (!id) return fail(L, "unknown material '" + n + "' (see the list in docs/MODELLER.md)"); mat = id; continue; }
      if (c == "group" || c == "repeat" || c == "mirror") {
        if (!opens) return fail(L, c + " needs a { block } (the '{' at the end of the line)");
        if (c == "group") { Xf G; uint8_t gm = mat; size_t end; if (!mods(L, t, 1, G, gm, end)) return false; if (!run(L + 1, close, X * G, gm)) return false; }
        else if (c == "repeat") {
          if (t.size() < 4) return fail(L, "repeat VAR COUNT [modifiers] {");
          std::string var = t[1].s; double n; if (!num(L, t[2].s, n)) return false;
          if (n > 4096) return fail(L, "repeat count over 4096");
          double saved = vars.count(var) ? vars[var] : 0; bool had = vars.count(var) > 0;
          for (int k = 0; k < (int)n; k++) { vars[var] = k; Xf G; uint8_t gm = mat; size_t end; if (!mods(L, t, 3, G, gm, end)) return false; if (!run(L + 1, close, X * G, gm)) return false; }
          if (had) vars[var] = saved; else vars.erase(var);
        } else {
          if (t.size() < 3) return fail(L, "mirror x|y|z [more axes] {");
          if (!run(L + 1, close, X, mat)) return false;   // the original
          double s[3] = { 1, 1, 1 }; for (size_t k = 1; k + 1 < t.size(); k++) { if (t[k].s == "x") s[0] = -1; else if (t[k].s == "y") s[1] = -1; else if (t[k].s == "z") s[2] = -1; else return fail(L, "mirror axes are x y z"); }
          if (!run(L + 1, close, X * Xf::S(s[0], s[1], s[2]), mat)) return false;
        }
        L = close; continue;
      }
      if (opens) return fail(L, "only group, repeat and mirror open a block");
      // shapes
      Mesh M; std::vector<double> A; int seg = 24; double round = 0, a0 = 0, a1 = 360;
      if (c == "box") { if (!args(L, t, i, A, 3, 3, "box W H D")) return false; seg = 3; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        box(M, A[0], A[1], A[2], round, std::clamp(seg, 1, 16)); }
      else if (c == "sphere") { if (!args(L, t, i, A, 1, 1, "sphere R")) return false; seg = 8; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        box(M, 2 * A[0], 2 * A[0], 2 * A[0], A[0], std::clamp(seg, 2, 32)); }
      else if (c == "cylinder") { if (!args(L, t, i, A, 2, 3, "cylinder R H [R_TOP]")) return false; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        double r2 = A.size() > 2 ? A[2] : A[0]; lathe(M, { { 0, 0 }, { A[0], 0 }, { r2, A[1] }, { 0, A[1] } }, seg, a0, a1); }
      else if (c == "torus") { if (!args(L, t, i, A, 2, 2, "torus R r")) return false; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        int s2 = std::max(6, seg / 3); std::vector<std::pair<double, double>> pr;
        for (int k = 0; k <= s2; k++) { double f = 2 * PI * k / s2; pr.push_back({ A[0] + A[1] * std::cos(f), A[1] * std::sin(f) }); }
        lathe(M, pr, seg, a0, a1); }
      else if (c == "lathe" || c == "vessel") {
        double th = 0; if (c == "vessel") { if (!args(L, t, i, A, 1, 1, "vessel WALL")) return false; th = A[0]; }
        seg = 32; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        std::vector<std::vector<double>> P; if (!points(L, t, i, 2, P)) return false; if (P.size() < 2) return fail(L, c + " needs at least 2 points (r y)");
        std::vector<std::pair<double, double>> pr; for (auto& p : P) pr.push_back({ std::max(0.0, p[0]), p[1] });
        if (c == "vessel") {   // open-top hollow: outer profile from the axis at the bottom to the rim, inner wall offset by th
          std::vector<std::pair<double, double>> inner; for (auto& p : pr) inner.push_back({ p.first > 1e-9 ? std::max(p.first - th, 0.0) : 0.0, p.second + th });
          auto rim = pr.back(); pr.push_back({ rim.first - th * 0.5, rim.second + th * 0.3 }); for (auto it = inner.rbegin(); it != inner.rend(); ++it) pr.push_back(*it);
        }
        lathe(M, pr, seg, a0, a1); }
      else if (c == "tube") { if (!args(L, t, i, A, 1, 1, "tube R")) return false; seg = 12; if (!opts(L, t, i, seg, round, a0, a1)) return false;
        std::vector<std::vector<double>> P; if (!points(L, t, i, 3, P)) return false; if (P.size() < 2) return fail(L, "tube needs at least 2 points (x y z)");
        std::vector<V3> pts; for (auto& p : P) pts.push_back(v3(p[0], p[1], p[2])); tube(M, pts, A[0], seg); }
      else if (c == "prism") { if (!args(L, t, i, A, 1, 1, "prism H")) return false;
        std::vector<std::vector<double>> P; if (!points(L, t, i, 2, P)) return false; if (P.size() < 3) return fail(L, "prism needs at least 3 points (x z)");
        std::vector<std::pair<double, double>> pl; for (auto& p : P) pl.push_back({ p[0], p[1] }); prism(M, pl, A[0]); }
      else return fail(L, "unknown command '" + c + "' (commands: model category flags param let mat box sphere cylinder torus lathe vessel tube prism group repeat mirror)");
      Xf G; uint8_t sm = mat; size_t end; if (!mods(L, t, i, G, sm, end)) return false;
      if (end < t.size()) return fail(L, "did not understand '" + t[end].s + "'");
      if (!sm) return fail(L, "no material yet: put 'mat NAME' before the first shape");
      emit(M, X * G, sm);
      if (m.tris() > 400000) return fail(L, "over 400k triangles: lower seg values");
    }
    return true;
  }
};

// parse + build. overrides: slider values by parameter name (from the editor)
inline Model build(const std::string& text, const std::map<std::string, double>* overrides = nullptr) {
  Model m; Builder B(m, text, overrides);
  if (!B.run(0, (int)B.lines.size(), Xf(), 0)) { m.err = "line " + std::to_string(B.errLine) + ": " + B.err; m.pos.clear(); m.mat.clear(); return m; }
  if (m.name.empty()) { m.err = "line 1: the file needs a 'model \"name\"' line"; return m; }
  if (m.mat.empty()) { m.err = "the model has no shapes"; return m; }
  if (m.keepOrigin) return m;
  // base at y = 0, centred in x / z (the same convention as the catalogue)
  float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
  for (size_t i = 0; i < m.pos.size(); i++) { mn[i % 3] = std::min(mn[i % 3], m.pos[i]); mx[i % 3] = std::max(mx[i % 3], m.pos[i]); }
  float off[3] = { -(mn[0] + mx[0]) / 2, -mn[1], -(mn[2] + mx[2]) / 2 };
  for (size_t i = 0; i < m.pos.size(); i++) m.pos[i] += off[i % 3];
  return m;
}
// size of the built model (m) for reports
inline void extent(const Model& m, double e[3]) {
  float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
  for (size_t i = 0; i < m.pos.size(); i++) { mn[i % 3] = std::min(mn[i % 3], m.pos[i]); mx[i % 3] = std::max(mx[i % 3], m.pos[i]); }
  for (int a = 0; a < 3; a++) e[a] = m.pos.empty() ? 0 : mx[a] - mn[a];
}
}
