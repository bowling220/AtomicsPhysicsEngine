"""Makes the pictures of the start menu out of those the game took of its world.

    AtomicsVoxelEngine.exe --beach-shot tour still        writes docs/still_<scene>_<k>.png
    python tools/menu_shots.py 30_1=Flower_meadow 9_0=Jungle ...

Writes native/menu/<number>.jpg, menu.rc and places.h, in the order given.
"""
import sys
from pathlib import Path

from PIL import Image

root = Path(__file__).resolve().parent.parent
out = root / "native" / "menu"
out.mkdir(exist_ok=True)
for old in out.glob("*.jpg"):
    old.unlink()
names = []
for i, arg in enumerate(sys.argv[1:], 1):
    shot, name = arg.split("=")
    Image.open(root / "docs" / f"still_{shot}.png").convert("RGB").save(out / f"{i}.jpg", quality=90, optimize=True)
    names.append(name.replace("_", " "))
(out / "menu.rc").write_text("".join(f'{i} 10 "{i}.jpg"\n' for i in range(1, len(names) + 1)))
(out / "places.h").write_text(
    "// written by tools/menu_shots.py: what the pictures of the start menu show\n#pragma once\n#define MENU_PLACES { "
    + ", ".join(f'"{n}"' for n in names) + " }\n")
print(sum(f.stat().st_size for f in out.glob("*.jpg")) // 1024, "KB")
