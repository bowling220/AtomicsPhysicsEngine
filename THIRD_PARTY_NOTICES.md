# Third-party notices

Atomics Physics Engine is free and open source. Its own code is under the MIT licence in [LICENSE](LICENSE). The parts below come from others and keep their own terms. The MIT licence does not apply to them (see also [NOTICE](NOTICE)).

## NVIDIA DLSS

- What: `nvngx_dlss.dll` in the game download, and the DLSS SDK headers and library used to build (not in this repository).
- Owner: NVIDIA Corporation.
- Terms: NVIDIA RTX SDKs licence, shipped as `NVIDIA_DLSS_LICENSE.txt` in the game download. The DLL may only be passed on as part of this game, not on its own.
- NVIDIA, DLSS and RTX are trademarks of NVIDIA Corporation. This project is not sponsored or endorsed by NVIDIA.
- Builders get the SDK themselves from https://github.com/NVIDIA/DLSS and accept NVIDIA's licence there.

## Trees and plants (`assets/beach/trees.bin`, in the game download)

- Trees from [Poly Haven](https://polyhaven.com), under CC0 1.0 (public domain). No attribution is required; it is given here with thanks.
- Plants from Geo-Scatter, under Geo-Scatter's own licence.
- Two leaf-card trees from the author's earlier projects.

## Models made with Meshy

- Bucket, cup, stick and crate (`assets/beach/*.prop`) were generated with [Meshy](https://www.meshy.ai). Where Meshy's terms require it, they are credited here as "Model generated with Meshy AI (meshy.ai)", under CC BY 4.0.

## Sounds (`assets/sound`)

- Splash and moving water recordings from "40 CC0 water / splash / slime SFX" by rubberduck on [OpenGameArt](https://opengameart.org/content/40-cc0-water-splash-slime-sfx), under CC0 1.0 (public domain). No attribution is required; it is given here with thanks. The files were trimmed, levelled and the loops made seamless for this game.
- The sea, foam, steps and knocks are made by the engine's own code in `native/beach/sound.h`.

## Trademarks

- The drink can model shows the Monster Energy brand. Monster Energy is a trademark of Monster Energy Company. This project is not affiliated with, sponsored or endorsed by Monster Energy Company.

## Tools used to make assets (not shipped)

- Blender, used through the scripts in `tools/` to bake models. Blender is under the GNU GPL; the baked files it produced are not covered by the GPL.
- The Vulkan SDK by LunarG is used to compile the shaders at build time and is not shipped. The Vulkan loader (`vulkan-1.dll`) comes with the graphics driver.
