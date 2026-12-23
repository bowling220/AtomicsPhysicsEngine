// Bulk materials of the sandbox: loose terrain and water. The game moves these with its existing terrain and water
// mechanics (grab, clump, pour). There are no cube blocks. Wood exists only as log segments (LogRecord in edit_store.h).
#pragma once

#include <cstdint>

namespace sandbox {

enum class Material : uint8_t {
  None = 0,
  Sand,
  Dirt,
  Gravel,
  StoneShard,  // coarse pieces, larger than gravel
  Water,
  Wood,        // carried as log segments; isBulk(Wood) is false
};

constexpr bool isBulk(Material m) {
  return m == Material::Sand || m == Material::Dirt || m == Material::Gravel || m == Material::StoneShard ||
         m == Material::Water;
}

inline const char* materialName(Material m) {
  switch (m) {
    case Material::Sand: return "sand";
    case Material::Dirt: return "dirt";
    case Material::Gravel: return "gravel";
    case Material::StoneShard: return "stone shard";
    case Material::Water: return "water";
    case Material::Wood: return "wood";
    default: return "none";
  }
}

}  // namespace sandbox
