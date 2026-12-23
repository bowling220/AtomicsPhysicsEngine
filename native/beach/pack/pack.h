// A shader pack made ready: its programs in the order they run, the pictures they use, the numbers they are told.
#pragma once
#include "translate.h"
#include <atomic>
#include <thread>

namespace pack {

struct Target {
  std::string format = "RGBA8";
  bool clear = true;
  bool ownColour = false;
  float colour[4] = { 0, 0, 0, 0 };
  float size[2] = { 1, 1 };  // of the picture; larger than 8: in pixels
};

struct Rule {
  bool out = false;  // a uniform, not only a step on the way to one
  std::string type, name, formula;
};

struct Pack {
  static constexpr int TARGETS = 20;

  std::string name, why;  // why: what went wrong
  Files files;
  Options options;
  Block block;
  Target target[TARGETS];
  std::vector<Program> all;  // in the order they run
  std::map<std::string, float> scale;  // part of the picture a program fills
  std::map<std::string, std::string> pictures;  // "gbuffers.gaux4" -> file
  std::vector<Rule> rules;
  std::map<std::string, std::map<int, bool>> flips;  // by program: whether its targets change places after it, against the rule
  std::set<std::string> covers;  // "gbuffers_water.4": what it writes there replaces what was there, however clear it is
  std::vector<std::string> profiles;
  std::string world;
  int noiseSize = 256;
  int ids[4] = { -1, -1, -1, 8 };  // blocks: plain, leaves, grass, water

  static std::string standard(const std::string& vendor) {
    std::string s = "#define IS_IRIS\n#define IRIS_VERSION 10800\n#define MC_VERSION 12101\n#define MC_GL_VERSION 460\n"
                    "#define MC_GLSL_VERSION 460\n#define MC_OS_WINDOWS\n#define MC_RENDER_QUALITY 1.0\n#define MC_SHADOW_QUALITY 1.0\n"
                    "#define MC_HAND_DEPTH 0.125\n#define MC_GL_VENDOR_" + vendor + "\n"
                    "#define MC_GL_RENDERER_" + (vendor == "NVIDIA" ? "GEFORCE" : vendor == "AMD" ? "RADEON" : "INTEL") + "\n";
    const char* stages[] = { "NONE", "SKY", "SUNSET", "CUSTOM_SKY", "SUN", "MOON", "STARS", "VOID", "TERRAIN_SOLID", "TERRAIN_CUTOUT_MIPPED", "TERRAIN_CUTOUT", "ENTITIES", "BLOCK_ENTITIES", "DESTROY", "OUTLINE", "DEBUG", "HAND_SOLID", "TERRAIN_TRANSLUCENT", "TRIPWIRE", "PARTICLES", "CLOUDS", "RAIN_SNOW", "WORLD_BORDER", "HAND_TRANSLUCENT" };
    int i = 0;
    for (auto* n : stages) s += std::string("#define MC_RENDER_STAGE_") + n + " " + std::to_string(i++) + "\n";
    return s;
  }

  static int number(const std::string& w) {  // of colortexN or one of the old names
    static const char* OLD[] = { "gcolor", "gdepth", "gnormal", "composite", "gaux1", "gaux2", "gaux3", "gaux4" };
    for (int i = 0; i < 8; i++)
      if (w == OLD[i]) return i;
    if (w.rfind("colortex", 0) || w.size() < 9 || !isdigit((unsigned char)w[8])) return -1;
    const int n = std::stoi(w.substr(8));
    return n < TARGETS ? n : -1;
  }

  void load(const std::filesystem::path& p, const std::string& vendor, const std::string& profile) {
    { const auto u = p.stem().u8string(); name.assign(u.begin(), u.end()); }
    files = Files::open(p);
    if (!Translator::library().open()) throw std::runtime_error("shaderc_shared.dll is missing next to the program");
    options.read(files);
    world = files.has("world0/final.fsh") || files.has("world0/composite.fsh") || files.has("world0/gbuffers_terrain.fsh") ? "world0/" : "";
    const std::string told = standard(vendor);
    properties(told, profile);
    blocks(told);
    directives();
    compile(told);
  }

private:
  std::map<std::string, bool> off;

  Defines known(const std::string& told) const {
    Defines d = options.defines();
    std::istringstream in(told);
    for (std::string l; std::getline(in, l);) {
      const auto w = words(l);
      if (w.size() > 1) d[w[1]] = w.size() > 2 ? w[2] : "";
    }
    return d;
  }

  static bool split(const std::string& l, std::string& a, std::string& b) {
    const size_t e = l.find('=');
    if (e == std::string::npos) return false;
    a = trim(l.substr(0, e));
    b = trim(l.substr(e + 1));
    return true;
  }

  void choose(const std::map<std::string, std::string>& all_, const std::string& which, int deep = 0) {
    auto i = all_.find(which);
    if (i == all_.end() || deep > 12) return;
    for (std::string w : words(i->second)) {
      if (w.rfind("profile.", 0) == 0) choose(all_, w.substr(8), deep + 1);
      else if (w[0] == '!') options.wanted[w.substr(1)] = Options::OFF;
      else if (const size_t e = w.find_first_of("=:"); e != std::string::npos) options.wanted[w.substr(0, e)] = w.substr(e + 1);
      else options.wanted[w] = "";
    }
  }

  void properties(const std::string& told, const std::string& profile) {
    const std::string text = files.text("shaders.properties");
    std::string a, b;
    std::map<std::string, std::string> found;
    for (auto& l : chosenLines(text, known(told)))
      if (l.rfind("profile.", 0) == 0 && split(l, a, b)) {
        profiles.push_back(a.substr(8));
        found[a.substr(8)] = b;
      }
    choose(found, profile);
    const Defines d = known(told);
    auto real = [&](std::string w) {
      auto i = d.find(w);
      return (float)atof((i == d.end() ? w : i->second).c_str());
    };
    for (auto& l : chosenLines(text, d)) {
      if (!split(l, a, b)) continue;
      const auto w = words(b);
      if (w.empty()) continue;
      if (a.rfind("program.", 0) == 0 && a.size() > 16 && a.substr(a.size() - 8) == ".enabled")
        off[a.substr(8, a.size() - 16)] = !Condition(d, b).run() && b != "true";
      else if (a.rfind("blend.", 0) == 0) {
        const size_t dot = a.rfind('.');
        if (const int n = number(a.substr(dot + 1)); n >= 0 && w[0] == "off") covers.insert(a.substr(6, dot - 6) + "." + std::to_string(n));
        if (dot == 5 && (w[0] == "off" || (w.size() > 1 && w[0] == "ONE" && w[1] == "ZERO"))) covers.insert(a.substr(6));
      } else if (a.rfind("flip.", 0) == 0) {
        const size_t dot = a.rfind('.');
        if (const int n = dot > 5 ? number(a.substr(dot + 1)) : -1; n >= 0) flips[a.substr(5, dot - 5)][n] = w[0] == "true";
      } else if (a.rfind("scale.", 0) == 0) scale[a.substr(6)] = real(w[0]);
      else if (a.rfind("size.buffer.", 0) == 0 && w.size() > 1) {
        const int n = number(a.substr(12));
        if (n >= 0) {
          target[n].size[0] = real(w[0]);
          target[n].size[1] = real(w[1]);
        }
      } else if (a == "texture.noise") pictures["noise"] = b;
      else if (a.rfind("texture.", 0) == 0) pictures[a.substr(8)] = b;
      else if (a.rfind("customTexture.", 0) == 0) pictures["custom." + a.substr(14)] = b;
      else if (a.rfind("uniform.", 0) == 0 || a.rfind("variable.", 0) == 0) {
        const bool out = a[0] == 'u';
        const std::string r = a.substr(out ? 8 : 9);
        const size_t dot = r.find('.');
        if (dot != std::string::npos) rules.push_back({ out, r.substr(0, dot), r.substr(dot + 1), b });
      }
    }
  }

  // the numbers the pack has given to the blocks that come closest to what grows here
  void blocks(const std::string& told) {
    std::string a, b;
    for (auto& l : chosenLines(files.text("block.properties"), known(told))) {
      if (l.rfind("block.", 0) || !split(l, a, b)) continue;
      const int id = atoi(a.c_str() + 6);
      for (std::string w : words(b)) {
        if (w.rfind("minecraft:", 0) == 0) w = w.substr(10);
        if (w == "oak_leaves") ids[1] = id;
        if (w == "grass_block" || w == "grass_block:snowy=false") ids[2] = id;
        if (w == "water") ids[3] = id;
      }
    }
  }

  void directives() {
    static const std::regex FORMAT(R"(const\s+int\s+(\w+)Format\s*=\s*(\w+)\s*;)"), CLEAR(R"(const\s+bool\s+(\w+)Clear\s*=\s*(\w+)\s*;)"),
        COLOUR(R"(const\s+vec4\s+(\w+)ClearColor\s*=\s*vec4\(([^)]*)\))"), NOISE(R"(const\s+int\s+noiseTextureResolution\s*=\s*(\d+))");
    target[1].ownColour = true;
    for (float& x : target[1].colour) x = 1;
    for (auto& [path, bytes] : files.all) {
      if (path.find(".glsl") == std::string::npos && path.find("sh") == std::string::npos) continue;
      const std::string s = files.text(path);
      if (s.find("const") == std::string::npos) continue;
      auto each = [&](const std::regex& r, auto f) {
        for (std::sregex_iterator i(s.begin(), s.end(), r), e; i != e; ++i) f(*i);
      };
      each(FORMAT, [&](const std::smatch& m) {
        if (const int n = number(m[1]); n >= 0) target[n].format = m[2];
      });
      each(CLEAR, [&](const std::smatch& m) {
        if (const int n = number(m[1]); n >= 0) target[n].clear = m[2] == "true";
      });
      each(COLOUR, [&](const std::smatch& m) {
        const int n = number(m[1]);
        if (n < 0) return;
        target[n].ownColour = true;
        sscanf(m[2].str().c_str(), "%f,%f,%f,%f", &target[n].colour[0], &target[n].colour[1], &target[n].colour[2], &target[n].colour[3]);
      });
      each(NOISE, [&](const std::smatch& m) { noiseSize = std::min(2048, std::max(16, std::stoi(m[1]))); });
    }
  }

  void compile(const std::string& told) {
    std::vector<Program> list;
    auto want = [&](const std::string& n, Kind k, std::vector<std::string> instead = {}) {
      instead.insert(instead.begin(), n);
      for (auto& w : instead)
        if (!off[world + w] && files.has(world + w + ".fsh")) {
          Program p;
          p.name = w;
          p.kind = k;
          list.push_back(p);
          return true;
        }
      return false;
    };
    want("gbuffers_skybasic", SKY, { "gbuffers_basic" });
    if (!want("gbuffers_terrain", LAND, { "gbuffers_textured_lit", "gbuffers_textured", "gbuffers_basic" }))
      throw std::runtime_error("it has no program for the land");
    std::vector<std::string> order;
    auto row = [&](const std::string& stem) {
      for (int i = 0; i < 100; i++) want(stem + (i ? std::to_string(i) : ""), SCREEN);
    };
    row("deferred");
    want("gbuffers_water", WATER, { "gbuffers_terrain", "gbuffers_textured_lit" });
    row("composite");
    want("final", SCREEN);
    Translator t{ files, options, block, told };
    // the land first: the others are told what it does
    for (int k = 0; k < 2; k++)
      for (auto& p : list)
        if ((p.kind == LAND) == (k == 0)) t.make(p, world);
    // the driver's language, several at a time
    std::vector<std::string> wrong(list.size() * 2);
    std::atomic<size_t> next{ 0 };
    std::vector<std::thread> hands;
    for (int k = 0; k < 4; k++)
      hands.emplace_back([&] {
        for (size_t i; (i = next++) < wrong.size();) {
          std::string& s = i & 1 ? list[i / 2].fragment : list[i / 2].vertex;
          const std::string text = s;
          try {
            s = Translator::library().run(s, i & 1, list[i / 2].name, false);
          } catch (const std::exception& e) {
            wrong[i] = list[i / 2].name + (i & 1 ? ".fsh" : ".vsh") + std::string(": ") + e.what();
            keepWrong(text, list[i / 2].name + (i & 1 ? ".frag" : ".vert"));
          }
        }
      });
    for (auto& h : hands) h.join();
    std::string all_;
    for (auto& w : wrong)
      if (!w.empty()) all_ += w + "\n";
    if (!all_.empty()) throw std::runtime_error(all_);
    all = std::move(list);
  }

  // for looking into it (environment ATOMICS_PACK_TEXT: a folder)
  static void keepWrong(const std::string& text, const std::string& name_) {
    if (const char* d = getenv("ATOMICS_PACK_TEXT")) std::ofstream(std::string(d) + "/" + name_, std::ios::binary) << text;
  }
};

}  // namespace pack
