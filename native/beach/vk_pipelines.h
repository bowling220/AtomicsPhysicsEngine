// Shaders and pipelines, and the file that keeps what the driver made of them.
#pragma once
#include "vk_memory.h"
#include <semaphore>
#include <span>
#include <thread>

namespace vk {

// the push constants, the same for every shader (PC in shaders/common.glsl)
struct Push {
  VkDeviceAddress g;
  uint32_t u, s, f, k, b;
  float t, dt;
};

using Code = std::span<const uint32_t>;

// how a graphics pipeline draws, besides its two shaders
struct Look {
  VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  bool writeDepth = false;
  bool blend = false;
  bool under = false;  // for an eye under water (UNDER in shaders/shade.glsl)
  bool two = false;  // the vertex shader says where two pixels share a colour
  bool flat = false;  // straight onto the finished picture, without depth
  int twice = 0;  // 1 lays down only depth, 2 colours only what lies at exactly that depth
};

struct Pipelines : Memory {
  static constexpr VkFormat COLOR = VK_FORMAT_R8G8B8A8_UNORM, DEPTH = VK_FORMAT_D32_SFLOAT;

  int32_t width = 768;  // constant 0 in every shader: cells along a side

  VkPipelineLayout layout = {};

  // the only descriptors: the pictures upscale.comp reads and writes, in two sets that take turns. It samples the first READ of
  // them and writes the others
  static constexpr uint32_t PICTURES = 7, READ = 3;
  VkPipelineLayout layoutPic = {};
  VkDescriptorSetLayout picLayout = {};
  VkDescriptorPool picPool = {};
  VkDescriptorSet picSet[2] = {};
  VkSampler linear = {};

  static VkDescriptorType pictureType(uint32_t i) {
    return i < READ ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
  }

  void makeLayouts() {
    VkPushConstantRange pr{ VK_SHADER_STAGE_ALL, 0, sizeof(Push) };
    VkPipelineLayoutCreateInfo lc{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
    lc.pushConstantRangeCount = 1;
    lc.pPushConstantRanges = &pr;
    ok(vkCreatePipelineLayout(dev, &lc, nullptr, &layout), "layout");

    VkDescriptorSetLayoutBinding b[PICTURES];
    for (uint32_t i = 0; i < PICTURES; i++) b[i] = { i, pictureType(i), 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr };
    VkDescriptorSetLayoutCreateInfo d{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    d.bindingCount = PICTURES;
    d.pBindings = b;
    ok(vkCreateDescriptorSetLayout(dev, &d, nullptr, &picLayout), "picture layout");
    lc.setLayoutCount = 1;
    lc.pSetLayouts = &picLayout;
    ok(vkCreatePipelineLayout(dev, &lc, nullptr, &layoutPic), "layout");

    VkDescriptorPoolSize z[2] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * READ },
                                  { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 2 * (PICTURES - READ) } };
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

  // ---- what the driver made of the shaders, kept in a file beside the program: the first start takes a minute or two, the
  // others seconds. The driver checks by itself whether it still fits the card and the shaders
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

  // ---- pipelines, made by many threads at once

  // half as many shaders at a time as there are processors: eight at once took 16 GB of memory
  std::counting_semaphore<64> turns{ std::clamp((int)std::thread::hardware_concurrency() / 2, 2, 8) };

  struct Turn {
    std::counting_semaphore<64>& s;

    Turn(std::counting_semaphore<64>& s_) : s(s_) { s.acquire(); }

    ~Turn() { s.release(); }
  };

  // pictures: the shader is upscale.comp, which uses the descriptors
  VkPipeline compute(Code code, bool pictures = false) {
    VkShaderModule m = module(code);
    const int32_t val[2] = { width, 0 };  // no shader has a constant 2
    const VkSpecializationMapEntry at[2] = { { 0, 0, 4 }, { 2, 4, 4 } };
    const VkSpecializationInfo sp{ 2, at, 8, val };
    VkComputePipelineCreateInfo c{ VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
    c.stage = stage(VK_SHADER_STAGE_COMPUTE_BIT, m, sp);
    c.layout = pictures ? layoutPic : layout;
    const Turn turn(turns);
    VkPipeline p;
    ok(vkCreateComputePipelines(dev, made, 1, &c, nullptr, &p), "compute pipeline");
    vkDestroyShaderModule(dev, m, nullptr);
    return p;
  }

  // no vertex buffers: vertex shaders make their own points. Depth is reversed (1 near, 0 at infinity).
  VkPipeline graphics(Code vs, Code fs, const Look& look) {
    const int32_t val[2] = { width, look.under };
    const VkSpecializationMapEntry at[2] = { { 0, 0, 4 }, { 1, 4, 4 } };
    const VkSpecializationInfo sp{ 2, at, 8, val };
    VkShaderModule v = module(vs), f = module(fs);
    VkPipelineShaderStageCreateInfo st[2] = { stage(VK_SHADER_STAGE_VERTEX_BIT, v, sp),
                                              stage(VK_SHADER_STAGE_FRAGMENT_BIT, f, sp) };

    VkPipelineVertexInputStateCreateInfo vi{ VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia{ VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
    ia.topology = look.topology;
    VkPipelineViewportStateCreateInfo vp{ VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{ VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms_{ VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
    ms_.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{ VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    ds.depthTestEnable = !look.flat;
    ds.depthWriteEnable = look.writeDepth;
    ds.depthCompareOp = look.twice == 2 ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = look.twice == 1 ? 0 : 15;
    if (look.blend) {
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
    rc.depthAttachmentFormat = look.flat ? VK_FORMAT_UNDEFINED : DEPTH;
    VkPipelineFragmentShadingRateStateCreateInfoKHR sr{ VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR };
    sr.fragmentSize = { 1, 1 };
    sr.combinerOps[0] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR;
    sr.combinerOps[1] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
    if (look.two) rc.pNext = &sr;

    VkGraphicsPipelineCreateInfo c{ VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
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

private:
  VkShaderModule module(Code code) {
    VkShaderModuleCreateInfo c{ VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
    c.codeSize = code.size_bytes();
    c.pCode = code.data();
    VkShaderModule m;
    ok(vkCreateShaderModule(dev, &c, nullptr, &m), "shader");
    return m;
  }

  static VkPipelineShaderStageCreateInfo stage(VkShaderStageFlagBits s, VkShaderModule m, const VkSpecializationInfo& constants) {
    return { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, s, m, "main", &constants };
  }
};

}  // namespace vk
