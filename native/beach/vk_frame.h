// A frame: its commands and timings, the scene, the window's picture made of it, the panels, and showing it.
#pragma once
#include "vk_pictures.h"

namespace vk {

struct Context : Pictures {
  static constexpr int FRAMES = 2, STAMPS = 128;

  struct Frame {
    VkCommandBuffer cmd, sim = {};
    VkSemaphore acquired;
    VkFence done, simDone = {};
    VkQueryPool stamps, simStampPool = {};
    int n = 0, ns = 0;  // stamps written on each of the queues
    bool async = false;  // its simulation has the second queue
    bool simBusy = false;  // and has not been waited for yet
  } fr[FRAMES];

  uint64_t frame = 0;
  uint32_t image = 0;
  VkCommandPool pool = {}, simPool = {};

  // the drawing waits on this line for the simulation of its own frame
  VkSemaphore simLine = {};
  uint64_t simValue = 0;
  bool serial = false;  // this frame does everything on the one queue, one after another (tests that time each pass)

  Buffer* clean = nullptr;  // gets the picture before anything is written on it

  double ms[STAMPS] = {};  // GPU milliseconds between stamps, smoothed: first the simulation's, then the drawing's
  double simMs = 0, viewMs = 0;  // the two queues' milliseconds, smoothed
  bool lastAsync = false;  // whether the frame they were last read from used both
  double waited = 0;  // seconds the processor has spent waiting for the card, in begin(), all told

  // how long a frame keeps the card busy
  double gpuMs() const { return lastAsync ? std::max(simMs, viewMs) : viewMs; }

  bool async() const { return fr[frame % FRAMES].async; }

  // where this frame's simulation is recorded
  VkCommandBuffer sim() const {
    const Frame& f = fr[frame % FRAMES];
    return f.async ? f.sim : f.cmd;
  }

  void init(HINSTANCE hi, HWND hw, bool validate, bool sync) {
    vsync = sync;
    lookBack();
    openDevice(hi, hw, validate);
    loadMade();
    takeQueues();
    if (!realVulkan()) dlss.why = "it needs Vulkan";
    else startDlss();
    startFlight();
    makeLayouts();
    makeFrames();
    makeSwapchain();
  }

  void stamp(VkCommandBuffer c) {
    Frame& f = fr[frame % FRAMES];
    if (f.async && c == f.sim) {
      if (simStamps && f.ns < STAMPS) vkCmdWriteTimestamp2(c, ALL_STAGES, f.simStampPool, f.ns++);
    } else if (f.n < STAMPS) vkCmdWriteTimestamp2(c, ALL_STAGES, f.stamps, f.n++);
  }

  // ---- a frame, in this order: begin, the simulation into sim(), beginDraw, finishScene, keepClean, beginPanels, end

  // start a frame: wait for the one before last on both queues, read its timings, get a swapchain image. Null while minimised.
  VkCommandBuffer begin() {
    if (resized || !swap) makeSwapchain();
    if (!size.width || !size.height) return nullptr;
    Frame& f = fr[frame % FRAMES];
    LARGE_INTEGER t0, t1, hz;
    QueryPerformanceCounter(&t0);
    // looked at here, or the notes of the frame that brought the card down are written over by the next one (vk_flight.h)
    ok(vkWaitForFences(dev, 1, &f.done, VK_TRUE, UINT64_MAX), "wait");
    if (f.simBusy) {
      ok(vkWaitForFences(dev, 1, &f.simDone, VK_TRUE, UINT64_MAX), "wait for the simulation");
      vkResetFences(dev, 1, &f.simDone);
      f.simBusy = false;
    }
    readStamps(f);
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
    leg(f.cmd, 2 * int(frame % FRAMES));
    leg(f.async ? f.sim : VkCommandBuffer{}, 2 * int(frame % FRAMES) + 1);
    if (f.async) vkBeginCommandBuffer(f.sim, &b);
    return f.cmd;
  }

  void beginDraw(VkCommandBuffer c) {
    barrier(c, resolved.i, { ANY, TRANSFER, 0 }, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE });
    barrier(c, depthOne.i, { ANY, COMPUTE, 0 }, { DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_READ | DEPTH_WRITE },
            VK_IMAGE_ASPECT_DEPTH_BIT);
    VkRenderingAttachmentInfo depth = attachment(depthOne.v, DEPTH_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR);
    depth.clearValue.depthStencil.depth = 0;
    beginRendering(c, low, attachment(resolved.v, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_DONT_CARE), &depth);
  }

  // from here on only what one can see through, with the depth of everything else to read (Look::over)
  void beginOver(VkCommandBuffer c, bool open = true) {  // open: the scene is still being drawn
    const VkPipelineStageFlags2 FS = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    if (open) vkCmdEndRendering(c);
    barrier(c, depthOne.i, { DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_WRITE }, { SAMPLED, FS, SHADER_READ },
            VK_IMAGE_ASPECT_DEPTH_BIT);
    barrier(c, resolved.i, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE },
            { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE | COLOUR_READ });
    barrier(c, veil.i, { ANY, COMPUTE, 0 }, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE | COLOUR_READ });
    const VkRenderingAttachmentInfo both[2] = { attachment(resolved.v, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_LOAD),
                                                attachment(veil.v, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR) };
    beginRendering(c, low, both[0], nullptr, 2);
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutPic, 0, 1, &picSet[built & 1], 0, nullptr);
    depthRead = true;
  }

  // the scene is drawn: make the window's picture of it, and leave that ready for the panels to be drawn on top
  void finishScene(VkCommandBuffer c, VkPipeline up, const Push& push, uint32_t cloudW = 0, uint32_t cloudH = 0,
                   const float* jit = nullptr, bool again = false) {
    const ImageUse empty{ ANY, COMPUTE, 0 }, sampled{ SAMPLED, COMPUTE, SHADER_READ },
        worked{ GENERAL, COMPUTE, SHADER_READ | SHADER_WRITE };
    const int k = built++ & 1;
    const Image &before = hist[k ^ 1], &after = hist[k];
    barrier(c, resolved.i, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE }, sampled);
    barrier(c, depthOne.i,
            depthRead ? ImageUse{ SAMPLED, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, SHADER_READ }
                      : ImageUse{ DEPTH_TARGET, COLOUR_OUT | LATE_DEPTH, COLOUR_WRITE | DEPTH_WRITE },
            sampled, VK_IMAGE_ASPECT_DEPTH_BIT);
    barrier(c, veil.i, depthRead ? ImageUse{ COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE } : empty, sampled);
    depthRead = false;
    barrier(c, before.i, histNew ? empty : worked, worked);
    histNew = false;
    barrier(c, after.i, empty, worked);
    barrier(c, out.i, { ANY, TRANSFER, 0 }, worked);
    // upscale.comp names them in every pass, so they are always in this layout
    for (auto i : { plain.i, motion.i }) barrier(c, i, empty, worked);

    auto bind = [&] {
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, up);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layoutPic, 0, 1, &picSet[k], 0, nullptr);
    };
    auto run = [&](uint32_t part, uint32_t gx, uint32_t gy) {
      Push p = push;
      p.k = part;
      vkCmdPushConstants(c, layoutPic, VK_SHADER_STAGE_ALL, 0, sizeof p, &p);
      vkCmdDispatch(c, gx, gy, 1);
    };
    bind();
    if (cloudW) run(3, (cloudW + 7) / 8, (cloudH + 7) / 8);
    run(2, (low.width / 2 + 8) / 8, (low.height / 2 + 8) / 8);
    barrier(c);
    bool ready = false;
    if (useDlss) {
      run(4, (low.width + 7) / 8, (low.height + 7) / 8);
      for (auto i : { plain.i, motion.i }) barrier(c, i, worked, sampled);
      ready = runDlss(c, after, jit, again);
      // DLSS leaves its own things bound
      bind();
      if (ready) barrier(c, after.i, { GENERAL, ALL_STAGES, VK_ACCESS_2_MEMORY_WRITE_BIT }, worked);
      for (auto i : { plain.i, motion.i }) barrier(c, i, { SAMPLED, ALL_STAGES, 0 }, worked);
    }
    const uint32_t gx = (size.width + 7) / 8, gy = (size.height + 7) / 8;
    if (!ready) {
      run(0, gx, gy);
      barrier(c, after.i, worked, worked);
    }
    run(1, gx, gy);
    barrier(c, out.i, worked, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE | COLOUR_READ });
  }

  void keepClean(VkCommandBuffer c) {  // after finishScene, before the panels
    barrier(c, out.i, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE }, { COPY_FROM, TRANSFER, COPY_READ });
    copyOut(c, *clean);
    barrier(c, out.i, { COPY_FROM, TRANSFER, COPY_READ }, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE | COLOUR_READ });
  }

  void beginPanels(VkCommandBuffer c) { beginRendering(c, size, attachment(out.v, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_LOAD)); }

  // copy to the window and show it. shot: also copy the picture to this CPU-readable buffer.
  void end(VkCommandBuffer c, Buffer* shot = nullptr) {
    copyToWindow(c, shot);
    vkEndCommandBuffer(c);
    submit(c);
    present();
    frame++;
  }

  // ---- outside a frame

  // commands of their own on the drawing's queue; comes back when they are done
  template <class F>
  void runNow(F record) {
    VkCommandBufferAllocateInfo a{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    a.commandPool = pool;
    a.commandBufferCount = 1;
    VkCommandBuffer c;
    vkAllocateCommandBuffers(dev, &a, &c);
    VkCommandBufferBeginInfo b{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    vkBeginCommandBuffer(c, &b);
    record(c);
    vkEndCommandBuffer(c);
    VkSubmitInfo s{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
    s.commandBufferCount = 1;
    s.pCommandBuffers = &c;
    ok(vkQueueSubmit(queue, 1, &s, nullptr), "submit at once");
    ok(vkQueueWaitIdle(queue), "wait for it");
    vkFreeCommandBuffers(dev, pool, 1, &c);
  }

  // tests only: copy a GPU buffer back, waiting for it
  std::vector<float> read(const Buffer& b) {
    vkDeviceWaitIdle(dev);
    Buffer h = buffer(b.size, false);
    runNow([&](VkCommandBuffer c) { copy(c, b, h); });
    std::vector<float> v((size_t)b.size / 4);
    memcpy(v.data(), h.map, (size_t)b.size);
    destroy(h);
    return v;
  }

  static VkRenderingAttachmentInfo attachment(VkImageView v, VkImageLayout l, VkAttachmentLoadOp load) {
    VkRenderingAttachmentInfo a{ VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
    a.imageView = v;
    a.imageLayout = l;
    a.loadOp = load;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    return a;
  }

  static void beginRendering(VkCommandBuffer c, VkExtent2D area, const VkRenderingAttachmentInfo& colour,
                             const VkRenderingAttachmentInfo* depth = nullptr, uint32_t colours = 1) {
    VkRenderingInfo r{ VK_STRUCTURE_TYPE_RENDERING_INFO };
    r.renderArea.extent = area;
    r.layerCount = 1;
    r.colorAttachmentCount = colours;  // that many from `colour` on
    r.pColorAttachments = &colour;
    r.pDepthAttachment = depth;
    vkCmdBeginRendering(c, &r);
    const VkViewport v{ 0, 0, (float)area.width, (float)area.height, 0, 1 };
    const VkRect2D s{ {}, area };
    vkCmdSetViewport(c, 0, 1, &v);
    vkCmdSetScissor(c, 0, 1, &s);
  }

private:
  bool depthRead = false;  // beginOver was called in this frame

  void makeFrames() {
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
      VkSemaphoreCreateInfo s{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
      vkCreateSemaphore(dev, &s, nullptr, &f.acquired);
      makeCommands(pool, f.cmd, VK_FENCE_CREATE_SIGNALED_BIT, f.done, f.stamps);
      if (canAsync) makeCommands(simPool, f.sim, 0, f.simDone, f.simStampPool);
    }
  }

  // what a frame has on each queue: commands, a fence that says they are done, and their stamps
  void makeCommands(VkCommandPool from, VkCommandBuffer& cmd, VkFenceCreateFlags fence, VkFence& done, VkQueryPool& stamps) {
    VkCommandBufferAllocateInfo a{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    a.commandPool = from;
    a.commandBufferCount = 1;
    vkAllocateCommandBuffers(dev, &a, &cmd);
    VkFenceCreateInfo fc{ VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    fc.flags = fence;
    vkCreateFence(dev, &fc, nullptr, &done);
    VkQueryPoolCreateInfo q{ VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };
    q.queryType = VK_QUERY_TYPE_TIMESTAMP;
    q.queryCount = STAMPS;
    vkCreateQueryPool(dev, &q, nullptr, &stamps);
    vkResetQueryPool(dev, stamps, 0, STAMPS);
  }

  // The simulation's stamps come first in ms, then the drawing's, as if they had run one after the other
  void readStamps(Frame& f) {
    // n stamps of a pool into ms, from place `at` on; the milliseconds they add up to
    auto times = [&](VkQueryPool p, int n, int at) {
      uint64_t t[STAMPS];
      double total = 0;
      if (n > 1 && vkGetQueryPoolResults(dev, p, 0, n, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
        for (int i = 0; i + 1 < n && at + i < STAMPS; i++) {
          const double d = (t[i + 1] - t[i]) * props.limits.timestampPeriod * 1e-6;
          ms[at + i] += (d - ms[at + i]) * 0.05;
          total += d;
        }
      return total;
    };
    const int simN = f.async ? f.ns : 0;
    const double simNow = times(f.simStampPool, simN, 0), viewNow = times(f.stamps, f.n, simN > 1 ? simN - 1 : 0);
    if (f.n > 1 || simN > 1) {
      simMs += (simNow - simMs) * 0.05;
      viewMs += (viewNow - viewMs) * 0.05;
      lastAsync = f.async;
    }
    vkResetQueryPool(dev, f.stamps, 0, STAMPS);
    f.n = 0;
    if (f.simStampPool) vkResetQueryPool(dev, f.simStampPool, 0, STAMPS);
    f.ns = 0;
  }

  // makes `to` of the pictures plain, depthOne and motion. False: it cannot, so the engine's own upscaler has to
  bool runDlss(VkCommandBuffer c, const Image& to, const float* jit, bool again) {
    const auto CA = VK_IMAGE_ASPECT_COLOR_BIT, DA = VK_IMAGE_ASPECT_DEPTH_BIT;
    const uint32_t W = size.width, H = size.height;
    return dlss.run(c, { plain.i, plain.v, COLOR, CA, W, H },
                    { depthOne.i, depthOne.v, DEPTH, DA, uint32_t(W * big + 2), uint32_t(H * big + 2) },
                    { motion.i, motion.v, VK_FORMAT_R16G16_SFLOAT, CA, W, H },
                    { to.i, to.v, VK_FORMAT_R16G16B16A16_SFLOAT, CA, W, H }, low.width, low.height, flipJit ? -jit[0] : jit[0],
                    flipJit ? -jit[1] : jit[1], frameMs, again);
  }

  // the finished picture into memory, while it is COPY_FROM
  void copyOut(VkCommandBuffer c, const Buffer& to) {
    VkBufferImageCopy k{};
    k.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    k.imageExtent = { size.width, size.height, 1 };
    vkCmdCopyImageToBuffer(c, out.i, COPY_FROM, to.b, 1, &k);
  }

  void copyToWindow(VkCommandBuffer c, const Buffer* shot) {
    const VkImage window = images[image];
    barrier(c, out.i, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE }, { COPY_FROM, TRANSFER, COPY_READ });
    barrier(c, window, { ANY, TRANSFER, 0 }, { COPY_TO, TRANSFER, COPY_WRITE });
    if (forced.width) {  // black round the film
      const VkClearColorValue black{};
      const VkImageSubresourceRange all{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
      vkCmdClearColorImage(c, window, COPY_TO, &black, 1, &all);
      barrier(c, { TRANSFER, COPY_WRITE });
    }
    VkImageBlit b{};
    b.srcSubresource = b.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    b.srcOffsets[1] = { (int)size.width, (int)size.height, 1 };
    b.dstOffsets[0] = { boxX, boxY, 0 };
    b.dstOffsets[1] = { boxX + (int)box.width, boxY + (int)box.height, 1 };
    vkCmdBlitImage(c, out.i, COPY_FROM, window, COPY_TO, 1, &b, forced.width ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
    if (shot) copyOut(c, *shot);
    barrier(c, window, { COPY_TO, TRANSFER, COPY_WRITE }, { SHOWN, TRANSFER, 0 });
  }

  // to wait for or to give off; value: for simLine alone
  static VkSemaphoreSubmitInfo signal(VkSemaphore s, VkPipelineStageFlags2 stages, uint64_t value = 0) {
    VkSemaphoreSubmitInfo i{ VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
    i.semaphore = s;
    i.value = value;
    i.stageMask = stages;
    return i;
  }

  static void submitTo(VkQueue q, VkCommandBuffer c, std::span<const VkSemaphoreSubmitInfo> wait,
                       const VkSemaphoreSubmitInfo& give, VkFence done, const char* what) {
    VkCommandBufferSubmitInfo ci{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
    ci.commandBuffer = c;
    VkSubmitInfo2 s{ VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
    s.waitSemaphoreInfoCount = (uint32_t)wait.size();
    s.pWaitSemaphoreInfos = wait.data();
    s.commandBufferInfoCount = s.signalSemaphoreInfoCount = 1;
    s.pCommandBufferInfos = &ci;
    s.pSignalSemaphoreInfos = &give;
    ok(vkQueueSubmit2(q, 1, &s, done), what);
  }

  void submit(VkCommandBuffer c) {
    Frame& f = fr[frame % FRAMES];
    VkSemaphoreSubmitInfo wait[2] = { signal(f.acquired, TRANSFER) };
    if (f.async) {  // the simulation goes first, on its own queue; the drawing waits for it there, not here
      vkEndCommandBuffer(f.sim);
      wait[1] = signal(simLine, ALL_STAGES, ++simValue);
      submitTo(simQueue, f.sim, {}, wait[1], f.simDone, "submit simulation");
      f.simBusy = true;
    }
    submitTo(queue, c, { wait, f.async ? 2u : 1u }, signal(drawn[image], ALL_STAGES), f.done, "submit");
  }

  void present() {
    VkPresentInfoKHR p{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
    p.waitSemaphoreCount = 1;
    p.pWaitSemaphores = &drawn[image];
    p.swapchainCount = 1;
    p.pSwapchains = &swap;
    p.pImageIndices = &image;
    VkResult r = vkQueuePresentKHR(queue, &p);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) resized = true;
    else ok(r, "present");
  }
};

}  // namespace vk
