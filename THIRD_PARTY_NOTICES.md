# Third-party notices

Atomics Physics Engine is free and open source. Its own code is under the MIT licence in [LICENSE](LICENSE). The parts below come from others and keep their own terms. The MIT licence does not apply to them (see also [NOTICE](NOTICE)).

## NVIDIA DLSS

- What: `nvngx_dlss.dll` in the game download, and the DLSS SDK headers and library used to build (not in this repository).
- Owner: NVIDIA Corporation.
- Terms: NVIDIA RTX SDKs licence, shipped as `NVIDIA_DLSS_LICENSE.txt` in the game download. The DLL may only be passed on as part of this game, not on its own.
- NVIDIA, DLSS and RTX are trademarks of NVIDIA Corporation. This project is not sponsored or endorsed by NVIDIA.
- Builders get the SDK themselves from https://github.com/NVIDIA/DLSS and accept NVIDIA's licence there.

## Small plants (`assets/beach/plants.bin`, in the game download)

- Plants from Geo-Scatter, under Geo-Scatter's own licence.

## Tools used to make assets (not shipped)

- Blender, used through the scripts in `tools/` to bake models. Blender is under the GNU GPL; the baked files it produced are not covered by the GPL.
- The Vulkan SDK by LunarG is used to compile the shaders at build time and is not shipped. The Vulkan loader (`vulkan-1.dll`) comes with the graphics driver.
