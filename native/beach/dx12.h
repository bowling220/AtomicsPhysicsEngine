// The game speaks Vulkan. With dx12::on, dx12.cpp answers in its place, with DirectX 12.
#pragma once
#include <cstdint>
#include <string>

namespace dx12 {
extern bool on;  // to be set before the first Vulkan call of the program, and not changed after it

// which SPIR-V is which shader (made by tools/dx12/translate.py); ends with an empty one
struct Name {
  const uint32_t* code;
  const char* name;
};

extern const Name* names;
extern size_t planetAt;  // where in Globals the address of the planet's numbers stands

std::string why();  // after the card has given up: what Windows knows about it
}  // namespace dx12
