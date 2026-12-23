// The window surface, the card, its queues and the device.
#pragma once
#include "vk_barrier.h"
#include "dlss.h"
#include "dx12.h"
#include "gl.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace vk {

[[noreturn]] inline void die(const std::string& m) { throw std::runtime_error(m); }

// the card has given up (VK_ERROR_DEVICE_LOST): writes down what it was doing and says where (vk_flight.h)
inline std::function<std::string()> whenLost;

inline void ok(VkResult r, const char* what) {
  if (r >= 0) return;
  std::string more;
  if (r == VK_ERROR_DEVICE_LOST && whenLost) more = whenLost();
  die(std::string(what) + " failed, VkResult " + std::to_string(r) + more);
}

// the memory of the card itself: its largest heap
inline VkDeviceSize cardMemory(const VkPhysicalDeviceMemoryProperties& m) {
  VkDeviceSize s = 0;
  for (uint32_t i = 0; i < m.memoryHeapCount; i++)
    if (m.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) s = std::max(s, m.memoryHeaps[i].size);
  return s;
}

// Vulkan gives its lists in two calls: how many there are, then the list
template <class T, class F>
std::vector<T> listOf(F ask) {
  uint32_t n = 0;
  ask(&n, (T*)nullptr);
  std::vector<T> all(n);
  ask(&n, all.data());
  return all;
}

inline std::vector<VkQueueFamilyProperties> queueFamilies(VkPhysicalDevice d) {
  return listOf<VkQueueFamilyProperties>([&](auto n, auto to) { vkGetPhysicalDeviceQueueFamilyProperties(d, n, to); });
}

using Names = std::vector<const char*>;
using Extensions = std::vector<VkExtensionProperties>;

inline bool has(const Extensions& have, const char* name) {
  return std::any_of(have.begin(), have.end(), [&](auto& h) { return !strcmp(h.extensionName, name); });
}

// adds those of `want` that are there to be had and not in `to` yet
inline void addKnown(Names& to, const Names& want, const Extensions& have) {
  for (auto w : want) {
    const bool got = std::any_of(to.begin(), to.end(), [&](auto t) { return !strcmp(t, w); });
    if (!got && has(have, w)) to.push_back(w);
  }
}

struct Device {
  VkInstance inst = {};
  VkSurfaceKHR surf = {};
  VkPhysicalDevice gpu = {};
  VkPhysicalDeviceProperties props = {};
  VkPhysicalDeviceMemoryProperties memp = {};
  VkDevice dev = {};

  // draws and shows, and does the simulation too where there is no second queue
  VkQueue queue = {};
  uint32_t family = 0;

  // a second queue for the simulation, so that it runs beside the drawing of the frame before: on a family of its own that only
  // computes if the card has one, else a second queue of the same family
  VkQueue simQueue = {};
  uint32_t simFamily = 0;
  bool canAsync = false;
  bool simStamps = false;  // it can write timestamps
  bool careful = false;  // the card has given up before (vk_flight.h): everything on one queue
  bool simple = false;  // and once more after that: without the longest shaders, and so without trees

  bool coarse = false;  // can the card shade two pixels at once?
  bool faults = false;  // can it say which address went wrong? (VK_EXT_device_fault)
  bool markers = false;  // can it note down how far it has come? (VK_AMD_buffer_marker)
  int errors = 0;  // validation messages
  bool checking = false;  // the validation layer is on (environment: ATOMICS_CHECK=1)

  static VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT, VkDebugUtilsMessageTypeFlagsEXT,
                                                  const VkDebugUtilsMessengerCallbackDataEXT* d, void* u) {
    if (++((Device*)u)->errors <= 20) fprintf(stderr, "validation: %s\n", d->pMessage);
    return VK_FALSE;
  }

  void openDevice(HINSTANCE hi, HWND hw, bool validate) {
    Names dlssInstance, dlssDevice;
    if (realVulkan()) Dlss::wants(dlssInstance, dlssDevice);
    checking = validate && realVulkan();
    makeInstance(dlssInstance, checking);
    makeSurface(hi, hw);
    pickCard();
    pickSimQueue();
    makeDevice(dlssDevice);
  }

  void takeQueues() {
    vkGetDeviceQueue(dev, family, 0, &queue);
    if (canAsync) vkGetDeviceQueue(dev, simFamily, simFamily == family ? 1 : 0, &simQueue);
    // to rule the second queue out
    if (const char* e = getenv("ATOMICS_SERIAL"); e && *e == '1') canAsync = false;
    if (careful) canAsync = false;
  }

private:
  void makeInstance(const Names& forDlss, bool validate) {
    VkApplicationInfo app{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
    app.pApplicationName = "Atomics Physics Engine";
    app.apiVersion = VK_API_VERSION_1_3;
    const char* layer = "VK_LAYER_KHRONOS_validation";
    Names ext = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
    addKnown(ext, forDlss,
             listOf<VkExtensionProperties>([](auto n, auto to) { vkEnumerateInstanceExtensionProperties(nullptr, n, to); }));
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
  }

  void makeSurface(HINSTANCE hi, HWND hw) {
    VkWin32SurfaceCreateInfoKHR sc{ VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
    sc.hinstance = hi;
    sc.hwnd = hw;
    ok(vkCreateWin32SurfaceKHR(inst, &sc, nullptr, &surf), "surface");
  }

  // the first queue family that does graphics, compute and presenting; -1: none
  int drawingFamily(VkPhysicalDevice d) const {
    const auto f = queueFamilies(d);
    for (uint32_t i = 0; i < f.size(); i++) {
      VkBool32 can = 0;
      vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surf, &can);
      const VkQueueFlags need = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
      if (can && (f[i].queueFlags & need) == need) return (int)i;
    }
    return -1;
  }

  // a GPU with Vulkan 1.3 and one queue that does graphics, compute and presenting; a discrete one if there is a choice, and of
  // two cards of a kind the one with more memory
  void pickCard() {
    int64_t best = -1;
    for (auto d : listOf<VkPhysicalDevice>([&](auto n, auto to) { vkEnumeratePhysicalDevices(inst, n, to); })) {
      VkPhysicalDeviceProperties p;
      vkGetPhysicalDeviceProperties(d, &p);
      if (p.apiVersion < VK_API_VERSION_1_3) continue;
      const int fam = drawingFamily(d);
      if (fam < 0) continue;
      VkPhysicalDeviceMemoryProperties mp;
      vkGetPhysicalDeviceMemoryProperties(d, &mp);
      int64_t kind = 1;
      if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) kind = 2;
      if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) kind = 0;
      const int64_t score = kind * (int64_t(1) << 44) + (int64_t)cardMemory(mp);
      if (score <= best) continue;
      best = score;
      gpu = d;
      family = (uint32_t)fam;
      props = p;
      memp = mp;
    }
    if (best < 0)
      die(dx12::on     ? "No graphics card found that can do it."
          : opengl::on ? "The graphics driver does not know OpenGL 4.6. A newer one may."

                       : "No graphics card with Vulkan 1.3 found. A newer driver from NVIDIA, AMD or Intel may bring it.");
  }

  void pickSimQueue() {
    const auto f = queueFamilies(gpu);
    for (uint32_t i = 0; i < f.size() && !canAsync; i++)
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

  void makeDevice(const Names& forDlss) {
    const Extensions have =
        listOf<VkExtensionProperties>([&](auto n, auto to) { vkEnumerateDeviceExtensionProperties(gpu, nullptr, n, to); });

    // two pixels shaded at once, where the card can
    VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
    if (has(have, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
      VkPhysicalDeviceFeatures2 q{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
      q.pNext = &fsr;
      vkGetPhysicalDeviceFeatures2(gpu, &q);
      coarse = fsr.primitiveFragmentShadingRate && fsr.pipelineFragmentShadingRate;
    }
    fsr.attachmentFragmentShadingRate = VK_FALSE;
    fsr.pNext = nullptr;

    Names ext = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    if (coarse) ext.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    addKnown(ext, forDlss, have);

    VkPhysicalDeviceFaultFeaturesEXT ff{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT };
    if (careful && has(have, VK_EXT_DEVICE_FAULT_EXTENSION_NAME)) {
      VkPhysicalDeviceFeatures2 q{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
      q.pNext = &ff;
      vkGetPhysicalDeviceFeatures2(gpu, &q);
      faults = ff.deviceFault;
      ff.deviceFaultVendorBinary = VK_FALSE;
      if (faults) addKnown(ext, { VK_EXT_DEVICE_FAULT_EXTENSION_NAME }, have);
    }
    markers = careful && has(have, VK_AMD_BUFFER_MARKER_EXTENSION_NAME);  // it slows the frames down, so only after a crash
    if (markers) addKnown(ext, { VK_AMD_BUFFER_MARKER_EXTENSION_NAME }, have);

    VkPhysicalDeviceVulkan13Features f13{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    f13.dynamicRendering = f13.synchronization2 = f13.shaderDemoteToHelperInvocation = VK_TRUE;
    if (coarse) f13.pNext = &fsr;
    if (faults) {
      ff.pNext = f13.pNext;
      f13.pNext = &ff;
    }
    VkPhysicalDeviceVulkan12Features f12{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    f12.bufferDeviceAddress = f12.scalarBlockLayout = f12.hostQueryReset = f12.timelineSemaphore = VK_TRUE;
    f12.pNext = &f13;
    VkPhysicalDeviceFeatures f10{};
    f10.independentBlend = f10.shaderStorageImageExtendedFormats = f10.multiDrawIndirect = f10.drawIndirectFirstInstance =
        VK_TRUE;

    const float priority[2] = { 1, 1 };
    const bool sameFamily = canAsync && simFamily == family;
    VkDeviceQueueCreateInfo q{ VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
    q.queueFamilyIndex = family;
    q.queueCount = sameFamily ? 2 : 1;
    q.pQueuePriorities = priority;
    VkDeviceQueueCreateInfo queues[2] = { q, q };
    queues[1].queueFamilyIndex = simFamily;
    queues[1].queueCount = 1;

    VkDeviceCreateInfo dc{ VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
    dc.pNext = &f12;
    dc.queueCreateInfoCount = canAsync && !sameFamily ? 2 : 1;
    dc.pQueueCreateInfos = queues;
    dc.pEnabledFeatures = &f10;
    dc.enabledExtensionCount = (uint32_t)ext.size();
    dc.ppEnabledExtensionNames = ext.data();
    ok(vkCreateDevice(gpu, &dc, nullptr, &dev), "vkCreateDevice");
  }
};

}  // namespace vk
