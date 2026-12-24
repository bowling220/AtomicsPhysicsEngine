// A shader pack at work. The engine draws the world once, without light: colour, which way it faces, how much sun reaches it
// (shaders/pack.glsl). Then the pack's own programs run over that, in the order Iris runs them: land, sky, deferred, water,
// composite, final. The pictures inside the pack lie as in OpenGL, the first row at the bottom.
#pragma once
// Part of the game's own namespace, as beach.h is; the reader (pack.h) is not.
#include "../beach_globals.h"
#include "../vk.h"

namespace pack {

using namespace ::pack;

struct Running {
  using D = double;

  struct Picture {
    vk::Image image;
    VkImageView part = {};  // to be drawn into: one level, all channels
    VkExtent2D size = {};
    uint32_t levels = 1;
  };

  struct Work {  // a program on the card
    const Program* p = nullptr;
    VkDescriptorSetLayout sets = {};
    VkPipelineLayout layout = {};
    VkPipeline pipe = {};
  };

  vk::Context* vk = nullptr;
  Pack pack;
  std::string why;  // it does not run, for this reason
  bool timing = false;  // a time stamp after each program (tests)
  std::atomic<int> state{ 0 };  // 0 being made, 1 ready, 2 broken

  Running(vk::Context& c, std::filesystem::path file, std::string profile) : vk(&c) {
    maker = std::thread([this, file = std::move(file), profile = std::move(profile)] {
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
      try {
        const uint32_t v = vk->props.vendorID;
        pack.load(file, v == 0x1002 ? "AMD" : v == 0x8086 ? "INTEL" : "NVIDIA", profile);
        formats();
        for (auto& p : pack.all) works.push_back(work(p));
        vk->saveMade();
        state = 1;
      } catch (const std::exception& e) {
        why = e.what();
        state = 2;
      }
    });
  }

  ~Running() {
    maker.join();
    vkDeviceWaitIdle(vk->dev);
    freePictures();
    for (auto* m : { &white, &flat, &dark, &water, &farAway, &noise }) drop(*m);
    for (auto& [k, x] : own) drop(x);
    for (auto s : { edge, edgeMips, exact, round, compare })
      if (s) vkDestroySampler(vk->dev, s, nullptr);
    for (auto& w : works) {
      vkDestroyPipeline(vk->dev, w.pipe, nullptr);
      vkDestroyPipelineLayout(vk->dev, w.layout, nullptr);
      vkDestroyDescriptorSetLayout(vk->dev, w.sets, nullptr);
    }
    for (int i = 0; i < 2; i++) {
      if (pool[i]) vkDestroyDescriptorPool(vk->dev, pool[i], nullptr);
      if (told[i].b) vk->destroy(told[i]);
    }
  }

  bool ready() const { return state == 1; }

  // ---- the frame. begin: from here on the world is drawn into colour, way, wet and the engine's depth
  void begin(VkCommandBuffer c) {
    if (vk->low.width != size.width || vk->low.height != size.height || !colour.image.i) makePictures();
    using namespace vk;
    const ImageUse out{ COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE };
    for (Picture* p : { &colour, &way, &wet }) turn(c, *p, { ANY, ALL_STAGES, 0 }, out);
    barrier(c, vk->depthOne.i, { ANY, ALL_STAGES, 0 }, { DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_READ | DEPTH_WRITE },
            VK_IMAGE_ASPECT_DEPTH_BIT);
    VkRenderingAttachmentInfo depth = Context::attachment(vk->depthOne.v, DEPTH_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR);
    const VkRenderingAttachmentInfo three[3] = { Context::attachment(colour.part, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR),
                                                 Context::attachment(way.part, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR),
                                                 Context::attachment(wet.part, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_CLEAR) };
    Context::beginRendering(c, size, three[0], &depth, 3);
  }

  // all the pack does with it; the picture ends up in vk->resolved, ready for beginOver(c, false)
  void run(VkCommandBuffer c, const Globals& g, double dt, double height, int cold) {
    using namespace vk;
    vkCmdEndRendering(c);
    slot = int(vk->frame % 2);
    vkResetDescriptorPool(vk->dev, pool[slot], 0);
    tell(g, dt, height, cold);
    const ImageUse seen{ SAMPLED, ALL_STAGES, SHADER_READ };
    for (Picture* p : { &colour, &way, &wet }) turn(c, *p, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE }, seen);
    barrier(c, vk->depthOne.i, { DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_WRITE }, seen, VK_IMAGE_ASPECT_DEPTH_BIT);
    clearTargets(c);
    mipped.clear();
    stage_.clear();
    wetYet = false;
    // the land lies before the sky: what it covers need not be worked out
    std::vector<Work*> order;
    for (auto& w : works) order.push_back(&w);
    if (order.size() > 1 && order[0]->p->kind == SKY) std::swap(order[0], order[1]);
    bool first = true;
    for (Work* w : order) {
      vk->passing(c, w->p->name.c_str());
      if (const std::string s = stageOf(w->p->name); s != stage_) {
        stage_ = s;
        if (auto i = pack.flips.find(s + "_pre"); i != pack.flips.end())
          for (auto& [n, yes] : i->second)
            if (yes && written[n]) flip(n);
        turned.clear();
      }
      if (w->p->kind == WATER) {
        copyDepth(c);
        wetYet = true;
      }
      if (w->p->kind == SCREEN) screen(c, *w);
      else {
        things(c, *w, first);
        first = false;
      }
      vk->passed(c);
      if (timing) vk->stamp(c);
    }
    show(c);
    barrier(c, vk->depthOne.i, seen, { DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_READ | DEPTH_WRITE },
            VK_IMAGE_ASPECT_DEPTH_BIT);
    frames++;
  }

private:
  std::thread maker;
  std::vector<Work> works;
  VkExtent2D size = {};
  VkFormat format[Pack::TARGETS] = {};
  bool opaque[Pack::TARGETS] = {};  // no fourth channel: it reads as 1
  bool written[Pack::TARGETS] = {}, needMips[Pack::TARGETS] = {};
  Picture target[Pack::TARGETS][2];
  std::set<int> turned;  // targets that have changed places in this stage
  std::string stage_;
  int now[Pack::TARGETS] = {};  // which of the two is read
  Picture colour, way, wet, last, depths[2];  // depths: 0 the land, 1 with the water
  Picture white, flat, dark, water, farAway, noise;
  std::map<std::string, Picture> own;  // the pack's own, by file
  VkSampler edge = {}, edgeMips = {}, exact = {}, round = {}, compare = {};
  VkDescriptorPool pool[2] = {};
  vk::Buffer told[2];
  VkDeviceSize oneTold = 0;
  std::set<int> mipped;
  bool wetYet = false;
  int slot = 0;
  uint64_t frames = 0;

  // ---- making it
  static VkFormat formatOf(const std::string& n) {
    static const std::map<std::string, VkFormat> M = {
      { "R8", VK_FORMAT_R8_UNORM },
      { "RG8", VK_FORMAT_R8G8_UNORM },
      { "RGB8", VK_FORMAT_R8G8B8A8_UNORM },
      { "RGBA8", VK_FORMAT_R8G8B8A8_UNORM },
      { "R8_SNORM", VK_FORMAT_R8_SNORM },
      { "RG8_SNORM", VK_FORMAT_R8G8_SNORM },
      { "RGB8_SNORM", VK_FORMAT_R8G8B8A8_SNORM },
      { "RGBA8_SNORM", VK_FORMAT_R8G8B8A8_SNORM },
      { "R16", VK_FORMAT_R16_UNORM },
      { "RG16", VK_FORMAT_R16G16_UNORM },
      { "RGB16", VK_FORMAT_R16G16B16A16_UNORM },
      { "RGBA16", VK_FORMAT_R16G16B16A16_UNORM },
      { "R16F", VK_FORMAT_R16_SFLOAT },
      { "RG16F", VK_FORMAT_R16G16_SFLOAT },
      { "RGB16F", VK_FORMAT_R16G16B16A16_SFLOAT },
      { "RGBA16F", VK_FORMAT_R16G16B16A16_SFLOAT },
      { "R32F", VK_FORMAT_R32_SFLOAT },
      { "RG32F", VK_FORMAT_R32G32_SFLOAT },
      { "RGB32F", VK_FORMAT_R32G32B32A32_SFLOAT },
      { "RGBA32F", VK_FORMAT_R32G32B32A32_SFLOAT },
      { "R11F_G11F_B10F", VK_FORMAT_B10G11R11_UFLOAT_PACK32 },
      { "RGB10_A2", VK_FORMAT_A2B10G10R10_UNORM_PACK32 },
      { "RGB5_A1", VK_FORMAT_R8G8B8A8_UNORM },
    };
    auto i = M.find(n);
    return i == M.end() ? VK_FORMAT_R16G16B16A16_SFLOAT : i->second;
  }

  void formats() {
    for (auto& p : pack.all) {
      for (int n : p.into)
        if (n >= Pack::TARGETS) throw std::runtime_error(p.name + " writes a picture that does not exist");
        else written[n] = true;
      for (int n : p.mips)
        if (n < Pack::TARGETS) needMips[n] = true;
    }
    for (int i = 0; i < Pack::TARGETS; i++) {
      const std::string& f = pack.target[i].format;
      format[i] = formatOf(f);
      opaque[i] = f.rfind("RGBA", 0) && f.rfind("RGB10_A2", 0) && f.rfind("RGB5_A1", 0);
      const VkFormatFeatureFlags want = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT |
                                        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT |
                                        VK_FORMAT_FEATURE_BLIT_DST_BIT;
      VkFormatProperties q;
      vkGetPhysicalDeviceFormatProperties(vk->gpu, format[i], &q);
      if ((q.optimalTilingFeatures & want) != want) format[i] = VK_FORMAT_R16G16B16A16_SFLOAT;
    }
  }

  Work work(const Program& p) {
    Work w;
    w.p = &p;
    std::vector<VkDescriptorSetLayoutBinding> b;
    const VkShaderStageFlags both = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    b.push_back({ 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, both, nullptr });
    for (uint32_t i = 0; i < p.samplers.size(); i++)
      b.push_back({ i + 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, both, nullptr });
    VkDescriptorSetLayoutCreateInfo d{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    d.bindingCount = (uint32_t)b.size();
    d.pBindings = b.data();
    vk::ok(vkCreateDescriptorSetLayout(vk->dev, &d, nullptr, &w.sets), "pack layout");
    VkPipelineLayoutCreateInfo l{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
    l.setLayoutCount = 1;
    l.pSetLayouts = &w.sets;
    vk::ok(vkCreatePipelineLayout(vk->dev, &l, nullptr, &w.layout), "pack layout");

    auto code = [](const std::string& s) { return vk::Code((const uint32_t*)s.data(), s.size() / 4); };
    const VkShaderModule v = vk->module(code(p.vertex)), f = vk->module(code(p.fragment));
    VkPipelineShaderStageCreateInfo st[2] = { { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO },
                                              { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO } };
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = v;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = f;
    st[0].pName = st[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo vi{ VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia{ VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
    ia.topology = p.kind == LAND || p.kind == WATER ? VK_PRIMITIVE_TOPOLOGY_POINT_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo vp{ VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{ VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{ VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{ VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    ds.depthTestEnable = p.kind != SCREEN;
    ds.depthWriteEnable = p.kind == LAND || p.kind == WATER;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    std::vector<VkPipelineColorBlendAttachmentState> ba;
    std::vector<VkFormat> into;
    const bool end = p.name == "final";
    for (int n : p.into) {
      VkPipelineColorBlendAttachmentState a{};
      a.colorWriteMask = end ? 7 : 15;
      if (p.kind == WATER && !pack.covers.count(p.name) && !pack.covers.count(p.name + "." + std::to_string(n))) {
        a.blendEnable = VK_TRUE;
        a.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        a.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        a.dstColorBlendFactor = a.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
      }
      ba.push_back(a);
      into.push_back(end ? vk::Context::COLOR : format[n]);
      if (end) break;
    }
    VkPipelineColorBlendStateCreateInfo cb{ VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
    cb.attachmentCount = (uint32_t)ba.size();
    cb.pAttachments = ba.data();
    const VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy{ VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = dyn;
    VkPipelineRenderingCreateInfo rc{ VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
    rc.colorAttachmentCount = (uint32_t)into.size();
    rc.pColorAttachmentFormats = into.data();
    rc.depthAttachmentFormat = p.kind == SCREEN ? VK_FORMAT_UNDEFINED : vk::Context::DEPTH;
    VkGraphicsPipelineCreateInfo c{ VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
    c.pNext = &rc;
    c.stageCount = 2;
    c.pStages = st;
    c.pVertexInputState = &vi;
    c.pInputAssemblyState = &ia;
    c.pViewportState = &vp;
    c.pRasterizationState = &rs;
    c.pMultisampleState = &ms;
    c.pDepthStencilState = &ds;
    c.pColorBlendState = &cb;
    c.pDynamicState = &dy;
    c.layout = w.layout;
    vk::ok(vkCreateGraphicsPipelines(vk->dev, vk->made, 1, &c, nullptr, &w.pipe), ("the pack's " + p.name).c_str());
    vkDestroyShaderModule(vk->dev, v, nullptr);
    vkDestroyShaderModule(vk->dev, f, nullptr);
    return w;
  }

  // ---- pictures
  Picture make(VkFormat f, VkExtent2D e, VkImageUsageFlags use, bool levels = false, bool noAlpha = false) {
    Picture p;
    p.size = { std::max(1u, e.width), std::max(1u, e.height) };
    if (levels)
      while ((std::max(p.size.width, p.size.height) >> p.levels) > 0) p.levels++;
    const VkImageAspectFlags as = f == vk::Context::DEPTH ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageCreateInfo c{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
    c.imageType = VK_IMAGE_TYPE_2D;
    c.format = f;
    c.extent = { p.size.width, p.size.height, 1 };
    c.mipLevels = p.levels;
    c.arrayLayers = 1;
    c.samples = VK_SAMPLE_COUNT_1_BIT;
    c.usage = use | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    vk::ok(vkCreateImage(vk->dev, &c, nullptr, &p.image.i), "vkCreateImage");
    VkMemoryRequirements r;
    vkGetImageMemoryRequirements(vk->dev, p.image.i, &r);
    p.image.m = vk->allocate(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
    vkBindImageMemory(vk->dev, p.image.i, p.image.m, 0);
    VkImageViewCreateInfo v{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
    v.image = p.image.i;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.format = f;
    v.subresourceRange = { as, 0, 1, 0, 1 };
    vk::ok(vkCreateImageView(vk->dev, &v, nullptr, &p.part), "vkCreateImageView");
    v.subresourceRange.levelCount = p.levels;
    if (noAlpha) v.components.a = VK_COMPONENT_SWIZZLE_ONE;
    vk::ok(vkCreateImageView(vk->dev, &v, nullptr, &p.image.v), "vkCreateImageView");
    return p;
  }

  void drop(Picture& p) {
    if (p.part) vkDestroyImageView(vk->dev, p.part, nullptr);
    vk->destroy(p.image);
    p = {};
  }

  void freePictures() {
    for (auto& t : target)
      for (auto& p : t) drop(p);
    for (Picture* p : { &colour, &way, &wet, &last, &depths[0], &depths[1] }) drop(*p);
  }

  // every level of it
  static void turn(VkCommandBuffer c, const Picture& p, vk::ImageUse from, vk::ImageUse to, uint32_t level = 0,
                   uint32_t levels = VK_REMAINING_MIP_LEVELS, VkImageAspectFlags as = VK_IMAGE_ASPECT_COLOR_BIT) {
    VkImageMemoryBarrier2 m{ VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
    m.srcStageMask = from.stages;
    m.srcAccessMask = from.access;
    m.dstStageMask = to.stages;
    m.dstAccessMask = to.access;
    m.oldLayout = from.layout;
    m.newLayout = to.layout;
    m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    m.image = p.image.i;
    m.subresourceRange = { as, level, levels, 0, 1 };
    VkDependencyInfo d{ VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
    d.imageMemoryBarrierCount = 1;
    d.pImageMemoryBarriers = &m;
    vkCmdPipelineBarrier2(c, &d);
  }

  static constexpr vk::ImageUse SEEN{ vk::SAMPLED, vk::ALL_STAGES, vk::SHADER_READ }, NEW{ vk::ANY, vk::ALL_STAGES, 0 },
      FILLED{ vk::COPY_TO, vk::TRANSFER | vk::CLEAR, vk::COPY_WRITE },
      DRAWN{ vk::COLOUR_TARGET, vk::COLOUR_OUT, vk::COLOUR_WRITE | vk::COLOUR_READ };

  void clear(VkCommandBuffer c, const Picture& p, const float* v) {
    VkClearColorValue k;
    memcpy(k.float32, v, 16);
    const VkImageSubresourceRange r{ VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1 };
    vkCmdClearColorImage(c, p.image.i, vk::COPY_TO, &k, 1, &r);
  }

  Picture plain(float r, float g, float b, float a) {
    Picture p = make(VK_FORMAT_R8G8B8A8_UNORM, { 1, 1 }, 0);
    const float v[4] = { r, g, b, a };
    vk->runNow([&](VkCommandBuffer c) {
      turn(c, p, NEW, FILLED);
      clear(c, p, v);
      turn(c, p, FILLED, SEEN);
    });
    return p;
  }

  Picture upload(const Bitmap& b) {
    Picture p = make(VK_FORMAT_R8G8B8A8_UNORM, { b.w, b.h }, 0, true);
    vk::Buffer s = vk->buffer(b.rgba.size(), false);
    memcpy(s.map, b.rgba.data(), b.rgba.size());
    vk->runNow([&](VkCommandBuffer c) {
      turn(c, p, NEW, FILLED);
      VkBufferImageCopy k{};
      k.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
      k.imageExtent = { b.w, b.h, 1 };
      vkCmdCopyBufferToImage(c, s.b, p.image.i, vk::COPY_TO, 1, &k);
      turn(c, p, FILLED, SEEN);
      levels(c, p);
    });
    vk->destroy(s);
    return p;
  }

  VkSampler sampler(VkFilter f, VkSamplerAddressMode m, float levels, bool compares = false) {
    VkSamplerCreateInfo q{ VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
    q.magFilter = q.minFilter = f;
    q.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    q.addressModeU = q.addressModeV = q.addressModeW = m;
    q.maxLod = levels;
    q.compareEnable = compares;
    q.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkSampler s;
    vk::ok(vkCreateSampler(vk->dev, &q, nullptr, &s), "sampler");
    return s;
  }

  // what does not depend on the window; on the thread that draws
  void makeOnce() {
    const auto E = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    edge = sampler(VK_FILTER_LINEAR, E, 0);
    edgeMips = sampler(VK_FILTER_LINEAR, E, 16);
    exact = sampler(VK_FILTER_NEAREST, E, 0);
    round = sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 16);
    compare = sampler(VK_FILTER_LINEAR, E, 0, true);
    white = plain(1, 1, 1, 1);
    dark = plain(0, 0, 0, 0);
    flat = plain(0.5f, 0.5f, 1, 1);
    water = plain(0.70f, 0.70f, 0.70f, 0.70f);
    farAway = make(vk::Context::DEPTH, { 1, 1 }, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
    vk->runNow([&](VkCommandBuffer c) {
      const auto DA = VK_IMAGE_ASPECT_DEPTH_BIT;
      turn(c, farAway, NEW, FILLED, 0, 1, DA);
      const VkClearDepthStencilValue one{ 1, 0 };
      const VkImageSubresourceRange r{ DA, 0, 1, 0, 1 };
      vkCmdClearDepthStencilImage(c, farAway.image.i, vk::COPY_TO, &one, 1, &r);
      turn(c, farAway, FILLED, SEEN, 0, 1, DA);
    });
    for (auto& [k, f] : pack.pictures) {
      const std::string path = f[0] == '/' ? f.substr(1) : f;
      auto i = pack.files.all.find(path);
      if (i == pack.files.all.end() || own.count(f)) continue;
      try {
        own[f] = upload(png(i->second));
      } catch (const std::exception&) {}  // the plain one stands in for it
    }
    if (!pack.pictures.count("noise") || !own.count(pack.pictures["noise"])) {
      Bitmap b;
      b.w = b.h = (uint32_t)pack.noiseSize;
      b.rgba.resize((size_t)b.w * b.h * 4);
      uint32_t r = 2463534242u;
      for (auto& x : b.rgba) {
        r ^= r << 13, r ^= r >> 17, r ^= r << 5;
        x = (uint8_t)(r >> 11);
      }
      noise = upload(b);
    }
    VkDescriptorPoolSize z[2] = { { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 128 }, { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0 } };
    for (auto& w : works) z[1].descriptorCount += (uint32_t)w.p->samplers.size() + 1;
    VkDescriptorPoolCreateInfo p{ VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
    p.maxSets = (uint32_t)works.size();
    p.poolSizeCount = 2;
    p.pPoolSizes = z;
    const VkDeviceSize a = std::max<VkDeviceSize>(256, vk->props.limits.minUniformBufferOffsetAlignment);
    oneTold = (pack.block.bytes + a - 1) / a * a;
    for (int i = 0; i < 2; i++) {
      vk::ok(vkCreateDescriptorPool(vk->dev, &p, nullptr, &pool[i]), "pack pool");
      told[i] = vk->buffer(oneTold * 2, false);
    }
  }

  void makePictures() {
    vkDeviceWaitIdle(vk->dev);
    if (!edge) makeOnce();
    freePictures();
    size = vk->low;
    const VkImageUsageFlags DRAW = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, DEEP = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    colour = make(vk::Context::COLOR, size, DRAW);
    way = make(vk::Context::WAY, size, DRAW);
    wet = make(vk::Context::WAY, size, DRAW);
    last = make(vk::Context::COLOR, size, DRAW);
    for (auto& d : depths) d = make(vk::Context::DEPTH, size, DEEP);
    for (int i = 0; i < Pack::TARGETS; i++) {
      if (!written[i]) continue;
      auto side = [](float k, uint32_t n) { return std::max(1u, k > 8 ? (uint32_t)k : (uint32_t)(n * k)); };
      const VkExtent2D e{ side(pack.target[i].size[0], size.width), side(pack.target[i].size[1], size.height) };
      for (auto& p : target[i]) p = make(format[i], e, DRAW, needMips[i], opaque[i]);
      now[i] = 0;
    }
    vk->runNow([&](VkCommandBuffer c) {
      for (int i = 0; i < Pack::TARGETS; i++)
        for (auto& p : target[i])
          if (p.image.i) {
            turn(c, p, NEW, FILLED);
            const float zero[4] = {};
            clear(c, p, zero);
            turn(c, p, FILLED, SEEN);
          }
    });
    frames = 0;
  }

  // ---- its passes
  void clearTargets(VkCommandBuffer c) {
    for (int i = 0; i < Pack::TARGETS; i++) {
      if (!written[i] || !pack.target[i].clear) continue;
      const float* v = pack.target[i].colour;
      const float fog_[4] = { (float)fog[0], (float)fog[1], (float)fog[2], 1 };
      if (i == 0 && !pack.target[0].ownColour) v = fog_;
      for (auto& p : target[i]) {
        turn(c, p, { vk::ANY, vk::ALL_STAGES, vk::SHADER_READ }, FILLED);
        clear(c, p, v);
        turn(c, p, FILLED, SEEN);
      }
    }
  }

  static std::string stageOf(const std::string& program) {
    return program.rfind("gbuffers", 0) == 0 ? "gbuffers" : program.rfind("deferred", 0) == 0 ? "deferred" : "composite";
  }

  VkDescriptorImageInfo picture(const Program& p, const std::string& name, const std::string& type) const {
    auto of = [](const Picture& x, VkSampler s) { return VkDescriptorImageInfo{ s, x.image.v, vk::SAMPLED }; };
    const bool shadow = type.find("Shadow") != std::string::npos;
    if (name.rfind("shadowtex", 0) == 0 || name == "shadow" || name == "watershadow")
      return of(farAway, shadow ? compare : exact);
    if (shadow) return of(farAway, compare);
    if (name == "atomics_way") return of(way, exact);
    if (name == "atomics_wet") return of(wet, exact);
    if (name == "atomics_depth") return { exact, vk->depthOne.v, vk::SAMPLED };
    // the pack's own pictures take the place of others in one stage
    const std::string stage = stageOf(p.name) + ".";
    // until a target changes places, which brings the target back
    const int target_ = p.kind == SCREEN ? Pack::number(name) : -1;
    const bool back = target_ >= 0 && turned.count(target_) && written[target_];
    for (const std::string& key : { back ? std::string() : stage + name, "custom." + name })
      if (auto i = pack.pictures.find(key); i != pack.pictures.end())
        if (auto k = own.find(i->second); k != own.end()) return of(k->second, round);
    if (name == "noisetex") {
      auto i = pack.pictures.find("noise");
      if (i != pack.pictures.end())
        if (auto k = own.find(i->second); k != own.end()) return of(k->second, round);
      return of(noise, round);
    }
    if (name == "depthtex1" || name == "depthtex2" || name == "gdepthtex" || name == "depthtex0") {
      const bool with = wetYet && name != "depthtex1" && name != "depthtex2";
      // the one it is drawing into cannot be read meanwhile
      return of(p.kind == WATER ? depths[0] : p.kind != SCREEN ? farAway : depths[with], exact);
    }
    if (name == "atomics_tex" || name == "tex" || name == "gtexture") return of(p.kind == WATER ? water : colour, exact);
    if (name == "normals") return of(flat, exact);
    if (name == "specular") return of(dark, exact);
    if (const int n = Pack::number(name); n >= 0) {
      if (!written[n]) return of(pack.target[n].colour[0] == 1 && n == 1 ? white : dark, edge);
      const bool into = p.kind != SCREEN && std::count(p.into.begin(), p.into.end(), n);
      return of(target[n][into ? now[n] ^ 1 : now[n]], mipped.count(n) ? edgeMips : edge);
    }
    return of(white, edge);
  }

  void bind(VkCommandBuffer c, const Work& w) {
    VkDescriptorSetAllocateInfo a{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
    a.descriptorPool = pool[slot];
    a.descriptorSetCount = 1;
    a.pSetLayouts = &w.sets;
    VkDescriptorSet s;
    vk::ok(vkAllocateDescriptorSets(vk->dev, &a, &s), "pack set");
    const VkDescriptorBufferInfo b{ told[slot].b, w.p->kind == SKY ? oneTold : 0, pack.block.bytes };
    std::vector<VkDescriptorImageInfo> im;
    for (size_t i = 0; i < w.p->samplers.size(); i++) im.push_back(picture(*w.p, w.p->samplers[i], w.p->samplerTypes[i]));
    std::vector<VkWriteDescriptorSet> k(im.size() + 1);
    for (size_t i = 0; i < k.size(); i++) {
      k[i] = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
      k[i].dstSet = s;
      k[i].dstBinding = (uint32_t)i;
      k[i].descriptorCount = 1;
      k[i].descriptorType = i ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
      if (i) k[i].pImageInfo = &im[i - 1];
      else k[i].pBufferInfo = &b;
    }
    vkUpdateDescriptorSets(vk->dev, (uint32_t)k.size(), k.data(), 0, nullptr);
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, w.pipe);
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, w.layout, 0, 1, &s, 0, nullptr);
  }

  // smaller copies of a picture, each made of the one before
  void levels(VkCommandBuffer c, const Picture& p) {
    using namespace vk;
    turn(c, p, SEEN, { COPY_FROM, TRANSFER, COPY_READ }, 0, 1);
    for (uint32_t i = 1; i < p.levels; i++) {
      turn(c, p, NEW, FILLED, i, 1);
      auto side = [&](uint32_t n, uint32_t l) { return (int)std::max(1u, n >> l); };
      VkImageBlit b{};
      b.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1 };
      b.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1 };
      b.srcOffsets[1] = { side(p.size.width, i - 1), side(p.size.height, i - 1), 1 };
      b.dstOffsets[1] = { side(p.size.width, i), side(p.size.height, i), 1 };
      vkCmdBlitImage(c, p.image.i, COPY_FROM, p.image.i, COPY_TO, 1, &b, VK_FILTER_LINEAR);
      turn(c, p, FILLED, { COPY_FROM, TRANSFER, COPY_READ }, i, 1);
    }
    turn(c, p, { COPY_FROM, TRANSFER, COPY_READ }, SEEN);
  }

  void screen(VkCommandBuffer c, const Work& w) {
    const Program& p = *w.p;
    for (int n : p.mips)
      if (n < Pack::TARGETS && written[n]) {
        levels(c, target[n][now[n]]);
        mipped.insert(n);
      }
    const bool end = p.name == "final";
    std::vector<VkRenderingAttachmentInfo> a;
    VkExtent2D e = size;
    std::vector<Picture*> to;
    for (int n : p.into) {
      Picture& t = end ? last : target[n][now[n] ^ 1];
      to.push_back(&t);
      e = t.size;
      turn(c, t, end ? NEW : SEEN, DRAWN);
      a.push_back(
          vk::Context::attachment(t.part, vk::COLOUR_TARGET, end ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD));
      a.back().clearValue.color.float32[3] = 1;
      if (end) break;
    }
    bind(c, w);
    vk::Context::beginRendering(c, e, a[0], nullptr, (uint32_t)a.size());
    if (auto s = pack.scale.find(p.name); s != pack.scale.end() && s->second > 0) {
      const VkViewport v{ 0, 0, e.width * s->second, e.height * s->second, 0, 1 };
      vkCmdSetViewport(c, 0, 1, &v);
    }
    vkCmdDraw(c, 4, 1, 0, 0);
    vkCmdEndRendering(c);
    for (Picture* t : to) turn(c, *t, DRAWN, end ? vk::ImageUse{ vk::COPY_FROM, vk::TRANSFER, vk::COPY_READ } : SEEN);
    if (end) return;
    std::set<int> turning(p.into.begin(), p.into.end());
    if (auto i = pack.flips.find(p.name); i != pack.flips.end())
      for (auto& [n, yes] : i->second) {
        if (yes) turning.insert(n);
        else turning.erase(n);
      }
    for (int n : turning) flip(n);
  }

  void flip(int n) {
    now[n] ^= 1;
    mipped.erase(n);
    turned.insert(n);
  }

  // land, sky and water
  void things(VkCommandBuffer c, const Work& w, bool first) {
    using namespace vk;
    const Program& p = *w.p;
    const auto DA = VK_IMAGE_ASPECT_DEPTH_BIT;
    const Picture& d = depths[p.kind == WATER];
    const ImageUse deep{ DEPTH_TARGET, EARLY_DEPTH | LATE_DEPTH, DEPTH_READ | DEPTH_WRITE };
    turn(c, d, first ? NEW : SEEN, deep, 0, 1, DA);
    VkRenderingAttachmentInfo depth =
        Context::attachment(d.part, DEPTH_TARGET, first ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD);
    depth.clearValue.depthStencil.depth = 1;
    std::vector<VkRenderingAttachmentInfo> a;
    for (int n : p.into) {
      turn(c, target[n][now[n]], SEEN, DRAWN);
      a.push_back(Context::attachment(target[n][now[n]].part, COLOUR_TARGET, VK_ATTACHMENT_LOAD_OP_LOAD));
    }
    bind(c, w);
    Context::beginRendering(c, size, a[0], &depth, (uint32_t)a.size());
    vkCmdDraw(c, p.kind == SKY ? 4 : size.width * size.height, 1, 0, 0);
    vkCmdEndRendering(c);
    for (int n : p.into) turn(c, target[n][now[n]], DRAWN, SEEN);
    turn(c, d, deep, SEEN, 0, 1, DA);
  }

  void copyDepth(VkCommandBuffer c) {
    using namespace vk;
    const auto DA = VK_IMAGE_ASPECT_DEPTH_BIT;
    const ImageUse from{ COPY_FROM, TRANSFER, COPY_READ };
    turn(c, depths[0], SEEN, from, 0, 1, DA);
    turn(c, depths[1], NEW, FILLED, 0, 1, DA);
    VkImageCopy k{};
    k.srcSubresource = k.dstSubresource = { DA, 0, 0, 1 };
    k.extent = { size.width, size.height, 1 };
    vkCmdCopyImage(c, depths[0].image.i, COPY_FROM, depths[1].image.i, COPY_TO, 1, &k);
    turn(c, depths[0], from, SEEN, 0, 1, DA);
    turn(c, depths[1], FILLED, SEEN, 0, 1, DA);
  }

  // upside down into the engine's picture
  void show(VkCommandBuffer c) {
    using namespace vk;
    const bool end = !works.empty() && works.back().p->name == "final";
    const Picture& from = end ? last : target[0][now[0]];
    const ImageUse taken{ COPY_FROM, TRANSFER, COPY_READ };
    if (!end) turn(c, from, SEEN, taken);
    barrier(c, vk->resolved.i, { ANY, ALL_STAGES, 0 }, FILLED);
    VkImageBlit b{};
    b.srcSubresource = b.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    b.srcOffsets[1] = { (int)from.size.width, (int)from.size.height, 1 };
    b.dstOffsets[0] = { 0, (int)size.height, 0 };
    b.dstOffsets[1] = { (int)size.width, 0, 1 };
    vkCmdBlitImage(c, from.image.i, COPY_FROM, vk->resolved.i, COPY_TO, 1, &b, VK_FILTER_NEAREST);
    if (!end) turn(c, from, taken, SEEN);
    barrier(c, vk->resolved.i, FILLED, { COLOUR_TARGET, COLOUR_OUT, COLOUR_WRITE | COLOUR_READ });
  }

  // ---- what the pack is told
  struct M4 {
    D m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };  // columns

    M4 operator*(const M4& o) const {
      M4 r;
      for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++) {
          r.m[c * 4 + i] = 0;
          for (int k = 0; k < 4; k++) r.m[c * 4 + i] += m[k * 4 + i] * o.m[c * 4 + k];
        }
      return r;
    }

    M4 inverse() const {
      M4 a = *this, r;
      for (int i = 0; i < 4; i++) {
        int p = i;
        for (int k = i + 1; k < 4; k++)
          if (std::fabs(a.m[i * 4 + k]) > std::fabs(a.m[i * 4 + p])) p = k;
        for (int c = 0; c < 4; c++) {
          std::swap(a.m[c * 4 + i], a.m[c * 4 + p]);
          std::swap(r.m[c * 4 + i], r.m[c * 4 + p]);
        }
        const D q = a.m[i * 4 + i] ? 1 / a.m[i * 4 + i] : 0;
        for (int c = 0; c < 4; c++) a.m[c * 4 + i] *= q, r.m[c * 4 + i] *= q;
        for (int k = 0; k < 4; k++) {
          if (k == i) continue;
          const D f = a.m[i * 4 + k];
          for (int c = 0; c < 4; c++) {
            a.m[c * 4 + k] -= f * a.m[c * 4 + i];
            r.m[c * 4 + k] -= f * r.m[c * 4 + i];
          }
        }
      }
      return r;
    }
  };

  D place[3] = { 0, 70, 0 }, placeWas[3] = { 0, 70, 0 };
  D fog[3] = { 0.75, 0.85, 1.0 };
  M4 projectionWas;
  bool had = false, after = false;  // after: it is past noon
  D highest = -2, lowest = 2, clock = 0;
  std::map<std::string, D> numbers;
  std::map<int, Formula::Smooth> smooth;

  void put(const std::string& name, const std::vector<D>& v, int copy = -1) {
    for (auto& [key, u] : pack.block.all) {
      if (u.name != name) continue;
      for (int k = 0; k < 2; k++) {
        if (copy >= 0 && k != copy) continue;
        char* to = (char*)told[slot].map + oneTold * k + u.at;
        const bool whole = u.type == "int" || u.type == "bool" || u.type == "uint" || u.type[0] == 'i' || u.type[0] == 'u' ||
                           u.type[0] == 'b';
        const size_t n = u.type == "mat4" ? 16 : u.type == "mat3" ? 9 : u.size / 4;
        for (size_t i = 0; i < n && i < v.size(); i++) {
          const size_t at = u.type == "mat3" ? i / 3 * 4 + i % 3 : i;
          if (whole) ((int*)to)[at] = (int)v[i];
          else ((float*)to)[at] = (float)v[i];
        }
      }
    }
    static const char* PART[4] = { ".x", ".y", ".z", ".w" };
    if (v.size() == 1) numbers[name] = v[0];
    else if (v.size() <= 4)
      for (size_t i = 0; i < v.size(); i++) numbers[name + PART[i]] = v[i];
  }

  void putM(const std::string& name, const M4& a) { put(name, std::vector<D>(a.m, a.m + 16)); }

  // the hour at which Minecraft's sun stands that high
  static D hourOf(D up, bool afternoon) {
    auto high = [](D t) {
      D a = t - 0.25;
      a -= std::floor(a);
      a = (a + (std::cos(a * PI) * -0.5 + 0.5 - a) / 3) * 2 * PI;
      return std::cos(a);
    };
    D lo = afternoon ? 0.75 : -0.25, hi = 0.25;  // lowest, highest
    for (int i = 0; i < 40; i++) {
      const D m = 0.5 * (lo + hi);
      (high(m) < up ? lo : hi) = m;
    }
    const D t = 0.5 * (lo + hi);
    return t - std::floor(t);
  }

  static constexpr D PI = 3.14159265358979;

  void tell(const Globals& g, double dt, double height, int cold) {
    auto dot = [](const D* a, const D* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const bool moon = g.day[3] > 0.5f;
    // the sun of Minecraft goes from +x over the top to -x, and the moon stands opposite. So the world is turned until its sun
    // stands where ours does
    D sun[3] = { g.sun.x, g.sun.y, g.sun.z };
    if (moon)
      for (D& x : sun) x = -x;
    D high = std::clamp(sun[1], -1.0, 1.0);
    if (moon) high = std::min(high, -0.35);
    // packs keep the colours of a sunrise until the sun stands high; ours lets go of them sooner
    if (high > 0) high = std::sin(std::min(0.5 * PI, 2 * std::asin(high)));
    highest = std::max(highest, high);
    lowest = std::min(lowest, high);
    if (high < highest - 0.02) after = true, highest = high + 0.0, lowest = high;
    else if (high > lowest + 0.02) after = false, lowest = high, highest = high;
    const D hour = hourOf(high, after), flat_ = std::hypot(sun[0], sun[2]);
    D X[3] = { 1, 0, 0 };  // where the pack's x lies in our world
    if (flat_ > 1e-4) X[0] = sun[0] / flat_, X[2] = sun[2] / flat_;
    if (after) X[0] = -X[0], X[2] = -X[2];
    const D R[3] = { g.right.x, g.right.y, g.right.z }, U[3] = { g.up.x, g.up.y, g.up.z }, F[3] = { g.fwd.x, g.fwd.y, g.fwd.z },
            Y[3] = { 0, 1, 0 };
    // our axes may be a mirror image of its
    const D C[3] = { R[1] * U[2] - R[2] * U[1], R[2] * U[0] - R[0] * U[2], R[0] * U[1] - R[1] * U[0] };
    const D hand = dot(C, F) < 0 ? 1 : -1;
    const D Z[3] = { -X[2] * hand, 0, X[0] * hand };
    const D* axes[3] = { X, Y, Z };
    auto view = [&](const D* r, const D* u, const D* f) {
      M4 m;
      for (int k = 0; k < 3; k++) {
        m.m[k * 4 + 0] = dot(r, axes[k]);
        m.m[k * 4 + 1] = dot(u, axes[k]);
        m.m[k * 4 + 2] = -dot(f, axes[k]);
      }
      return m;
    };
    const M4 look = view(R, U, F);
    const D near_ = 0.05, sight = 8192, end = 4 * sight;
    M4 lens;
    lens.m[0] = g.fx;
    lens.m[5] = g.fy;
    lens.m[10] = -(end + near_) / (end - near_);
    lens.m[11] = -1;
    lens.m[14] = -2 * end * near_ / (end - near_);
    lens.m[15] = 0;
    M4 lookWas = look;
    D moved[3] = {};
    if (g.wasP[3] > 0.5f && had) {
      const D r[3] = { g.wasR[0], g.wasR[1], g.wasR[2] }, u[3] = { g.wasU[0], g.wasU[1], g.wasU[2] },
              f[3] = { g.wasF[0], g.wasF[1], g.wasF[2] }, p[3] = { g.wasP[0], g.wasP[1], g.wasP[2] };
      lookWas = view(r, u, f);
      for (int k = 0; k < 3; k++) moved[k] = -dot(p, axes[k]);
    }
    place[0] += moved[0];
    place[2] += moved[2];
    place[1] = 63 + height;
    for (int k = 0; k < 3; k++) {
      if (std::fabs(place[k]) > 30000 && k != 1) place[k] = std::fmod(place[k], 30000);
      placeWas[k] = place[k] - moved[k];
    }
    clock += dt;
    if (clock > 3600) clock -= 3600;

    memset(told[slot].map, 0, (size_t)oneTold * 2);
    putM("gbufferModelView", look);
    putM("gbufferModelViewInverse", look.inverse());
    putM("gbufferProjection", lens);
    putM("gbufferProjectionInverse", lens.inverse());
    putM("gbufferPreviousModelView", lookWas);
    putM("gbufferPreviousProjection", had ? projectionWas : lens);
    projectionWas = lens;
    had = true;
    put("cameraPosition", { place[0], place[1], place[2] });
    put("previousCameraPosition", { placeWas[0], placeWas[1], placeWas[2] });
    std::vector<D> whole[2], part[2];
    for (int k = 0; k < 3; k++)
      for (int i = 0; i < 2; i++) {
        const D p = i ? placeWas[k] : place[k];
        whole[i].push_back(std::floor(p));
        part[i].push_back(p - std::floor(p));
      }
    put("cameraPositionInt", whole[0]);
    put("cameraPositionFract", part[0]);
    put("previousCameraPositionInt", whole[1]);
    put("previousCameraPositionFract", part[1]);
    put("eyePosition", { place[0], place[1], place[2] });
    put("eyeAltitude", { place[1] });
    // the light: from the sun or, at night, the moon opposite
    const bool day = high >= 0;
    const D angle = std::atan2(high, (after ? -1 : 1) * std::sqrt(std::max(0.0, 1 - high * high))),
            turn_ = angle < 0 ? angle / (2 * PI) + 1 : angle / (2 * PI);
    put("sunAngle", { turn_ });
    put("shadowAngle", { day ? turn_ : turn_ - 0.5 });
    put("worldTime", { std::floor(hour * 24000) });
    put("worldDay", { 1 });
    put("moonPhase", { 0 });
    M4 light;  // looks down along the light
    {
      const D s[3] = { (after ? -1 : 1) * std::sqrt(std::max(0.0, 1 - high * high)) * (day ? 1 : -1), day ? high : -high, 0 };
      const D side[3] = { s[1], -s[0], 0 }, up_[3] = { 0, 0, 1 };
      for (int k = 0; k < 3; k++) {
        light.m[k * 4 + 0] = side[k];
        light.m[k * 4 + 1] = up_[k];
        light.m[k * 4 + 2] = s[k];
      }
      light.m[14] = -100;
      D v[3] = {};
      for (int i = 0; i < 3; i++)
        for (int k = 0; k < 3; k++) v[i] += look.m[k * 4 + i] * s[k] * 100;
      put("shadowLightPosition", { v[0], v[1], v[2] });
      const D q = day ? 1 : -1;
      put("sunPosition", { v[0] * q, v[1] * q, v[2] * q });
      put("moonPosition", { -v[0] * q, -v[1] * q, -v[2] * q });
      put("upPosition", { look.m[4] * 100, look.m[5] * 100, look.m[6] * 100 });
    }
    M4 box;
    box.m[0] = box.m[5] = 1.0 / 128;
    box.m[10] = -2.0 / 256;
    putM("shadowModelView", light);
    putM("shadowModelViewInverse", light.inverse());
    putM("shadowProjection", box);
    putM("shadowProjectionInverse", box.inverse());
    // the colours the game itself would give the sky
    const D bright = std::clamp(high * 2 + 0.5, 0.0, 1.0), rain = std::clamp((D)g.weather[1], 0.0, 1.0);
    const D sky[3] = { 0.47 * bright, 0.65 * bright, 1.0 * bright };
    for (int k = 0; k < 3; k++) fog[k] = (k == 0 ? 0.75 : k == 1 ? 0.85 : 1.0) * (bright * 0.94 + 0.06);
    put("skyColor", { sky[0], sky[1], sky[2] });
    put("fogColor", { fog[0], fog[1], fog[2] });
    put("fogDensity", { 0 });
    put("fogStart", { sight * 0.8 });
    put("fogEnd", { sight });
    put("atomics_Tint", { sky[0], sky[1], sky[2], 1 }, 1);
    put("atomics_Tint", { 0.247, 0.463, 0.894, 1 }, 0);
    put("atomics_Kinds", { (D)pack.ids[0], (D)pack.ids[1], (D)pack.ids[2], (D)pack.ids[3] });
    {
      std::vector<D> v(16, 0);
      v[0] = 0.015;
      v[1] = 1 / (D)g.fx;
      v[2] = 1 / (D)g.fy;
      for (int k = 0; k < 3; k++)
        for (int i = 0; i < 3; i++) v[4 + 4 * k + i] = axes[i][k];  // from our world into the pack's
      put("atomics_FromView", v);
    }
    put("viewWidth", { (D)size.width });
    put("viewHeight", { (D)size.height });
    put("aspectRatio", { (D)size.width / size.height });
    put("near", { near_ });
    put("far", { sight });
    put("frameCounter", { (D)(frames % 720720) });
    put("frameTime", { std::max(dt, 1e-4) });
    put("frameTimeCounter", { clock });
    put("rainStrength", { rain });
    put("wetness", { std::clamp((D)g.weather[2], 0.0, 1.0) });
    put("thunderStrength", { 0 });
    put("eyeBrightness", { 0, 240 });
    put("eyeBrightnessSmooth", { 0, 240 });
    put("screenBrightness", { 0.5 });
    put("cloudHeight", { 192 });
    put("isEyeInWater", { 0 });
    put("hideGUI", { 0 });
    put("ambientLight", { 0 });
    put("hasSkylight", { 1 });
    put("hasCeiling", { 0 });
    put("bedrockLevel", { -64 });
    put("heightLimit", { 384 });
    put("logicalHeightLimit", { 384 });
    put("centerDepthSmooth", { 0.99 });
    put("atlasSize", { (D)size.width, (D)size.height });
    put("entityId", { -1 });
    put("blockEntityId", { -1 });
    put("currentRenderedItemId", { -1 });
    put("heldItemId", { -1 });
    put("heldItemId2", { -1 });
    put("renderStage", { 1 }, 1);
    put("renderStage", { 8 }, 0);
    put("playerMood", { 0 });
    put("playerLookVector", { -look.m[2], -look.m[6], -look.m[10] });
    put("currentPlayerHealth", { 1 });
    put("currentPlayerHunger", { 1 });
    put("biome_precipitation", { cold ? 2.0 : 1.0 });
    put("temperature", { cold ? 0.0 : 0.8 });
    put("rainfall", { 0.5 });
    // and what it works out of that itself
    Formula f;
    f.kept = &smooth;
    f.seconds = dt;
    f.find = [&](const std::string& n) -> D {
      if (auto i = numbers.find(n); i != numbers.end()) return i->second;
      static const std::map<std::string, D> KNOWN = { { "PPT_NONE", 0 },   { "PPT_RAIN", 1 },        { "PPT_SNOW", 2 },
                                                      { "biome", -7 },     { "biome_category", -7 }, { "BIOME_PLAINS", -7 },
                                                      { "CAT_PLAINS", -7 } };
      auto i = KNOWN.find(n);
      return i == KNOWN.end() ? 0 : i->second;
    };
    for (const Rule& r : pack.rules) {
      const D v = f.run(r.formula);
      numbers[r.name] = v;
      if (r.out) put(r.name, { v });
    }
  }
};

}  // namespace pack
