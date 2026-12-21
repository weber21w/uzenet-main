#!/usr/bin/env python3
"""Create Catacombs' Mode 23 build copy from the installed Uzebox kernel.

The stock mode always emits all 128 physical scanlines. Catacombs uses the
kernel's render_lines_count at runtime so ENTERING LEVEL can render only the
upper 32 logical rows (64 physical scanlines) while PVS is generated.
"""
from pathlib import Path
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: make_mode23_dynamic.py INPUT_VIDEO_MODE23.S OUTPUT.S")

source = Path(sys.argv[1])
out = Path(sys.argv[2])
text = source.read_text()

old = "\tldi r23,VM23_VISIBLE_LINES\t; total scanlines to emit"
new = "\tlds r23,render_lines_count\t; runtime scanline count"
if old not in text:
    # Accept whitespace/comment spelling used by nearby kernel revisions.
    old = "\tldi r23,VM23_VISIBLE_LINES      ; total scanlines to emit"
if text.count(old) != 1:
    raise SystemExit("unsupported kernel videoMode23.s: scanline-count marker not found exactly once")
text = text.replace(old, new, 1)

# The generated source is included from the game's default/ directory, so make
# the stock Mode 23 graphics include explicit instead of source-directory local.
gfx = '#include "gfx.inc"'
if text.count(gfx) != 1:
    raise SystemExit("unsupported kernel videoMode23.s: gfx include marker not found exactly once")
text = text.replace(gfx, '#include "videoMode23/gfx.inc"', 1)

out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(text)
