"""Puts the scenes that "--beach-shot tour" filmed together into one film.

    python tools/tour_join.py [folder]        (recordings/tour, or recordings/tour_draft)

Writes <folder>.mp4 without touching the pictures again, and <folder>_1080.mp4, a smaller one to send around. Needs ffmpeg on the path.
"""
import pathlib
import subprocess
import sys

folder = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).parent.parent / "recordings" / "tour").resolve()
scenes = sorted(folder.glob("[0-9][0-9].mp4"))
if not scenes:
    sys.exit(f"no scenes in {folder}")
names = folder / "list.txt"
names.write_text("".join(f"file '{s.as_posix()}'\n" for s in scenes), encoding="utf8")
whole, small = folder.with_suffix(".mp4"), folder.with_name(folder.name + "_1080.mp4")
run = ["ffmpeg", "-v", "error", "-y"]
# the sound is made anew so that no gaps are left where two scenes meet
subprocess.run(run + ["-f", "concat", "-safe", "0", "-i", str(names), "-c:v", "copy", "-c:a", "aac", "-b:a", "256k", "-af", "aresample=async=1", "-movflags", "+faststart", str(whole)], check=True)
subprocess.run(run + ["-hwaccel", "cuda", "-hwaccel_output_format", "cuda", "-i", str(whole), "-vf", "scale_cuda=-2:'min(1080,ih)':format=yuv420p:interp_algo=lanczos", "-c:v", "h264_nvenc", "-preset", "p4", "-rc", "vbr", "-cq", "25", "-b:v", "0", "-maxrate", "16M", "-bufsize", "32M", "-c:a", "copy", "-movflags", "+faststart", str(small)], check=True)
for film in (whole, small):
    print(film, f"{film.stat().st_size / 1e6:.0f} MB", subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_name,width,height,r_frame_rate,duration", "-of", "compact=p=0:nk=1", str(film)], capture_output=True, text=True).stdout.split())
