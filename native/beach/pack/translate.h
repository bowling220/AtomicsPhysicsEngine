// OptiFine/Iris shader text into Vulkan GLSL. The pack's own code stays as it is written: its old words get their new names,
// its inputs and uniforms a place, and round its main() goes one that hands it what Minecraft would have.
//
// The things of the world are not drawn again for a pack. The engine draws them once, and leaves for each pixel its colour, the
// way it faces, how much sun and sky reaches it. A gbuffers program then runs for one point per pixel, as if each pixel were a
// block of its own: its vertex shader gets that place and colour, its fragment shader lights it.
#pragma once
#include "options.h"
#include <shaderc/shaderc.h>

namespace pack {

enum Kind { SCREEN, SKY, LAND, WATER };  // a pass over the picture, the sky behind it, a point for each pixel of land, of water

struct Uniform {
  std::string type, name, start;  // start: "= value" in the pack
  uint32_t at = 0, size = 0;
};

struct Program {
  std::string name;
  Kind kind = SCREEN;
  std::string vertex, fragment;  // Vulkan GLSL
  std::vector<std::string> samplers;  // binding 1 + i
  std::vector<std::string> samplerTypes;
  std::vector<int> into;  // colortex numbers it writes
  std::set<int> mips;  // colortex numbers it wants smaller copies of
};

// all uniforms of a pack in one block, each at one place for every program
struct Block {
  std::map<std::string, Uniform> all;  // by name, or name and type where programs do not agree
  uint32_t bytes = 0;

  Uniform& add(const std::string& type, const std::string& name, const std::string& start) {
    std::string key = name;
    auto i = all.find(key);
    if (i != all.end() && i->second.type != type) i = all.find(key = name + " " + type);
    if (i == all.end()) {
      const uint32_t size = sizeOf(type), align = size <= 4 ? 4 : size == 8 ? 8 : 16;
      Uniform u{ type, name, start, (bytes + align - 1) / align * align, size };
      bytes = u.at + size;
      i = all.emplace(key, u).first;
    }
    return i->second;
  }

  static uint32_t sizeOf(const std::string& t) {
    if (t == "mat4") return 64;
    if (t == "mat3") return 48;
    const char n = t.back();
    return t.find("vec") == std::string::npos ? 4 : n == '2' ? 8 : n == '3' ? 12 : 16;
  }
};

struct Translator {
  const Files& files;
  const Options& options;
  Block& block;
  std::string defines;  // what Iris tells every shader
  std::set<std::string> warned;

  // ---- the shaderc library lies next to the program
  struct Library {
    HMODULE m = nullptr;
    decltype(&shaderc_compiler_initialize) start = nullptr;
    decltype(&shaderc_compile_options_initialize) options = nullptr;
    decltype(&shaderc_compile_options_release) optionsEnd = nullptr;
    decltype(&shaderc_compile_options_set_target_env) env = nullptr;
    decltype(&shaderc_compile_options_set_optimization_level) level = nullptr;
    decltype(&shaderc_compile_options_set_suppress_warnings) quiet = nullptr;
    decltype(&shaderc_compile_into_spv) compile = nullptr;
    decltype(&shaderc_compile_into_preprocessed_text) preprocess = nullptr;
    decltype(&shaderc_result_get_compilation_status) status = nullptr;
    decltype(&shaderc_result_get_error_message) error = nullptr;
    decltype(&shaderc_result_get_bytes) bytes = nullptr;
    decltype(&shaderc_result_get_length) length = nullptr;
    decltype(&shaderc_result_release) release = nullptr;
    shaderc_compiler_t compiler = nullptr;

    bool open() {
      if (compiler) return true;
      wchar_t p[MAX_PATH];
      GetModuleFileNameW(nullptr, p, MAX_PATH);
      const std::wstring dir = std::wstring(p).substr(0, std::wstring(p).find_last_of(L'\\') + 1);
      m = LoadLibraryExW((dir + L"shaderc_shared.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
      if (!m) return false;
      auto get = [&](auto& f, const char* n) {
        return (f = (std::remove_reference_t<decltype(f)>)GetProcAddress(m, n)) != nullptr;
      };
      if (!get(start, "shaderc_compiler_initialize") || !get(options, "shaderc_compile_options_initialize") ||
          !get(optionsEnd, "shaderc_compile_options_release") || !get(env, "shaderc_compile_options_set_target_env") ||
          !get(level, "shaderc_compile_options_set_optimization_level") ||
          !get(quiet, "shaderc_compile_options_set_suppress_warnings") || !get(compile, "shaderc_compile_into_spv") ||
          !get(preprocess, "shaderc_compile_into_preprocessed_text") || !get(status, "shaderc_result_get_compilation_status") ||
          !get(error, "shaderc_result_get_error_message") || !get(bytes, "shaderc_result_get_bytes") ||
          !get(length, "shaderc_result_get_length") || !get(release, "shaderc_result_release"))
        return false;
      return (compiler = start()) != nullptr;
    }

    // thread safe. text: only the preprocessor
    std::string run(const std::string& source, bool fragment, const std::string& name, bool text) const {
      shaderc_compile_options_t o = options();
      env(o, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_3);
      level(o, shaderc_optimization_level_performance);
      quiet(o);
      auto* r = (text ? preprocess : compile)(compiler, source.data(), source.size(),
                                              fragment ? shaderc_fragment_shader : shaderc_vertex_shader, name.c_str(), "main",
                                              o);
      optionsEnd(o);
      const bool good = r && status(r) == shaderc_compilation_status_success;
      std::string s = !r ? "no answer" : good ? std::string(bytes(r), length(r)) : error(r);
      if (r) release(r);
      if (!good) throw std::runtime_error(s);
      return s;
    }
  };

  static Library& library() {
    static Library l;
    return l;
  }

  // ---- text
  std::string include(const std::string& path, int deep = 0) const {
    if (deep > 24) throw std::runtime_error("files include each other");
    if (!files.has(path)) throw std::runtime_error("the file " + path + " is missing");
    std::istringstream in(files.text(path));
    std::string out;
    for (std::string l; std::getline(in, l);) {
      const std::string t = trim(l);
      if (t.rfind("#include", 0) == 0) {
        const size_t a = t.find_first_of("\"<"), b = t.find_last_of("\">");
        if (a == std::string::npos || b <= a) continue;
        std::string f = t.substr(a + 1, b - a - 1);
        if (!f.empty() && f[0] == '/') f = f.substr(1);
        else f = (std::filesystem::path(path).parent_path() / f).lexically_normal().generic_string();
        out += include(f, deep + 1) + "\n";
        continue;
      }
      if (t.rfind("#version", 0) == 0 || t.rfind("#extension", 0) == 0 || t.rfind("#pragma", 0) == 0 || t.rfind("#line", 0) == 0)
        continue;
      out += options.apply(l) + "\n";
    }
    return out;
  }

  // Which pictures a program writes stands in a comment, and which one counts depends on the #if round it. So the comment
  // becomes a word the preprocessor carries along
  static std::string markTargets(const std::string& s) {
    static const std::regex R(R"((?:DRAWBUFFERS\s*:\s*(\w+))|(?:RENDERTARGETS\s*:\s*([\d,\s]+)))");
    std::string out;
    std::smatch m;
    auto i = s.cbegin();
    while (std::regex_search(i, s.cend(), m, R)) {
      out.append(i, m[0].first);
      std::string w = "atomics_into";
      if (m[1].matched)
        for (char c : m[1].str()) {
          if (!isdigit((unsigned char)c)) break;
          w += std::string("_") + c;
        }
      else {
        std::string t = m[2].str();
        for (char& c : t)
          if (c == ',') c = ' ';
        for (auto& n : words(t)) w += "_" + n;
      }
      out += "*/ " + w + " /*";
      i = m[0].second;
    }
    return out.append(i, s.cend());
  }

  static std::vector<std::string> tokens(const std::string& s) {
    std::vector<std::string> v;
    for (size_t i = 0; i < s.size();) {
      const char c = s[i];
      if (c == '\n') {
        v.push_back("\n");
        i++;
      } else if (isspace((unsigned char)c)) i++;
      else if (c == '#') {  // what the preprocessor leaves: #line and the like
        while (i < s.size() && s[i] != '\n') i++;
      } else if (nameStart(c)) {
        size_t j = i;
        while (j < s.size() && nameChar(s[j])) j++;
        v.push_back(s.substr(i, j - i));
        i = j;
      } else if (isdigit((unsigned char)c) || (c == '.' && i + 1 < s.size() && isdigit((unsigned char)s[i + 1]))) {
        size_t j = i;
        while (j < s.size() && (nameChar(s[j]) || s[j] == '.' ||
                                ((s[j] == '+' || s[j] == '-') && (s[j - 1] == 'e' || s[j - 1] == 'E') && s.compare(i, 2, "0x"))))
          j++;
        v.push_back(s.substr(i, j - i));
        i = j;
      } else {
        static const char* LONG[] = { "<<=", ">>=", "==", "!=", "<=", ">=", "&&", "||", "^^", "++", "--",
                                      "+=",  "-=",  "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>" };
        size_t n = 1;
        for (const char* l : LONG)
          if (!s.compare(i, strlen(l), l)) {
            n = strlen(l);
            break;
          }
        v.push_back(s.substr(i, n));
        i += n;
      }
    }
    return v;
  }

  static const std::map<std::string, std::string>& newNames() {
    static const std::map<std::string, std::string> M = {
      { "sqrt", "atomics_sqrt" },
      { "pow", "atomics_pow" },
      { "inversesqrt", "atomics_inversesqrt" },
      { "acos", "atomics_acos" },
      { "asin", "atomics_asin" },
      { "texture2DLod", "textureLod" },
      { "texture2DProj", "textureProj" },
      { "texture2DGrad", "textureGrad" },
      { "texture2DGradARB", "textureGrad" },
      { "texture2DLodEXT", "textureLod" },
      { "texelFetch2D", "texelFetch" },
      { "texture2D", "texture" },
      { "texture3D", "texture" },
      { "texture3DLod", "textureLod" },
      { "textureCube", "texture" },
      { "texture2DGather", "textureGather" },
      { "texture2DGatherOffset", "textureGatherOffset" },
      { "texture2DGatherOffsets", "textureGatherOffsets" },
      { "texture2DOffset", "textureOffset" },
      { "shadow2D", "atomics_shadow" },
      { "shadow2DLod", "atomics_shadowLod" },
      { "gl_FragColor", "atomics_out[0]" },
      { "gl_FragData", "atomics_out" },
      { "gl_Vertex", "atomics_Vertex" },
      { "gl_Normal", "atomics_Normal" },
      { "gl_Color", "atomics_Color" },
      { "gl_ModelViewMatrix", "atomics_ModelView" },
      { "gl_ProjectionMatrix", "atomics_Projection" },
      { "gl_ModelViewProjectionMatrix", "(atomics_Projection * atomics_ModelView)" },
      { "gl_ModelViewMatrixInverse", "inverse(atomics_ModelView)" },
      { "gl_ProjectionMatrixInverse", "inverse(atomics_Projection)" },
      { "gl_NormalMatrix", "mat3(atomics_ModelView)" },
      { "gl_TextureMatrix", "atomics_TextureMatrix" },
      { "gl_Fog", "atomics_Fog" },
      { "ftransform", "atomics_ftransform" },
      { "gl_FogFragCoord", "atomics_FogFragCoord" },
      { "gl_VertexID", "gl_VertexIndex" },
      { "gl_InstanceID", "gl_InstanceIndex" },
      { "gl_FrontColor", "atomics_FrontColor" },
      // words that were free in old GLSL
      { "sample", "atomics_sample" },
      { "common", "atomics_common" },
      { "resource", "atomics_resource" },
      { "active", "atomics_active" },
      { "partition", "atomics_partition" },
      { "filter", "atomics_filter" },
      { "input", "atomics_input" },
      { "output", "atomics_output" },
      { "patch", "atomics_patch" },
      { "subroutine", "atomics_subroutine" },
      { "texture1D", "texture" },
    };
    return M;
  }

  struct Place {
    int at;
    std::string type;
  };

  struct Both {  // what the two shaders of a program share
    std::map<std::string, Place> passed;  // from the vertex shader to the fragment shader
    int places = 0;
    std::set<std::string> written;
  };

  static bool sampler(const std::string& t) { return t.find("sampler") != std::string::npos; }

  // where the values of a vertex come from that Iris hands over besides the old ones
  static std::string attribute(const std::string& type, const std::string& name) {
    static const std::map<std::string, std::string> M = {
      { "mc_Entity", "vec4(atomics_Block, 1.0, 0.0, 0.0)" },
      { "mc_midTexCoord", "atomics_MultiTexCoord[0]" },
      { "at_tangent", "atomics_Tangent" },
      { "at_midBlock", "vec4(0.0)" },
      { "at_velocity", "vec4(0.0)" },
      { "vaPosition", "atomics_Vertex" },
      { "vaColor", "atomics_Color" },
      { "vaUV0", "atomics_MultiTexCoord[0]" },
      { "vaUV1", "vec4(0.0, 10.0, 0.0, 1.0)" },
      { "vaUV2", "atomics_MultiTexCoord[1]" },
      { "vaNormal", "vec4(atomics_Normal, 0.0)" },
    };
    auto i = M.find(name);
    const std::string v = i == M.end() ? "vec4(0.0)" : i->second;
    const char n = type.back();
    if (type.find("vec") == std::string::npos) return type + "((" + v + ").x)";
    return type + "((" + v + ")." + std::string("xyzw").substr(0, n - '0') + ")";
  }

  std::string body(const std::string& text, bool fragment, Kind kind, Both& both, Program& p) {
    std::vector<std::string> t = tokens(text);
    std::string out, attributes;
    int curly = 0, round = 0;
    bool start = true;  // of something at the top level
    auto line = [&](const std::string& s) { out += s; };
    std::set<std::string> uniforms;
    for (auto& u : seen) uniforms.insert(u);
    int outs = 0;
    for (size_t i = 0; i < t.size(); i++) {
      std::string w = t[i];
      if (w == "\n") {
        out += "\n";
        continue;
      }
      if (w.rfind("atomics_into", 0) == 0) {
        p.into.clear();
        std::string n = w.substr(12);
        for (char& c : n)
          if (c == '_') c = ' ';
        for (auto& k : words(n)) p.into.push_back(std::stoi(k));
        continue;
      }
      if (start && !curly && !round) {
        // qualifiers, then a type, then names
        size_t j = i;
        std::set<std::string> q;
        std::string layout, format;
        for (; j < t.size(); j++) {
          static const std::set<std::string> Q = { "flat",      "smooth",   "noperspective", "centroid",  "invariant",
                                                   "in",        "out",      "varying",       "attribute", "uniform",
                                                   "highp",     "mediump",  "lowp",          "precise",   "readonly",
                                                   "writeonly", "coherent", "restrict",      "volatile" };
          if (t[j] == "\n") continue;
          if (t[j] == "layout") {
            for (; j < t.size() && t[j] != ")"; j++)
              if (t[j] != "\n") layout += t[j] + " ";
            layout += ")";
            continue;
          }
          if (!Q.count(t[j])) break;
          q.insert(t[j]);
        }
        const bool in = q.count("in") || q.count("attribute") || (q.count("varying") && fragment),
                   out_ = q.count("out") || (q.count("varying") && !fragment);
        if (q.count("uniform") || in || out_) {
          std::string type = t[j++];
          size_t end = j;
          std::vector<std::vector<std::string>> names(1);  // each: name, then what follows it
          for (int deep = 0; end < t.size() && !(t[end] == ";" && !deep); end++) {
            if (t[end] == "\n") continue;
            if (t[end] == "(" || t[end] == "[" || t[end] == "{") deep++;
            if (t[end] == ")" || t[end] == "]" || t[end] == "}") deep--;
            if (t[end] == "," && !deep) names.emplace_back();
            else names.back().push_back(t[end]);
          }
          if (q.count("uniform") && t[j] == "{") throw std::runtime_error("it uses uniform blocks, which are not supported yet");
          if (type.find("image") != std::string::npos)
            throw std::runtime_error("it writes pictures in a way that is not supported yet");
          for (auto& n : names) {
            if (n.empty()) continue;
            std::string name = n[0], array, begin;
            size_t k = 1;
            for (; k < n.size() && n[k] != "="; k++) array += n[k];
            for (k++; k < n.size(); k++) begin += n[k] + " ";
            if (name == "texture") name = "atomics_tex";
            if (q.count("uniform")) {
              if (uniforms.count(name)) continue;
              uniforms.insert(name);
              if (sampler(type)) {
                size_t b = 0;
                while (b < p.samplers.size() && (p.samplers[b] != name || p.samplerTypes[b] != type)) b++;
                if (b == p.samplers.size()) {
                  p.samplers.push_back(name);
                  p.samplerTypes.push_back(type);
                }
                line("layout(set = 0, binding = " + std::to_string(b + 1) + ") uniform " + type + " " + name + ";");
              } else {
                if (!array.empty()) throw std::runtime_error("it has a list of uniforms, " + name);
                const Uniform& u = block.add(type, name, begin);
                wanted.push_back(u);
              }
            } else if (in && !fragment) {
              if (declared.insert(name).second) {
                line(type + " " + name + ";");
                attributes += "  " + name + " = " + attribute(type, name) + ";\n";
              }
            } else if (out_ && fragment) {
              line((layout.empty() ? "layout(location = " + std::to_string(outs++) + ")" : layout) + " out " + type + " " + name +
                   array + ";");
              ownOuts = true;
            } else {
              const std::string key = name + array;
              if (!fragment) {
                const int size = (type == "mat3"   ? 3
                                  : type == "mat4" ? 4
                                  : type == "mat2" ? 2
                                                   : 1) *
                                 (array.size() > 2 ? std::max(1, atoi(array.c_str() + 1)) : 1);
                both.passed[key] = { both.places, type };
                both.places += size;
              } else if (!both.passed.count(key) || both.passed[key].type != type) {  // the vertex shader does not give it
                line(type + " " + name + array + ";");
                continue;
              }
              std::string how;
              const bool whole = type.find("int") != std::string::npos || type.find("ivec") != std::string::npos ||
                                 type.find("uvec") != std::string::npos;
              if (q.count("flat") || whole || kind == LAND || kind == WATER) how = "flat ";
              else if (q.count("noperspective")) how = "noperspective ";
              line("layout(location = " + std::to_string(both.passed[key].at) + ") " + how + (fragment ? "in " : "out ") + type +
                   " " + name + array + ";");
            }
          }
          i = end;
          continue;
        }
      }
      if (w == "{") curly++;
      if (w == "}") curly--;
      if (w == "(") round++;
      if (w == ")") round--;
      start = !curly && !round && (w == ";" || w == "}");

      size_t next = i + 1;
      while (next < t.size() && t[next] == "\n") next++;
      const std::string after = next < t.size() ? t[next] : "";
      if (w == "texture" && after != "(") w = "atomics_tex";
      else if (w == "main" && after == "(" && !curly) w = "atomics_main";
      else if (w == "gl_MultiTexCoord0" || (w.rfind("gl_MultiTexCoord", 0) == 0 && w.size() == 17))
        w = "atomics_MultiTexCoord[" + w.substr(16) + "]";
      else if (auto r = newNames().find(w); r != newNames().end()) w = r->second;
      if ((w == "texture" || w == "textureLod" || w == "texture2D") && after == "(") {
        size_t k = next + 1;
        while (k < t.size() && t[k] == "\n") k++;
        if (k < t.size() && t[k].rfind("shadowtex", 0) == 0) w = w == "texture" ? "atomics_shadowNew" : "atomics_shadowNewLod";
      }
      if (nameStart(w[0]) || isdigit((unsigned char)w[0]) || w[0] == '.') {
        if (!out.empty() && (nameChar(out.back()) || out.back() == '.') && w[0] != '.') {
          if (out.back() != '.' || isdigit((unsigned char)w[0])) out += " ";
        } else if (w[0] == '.' && !out.empty() && nameChar(out.back())) out += " ";
      } else if (!out.empty() && ispunct((unsigned char)out.back()) && out.back() == w[0]) out += " ";
      out += w;
    }
    start_ = attributes;
    return out;
  }

  std::vector<Uniform> wanted;
  std::set<std::string> declared, seen;
  std::string start_;
  bool ownOuts = false;

  std::string uniformBlock() const {
    std::string s = "layout(set = 0, binding = 0, std140) uniform atomics_Block_ {\n";
    std::set<std::string> have;
    for (auto& u : wanted)
      if (have.insert(u.name).second) s += "  layout(offset = " + std::to_string(u.at) + ") " + u.type + " " + u.name + ";\n";
    return s + "};\n";
  }

  static const char* early() { return "#version 460\n#extension GL_ARB_shading_language_include : enable\n"; }

  // sampler for the engine's own pictures
  static std::string own(Program& p, const char* name) {
    size_t b = 0;
    while (b < p.samplers.size() && p.samplers[b] != name) b++;
    if (b == p.samplers.size()) {
      p.samplers.push_back(name);
      p.samplerTypes.push_back("sampler2D");
    }
    return "layout(set = 0, binding = " + std::to_string(b + 1) + ") uniform sampler2D " + name + ";\n";
  }

  Uniform mine(const char* type, const char* name) {
    const Uniform& u = block.add(type, name, "");
    wanted.push_back(u);
    return u;
  }

  static std::string shadows(bool here, bool vertex, bool late, bool halved) {
    // the engine knows for each pixel whether the sun reaches it. Anywhere else, as in the air, it is taken to
    std::string lit = "1.0";
    if (here && !vertex) lit = "texelFetch(atomics_way, ivec2(gl_FragCoord.x, viewHeight - gl_FragCoord.y), 0).a";
    if (here && !vertex && halved)
      lit = "texelFetch(atomics_way, ivec2(gl_FragCoord.x * 2.0, viewHeight - gl_FragCoord.y * 2.0), 0).a";
    if (late)
      lit = std::string("textureLod(atomics_way, vec2(0.0, 1.0) + vec2(1.0, -1.0) * ") +
            (halved ? "fract(gl_FragCoord.xy / vec2(viewWidth, viewHeight) * 2.0)"
                    : "gl_FragCoord.xy / vec2(viewWidth, viewHeight)") +
            ", 0.0).a";
    return "float atomics_lit() { return " + lit +
           "; }\n"
           "vec4 atomics_shadow(sampler2DShadow s, vec3 p) { return vec4(atomics_lit()); }\n"
           "vec4 atomics_shadowLod(sampler2DShadow s, vec3 p, float l) { return vec4(atomics_lit()); }\n"
           "float atomics_shadowNew(sampler2DShadow s, vec3 p) { return atomics_lit(); }\n"
           "float atomics_shadowNewLod(sampler2DShadow s, vec3 p, float l) { return atomics_lit(); }\n"
           "vec4 atomics_shadowNew(sampler2D s, vec2 p) { return vec4(step(0.5, atomics_lit())); }\n"
           "vec4 atomics_shadowNewLod(sampler2D s, vec2 p, float l) { return vec4(step(0.5, atomics_lit())); }\n";
  }

  // some packs draw the world at half size into a corner and make the full picture from several frames
  bool halved = false;
  // some ask for the sun's light only after the land is drawn
  bool litLate = false;

  // one program of the pack; false if it has none of that name
  bool make(Program& p, const std::string& world) {
    std::string vs = world + p.name + ".vsh", fs = world + p.name + ".fsh";
    if (!files.has(fs)) return false;
    Library& l = library();
    Both both;
    const bool each = p.kind == LAND || p.kind == WATER;
    std::string text[2];
    for (int f = 0; f < 2; f++) {
      const std::string from = f ? fs : vs;
      std::string s = markTargets(include(from));
      try {
        s = l.run("#version 460\n" + defines + s, f, from, true);
      } catch (const std::exception& e) { throw std::runtime_error(from + ": " + e.what()); }
      if (f) {
        static const std::regex MIP(R"((colortex|gaux)(\d+)MipmapEnabled\s*=\s*true)");
        for (std::sregex_iterator i(s.begin(), s.end(), MIP), e; i != e; ++i)
          p.mips.insert(std::stoi((*i)[2]) + ((*i)[1] == "gaux" ? 3 : 0));
      }
      if (each)
        s = std::regex_replace(s, std::regex(R"(const\s+float\s+shadowDistance\s*=\s*[\d.]+)"),
                               "const float shadowDistance = 100000.0");
      s = std::regex_replace(s, std::regex(R"(const\s+float\s+sunPathRotation\s*=\s*-?\s*[\d.]+)"),
                             "const float sunPathRotation = 0.0");
      wanted.clear();
      declared.clear();
      ownOuts = false;
      std::string b = body(s, f, p.kind, both, p);
      // a point has no neighbours to compare itself with: how the surface lies is known all the same
      if (each && f) b = std::regex_replace(b, std::regex(R"(\b(dFd[xy])\s*\()"), "atomics_$1(");
      // nor can a point tell how fine a copy of a picture to take: far waves from the finest would only be grain
      if (p.kind == WATER && f) b = std::regex_replace(b, std::regex(R"(\btexture\s*\()"), "atomics_soft(");
      if (p.kind == LAND) {
        if (!f) halved = b.find("ownscale") != std::string::npos;
        else litLate = b.find("atomics_shadow") == std::string::npos;
      }
      const bool late = p.kind == SCREEN && f && litLate;
      // rounding can take a number just past what these are made for, which would spoil the pixel and in time those round it
      std::string head =
          "#version 460\n#define atomics_sqrt(x) sqrt(max(x, 0.0))\n#define atomics_inversesqrt(x) inversesqrt(max(x, 1e-30))\n"
          "#define atomics_pow(x, y) pow(max(x, 1e-30), y)\n"
          "#define atomics_acos(x) acos(clamp(x, -1.0, 1.0))\n#define atomics_asin(x) asin(clamp(x, -1.0, 1.0))\n";
      mine("float", "viewWidth");
      mine("float", "viewHeight");
      mine("mat4", "gbufferModelView");
      mine("mat4", "gbufferProjection");
      if (!f) {
        mine("mat4", "gbufferModelViewInverse");
        mine("mat4", "atomics_FromView");
        mine("vec4", "atomics_Kinds");
        mine("vec4", "atomics_Tint");
      }
      head += uniformBlock();
      if (each || late) head += own(p, "atomics_way");
      if (each) head += std::string("layout(location = 27) flat ") + (f ? "in" : "out") + " vec3 atomics_Lies;\n";
      if (p.kind == WATER)
        head += f ? "layout(location = 26) flat in float atomics_Fine;\n"
                    "vec4 atomics_soft(sampler2D s, vec2 p) { return textureLod(s, p, atomics_Fine); }\n"
                    "vec4 atomics_soft(sampler2D s, vec2 p, float l) { return textureLod(s, p, atomics_Fine + l); }\n"
                    "vec4 atomics_soft(sampler3D s, vec3 p) { return textureLod(s, p, 0.0); }\n"
                  : "layout(location = 26) flat out float atomics_Fine;\n";
      if (each && f)
        head +=
            "vec3 atomics_across() { return normalize(cross(vec3(0.0, 1.0, 0.0), atomics_Lies) + vec3(1e-4, 0.0, 0.0)) * 0.01; "
            "}\n"
            "vec3 atomics_dFdx(vec3 v) { return atomics_across(); }\nvec3 atomics_dFdy(vec3 v) { return cross(atomics_Lies, "
            "atomics_across()); }\n"
            "vec2 atomics_dFdx(vec2 v) { return vec2(1.0 / viewWidth, 0.0); }\nvec2 atomics_dFdy(vec2 v) { return vec2(0.0, 1.0 "
            "/ viewHeight); }\n"
            "float atomics_dFdx(float v) { return 0.0; }\nfloat atomics_dFdy(float v) { return 0.0; }\n"
            "vec4 atomics_dFdx(vec4 v) { return vec4(0.0); }\nvec4 atomics_dFdy(vec4 v) { return vec4(0.0); }\n";
      if (each && !f) head += own(p, "atomics_depth") + own(p, "atomics_wet");
      head += shadows(each, !f, late, halved) +
              "const struct { vec4 color; float density, start, end, scale; } atomics_Fog = { vec4(0.6, 0.75, 1.0, 1.0), 0.0, "
              "1e5, 2e5, 1e-5 };\n";
      if (!f)
        head +=
            "vec4 atomics_Vertex, atomics_Color, atomics_FrontColor, atomics_Tangent, atomics_MultiTexCoord[8];\nvec3 "
            "atomics_Normal;\n"
            "float atomics_Block = -1.0, atomics_FogFragCoord;\nmat4 atomics_ModelView, atomics_Projection, "
            "atomics_TextureMatrix[8];\n"
            "vec4 atomics_ftransform() { return atomics_Projection * atomics_ModelView * atomics_Vertex; }\n";
      else {
        if (p.into.empty()) p.into = { 0 };
        head += "float atomics_FogFragCoord = 0.0;\n";
        head += p.kind == SCREEN ? "const mat4 atomics_ModelView = mat4(1.0), atomics_Projection = mat4(1.0);\n"
                                 : "#define atomics_ModelView gbufferModelView\n#define atomics_Projection gbufferProjection\n";
        head +=
            "const mat4 atomics_TextureMatrix[8] = mat4[8](mat4(1.0), mat4(1.0), mat4(1.0), mat4(1.0), mat4(1.0), mat4(1.0), "
            "mat4(1.0), mat4(1.0));\n";
        if (!ownOuts) head += "layout(location = 0) out vec4 atomics_out[" + std::to_string(p.into.size()) + "];\n";
      }
      text[f] = head + b + "\n" +
                (f                                   ? "void main() { atomics_main(); }\n"
                 : p.kind == SCREEN || p.kind == SKY ? screenMain(p.kind)
                                                     : pointMain(p.kind));
    }
    p.vertex = text[0];
    p.fragment = text[1];
    return true;
  }

  std::string screenMain(Kind kind) const {
    return "void main() {\n"
           "  const vec2 atomics_p = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);\n"
           "  atomics_Vertex = vec4(atomics_p, 0.0, 1.0);\n"
           "  atomics_Normal = vec3(0.0, 0.0, 1.0);\n" +
           std::string(kind == SKY ? "  atomics_Color = vec4(atomics_Tint.rgb, 1.0);\n" : "  atomics_Color = vec4(1.0);\n") +
           "  atomics_Tangent = vec4(1.0, 0.0, 0.0, 1.0);\n"
           "  atomics_ModelView = mat4(1.0);\n"
           "  atomics_Projection = mat4(2.0, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 0.0, -1.0, 0.0, -1.0, -1.0, 0.0, 1.0);\n"
           "  for (int i = 0; i < 8; i++) {\n    atomics_TextureMatrix[i] = mat4(1.0);\n    atomics_MultiTexCoord[i] = "
           "vec4(atomics_p, 0.0, 1.0);\n  }\n" +
           start_ + "  atomics_main();\n  gl_Position.z = gl_Position.w;\n}\n";
  }

  // one point for each pixel
  std::string pointMain(Kind kind) const {
    return "void main() {\n"
           "  const ivec2 atomics_size = ivec2(viewWidth, viewHeight), atomics_at = ivec2(gl_VertexIndex % atomics_size.x, "
           "gl_VertexIndex / atomics_size.x);\n"
           "  const ivec2 atomics_from = ivec2(atomics_at.x, atomics_size.y - 1 - atomics_at.y);\n"
           "  const vec2 atomics_uv = (vec2(atomics_at) + 0.5) / vec2(atomics_size);\n"
           "  gl_PointSize = 1.0;\n"
           "  const float atomics_d = texelFetch(atomics_depth, atomics_from, 0).r;\n"
           "  const vec4 atomics_n = texelFetch(atomics_way, atomics_from, 0), atomics_w = texelFetch(atomics_wet, atomics_from, "
           "0);\n" +
           std::string(kind == WATER ? "  if (atomics_d <= 0.0 || atomics_w.x <= 0.0) {\n" : "  if (atomics_d <= 0.0) {\n") +
           "    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n    return;\n  }\n"
           // x: metres in front of the eye for a depth of 1; y, z: half the picture's width and height a metre away
           "  vec3 atomics_v = vec3((atomics_uv * 2.0 - 1.0) * atomics_FromView[0].yz, -1.0) * (atomics_FromView[0].x / "
           "atomics_d);\n" +
           std::string(kind == LAND ? "  atomics_v *= 1.0 + atomics_w.x / length(atomics_v);\n" : "") +
           "  atomics_ModelView = gbufferModelView;\n  atomics_Projection = gbufferProjection;\n"
           "  atomics_Vertex = vec4(mat3(gbufferModelViewInverse) * atomics_v, 1.0);\n" +
           std::string(kind == LAND ? "  atomics_Normal = mat3(atomics_FromView[1].xyz, atomics_FromView[2].xyz, "
                                      "atomics_FromView[3].xyz) * normalize(atomics_n.xyz + vec3(0.0, 1e-5, 0.0));\n"
                                      "  atomics_Color = vec4(1.0);\n"
                                      "  atomics_Block = atomics_Kinds[int(atomics_w.y + 0.5)];\n"
                                    : "  atomics_Normal = vec3(0.0, 1.0, 0.0);\n  atomics_Color = atomics_Tint;\n  atomics_Block "
                                      "= atomics_Kinds.w;\n") +
           "  atomics_Tangent = vec4(normalize(cross(atomics_Normal, vec3(0.0, 0.0, 1.0)) + vec3(1e-4, 0.0, 0.0)), 1.0);\n"
           "  for (int i = 0; i < 8; i++) {\n    atomics_TextureMatrix[i] = mat4(1.0);\n    atomics_MultiTexCoord[i] = vec4(0.0, "
           "0.0, 0.0, 1.0);\n  }\n"
           "  atomics_TextureMatrix[1] = atomics_TextureMatrix[2] = mat4(0.00390625, 0.0, 0.0, 0.0, 0.0, 0.00390625, 0.0, 0.0, "
           "0.0, 0.0, 1.0, 0.0, 0.03125, 0.03125, 0.0, 1.0);\n"
           "  atomics_MultiTexCoord[0] = vec4(atomics_uv.x, 1.0 - atomics_uv.y, 0.0, 1.0);\n"
           "  atomics_MultiTexCoord[1] = atomics_MultiTexCoord[2] = vec4(atomics_w.z * 240.0, atomics_w.w * 240.0, 0.0, 1.0);\n" +
           start_ +
           "  atomics_main();\n"
           "  atomics_Lies = normalize(mat3(gbufferModelView) * atomics_Normal);\n" +
           // the size of a pixel on the water, against waves of about a hand, along the view where it is longest
           std::string(kind == WATER ? "  const float atomics_far = length(atomics_v);\n"
                                       "  atomics_Fine = clamp(log2(12.0 * atomics_far * " +
                                           std::string(halved ? "4.0" : "2.0") +
                                           " * atomics_FromView[0].z / viewHeight / max(abs(dot(atomics_Lies, atomics_v)) / "
                                           "atomics_far, 0.01)), 0.0, 4.5);\n"
                                     : "") +
           "  const vec4 atomics_c = gbufferProjection * vec4(atomics_v, 1.0);\n"
           "  const float atomics_z = clamp(atomics_c.z / atomics_c.w * 0.5 + 0.5, 0.0, 0.9999999);\n" +
           (halved
                ? "  // four of ours lie in one of its pixels: the one nearest its middle, which its own trembling moves about\n"
                  "  const vec2 atomics_g = gl_Position.xy / gl_Position.w, atomics_f = fract((atomics_g * 0.5 + 0.5) * "
                  "vec2(atomics_size) - 0.05);\n"
                  "  if (any(lessThan(atomics_f, vec2(0.25))) || any(greaterThanEqual(atomics_f, vec2(0.75)))) {\n"
                  "    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n    return;\n  }\n"
                  "  // how far away the surface is in the very middle of that pixel, which at a flat angle can be metres off\n"
                  "  const vec2 atomics_e = atomics_uv * 2.0 - 1.0 + (0.45 - atomics_f) * 4.0 / vec2(atomics_size);\n"
                  "  const vec3 atomics_r = vec3(atomics_e * atomics_FromView[0].yz, -1.0);\n"
                  "  const float atomics_t = clamp(dot(atomics_Lies, atomics_v) / min(dot(atomics_Lies, atomics_r), -1e-5), "
                  "-atomics_v.z * 0.8, -atomics_v.z * 1.25);\n"
                  "  const vec4 atomics_m = gbufferProjection * vec4(atomics_r * atomics_t, 1.0);\n"
                  "  gl_Position = vec4(atomics_g, clamp(atomics_m.z / atomics_m.w * 0.5 + 0.5, 0.0, 0.9999999), 1.0);\n}\n"
                : "  gl_Position = vec4(atomics_uv * 2.0 - 1.0, atomics_z, 1.0);\n}\n");
  }
};

}  // namespace pack
