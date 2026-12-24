"""Makes native/sound/real.pack, the recorded sounds of the game, out of the files listed on sounds/get.html.

    python tools/pack_sounds.py [folder ...]

Looks in the folders given, else in sounds/ and in your Downloads folder, for files with the number of a recording in their name
(0266, s0266) or with the name of its page. What is missing is left out: the game then makes that sound by itself.
Needs ffmpeg and numpy.
"""
import re, struct, subprocess, sys, tempfile
from pathlib import Path
import numpy as np

RATE, HERE = 44100, Path(__file__).resolve().parent.parent
# the same order as Group in native/beach/real.h
GROUPS = """SEA SHORE WIND LEAVES RAIN FIRE FOREST SEABIRDS CRICKETS FROGS CICADAS STREAM UNDER DIG
THUNDER BIRD OWL SPLASH PLOP BLAST BLASTFAR ROCK ICE AXE CREAK
STEP_GRASS STEP_GRAVEL STEP_SNOW STEP_WOOD STEP_WET STEP_EARTH LAKE""".split()
# number: page, group, how, seconds. bed: goes round. whole: one sound. cut: many sounds in one file, up to so many seconds each
WHAT = {
    266: ("sea-waves", "SEA", "bed", 40), 1445: ("small-waves-rocks-and-beach", "SHORE", "bed", 30),
    595: ("wind", "WIND", "bed", 40), 659: ("wind-in-a-tree", "LEAVES", "bed", 30),
    1019: ("summer-rain-on-terrace", "RAIN", "bed", 24), 2855: ("fireplace-3", "FIRE", "bed", 30),
    100: ("forest", "FOREST", "bed", 40), 267: ("sea-waves-and-seagulls", "SEABIRDS", "bed", 45),
    1020: ("field-cricket", "CRICKETS", "bed", 20), 997: ("frogs-1", "FROGS", "bed", 30),
    2397: ("cicada-1-long", "CICADAS", "bed", 24), 2754: ("mountain-stream-1", "STREAM", "bed", 24),
    3430: ("underwater", "UNDER", "bed", 24), 1305: ("dig-with-a-shovel", "DIG", "bed", 24),
    2718: ("thunder", "THUNDER", "whole", 23), 3113: ("thunder-2", "THUNDER", "whole", 8),
    3474: ("common-blackbird-2", "BIRD", "whole", 5), 1763: ("tawny-owl-1", "OWL", "whole", 9),
    1519: ("splash-big-1", "SPLASH", "whole", 4), 1529: ("splash-small-1", "PLOP", "whole", 3),
    1807: ("explosion-1", "BLAST", "whole", 3), 1808: ("explosion-2", "BLAST", "whole", 3),
    1023: ("explosion-far-away", "BLASTFAR", "whole", 6), 1022: ("fall-of-stone", "ROCK", "cut", 1.2),
    2205: ("cracking-ice-1", "ICE", "whole", 3), 2206: ("cracking-ice-2", "ICE", "whole", 3),
    536: ("ax-on-wood", "AXE", "cut", 0.7), 1051: ("wind-and-tree-squeaks", "CREAK", "cut", 2.0),
    1253: ("steps-in-the-grass-slow", "STEP_GRASS", "cut", 0.6), 510: ("steps-on-gravels", "STEP_GRAVEL", "cut", 0.5),
    3363: ("steps-in-the-snow-3", "STEP_SNOW", "cut", 0.5), 1515: ("steps-on-a-wooden-floor-1", "STEP_WOOD", "cut", 0.45),
    495: ("steps-in-the-mud", "STEP_WET", "cut", 0.6), 1837: ("jumping-on-dirt-road-1", "STEP_EARTH", "cut", 0.5),
}
# file name: group, how, seconds. National Park Service (public domain) and IgnasD (CC0). One is left out when a number above fills its group
NAMED = {
    "yell-YELLCabinSoundsWind20160912T032": ("WIND", "bed", 40),
    "yell-040201LowerGeyserBasinWindInTreesBinaural01011": ("LEAVES", "bed", 30),
    "yell-YellowstoneLakeSings": ("LAKE", "cut", 5), "IceShatters": ("ICE", "whole", 3),
    "yell-YELLPealeCabinWoodstove20160914T15ms": ("FIRE", "bed", 30), "yell-YELLSplitLogs20160913T002": ("AXE", "cut", 0.7),
    "nri-RockslideYOSE": ("ROCK", "cut", 1.2), "nri-Thunder": ("THUNDER", "whole", 23), "nri-Cricket": ("CRICKETS", "bed", 24),
    "yell-YELLDawnChorus": ("FOREST", "bed", 26), "yell-ChorusFrogs": ("FROGS", "bed", 30),
}
MOST = 10  # pieces cut out of one file


def find(folders):
    found = {}
    files = [f for d in folders if d.is_dir() for f in d.iterdir()
             if f.suffix.lower() in (".ogg", ".mp3", ".wav", ".aiff", ".flac")]
    for f in sorted(files, key=lambda f: f.suffix.lower() != ".wav"):
        name = re.sub(r"\s*\(\d+\)$", "", f.stem.lower())
        n = re.search(r"(?:^|[^0-9])(\d{4})(?:[^0-9]|$)", name)
        key = int(n[1]) if n and int(n[1]) in WHAT else None
        if key is None:
            slug = re.sub(r"[^a-z0-9]+", "-", name).strip("-")
            key = next((k for k, w in WHAT.items() if w[0] == slug), None)
        if key is not None:
            found.setdefault(key, f)
    return found


def named(folders, taken):
    files = sorted(f for d in folders if d.is_dir() for f in d.iterdir() if f.suffix.lower() in (".mp3", ".ogg", ".wav"))
    return [(f, *w) for n, w in NAMED.items() if w[0] not in taken for f in files if f.stem.split("_Ledas")[0] == n]


def read(f, low=20):
    """low: what is deeper is the microphone shaken by the wind"""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(f), "-af", f"highpass=f={low}", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-"],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).copy()


def loudness(x, win):
    e = np.convolve((x ** 2).mean(1), np.ones(win) / win, "same")
    return np.sqrt(np.maximum(e, 1e-12))


def fade(x, a, b):
    a, b = min(int(a * RATE), len(x)), min(int(b * RATE), len(x))
    x[:a] *= np.linspace(0, 1, a)[:, None]
    if b:
        x[-b:] *= np.linspace(1, 0, b)[:, None]
    return x


def bed(x, sec):
    """The steadiest stretch, its end blended into its beginning."""
    over, n = int(1.5 * RATE), min(int(sec * RATE), len(x) - int(1.6 * RATE))
    if n < over * 2:
        n, over = int(len(x) * 0.8), int(len(x) * 0.1)
    hop, l = RATE // 2, loudness(x, 4410)[:: RATE // 20]
    best = min(range(0, max(1, len(x) - n - over), hop),
               key=lambda s: np.log(l[s * 20 // RATE:(s + n) * 20 // RATE]).std())
    y, tail = x[best:best + n].copy(), x[best + n:best + n + over]
    k = np.linspace(0, np.pi / 2, len(tail))[:, None]
    y[:len(tail)] = y[:len(tail)] * np.sin(k) + tail * np.cos(k)
    y *= 0.10 / np.sqrt((y ** 2).mean())
    return [np.tanh(y * 1.2) / 1.2 if np.abs(y).max() > 0.95 else y]


def whole(x, sec):
    l = loudness(x, 441)
    a = max(0, int(np.argmax(l > l.max() * 0.03)) - 300)
    y = x[a:a + int(sec * RATE)]
    end = len(y) - int(np.argmax(loudness(y, 441)[::-1] > l.max() * 0.006))
    y = fade(y[:max(end, RATE // 10)].copy(), 0.002, min(0.3, end / RATE * 0.3))
    return [y * 0.9 / np.abs(y).max()]


def cut(x, sec):
    """The loudest separate sounds of a file."""
    l, n = loudness(x, 882), int(sec * RATE)
    left, out = l.copy(), []
    while len(out) < MOST:
        p = int(np.argmax(left))
        if left[p] < l.max() * 0.30:
            break
        a = p
        while a > max(0, p - n // 2) and l[a] > left[p] * 0.12:
            a -= 1
        y = fade(x[a:a + n].copy(), 0.003, sec * 0.35)
        if len(y) > n // 2:
            out.append(y * 0.85 / np.abs(y).max())
        left[max(0, a - n // 3):a + n] = 0
    return out


def pack(y, tmp):
    """As ADPCM: channels, frames, bytes in a block, the blocks."""
    both = np.abs(y[:, 0] - y[:, 1]).max() > 0.02
    pcm = (np.clip(y if both else y[:, :1], -1, 1) * 32767).astype("<i2")
    w = Path(tmp) / "a.wav"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", str(pcm.shape[1]), "-i", "-",
                    "-c:a", "adpcm_ima_wav", str(w)], input=pcm.tobytes(), check=True)
    b, at, align, data = w.read_bytes(), 12, 0, b""
    while at + 8 <= len(b):
        n = struct.unpack("<I", b[at + 4:at + 8])[0]
        if b[at:at + 4] == b"fmt ":
            align = struct.unpack("<H", b[at + 20:at + 22])[0]
        if b[at:at + 4] == b"data":
            data = b[at + 8:at + 8 + n]
        at += 8 + n + (n & 1)
    ch = pcm.shape[1]
    per = (align - 4 * ch) * 2 // ch + 1
    return ch, min(len(pcm), len(data) // align * per), align, data


def main():
    folders = [Path(a) for a in sys.argv[1:]] or [HERE / "sounds", Path.home() / "Downloads"]
    found, clips = find(folders), []
    with tempfile.TemporaryDirectory() as tmp:
        for k, (page, group, how, sec) in WHAT.items():
            if k not in found:
                print(f"missing  {k:04d} {page} ({group})")
                continue
            parts = {"bed": bed, "whole": whole, "cut": cut}[how](read(found[k]), sec)
            print(f"{group:11s} {found[k].name}: {len(parts)} of {sum(map(len, parts)) / RATE:.1f} s")
            clips += [(GROUPS.index(group),) + pack(y, tmp) for y in parts]
        for f, group, how, sec in named(folders, {WHAT[k][1] for k in found}):
            parts = {"bed": bed, "whole": whole, "cut": cut}[how](read(f, 70 if group in ("WIND", "LEAVES") else 20), sec)
            print(f"{group:11s} {f.name}: {len(parts)} of {sum(map(len, parts)) / RATE:.1f} s")
            clips += [(GROUPS.index(group),) + pack(y, tmp) for y in parts]
    at, head, body = 8 + 24 * len(clips), b"AVSP" + struct.pack("<I", len(clips)), b""
    for g, ch, frames, align, data in clips:
        head += struct.pack("<6I", g, ch, frames, align, at + len(body), len(data))
        body += data
    out = HERE / "native/sound/real.pack"
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(head + body)
    print(f"{len(found)} of {len(WHAT)} recordings, {len(clips)} sounds, {out.stat().st_size / 1e6:.1f} MB: {out}")


if __name__ == "__main__":
    main()
