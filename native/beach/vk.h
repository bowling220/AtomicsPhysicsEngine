// Vulkan 1.3 core: window surface, device, swapchain, buffers reached by address, pipelines, frame loop, timings.
// No descriptor sets anywhere: shaders get one push-constant pointer and follow it to everything else.
#pragma once
#ifdef _WIN32
#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <vulkan/vulkan.h>
#include "dlss.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace vk {

[[noreturn]] inline void die(const std::string& m) { throw std::runtime_error(m); }

inline void ok(VkResult r, const char* what) {
  if (r < 0) die(std::string(what) + " failed, VkResult " + std::to_string(r));
}

struct Buffer {
  VkBuffer b = {};
  VkDeviceMemory m = {};
  VkDeviceAddress at = 0;
  void* map = nullptr;
  VkDeviceSize size = 0;
};

struct Image {
  VkImage i = {};
  VkDeviceMemory m = {};
  VkImageView v = {};
};

// the memory of the card itself: its largest heap
inline VkDeviceSize cardMemory(const VkPhysicalDeviceMemoryProperties& m) {
  VkDeviceSize s = 0;
  for (uint32_t i = 0; i < m.memoryHeapCount; i++)
    if (m.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) s = std::max(s, m.memoryHeaps[i].size);
  return s;
}

struct Push {
  VkDeviceAddress g;
  uint32_t u, s, f, k, b;
  float t, dt;
};

struct Context {
  static constexpr int FRAMES = 2, STAMPS = 64;
  static constexpr VkFormat COLOR = VK_FORMAT_R8G8B8A8_UNORM, DEPTH = VK_FORMAT_D32_SFLOAT;
  VkInstance inst = {};
  VkPhysicalDevice gpu = {};
  VkDevice dev = {};
  VkQueue queue = {};
  uint32_t family = 0;
  // a second queue for the simulation, so that it runs beside the drawing of the frame before: on a family of its own that only
  // computes if the card has one, else a second queue of the same family. serial: this frame does everything on the one queue,
  // one after another (tests that time each pass)
  VkQueue simQueue = {};
  uint32_t simFamily = 0;
  bool canAsync = false, serial = false;
  VkCommandPool simPool = {};
  VkSemaphore simLine = {};
  uint64_t simValue = 0;
  bool simStamps = false;
  VkPhysicalDeviceProperties props = {};
  VkPhysicalDeviceMemoryProperties memp = {};
  VkSurfaceKHR surf = {};
  VkSwapchainKHR swap = {};
  std::vector<VkImage> images;
  std::vector<VkSemaphore> drawn;
  // forced: the size of a film, whatever the window has. box: where the picture lies in the window. clean: gets the picture
  // before anything is written on it
  VkExtent2D forced = {}, box = {};
  int boxX = 0, boxY = 0;
  Buffer* clean = nullptr;
  // plain, motion: what DLSS reads, the scene with its dim places and mirrors, and how far each point moved
  VkExtent2D size = {}, low = {};
  float big = 1; /* the scene can be drawn larger than the window, up to this much */
  Image resolved, depthOne, hist[2], out, plain, motion;
  Dlss dlss;
  bool useDlss = false, flipJit = false;
  float frameMs = 16;
  // low: what the scene is drawn at, into resolved and depthOne. upscale.comp builds the window's picture, out, from many frames
  float scale = 1;
  VkDescriptorSetLayout picLayout = {};
  VkPipelineLayout layoutPic = {};
  VkDescriptorPool picPool = {};
  VkDescriptorSet picSet[2] = {};
  VkSampler linear = {};
  bool histNew = true;
  uint64_t built = 0;
  bool vsync = false, resized = false;
  VkPipelineLayout layout = {};
  VkCommandPool pool = {};

  struct Frame {
    VkCommandBuffer cmd, sim = {};
    VkSemaphore acquired;
    VkFence done, simDone = {};
    VkQueryPool stamps, simStampPool = {};
    int n = 0, ns = 0;
    bool async = false, simBusy = false;
  } fr[FRAMES];

  uint64_t frame = 0;
  uint32_t image = 0;
  // simMs, viewMs: the two queues' milliseconds, smoothed; gpuMs(): how long a frame keeps the card busy
  double ms[STAMPS] = {}, waited = 0, simMs = 0, viewMs = 0;
  int errors = 0;

  double gpuMs() const { return lastAsync ? std::max(simMs, viewMs) : viewMs; }

  // where this frame's simulation is recorded
  VkCommandBuffer sim() const {
    const Frame& f = fr[frame % FRAMES];
    return f.async ? f.sim : f.cmd;
  }

  // waited: seconds the processor has spent waiting for the card, in begin(), all told   // GPU milliseconds between stamps,
  // smoothed; validation messages
  bool async() const { return fr[frame % FRAMES].async; }

  static VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT, VkDebugUtilsMessageTypeFlagsEXT,
                                                  const VkDebugUtilsMessengerCallbackDataEXT* d, void* u) {
    if (++((Context*)u)->errors <= 20) fprintf(stderr, "validation: %s\n", d->pMessage);
    return VK_FALSE;
  }

  void init(HINSTANCE hi, HWND hw, bool validate, bool sync) {
    vsync = sync;
    VkApplicationInfo app{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
    app.pApplicationName = "Atomics Physics Engine";
    app.apiVersion = VK_API_VERSION_1_3;
    const char* layer = "VK_LAYER_KHRONOS_validation";
    std::vector<const char*> ext = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
    std::vector<const char*> dlssInst, dlssDev;
    Dlss::wants(dlssInst, dlssDev);
    auto add = [](std::vector<const char*>& to, const std::vector<const char*>& want,
                  const std::vector<VkExtensionProperties>& have) {
      for (auto w : want) {
        bool got = false, known = false;
        for (auto t : to) got |= !strcmp(t, w);
        for (auto& h : have) known |= !strcmp(h.extensionName, w);
        if (known && !got) to.push_back(w);
      }
    };
    {
      uint32_t n = 0;
      vkEnumerateInstanceExtensionProperties(nullptr, &n, nullptr);
      std::vector<VkExtensionProperties> e(n);
      vkEnumerateInstanceExtensionProperties(nullptr, &n, e.data());
      add(ext, dlssInst, e);
    }
    VkDebugUtilsMessengerCreateInfoEXT dm{ VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT };
    dm.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    dm.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT;
    dm.pfnUserCallback = onMessage;
    dm.pUserData = this;
    VkInstanceCreateInfo ic{ VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
    ic.pApplicationInfo = &app;
    if (validate) {
      ext.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
      ic.enabledLayerCount = 1;
      ic.ppEnabledLayerNames = &layer;
      ic.pNext = &dm;
    }
    ic.enabledExtensionCount = (uint32_t)ext.size();
    ic.ppEnabledExtensionNames = ext.data();
    ok(vkCreateInstance(&ic, nullptr, &inst), "vkCreateInstance");
    if (validate) {
      VkDebugUtilsMessengerEXT h;
      auto f = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(inst, "vkCreateDebugUtilsMessengerEXT");
      f(inst, &dm, nullptr, &h);
    }
    VkWin32SurfaceCreateInfoKHR sc{ VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
    sc.hinstance = hi;
    sc.hwnd = hw;
    ok(vkCreateWin32SurfaceKHR(inst, &sc, nullptr, &surf), "surface");

    // a GPU with Vulkan 1.3 and one queue that does graphics, compute and presenting; a discrete one if there is a choice
    // of two cards of a kind the one with more memory
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, nullptr);
    std::vector<VkPhysicalDevice> all(n);
    vkEnumeratePhysicalDevices(inst, &n, all.data());
    int64_t best = -1;
    for (auto d : all) {
      VkPhysicalDeviceProperties p;
      vkGetPhysicalDeviceProperties(d, &p);
      if (p.apiVersion < VK_API_VERSION_1_3) continue;
      uint32_t q = 0;
      vkGetPhysicalDeviceQueueFamilyProperties(d, &q, nullptr);
      std::vector<VkQueueFamilyProperties> f(q);
      vkGetPhysicalDeviceQueueFamilyProperties(d, &q, f.data());
      for (uint32_t i = 0; i < q; i++) {
        VkBool32 can = 0;
        vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surf, &can);
        const VkQueueFlags need = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
        if (!can || (f[i].queueFlags & need) != need) continue;
        VkPhysicalDeviceMemoryProperties mp;
        vkGetPhysicalDeviceMemoryProperties(d, &mp);
        const int64_t score = (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2
                               : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU        ? 0
                                                                                    : 1) *
                                  (int64_t(1) << 44) +
                              (int64_t)cardMemory(mp);
        if (score > best) {
          best = score;
          gpu = d;
          family = i;
          props = p;
        }
        break;
      }
    }
    if (best < 0) die("No graphics card with Vulkan 1.3 found. A newer driver from NVIDIA, AMD or Intel may bring it.");
    vkGetPhysicalDeviceMemoryProperties(gpu, &memp);
    {
      uint32_t q = 0;
      vkGetPhysicalDeviceQueueFamilyProperties(gpu, &q, nullptr);
      std::vector<VkQueueFamilyProperties> f(q);
      vkGetPhysicalDeviceQueueFamilyProperties(gpu, &q, f.data());
      for (uint32_t i = 0; i < q && !canAsync; i++)
        if ((f[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && !(f[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && f[i].queueCount > 0) {
          simFamily = i;
          canAsync = true;
        }
      if (!canAsync && f[family].queueCount > 1) {
        simFamily = family;
        canAsync = true;
      }
      if (canAsync) simStamps = f[simFamily].timestampValidBits > 0;
    }
    VkPhysicalDeviceVulkan13Features f13{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    f13.dynamicRendering = f13.synchronization2 = VK_TRUE;
    VkPhysicalDeviceVulkan12Features f12{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    f12.pNext = &f13;
    f12.bufferDeviceAddress = f12.scalarBlockLayout = f12.hostQueryReset = VK_TRUE;
    f13.shaderDemoteToHelperInvocation = VK_TRUE;
    const float pri[2] = { 1, 1 };
    VkDeviceQueueCreateInfo qc{ VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
    qc.queueFamilyIndex = family;
    qc.queueCount = canAsync && simFamily == family ? 2 : 1;
    qc.pQueuePriorities = pri;
    VkDeviceQueueCreateInfo qs[2] = { qc, qc };
    qs[1].queueFamilyIndex = simFamily;
    qs[1].queueCount = 1;
    const uint32_t nq = canAsync && simFamily != family ? 2 : 1;
    f12.timelineSemaphore = VK_TRUE;
    VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
    {
      uint32_t n = 0;
      vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, nullptr);
      std::vector<VkExtensionProperties> e(n);
      vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, e.data());
      for (auto& x : e)
        if (!strcmp(x.extensionName, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
          VkPhysicalDeviceFeatures2 q{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
          q.pNext = &fsr;
          vkGetPhysicalDeviceFeatures2(gpu, &q);
          coarse = fsr.primitiveFragmentShadingRate && fsr.pipelineFragmentShadingRate;
        }
    }
    // two pixels shaded at once, where the card can
    fsr.attachmentFragmentShadingRate = VK_FALSE;
    fsr.pNext = nullptr;
    if (coarse) f13.pNext = &fsr;
    std::vector<const char*> de = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    if (coarse) de.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    {
      uint32_t n = 0;
      vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, nullptr);
      std::vector<VkExtensionProperties> e(n);
      vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, e.data());
      add(de, dlssDev, e);
    }
    VkDeviceCreateInfo dc{ VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
    dc.pNext = &f12;
    dc.queueCreateInfoCount = nq;
    dc.pQueueCreateInfos = qs;
    VkPhysicalDeviceFeatures f10{};
    f10.shaderStorageImageExtendedFormats = f10.multiDrawIndirect = f10.drawIndirectFirstInstance = VK_TRUE;
    dc.pEnabledFeatures = &f10;
    dc.enabledExtensionCount = (uint32_t)de.size();
    dc.ppEnabledExtensionNames = de.data();
    ok(vkCreateDevice(gpu, &dc, nullptr, &dev), "vkCreateDevice");
    loadMade();
    vkGetDeviceQueue(dev, family, 0, &queue);
    if (canAsync) vkGetDeviceQueue(dev, simFamily, simFamily == family ? 1 : 0, &simQueue);
    // to rule the second queue out
    if (const char* e = getenv("ATOMICS_SERIAL"); e && *e == '1') canAsync = false;
    {
      wchar_t t[MAX_PATH] = {};
      GetTempPathW(MAX_PATH - 16, t);
      wcscat(t, L"AtomicsDLSS");
      CreateDirectoryW(t, nullptr);
      dlss.start(inst, gpu, dev, t);
    }

    VkPushConstantRange pr{ VK_SHADER_STAGE_ALL, 0, sizeof(Push) };
    VkPipelineLayoutCreateInfo lc{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
    lc.pushConstantRangeCount = 1;
    lc.pPushConstantRanges = &pr;
    ok(vkCreatePipelineLayout(dev, &lc, nullptr, &layout), "layout");
    // the only descriptors: the pictures upscale.comp reads and writes
    {
      VkDescriptorSetLayoutBinding b[7];
      for (uint32_t i = 0; i < 7; i++)
        b[i] = { i, i < 3 ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1,
                 VK_SHADER_STAGE_COMPUTE_BIT, nullptr };
      VkDescriptorSetLayoutCreateInfo d{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
      d.bindingCount = 7;
      d.pBindings = b;
      ok(vkCreateDescriptorSetLayout(dev, &d, nullptr, &picLayout), "picture layout");
      lc.setLayoutCount = 1;
      lc.pSetLayouts = &picLayout;
      ok(vkCreatePipelineLayout(dev, &lc, nullptr, &layoutPic), "layout");
      VkDescriptorPoolSize z[2] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 6 }, { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 8 } };
      VkDescriptorPoolCreateInfo p{ VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
      p.maxSets = 2;
      p.poolSizeCount = 2;
      p.pPoolSizes = z;
      ok(vkCreateDescriptorPool(dev, &p, nullptr, &picPool), "picture pool");
      VkDescriptorSetLayout two[2] = { picLayout, picLayout };
      VkDescriptorSetAllocateInfo a{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
      a.descriptorPool = picPool;
      a.descriptorSetCount = 2;
      a.pSetLayouts = two;
      ok(vkAllocateDescriptorSets(dev, &a, picSet), "picture sets");
      VkSamplerCreateInfo q{ VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
      q.magFilter = q.minFilter = VK_FILTER_LINEAR;
      q.addressModeU = q.addressModeV = q.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
      ok(vkCreateSampler(dev, &q, nullptr, &linear), "sampler");
    }
    VkCommandPoolCreateInfo pc{ VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
    pc.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pc.queueFamilyIndex = family;
    vkCreateCommandPool(dev, &pc, nullptr, &pool);
    if (canAsync) {
      pc.queueFamilyIndex = simFamily;
      vkCreateCommandPool(dev, &pc, nullptr, &simPool);
      VkSemaphoreTypeCreateInfo t{ VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO };
      t.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
      VkSemaphoreCreateInfo s{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
      s.pNext = &t;
      ok(vkCreateSemaphore(dev, &s, nullptr, &simLine), "timeline");
    }
    for (auto& f : fr) {
      VkCommandBufferAllocateInfo a{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
      a.commandPool = pool;
      a.commandBufferCount = 1;
      vkAllocateCommandBuffers(dev, &a, &f.cmd);
      VkSemaphoreCreateInfo s{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
      vkCreateSemaphore(dev, &s, nullptr, &f.acquired);
      VkFenceCreateInfo fc{ VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
      fc.flags = VK_FENCE_CREATE_SIGNALED_BIT;
      vkCreateFence(dev, &fc, nullptr, &f.done);
      VkQueryPoolCreateInfo q{ VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };
      q.queryType = VK_QUERY_TYPE_TIMESTAMP;
      q.queryCount = STAMPS;
      vkCreateQueryPool(dev, &q, nullptr, &f.stamps);
      vkResetQueryPool(dev, f.stamps, 0, STAMPS);
      if (canAsync) {
        a.commandPool = simPool;
        vkAllocateCommandBuffers(dev, &a, &f.sim);
        {
          VkFenceCreateInfo u{ VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
          vkCreateFence(dev, &u, nullptr, &f.simDone);
        }
        vkCreateQueryPool(dev, &q, nullptr, &f.simStampPool);
        vkResetQueryPool(dev, f.simStampPool, 0, STAMPS);
      }
    }
    makeSwapchain();
  }

  // memory taken and not given back
  VkDeviceSize held = 0;
  std::unordered_map<VkDeviceMemory, VkDeviceSize> pieces;

  void release(VkDeviceMemory m) {
    if (auto i = pieces.find(m); i != pieces.end()) {
      held -= i->second;
      pieces.erase(i);
    }
    vkFreeMemory(dev, m, nullptr);
  }

  VkDeviceMemory allocate(VkMemoryRequirements r, VkMemoryPropertyFlags want, bool address) {
    for (uint32_t i = 0; i < memp.memoryTypeCount; i++)
      if ((r.memoryTypeBits >> i & 1) && (memp.memoryTypes[i].propertyFlags & want) == want &&
          !(memp.memoryTypes[i].propertyFlags &
            (VK_MEMORY_PROPERTY_DEVICE_COHERENT_BIT_AMD | VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD))) {
        // AMD's two kinds for debugging need a feature that is not asked for
        VkMemoryAllocateFlagsInfo fl{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO };
        fl.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        VkMemoryAllocateInfo a{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
        a.pNext = address ? &fl : nullptr;
        a.allocationSize = r.size;
        a.memoryTypeIndex = i;
        VkDeviceMemory m;
        ok(vkAllocateMemory(dev, &a, nullptr, &m), "vkAllocateMemory");
        held += r.size;
        pieces[m] = r.size;
        return m;
      }
    // slower to read, but every card has it
    if (want & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) return allocate(r, want & ~VK_MEMORY_PROPERTY_HOST_CACHED_BIT, address);
    die("No suitable GPU memory type.");
  }

  // onGpu: fast, not readable by the CPU. Otherwise mapped for good, for globals and read-back.
  Buffer buffer(VkDeviceSize bytes, bool onGpu) {
    Buffer b;
    b.size = bytes;
    VkBufferCreateInfo c{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    c.size = bytes;
    c.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    // both queues use every buffer
    const uint32_t fam[2] = { family, simFamily };
    if (canAsync && simFamily != family) {
      c.sharingMode = VK_SHARING_MODE_CONCURRENT;
      c.queueFamilyIndexCount = 2;
      c.pQueueFamilyIndices = fam;
    }
    ok(vkCreateBuffer(dev, &c, nullptr, &b.b), "vkCreateBuffer");
    VkMemoryRequirements r;
    vkGetBufferMemoryRequirements(dev, b.b, &r);
    b.m = allocate(
        r,
        onGpu ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        true);
    vkBindBufferMemory(dev, b.b, b.m, 0);
    VkBufferDeviceAddressInfo ai{ VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO };
    ai.buffer = b.b;
    b.at = vkGetBufferDeviceAddress(dev, &ai);
    if (!onGpu) {
      vkMapMemory(dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.map);
      memset(b.map, 0, (size_t)bytes);
    }
    return b;
  }

  // memory the processor reads fast: for pictures that are to be saved, one after another
  Buffer readback(VkDeviceSize bytes) {
    Buffer b;
    b.size = bytes;
    VkBufferCreateInfo c{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    c.size = bytes;
    c.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    ok(vkCreateBuffer(dev, &c, nullptr, &b.b), "vkCreateBuffer");
    VkMemoryRequirements r;
    vkGetBufferMemoryRequirements(dev, b.b, &r);
    b.m = allocate(
        r, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
        false);
    vkBindBufferMemory(dev, b.b, b.m, 0);
    vkMapMemory(dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.map);
    return b;
  }

  void destroy(Buffer& b) {
    vkDestroyBuffer(dev, b.b, nullptr);
    release(b.m);
    b = {};
  }

  Image target(VkFormat f, VkSampleCountFlagBits s, VkImageUsageFlags use, VkImageAspectFlags as, float big_ = 1) {
    Image t;
    VkImageCreateInfo c{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
    c.imageType = VK_IMAGE_TYPE_2D;
    c.format = f;
    c.extent = { uint32_t(size.width * big_ + 2), uint32_t(size.height * big_ + 2), 1 };
    if (big_ == 1) c.extent = { size.width, size.height, 1 };
    c.mipLevels = c.arrayLayers = 1;
    c.samples = s;
    c.usage = use;
    ok(vkCreateImage(dev, &c, nullptr, &t.i), "vkCreateImage");
    VkMemoryRequirements r;
    vkGetImageMemoryRequirements(dev, t.i, &r);
    t.m = allocate(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
    vkBindImageMemory(dev, t.i, t.m, 0);
    VkImageViewCreateInfo v{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
    v.image = t.i;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.format = f;
    v.subresourceRange = { as, 0, 1, 0, 1 };
    vkCreateImageView(dev, &v, nullptr, &t.v);
    return t;
  }

  void destroy(Image& t) {
    if (t.i) {
      vkDestroyImageView(dev, t.v, nullptr);
      vkDestroyImage(dev, t.i, nullptr);
      release(t.m);
    }
    t = {};
  }

  void makeSwapchain() {
    vkDeviceWaitIdle(dev);
    VkSurfaceCapabilitiesKHR cap;
    ok(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surf, &cap), "surface caps");
    size = cap.currentExtent;
    resized = false;
    if (!size.width || !size.height) return;
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surf, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> f(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surf, &n, f.data());
    VkSurfaceFormatKHR pick = f[0];
    // colours are gamma-encoded in the shader
    for (auto& x : f)
      if (x.format == VK_FORMAT_B8G8R8A8_UNORM || x.format == VK_FORMAT_R8G8B8A8_UNORM) {
        pick = x;
        break;
      }
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surf, &n, nullptr);
    std::vector<VkPresentModeKHR> pm(n);
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surf, &n, pm.data());
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync)
      for (auto want : { VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR })
        if (std::find(pm.begin(), pm.end(), want) != pm.end()) mode = want;
    VkSwapchainCreateInfoKHR c{ VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
    c.surface = surf;
    c.minImageCount = std::max(3u, cap.minImageCount);
    if (cap.maxImageCount) c.minImageCount = std::min(c.minImageCount, cap.maxImageCount);
    c.imageFormat = pick.format;
    c.imageColorSpace = pick.colorSpace;
    c.imageExtent = size;
    c.imageArrayLayers = 1;
    c.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    c.preTransform = cap.currentTransform;
    c.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    c.presentMode = mode;
    c.clipped = VK_TRUE;
    c.oldSwapchain = swap;
    VkSwapchainKHR old = swap;
    ok(vkCreateSwapchainKHR(dev, &c, nullptr, &swap), "swapchain");
    if (old) vkDestroySwapchainKHR(dev, old, nullptr);
    vkGetSwapchainImagesKHR(dev, swap, &n, nullptr);
    images.resize(n);
    vkGetSwapchainImagesKHR(dev, swap, &n, images.data());
    for (auto s : drawn) vkDestroySemaphore(dev, s, nullptr);
    drawn.resize(n);
    for (auto& s : drawn) {
      VkSemaphoreCreateInfo si{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
      vkCreateSemaphore(dev, &si, nullptr, &s);
    }
    box = size;
    boxX = boxY = 0;
    if (forced.width) {  // the film's shape, as large as the window holds
      const double k = std::min(double(size.width) / forced.width, double(size.height) / forced.height);
      box = { std::max(1u, (uint32_t)(forced.width * k + 0.5)), std::max(1u, (uint32_t)(forced.height * k + 0.5)) };
      box.width = std::min(box.width, size.width);
      box.height = std::min(box.height, size.height);
      boxX = int(size.width - box.width) / 2;
      boxY = int(size.height - box.height) / 2;
      size = forced;
    }
    destroy(resolved);
    destroy(depthOne);
    destroy(hist[0]);
    destroy(hist[1]);
    destroy(out);
    destroy(plain);
    destroy(motion);
    histNew = true;
    low = size;
    resolved = target(COLOR, VK_SAMPLE_COUNT_1_BIT,
                      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT, big);
    depthOne = target(DEPTH, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                      VK_IMAGE_ASPECT_DEPTH_BIT, big);
    for (auto& x : hist)
      x = target(VK_FORMAT_R16G16B16A16_SFLOAT, VK_SAMPLE_COUNT_1_BIT,
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT,
                 VK_IMAGE_ASPECT_COLOR_BIT);
    out = target(COLOR, VK_SAMPLE_COUNT_1_BIT,
                 VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                     VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                 VK_IMAGE_ASPECT_COLOR_BIT);
    plain =
        target(COLOR, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    motion = target(VK_FORMAT_R16G16_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT,
                    VK_IMAGE_ASPECT_COLOR_BIT);
    for (int k = 0; k < 2; k++) {
      const VkImageLayout RO = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, GE = VK_IMAGE_LAYOUT_GENERAL;
      VkDescriptorImageInfo im[7] = { { linear, resolved.v, RO }, { linear, depthOne.v, RO }, { linear, hist[k ^ 1].v, GE },
                                      { nullptr, hist[k].v, GE }, { nullptr, out.v, GE },     { nullptr, plain.v, GE },
                                      { nullptr, motion.v, GE } };
      VkWriteDescriptorSet w[7];
      for (uint32_t i = 0; i < 7; i++) {
        w[i] = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
        w[i].dstSet = picSet[k];
        w[i].dstBinding = i;
        w[i].descriptorCount = 1;
        w[i].descriptorType = i < 3 ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        w[i].pImageInfo = &im[i];
      }
      vkUpdateDescriptorSets(dev, 7, w, 0, nullptr);
    }
  }

  VkShaderModule module(std::span<const uint32_t> code) {
    VkShaderModuleCreateInfo c{ VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
    c.codeSize = code.size_bytes();
    c.pCode = code.data();
    VkShaderModule m;
    ok(vkCreateShaderModule(dev, &c, nullptr, &m), "shader");
    return m;
  }

  // what the driver made of the shaders, kept in a file beside the program: the first start takes a minute or two, the others
  // seconds. The driver checks by itself whether it still fits the card and the shaders half as many shaders at a time as there
  // are processors: eight at once took 16 GB of memory
  std::counting_semaphore<64> turns{ std::clamp((int)std::thread::hardware_concurrency() / 2, 2, 8) };

  struct Turn {
    std::counting_semaphore<64>& s;

    Turn(std::counting_semaphore<64>& s_) : s(s_) { s.acquire(); }

    ~Turn() { s.release(); }
  };

  VkPipelineCache made = VK_NULL_HANDLE;
  size_t madeSize = 0;

  static std::wstring madeFile() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s = p;
    return s.substr(0, s.find_last_of(L'\\') + 1) + L"shaders.cache";
  }

  void loadMade() {
    std::vector<char> d;
    if (FILE* h = _wfopen(madeFile().c_str(), L"rb")) {
      _fseeki64(h, 0, SEEK_END);
      const long long n = _ftelli64(h);
      fseek(h, 0, SEEK_SET);
      if (n > 32 && n < (512ll << 20)) {
        d.resize((size_t)n);
        if (fread(d.data(), 1, d.size(), h) != d.size()) d.clear();
      }
      fclose(h);
    }
    VkPipelineCacheCreateInfo c{ VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
    c.initialDataSize = d.size();
    c.pInitialData = d.data();
    if (vkCreatePipelineCache(dev, &c, nullptr, &made) != VK_SUCCESS) {
      c.initialDataSize = 0;
      c.pInitialData = nullptr;
      if (vkCreatePipelineCache(dev, &c, nullptr, &made) != VK_SUCCESS) made = VK_NULL_HANDLE;
    }
    madeSize = d.size();
  }

  void saveMade() {  // beside the old one first, so a power cut cannot spoil it
    if (!made) return;
    size_t n = 0;
    if (vkGetPipelineCacheData(dev, made, &n, nullptr) != VK_SUCCESS || n == madeSize || !n) return;
    std::vector<char> d(n);
    if (vkGetPipelineCacheData(dev, made, &n, d.data()) != VK_SUCCESS) return;
    const std::wstring f = madeFile(), t = f + L".new";
    if (FILE* h = _wfopen(t.c_str(), L"wb")) {
      bool good = fwrite(d.data(), 1, n, h) == n;
      good = fclose(h) == 0 && good;
      if (good && MoveFileExW(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING)) madeSize = n;
    }
  }

  int32_t width = 768;  // constant 0 in every shader: cells along a side
  const VkSpecializationMapEntry specMap[2] = { { 0, 0, 4 }, { 2, 4, 4 } };

  VkSpecializationInfo spec() { return { 2, specMap, 8, &width }; }

  VkPipeline compute(std::span<const uint32_t> code, bool pictures = false) {
    VkShaderModule m = module(code);
    const VkSpecializationInfo sp = spec();
    VkComputePipelineCreateInfo c{ VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
    c.stage = { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, m, "main", &sp };
    c.layout = pictures ? layoutPic : layout;
    const Turn turn(turns);
    VkPipeline p;
    ok(vkCreateComputePipelines(dev, made, 1, &c, nullptr, &p), "compute pipeline");
    vkDestroyShaderModule(dev, m, nullptr);
    return p;
  }

  bool coarse = false;  // can the card shade two pixels at once?

  // no vertex buffers: vertex shaders make their own points. Depth is reversed (1 near, 0 at infinity).
  VkPipeline graphics(std::span<const uint32_t> vs, std::span<const uint32_t> fs, VkPrimitiveTopology topo, bool writeDepth,
                      bool blend = false, bool under = false, bool two = false, bool flat = false, int twice = 0) {
    // twice: 1 lays down only depth, 2 colours only what lies at exactly that depth
    // flat: straight onto the finished picture, without depth. two: the vertex shader says where two pixels share a colour
    const int32_t val[2] = { width, under };
    const VkSpecializationMapEntry at[2] = { { 0, 0, 4 }, { 1, 4, 4 } };
    const VkSpecializationInfo sp{ 2, at, 8, val };
    VkShaderModule v = module(vs), f = module(fs);
    VkPipelineShaderStageCreateInfo st[2] = {
      { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, v, "main", &sp },
      { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main", &sp }
    };
    VkPipelineVertexInputStateCreateInfo vi{ VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia{ VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
    ia.topology = topo;
    VkPipelineViewportStateCreateInfo vp{ VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{ VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms_{ VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
    ms_.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{ VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    ds.depthTestEnable = !flat;
    ds.depthWriteEnable = writeDepth;
    ds.depthCompareOp = twice == 2 ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = twice == 1 ? 0 : 15;
    if (blend) {
      ba.blendEnable = VK_TRUE;
      ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
      ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
      ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    }
    VkPipelineColorBlendStateCreateInfo cb{ VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
    cb.attachmentCount = 1;
    cb.pAttachments = &ba;
    VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy{ VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = dyn;
    VkPipelineRenderingCreateInfo rc{ VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
    rc.colorAttachmentCount = 1;
    rc.pColorAttachmentFormats = &COLOR;
    rc.depthAttachmentFormat = flat ? VK_FORMAT_UNDEFINED : DEPTH;
    VkGraphicsPipelineCreateInfo c{ VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
    VkPipelineFragmentShadingRateStateCreateInfoKHR sr{ VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR };
    sr.fragmentSize = { 1, 1 };
    sr.combinerOps[0] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR;
    sr.combinerOps[1] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
    if (two) rc.pNext = &sr;
    c.pNext = &rc;
    c.stageCount = 2;
    c.pStages = st;
    c.pVertexInputState = &vi;
    c.pInputAssemblyState = &ia;
    c.pViewportState = &vp;
    c.pRasterizationState = &rs;
    c.pMultisampleState = &ms_;
    c.pDepthStencilState = &ds;
    c.pColorBlendState = &cb;
    c.pDynamicState = &dy;
    c.layout = layout;
    const Turn turn(turns);
    VkPipeline p;
    ok(vkCreateGraphicsPipelines(dev, made, 1, &c, nullptr, &p), "graphics pipeline");
    vkDestroyShaderModule(dev, v, nullptr);
    vkDestroyShaderModule(dev, f, nullptr);
    return p;
  }

  // everything a compute pass wrote is visible to whatever follows
  static void barrier(VkCommandBuffer c, VkPipelineStageFlags2 to = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VkAccessFlags2 access = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT) {
    VkMemoryBarrier2 b{ VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 };
    b.srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_CLEAR_BIT;
    b.srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
    b.dstStageMask = to;
    b.dstAccessMask = access;
    VkDependencyInfo d{ VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
    d.memoryBarrierCount = 1;
    d.pMemoryBarriers = &b;
    vkCmdPipelineBarrier2(c, &d);
  }

  static void image_(VkCommandBuffer c, VkImage i, VkImageLayout a, VkImageLayout b, VkPipelineStageFlags2 s1, VkAccessFlags2 a1,
                     VkPipelineStageFlags2 s2, VkAccessFlags2 a2, VkImageAspectFlags as = VK_IMAGE_ASPECT_COLOR_BIT) {
    VkImageMemoryBarrier2 m{ VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
    m.srcStageMask = s1;
    m.srcAccessMask = a1;
    m.dstStageMask = s2;
    m.dstAccessMask = a2;
    m.oldLayout = a;
    m.newLayout = b;
    m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    m.image = i;
    m.subresourceRange = { as, 0, 1, 0, 1 };
    VkDependencyInfo d{ VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
    d.imageMemoryBarrierCount = 1;
    d.pImageMemoryBarriers = &m;
    vkCmdPipelineBarrier2(c, &d);
  }

  void stamp(VkCommandBuffer c) {
    Frame& f = fr[frame % FRAMES];
    if (f.async && c == f.sim) {
      if (simStamps && f.ns < STAMPS) vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, f.simStampPool, f.ns++);
    } else if (f.n < STAMPS) vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, f.stamps, f.n++);
  }

  // start a frame: wait for the one before last on both queues, read its timings, get a swapchain image. Null while minimised.
  // The simulation's stamps come first in ms, then the drawing's, as if they had run one after the other
  bool lastAsync = false;

  VkCommandBuffer begin() {
    if (resized || !swap) makeSwapchain();
    if (!size.width || !size.height) return nullptr;
    Frame& f = fr[frame % FRAMES];
    LARGE_INTEGER t0, t1, hz;
    QueryPerformanceCounter(&t0);
    vkWaitForFences(dev, 1, &f.done, VK_TRUE, UINT64_MAX);
    if (f.simBusy) {
      vkWaitForFences(dev, 1, &f.simDone, VK_TRUE, UINT64_MAX);
      vkResetFences(dev, 1, &f.simDone);
      f.simBusy = false;
    }
    auto read = [&](VkQueryPool p, int n, int at, double& total) {
      uint64_t t[STAMPS];
      total = 0;
      if (n > 1 && vkGetQueryPoolResults(dev, p, 0, n, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
        for (int i = 0; i + 1 < n && at + i < STAMPS; i++) {
          const double d = (t[i + 1] - t[i]) * props.limits.timestampPeriod * 1e-6;
          ms[at + i] += (d - ms[at + i]) * 0.05;
          total += d;
        }
    };
    double a = 0, b2 = 0;
    const int simN = f.async ? f.ns : 0;
    if (simN > 1) read(f.simStampPool, simN, 0, a);
    read(f.stamps, f.n, simN > 1 ? simN - 1 : 0, b2);
    if (f.n > 1 || simN > 1) {
      simMs += (a - simMs) * 0.05;
      viewMs += (b2 - viewMs) * 0.05;
      lastAsync = f.async;
    }
    vkResetQueryPool(dev, f.stamps, 0, STAMPS);
    f.n = 0;
    if (f.simStampPool) vkResetQueryPool(dev, f.simStampPool, 0, STAMPS);
    f.ns = 0;
    VkResult r = vkAcquireNextImageKHR(dev, swap, UINT64_MAX, f.acquired, nullptr, &image);
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&hz);
    waited += double(t1.QuadPart - t0.QuadPart) / hz.QuadPart;
    if (r == VK_ERROR_OUT_OF_DATE_KHR) {
      resized = true;
      return nullptr;
    }
    ok(r, "acquire");
    vkResetFences(dev, 1, &f.done);
    VkCommandBufferBeginInfo b{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(f.cmd, &b);
    f.async = canAsync && !serial;
    if (f.async) vkBeginCommandBuffer(f.sim, &b);
    return f.cmd;
  }

  void beginDraw(VkCommandBuffer c) {
    const auto CO = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    const auto CW = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    const auto DS = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    const auto DA = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    image_(c, resolved.i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, CO, CW);
    image_(c, depthOne.i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, DS, DA, VK_IMAGE_ASPECT_DEPTH_BIT);
    VkRenderingAttachmentInfo a{ VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
    a.imageView = resolved.v;
    a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingAttachmentInfo d{ VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
    d.imageView = depthOne.v;
    d.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    d.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    d.clearValue.depthStencil.depth = 0;
    VkRenderingInfo r{ VK_STRUCTURE_TYPE_RENDERING_INFO };
    r.renderArea.extent = low;
    r.layerCount = 1;
    r.colorAttachmentCount = 1;
    r.pColorAttachments = &a;
    r.pDepthAttachment = &d;
    vkCmdBeginRendering(c, &r);
    VkViewport v{ 0, 0, (float)low.width, (float)low.height, 0, 1 };
    VkRect2D s{ {}, low };
    vkCmdSetViewport(c, 0, 1, &v);
    vkCmdSetScissor(c, 0, 1, &s);
  }

  // before a frame's globals are written: how big the scene is drawn. Sizes are even, and never over the window's
  // drawn at 3840 x 2160 exactly, the driver (NVIDIA, RTX 3050) hangs and gives the card up; a few pixels less and it does not
  void choose(float want, bool nvidia = false, bool moving = false) {
    useDlss = nvidia && dlss.ready;
    if (useDlss) {
      uint32_t s[2];
      dlss.size(size.width, size.height, want, moving, s);
      low = { s[0], s[1] };
      scale = float(s[0]) / size.width;
      return;
    }
    scale = std::clamp(want, 0.25f, big);
    scale = std::min({ scale, 3836.f / size.width, 2158.f / size.height });
    auto f = [&](uint32_t n) { return std::min((uint32_t)(n * big), std::max(8u, (uint32_t)(n * scale * 0.5f + 0.5f) * 2)); };
    low = { f(size.width), f(size.height) };
  }

  // the scene is drawn: make the window's picture of it, and leave that ready for the panels to be drawn on top
  void finishScene(VkCommandBuffer c, VkPipeline up, const Push& push, uint32_t cloudW = 0, uint32_t cloudH = 0,
                   const float* jit = nullptr, bool again = false) {
    const auto CO = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, CS = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
               TR = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    const auto CW = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    const VkAccessFlags2 RW = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT;
    const auto GE = VK_IMAGE_LAYOUT_GENERAL, AT = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    image_(c, resolved.i, AT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, CO, CW, CS, VK_ACCESS_2_SHADER_READ_BIT);
    image_(c, depthOne.i, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
           CO | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, CW | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, CS,
           VK_ACCESS_2_SHADER_READ_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    const int k = built++ & 1;
    if (histNew) {
      image_(c, hist[k ^ 1].i, VK_IMAGE_LAYOUT_UNDEFINED, GE, CS, 0, CS, RW);
      histNew = false;
    } else image_(c, hist[k ^ 1].i, GE, GE, CS, RW, CS, RW);
    image_(c, hist[k].i, VK_IMAGE_LAYOUT_UNDEFINED, GE, CS, 0, CS, RW);
    image_(c, out.i, VK_IMAGE_LAYOUT_UNDEFINED, GE, TR, 0, CS, RW);
    // upscale.comp names them in every pass, so they are always in this layout
    for (auto i : { plain.i, motion.i }) image_(c, i, VK_IMAGE_LAYOUT_UNDEFINED, GE, CS, 0, CS, RW);
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, up);
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layoutPic, 0, 1, &picSet[k], 0, nullptr);
    Push p = push;
    if (cloudW) {
      p.k = 3;
      vkCmdPushConstants(c, layoutPic, VK_SHADER_STAGE_ALL, 0, sizeof p, &p);
      vkCmdDispatch(c, (cloudW + 7) / 8, (cloudH + 7) / 8, 1);
    }
    p.k = 2;
    vkCmdPushConstants(c, layoutPic, VK_SHADER_STAGE_ALL, 0, sizeof p, &p);
    vkCmdDispatch(c, (low.width / 2 + 8) / 8, (low.height / 2 + 8) / 8, 1);
    barrier(c);
    bool ready = false;
    if (useDlss) {
      const auto RO = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      p.k = 4;
      vkCmdPushConstants(c, layoutPic, VK_SHADER_STAGE_ALL, 0, sizeof p, &p);
      vkCmdDispatch(c, (low.width + 7) / 8, (low.height + 7) / 8, 1);
      for (auto i : { plain.i, motion.i }) image_(c, i, GE, RO, CS, RW, CS, VK_ACCESS_2_SHADER_READ_BIT);
      const auto CA = VK_IMAGE_ASPECT_COLOR_BIT;
      const uint32_t W = size.width, H = size.height;
      ready = dlss.run(c, { plain.i, plain.v, COLOR, CA, W, H },
                       { depthOne.i, depthOne.v, DEPTH, VK_IMAGE_ASPECT_DEPTH_BIT, uint32_t(W * big + 2), uint32_t(H * big + 2) },
                       { motion.i, motion.v, VK_FORMAT_R16G16_SFLOAT, CA, W, H },
                       { hist[k].i, hist[k].v, VK_FORMAT_R16G16B16A16_SFLOAT, CA, W, H }, low.width, low.height,
                       flipJit ? -jit[0] : jit[0], flipJit ? -jit[1] : jit[1], frameMs, again);
      // DLSS leaves its own things bound
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, up);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layoutPic, 0, 1, &picSet[k], 0, nullptr);
      if (ready) image_(c, hist[k].i, GE, GE, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, CS, RW);
      for (auto i : { plain.i, motion.i }) image_(c, i, RO, GE, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, CS, RW);
    }
    for (uint32_t i = ready ? 1 : 0; i < 2; i++) {
      p.k = i;
      vkCmdPushConstants(c, layoutPic, VK_SHADER_STAGE_ALL, 0, sizeof p, &p);
      vkCmdDispatch(c, (size.width + 7) / 8, (size.height + 7) / 8, 1);
      if (!i) image_(c, hist[k].i, GE, GE, CS, RW, CS, RW);
    }
    image_(c, out.i, GE, AT, CS, RW, CO, CW | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
  }

  void keepClean(VkCommandBuffer c) {  // after finishScene, before the panels
    const auto CO = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, TR = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    const auto CW = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    const auto AT = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, SR = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    image_(c, out.i, AT, SR, CO, CW, TR, VK_ACCESS_2_TRANSFER_READ_BIT);
    VkBufferImageCopy k{};
    k.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    k.imageExtent = { size.width, size.height, 1 };
    vkCmdCopyImageToBuffer(c, out.i, SR, clean->b, 1, &k);
    image_(c, out.i, SR, AT, TR, VK_ACCESS_2_TRANSFER_READ_BIT, CO, CW | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
  }

  void beginPanels(VkCommandBuffer c) {
    VkRenderingAttachmentInfo a{ VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
    a.imageView = out.v;
    a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo r{ VK_STRUCTURE_TYPE_RENDERING_INFO };
    r.renderArea.extent = size;
    r.layerCount = 1;
    r.colorAttachmentCount = 1;
    r.pColorAttachments = &a;
    vkCmdBeginRendering(c, &r);
    VkViewport v{ 0, 0, (float)size.width, (float)size.height, 0, 1 };
    VkRect2D s{ {}, size };
    vkCmdSetViewport(c, 0, 1, &v);
    vkCmdSetScissor(c, 0, 1, &s);
  }

  // copy to the window and show it. shot: also copy the picture to this CPU-readable buffer.
  void end(VkCommandBuffer c, Buffer* shot = nullptr) {
    const auto CO = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    const auto TR = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    image_(c, out.i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, CO,
           VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, TR, VK_ACCESS_2_TRANSFER_READ_BIT);
    image_(c, images[image], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, TR, 0, TR,
           VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkImageBlit b{};
    b.srcSubresource = b.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    b.srcOffsets[1] = { (int)size.width, (int)size.height, 1 };
    b.dstOffsets[0] = { boxX, boxY, 0 };
    b.dstOffsets[1] = { boxX + (int)box.width, boxY + (int)box.height, 1 };
    if (forced.width) {
      const VkClearColorValue black{};
      const VkImageSubresourceRange all{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
      vkCmdClearColorImage(c, images[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &all);
      barrier(c, TR, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    }
    vkCmdBlitImage(c, out.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, images[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b,
                   forced.width ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
    if (shot) {
      VkBufferImageCopy k{};
      k.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
      k.imageExtent = { size.width, size.height, 1 };
      vkCmdCopyImageToBuffer(c, out.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot->b, 1, &k);
    }
    image_(c, images[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, TR,
           VK_ACCESS_2_TRANSFER_WRITE_BIT, TR, 0);
    vkEndCommandBuffer(c);
    Frame& f = fr[frame % FRAMES];
    VkSemaphoreSubmitInfo w[2] = { { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO }, { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO } },
                          s = w[0];
    w[0].semaphore = f.acquired;
    w[0].stageMask = TR;
    s.semaphore = drawn[image];
    s.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkCommandBufferSubmitInfo ci{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
    ci.commandBuffer = c;
    if (f.async) {  // the simulation goes first, on its own queue; the drawing waits for it there, not here
      vkEndCommandBuffer(f.sim);
      VkSemaphoreSubmitInfo done{ VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
      done.semaphore = simLine;
      done.value = ++simValue;
      done.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
      VkCommandBufferSubmitInfo sc{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
      sc.commandBuffer = f.sim;
      VkSubmitInfo2 qs{ VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
      qs.commandBufferInfoCount = qs.signalSemaphoreInfoCount = 1;
      qs.pCommandBufferInfos = &sc;
      qs.pSignalSemaphoreInfos = &done;
      ok(vkQueueSubmit2(simQueue, 1, &qs, f.simDone), "submit simulation");
      f.simBusy = true;
      w[1] = done;
    }
    VkSubmitInfo2 q{ VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
    q.waitSemaphoreInfoCount = f.async ? 2 : 1;
    q.signalSemaphoreInfoCount = q.commandBufferInfoCount = 1;
    q.pWaitSemaphoreInfos = w;
    q.pSignalSemaphoreInfos = &s;
    q.pCommandBufferInfos = &ci;
    ok(vkQueueSubmit2(queue, 1, &q, f.done), "submit");
    VkPresentInfoKHR p{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
    p.waitSemaphoreCount = 1;
    p.pWaitSemaphores = &drawn[image];
    p.swapchainCount = 1;
    p.pSwapchains = &swap;
    p.pImageIndices = &image;
    VkResult r = vkQueuePresentKHR(queue, &p);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) resized = true;
    else ok(r, "present");
    frame++;
  }

  // tests only: copy a GPU buffer back, waiting for it
  std::vector<float> read(const Buffer& b) {
    vkDeviceWaitIdle(dev);
    Buffer h = buffer(b.size, false);
    VkCommandBufferAllocateInfo a{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    a.commandPool = pool;
    a.commandBufferCount = 1;
    VkCommandBuffer c;
    vkAllocateCommandBuffers(dev, &a, &c);
    VkCommandBufferBeginInfo bi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    vkBeginCommandBuffer(c, &bi);
    VkBufferCopy k{ 0, 0, b.size };
    vkCmdCopyBuffer(c, b.b, h.b, 1, &k);
    vkEndCommandBuffer(c);
    VkSubmitInfo s{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
    s.commandBufferCount = 1;
    s.pCommandBuffers = &c;
    vkQueueSubmit(queue, 1, &s, nullptr);
    vkQueueWaitIdle(queue);
    std::vector<float> v((size_t)b.size / 4);
    memcpy(v.data(), h.map, (size_t)b.size);
    vkFreeCommandBuffers(dev, pool, 1, &c);
    destroy(h);
    return v;
  }
};

}  // namespace vk
