"""Compare generated platforms against an independently emulated 7800 frame.

Run capture_7800_reference.py first. This checks initial platform rectangles;
moving sprites must not overlap the platforms in the selected capture.
"""
import argparse, json
from pathlib import Path
from PIL import Image
from joust_rom_graphics import build_scenery, NTSC, atari_color

p = argparse.ArgumentParser()
p.add_argument('capture', type=Path)
p.add_argument('--report', type=Path)
args = p.parse_args()
image = Image.open(args.capture).convert('RGB')
_, rectangles, _, _, scene = build_scenery()
converted = {}
checked = errors = 0
for left, top, columns, rows, _ in rectangles:
    for y in range(top * 8, (top + rows) * 8):
        for x in range(left * 8, (left + columns) * 8):
            rgb = image.getpixel((x * 4, (y + 16) * 2))
            if rgb not in converted:
                code = min(range(256), key=lambda c: sum((a-b)**2 for a,b in zip(rgb, NTSC[c])))
                converted[rgb] = atari_color(code)
            errors += converted[rgb] != (scene[y][x] or 0)
            checked += 1
report = dict(capture=str(args.capture), checked_pixels=checked, mismatches=errors)
if args.report:
    args.report.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report))
raise SystemExit(bool(errors))
