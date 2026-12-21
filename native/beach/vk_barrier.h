// What waits for what: memory barriers and the layouts of pictures.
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

namespace vk {

// short names for the stages, accesses and layouts that come up again and again
inline constexpr VkPipelineStageFlags2 ALL_STAGES = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
inline constexpr VkPipelineStageFlags2 COMPUTE = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
inline constexpr VkPipelineStageFlags2 TRANSFER = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
inline constexpr VkPipelineStageFlags2 CLEAR = VK_PIPELINE_STAGE_2_CLEAR_BIT;
inline constexpr VkPipelineStageFlags2 COLOUR_OUT = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
inline constexpr VkPipelineStageFlags2 EARLY_DEPTH = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT;
inline constexpr VkPipelineStageFlags2 LATE_DEPTH = VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;

inline constexpr VkAccessFlags2 SHADER_READ = VK_ACCESS_2_SHADER_READ_BIT;
inline constexpr VkAccessFlags2 SHADER_WRITE = VK_ACCESS_2_SHADER_WRITE_BIT;
inline constexpr VkAccessFlags2 COPY_READ = VK_ACCESS_2_TRANSFER_READ_BIT;
inline constexpr VkAccessFlags2 COPY_WRITE = VK_ACCESS_2_TRANSFER_WRITE_BIT;
inline constexpr VkAccessFlags2 COLOUR_READ = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
inline constexpr VkAccessFlags2 COLOUR_WRITE = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
inline constexpr VkAccessFlags2 DEPTH_READ = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
inline constexpr VkAccessFlags2 DEPTH_WRITE = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

inline constexpr VkImageLayout ANY = VK_IMAGE_LAYOUT_UNDEFINED;  // what was in the picture may be lost
inline constexpr VkImageLayout GENERAL = VK_IMAGE_LAYOUT_GENERAL;
inline constexpr VkImageLayout SAMPLED = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
inline constexpr VkImageLayout COLOUR_TARGET = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
inline constexpr VkImageLayout DEPTH_TARGET = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
inline constexpr VkImageLayout COPY_FROM = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
inline constexpr VkImageLayout COPY_TO = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
inline constexpr VkImageLayout SHOWN = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

// who touches memory, and how
struct Use {
  VkPipelineStageFlags2 stages;
  VkAccessFlags2 access;
};

// the same for a picture, with the layout it has meanwhile
struct ImageUse {
  VkImageLayout layout;
  VkPipelineStageFlags2 stages;
  VkAccessFlags2 access;
};

// what `before` did is done, and `after` sees it
inline void barrier(VkCommandBuffer c, Use before, Use after) {
  VkMemoryBarrier2 b{ VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 };
  b.srcStageMask = before.stages;
  b.srcAccessMask = before.access;
  b.dstStageMask = after.stages;
  b.dstAccessMask = after.access;
  VkDependencyInfo d{ VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
  d.memoryBarrierCount = 1;
  d.pMemoryBarriers = &b;
  vkCmdPipelineBarrier2(c, &d);
}

// everything a compute pass or a fill wrote is visible to whatever follows
inline void barrier(VkCommandBuffer c, Use after = { COMPUTE, SHADER_READ | SHADER_WRITE }) {
  barrier(c, { COMPUTE | CLEAR, SHADER_WRITE | COPY_WRITE }, after);
}

inline void barrier(VkCommandBuffer c, VkImage i, ImageUse before, ImageUse after,
                    VkImageAspectFlags as = VK_IMAGE_ASPECT_COLOR_BIT) {
  VkImageMemoryBarrier2 m{ VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
  m.srcStageMask = before.stages;
  m.srcAccessMask = before.access;
  m.dstStageMask = after.stages;
  m.dstAccessMask = after.access;
  m.oldLayout = before.layout;
  m.newLayout = after.layout;
  m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  m.image = i;
  m.subresourceRange = { as, 0, 1, 0, 1 };
  VkDependencyInfo d{ VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
  d.imageMemoryBarrierCount = 1;
  d.pImageMemoryBarriers = &m;
  vkCmdPipelineBarrier2(c, &d);
}

}  // namespace vk
