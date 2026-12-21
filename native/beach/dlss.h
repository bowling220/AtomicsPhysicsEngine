// NVIDIA DLSS as one more way of making the window's picture (vk.h, finishScene). Needs an RTX card and bin\nvngx_dlss.dll;
// without either, ready stays false and the engine's own upscaler does the work. The library in native\dlss is NVIDIA's, under
// native\dlss\LICENSE.txt.
#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "nvsdk_ngx_helpers.h"
#include "nvsdk_ngx_helpers_vk.h"

struct Dlss {
  bool ready = false;
  std::string why = "not started";
  NVSDK_NGX_Parameter* par = nullptr;
  NVSDK_NGX_Handle* made = nullptr;
  VkDevice dev = {};
  static constexpr int MODES = 4;
  static constexpr NVSDK_NGX_PerfQuality_Value Q[MODES] = { NVSDK_NGX_PerfQuality_Value_DLAA,
                                                            NVSDK_NGX_PerfQuality_Value_MaxQuality,
                                                            NVSDK_NGX_PerfQuality_Value_MaxPerf,
                                                            NVSDK_NGX_PerfQuality_Value_UltraPerformance };

  struct Range {
    uint32_t best[2], lo[2], hi[2];
  } range[MODES] = {};

  uint32_t wide = 0, high = 0;
  int mode = 0, madeMode = -1;
  uint32_t madeW = 0, madeH = 0;

  // what the library wants switched on. Names the card does not know are left out; buffer addresses are in Vulkan 1.2 already
  static void wants(std::vector<const char*>& inst, std::vector<const char*>& device) {
    unsigned a = 0, b = 0;
    const char **x = nullptr, **y = nullptr;
    if (NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_RequiredExtensions(&a, &x, &b, &y))) return;
    for (unsigned i = 0; i < a; i++) inst.push_back(x[i]);
    for (unsigned i = 0; i < b; i++)
      if (strcmp(y[i], "VK_EXT_buffer_device_address")) device.push_back(y[i]);
  }

  static std::string code(NVSDK_NGX_Result r) {
    char b[32];
    snprintf(b, sizeof b, "0x%08X", (unsigned)r);
    return b;
  }

  void start(VkInstance inst, VkPhysicalDevice gpu, VkDevice d, const wchar_t* dir) {
    // dir: where it may write its logs
    dev = d;
    NVSDK_NGX_Result r = NVSDK_NGX_VULKAN_Init_with_ProjectID("7d1c2a54-3f0e-4c55-9b5e-61c0a7e2f9d8",
                                                              NVSDK_NGX_ENGINE_TYPE_CUSTOM, "1.0", dir, inst, gpu, d,
                                                              vkGetInstanceProcAddr, vkGetDeviceProcAddr);
    if (NVSDK_NGX_FAILED(r)) {
      why = "NGX does not start, " + code(r);
      return;
    }
    r = NVSDK_NGX_VULKAN_GetCapabilityParameters(&par);
    if (NVSDK_NGX_FAILED(r)) {
      why = "no NGX parameters, " + code(r);
      par = nullptr;
      return;
    }
    int can = 0, old = 0, res = 0;
    par->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &old);
    par->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &can);
    par->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &res);
    if (old) {
      why = "needs a newer NVIDIA driver";
      return;
    }
    if (!can) {
      why = "not on this card, or nvngx_dlss.dll is missing, " + code((NVSDK_NGX_Result)res);
      return;
    }
    ready = true;
    why = "ok";
    // the usual one for this mode, M, costs 1.5 ms more on an RTX 3050
    par->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance, (unsigned)NVSDK_NGX_DLSS_Hint_Render_Preset_K);
  }

  // moving: the scale follows the frame rate, so stay in the mode that takes any size.
  // the size to draw the scene at for a window of w x h: as near to scale as DLSS can work from
  void size(uint32_t w, uint32_t h, float scale, bool moving, uint32_t out[2]) {
    if (w != wide || h != high) {
      wide = w;
      high = h;
      for (int i = 0; i < MODES; i++) {
        Range& q = range[i];
        float s;
        if (NVSDK_NGX_FAILED(NGX_DLSS_GET_OPTIMAL_SETTINGS(par, w, h, Q[i], &q.best[0], &q.best[1], &q.hi[0], &q.hi[1], &q.lo[0],
                                                           &q.lo[1], &s)) ||
            !q.best[0])
          q = { { w, h }, { w, h }, { w, h } };
      }
    }
    mode = moving ? 1 : scale >= 0.97f ? 0 : scale >= 0.58f ? 1 : scale >= 0.42f ? 2 : 3;
    const Range& q = range[mode];
    const uint32_t full[2] = { w, h };
    for (int i = 0; i < 2; i++) {
      uint32_t v = mode == 0 ? full[i] : (uint32_t)(full[i] * scale * 0.5f + 0.5f) * 2;
      out[i] = v < q.lo[i] ? q.lo[i] : v > q.hi[i] ? q.hi[i] : v;
    }
  }

  struct Pic {
    VkImage i;
    VkImageView v;
    VkFormat f;
    VkImageAspectFlags as;
    uint32_t w, h;
  };

  static NVSDK_NGX_Resource_VK res(const Pic& p, bool write) {
    return NVSDK_NGX_Create_ImageView_Resource_VK(p.v, p.i, { p.as, 0, 1, 0, 1 }, p.f, p.w, p.h, write);
  }

  // jx, jy: how far this frame was shifted, in its own pixels. again: forget the frames before
  bool run(VkCommandBuffer c, Pic colour, Pic depth, Pic motion, Pic out, uint32_t w, uint32_t h, float jx, float jy, float ms,
           bool again) {
    if (!made || madeMode != mode || madeW != out.w || madeH != out.h) {
      vkDeviceWaitIdle(dev);
      if (made) NVSDK_NGX_VULKAN_ReleaseFeature(made);
      made = nullptr;
      NVSDK_NGX_DLSS_Create_Params k{};
      const Range& q = range[mode];
      k.Feature.InWidth = q.best[0];
      k.Feature.InHeight = q.best[1];
      k.Feature.InTargetWidth = out.w;
      k.Feature.InTargetHeight = out.h;
      k.Feature.InPerfQualityValue = Q[mode];
      k.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes | NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
      const NVSDK_NGX_Result r = NGX_VULKAN_CREATE_DLSS_EXT(c, 1, 1, &made, par, &k);
      if (NVSDK_NGX_FAILED(r)) {
        ready = false;
        made = nullptr;
        why = "could not be made, " + code(r);
        return false;
      }
      madeMode = mode;
      madeW = out.w;
      madeH = out.h;
      again = true;
    }
    NVSDK_NGX_Resource_VK a = res(colour, false), b = res(depth, false), m = res(motion, false), o = res(out, true);
    NVSDK_NGX_VK_DLSS_Eval_Params e{};
    e.Feature.pInColor = &a;
    e.Feature.pInOutput = &o;
    e.pInDepth = &b;
    e.pInMotionVectors = &m;
    e.InJitterOffsetX = jx;
    e.InJitterOffsetY = jy;
    e.InRenderSubrectDimensions = { w, h };
    e.InReset = again;
    e.InMVScaleX = e.InMVScaleY = 1;
    e.InFrameTimeDeltaInMsec = ms;
    const NVSDK_NGX_Result r = NGX_VULKAN_EVALUATE_DLSS_EXT(c, made, par, &e);
    if (NVSDK_NGX_FAILED(r)) {
      ready = false;
      why = "stopped working, " + code(r);
      return false;
    }
    return true;
  }
};
