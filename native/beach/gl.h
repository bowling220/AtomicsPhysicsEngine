// The game speaks Vulkan. With opengl::on, gl.cpp answers in its place, with OpenGL 4.6.
#pragma once
#include <windows.h>
#include <string>
#include "dx12.h"

namespace opengl {
extern bool on;  // to be set before the first Vulkan call of the program, and not changed after it

// where in Globals the addresses of what the processor writes or reads stand
struct Places {
  size_t planet, ui, state, gear, out, in;
};

extern Places at;

FARPROC function(const char* vulkanName);  // called by the hook in dx12.cpp; nullptr: there is none
std::string why();  // after the card has given up: what OpenGL knows about it
}  // namespace opengl

// nobody stands between the game and Vulkan
inline bool realVulkan() { return !dx12::on && !opengl::on; }
