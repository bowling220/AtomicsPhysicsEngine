// The part of Vulkan that the game uses, made of DirectX 12.
//
// vulkan-1.dll is loaded late, at the first call. When DirectX 12 is wanted, the hook at the end of this file hands out the
// functions here instead, so nothing else in the game has to know. What differs, and how it is dealt with:
//
// - Shaders: tools/dx12/translate.py turns them into DXIL when the game is built; they lie in the program as one resource. A
// shader
//   is known here by the address of its SPIR-V.
// - Addresses: DirectX shaders cannot follow an address. The "address" of a buffer is its place in a table of buffers. The card
//   checks every access against the size of the buffer, so one that goes astray reads 0 and does not bring the card down.
// - States: a buffer is always open for reading and writing by shaders, except round a copy. A picture gets the state that its
//   next use needs, so the layouts in Vulkan's barriers are not looked at.
// - The first instance of a draw is not told to a DirectX shader: it gets it as a constant. For draws whose commands the card
//   writes itself, a small shader puts it in front of each command.
// - One queue. No DLSS.
#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <delayimp.h>
#include <dxgi1_6.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>
#include "dx12.h"
#include "gl.h"

bool dx12::on = false;
const dx12::Name* dx12::names = nullptr;
size_t dx12::planetAt = 0;

namespace {

template <class T>
void drop(T*& p) {
  if (p) p->Release();
  p = nullptr;
}

constexpr UINT BUFFERS = 512, SETS = 16, SET = 8, VIEWS = 128;  // places in the heap that shaders see, in this order
constexpr UINT TARGETS = 64;
constexpr auto UAV = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
constexpr auto SRV =
    D3D12_RESOURCE_STATES(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
constexpr auto FROM = D3D12_RESOURCE_STATE_COPY_SOURCE, TO = D3D12_RESOURCE_STATE_COPY_DEST;

IDXGIFactory6* factory;
IDXGIAdapter1* adapter;
ID3D12Device5* dev;
ID3D12CommandQueue* queue;
ID3D12Fence* line;  // counts what the queue has finished
UINT64 lineAt = 0;
HANDLE lineEvent;
ID3D12DescriptorHeap *seen, *unseen, *targets, *depths;
UINT step, targetStep, depthStep;
ID3D12RootSignature *root, *showRoot;
ID3D12PipelineState *convert, *show;
ID3D12CommandSignature* indirect[2];
bool rates = false;  // two pixels can share a colour

// for tools/dx12/bounds.py: the shaders count here where they read or write past the end of a buffer
ID3D12Resource* bounds;
constexpr UINT64 BOUNDS = 64 * 4096 * 20;

void sayBounds() {
  static int turn = 0;
  static uint32_t* at = nullptr;
  if (!bounds || ++turn % 200) return;
  if (!at) bounds->Map(0, nullptr, (void**)&at);
  FILE* f = fopen("bounds.txt", "w");
  if (!f) return;
  for (UINT64 i = 0; at && i < BOUNDS / 20; i++)
    if (const uint32_t* e = at + 5 * i; e[0])
      fprintf(f, "%u %u %u %u %u %u\n", UINT(i >> 12), UINT(i & 4095), e[0], e[1], e[2], e[3]);
  fclose(f);
}

// ---- the things that Vulkan has handles for

struct Memory {
  UINT64 size;
  uint32_t type;  // 0 on the card, 1 in the computer
  struct Buffer* owner = nullptr;
};

struct Buffer {
  ID3D12Resource* r = nullptr;
  UINT64 size = 0;
  UINT slot = 0;
  void* map = nullptr;
  bool marks = false;  // only marks are written into it, or it holds constants: it is left out of what is opened for shaders
};

struct Picture {
  ID3D12Resource* r = nullptr;
  D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
  DXGI_FORMAT format;  // as shaders see it
  UINT w, h;
  VkImageUsageFlags use;
  bool window = false;
};

struct View {
  Picture* p;
  int target = -1, depth = -1, srv = -1;
};

struct Set {
  UINT at;  // of its SET places in the heap
  Picture* p[SET] = {};
  bool store[SET] = {};
};

struct Shader {
  const uint32_t* code;
};

struct Pipe {
  ID3D12PipelineState* p = nullptr;
  bool draws = false, two = false;
  D3D_PRIMITIVE_TOPOLOGY how = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
};

struct Fence {
  UINT64 at = 0;  // of the line; 0: it was made signalled
};

struct Stamps {
  ID3D12QueryHeap* heap;
  ID3D12Resource* back;
  const UINT64* read;
  UINT count;
};

struct Swap {
  IDXGISwapChain3* s = nullptr;
  std::vector<Picture> p;
  UINT w, h, interval, flags;
};

struct Surface {
  HWND hwnd;
};

struct Commands {
  ID3D12CommandAllocator* al = nullptr;
  ID3D12GraphicsCommandList5* l = nullptr;
  std::vector<Buffer*> known;  // open for shaders since the list began
  bool wrote = false;  // since the last barrier
  uint32_t push[10] = {};
  bool pushed = false;
  Pipe *compute = nullptr, *draw = nullptr;
  // draw commands with their constants, and indices, which cannot stay in a buffer that shaders write
  ID3D12Resource *args = nullptr, *index = nullptr, *rows = nullptr;
  UINT64 argsUsed = 0, indexSize = 0, rowsSize = 0;
  Buffer* indexOf = nullptr;
  std::vector<std::pair<Stamps*, UINT>> stamps;
};

constexpr UINT64 ARGS = 1 << 18;

std::mutex lock;  // for the lists of buffers and free places; pipelines are made by many threads, the rest by one
std::vector<Buffer*> buffers;
std::vector<UINT> freeSlots;
UINT nextSlot = 1, nextView = 0, nextTarget = 0, nextDepth = 0, nextSet = 0;  // slot 0 is empty: what has no address
std::vector<int> freeViews, freeTargets, freeDepths;

D3D12_CPU_DESCRIPTOR_HANDLE cpu(ID3D12DescriptorHeap* h, UINT i, UINT s) {
  auto a = h->GetCPUDescriptorHandleForHeapStart();
  a.ptr += (SIZE_T)i * s;
  return a;
}

D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT i) {
  auto a = seen->GetGPUDescriptorHandleForHeapStart();
  a.ptr += (UINT64)i * step;
  return a;
}

VkResult is(HRESULT r) {
  if (SUCCEEDED(r)) return VK_SUCCESS;
  if (r == DXGI_ERROR_DEVICE_REMOVED || r == DXGI_ERROR_DEVICE_HUNG || r == DXGI_ERROR_DEVICE_RESET ||
      (dev && dev->GetDeviceRemovedReason() != S_OK))
    return VK_ERROR_DEVICE_LOST;
  return r == E_OUTOFMEMORY ? VK_ERROR_OUT_OF_DEVICE_MEMORY : VK_ERROR_INITIALIZATION_FAILED;
}

DXGI_FORMAT formatOf(VkFormat f) {
  switch (f) {
    case VK_FORMAT_R8G8B8A8_UNORM: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case VK_FORMAT_R8_UNORM: return DXGI_FORMAT_R8_UNORM;
    case VK_FORMAT_R16G16B16A16_SFLOAT: return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case VK_FORMAT_R16G16_SFLOAT: return DXGI_FORMAT_R16G16_FLOAT;
    case VK_FORMAT_D32_SFLOAT: return DXGI_FORMAT_D32_FLOAT;
    default: return DXGI_FORMAT_UNKNOWN;
  }
}

ID3D12Resource* makeBuffer(UINT64 bytes, bool onCard, bool write) {
  // a heap of its own kind for what the processor reads and writes: the ready-made kinds do not let shaders write into it
  D3D12_HEAP_PROPERTIES h{ D3D12_HEAP_TYPE_DEFAULT };
  if (!onCard) h = { D3D12_HEAP_TYPE_CUSTOM, D3D12_CPU_PAGE_PROPERTY_WRITE_BACK, D3D12_MEMORY_POOL_L0 };
  D3D12_RESOURCE_DESC d{ D3D12_RESOURCE_DIMENSION_BUFFER,
                         0,
                         (bytes + 255) & ~255ull,
                         1,
                         1,
                         1,
                         DXGI_FORMAT_UNKNOWN,
                         { 1, 0 },
                         D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
                         write ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE };
  ID3D12Resource* r = nullptr;
  dev->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&r));
  return r;
}

void change(Commands* c, ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
  if (a == b) return;
  D3D12_RESOURCE_BARRIER x{};
  x.Transition = { r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, a, b };
  c->l->ResourceBarrier(1, &x);
}

void change(Commands* c, Picture* p, D3D12_RESOURCE_STATES b) {
  change(c, p->r, p->state, b);
  p->state = b;
}

void settle(Commands* c) {
  if (!c->wrote) return;
  c->wrote = false;
  D3D12_RESOURCE_BARRIER x{};
  x.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
  c->l->ResourceBarrier(1, &x);
}

// a buffer that was made after these commands were begun is not open yet
void know(Commands* c, Buffer* b) {
  if (std::find(c->known.begin(), c->known.end(), b) != c->known.end()) return;
  change(c, b->r, D3D12_RESOURCE_STATE_COMMON, UAV);
  c->known.push_back(b);
}

Buffer* bufferAt(UINT slot) {
  std::lock_guard g(lock);
  for (Buffer* b : buffers)
    if (b->slot == slot) return b;
  return nullptr;
}

// the block that the push constants begin with, and the planet's numbers, whose place stands in it
void constants(Commands* c, bool compute) {
  if (compute) c->l->SetComputeRoot32BitConstants(0, 10, c->push, 0);
  else c->l->SetGraphicsRoot32BitConstants(0, 10, c->push, 0);
  UINT slot = c->push[0];
  for (UINT k : { 2, 6 }) {
    Buffer* b = bufferAt(slot);
    if (!b || !b->map) return;
    if (!b->marks) {
      b->marks = true;
      if (std::find(c->known.begin(), c->known.end(), b) != c->known.end())
        change(c, b->r, UAV, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    }
    const auto at = b->r->GetGPUVirtualAddress();
    if (compute) c->l->SetComputeRootConstantBufferView(k, at);
    else c->l->SetGraphicsRootConstantBufferView(k, at);
    memcpy(&slot, (const char*)b->map + dx12::planetAt, sizeof slot);
  }
}

// ---- shaders, out of the program: count, then for each its name (48 bytes), offset and size, then all of them

D3D12_SHADER_BYTECODE dxil(const uint32_t* code, bool under) {
  static const char* pack = [] {
    if (const char* f = getenv("ATOMICS_BOUNDS")) {
      static std::vector<char> all;
      if (FILE* h = fopen(f, "rb")) {
        fseek(h, 0, SEEK_END);
        all.resize(ftell(h));
        fseek(h, 0, SEEK_SET);
        const bool good = fread(all.data(), 1, all.size(), h) == all.size();
        fclose(h);
        if (good) return (const char*)all.data();
      }
    }
    HRSRC r = FindResourceW(nullptr, L"DXIL", MAKEINTRESOURCEW(10));
    return r ? (const char*)LockResource(LoadResource(nullptr, r)) : nullptr;
  }();
  if (!pack) return {};
  std::string want;
  for (auto* n = dx12::names; n->code; n++)
    if (n->code == code) want = n->name;
  uint32_t n;
  memcpy(&n, pack, 4);
  D3D12_SHADER_BYTECODE found{};
  for (uint32_t i = 0; i < n; i++) {
    const char* e = pack + 4 + i * 56;
    uint32_t at[2];
    memcpy(at, e + 48, 8);
    if (want == e && !found.pShaderBytecode) found = { pack + at[0], at[1] };
    if (under && want + "_u" == e) found = { pack + at[0], at[1] };
  }
  return found;
}

// ---- starting

bool open() {
  if (dev) return true;
  if (getenv("ATOMICS_CHECK")) {
    ID3D12Debug* d;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&d)))) d->EnableDebugLayer();
  }
  ID3D12DeviceRemovedExtendedDataSettings* note;
  if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&note)))) {
    note->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    note->Release();
  }
  if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) return false;
  auto fits = [&](IDXGIAdapter1* a) {
    ID3D12Device5* d = nullptr;
    if (FAILED(D3D12CreateDevice(a, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&d)))) return false;
    D3D12_FEATURE_DATA_SHADER_MODEL m{ D3D_SHADER_MODEL_6_0 };
    D3D12_FEATURE_DATA_D3D12_OPTIONS o{};
    const bool good = SUCCEEDED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &m, sizeof m)) &&
                      m.HighestShaderModel >= D3D_SHADER_MODEL_6_0 &&
                      SUCCEEDED(d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &o, sizeof o)) &&
                      o.ResourceBindingTier >= D3D12_RESOURCE_BINDING_TIER_3 && o.TypedUAVLoadAdditionalFormats;
    if (!good) {
      d->Release();
      return false;
    }
    dev = d;
    adapter = a;
    return true;
  };
  IDXGIAdapter1* a = nullptr;
  if (getenv("ATOMICS_WARP")) {  // Windows' own card made of software: slow, and exact
    if (FAILED(factory->EnumWarpAdapter(IID_PPV_ARGS(&a))) || !fits(a)) return false;
  } else
    for (UINT i = 0;
         !dev && factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&a)) == S_OK; i++) {
      DXGI_ADAPTER_DESC1 d;
      a->GetDesc1(&d);
      if ((d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || !fits(a)) drop(a);
    }
  if (!dev) return false;
  D3D12_FEATURE_DATA_D3D12_OPTIONS6 r{};
  D3D12_FEATURE_DATA_SHADER_MODEL m{ D3D_SHADER_MODEL_6_4 };
  rates = SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6, &r, sizeof r)) &&
          r.VariableShadingRateTier >= D3D12_VARIABLE_SHADING_RATE_TIER_2 &&
          SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &m, sizeof m)) &&
          m.HighestShaderModel >= D3D_SHADER_MODEL_6_4;
  return true;
}

ID3D12RootSignature* signature(const D3D12_ROOT_PARAMETER1* p, UINT n, const D3D12_STATIC_SAMPLER_DESC* s, UINT m) {
  D3D12_VERSIONED_ROOT_SIGNATURE_DESC d{ D3D_ROOT_SIGNATURE_VERSION_1_1 };
  d.Desc_1_1 = { n, p, m, s, D3D12_ROOT_SIGNATURE_FLAG_NONE };
  ID3DBlob *b = nullptr, *e = nullptr;
  ID3D12RootSignature* g = nullptr;
  if (SUCCEEDED(D3D12SerializeVersionedRootSignature(&d, &b, &e)))
    dev->CreateRootSignature(0, b->GetBufferPointer(), b->GetBufferSize(), IID_PPV_ARGS(&g));
  drop(b);
  drop(e);
  return g;
}

ID3DBlob* tiny(const char* text, const char* entry, const char* kind) {
  ID3DBlob *b = nullptr, *e = nullptr;
  D3DCompile(text, strlen(text), nullptr, nullptr, nullptr, entry, kind, 0, 0, &b, &e);
  drop(e);
  return b;
}

// Parameters: 0 push constants; 1 first vertex and instance; 2 Globals; 3 the table of buffers; 4 the pictures; 6 Planet; 5 and 7
// what convert writes and reads; 8 for bounds.py
bool makeRoot() {
  D3D12_DESCRIPTOR_RANGE1 rs[6], ps[3];
  const auto LOOSE =
      D3D12_DESCRIPTOR_RANGE_FLAGS(D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE | D3D12_DESCRIPTOR_RANGE_FLAG_DATA_VOLATILE);
  const UINT SPACE[6] = { 1, 2, 3, 4, 6, 7 };  // vec4, uint, pairs, tiles, planet, things: all views of the same buffers
  for (UINT i = 0; i < 6; i++) rs[i] = { D3D12_DESCRIPTOR_RANGE_TYPE_UAV, BUFFERS, 0, SPACE[i], LOOSE, 0 };
  ps[0] = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 0, 0, LOOSE, 0 };
  ps[1] = { D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 4, 3, 0, LOOSE, 3 };
  ps[2] = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 7, 0, LOOSE, 7 };
  D3D12_ROOT_PARAMETER1 p[9]{};
  p[0].ParameterType = p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  p[0].Constants = { 0, 0, 10 };
  p[1].Constants = { 1, 0, 2 };
  p[2].ParameterType = p[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
  p[2].Descriptor = { 2, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE };
  p[6].Descriptor = { 3, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE };
  p[5].ParameterType = p[7].ParameterType = p[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
  p[5].Descriptor = { 0, 8, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE };
  p[7].Descriptor = { 2, 8, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE };
  p[8].Descriptor = { 1, 8, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE };
  p[3].ParameterType = p[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  p[3].DescriptorTable = { 6, rs };
  p[4].DescriptorTable = { 3, ps };
  D3D12_STATIC_SAMPLER_DESC ss[4]{};
  const UINT where[4] = { 0, 1, 2, 7 };
  for (int i = 0; i < 4; i++) {
    ss[i].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    ss[i].AddressU = ss[i].AddressV = ss[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    ss[i].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    ss[i].ShaderRegister = where[i];
  }
  bounds = getenv("ATOMICS_BOUNDS") ? makeBuffer(BOUNDS, false, true) : nullptr;
  root = signature(p, bounds ? 9 : 8, ss, 4);
  D3D12_ROOT_PARAMETER1 q{};
  q.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  D3D12_DESCRIPTOR_RANGE1 one{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, LOOSE, 0 };
  q.DescriptorTable = { 1, &one };
  showRoot = signature(&q, 1, ss, 1);
  if (!root || !showRoot) return false;

  ID3DBlob* c = tiny(
      "RWByteAddressBuffer a : register(u2, space8); RWByteAddressBuffer o : register(u0, space8);"
      "cbuffer C : register(b0) { uint n, w, from, to, by; };"
      "[numthreads(64, 1, 1)] void main(uint3 t : SV_DispatchThreadID) { uint i = t.x; if (i < n) {"
      "uint s = from + i * by; uint4 x = a.Load4(s); uint f = w == 5 ? a.Load(s + 16) : 0; uint p = to + i * (w + 2) * 4;"
      "o.Store2(p, w == 5 ? uint2(x.w, f) : x.zw); o.Store4(p + 8, x); if (w == 5) o.Store(p + 24, f); } }",
      "main", "cs_5_1");
  if (!c) return false;
  D3D12_COMPUTE_PIPELINE_STATE_DESC cd{ root, { c->GetBufferPointer(), c->GetBufferSize() } };
  if (FAILED(dev->CreateComputePipelineState(&cd, IID_PPV_ARGS(&convert)))) return false;
  for (int i = 0; i < 2; i++) {
    D3D12_INDIRECT_ARGUMENT_DESC a[2]{};
    a[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
    a[0].Constant = { 1, 0, 2 };
    a[1].Type = i ? D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED : D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
    D3D12_COMMAND_SIGNATURE_DESC d{ UINT(24 + 4 * i), 2, a };
    if (FAILED(dev->CreateCommandSignature(&d, root, IID_PPV_ARGS(&indirect[i])))) return false;
  }

  const char* SHOW =
      "struct P { float4 p : SV_Position; float2 u : U; }; Texture2D t : register(t0); SamplerState s : register(s0);"
      "P vs(uint i : SV_VertexID) { P o; o.u = float2((i << 1) & 2, i & 2); o.p = float4(o.u * float2(2, -2) + float2(-1, 1), 0, "
      "1); return o; }"
      "float4 ps(P i) : SV_Target { return t.SampleLevel(s, i.u, 0); }";
  ID3DBlob *v = tiny(SHOW, "vs", "vs_5_1"), *f = tiny(SHOW, "ps", "ps_5_1");
  if (!v || !f) return false;
  D3D12_GRAPHICS_PIPELINE_STATE_DESC g{};
  g.pRootSignature = showRoot;
  g.VS = { v->GetBufferPointer(), v->GetBufferSize() };
  g.PS = { f->GetBufferPointer(), f->GetBufferSize() };
  g.BlendState.RenderTarget[0].RenderTargetWriteMask = 15;
  g.SampleMask = ~0u;
  g.RasterizerState = { D3D12_FILL_MODE_SOLID, D3D12_CULL_MODE_NONE };
  g.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  g.NumRenderTargets = 1;
  g.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
  g.SampleDesc.Count = 1;
  return SUCCEEDED(dev->CreateGraphicsPipelineState(&g, IID_PPV_ARGS(&show)));
}

VkResult waitFor(UINT64 at) {
  if (line->GetCompletedValue() < at) {
    line->SetEventOnCompletion(at, lineEvent);
    WaitForSingleObject(lineEvent, INFINITE);
  }
  return is(dev->GetDeviceRemovedReason());
}

VkResult idle() {
  if (FAILED(queue->Signal(line, ++lineAt))) return VK_ERROR_DEVICE_LOST;
  return waitFor(lineAt);
}

// Vulkan's way to hand out a list
template <class T>
VkResult list(uint32_t* n, T* to, const std::vector<T>& all) {
  if (!to) *n = (uint32_t)all.size();
  else {
    *n = std::min(*n, (uint32_t)all.size());
    std::copy_n(all.begin(), *n, to);
  }
  return VK_SUCCESS;
}

VkExtensionProperties extension(const char* name) {
  VkExtensionProperties e{};
  strncpy(e.extensionName, name, sizeof e.extensionName - 1);
  return e;
}

template <class T, class H>
T* to(H h) {
  return (T*)h;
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
  DXGI_ADAPTER_DESC1 d;
  adapter->GetDesc1(&d);
  LARGE_INTEGER v{};
  adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v);
  D3D12_FEATURE_DATA_ARCHITECTURE a{};
  dev->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE, &a, sizeof a);
  UINT64 hz = 1000000000;
  if (queue) queue->GetTimestampFrequency(&hz);
  p->apiVersion = VK_API_VERSION_1_3;
  p->driverVersion = v.LowPart;  // Windows writes the last two of its four numbers here
  p->vendorID = d.VendorId;
  p->deviceID = d.DeviceId;
  p->deviceType = (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) ? VK_PHYSICAL_DEVICE_TYPE_CPU
                  : a.UMA                                ? VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU
                                                         : VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
  WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, p->deviceName, sizeof p->deviceName, nullptr, nullptr);
  p->limits.timestampPeriod = float(1e9 / hz);
}

void VKAPI_CALL GetPhysicalDeviceMemoryProperties(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* m) {
  *m = {};
  DXGI_ADAPTER_DESC1 d;
  adapter->GetDesc1(&d);
  m->memoryHeapCount = m->memoryTypeCount = 2;
  m->memoryHeaps[0] = { std::max<UINT64>(d.DedicatedVideoMemory, 512ull << 20), VK_MEMORY_HEAP_DEVICE_LOCAL_BIT };
  m->memoryHeaps[1] = { d.SharedSystemMemory, 0 };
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
  std::vector<VkExtensionProperties> all{ extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME),
                                          extension(VK_AMD_BUFFER_MARKER_EXTENSION_NAME) };
  if (rates) all.push_back(extension(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME));
  return list(n, e, all);
}

void VKAPI_CALL GetPhysicalDeviceFeatures2(VkPhysicalDevice, VkPhysicalDeviceFeatures2* f) {
  for (auto* x = (VkBaseOutStructure*)f->pNext; x; x = x->pNext)
    if (x->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR) {
      auto* r = (VkPhysicalDeviceFragmentShadingRateFeaturesKHR*)x;
      r->pipelineFragmentShadingRate = r->primitiveFragmentShadingRate = rates;
    }
}

VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice, const VkDeviceCreateInfo*, const VkAllocationCallbacks*, VkDevice* d) {
  D3D12_COMMAND_QUEUE_DESC q{ D3D12_COMMAND_LIST_TYPE_DIRECT };
  HRESULT r = dev->CreateCommandQueue(&q, IID_PPV_ARGS(&queue));
  if (SUCCEEDED(r)) r = dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&line));
  lineEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  auto heap = [&](D3D12_DESCRIPTOR_HEAP_TYPE t, UINT n, bool shaders, ID3D12DescriptorHeap** h) {
    D3D12_DESCRIPTOR_HEAP_DESC x{ t, n, shaders ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE };
    if (SUCCEEDED(r)) r = dev->CreateDescriptorHeap(&x, IID_PPV_ARGS(h));
  };
  const UINT all = BUFFERS + SETS * SET + VIEWS;
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, all, true, &seen);
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, BUFFERS, false, &unseen);
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, TARGETS, false, &targets);
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, TARGETS, false, &depths);
  if (FAILED(r)) return is(r);
  step = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
  targetStep = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
  depthStep = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
  D3D12_UNORDERED_ACCESS_VIEW_DESC none{ DXGI_FORMAT_R32_TYPELESS, D3D12_UAV_DIMENSION_BUFFER };
  none.Buffer = { 0, 4, 0, 0, D3D12_BUFFER_UAV_FLAG_RAW };
  for (UINT i = 0; i < BUFFERS; i++) dev->CreateUnorderedAccessView(nullptr, nullptr, &none, cpu(seen, i, step));
  if (!makeRoot()) return VK_ERROR_INITIALIZATION_FAILED;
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
  *r = { (to<Buffer>(b)->size + 255) & ~255ull, 256, 3 };
}

VkResult VKAPI_CALL BindBufferMemory(VkDevice, VkBuffer b_, VkDeviceMemory m_, VkDeviceSize) {
  Buffer* b = to<Buffer>(b_);
  Memory* m = to<Memory>(m_);
  b->r = makeBuffer(b->size, m->type == 0, true);
  if (!b->r) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
  m->owner = b;
  std::lock_guard g(lock);
  if (freeSlots.empty()) b->slot = nextSlot++;
  else {
    b->slot = freeSlots.back();
    freeSlots.pop_back();
  }
  if (b->slot >= BUFFERS) return VK_ERROR_OUT_OF_POOL_MEMORY;
  D3D12_UNORDERED_ACCESS_VIEW_DESC u{ DXGI_FORMAT_R32_TYPELESS, D3D12_UAV_DIMENSION_BUFFER };
  u.Buffer = { 0, UINT((b->size + 3) / 4), 0, 0, D3D12_BUFFER_UAV_FLAG_RAW };
  dev->CreateUnorderedAccessView(b->r, nullptr, &u, cpu(seen, b->slot, step));
  dev->CreateUnorderedAccessView(b->r, nullptr, &u, cpu(unseen, b->slot, step));
  buffers.push_back(b);
  return VK_SUCCESS;
}

VkDeviceAddress VKAPI_CALL GetBufferDeviceAddress(VkDevice, const VkBufferDeviceAddressInfo* i) {
  return to<Buffer>(i->buffer)->slot;
}

VkResult VKAPI_CALL MapMemory(VkDevice, VkDeviceMemory m, VkDeviceSize, VkDeviceSize, VkMemoryMapFlags, void** p) {
  Buffer* b = to<Memory>(m)->owner;
  const HRESULT r = b->r->Map(0, nullptr, &b->map);
  *p = b->map;
  return is(r);
}

void VKAPI_CALL DestroyBuffer(VkDevice, VkBuffer b_, const VkAllocationCallbacks*) {
  Buffer* b = to<Buffer>(b_);
  if (!b) return;
  std::lock_guard g(lock);
  if (b->slot) {
    D3D12_UNORDERED_ACCESS_VIEW_DESC none{ DXGI_FORMAT_R32_TYPELESS, D3D12_UAV_DIMENSION_BUFFER };
    none.Buffer = { 0, 4, 0, 0, D3D12_BUFFER_UAV_FLAG_RAW };
    dev->CreateUnorderedAccessView(nullptr, nullptr, &none, cpu(seen, b->slot, step));
    freeSlots.push_back(b->slot);
  }
  buffers.erase(std::remove(buffers.begin(), buffers.end(), b), buffers.end());
  drop(b->r);
  delete b;
}

VkResult VKAPI_CALL CreateImage(VkDevice, const VkImageCreateInfo* c, const VkAllocationCallbacks*, VkImage* i) {
  auto* p = new Picture;
  p->w = c->extent.width;
  p->h = c->extent.height;
  p->use = c->usage;
  p->format = formatOf(c->format);
  const bool deep = p->format == DXGI_FORMAT_D32_FLOAT;
  D3D12_HEAP_PROPERTIES h{ D3D12_HEAP_TYPE_DEFAULT };
  D3D12_RESOURCE_DESC d{ D3D12_RESOURCE_DIMENSION_TEXTURE2D,          0,       p->w, p->h, 1, 1,
                         deep ? DXGI_FORMAT_R32_TYPELESS : p->format, { 1, 0 } };
  D3D12_CLEAR_VALUE clear{ p->format };
  if (p->use & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) d.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  if (p->use & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) d.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
  if (p->use & VK_IMAGE_USAGE_STORAGE_BIT) d.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  const bool target = d.Flags & (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
  *i = (VkImage)p;
  return is(dev->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COMMON, target ? &clear : nullptr,
                                         IID_PPV_ARGS(&p->r)));
}

void VKAPI_CALL GetImageMemoryRequirements(VkDevice, VkImage i, VkMemoryRequirements* r) {
  const auto d = to<Picture>(i)->r->GetDesc();
  *r = { dev->GetResourceAllocationInfo(0, 1, &d).SizeInBytes, 65536, 1 };
}

VkResult VKAPI_CALL BindImageMemory(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) { return VK_SUCCESS; }

void VKAPI_CALL DestroyImage(VkDevice, VkImage i, const VkAllocationCallbacks*) {
  if (Picture* p = to<Picture>(i)) {
    drop(p->r);
    delete p;
  }
}

int place(std::vector<int>& free, UINT& next, UINT most) {
  if (free.empty()) return next < most ? (int)next++ : (int)most - 1;
  const int i = free.back();
  free.pop_back();
  return i;
}

void seeAs(Picture* p, UINT at) {
  D3D12_SHADER_RESOURCE_VIEW_DESC s{ p->format == DXGI_FORMAT_D32_FLOAT ? DXGI_FORMAT_R32_FLOAT : p->format,
                                     D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING };
  s.Texture2D.MipLevels = 1;
  dev->CreateShaderResourceView(p->r, &s, cpu(seen, at, step));
}

VkResult VKAPI_CALL CreateImageView(VkDevice, const VkImageViewCreateInfo* c, const VkAllocationCallbacks*, VkImageView* v) {
  auto* x = new View{ to<Picture>(c->image) };
  if (x->p->use & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) {
    x->target = place(freeTargets, nextTarget, TARGETS);
    dev->CreateRenderTargetView(x->p->r, nullptr, cpu(targets, x->target, targetStep));
  }
  if (x->p->use & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
    x->depth = place(freeDepths, nextDepth, TARGETS);
    D3D12_DEPTH_STENCIL_VIEW_DESC d{ DXGI_FORMAT_D32_FLOAT, D3D12_DSV_DIMENSION_TEXTURE2D };
    dev->CreateDepthStencilView(x->p->r, &d, cpu(depths, x->depth, depthStep));
  }
  *v = (VkImageView)x;
  return VK_SUCCESS;
}

void VKAPI_CALL DestroyImageView(VkDevice, VkImageView v, const VkAllocationCallbacks*) {
  View* x = to<View>(v);
  if (!x) return;
  if (x->target >= 0) freeTargets.push_back(x->target);
  if (x->depth >= 0) freeDepths.push_back(x->depth);
  delete x;
}

// ---- layouts, sets, samplers: there is one of each kind, made in makeRoot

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
  for (uint32_t i = 0; i < a->descriptorSetCount; i++) {
    if (nextSet >= SETS) return VK_ERROR_OUT_OF_POOL_MEMORY;
    s[i] = (VkDescriptorSet) new Set{ BUFFERS + SET * nextSet++ };
  }
  return VK_SUCCESS;
}

void VKAPI_CALL UpdateDescriptorSets(VkDevice, uint32_t n, const VkWriteDescriptorSet* w, uint32_t, const VkCopyDescriptorSet*) {
  for (uint32_t i = 0; i < n; i++) {
    Set* s = to<Set>(w[i].dstSet);
    const uint32_t b = w[i].dstBinding;
    s->p[b] = to<View>(w[i].pImageInfo->imageView)->p;
    s->store[b] = w[i].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    if (s->store[b]) dev->CreateUnorderedAccessView(s->p[b]->r, nullptr, nullptr, cpu(seen, s->at + b, step));
    else seeAs(s->p[b], s->at + b);
  }
}

// ---- pipelines. Many threads come here at once. What the driver made of them is kept in a library, which the game writes to a
// file: the driver does not always keep it itself, and then the next start takes minutes again

struct Library {
  std::vector<char> from;  // it reads from here for as long as it lives
  ID3D12PipelineLibrary* l = nullptr;
  std::mutex m;
};

VkResult VKAPI_CALL CreatePipelineCache(VkDevice, const VkPipelineCacheCreateInfo* i, const VkAllocationCallbacks*,
                                        VkPipelineCache* c) {
  auto* x = new Library;
  if (i->initialDataSize) x->from.assign((const char*)i->pInitialData, (const char*)i->pInitialData + i->initialDataSize);
  // Windows refuses one of another card or driver
  const HRESULT r = dev->CreatePipelineLibrary(x->from.data(), x->from.size(), IID_PPV_ARGS(&x->l));
  if (FAILED(r)) {
    delete x;
    return is(r);
  }
  *c = (VkPipelineCache)x;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL GetPipelineCacheData(VkDevice, VkPipelineCache c, size_t* n, void* to_) {
  Library* x = to<Library>(c);
  std::lock_guard g(x->m);
  if (!to_) {
    *n = x->l->GetSerializedSize();
    return VK_SUCCESS;
  }
  return is(x->l->Serialize(to_, *n));
}

// The name in the library is made of all that goes into a pipeline, so a changed shader is not taken for the old one
struct Mark {
  UINT64 a = 14695981039346656037ull, b = 1099511628211ull;

  void add(const void* p, size_t n) {
    for (size_t i = 0; i < n; i++) {
      a = (a ^ ((const uint8_t*)p)[i]) * 1099511628211ull;
      b = (b + ((const uint8_t*)p)[i]) * 6364136223846793005ull + 1442695040888963407ull;
    }
  }

  std::wstring name() const {
    wchar_t w[40];
    swprintf(w, 40, L"%016llx%016llx", a, b);
    return w;
  }
};

template <class Load, class Make>
HRESULT findOrMake(VkPipelineCache c, const Mark& k, ID3D12PipelineState** p, Load load, Make make) {
  Library* x = to<Library>(c);
  const std::wstring name = k.name();
  if (x) {
    std::lock_guard g(x->m);
    if (SUCCEEDED(load(x->l, name.c_str()))) return S_OK;
  }
  const HRESULT r = make();
  if (x && SUCCEEDED(r)) {
    std::lock_guard g(x->m);
    x->l->StorePipeline(name.c_str(), *p);
  }
  return r;
}

VkResult VKAPI_CALL CreateShaderModule(VkDevice, const VkShaderModuleCreateInfo* c, const VkAllocationCallbacks*,
                                       VkShaderModule* m) {
  *m = (VkShaderModule) new Shader{ c->pCode };
  return VK_SUCCESS;
}

void VKAPI_CALL DestroyShaderModule(VkDevice, VkShaderModule m, const VkAllocationCallbacks*) { delete to<Shader>(m); }

D3D12_SHADER_BYTECODE codeOf(const VkPipelineShaderStageCreateInfo& s) {
  bool under = false;
  if (auto* c = s.pSpecializationInfo)
    for (uint32_t i = 0; i < c->mapEntryCount; i++)
      if (c->pMapEntries[i].constantID == 1) under = *(const uint32_t*)((const char*)c->pData + c->pMapEntries[i].offset) != 0;
  return dxil(to<Shader>(s.module)->code, under);
}

VkResult VKAPI_CALL CreateComputePipelines(VkDevice, VkPipelineCache kept, uint32_t, const VkComputePipelineCreateInfo* c,
                                           const VkAllocationCallbacks*, VkPipeline* p) {
  auto* x = new Pipe;
  D3D12_COMPUTE_PIPELINE_STATE_DESC d{ root, codeOf(c->stage) };
  Mark k;
  k.add(d.CS.pShaderBytecode, d.CS.BytecodeLength);
  auto load = [&](auto* l, auto* n) { return l->LoadComputePipeline(n, &d, IID_PPV_ARGS(&x->p)); };
  auto make = [&] { return dev->CreateComputePipelineState(&d, IID_PPV_ARGS(&x->p)); };
  const HRESULT r = d.CS.pShaderBytecode ? findOrMake(kept, k, &x->p, load, make) : E_FAIL;
  if (FAILED(r)) fprintf(stderr, "compute pipeline: %08lx, %zu bytes\n", (unsigned long)r, (size_t)d.CS.BytecodeLength);
  *p = SUCCEEDED(r) ? (VkPipeline)x : VK_NULL_HANDLE;
  return is(r);
}

VkResult VKAPI_CALL CreateGraphicsPipelines(VkDevice, VkPipelineCache kept, uint32_t, const VkGraphicsPipelineCreateInfo* c,
                                            const VkAllocationCallbacks*, VkPipeline* p) {
  auto* x = new Pipe;
  x->draws = true;
  D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
  d.pRootSignature = root;
  d.VS = codeOf(c->pStages[0]);
  d.PS = codeOf(c->pStages[1]);
  if (c->pInputAssemblyState->topology == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP) x->how = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
  d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  d.BlendState.IndependentBlendEnable = TRUE;
  for (uint32_t i = 0; i < c->pColorBlendState->attachmentCount; i++) {
    const auto& a = c->pColorBlendState->pAttachments[i];
    auto& b = d.BlendState.RenderTarget[i];
    b.RenderTargetWriteMask = (UINT8)a.colorWriteMask;
    b.BlendEnable = a.blendEnable;
    // the only way the game blends (Pipelines::graphics)
    b.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    b.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    b.SrcBlendAlpha = D3D12_BLEND_ZERO;
    b.DestBlendAlpha = D3D12_BLEND_ONE;
    b.BlendOp = b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
  }
  d.SampleMask = ~0u;
  d.RasterizerState = { D3D12_FILL_MODE_SOLID, D3D12_CULL_MODE_NONE };
  d.RasterizerState.DepthClipEnable = TRUE;
  const auto& z = *c->pDepthStencilState;
  d.DepthStencilState.DepthEnable = z.depthTestEnable;
  d.DepthStencilState.DepthWriteMask = z.depthWriteEnable ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
  d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC(z.depthCompareOp + 1);  // the same order in both
  d.SampleDesc.Count = 1;
  for (auto* n = (const VkBaseInStructure*)c->pNext; n; n = n->pNext) {
    if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR) x->two = true;
    if (n->sType != VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO) continue;
    auto* r = (const VkPipelineRenderingCreateInfo*)n;
    d.NumRenderTargets = r->colorAttachmentCount;
    for (uint32_t i = 0; i < r->colorAttachmentCount; i++) d.RTVFormats[i] = formatOf(r->pColorAttachmentFormats[i]);
    d.DSVFormat = formatOf(r->depthAttachmentFormat);
  }
  Mark k;
  k.add(d.VS.pShaderBytecode, d.VS.BytecodeLength);
  k.add(d.PS.pShaderBytecode, d.PS.BytecodeLength);
  k.add(&d.BlendState, sizeof d.BlendState);
  k.add(&d.DepthStencilState, sizeof d.DepthStencilState);
  k.add(d.RTVFormats, sizeof d.RTVFormats);
  k.add(&d.DSVFormat, sizeof d.DSVFormat);
  auto load = [&](auto* l, auto* n) { return l->LoadGraphicsPipeline(n, &d, IID_PPV_ARGS(&x->p)); };
  auto make = [&] { return dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&x->p)); };
  const HRESULT r = d.VS.pShaderBytecode && d.PS.pShaderBytecode ? findOrMake(kept, k, &x->p, load, make) : E_FAIL;
  if (FAILED(r))
    fprintf(stderr, "graphics pipeline: %08lx, %zu and %zu bytes\n", (unsigned long)r, (size_t)d.VS.BytecodeLength,
            (size_t)d.PS.BytecodeLength);
  *p = SUCCEEDED(r) ? (VkPipeline)x : VK_NULL_HANDLE;
  return is(r);
}

// ---- commands

VkResult VKAPI_CALL CreateCommandPool(VkDevice, const VkCommandPoolCreateInfo*, const VkAllocationCallbacks*, VkCommandPool* p) {
  *p = (VkCommandPool)1;
  return VK_SUCCESS;
}

VkResult VKAPI_CALL AllocateCommandBuffers(VkDevice, const VkCommandBufferAllocateInfo* a, VkCommandBuffer* to) {
  for (uint32_t i = 0; i < a->commandBufferCount; i++) {
    auto* c = new Commands;
    HRESULT r = dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&c->al));
    if (SUCCEEDED(r)) r = dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, c->al, nullptr, IID_PPV_ARGS(&c->l));
    if (FAILED(r)) return is(r);
    c->l->Close();
    to[i] = (VkCommandBuffer)c;
  }
  return VK_SUCCESS;
}

void VKAPI_CALL FreeCommandBuffers(VkDevice, VkCommandPool, uint32_t n, const VkCommandBuffer* all) {
  for (uint32_t i = 0; i < n; i++) {
    Commands* c = to<Commands>(all[i]);
    drop(c->l);
    drop(c->al);
    drop(c->args);
    drop(c->index);
    drop(c->rows);
    delete c;
  }
}

VkResult VKAPI_CALL BeginCommandBuffer(VkCommandBuffer c_, const VkCommandBufferBeginInfo*) {
  Commands* c = to<Commands>(c_);
  HRESULT r = c->al->Reset();
  if (SUCCEEDED(r)) r = c->l->Reset(c->al, nullptr);
  if (FAILED(r)) return is(r);
  c->wrote = c->pushed = false;
  c->compute = c->draw = nullptr;
  c->argsUsed = 0;
  c->indexOf = nullptr;
  c->stamps.clear();
  std::vector<D3D12_RESOURCE_BARRIER> open;
  {
    std::lock_guard g(lock);
    c->known.clear();
    for (Buffer* b : buffers)
      if (!b->marks) c->known.push_back(b);
  }
  for (Buffer* b : c->known) {
    D3D12_RESOURCE_BARRIER x{};
    x.Transition = { b->r, 0, D3D12_RESOURCE_STATE_COMMON, UAV };
    open.push_back(x);
  }
  if (!open.empty()) c->l->ResourceBarrier((UINT)open.size(), open.data());
  c->l->SetDescriptorHeaps(1, &seen);
  c->l->SetComputeRootSignature(root);
  c->l->SetGraphicsRootSignature(root);
  c->l->SetComputeRootDescriptorTable(3, gpu(0));
  if (bounds) {
    c->l->SetComputeRootUnorderedAccessView(8, bounds->GetGPUVirtualAddress());
    c->l->SetGraphicsRootUnorderedAccessView(8, bounds->GetGPUVirtualAddress());
  }
  c->l->SetGraphicsRootDescriptorTable(3, gpu(0));
  return VK_SUCCESS;
}

VkResult VKAPI_CALL EndCommandBuffer(VkCommandBuffer c_) {
  Commands* c = to<Commands>(c_);
  for (auto& s : c->stamps) c->l->ResolveQueryData(s.first->heap, D3D12_QUERY_TYPE_TIMESTAMP, 0, s.second, s.first->back, 0);
  return is(c->l->Close());
}

void VKAPI_CALL CmdPushConstants(VkCommandBuffer c_, VkPipelineLayout, VkShaderStageFlags, uint32_t, uint32_t n, const void* p) {
  Commands* c = to<Commands>(c_);
  memcpy(c->push, p, std::min<size_t>(n, sizeof c->push));
  c->pushed = true;
  constants(c, true);
  constants(c, false);
}

void VKAPI_CALL CmdBindPipeline(VkCommandBuffer c_, VkPipelineBindPoint w, VkPipeline p_) {
  Commands* c = to<Commands>(c_);
  Pipe* p = to<Pipe>(p_);
  (w == VK_PIPELINE_BIND_POINT_COMPUTE ? c->compute : c->draw) = p;
  c->l->SetPipelineState(p->p);
  if (!p->draws) return;
  c->l->IASetPrimitiveTopology(p->how);
  if (!rates) return;
  const D3D12_SHADING_RATE_COMBINER k[2] = { p->two ? D3D12_SHADING_RATE_COMBINER_OVERRIDE
                                                    : D3D12_SHADING_RATE_COMBINER_PASSTHROUGH,
                                             D3D12_SHADING_RATE_COMBINER_PASSTHROUGH };
  c->l->RSSetShadingRate(D3D12_SHADING_RATE_1X1, k);
}

void VKAPI_CALL CmdBindDescriptorSets(VkCommandBuffer c_, VkPipelineBindPoint w, VkPipelineLayout, uint32_t, uint32_t,
                                      const VkDescriptorSet* s_, uint32_t, const uint32_t*) {
  Commands* c = to<Commands>(c_);
  Set* s = to<Set>(*s_);
  if (w == VK_PIPELINE_BIND_POINT_GRAPHICS) {
    // what is drawn over the scene reads its depth and nothing else
    change(c, s->p[1], SRV);
    c->l->SetGraphicsRootDescriptorTable(4, gpu(s->at));
    return;
  }
  for (UINT i = 0; i < SET; i++)
    if (s->p[i]) change(c, s->p[i], s->store[i] ? UAV : SRV);
  c->l->SetComputeRootDescriptorTable(4, gpu(s->at));
}

void VKAPI_CALL CmdDispatch(VkCommandBuffer c_, uint32_t x, uint32_t y, uint32_t z) {
  Commands* c = to<Commands>(c_);
  c->l->Dispatch(x, y, z);
  c->wrote = true;
}

void VKAPI_CALL CmdPipelineBarrier2(VkCommandBuffer c_, const VkDependencyInfo* d) {
  Commands* c = to<Commands>(c_);
  settle(c);
  for (uint32_t i = 0; i < d->imageMemoryBarrierCount; i++)
    if (d->pImageMemoryBarriers[i].newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR)
      change(c, to<Picture>(d->pImageMemoryBarriers[i].image), D3D12_RESOURCE_STATE_PRESENT);
}

void VKAPI_CALL CmdFillBuffer(VkCommandBuffer c_, VkBuffer b_, VkDeviceSize, VkDeviceSize, uint32_t v) {
  Commands* c = to<Commands>(c_);
  Buffer* b = to<Buffer>(b_);
  know(c, b);
  const UINT all[4] = { v, v, v, v };
  c->l->ClearUnorderedAccessViewUint(gpu(b->slot), cpu(unseen, b->slot, step), b->r, all, 0, nullptr);
  c->wrote = true;
}

void VKAPI_CALL CmdCopyBuffer(VkCommandBuffer c_, VkBuffer a_, VkBuffer b_, uint32_t n, const VkBufferCopy* k) {
  Commands* c = to<Commands>(c_);
  Buffer *a = to<Buffer>(a_), *b = to<Buffer>(b_);
  know(c, a);
  know(c, b);
  change(c, a->r, UAV, FROM);
  change(c, b->r, UAV, TO);
  for (uint32_t i = 0; i < n; i++) c->l->CopyBufferRegion(b->r, k[i].dstOffset, a->r, k[i].srcOffset, k[i].size);
  change(c, a->r, FROM, UAV);
  change(c, b->r, TO, UAV);
}

void VKAPI_CALL CmdWriteBufferMarker2(VkCommandBuffer c_, VkPipelineStageFlags2 s, VkBuffer b, VkDeviceSize at, uint32_t v) {
  Buffer* x = to<Buffer>(b);
  if (!x->marks) {
    x->marks = true;
    Commands* c = to<Commands>(c_);
    if (std::find(c->known.begin(), c->known.end(), x) != c->known.end()) change(c, x->r, UAV, TO);
  }
  const D3D12_WRITEBUFFERIMMEDIATE_PARAMETER p{ x->r->GetGPUVirtualAddress() + at, v };
  const auto m = s == VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT ? D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_IN
                                                          : D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_OUT;
  to<Commands>(c_)->l->WriteBufferImmediate(1, &p, &m);
}

// ---- drawing

void VKAPI_CALL CmdBeginRendering(VkCommandBuffer c_, const VkRenderingInfo* r) {
  Commands* c = to<Commands>(c_);
  D3D12_CPU_DESCRIPTOR_HANDLE t[8], z{};
  for (uint32_t i = 0; i < r->colorAttachmentCount; i++) {
    const auto& a = r->pColorAttachments[i];
    View* v = to<View>(a.imageView);
    change(c, v->p, D3D12_RESOURCE_STATE_RENDER_TARGET);
    t[i] = cpu(targets, v->target, targetStep);
    if (a.loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR) c->l->ClearRenderTargetView(t[i], a.clearValue.color.float32, 0, nullptr);
    if (a.loadOp == VK_ATTACHMENT_LOAD_OP_DONT_CARE) c->l->DiscardResource(v->p->r, nullptr);
  }
  if (const auto* a = r->pDepthAttachment) {
    View* v = to<View>(a->imageView);
    change(c, v->p, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    z = cpu(depths, v->depth, depthStep);
    if (a->loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR)
      c->l->ClearDepthStencilView(z, D3D12_CLEAR_FLAG_DEPTH, a->clearValue.depthStencil.depth, 0, 0, nullptr);
  }
  c->l->OMSetRenderTargets(r->colorAttachmentCount, t, FALSE, r->pDepthAttachment ? &z : nullptr);
}

void VKAPI_CALL CmdEndRendering(VkCommandBuffer) {}

void VKAPI_CALL CmdSetViewport(VkCommandBuffer c, uint32_t, uint32_t, const VkViewport* v) {
  const D3D12_VIEWPORT x{ v->x, v->y, v->width, v->height, v->minDepth, v->maxDepth };
  to<Commands>(c)->l->RSSetViewports(1, &x);
}

void VKAPI_CALL CmdSetScissor(VkCommandBuffer c, uint32_t, uint32_t, const VkRect2D* s) {
  const D3D12_RECT x{ s->offset.x, s->offset.y, LONG(s->offset.x + s->extent.width), LONG(s->offset.y + s->extent.height) };
  to<Commands>(c)->l->RSSetScissorRects(1, &x);
}

void VKAPI_CALL CmdDraw(VkCommandBuffer c_, uint32_t v, uint32_t n, uint32_t fv, uint32_t fi) {
  Commands* c = to<Commands>(c_);
  const UINT first[2] = { fv, fi };
  c->l->SetGraphicsRoot32BitConstants(1, 2, first, 0);
  c->l->DrawInstanced(v, n, fv, fi);
}

void drawIndirect(Commands* c, Buffer* b, UINT64 at, uint32_t n, uint32_t by, bool indexed) {
  const UINT words = indexed ? 5 : 4, bytes = n * (words + 2) * 4;
  if (!c->args) {
    c->args = makeBuffer(ARGS, true, true);
    if (!c->args) return;
  }
  if (c->argsUsed + bytes > ARGS) return;
  settle(c);
  change(c, c->args, D3D12_RESOURCE_STATE_COMMON, UAV);
  const UINT k[5] = { n, words, (UINT)at, (UINT)c->argsUsed, by };
  c->l->SetPipelineState(convert);
  c->l->SetComputeRoot32BitConstants(0, 5, k, 0);
  c->l->SetComputeRootUnorderedAccessView(7, b->r->GetGPUVirtualAddress());
  c->l->SetComputeRootUnorderedAccessView(5, c->args->GetGPUVirtualAddress());
  c->l->Dispatch((n + 63) / 64, 1, 1);
  change(c, c->args, UAV, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
  if (c->pushed) constants(c, true);
  c->l->SetPipelineState(c->draw->p);
  c->l->ExecuteIndirect(indirect[indexed], n, c->args, c->argsUsed, nullptr, 0);
  change(c, c->args, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COMMON);
  c->argsUsed += bytes;
}

void VKAPI_CALL CmdDrawIndirect(VkCommandBuffer c, VkBuffer b, VkDeviceSize at, uint32_t n, uint32_t by) {
  drawIndirect(to<Commands>(c), to<Buffer>(b), at, n, by, false);
}

void VKAPI_CALL CmdDrawIndexedIndirect(VkCommandBuffer c, VkBuffer b, VkDeviceSize at, uint32_t n, uint32_t by) {
  drawIndirect(to<Commands>(c), to<Buffer>(b), at, n, by, true);
}

void VKAPI_CALL CmdBindIndexBuffer(VkCommandBuffer c_, VkBuffer b_, VkDeviceSize at, VkIndexType) {
  Commands* c = to<Commands>(c_);
  Buffer* b = to<Buffer>(b_);
  if (c->indexOf != b) {  // the shaders write them once in a frame, before anything is drawn
    if (c->indexSize < b->size) {
      drop(c->index);
      c->index = makeBuffer(b->size, true, false);
      c->indexSize = c->index ? b->size : 0;
    }
    if (!c->index) return;
    settle(c);
    know(c, b);
    change(c, b->r, UAV, FROM);
    change(c, c->index, c->indexOf ? D3D12_RESOURCE_STATE_INDEX_BUFFER : D3D12_RESOURCE_STATE_COMMON, TO);
    c->l->CopyBufferRegion(c->index, 0, b->r, 0, b->size);
    change(c, c->index, TO, D3D12_RESOURCE_STATE_INDEX_BUFFER);
    change(c, b->r, FROM, UAV);
    c->indexOf = b;
  }
  const D3D12_INDEX_BUFFER_VIEW v{ c->index->GetGPUVirtualAddress() + at, UINT(b->size - at), DXGI_FORMAT_R32_UINT };
  c->l->IASetIndexBuffer(&v);
}

// ---- pictures into memory and onto the window

void VKAPI_CALL CmdCopyImageToBuffer(VkCommandBuffer c_, VkImage i, VkImageLayout, VkBuffer b_, uint32_t,
                                     const VkBufferImageCopy* k) {
  Commands* c = to<Commands>(c_);
  Picture* p = to<Picture>(i);
  Buffer* b = to<Buffer>(b_);
  const UINT w = k->imageExtent.width, h = k->imageExtent.height, tight = w * 4, pitch = (tight + 255) & ~255u;
  know(c, b);
  change(c, p, FROM);
  change(c, b->r, UAV, TO);
  // DirectX wants rows of whole 256 bytes: by way of a buffer of its own, if they are not
  ID3D12Resource* into = b->r;
  if (pitch != tight) {
    if (c->rowsSize < (UINT64)pitch * h) {
      drop(c->rows);
      c->rows = makeBuffer((UINT64)pitch * h, true, false);
      c->rowsSize = c->rows ? (UINT64)pitch * h : 0;
    }
    if (!c->rows) return;
    into = c->rows;
    change(c, into, D3D12_RESOURCE_STATE_COMMON, TO);
  }
  D3D12_TEXTURE_COPY_LOCATION d{ into, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT },
      s{ p->r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
  d.PlacedFootprint = { 0, { DXGI_FORMAT_R8G8B8A8_UNORM, w, h, 1, pitch } };
  const D3D12_BOX box{ 0, 0, 0, w, h, 1 };
  c->l->CopyTextureRegion(&d, 0, 0, 0, &s, &box);
  if (into != b->r) {
    change(c, into, TO, FROM);
    for (UINT y = 0; y < h; y++) c->l->CopyBufferRegion(b->r, (UINT64)y * tight, into, (UINT64)y * pitch, tight);
    change(c, into, FROM, D3D12_RESOURCE_STATE_COMMON);
  }
  change(c, b->r, TO, UAV);
}

UINT windowTarget(Picture* p) {
  // the last places of the heap are the window's pictures'
  static std::map<ID3D12Resource*, UINT> at;
  static UINT next = 0;
  auto i = at.find(p->r);
  const UINT k = i != at.end() ? i->second : TARGETS - 1 - next++ % 8;
  at[p->r] = k;
  dev->CreateRenderTargetView(p->r, nullptr, cpu(targets, k, targetStep));
  return k;
}

void VKAPI_CALL CmdClearColorImage(VkCommandBuffer c_, VkImage i, VkImageLayout, const VkClearColorValue* v, uint32_t,
                                   const VkImageSubresourceRange*) {
  Commands* c = to<Commands>(c_);
  Picture* p = to<Picture>(i);
  change(c, p, D3D12_RESOURCE_STATE_RENDER_TARGET);
  c->l->ClearRenderTargetView(cpu(targets, windowTarget(p), targetStep), v->float32, 0, nullptr);
}

void VKAPI_CALL CmdBlitImage(VkCommandBuffer c_, VkImage a_, VkImageLayout, VkImage b_, VkImageLayout, uint32_t,
                             const VkImageBlit* k, VkFilter) {
  Commands* c = to<Commands>(c_);
  Picture *a = to<Picture>(a_), *b = to<Picture>(b_);
  const auto& t = k->dstOffsets;
  if (t[0].x == 0 && t[0].y == 0 && a->w == b->w && a->h == b->h && t[1].x == (int)b->w && t[1].y == (int)b->h) {
    change(c, a, FROM);
    change(c, b, TO);
    D3D12_TEXTURE_COPY_LOCATION d{ b->r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX },
        s{ a->r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    c->l->CopyTextureRegion(&d, 0, 0, 0, &s, nullptr);
    return;
  }
  // of another size: drawn
  static UINT turn = 0;
  const UINT at = BUFFERS + SETS * SET + turn++ % VIEWS;
  seeAs(a, at);
  change(c, a, SRV);
  change(c, b, D3D12_RESOURCE_STATE_RENDER_TARGET);
  const auto target = cpu(targets, windowTarget(b), targetStep);
  c->l->OMSetRenderTargets(1, &target, FALSE, nullptr);
  const D3D12_VIEWPORT v{ (float)t[0].x, (float)t[0].y, float(t[1].x - t[0].x), float(t[1].y - t[0].y), 0, 1 };
  const D3D12_RECT r{ t[0].x, t[0].y, t[1].x, t[1].y };
  c->l->RSSetViewports(1, &v);
  c->l->RSSetScissorRects(1, &r);
  if (rates) c->l->RSSetShadingRate(D3D12_SHADING_RATE_1X1, nullptr);
  c->l->SetGraphicsRootSignature(showRoot);
  c->l->SetGraphicsRootDescriptorTable(0, gpu(at));
  c->l->SetPipelineState(show);
  c->l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  c->l->DrawInstanced(3, 1, 0, 0);
  // the last drawing of a frame; for tidiness
  c->l->SetGraphicsRootSignature(root);
  c->l->SetGraphicsRootDescriptorTable(3, gpu(0));
}

// ---- time stamps

VkResult VKAPI_CALL CreateQueryPool(VkDevice, const VkQueryPoolCreateInfo* c, const VkAllocationCallbacks*, VkQueryPool* q) {
  auto* s = new Stamps{};
  s->count = c->queryCount;
  D3D12_QUERY_HEAP_DESC d{ D3D12_QUERY_HEAP_TYPE_TIMESTAMP, c->queryCount };
  const HRESULT r = dev->CreateQueryHeap(&d, IID_PPV_ARGS(&s->heap));
  D3D12_HEAP_PROPERTIES h{ D3D12_HEAP_TYPE_READBACK };
  D3D12_RESOURCE_DESC b{ D3D12_RESOURCE_DIMENSION_BUFFER, 0, c->queryCount * 8ull, 1, 1, 1, DXGI_FORMAT_UNKNOWN, { 1, 0 },
                         D3D12_TEXTURE_LAYOUT_ROW_MAJOR };
  if (FAILED(r) || FAILED(dev->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &b, TO, nullptr, IID_PPV_ARGS(&s->back))))
    return VK_ERROR_OUT_OF_DEVICE_MEMORY;
  s->back->Map(0, nullptr, (void**)&s->read);
  *q = (VkQueryPool)s;
  return VK_SUCCESS;
}

void VKAPI_CALL ResetQueryPool(VkDevice, VkQueryPool, uint32_t, uint32_t) {}

void VKAPI_CALL CmdWriteTimestamp2(VkCommandBuffer c_, VkPipelineStageFlags2, VkQueryPool q, uint32_t i) {
  Commands* c = to<Commands>(c_);
  Stamps* s = to<Stamps>(q);
  c->l->EndQuery(s->heap, D3D12_QUERY_TYPE_TIMESTAMP, i);
  for (auto& x : c->stamps)
    if (x.first == s) {
      x.second = std::max(x.second, i + 1);
      return;
    }
  c->stamps.push_back({ s, i + 1 });
}

VkResult VKAPI_CALL GetQueryPoolResults(VkDevice, VkQueryPool q, uint32_t from, uint32_t n, size_t, void* to_, VkDeviceSize,
                                        VkQueryResultFlags) {
  memcpy(to_, to<Stamps>(q)->read + from, n * 8);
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
  for (uint32_t i = 0; i < n; i++)
    if (const VkResult r = waitFor(to<Fence>(f[i])->at)) return r;
  return VK_SUCCESS;
}

VkResult run(VkCommandBuffer c, VkFence f) {
  ID3D12CommandList* l = to<Commands>(c)->l;
  queue->ExecuteCommandLists(1, &l);
  sayBounds();
  const HRESULT r = queue->Signal(line, ++lineAt);
  if (f) to<Fence>(f)->at = lineAt;
  return FAILED(r) ? is(r) : is(dev->GetDeviceRemovedReason());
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

HWND shownIn = nullptr;

void close(Swap* s) {
  for (auto& p : s->p) drop(p.r);
  s->p.clear();
  drop(s->s);
}

VkResult VKAPI_CALL CreateSwapchainKHR(VkDevice, const VkSwapchainCreateInfoKHR* c, const VkAllocationCallbacks*,
                                       VkSwapchainKHR* to_) {
  idle();
  if (c->oldSwapchain) close(to<Swap>(c->oldSwapchain));  // a window can have only one
  auto* s = new Swap;
  shownIn = to<Surface>(c->surface)->hwnd;
  BOOL tear = FALSE;
  factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tear, sizeof tear);
  const bool free = c->presentMode != VK_PRESENT_MODE_FIFO_KHR;
  s->w = c->imageExtent.width;
  s->h = c->imageExtent.height;
  s->interval = free ? 0 : 1;
  s->flags = free && tear ? DXGI_PRESENT_ALLOW_TEARING : 0;
  DXGI_SWAP_CHAIN_DESC1 d{};
  d.Width = s->w;
  d.Height = s->h;
  d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  d.SampleDesc.Count = 1;
  d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  d.BufferCount = c->minImageCount;
  d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  d.Flags = tear ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
  IDXGISwapChain1* one = nullptr;
  HRESULT r = factory->CreateSwapChainForHwnd(queue, shownIn, &d, nullptr, nullptr, &one);
  if (SUCCEEDED(r)) r = one->QueryInterface(IID_PPV_ARGS(&s->s));
  drop(one);
  if (FAILED(r)) return is(r);
  factory->MakeWindowAssociation(shownIn, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
  s->p.resize(d.BufferCount);
  for (UINT i = 0; i < d.BufferCount; i++) {
    s->s->GetBuffer(i, IID_PPV_ARGS(&s->p[i].r));
    s->p[i].format = d.Format;
    s->p[i].w = s->w;
    s->p[i].h = s->h;
    s->p[i].window = true;
  }
  *to_ = (VkSwapchainKHR)s;
  return VK_SUCCESS;
}

void VKAPI_CALL DestroySwapchainKHR(VkDevice, VkSwapchainKHR s, const VkAllocationCallbacks*) {
  if (Swap* x = to<Swap>(s)) {
    close(x);
    delete x;
  }
}

VkResult VKAPI_CALL GetSwapchainImagesKHR(VkDevice, VkSwapchainKHR s, uint32_t* n, VkImage* i) {
  std::vector<VkImage> all;
  for (auto& p : to<Swap>(s)->p) all.push_back((VkImage)&p);
  return list(n, i, all);
}

VkResult VKAPI_CALL AcquireNextImageKHR(VkDevice, VkSwapchainKHR s_, uint64_t, VkSemaphore, VkFence, uint32_t* i) {
  Swap* s = to<Swap>(s_);
  RECT r{};
  GetClientRect(shownIn, &r);
  if (r.right > 0 && r.bottom > 0 && ((UINT)r.right != s->w || (UINT)r.bottom != s->h)) return VK_ERROR_OUT_OF_DATE_KHR;
  *i = s->s->GetCurrentBackBufferIndex();
  return VK_SUCCESS;
}

VkResult VKAPI_CALL QueuePresentKHR(VkQueue, const VkPresentInfoKHR* p) {
  Swap* s = to<Swap>(p->pSwapchains[0]);
  return is(s->s->Present(s->interval, s->flags));
}

// ---- by name

PFN_vkVoidFunction VKAPI_CALL GetDeviceProcAddr(VkDevice, const char* n) {
  return strcmp(n, "vkCmdWriteBufferMarker2AMD") ? nullptr : (PFN_vkVoidFunction)CmdWriteBufferMarker2;
}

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

FARPROC WINAPI hook(unsigned what, DelayLoadInfo* i) {
  if (realVulkan() || _stricmp(i->szDll, "vulkan-1.dll")) return nullptr;
  if (what == dliNotePreLoadLibrary) return (FARPROC)GetModuleHandleW(nullptr);
  if (what != dliNotePreGetProcAddress) return nullptr;
  if (opengl::on) {
    if (FARPROC f = opengl::function(i->dlp.szProcName)) return f;
  } else
    for (auto& f : ALL)
      if (!strcmp(f.name, i->dlp.szProcName)) return f.f;
  // a function that the game has begun to use and that is missing here
  const std::string s = std::string(opengl::on ? "OpenGL" : "DirectX 12") + " cannot do this yet: " + i->dlp.szProcName;
  MessageBoxA(nullptr, s.c_str(), "Atomics Physics Engine", MB_ICONERROR);
  TerminateProcess(GetCurrentProcess(), 1);
  return nullptr;
}

}  // namespace

std::string dx12::why() {
  char b[200];
  const HRESULT r = dev->GetDeviceRemovedReason();
  LARGE_INTEGER v{};
  adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v);
  snprintf(b, sizeof b, "Windows says: %08lx (%s), driver %u.%u.%u.%u", (unsigned long)r,
           r == DXGI_ERROR_DEVICE_HUNG             ? "the card was given wrong commands or took too long"
           : r == DXGI_ERROR_DEVICE_REMOVED        ? "the card is gone"
           : r == DXGI_ERROR_DEVICE_RESET          ? "the card was reset"
           : r == DXGI_ERROR_DRIVER_INTERNAL_ERROR ? "an error in the driver"
                                                   : "other",
           HIWORD(v.HighPart), LOWORD(v.HighPart), HIWORD(v.LowPart), LOWORD(v.LowPart));
  std::string s = b;
  ID3D12DeviceRemovedExtendedData* d = nullptr;
  D3D12_DRED_PAGE_FAULT_OUTPUT p{};
  if (SUCCEEDED(dev->QueryInterface(IID_PPV_ARGS(&d))) && SUCCEEDED(d->GetPageFaultAllocationOutput(&p)) && p.PageFaultVA) {
    snprintf(b, sizeof b, "\n  a wrong address was used: %llx%s", p.PageFaultVA,
             p.pHeadRecentFreedAllocationNode ? ", of something already given back" : "");
    s += b;
  }
  drop(d);
  return s;
}

extern "C" const PfnDliHook __pfnDliNotifyHook2 = hook;
