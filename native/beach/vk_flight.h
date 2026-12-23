// The flight recorder. When the card gives up, all that Vulkan says is "device lost". So each pass leaves its name here, and
// after a crash the names go to saves/crash.txt. As long as that file is there the game starts in a careful way: everything on
// one queue, and the card notes which pass it has begun and which it has finished, and which address it stumbled over. That costs
// some 5 ms a frame, so not before. A second crash then says exactly where it was, and from then on the game also does without
// its longest shaders, which are what drivers most often get wrong. A new build starts afresh: it may have repaired the cause.
#pragma once
#include "vk_pipelines.h"
#include <unordered_map>

namespace vk {

struct Flight : Pipelines {
  static constexpr int KEPT = 4, PASSES = 1024;  // command buffers remembered: two frames of two queues

  std::unordered_map<VkPipeline, const char*> called;  // the names of the pipelines, for the thread that records

  static std::wstring crashFile() {
    return DataDir::get().root + L"\\saves\\crash.txt";
  }

  static std::string builtAt() { return std::string("built ") + __DATE__ + " " + __TIME__; }

  static const char* apiName() { return dx12::on ? "(DirectX 12:" : opengl::on ? "(OpenGL:" : "(Vulkan:"; }

  // what the crash of an earlier start asks for: careful, simple
  void lookBack() {
    FILE* f = _wfopen(crashFile().c_str(), L"rb");
    if (!f) return;
    char b[600] = {};
    fread(b, 1, sizeof b - 1, f);
    fclose(f);
    if (!strstr(b, apiName())) return;  // it was the other one
    if (b[0] && !strstr(b, builtAt().c_str())) {  // an older version's: kept, but no longer heeded
      const std::wstring old = crashFile().substr(0, crashFile().size() - 4) + L"_old.txt";
      if (MoveFileExW(crashFile().c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) return;
    }
    careful = true;
    simple = strstr(b, "one queue") != nullptr;
  }

  void startFlight() {
    if (markers) {
      noted = buffer(KEPT * 8, false);
      mark = (PFN_vkCmdWriteBufferMarker2AMD)vkGetDeviceProcAddr(dev, "vkCmdWriteBufferMarker2AMD");
      markers = mark != nullptr;
    }
    whenLost = [this] { return report(); };
  }

  // a new command buffer: `which` of the KEPT
  void leg(VkCommandBuffer c, int which) {
    Leg& l = legs[which];
    l.c = c;
    l.n = 0;
    if (markers) ((uint32_t*)noted.map)[2 * which] = ((uint32_t*)noted.map)[2 * which + 1] = 0;
  }

  void passing(VkCommandBuffer c, const char* name, uint32_t k = 0) {
    const int i = legOf(c);
    if (i < 0 || legs[i].n >= PASSES) return;
    legs[i].pass[legs[i].n++] = { name, k };
    if (markers) mark(c, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, noted.b, i * 8, legs[i].n);
  }

  void passed(VkCommandBuffer c) {
    const int i = legOf(c);
    if (i >= 0 && markers) mark(c, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, noted.b, i * 8 + 4, legs[i].n);
  }

private:
  struct Leg {
    VkCommandBuffer c = {};
    uint32_t n = 0;

    struct {
      const char* name;
      uint32_t k;
    } pass[PASSES];
  } legs[KEPT];

  Buffer noted;
  PFN_vkCmdWriteBufferMarker2AMD mark = nullptr;

  int legOf(VkCommandBuffer c) const {
    for (int i = 0; i < KEPT; i++)
      if (legs[i].c == c) return i;
    return -1;
  }

  std::string report() {
    whenLost = nullptr;
    FILE* f = _wfopen(crashFile().c_str(), L"w");
    if (!f) return "";
    fprintf(f, "The graphics card stopped answering %s device lost).\n%s, driver %u.%u.%u (%u), Vulkan %u.%u.%u\n", apiName(),
            props.deviceName, props.driverVersion >> 22, props.driverVersion >> 12 & 1023, props.driverVersion & 4095,
            props.driverVersion, VK_API_VERSION_MAJOR(props.apiVersion), VK_API_VERSION_MINOR(props.apiVersion),
            VK_API_VERSION_PATCH(props.apiVersion));
    fprintf(f, "%s, %s%s\n", builtAt().c_str(), canAsync ? "two queues" : "one queue", simple ? ", simple shaders" : "");
    whatFaulted(f);
    for (int i = 0; i < KEPT; i++) {
      const Leg& l = legs[i];
      if (!l.n) continue;
      fprintf(f, "\n%s of frame slot %d: %u passes", i & 1 ? "simulation" : "drawing", i / 2, l.n);
      uint32_t from = 0, till = 0;
      if (markers) {
        from = std::min(((const uint32_t*)noted.map)[2 * i], l.n);
        till = std::min(((const uint32_t*)noted.map)[2 * i + 1], l.n);
        fprintf(f, ", %u begun, %u finished", from, till);
      }
      fprintf(f, "\n");
      for (uint32_t p = 0; p < l.n; p++) {
        const char* how = !markers ? "" : p < till ? "  done" : p < from ? "  WAS AT WORK" : "  not begun";
        fprintf(f, "  %3u %s %u%s\n", p + 1, l.pass[p].name, l.pass[p].k, how);
      }
    }
    fclose(f);
    return ".\n\nWhat the card was doing is written in saves\\crash.txt, next to Play.bat. Sending that file to the maker of the "
           "game "
           "helps to repair this. As long as the file is there, the game starts in a more careful way: please try again";
  }

  void whatFaulted(FILE* f) const {
    if (!realVulkan()) {
      fprintf(f, "%s\n", (dx12::on ? dx12::why() : opengl::why()).c_str());
      return;
    }
    auto ask = (PFN_vkGetDeviceFaultInfoEXT)vkGetDeviceProcAddr(dev, "vkGetDeviceFaultInfoEXT");
    if (!faults || !ask) return;
    VkDeviceFaultCountsEXT n{ VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT };
    if (ask(dev, &n, nullptr) < 0) return;
    n.vendorBinarySize = 0;
    std::vector<VkDeviceFaultAddressInfoEXT> at(n.addressInfoCount);
    std::vector<VkDeviceFaultVendorInfoEXT> says(n.vendorInfoCount);
    VkDeviceFaultInfoEXT i{ VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT };
    i.pAddressInfos = at.data();
    i.pVendorInfos = says.data();
    if (ask(dev, &n, &i) < 0) return;
    fprintf(f, "the driver says: %s\n", i.description);
    for (auto& a : at)
      fprintf(f, "  address %llx, to within %llx, kind %d\n", (unsigned long long)a.reportedAddress,
              (unsigned long long)a.addressPrecision, (int)a.addressType);
    for (auto& s : says) fprintf(f, "  %s\n", s.description);
  }
};

}  // namespace vk
