// Memory, buffers that shaders reach by address, and images.
#pragma once
#include "vk_device.h"
#include <unordered_map>

namespace vk {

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

// the first `bytes` of a buffer into another one
inline void copy(VkCommandBuffer c, const Buffer& from, const Buffer& to, VkDeviceSize bytes) {
  const VkBufferCopy k{ 0, 0, bytes };
  vkCmdCopyBuffer(c, from.b, to.b, 1, &k);
}

inline void copy(VkCommandBuffer c, const Buffer& from, const Buffer& to) { copy(c, from, to, from.size); }

inline void clear(VkCommandBuffer c, const Buffer& b) { vkCmdFillBuffer(c, b.b, 0, VK_WHOLE_SIZE, 0); }

struct Memory : Device {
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
    // AMD's two kinds for debugging need a feature that is not asked for
    const VkMemoryPropertyFlags debugging = VK_MEMORY_PROPERTY_DEVICE_COHERENT_BIT_AMD |
                                            VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD;
    for (uint32_t i = 0; i < memp.memoryTypeCount; i++) {
      const VkMemoryPropertyFlags is = memp.memoryTypes[i].propertyFlags;
      if (!(r.memoryTypeBits >> i & 1) || (is & want) != want || (is & debugging)) continue;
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
    VkBufferCreateInfo c{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    c.size = bytes;
    c.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    // both queues use every buffer
    const uint32_t fam[2] = { family, simFamily };
    if (canAsync && simFamily != family) {
      c.sharingMode = VK_SHARING_MODE_CONCURRENT;
      c.queueFamilyIndexCount = 2;
      c.pQueueFamilyIndices = fam;
    }
    Buffer b = make(c, onGpu ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT : MAPPED, true);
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
    VkBufferCreateInfo c{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    c.size = bytes;
    c.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    Buffer b = make(c, MAPPED | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, false);
    vkMapMemory(dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.map);
    return b;
  }

  void destroy(Buffer& b) {
    vkDestroyBuffer(dev, b.b, nullptr);
    release(b.m);
    b = {};
  }

  Image picture(VkFormat f, VkExtent2D extent, VkImageUsageFlags use, VkImageAspectFlags as) {
    Image t;
    VkImageCreateInfo c{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
    c.imageType = VK_IMAGE_TYPE_2D;
    c.format = f;
    c.extent = { extent.width, extent.height, 1 };
    c.mipLevels = c.arrayLayers = 1;
    c.samples = VK_SAMPLE_COUNT_1_BIT;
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

private:
  static constexpr VkMemoryPropertyFlags MAPPED = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  Buffer make(const VkBufferCreateInfo& c, VkMemoryPropertyFlags where, bool address) {
    Buffer b;
    b.size = c.size;
    ok(vkCreateBuffer(dev, &c, nullptr, &b.b), "vkCreateBuffer");
    VkMemoryRequirements r;
    vkGetBufferMemoryRequirements(dev, b.b, &r);
    b.m = allocate(r, where, address);
    vkBindBufferMemory(dev, b.b, b.m, 0);
    return b;
  }
};

}  // namespace vk
