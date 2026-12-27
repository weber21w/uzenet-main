#!/usr/bin/env python3
from pathlib import Path
import argparse

p = argparse.ArgumentParser()
p.add_argument("path")
p.add_argument("--intro-bytes", type=int, required=True)
p.add_argument("--title-bytes", type=int, required=True)
p.add_argument("--play0-bytes", type=int, required=True)
p.add_argument("--play1-bytes", type=int, required=True)
p.add_argument("--score-bytes", type=int, required=True)
p.add_argument("--menu-click-bytes", type=int, required=True)
p.add_argument("--menu-blip-bytes", type=int, required=True)
a = p.parse_args()

path = Path(a.path)
data = path.read_bytes()
if len(data) < 512:
    raise SystemExit("ERROR: EX DAT is smaller than its directory sector")

names = ["intro", "title", "play0", "play1", "score", "menu-click", "menu-blip", "end"]
starts = [int.from_bytes(data[i*4:i*4+4], "little") for i in range(len(names))]
if any(x > 0xffff for x in starts):
    raise SystemExit(f"ERROR: EX DAT directory uses unsupported >16-bit sector offset: {starts}")
if starts[0] == 0 or any(starts[i] >= starts[i+1] for i in range(len(starts)-1)):
    raise SystemExit(f"ERROR: invalid EX DAT directory offsets: {starts}")

needs = [
    a.intro_bytes, a.title_bytes, a.play0_bytes, a.play1_bytes,
    a.score_bytes, a.menu_click_bytes, a.menu_blip_bytes,
]
for i, need in enumerate(needs):
    capacity = (starts[i+1] - starts[i]) * 512
    if capacity < need:
        raise SystemExit(
            f"ERROR: EX DAT resource {names[i]} has {capacity} bytes but needs {need}")

if starts[-1] * 512 >= len(data):
    raise SystemExit(
        f"ERROR: EX DAT end-marker resource starts outside file: sector {starts[-1]}, size {len(data)}")

print("Astrostack EX DAT validation passed:")
print("- resource sectors: " + ", ".join(f"{n}={s}" for n, s in zip(names, starts)))
print(f"- file size: {len(data)} bytes ({(len(data)+511)//512} sectors)")
