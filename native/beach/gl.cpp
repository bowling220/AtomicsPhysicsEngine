// The part of Vulkan that the game uses, made of OpenGL 4.6. It stands in for vulkan-1.dll in the way dx12.cpp does.
//
// - Shaders: tools/opengl/translate.py makes SPIR-V as OpenGL reads it; it lies in the program as one resource. A shader is known
//   here by the address of its Vulkan SPIR-V, as in dx12.cpp. What the driver makes of it is kept in a file.
// - Addresses: all buffers of the card are places in one big buffer, the heap, and the address of one is its place there in steps
//   of 16 bytes. Buffers that the processor sees are OpenGL buffers of their own, with a number above HOST as address; the few
//   that shaders use have bindings of their own (opengl::Places).
// - Globals and Planet are uniform blocks. OpenGL lays them out more loosely than C++, so they are copied piece by piece.
// - Commands are noted down and carried out when they are handed in, as Vulkan does it: the processor may still write into the
//   numbers of a frame after its commands were noted.
// - Threads: a context belongs to one thread at a time. Every thread that asks gets its own out of a few that share everything.
// - One queue. No DLSS, no shader packs, no two pixels that share a colour.
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>
#include "gl.h"

bool opengl::on = false;
opengl::Places opengl::at{};

namespace {

typedef ptrdiff_t Size;
typedef struct Sync_* Sync;

// what Windows' own header does not know. All of it is reached through `gl`, for the menu has functions of the same names
#define FUNCTIONS(F)                                                                                                         \
  F(void, CreateBuffers, GLsizei, GLuint*)                                                                                   \
  F(void, DeleteBuffers, GLsizei, const GLuint*)                                                                             \
  F(void, NamedBufferStorage, GLuint, Size, const void*, GLbitfield)                                                         \
  F(void*, MapNamedBufferRange, GLuint, Size, Size, GLbitfield)                                                              \
  F(void, NamedBufferSubData, GLuint, Size, Size, const void*)                                                               \
  F(void, CopyNamedBufferSubData, GLuint, GLuint, Size, Size, Size)                                                          \
  F(void, ClearNamedBufferSubData, GLuint, GLenum, Size, Size, GLenum, GLenum, const void*)                                  \
  F(void, BindBuffer, GLenum, GLuint)                                                                                        \
  F(void, BindBufferBase, GLenum, GLuint, GLuint)                                                                            \
  F(void, BindBufferRange, GLenum, GLuint, GLuint, Size, Size)                                                               \
  F(void, CreateTextures, GLenum, GLsizei, GLuint*)                                                                          \
  F(void, TextureStorage2D, GLuint, GLsizei, GLenum, GLsizei, GLsizei)                                                       \
  F(void, BindTextureUnit, GLuint, GLuint)                                                                                   \
  F(void, BindImageTexture, GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum)                                         \
  F(void, ClearTexImage, GLuint, GLint, GLenum, GLenum, const void*)                                                         \
  F(void, GetTextureSubImage, GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, GLsizei, void*) \
  F(void, CreateSamplers, GLsizei, GLuint*)                                                                                  \
  F(void, SamplerParameteri, GLuint, GLenum, GLint)                                                                          \
  F(void, BindSampler, GLuint, GLuint)                                                                                       \
  F(void, CreateFramebuffers, GLsizei, GLuint*)                                                                              \
  F(void, DeleteFramebuffers, GLsizei, const GLuint*)                                                                        \
  F(void, NamedFramebufferTexture, GLuint, GLenum, GLuint, GLint)                                                            \
  F(void, NamedFramebufferDrawBuffers, GLuint, GLsizei, const GLenum*)                                                       \
  F(void, ClearNamedFramebufferfv, GLuint, GLenum, GLint, const float*)                                                      \
  F(void, BlitNamedFramebuffer, GLuint, GLuint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)  \
  F(void, BindFramebuffer, GLenum, GLuint)                                                                                   \
  F(void, CreateVertexArrays, GLsizei, GLuint*)                                                                              \
  F(void, BindVertexArray, GLuint)                                                                                           \
  F(GLuint, CreateShader, GLenum)                                                                                            \
  F(void, DeleteShader, GLuint)                                                                                              \
  F(void, ShaderBinary, GLsizei, const GLuint*, GLenum, const void*, GLsizei)                                                \
  F(void, SpecializeShader, GLuint, const char*, GLuint, const GLuint*, const GLuint*)                                       \
  F(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, char*)                                                                \
  F(GLuint, CreateProgram, void)                                                                                             \
  F(void, DeleteProgram, GLuint)                                                                                             \
  F(void, AttachShader, GLuint, GLuint)                                                                                      \
  F(void, LinkProgram, GLuint)                                                                                               \
  F(void, UseProgram, GLuint)                                                                                                \
  F(void, ProgramParameteri, GLuint, GLenum, GLint)                                                                          \
  F(void, GetProgramiv, GLuint, GLenum, GLint*)                                                                              \
  F(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, char*)                                                               \
  F(void, GetProgramBinary, GLuint, GLsizei, GLsizei*, GLenum*, void*)                                                       \
  F(void, ProgramBinary, GLuint, GLenum, const void*, GLsizei)                                                               \
  F(void, CreateProgramPipelines, GLsizei, GLuint*)                                                                          \
  F(void, UseProgramStages, GLuint, GLbitfield, GLuint)                                                                      \
  F(void, BindProgramPipeline, GLuint)                                                                                       \
  F(void, DispatchCompute, GLuint, GLuint, GLuint)                                                                           \
  F(void, MemoryBarrier, GLbitfield)                                                                                         \
  F(void, DrawArraysInstancedBaseInstance, GLenum, GLint, GLsizei, GLsizei, GLuint)                                          \
  F(void, MultiDrawArraysIndirect, GLenum, const void*, GLsizei, GLsizei)                                                    \
  F(void, MultiDrawElementsIndirect, GLenum, GLenum, const void*, GLsizei, GLsizei)                                          \
  F(void, ClipControl, GLenum, GLenum)                                                                                       \
  F(void, Enablei, GLenum, GLuint)                                                                                           \
  F(void, Disablei, GLenum, GLuint)                                                                                          \
  F(void, BlendFuncSeparate, GLenum, GLenum, GLenum, GLenum)                                                                 \
  F(void, CreateQueries, GLenum, GLsizei, GLuint*)                                                                           \
  F(void, QueryCounter, GLuint, GLenum)                                                                                      \
  F(void, GetQueryObjectui64v, GLuint, GLenum, uint64_t*)                                                                    \
  F(Sync, FenceSync, GLenum, GLbitfield)                                                                                     \
  F(GLenum, ClientWaitSync, Sync, GLbitfield, uint64_t)                                                                      \
  F(void, DeleteSync, Sync)                                                                                                  \
  F(GLenum, GetGraphicsResetStatus, void)

struct {
#define F(r, n, ...) r(APIENTRY* n)(__VA_ARGS__);
  FUNCTIONS(F)
#undef F
} gl;

enum : GLenum {
  FRAGMENT = 0x8B30,
  VERTEX = 0x8B31,
  COMPUTE = 0x91B9,
  UNIFORM = 0x8A11,
  STORAGE = 0x90D2,
  INDIRECT = 0x8F3F,
  ELEMENTS = 0x8893,
  PACK = 0x88EB,
  COLOR0 = 0x8CE0,
  DEPTH_AT = 0x8D00,
  FRAMEBUFFER = 0x8D40,
  R32UI = 0x8236,
  RED_INTEGER = 0x8D94,
  TIMESTAMP = 0x8E28,
  VRAM_NVIDIA = 0x9048,  // GL_GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX, KiB
  VRAM_AMD = 0x87FC,  // GL_TEXTURE_FREE_MEMORY_ATI, KiB
};

constexpr uint32_t HOST = 0x80000000u;
constexpr UINT64 STEP = 256;  // buffers begin at multiples of it
constexpr int SET = 8, READ = 3;  // pictures of a set: the first three and the last are read, the others written

// ---- contexts

typedef HGLRC(WINAPI* CreateContext_)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* SwapInterval_)(int);
CreateContext_ createContext;
SwapInterval_ swapInterval;
PIXELFORMATDESCRIPTOR format{};
int formatIs = 0;

struct Context {
  HDC dc = nullptr;
  HGLRC rc = nullptr;
  bool free = true;
};

std::mutex contextLock;
std::vector<Context> contexts;  // the first is the one that draws; it is made with a window of its own, and then given the game's
int limits = 0;  // what a buffer that shaders see may measure at most

HDC hidden() {
  HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  HDC d = GetDC(w);
  if (!formatIs) {
    format = { sizeof format, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 24 };
    format.cAlphaBits = 8;
    formatIs = ChoosePixelFormat(d, &format);
  }
  SetPixelFormat(d, formatIs, &format);
  return d;
}

// the context of this thread, for as long as it lives
struct Mine {
  int i = -1;

  ~Mine() {
    if (i <= 0) return;
    wglMakeCurrent(nullptr, nullptr);
    std::lock_guard g(contextLock);
    contexts[i].free = true;
  }
};

thread_local Mine mine;

bool here() {
  if (mine.i >= 0) {
    Context& c = contexts[mine.i];  // the menu, on the same thread as the first one, has its own
    return wglGetCurrentContext() == c.rc || wglMakeCurrent(c.dc, c.rc);
  }
  std::lock_guard g(contextLock);
  for (int i = 0; i < (int)contexts.size(); i++)
    if (contexts[i].free && wglMakeCurrent(contexts[i].dc, contexts[i].rc)) {
      contexts[i].free = false;
      mine.i = i;
      return true;
    }
  fprintf(stderr, "opengl: no context is left for a thread\n");
  return false;
}

bool open() {
  if (!contexts.empty()) return true;
  // the menu draws with OpenGL too, in a context of its own on this thread
  HDC wasDc = wglGetCurrentDC();
  HGLRC was = wglGetCurrentContext();
  HDC d = hidden();
  HGLRC plain = wglCreateContext(d);
  bool good = plain && wglMakeCurrent(d, plain);
  if (good) {
    createContext = (CreateContext_)wglGetProcAddress("wglCreateContextAttribsARB");
    swapInterval = (SwapInterval_)wglGetProcAddress("wglSwapIntervalEXT");
    good = createContext != nullptr;
#define F(r, n, ...) good = (gl.n = (r(APIENTRY*)(__VA_ARGS__))wglGetProcAddress("gl" #n)) != nullptr && good;
    FUNCTIONS(F)
#undef F
  }
  // 4.6, only what is current, and the driver tells when the card has been reset
  const int want[] = { 0x2091, 4, 0x2092, 6, 0x9126, 1, 0x2094, 4, 0x8256, 0x8252, 0 };
  SYSTEM_INFO pc;
  GetSystemInfo(&pc);
  for (int i = 0; good && i < (int)pc.dwNumberOfProcessors + 6; i++) {
    Context c;
    c.dc = i ? hidden() : d;
    c.rc = createContext(c.dc, i ? contexts[0].rc : nullptr, want);
    if (!c.rc) break;
    contexts.push_back(c);
  }
  good = good && contexts.size() > 4;
  if (good) {
    good = wglMakeCurrent(contexts[0].dc, contexts[0].rc);
    if (const char* say = getenv("ATOMICS_GL"))
      fprintf(stderr, "%s %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION)), (void)say;
    glGetIntegerv(0x90DE, &limits);
    if (limits <= 0) limits = 0x7fffffff;
    GLint blocks = 0;
    glGetIntegerv(0x90DD, &blocks);
    good = good && blocks >= 8;
  }
  wglMakeCurrent(nullptr, nullptr);
  if (plain) wglDeleteContext(plain);
  if (was) wglMakeCurrent(wasDc, was);
  if (!good) contexts.clear();
  return good;
}

// ---- the things that Vulkan has handles for

struct Memory {
  UINT64 size;
  uint32_t type;  // 0 on the card, 1 in the computer
  struct Buffer* owner = nullptr;
};

struct Buffer {
  UINT64 size = 0, at = 0;  // at: where in the heap
  GLuint own = 0;  // of the processor's: the buffer itself
  uint32_t number = 0;
  char* map = nullptr;
  GLuint block = 0;  // for Globals and Planet: the uniform block made of it
  UINT64 made = 0;  // for which hand-in
};

struct Picture {
  GLuint t = 0;
  GLenum format;
  int w, h;
};

struct View {
  Picture* p;
};

struct Set {
  Picture* p[SET] = {};
  bool store[SET] = {};
};

struct Shader {
  const uint32_t* code;
};

struct Pipe {
  GLuint compute = 0, vertex = 0, fragment = 0, both = 0;
  GLenum how = GL_TRIANGLES;
  bool blend = false, colour = true, depth = false, writes = false;
  GLenum test = GL_ALWAYS;
  int into = 1;
};

struct Fence {
  Sync s = nullptr;
};

struct Stamps {
  std::vector<GLuint> q;
  std::vector<char> set;
};

struct Swap {
  std::vector<Picture*> p;
  HWND window;
  uint32_t w, h, next = 0;
  int interval;
};

struct Surface {
  HWND hwnd;
};

struct Commands {
  std::vector<std::function<void()>> all;
};

template <class T, class H>
T* to(H h) {
  return (T*)h;
}

template <class T>
VkResult list(uint32_t* n, T* to, const std::vector<T>& all) {
  if (!to) *n = (uint32_t)all.size();
  else {
    *n = std::min(*n, (uint32_t)all.size());
    std::copy_n(all.begin(), *n, to);
  }
  return VK_SUCCESS;
}

VkResult state() {
  static bool lost = false;
  lost = lost || gl.GetGraphicsResetStatus();
  return lost ? VK_ERROR_DEVICE_LOST : VK_SUCCESS;
}

// for finding faults (environment: ATOMICS_CHECK=1)
void check(const char* what) {
  static const bool on = getenv("ATOMICS_CHECK") != nullptr;
  static int said = 0;
  if (on)
    while (const GLenum e = glGetError())
      if (++said <= 30) fprintf(stderr, "validation: opengl %04x after %s\n", e, what);
      else break;
}

// ---- the heap: one buffer that grows. An address stays right when it does

std::mutex lock;  // for the lists; pipelines are made by many threads, the rest by one
GLuint heap = 0;
UINT64 heapSize = 0;
std::map<UINT64, UINT64> gaps;  // where, how long
std::vector<Buffer*> hosts;  // by number; an empty place is free

bool grow(UINT64 need) {
  const UINT64 most = (UINT64)limits & ~(STEP - 1);
  UINT64 want = std::min(std::max<UINT64>(need, heapSize + (128ull << 20)), most);
  if (want < need) return false;
  GLuint b;
  while (glGetError()) {}
  gl.CreateBuffers(1, &b);
  gl.NamedBufferStorage(b, (Size)want, nullptr, 0x0100 /* GL_DYNAMIC_STORAGE_BIT */);
  if (glGetError()) {
    gl.DeleteBuffers(1, &b);
    return false;
  }
  if (heap) {
    gl.MemoryBarrier(~0u);
    gl.CopyNamedBufferSubData(heap, b, 0, 0, (Size)heapSize);
    glFinish();
    gl.DeleteBuffers(1, &heap);
  } else {  // what has no address is address 0: nothing but zeros
    const uint32_t none = 0;
    gl.ClearNamedBufferSubData(b, R32UI, 0, STEP, RED_INTEGER, GL_UNSIGNED_INT, &none);
    heapSize = STEP;
  }
  auto last = gaps.empty() ? gaps.end() : std::prev(gaps.end());
  if (last != gaps.end() && last->first + last->second == heapSize) last->second += want - heapSize;
  else gaps[heapSize] = want - heapSize;
  heap = b;
  heapSize = want;
  return true;
}

bool take(Buffer* b) {
  const UINT64 n = (b->size + STEP - 1) & ~(STEP - 1);
  for (int turn = 0; turn < 2; turn++) {
    for (auto i = gaps.begin(); i != gaps.end(); ++i)
      if (i->second >= n) {
        b->at = i->first;
        const UINT64 rest = i->second - n;
        gaps.erase(i);
        if (rest) gaps[b->at + n] = rest;
        return true;
      }
    if (!turn && !grow(heapSize + n)) return false;
  }
  return false;
}

void giveBack(Buffer* b) {
  const UINT64 n = (b->size + STEP - 1) & ~(STEP - 1);
  auto i = gaps.emplace(b->at, n).first;
  auto next = std::next(i);
  if (next != gaps.end() && i->first + i->second == next->first) {
    i->second += next->second;
    gaps.erase(next);
  }
  if (i != gaps.begin())
    if (auto was = std::prev(i); was->first + was->second == i->first) {
      was->second += i->second;
      gaps.erase(i);
    }
}

GLuint of(const Buffer* b) { return b->own ? b->own : heap; }

Buffer* hostAt(uint32_t address) {
  std::lock_guard g(lock);
  const uint32_t i = address & ~HOST;
  return (address & HOST) && i < hosts.size() ? hosts[i] : nullptr;
}

// ---- what is being carried out

struct Piece {
  int from, to, bytes;
};

#include "gl_layout.inc"

UINT64 handIn = 0;  // how many times commands have been handed in
GLuint pushes = 0, vao = 0, sampler = 0, indexes = 0;
UINT64 indexSize = 0;
char* pushMap = nullptr;
constexpr UINT64 PUSHES = 8 << 20;  // enough for some frames
UINT64 pushAt = 0;
Pipe* now = nullptr;  // the drawing pipeline
Pipe* nowCompute = nullptr;
Buffer* indexOf = nullptr;

template <size_t N>
void block(Buffer* b, GLuint where, const Piece (&all)[N], int bytes) {
  if (!b || !b->map) return;
  if (!b->block) {
    gl.CreateBuffers(1, &b->block);
    gl.NamedBufferStorage(b->block, bytes, nullptr, 0x0100);
  }
  if (b->made != handIn) {
    static std::vector<char> loose;
    loose.assign(bytes, 0);
    for (const Piece& p : all) memcpy(loose.data() + p.to, b->map + p.from, p.bytes);
    gl.NamedBufferSubData(b->block, 0, bytes, loose.data());
    b->made = handIn;
  }
  gl.BindBufferBase(UNIFORM, where, b->block);
}

void push(const uint32_t* p) {
  static uint32_t last = 0;
  static UINT64 lastIn = 0;
  if (p[0] != last || lastIn != handIn) {
    last = p[0];
    lastIn = handIn;
    Buffer* g = hostAt(p[0]);
    if (!g || !g->map) return;
    block(g, 10, GLOBALS_, GLOBALS_SIZE);
    auto the = [&](size_t at) {
      uint32_t a;
      memcpy(&a, g->map + at, 4);
      return hostAt(a);
    };
    block(the(opengl::at.planet), 11, PLANET_, PLANET_SIZE);
    const std::pair<GLuint, size_t> own[] = {
      { 3, opengl::at.out }, { 4, opengl::at.gear }, { 5, opengl::at.ui }, { 6, opengl::at.state }, { 7, opengl::at.in }
    };
    for (auto& o : own)
      if (Buffer* b = the(o.second)) gl.BindBufferBase(STORAGE, o.first, b->own);
  }
  if (pushAt + 256 > PUSHES) pushAt = 0;
  memcpy(pushMap + pushAt, p, 40);
  gl.BindBufferRange(UNIFORM, 12, pushes, (Size)pushAt, 48);
  pushAt += 256;
}

std::map<std::vector<GLuint>, GLuint> frames;  // by the pictures that are drawn into, depth first

GLuint frame(const std::vector<Picture*>& colours, Picture* depth) {
  std::vector<GLuint> key{ depth ? depth->t : 0 };
  for (Picture* p : colours) key.push_back(p->t);
  GLuint& f = frames[key];
  if (f) return f;
  gl.CreateFramebuffers(1, &f);
  std::vector<GLenum> into;
  for (size_t i = 0; i < colours.size(); i++) {
    into.push_back(COLOR0 + (GLenum)i);
    gl.NamedFramebufferTexture(f, into.back(), colours[i]->t, 0);
  }
  if (depth) gl.NamedFramebufferTexture(f, DEPTH_AT, depth->t, 0);
  gl.NamedFramebufferDrawBuffers(f, (GLsizei)into.size(), into.data());
  return f;
}

// a picture that is gone takes its frames along: its name may be given to another one
std::vector<GLuint> gone;

VkResult idle() {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  glFinish();
  return state();
}

// ---- Vulkan: the program, the card, the device

VkResult VKAPI_CALL CreateInstance(const VkInstanceCreateInfo*, const VkAllocationCallbacks*, VkInstance* i) {
  if (!open()) return VK_ERROR_INCOMPATIBLE_DRIVER;
  *i = (VkInstance)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL EnumerateInstanceExtensionProperties(const char*, uint32_t* n, VkExtensionProperties* e) {
  return list(n, e, {});
}

VkResult VKAPI_CALL CreateWin32SurfaceKHR(VkInstance, const VkWin32SurfaceCreateInfoKHR* c, const VkAllocationCallbacks*,
                                          VkSurfaceKHR* s) {
  *s = (VkSurfaceKHR) new Surface{ c->hwnd };
  return VK_SUCCESS;
}

VkResult VKAPI_CALL EnumeratePhysicalDevices(VkInstance, uint32_t* n, VkPhysicalDevice* d) {
  return list(n, d, { (VkPhysicalDevice)1 });
}

void VKAPI_CALL GetPhysicalDeviceProperties(VkPhysicalDevice, VkPhysicalDeviceProperties* p) {
  *p = {};
  if (!here()) return;
  const std::string who = (const char*)glGetString(GL_VENDOR);
  p->apiVersion = VK_API_VERSION_1_3;
  p->vendorID = who.find("NVIDIA") != who.npos ? 0x10DE : who.find("Intel") != who.npos ? 0x8086 : 0x1002;
  p->deviceType = p->vendorID == 0x8086 ? VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU : VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
  strncpy(p->deviceName, (const char*)glGetString(GL_RENDERER), sizeof p->deviceName - 1);
  p->limits.timestampPeriod = 1;
}

void VKAPI_CALL GetPhysicalDeviceMemoryProperties(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* m) {
  *m = {};
  GLint kb[4] = {};
  if (here()) {
    while (glGetError()) {}
    glGetIntegerv(VRAM_NVIDIA, kb);
    if (glGetError() || !kb[0]) glGetIntegerv(VRAM_AMD, kb);
    while (glGetError()) {}
  }
  MEMORYSTATUSEX pc{ sizeof pc };
  GlobalMemoryStatusEx(&pc);
  m->memoryHeapCount = m->memoryTypeCount = 2;
  m->memoryHeaps[0] = { kb[0] > 0 ? (UINT64)kb[0] << 10 : 2ull << 30, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT };
  m->memoryHeaps[1] = { pc.ullTotalPhys / 2, 0 };
  m->memoryTypes[0] = { VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0 };
  m->memoryTypes[1] = {
    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, 1
  };
}

void VKAPI_CALL GetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice, uint32_t* n, VkQueueFamilyProperties* q) {
  VkQueueFamilyProperties one{ VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT, 1, 64, { 1, 1, 1 } };
  list(n, q, { one });
}

VkResult VKAPI_CALL GetPhysicalDeviceSurfaceSupportKHR(VkPhysicalDevice, uint32_t, VkSurfaceKHR, VkBool32* can) {
  *can = VK_TRUE;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL EnumerateDeviceExtensionProperties(VkPhysicalDevice, const char*, uint32_t* n, VkExtensionProperties* e) {
  VkExtensionProperties one{};
  strcpy(one.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
  return list(n, e, { one });
}

void VKAPI_CALL GetPhysicalDeviceFeatures2(VkPhysicalDevice, VkPhysicalDeviceFeatures2*) {}

VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice, const VkDeviceCreateInfo*, const VkAllocationCallbacks*, VkDevice* d) {
  if (!here()) return VK_ERROR_INITIALIZATION_FAILED;
  gl.CreateVertexArrays(1, &vao);
  gl.CreateSamplers(1, &sampler);
  gl.SamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  gl.SamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_S, 0x812F);
  gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_T, 0x812F);
  const GLbitfield ways = 0x0002 | 0x0040 | 0x0080;  // written, mapped for good, seen at once
  gl.CreateBuffers(1, &pushes);
  gl.NamedBufferStorage(pushes, PUSHES, nullptr, ways);
  pushMap = (char*)gl.MapNamedBufferRange(pushes, 0, PUSHES, ways);
  if (!pushMap || !grow(256ull << 20)) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
  hosts.assign(1, nullptr);
  check("the start");
  *d = (VkDevice)1;
  return VK_SUCCESS;
}

void VKAPI_CALL GetDeviceQueue(VkDevice, uint32_t, uint32_t, VkQueue* q) { *q = (VkQueue)1; }

VkResult VKAPI_CALL DeviceWaitIdle(VkDevice) { return idle(); }

VkResult VKAPI_CALL QueueWaitIdle(VkQueue) { return idle(); }

// ---- memory, buffers, pictures

VkResult VKAPI_CALL AllocateMemory(VkDevice, const VkMemoryAllocateInfo* a, const VkAllocationCallbacks*, VkDeviceMemory* m) {
  *m = (VkDeviceMemory) new Memory{ a->allocationSize, a->memoryTypeIndex };
  return VK_SUCCESS;
}

void VKAPI_CALL FreeMemory(VkDevice, VkDeviceMemory m, const VkAllocationCallbacks*) { delete to<Memory>(m); }

VkResult VKAPI_CALL CreateBuffer(VkDevice, const VkBufferCreateInfo* c, const VkAllocationCallbacks*, VkBuffer* b) {
  auto* x = new Buffer;
  x->size = c->size;
  *b = (VkBuffer)x;
  return VK_SUCCESS;
}

void VKAPI_CALL GetBufferMemoryRequirements(VkDevice, VkBuffer b, VkMemoryRequirements* r) {
  *r = { (to<Buffer>(b)->size + STEP - 1) & ~(STEP - 1), STEP, 3 };
}

VkResult VKAPI_CALL BindBufferMemory(VkDevice, VkBuffer b_, VkDeviceMemory m_, VkDeviceSize) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  Buffer* b = to<Buffer>(b_);
  Memory* m = to<Memory>(m_);
  m->owner = b;
  std::lock_guard g(lock);
  if (m->type == 0) return take(b) ? VK_SUCCESS : VK_ERROR_OUT_OF_DEVICE_MEMORY;
  while (glGetError()) {}
  gl.CreateBuffers(1, &b->own);
  const GLbitfield ways = 0x0001 | 0x0002 | 0x0040 | 0x0080;
  gl.NamedBufferStorage(b->own, (Size)((b->size + 15) & ~15ull), nullptr, ways | 0x0100 | 0x0200 /* in the computer */);
  b->map = (char*)gl.MapNamedBufferRange(b->own, 0, (Size)b->size, ways);
  if (!b->map) return VK_ERROR_OUT_OF_HOST_MEMORY;
  for (b->number = 1; b->number < hosts.size() && hosts[b->number]; b->number++) {}
  if (b->number == hosts.size()) hosts.push_back(b);
  else hosts[b->number] = b;
  return VK_SUCCESS;
}

VkDeviceAddress VKAPI_CALL GetBufferDeviceAddress(VkDevice, const VkBufferDeviceAddressInfo* i) {
  const Buffer* b = to<Buffer>(i->buffer);
  return b->own ? HOST | b->number : b->at / 16;
}

VkResult VKAPI_CALL MapMemory(VkDevice, VkDeviceMemory m, VkDeviceSize, VkDeviceSize, VkMemoryMapFlags, void** p) {
  *p = to<Memory>(m)->owner->map;
  return *p ? VK_SUCCESS : VK_ERROR_MEMORY_MAP_FAILED;
}

void VKAPI_CALL DestroyBuffer(VkDevice, VkBuffer b_, const VkAllocationCallbacks*) {
  Buffer* b = to<Buffer>(b_);
  if (!b || !here()) return;
  std::lock_guard g(lock);
  if (b->own) {
    hosts[b->number] = nullptr;
    gl.DeleteBuffers(1, &b->own);
    if (b->block) gl.DeleteBuffers(1, &b->block);
  } else if (b->at) giveBack(b);
  if (indexOf == b) indexOf = nullptr;
  delete b;
}

VkResult VKAPI_CALL CreateImage(VkDevice, const VkImageCreateInfo* c, const VkAllocationCallbacks*, VkImage* i) {
  auto* p = new Picture{ 0, 0, (int)c->extent.width, (int)c->extent.height };
  switch (c->format) {
    case VK_FORMAT_R8G8B8A8_UNORM: p->format = 0x8058; break;
    case VK_FORMAT_R8_UNORM: p->format = 0x8229; break;
    case VK_FORMAT_R16G16B16A16_SFLOAT: p->format = 0x881A; break;
    case VK_FORMAT_R16G16_SFLOAT: p->format = 0x822F; break;
    case VK_FORMAT_D32_SFLOAT: p->format = 0x8CAC; break;
    default: delete p; return VK_ERROR_FORMAT_NOT_SUPPORTED;
  }
  *i = (VkImage)p;
  if (!here()) return VK_ERROR_DEVICE_LOST;
  while (glGetError()) {}
  gl.CreateTextures(GL_TEXTURE_2D, 1, &p->t);
  gl.TextureStorage2D(p->t, 1, p->format, p->w, p->h);
  return glGetError() ? VK_ERROR_OUT_OF_DEVICE_MEMORY : VK_SUCCESS;
}

void VKAPI_CALL GetImageMemoryRequirements(VkDevice, VkImage i, VkMemoryRequirements* r) {
  const Picture* p = to<Picture>(i);
  const int each = p->format == 0x881A ? 8 : p->format == 0x8229 ? 1 : 4;
  *r = { (UINT64)p->w * p->h * each, 65536, 1 };
}

VkResult VKAPI_CALL BindImageMemory(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) { return VK_SUCCESS; }

void drop(Picture* p) {
  if (!p) return;
  std::lock_guard g(lock);
  gone.push_back(p->t);  // not deleted before its frames are (run)
  delete p;
}

void VKAPI_CALL DestroyImage(VkDevice, VkImage i, const VkAllocationCallbacks*) { drop(to<Picture>(i)); }

VkResult VKAPI_CALL CreateImageView(VkDevice, const VkImageViewCreateInfo* c, const VkAllocationCallbacks*, VkImageView* v) {
  *v = (VkImageView) new View{ to<Picture>(c->image) };
  return VK_SUCCESS;
}

void VKAPI_CALL DestroyImageView(VkDevice, VkImageView v, const VkAllocationCallbacks*) { delete to<View>(v); }

// ---- layouts, sets, samplers: there is one of each kind

VkResult VKAPI_CALL CreatePipelineLayout(VkDevice, const VkPipelineLayoutCreateInfo*, const VkAllocationCallbacks*,
                                         VkPipelineLayout* l) {
  *l = (VkPipelineLayout)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL CreateDescriptorSetLayout(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const VkAllocationCallbacks*,
                                              VkDescriptorSetLayout* l) {
  *l = (VkDescriptorSetLayout)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL CreateDescriptorPool(VkDevice, const VkDescriptorPoolCreateInfo*, const VkAllocationCallbacks*,
                                         VkDescriptorPool* p) {
  *p = (VkDescriptorPool)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL CreateSampler(VkDevice, const VkSamplerCreateInfo*, const VkAllocationCallbacks*, VkSampler* s) {
  *s = (VkSampler)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL AllocateDescriptorSets(VkDevice, const VkDescriptorSetAllocateInfo* a, VkDescriptorSet* s) {
  for (uint32_t i = 0; i < a->descriptorSetCount; i++) s[i] = (VkDescriptorSet) new Set;
  return VK_SUCCESS;
}

void VKAPI_CALL UpdateDescriptorSets(VkDevice, uint32_t n, const VkWriteDescriptorSet* w, uint32_t, const VkCopyDescriptorSet*) {
  for (uint32_t i = 0; i < n; i++) {
    Set* s = to<Set>(w[i].dstSet);
    s->p[w[i].dstBinding] = to<View>(w[i].pImageInfo->imageView)->p;
    s->store[w[i].dstBinding] = w[i].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
  }
}

// ---- programs. Many threads come here at once. What the driver made of them is kept by a number made of all that went into it,
// the driver itself too; the game writes it to a file

struct Kept {
  std::mutex m;
  std::map<UINT64, std::pair<GLenum, std::vector<char>>> all;
  std::set<UINT64> used;  // in this run
};

constexpr uint32_t KEPT = 0x314C4741;  // the first word of the file

UINT64 mark(const void* p, size_t n, UINT64 a = 14695981039346656037ull) {
  for (size_t i = 0; i < n; i++) a = (a ^ ((const uint8_t*)p)[i]) * 1099511628211ull;
  return a;
}

VkResult VKAPI_CALL CreatePipelineCache(VkDevice, const VkPipelineCacheCreateInfo* i, const VkAllocationCallbacks*,
                                        VkPipelineCache* c) {
  auto* x = new Kept;
  const char *p = (const char*)i->pInitialData, *end = p + i->initialDataSize;
  uint32_t word = 0;
  if (i->initialDataSize >= 4) memcpy(&word, p, 4), p += 4;
  while (word == KEPT && end - p >= 16) {
    UINT64 k;
    uint32_t form, n;
    memcpy(&k, p, 8);
    memcpy(&form, p + 8, 4);
    memcpy(&n, p + 12, 4);
    p += 16;
    if (n > (size_t)(end - p)) break;
    x->all[k] = { form, std::vector<char>(p, p + n) };
    p += n;
  }
  *c = (VkPipelineCache)x;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL GetPipelineCacheData(VkDevice, VkPipelineCache c, size_t* n, void* to_) {
  Kept* x = to<Kept>(c);
  std::lock_guard g(x->m);
  size_t need = 4;
  for (auto& [k, b] : x->all) need += 16 + b.second.size();
  if (need > (160u << 20)) std::erase_if(x->all, [&](auto& e) { return !x->used.count(e.first); });  // those of older versions
  need = 4;
  for (auto& [k, b] : x->all) need += 16 + b.second.size();
  if (!to_) {
    *n = need;
    return VK_SUCCESS;
  }
  if (*n < need) return VK_INCOMPLETE;
  char* p = (char*)to_;
  memcpy(p, &KEPT, 4);
  p += 4;
  for (auto& [k, b] : x->all) {
    const uint32_t size = (uint32_t)b.second.size();
    memcpy(p, &k, 8);
    memcpy(p + 8, &b.first, 4);
    memcpy(p + 12, &size, 4);
    memcpy(p + 16, b.second.data(), size);
    p += 16 + size;
  }
  *n = need;
  return VK_SUCCESS;
}

// SPIR-V, out of the program: count, then for each its name (48 bytes), offset and size, then all of them
struct Code {
  const uint32_t* p = nullptr;
  uint32_t bytes = 0;
};

Code spirv(const uint32_t* code) {
  static const char* pack = [] {
    HRSRC r = FindResourceW(nullptr, L"GLSPIRV", MAKEINTRESOURCEW(10));
    return r ? (const char*)LockResource(LoadResource(nullptr, r)) : nullptr;
  }();
  std::string want;
  for (auto* n = dx12::names; n->code; n++)
    if (n->code == code) want = n->name;
  if (!pack || want.empty()) return {};
  uint32_t n;
  memcpy(&n, pack, 4);
  for (uint32_t i = 0; i < n; i++) {
    const char* e = pack + 4 + i * 56;
    uint32_t at[2];
    memcpy(at, e + 48, 8);
    if (want == e) return { (const uint32_t*)(pack + at[0]), at[1] };
  }
  return {};
}

GLuint program(VkPipelineCache kept, GLenum kind, const VkPipelineShaderStageCreateInfo& s) {
  if (!here()) return 0;
  const Code c = spirv(to<Shader>(s.module)->code);
  if (!c.p) return 0;
  // the constants that this shader has; OpenGL wants to hear of no others
  std::vector<GLuint> which, value;
  for (uint32_t i = 5; i < c.bytes / 4; i += std::max(1u, c.p[i] >> 16))
    if ((c.p[i] & 0xffff) == 71 && c.p[i + 2] == 1 && s.pSpecializationInfo)
      for (uint32_t k = 0; k < s.pSpecializationInfo->mapEntryCount; k++) {
        const auto& e = s.pSpecializationInfo->pMapEntries[k];
        if (e.constantID != c.p[i + 3]) continue;
        which.push_back(e.constantID);
        value.push_back(*(const uint32_t*)((const char*)s.pSpecializationInfo->pData + e.offset));
      }
  UINT64 k = mark(c.p, c.bytes);
  k = mark(which.data(), which.size() * 4, k);
  k = mark(value.data(), value.size() * 4, k);
  for (GLenum who : { GL_RENDERER, GL_VERSION }) {
    const char* t = (const char*)glGetString(who);
    k = mark(t, strlen(t), k);
  }
  Kept* x = to<Kept>(kept);
  GLuint p = gl.CreateProgram();
  gl.ProgramParameteri(p, 0x8258, 1);  // separable: the two halves of a drawing pipeline are made one by one
  GLint good = 0;
  if (x) {
    std::pair<GLenum, std::vector<char>> b;
    {
      std::lock_guard g(x->m);
      if (auto i = x->all.find(k); i != x->all.end()) b = i->second;
      x->used.insert(k);
    }
    if (!b.second.empty()) {
      gl.ProgramBinary(p, b.first, b.second.data(), (GLsizei)b.second.size());
      gl.GetProgramiv(p, 0x8B82, &good);
      if (good) return p;
    }
  }
  gl.ProgramParameteri(p, 0x8257, 1);  // it will be asked for what it made
  GLuint h = gl.CreateShader(kind);
  gl.ShaderBinary(1, &h, 0x9551, c.p, (GLsizei)c.bytes);
  gl.SpecializeShader(h, "main", (GLuint)which.size(), which.data(), value.data());
  char says[2000] = "";
  gl.GetShaderInfoLog(h, sizeof says, nullptr, says);
  gl.AttachShader(p, h);
  gl.LinkProgram(p);
  gl.DeleteShader(h);
  gl.GetProgramiv(p, 0x8B82, &good);
  if (!good) {
    if (!*says) gl.GetProgramInfoLog(p, sizeof says, nullptr, says);
    fprintf(stderr, "opengl: a shader was refused: %s\n", says);
    gl.DeleteProgram(p);
    return 0;
  }
  GLint n = 0;
  gl.GetProgramiv(p, 0x8741, &n);
  if (x && n > 0) {
    std::pair<GLenum, std::vector<char>> b{ 0, std::vector<char>(n) };
    gl.GetProgramBinary(p, n, nullptr, &b.first, b.second.data());
    std::lock_guard g(x->m);
    x->all[k] = std::move(b);
  }
  glFlush();
  return p;
}

VkResult VKAPI_CALL CreateShaderModule(VkDevice, const VkShaderModuleCreateInfo* c, const VkAllocationCallbacks*,
                                       VkShaderModule* m) {
  *m = (VkShaderModule) new Shader{ c->pCode };
  return VK_SUCCESS;
}

void VKAPI_CALL DestroyShaderModule(VkDevice, VkShaderModule m, const VkAllocationCallbacks*) { delete to<Shader>(m); }

VkResult VKAPI_CALL CreateComputePipelines(VkDevice, VkPipelineCache kept, uint32_t, const VkComputePipelineCreateInfo* c,
                                           const VkAllocationCallbacks*, VkPipeline* p) {
  auto* x = new Pipe;
  x->compute = program(kept, COMPUTE, c->stage);
  *p = x->compute ? (VkPipeline)x : VK_NULL_HANDLE;
  return x->compute ? VK_SUCCESS : VK_ERROR_INITIALIZATION_FAILED;
}

VkResult VKAPI_CALL CreateGraphicsPipelines(VkDevice, VkPipelineCache kept, uint32_t, const VkGraphicsPipelineCreateInfo* c,
                                            const VkAllocationCallbacks*, VkPipeline* p) {
  auto* x = new Pipe;
  x->vertex = program(kept, VERTEX, c->pStages[0]);
  x->fragment = program(kept, FRAGMENT, c->pStages[1]);
  if (c->pInputAssemblyState->topology == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP) x->how = GL_TRIANGLE_STRIP;
  const auto& a = c->pColorBlendState->pAttachments[0];  // the same for all of them
  x->blend = a.blendEnable;
  x->colour = a.colorWriteMask != 0;
  x->into = (int)c->pColorBlendState->attachmentCount;
  const auto& z = *c->pDepthStencilState;
  x->depth = z.depthTestEnable;
  x->writes = z.depthTestEnable && z.depthWriteEnable;
  x->test = GL_NEVER + z.depthCompareOp;  // the same order in both
  const bool good = x->vertex && x->fragment;
  *p = good ? (VkPipeline)x : VK_NULL_HANDLE;
  return good ? VK_SUCCESS : VK_ERROR_INITIALIZATION_FAILED;
}

void VKAPI_CALL DestroyPipeline(VkDevice, VkPipeline p, const VkAllocationCallbacks*) {
  Pipe* x = to<Pipe>(p);
  if (!x || !here()) return;
  for (GLuint g : { x->compute, x->vertex, x->fragment })
    if (g) gl.DeleteProgram(g);
  delete x;
}

// ---- commands: noted down

VkResult VKAPI_CALL CreateCommandPool(VkDevice, const VkCommandPoolCreateInfo*, const VkAllocationCallbacks*, VkCommandPool* p) {
  *p = (VkCommandPool)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL AllocateCommandBuffers(VkDevice, const VkCommandBufferAllocateInfo* a, VkCommandBuffer* to) {
  for (uint32_t i = 0; i < a->commandBufferCount; i++) to[i] = (VkCommandBuffer) new Commands;
  return VK_SUCCESS;
}

void VKAPI_CALL FreeCommandBuffers(VkDevice, VkCommandPool, uint32_t n, const VkCommandBuffer* all) {
  for (uint32_t i = 0; i < n; i++) delete to<Commands>(all[i]);
}

VkResult VKAPI_CALL BeginCommandBuffer(VkCommandBuffer c, const VkCommandBufferBeginInfo*) {
  to<Commands>(c)->all.clear();
  return VK_SUCCESS;
}

VkResult VKAPI_CALL EndCommandBuffer(VkCommandBuffer) { return VK_SUCCESS; }

template <class T>
void note(VkCommandBuffer c, T t) {
  to<Commands>(c)->all.emplace_back(std::move(t));
}

struct Push {
  uint32_t v[10];
};

void VKAPI_CALL CmdPushConstants(VkCommandBuffer c, VkPipelineLayout, VkShaderStageFlags, uint32_t, uint32_t n, const void* p) {
  Push x{};
  memcpy(x.v, p, std::min<size_t>(n, sizeof x.v));
  note(c, [x] { push(x.v); });
}

void use(Pipe* p) {
  if (p->compute) {
    nowCompute = p;
    return;
  }
  now = p;
  if (!p->both) {
    gl.CreateProgramPipelines(1, &p->both);
    gl.UseProgramStages(p->both, 1, p->vertex);
    gl.UseProgramStages(p->both, 2, p->fragment);
  }
  if (p->blend) glEnable(GL_BLEND);
  else glDisable(GL_BLEND);
  const GLboolean c = p->colour;
  glColorMask(c, c, c, c);
  if (p->depth) glEnable(GL_DEPTH_TEST);
  else glDisable(GL_DEPTH_TEST);
  glDepthFunc(p->test);
  glDepthMask(p->writes);
}

void VKAPI_CALL CmdBindPipeline(VkCommandBuffer c, VkPipelineBindPoint, VkPipeline p) {
  note(c, [p = to<Pipe>(p)] { use(p); });
}

void VKAPI_CALL CmdBindDescriptorSets(VkCommandBuffer c, VkPipelineBindPoint, VkPipelineLayout, uint32_t, uint32_t,
                                      const VkDescriptorSet* s, uint32_t, const uint32_t*) {
  note(c, [s = *to<Set>(*s)] {
    for (int i = 0; i < SET; i++) {
      if (!s.p[i]) continue;
      if (s.store[i]) gl.BindImageTexture(i, s.p[i]->t, 0, GL_FALSE, 0, 0x88BA, s.p[i]->format);
      else {
        gl.BindTextureUnit(i, s.p[i]->t);
        gl.BindSampler(i, sampler);
      }
    }
  });
}

void VKAPI_CALL CmdDispatch(VkCommandBuffer c, uint32_t x, uint32_t y, uint32_t z) {
  note(c, [=] {
    if (!nowCompute) return;
    gl.UseProgram(nowCompute->compute);
    gl.DispatchCompute(x, y, z);
  });
}

void VKAPI_CALL CmdPipelineBarrier2(VkCommandBuffer c, const VkDependencyInfo*) {
  // everything but the buffer that is mapped for good, which run() sees to
  note(c, [] { gl.MemoryBarrier(~0u); });
}

void VKAPI_CALL CmdFillBuffer(VkCommandBuffer c, VkBuffer b, VkDeviceSize, VkDeviceSize, uint32_t v) {
  note(c, [=, b = to<Buffer>(b)] {
    gl.ClearNamedBufferSubData(of(b), R32UI, (Size)b->at, (Size)(b->size & ~3ull), RED_INTEGER, GL_UNSIGNED_INT, &v);
  });
}

void VKAPI_CALL CmdCopyBuffer(VkCommandBuffer c, VkBuffer a, VkBuffer b, uint32_t n, const VkBufferCopy* k) {
  note(c, [a = to<Buffer>(a), b = to<Buffer>(b), all = std::vector<VkBufferCopy>(k, k + n)] {
    for (auto& k : all)
      gl.CopyNamedBufferSubData(of(a), of(b), Size(a->at + k.srcOffset), Size(b->at + k.dstOffset), (Size)k.size);
  });
}

// ---- drawing. A picture has its first row at the top, as in Vulkan; only the window is upside down (QueuePresentKHR)

void VKAPI_CALL CmdBeginRendering(VkCommandBuffer c, const VkRenderingInfo* r) {
  struct Into {
    std::vector<Picture*> p;
    std::vector<VkClearColorValue> v;
    std::vector<char> clear;
    Picture* depth = nullptr;
    bool clearDepth = false;
    float empty = 0;
  } x;

  for (uint32_t i = 0; i < r->colorAttachmentCount; i++) {
    const auto& a = r->pColorAttachments[i];
    x.p.push_back(to<View>(a.imageView)->p);
    x.v.push_back(a.clearValue.color);
    x.clear.push_back(a.loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR);
  }
  if (const auto* a = r->pDepthAttachment) {
    x.depth = to<View>(a->imageView)->p;
    x.clearDepth = a->loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR;
    x.empty = a->clearValue.depthStencil.depth;
  }
  note(c, [x] {
    const GLuint f = frame(x.p, x.depth);
    gl.BindFramebuffer(FRAMEBUFFER, f);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(1, 1, 1, 1);
    glDepthMask(1);
    for (size_t i = 0; i < x.p.size(); i++)
      if (x.clear[i]) gl.ClearNamedFramebufferfv(f, GL_COLOR, (GLint)i, x.v[i].float32);
    if (x.clearDepth) gl.ClearNamedFramebufferfv(f, GL_DEPTH, 0, &x.empty);
    glEnable(GL_SCISSOR_TEST);
    if (now) use(now);
  });
}

void VKAPI_CALL CmdEndRendering(VkCommandBuffer) {}

void VKAPI_CALL CmdSetViewport(VkCommandBuffer c, uint32_t, uint32_t, const VkViewport* v) {
  note(c, [v = *v] { glViewport((int)v.x, (int)v.y, (int)v.width, (int)v.height); });
}

void VKAPI_CALL CmdSetScissor(VkCommandBuffer c, uint32_t, uint32_t, const VkRect2D* s) {
  note(c, [s = *s] { glScissor(s.offset.x, s.offset.y, (int)s.extent.width, (int)s.extent.height); });
}

bool ready() {
  if (!now) return false;
  gl.UseProgram(0);
  gl.BindProgramPipeline(now->both);
  return true;
}

void VKAPI_CALL CmdDraw(VkCommandBuffer c, uint32_t v, uint32_t n, uint32_t fv, uint32_t fi) {
  note(c, [=] {
    if (ready()) gl.DrawArraysInstancedBaseInstance(now->how, fv, v, n, fi);
  });
}

void VKAPI_CALL CmdDrawIndirect(VkCommandBuffer c, VkBuffer b, VkDeviceSize at, uint32_t n, uint32_t by) {
  note(c, [=, b = to<Buffer>(b)] {
    if (!ready()) return;
    gl.BindBuffer(INDIRECT, of(b));
    gl.MultiDrawArraysIndirect(now->how, (const void*)(b->at + at), n, by);
  });
}

void VKAPI_CALL CmdDrawIndexedIndirect(VkCommandBuffer c, VkBuffer b, VkDeviceSize at, uint32_t n, uint32_t by) {
  note(c, [=, b = to<Buffer>(b)] {
    if (!ready()) return;
    gl.BindBuffer(INDIRECT, of(b));
    gl.MultiDrawElementsIndirect(now->how, GL_UNSIGNED_INT, (const void*)(b->at + at), n, by);
  });
}

void VKAPI_CALL CmdBindIndexBuffer(VkCommandBuffer c, VkBuffer b, VkDeviceSize at, VkIndexType) {
  // Indices count from the beginning of the buffer that they lie in, so they get one of their own. The shaders write them once in
  // a frame, before anything is drawn
  note(c, [=, b = to<Buffer>(b)] {
    if (indexOf == b) return;
    const UINT64 n = b->size - at;
    if (indexSize < n) {
      if (indexes) gl.DeleteBuffers(1, &indexes);
      gl.CreateBuffers(1, &indexes);
      gl.NamedBufferStorage(indexes, (Size)n, nullptr, 0);
      indexSize = n;
    }
    gl.CopyNamedBufferSubData(of(b), indexes, Size(b->at + at), 0, (Size)n);
    gl.BindBuffer(ELEMENTS, indexes);
    indexOf = b;
  });
}

// ---- pictures into memory and onto the window

void VKAPI_CALL CmdCopyImageToBuffer(VkCommandBuffer c, VkImage i, VkImageLayout, VkBuffer b, uint32_t,
                                     const VkBufferImageCopy* k) {
  note(c, [p = to<Picture>(i), b = to<Buffer>(b), w = (int)k->imageExtent.width, h = (int)k->imageExtent.height] {
    gl.BindBuffer(PACK, of(b));
    gl.GetTextureSubImage(p->t, 0, 0, 0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, w * h * 4, (void*)b->at);
    gl.BindBuffer(PACK, 0);
  });
}

void VKAPI_CALL CmdClearColorImage(VkCommandBuffer c, VkImage i, VkImageLayout, const VkClearColorValue* v, uint32_t,
                                   const VkImageSubresourceRange*) {
  note(c, [p = to<Picture>(i), v = *v] { gl.ClearTexImage(p->t, 0, GL_RGBA, GL_FLOAT, v.float32); });
}

void VKAPI_CALL CmdBlitImage(VkCommandBuffer c, VkImage a, VkImageLayout, VkImage b, VkImageLayout, uint32_t,
                             const VkImageBlit* k, VkFilter) {
  note(c, [a = to<Picture>(a), b = to<Picture>(b), k = *k] {
    const auto &s = k.srcOffsets, &t = k.dstOffsets;
    glDisable(GL_SCISSOR_TEST);
    glColorMask(1, 1, 1, 1);
    const bool same = s[1].x - s[0].x == t[1].x - t[0].x && s[1].y - s[0].y == t[1].y - t[0].y;
    gl.BlitNamedFramebuffer(frame({ a }, nullptr), frame({ b }, nullptr), s[0].x, s[0].y, s[1].x, s[1].y, t[0].x, t[0].y, t[1].x,
                            t[1].y, GL_COLOR_BUFFER_BIT, same ? GL_NEAREST : GL_LINEAR);
    glEnable(GL_SCISSOR_TEST);
  });
}

// ---- time stamps

VkResult VKAPI_CALL CreateQueryPool(VkDevice, const VkQueryPoolCreateInfo* c, const VkAllocationCallbacks*, VkQueryPool* q) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  auto* s = new Stamps;
  s->q.resize(c->queryCount);
  s->set.resize(c->queryCount);
  gl.CreateQueries(TIMESTAMP, (GLsizei)c->queryCount, s->q.data());
  *q = (VkQueryPool)s;
  return VK_SUCCESS;
}

void VKAPI_CALL ResetQueryPool(VkDevice, VkQueryPool, uint32_t, uint32_t) {}

void VKAPI_CALL CmdWriteTimestamp2(VkCommandBuffer c, VkPipelineStageFlags2, VkQueryPool q, uint32_t i) {
  note(c, [s = to<Stamps>(q), i] {
    gl.QueryCounter(s->q[i], TIMESTAMP);
    s->set[i] = 1;
  });
}

VkResult VKAPI_CALL GetQueryPoolResults(VkDevice, VkQueryPool q, uint32_t from, uint32_t n, size_t, void* to_, VkDeviceSize,
                                        VkQueryResultFlags) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  Stamps* s = to<Stamps>(q);
  for (uint32_t i = 0; i < n; i++) {
    uint64_t v = 0;
    if (s->set[from + i]) gl.GetQueryObjectui64v(s->q[from + i], 0x8866, &v);
    ((uint64_t*)to_)[i] = v;
  }
  return VK_SUCCESS;
}

// ---- the queue, and waiting for it. Semaphores are for more queues than one

VkResult VKAPI_CALL CreateSemaphore_(VkDevice, const VkSemaphoreCreateInfo*, const VkAllocationCallbacks*, VkSemaphore* s) {
  *s = (VkSemaphore)1;
  return VK_SUCCESS;
}

void VKAPI_CALL DestroySemaphore(VkDevice, VkSemaphore, const VkAllocationCallbacks*) {}

VkResult VKAPI_CALL CreateFence(VkDevice, const VkFenceCreateInfo*, const VkAllocationCallbacks*, VkFence* f) {
  *f = (VkFence) new Fence;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL ResetFences(VkDevice, uint32_t, const VkFence*) { return VK_SUCCESS; }

VkResult VKAPI_CALL WaitForFences(VkDevice, uint32_t n, const VkFence* f, VkBool32, uint64_t) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  for (uint32_t i = 0; i < n; i++)
    while (Sync s = to<Fence>(f[i])->s) {
      const GLenum r = gl.ClientWaitSync(s, 1, 100000000);
      if (const VkResult w = state()) return w;
      if (r == 0x911B) continue;  // not yet
      if (r == 0x911D) return VK_ERROR_DEVICE_LOST;
      break;
    }
  return VK_SUCCESS;
}

VkResult run(VkCommandBuffer c, VkFence f) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  handIn++;
  {
    std::lock_guard g(lock);
    for (const GLuint t : gone)
      for (auto i = frames.begin(); i != frames.end();)
        if (std::find(i->first.begin(), i->first.end(), t) != i->first.end()) {
          gl.DeleteFramebuffers(1, &i->second);
          i = frames.erase(i);
        } else ++i;
    if (!gone.empty()) glDeleteTextures((GLsizei)gone.size(), gone.data());
    gone.clear();
  }
  gl.BindVertexArray(vao);
  gl.ClipControl(0x8CA1, 0x935F);  // depth from 0 to 1
  gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
  for (GLuint i = 0; i < 3; i++) gl.BindBufferBase(STORAGE, i, heap);  // as vec4, uint and pairs
  now = nowCompute = nullptr;
  indexOf = nullptr;
  for (auto& x : to<Commands>(c)->all) {
    x();
    check(x.target_type().name());
  }
  gl.MemoryBarrier(~0u);  // so that the processor sees what the card wrote
  if (f) {
    Fence* x = to<Fence>(f);
    if (x->s) gl.DeleteSync(x->s);
    x->s = gl.FenceSync(0x9117, 0);
  }
  glFlush();
  return state();
}

VkResult VKAPI_CALL QueueSubmit(VkQueue, uint32_t, const VkSubmitInfo* s, VkFence f) { return run(s->pCommandBuffers[0], f); }

VkResult VKAPI_CALL QueueSubmit2(VkQueue, uint32_t, const VkSubmitInfo2* s, VkFence f) {
  return run(s->pCommandBufferInfos[0].commandBuffer, f);
}

// ---- the window

VkResult VKAPI_CALL GetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice, VkSurfaceKHR s, VkSurfaceCapabilitiesKHR* c) {
  *c = {};
  RECT r{};
  GetClientRect(to<Surface>(s)->hwnd, &r);
  c->currentExtent = { (uint32_t)std::max(0L, r.right), (uint32_t)std::max(0L, r.bottom) };
  c->minImageCount = 2;
  c->maxImageCount = 8;
  c->currentTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL GetPhysicalDeviceSurfaceFormatsKHR(VkPhysicalDevice, VkSurfaceKHR, uint32_t* n, VkSurfaceFormatKHR* f) {
  return list(n, f, { { VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR } });
}

VkResult VKAPI_CALL GetPhysicalDeviceSurfacePresentModesKHR(VkPhysicalDevice, VkSurfaceKHR, uint32_t* n, VkPresentModeKHR* m) {
  return list(n, m, { VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR });
}

VkResult VKAPI_CALL CreateSwapchainKHR(VkDevice, const VkSwapchainCreateInfoKHR* c, const VkAllocationCallbacks*,
                                       VkSwapchainKHR* to_) {
  if (!here() || mine.i) return VK_ERROR_INITIALIZATION_FAILED;
  glFinish();
  auto* s = new Swap;
  s->window = to<Surface>(c->surface)->hwnd;
  s->w = c->imageExtent.width;
  s->h = c->imageExtent.height;
  s->interval = c->presentMode == VK_PRESENT_MODE_FIFO_KHR;
  static HWND shownIn = nullptr;
  if (shownIn != s->window) {  // from now on the context draws there
    HDC d = GetDC(s->window);
    if (!GetPixelFormat(d)) SetPixelFormat(d, formatIs, &format);
    if (!wglMakeCurrent(d, contexts[0].rc)) return VK_ERROR_SURFACE_LOST_KHR;
    contexts[0].dc = d;
    shownIn = s->window;
  }
  if (swapInterval) swapInterval(s->interval);
  for (uint32_t i = 0; i < c->minImageCount; i++) {
    VkImageCreateInfo m{};
    m.format = VK_FORMAT_R8G8B8A8_UNORM;
    m.extent = { s->w, s->h, 1 };
    VkImage one;
    if (const VkResult r = CreateImage(nullptr, &m, nullptr, &one)) return r;
    s->p.push_back(to<Picture>(one));
  }
  *to_ = (VkSwapchainKHR)s;
  return VK_SUCCESS;
}

void VKAPI_CALL DestroySwapchainKHR(VkDevice, VkSwapchainKHR s, const VkAllocationCallbacks*) {
  if (Swap* x = to<Swap>(s)) {
    for (Picture* p : x->p) drop(p);
    delete x;
  }
}

VkResult VKAPI_CALL GetSwapchainImagesKHR(VkDevice, VkSwapchainKHR s, uint32_t* n, VkImage* i) {
  std::vector<VkImage> all;
  for (Picture* p : to<Swap>(s)->p) all.push_back((VkImage)p);
  return list(n, i, all);
}

VkResult VKAPI_CALL AcquireNextImageKHR(VkDevice, VkSwapchainKHR s_, uint64_t, VkSemaphore, VkFence, uint32_t* i) {
  Swap* s = to<Swap>(s_);
  RECT r{};
  GetClientRect(s->window, &r);
  if (r.right > 0 && r.bottom > 0 && ((uint32_t)r.right != s->w || (uint32_t)r.bottom != s->h)) return VK_ERROR_OUT_OF_DATE_KHR;
  *i = s->next++ % s->p.size();
  return VK_SUCCESS;
}

VkResult VKAPI_CALL QueuePresentKHR(VkQueue, const VkPresentInfoKHR* p) {
  if (!here()) return VK_ERROR_DEVICE_LOST;
  Swap* s = to<Swap>(p->pSwapchains[0]);
  const int w = s->w, h = s->h;
  glDisable(GL_SCISSOR_TEST);
  glColorMask(1, 1, 1, 1);
  gl.BlitNamedFramebuffer(frame({ s->p[p->pImageIndices[0]] }, nullptr), 0, 0, 0, w, h, 0, h, w, 0, GL_COLOR_BUFFER_BIT,
                          GL_NEAREST);
  SwapBuffers(contexts[0].dc);
  check("the window");
  return state();
}

PFN_vkVoidFunction VKAPI_CALL GetDeviceProcAddr(VkDevice, const char*) { return nullptr; }

PFN_vkVoidFunction VKAPI_CALL GetInstanceProcAddr(VkInstance, const char*) { return nullptr; }

struct Function {
  const char* name;
  FARPROC f;
};

// the types are checked against Vulkan's own
#define F(n) { "vk" #n, (FARPROC)(PFN_vk##n)n }
const Function ALL[] = {
  F(CreateInstance),
  F(EnumerateInstanceExtensionProperties),
  F(CreateWin32SurfaceKHR),
  F(EnumeratePhysicalDevices),
  F(GetPhysicalDeviceProperties),
  F(GetPhysicalDeviceMemoryProperties),
  F(GetPhysicalDeviceQueueFamilyProperties),
  F(GetPhysicalDeviceSurfaceSupportKHR),
  F(EnumerateDeviceExtensionProperties),
  F(GetPhysicalDeviceFeatures2),
  F(CreateDevice),
  F(GetDeviceQueue),
  F(DeviceWaitIdle),
  F(QueueWaitIdle),
  F(AllocateMemory),
  F(FreeMemory),
  F(CreateBuffer),
  F(GetBufferMemoryRequirements),
  F(BindBufferMemory),
  F(GetBufferDeviceAddress),
  F(MapMemory),
  F(DestroyBuffer),
  F(CreateImage),
  F(GetImageMemoryRequirements),
  F(BindImageMemory),
  F(DestroyImage),
  F(CreateImageView),
  F(DestroyImageView),
  F(CreatePipelineLayout),
  F(CreateDescriptorSetLayout),
  F(CreateDescriptorPool),
  F(CreateSampler),
  F(AllocateDescriptorSets),
  F(UpdateDescriptorSets),
  F(CreatePipelineCache),
  F(GetPipelineCacheData),
  F(CreateShaderModule),
  F(DestroyShaderModule),
  F(DestroyPipeline),
  F(CreateComputePipelines),
  F(CreateGraphicsPipelines),
  F(CreateCommandPool),
  F(AllocateCommandBuffers),
  F(FreeCommandBuffers),
  F(BeginCommandBuffer),
  F(EndCommandBuffer),
  F(CmdPushConstants),
  F(CmdBindPipeline),
  F(CmdBindDescriptorSets),
  F(CmdDispatch),
  F(CmdPipelineBarrier2),
  F(CmdFillBuffer),
  F(CmdCopyBuffer),
  F(CmdBeginRendering),
  F(CmdEndRendering),
  F(CmdSetViewport),
  F(CmdSetScissor),
  F(CmdDraw),
  F(CmdDrawIndirect),
  F(CmdDrawIndexedIndirect),
  F(CmdBindIndexBuffer),
  F(CmdCopyImageToBuffer),
  F(CmdClearColorImage),
  F(CmdBlitImage),
  F(CreateQueryPool),
  F(ResetQueryPool),
  F(CmdWriteTimestamp2),
  F(GetQueryPoolResults),
  { "vkCreateSemaphore", (FARPROC)(PFN_vkCreateSemaphore)CreateSemaphore_ },
  F(DestroySemaphore),
  F(CreateFence),
  F(ResetFences),
  F(WaitForFences),
  F(QueueSubmit),
  F(QueueSubmit2),
  F(GetPhysicalDeviceSurfaceCapabilitiesKHR),
  F(GetPhysicalDeviceSurfaceFormatsKHR),
  F(GetPhysicalDeviceSurfacePresentModesKHR),
  F(CreateSwapchainKHR),
  F(DestroySwapchainKHR),
  F(GetSwapchainImagesKHR),
  F(AcquireNextImageKHR),
  F(QueuePresentKHR),
  F(GetDeviceProcAddr),
  F(GetInstanceProcAddr),
};
#undef F

}  // namespace

FARPROC opengl::function(const char* name) {
  for (auto& f : ALL)
    if (!strcmp(f.name, name)) return f.f;
  return nullptr;
}

std::string opengl::why() {
  const GLenum e = gl.GetGraphicsResetStatus ? gl.GetGraphicsResetStatus() : 0;
  return std::string("OpenGL says: ") + (e == 0x8253   ? "the card was given wrong commands or took too long"
                                         : e == 0x8254 ? "the card was reset because of another program"
                                         : e == 0x8255 ? "the card was reset"
                                                       : "nothing");
}
