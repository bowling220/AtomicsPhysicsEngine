# Third-party notices

Atomics Physics Engine is free and open source. Its own code is under the MIT licence in [LICENSE](LICENSE). The parts below come from others and keep their own terms. The MIT licence does not apply to them (see also [NOTICE](NOTICE)).

## NVIDIA DLSS

- What: `nvngx_dlss.dll` in the game download, and the DLSS SDK headers and library used to build (not in this repository).
- Owner: NVIDIA Corporation.
- Terms: NVIDIA RTX SDKs licence, shipped as `NVIDIA_DLSS_LICENSE.txt` in the game download. The DLL may only be passed on as part of this game, not on its own.
- NVIDIA, DLSS and RTX are trademarks of NVIDIA Corporation. This project is not sponsored or endorsed by NVIDIA.
- Builders get the SDK themselves from https://github.com/NVIDIA/DLSS and accept NVIDIA's licence there.

## Microsoft Visual C++ runtime

- What: `msvcp140.dll`, `vcruntime140.dll` and `vcruntime140_1.dll` in the game download. `shaderc_shared.dll` needs them.
- Owner: Microsoft Corporation. Files of the Visual C++ Redistributable, distributed under the Visual Studio 2022 licence terms.

## Sound recordings

- What: wind, trees in wind, a lake's ice, fire, split wood, falling rock, thunder, crickets, birds and frogs, cut and packed into `native/sound/real.pack` and into the program.
- By: National Park Service (Yellowstone sound library and Natural Sounds gallery; recorded by NPS & MSU Acoustic Atlas/Jennifer Jerrett, NPS/Peter Comley and others). Public domain, https://www.nps.gov/yell/learn/photosmultimedia/soundlibrary.htm and https://www.nps.gov/subjects/sound/gallery.htm
- Breaking ice: "Ice breaking/shattering" by IgnasD, CC0, https://opengameart.org/content/ice-breakingshattering
- The National Park Service does not sponsor or endorse this project.

## shaderc

- What: `shaderc_shared.dll` in the game download, the compiler for shader packs. It contains glslang and SPIRV-Tools.
- Owner: Google and the authors of shaderc, glslang and SPIRV-Tools. Taken from the Vulkan SDK.
- Terms: Apache License 2.0, https://www.apache.org/licenses/LICENSE-2.0; glslang also has parts under BSD and MIT terms, https://github.com/KhronosGroup/glslang/blob/main/LICENSE.txt

## Tools used to build (not shipped)

- The Vulkan SDK by LunarG is used to compile the shaders at build time and is not shipped. The Vulkan loader (`vulkan-1.dll`) comes with the graphics driver.
