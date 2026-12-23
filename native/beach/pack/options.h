// What a pack lets one choose, its #if lines, and shaders.properties.
#pragma once
#include "files.h"
#include <cctype>
#include <cmath>
#include <functional>
#include <regex>
#include <set>
#include <sstream>

namespace pack {

using Defines = std::map<std::string, std::string>;

inline std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

inline std::vector<std::string> words(const std::string& s) {
  std::istringstream i(s);
  std::vector<std::string> v;
  for (std::string w; i >> w;) v.push_back(w);
  return v;
}

inline bool nameStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

inline bool nameChar(char c) { return isalnum((unsigned char)c) || c == '_'; }

// the arithmetic of an #if line
struct Condition {
  const Defines& d;
  std::string s;
  size_t at = 0;
  int deep = 0;

  Condition(const Defines& defines, std::string text) : d(defines), s(std::move(text)) {}

  double run() { return level(0); }

private:
  void space() {
    while (at < s.size() && isspace((unsigned char)s[at])) at++;
  }

  bool eat(const char* w) {
    space();
    const size_t n = strlen(w);
    if (s.compare(at, n, w)) return false;
    if (n == 1 && (*w == '<' || *w == '>' || *w == '!') && at + 1 < s.size() && s[at + 1] == '=') return false;
    at += n;
    return true;
  }

  double level(int l) {
    static const std::vector<std::vector<const char*>> OPS = { { "||" }, { "&&" }, { "==", "!=" }, { "<=", ">=", "<", ">" },
                                                               { "+", "-" }, { "*", "/", "%" } };
    if (l == (int)OPS.size()) return one();
    double v = level(l + 1);
    for (bool more = true; more;) {
      more = false;
      for (const char* o : OPS[l])
        if (eat(o)) {
          const double w = level(l + 1);
          const std::string k = o;
          v = k == "||"   ? v || w
              : k == "&&" ? v && w
              : k == "==" ? v == w
              : k == "!=" ? v != w
              : k == "<=" ? v <= w
              : k == ">=" ? v >= w
              : k == "<"  ? v < w
              : k == ">"  ? v > w
              : k == "+"  ? v + w
              : k == "-"  ? v - w
              : k == "*"  ? v * w
              : k == "/"  ? (w ? v / w : 0)
                          : (w ? std::fmod(v, w) : 0);
          more = true;
          break;
        }
    }
    return v;
  }

  std::string name() {
    space();
    const size_t from = at;
    while (at < s.size() && nameChar(s[at])) at++;
    return s.substr(from, at - from);
  }

  double one() {
    if (eat("!")) return !one();
    if (eat("-")) return -one();
    if (eat("(")) {
      const double v = level(0);
      eat(")");
      return v;
    }
    space();
    if (at < s.size() && (isdigit((unsigned char)s[at]) || s[at] == '.')) {
      size_t n = 0;
      double v = 0;
      try {
        v = std::stod(s.substr(at), &n);
      } catch (...) { n = 1; }
      at += n;
      while (at < s.size() && nameChar(s[at])) at++;
      return v;
    }
    const std::string w = name();
    if (w.empty()) {
      at = s.size();
      return 0;
    }
    if (w == "defined") {
      const bool in = eat("(");
      const bool v = d.count(name());
      if (in) eat(")");
      return v;
    }
    auto i = d.find(w);
    if (i == d.end() || deep > 8) return 0;
    Condition c(d, i->second);
    c.deep = deep + 1;
    return c.run();
  }
};

// the lines of a properties file that its #if leave in, with \ at the end of a line joined
inline std::vector<std::string> chosenLines(const std::string& text, Defines d) {
  std::vector<std::string> out;
  std::vector<int> stack;  // 0 not yet, 1 this one, 2 done
  std::istringstream in(text);
  auto on = [&] {
    for (int s : stack)
      if (s != 1) return false;
    return true;
  };
  for (std::string l; std::getline(in, l);) {
    l = trim(l);
    while (!l.empty() && l.back() == '\\') {
      l.pop_back();
      std::string m;
      if (!std::getline(in, m)) break;
      l += " " + trim(m);
    }
    if (l.empty()) continue;
    if (l[0] != '#') {
      if (on()) out.push_back(l);
      continue;
    }
    const auto w = words(l.substr(1));
    if (w.empty()) continue;
    const size_t rest = l.find(w[0]) + w[0].size();
    if (w[0] == "if") stack.push_back(on() && Condition(d, l.substr(rest)).run() ? 1 : on() ? 0 : 2);
    else if (w[0] == "ifdef" || w[0] == "ifndef")
      stack.push_back(!on() ? 2 : (w.size() > 1 && d.count(w[1])) == (w[0] == "ifdef") ? 1 : 0);
    else if (stack.empty()) {
      if (w[0] == "define" && w.size() > 1) d[w[1]] = w.size() > 2 ? l.substr(l.find(w[1]) + w[1].size()) : "";
    } else if (w[0] == "elif") {
      int& s = stack.back();
      const int was = s;
      s = 1;
      const bool outer = on();
      s = was == 0 && outer && Condition(d, l.substr(rest)).run() ? 1 : was == 0 ? 0 : 2;
    } else if (w[0] == "else") stack.back() = stack.back() == 0 ? 1 : 2;
    else if (w[0] == "endif") stack.pop_back();
    else if (w[0] == "define" && w.size() > 1 && on()) d[w[1]] = w.size() > 2 ? l.substr(l.find(w[1]) + w[1].size()) : "";
  }
  return out;
}

// the choices: each "#define NAME value // [a b c]", "#define NAME" that can be switched, and "const int NAME = value // [..]"
struct Options {
  Defines value;  // as the pack has them; a switch that is off is missing
  Defines wanted;  // what was chosen otherwise. "" for a switch that is on, OFF for one that is off
  static constexpr const char* OFF = "\x01";

  void read(const Files& f) {
    static const std::regex SWITCH(R"(^\s*(//)?\s*#define\s+(\w+)\s*(//.*)?$)"),
        CHOICE(R"(^\s*#define\s+(\w+)\s+(-?[\w.]+)\s*//.*\[.*\].*$)");
    for (auto& [path, bytes] : f.all) {
      const size_t dot = path.rfind('.');
      const std::string end = dot == std::string::npos ? "" : path.substr(dot);
      if (end != ".glsl" && end != ".fsh" && end != ".vsh" && end != ".csh" && end != ".settings") continue;
      std::istringstream in(f.text(path));
      for (std::string l; std::getline(in, l);) {
        if (l.find("#define") == std::string::npos) continue;
        std::smatch m;
        if (std::regex_match(l, m, CHOICE)) value.emplace(m[1], m[2]);
        else if (std::regex_match(l, m, SWITCH) && !m[1].matched) value.emplace(m[2], "");
      }
    }
  }

  // for the #if lines of shaders.properties
  Defines defines() const {
    Defines d = value;
    for (auto& [n, v] : wanted)
      if (v == OFF) d.erase(n);
      else d[n] = v;
    return d;
  }

  // one line of a shader, with what was chosen in place of what the pack has
  std::string apply(const std::string& l) const {
    if (wanted.empty() || (l.find("#define") == std::string::npos && l.find("const") == std::string::npos)) return l;
    static const std::regex LINE(R"(^(\s*)(//)?\s*#define\s+(\w+)(\s+-?[\w.]+)?\s*(//.*)?$)"),
        CONSTANT(R"(^(\s*const\s+\w+\s+)(\w+)(\s*=\s*)([^;]+)(;.*)$)");
    std::smatch m;
    if (std::regex_match(l, m, LINE)) {
      auto i = wanted.find(m[3]);
      if (i == wanted.end()) return l;
      if (i->second == OFF) return "//" + l;
      return m[1].str() + "#define " + m[3].str() + " " + i->second;
    }
    if (std::regex_match(l, m, CONSTANT)) {
      auto i = wanted.find(m[2]);
      if (i != wanted.end() && i->second != OFF && !i->second.empty()) return m[1].str() + m[2].str() + m[3].str() + i->second + m[5].str();
    }
    return l;
  }
};

// ---- the uniforms a pack works out from others: uniform.float.name = expression


struct Formula {
  using Find = std::function<double(const std::string&)>;

  struct Smooth {
    double v = 0;
    bool set = false;
  };

  const std::string* s = nullptr;
  size_t at = 0;
  Find find;
  std::map<int, Smooth>* kept = nullptr;
  double seconds = 0;

  double run(const std::string& text) {
    s = &text;
    at = 0;
    return level(0);
  }

private:
  void space() {
    while (at < s->size() && isspace((unsigned char)(*s)[at])) at++;
  }

  bool eat(const char* w) {
    space();
    const size_t n = strlen(w);
    if (s->compare(at, n, w)) return false;
    if (n == 1 && (*w == '<' || *w == '>' || *w == '!') && at + 1 < s->size() && (*s)[at + 1] == '=') return false;
    at += n;
    return true;
  }

  double level(int l) {
    static const char* OPS[6][4] = { { "||" }, { "&&" }, { "==", "!=", "<=", ">=" }, { "<", ">" }, { "+", "-" }, { "*", "/", "%" } };
    if (l == 6) return one();
    double v = level(l + 1);
    for (;;) {
      int k = -1;
      for (int i = 0; i < 4 && OPS[l][i]; i++)
        if (eat(OPS[l][i])) {
          k = l * 4 + i;
          break;
        }
      if (k < 0) return v;
      const double w = level(l + 1);
      switch (k) {
      case 0: v = v || w; break;
      case 4: v = v && w; break;
      case 8: v = v == w; break;
      case 9: v = v != w; break;
      case 10: v = v <= w; break;
      case 11: v = v >= w; break;
      case 12: v = v < w; break;
      case 13: v = v > w; break;
      case 16: v += w; break;
      case 17: v -= w; break;
      case 20: v *= w; break;
      case 21: v = w ? v / w : 0; break;
      case 22: v = w ? v - w * std::floor(v / w) : 0; break;
      }
    }
  }

  double one() {
    if (eat("!")) return !one();
    if (eat("-")) return -one();
    if (eat("(")) {
      const double v = level(0);
      eat(")");
      return v;
    }
    space();
    if (at >= s->size()) return 0;
    const char c = (*s)[at];
    if (isdigit((unsigned char)c) || c == '.') {
      char* e;
      const double v = strtod(s->c_str() + at, &e);
      at = std::max<size_t>(at + 1, e - s->c_str());
      return v;
    }
    const size_t from = at;
    while (at < s->size() && (nameChar((*s)[at]) || (*s)[at] == '.')) at++;
    if (at == from) {
      at++;
      return 0;
    }
    const std::string w = s->substr(from, at - from);
    if (!eat("(")) return w == "pi" ? 3.14159265358979 : w == "true" ? 1 : w == "false" ? 0 : find(w);
    std::vector<double> a;
    if (!eat(")")) {
      do a.push_back(level(0));
      while (eat(","));
      eat(")");
    }
    return call(w, a);
  }

  double call(const std::string& w, std::vector<double> a) {
    const size_t n = a.size();
    a.resize(std::max<size_t>(n, 4));
    if (w == "if") {
      for (size_t i = 0; i + 1 < n; i += 2)
        if (a[i]) return a[i + 1];
      return n % 2 ? a[n - 1] : 0;
    }
    if (w == "smooth") {  // [id,] value [, seconds up [, seconds down]]
      const bool id = n == 2 || n == 4;
      const int k = id ? (int)a[0] : 100000 + (int)at;
      const double v = a[id], up = n >= 3 ? a[id + 1] : 1, down = n >= 3 ? a[id + (n - id > 2 ? 2 : 1)] : up;
      Smooth& m = (*kept)[k];
      if (!m.set) m = { v, true };
      const double t = v > m.v ? up : down;
      return m.v += (v - m.v) * (t > 0 ? 1 - std::exp(-seconds / t * 4) : 1);
    }
    if (w == "in") {
      for (size_t i = 1; i < n; i++)
        if (a[0] == a[i]) return 1;
      return 0;
    }
    if (w == "between") return a[0] >= a[1] && a[0] <= a[2];
    if (w == "equals") return std::fabs(a[0] - a[1]) <= a[2];
    if (w == "min" || w == "max") {
      double v = a[0];
      for (size_t i = 1; i < n; i++) v = w == "min" ? std::min(v, a[i]) : std::max(v, a[i]);
      return v;
    }
    if (w == "clamp") return std::min(std::max(a[0], a[1]), a[2]);
    if (w == "abs") return std::fabs(a[0]);
    if (w == "floor") return std::floor(a[0]);
    if (w == "ceil") return std::ceil(a[0]);
    if (w == "round") return std::round(a[0]);
    if (w == "frac") return a[0] - std::floor(a[0]);
    if (w == "signum") return (a[0] > 0) - (a[0] < 0);
    if (w == "sqrt") return std::sqrt(std::max(a[0], 0.0));
    if (w == "pow") return std::pow(a[0], a[1]);
    if (w == "exp") return std::exp(a[0]);
    if (w == "log") return std::log(a[0]);
    if (w == "sin") return std::sin(a[0]);
    if (w == "cos") return std::cos(a[0]);
    if (w == "tan") return std::tan(a[0]);
    if (w == "asin") return std::asin(a[0]);
    if (w == "acos") return std::acos(a[0]);
    if (w == "atan") return std::atan(a[0]);
    if (w == "atan2") return std::atan2(a[0], a[1]);
    if (w == "torad") return a[0] * 0.01745329252;
    if (w == "todeg") return a[0] * 57.2957795131;
    if (w == "fmod") return a[1] ? a[0] - a[1] * std::floor(a[0] / a[1]) : 0;
    return a[0];
  }
};

}  // namespace pack
