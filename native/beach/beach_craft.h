// The pictures of the crafting screen: made by the card (icon.glsl, board.comp) and kept, for they do not change. Included by
// beach.h.
#pragma once

inline void Beach::bakeCrafting(VkCommandBuffer c) {
  Crafting& o = crafting;
  const bool things_ = o.made < (int)o.things.size() && o.made < Crafting::MANY, board = o.fresh && boardC;
  if (!CAVE.b || !things_ && !board) return;
  char* const ask = (char*)UIV[slot()].map + UIMAX * 32;
  const VkDeviceAddress g = globalsV[slot()].at;
  vk::barrier(c, { vk::ALL_STAGES, vk::SHADER_READ }, { vk::COMPUTE, vk::SHADER_WRITE });
  vk->passing(c, "pictures for crafting");
  if (things_) {
    memcpy(ask, o.things.data(), std::min<size_t>(o.things.size(), Crafting::MANY) * 64);
    // while you play a stripe a frame, nobody notices that; while you look at the empty places a whole one
    for (int k = 0; k < (o.hurry ? Crafting::STRIPES : 1) && o.made < (int)o.things.size() && o.made < Crafting::MANY; k++) {
      const VkPipeline p = iconC[std::clamp(int(o.things[o.made][0]) / 100, 0, 3)];
      if (!p) break;  // the driver is still at it
      const uint32_t n = (uint32_t)o.made;
      dispatch(c, p, { g, 0, (uint32_t)o.stripe, n, 0, n, 0, 0 }, 32, 4, 1);
      if (++o.stripe < Crafting::STRIPES) continue;
      vk::barrier(c);
      dispatch(c, p, { g, 0, 0, n, 1, n, 0, 0 }, 16, 16, 1);
      o.stripe = 0;
      o.made++;
    }
  }
  if (board) {
    const uint32_t n = std::min<uint32_t>((uint32_t)o.parts.size() / 12, Crafting::PARTS);
    memcpy(ask + 1024 * 16, o.parts.data(), n * 48);
    for (int y = 0; y < o.high; y += 256)
      dispatch(c, boardC, { g, 0, (uint32_t)o.wide, (uint32_t)o.high, (uint32_t)y, n, o.scale, 0 }, (o.wide + 7) / 8, 32, 1);
    o.fresh = false;
  }
  vk->passed(c);
  vk::barrier(c);
}
