// The swapchain, the pictures a frame is made of, and how large the scene is drawn.
#pragma once
#include "vk_pipelines.h"

namespace vk {

struct Pictures : Pipelines {
  bool vsync = false;
  bool resized = false;
  VkSwapchainKHR swap = {};
  std::vector<VkImage> images;
  std::vector<VkSemaphore> drawn;  // one for each of them: it can be shown

  VkExtent2D size = {};  // the finished picture: as large as the window, or as `forced` says
  VkExtent2D forced = {};  // the size of a film, whatever the window has
  // where the picture lies in the window
  VkExtent2D box = {};
  int boxX = 0, boxY = 0;

  VkExtent2D low = {};  // what the scene is drawn at, into resolved and depthOne
  float scale = 1;
  float big = 1;  // the scene can be drawn larger than the window, up to this much

  // upscale.comp builds the window's picture, out, from many frames; hist: what it has so far, one read and one written
  Image resolved, depthOne, hist[2], out;
  bool histNew = true;
  uint64_t built = 0;

  // plain, motion: what DLSS reads, the scene with its dim places and mirrors, and how far each point moved
  Image plain, motion;
  Image veil;  // how much of each point is hidden by smoke, dust and fire, drawn with them
  Dlss dlss;
  bool useDlss = false;
  bool flipJit = false;
  float frameMs = 16;

  void startDlss() {
    wchar_t t[MAX_PATH] = {};
    GetTempPathW(MAX_PATH - 16, t);
    wcscat(t, L"AtomicsDLSS");
    CreateDirectoryW(t, nullptr);
    dlss.start(inst, gpu, dev, t);
  }

  // before a frame's globals are written: how big the scene is drawn. Sizes are even, and never over the window's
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
    // drawn at 3840 x 2160 exactly, the driver (NVIDIA, RTX 3050) hangs and gives the card up; a few pixels less and it does not
    scale = std::min({ scale, 3836.f / size.width, 2158.f / size.height });
    auto f = [&](uint32_t n) { return std::min((uint32_t)(n * big), std::max(8u, (uint32_t)(n * scale * 0.5f + 0.5f) * 2)); };
    low = { f(size.width), f(size.height) };
  }

  // the swapchain, and with it every picture that depends on its size
  void makeSwapchain() {
    vkDeviceWaitIdle(dev);
    VkSurfaceCapabilitiesKHR cap;
    ok(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surf, &cap), "surface caps");
    size = cap.currentExtent;
    resized = false;
    if (!size.width || !size.height) return;
    replaceSwapchain(cap);
    placeBox();
    makePictures();
    bindPictures();
  }

private:
  VkSurfaceFormatKHR surfaceFormat() const {
    const auto all = listOf<VkSurfaceFormatKHR>([&](auto n, auto to) { vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surf, n, to); });
    // colours are gamma-encoded in the shader
    for (auto& x : all)
      if (x.format == VK_FORMAT_B8G8R8A8_UNORM || x.format == VK_FORMAT_R8G8B8A8_UNORM) return x;
    return all[0];
  }

  VkPresentModeKHR presentMode() const {
    const auto all =
        listOf<VkPresentModeKHR>([&](auto n, auto to) { vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surf, n, to); });
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync)
      for (auto want : { VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR })
        if (std::find(all.begin(), all.end(), want) != all.end()) mode = want;
    return mode;
  }

  void replaceSwapchain(const VkSurfaceCapabilitiesKHR& cap) {
    const VkSurfaceFormatKHR format = surfaceFormat();
    VkSwapchainCreateInfoKHR c{ VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
    c.surface = surf;
    c.minImageCount = std::max(3u, cap.minImageCount);
    if (cap.maxImageCount) c.minImageCount = std::min(c.minImageCount, cap.maxImageCount);
    c.imageFormat = format.format;
    c.imageColorSpace = format.colorSpace;
    c.imageExtent = size;
    c.imageArrayLayers = 1;
    c.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    c.preTransform = cap.currentTransform;
    c.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    c.presentMode = presentMode();
    c.clipped = VK_TRUE;
    c.oldSwapchain = swap;
    const VkSwapchainKHR old = swap;
    ok(vkCreateSwapchainKHR(dev, &c, nullptr, &swap), "swapchain");
    if (old) vkDestroySwapchainKHR(dev, old, nullptr);
    images = listOf<VkImage>([&](auto n, auto to) { vkGetSwapchainImagesKHR(dev, swap, n, to); });
    for (auto s : drawn) vkDestroySemaphore(dev, s, nullptr);
    drawn.resize(images.size());
    for (auto& s : drawn) {
      VkSemaphoreCreateInfo si{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
      vkCreateSemaphore(dev, &si, nullptr, &s);
    }
  }

  void placeBox() {
    box = size;
    boxX = boxY = 0;
    if (!forced.width) return;
    // the film's shape, as large as the window holds
    const double k = std::min(double(size.width) / forced.width, double(size.height) / forced.height);
    box = { std::max(1u, (uint32_t)(forced.width * k + 0.5)), std::max(1u, (uint32_t)(forced.height * k + 0.5)) };
    box.width = std::min(box.width, size.width);
    box.height = std::min(box.height, size.height);
    boxX = int(size.width - box.width) / 2;
    boxY = int(size.height - box.height) / 2;
    size = forced;
  }

  void makePictures() {
    for (Image* x : { &resolved, &depthOne, &hist[0], &hist[1], &out, &plain, &motion, &veil }) destroy(*x);
    histNew = true;
    low = size;
    const VkImageAspectFlags CA = VK_IMAGE_ASPECT_COLOR_BIT, DA = VK_IMAGE_ASPECT_DEPTH_BIT;
    const VkImageUsageFlags DRAW = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, DEPTHS = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            SAMPLE = VK_IMAGE_USAGE_SAMPLED_BIT, STORE = VK_IMAGE_USAGE_STORAGE_BIT,
                            FROM = VK_IMAGE_USAGE_TRANSFER_SRC_BIT, TO = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkExtent2D scene = size;
    if (big != 1) scene = { uint32_t(size.width * big + 2), uint32_t(size.height * big + 2) };
    resolved = picture(COLOR, scene, DRAW | FROM | SAMPLE, CA);
    veil = picture(VEIL, scene, DRAW | SAMPLE, CA);
    depthOne = picture(DEPTH, scene, DEPTHS | SAMPLE, DA);
    for (auto& x : hist) x = picture(VK_FORMAT_R16G16B16A16_SFLOAT, size, TO | SAMPLE | STORE, CA);
    out = picture(COLOR, size, DRAW | STORE | FROM | TO, CA);
    plain = picture(COLOR, size, SAMPLE | STORE, CA);
    motion = picture(VK_FORMAT_R16G16_SFLOAT, size, SAMPLE | STORE, CA);
  }

  // set k reads hist[k ^ 1] and writes hist[k]
  void bindPictures() {
    for (int k = 0; k < 2; k++) {
      const VkDescriptorImageInfo im[PICTURES] = {
        { linear, resolved.v, SAMPLED },  //
        { linear, depthOne.v, SAMPLED },  //
        { linear, hist[k ^ 1].v, GENERAL },  //
        { nullptr, hist[k].v, GENERAL },  //
        { nullptr, out.v, GENERAL },  //
        { nullptr, plain.v, GENERAL },  //
        { nullptr, motion.v, GENERAL },  //
        { linear, veil.v, SAMPLED },
      };
      VkWriteDescriptorSet w[PICTURES];
      for (uint32_t i = 0; i < PICTURES; i++) {
        w[i] = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
        w[i].dstSet = picSet[k];
        w[i].dstBinding = i;
        w[i].descriptorCount = 1;
        w[i].descriptorType = pictureType(i);
        w[i].pImageInfo = &im[i];
      }
      vkUpdateDescriptorSets(dev, PICTURES, w, 0, nullptr);
    }
  }
};

}  // namespace vk
