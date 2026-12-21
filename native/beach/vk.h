// The Vulkan 1.3 core. This file is the way in; each layer builds on the one before:
//   vk_barrier.h    what waits for what, and which layout a picture is in
//   vk_device.h     window surface, card, queues, device
//   vk_memory.h     memory, buffers reached by address, images
//   vk_pipelines.h  push constants, shaders, the file that keeps what the driver made of them
//   vk_pictures.h   swapchain, the pictures of a frame, how large the scene is drawn
//   vk_frame.h      vk::Context: all of it, the frame loop and its timings
// Shaders get one push-constant pointer and follow it to everything else. The only descriptors are the pictures of upscale.comp.
#pragma once
#include "vk_frame.h"
