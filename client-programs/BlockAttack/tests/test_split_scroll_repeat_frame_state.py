#!/usr/bin/env python3
"""A late main loop must not leave the next split raster with exhausted row state."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
asm = (root / "kernel_patch/blockattackMode20/videoMode20.s").read_text()
main = (root / "main.c").read_text()

start = asm.index("#if BA_EXPERIMENTAL_SPLIT_SCROLL == 0")
else_pos = asm.index("#else", start)
end = asm.index("#endif", else_pos)
release = asm[else_pos:end]
advance = release[release.index("ba_advance_field_scanline_fixed:"):]

# Each physical frame snapshots immutable C-prepared counts into private bytes.
assert "lds r19,ba_vm_p1_visible_rows_left\n\tsts ba_vm_p1_visible_rows_work,r19" in release
assert "lds r19,ba_vm_p2_visible_rows_left\n\tsts ba_vm_p2_visible_rows_work,r19" in release

# Scanout may consume only its work copies; the prepared values survive a frame.
assert "sts ba_vm_p1_visible_rows_left" not in advance
assert "sts ba_vm_p2_visible_rows_left" not in advance
assert "sts ba_vm_p1_visible_rows_work" in advance
assert "sts ba_vm_p2_visible_rows_work" in advance

# Publish source state before particle/field/UI work, not at the tail of the loop.
prepare = main.index("BA_VideoPrepareFrame();", main.index("BA_VideoSetScrollFromPixels"))
rebuild = main.index("BA_VideoRebuildFields(&ba_vs);", prepare)
assert prepare < rebuild

print("split-scroll repeat-frame state: prepared source survives missed/late frontend frame")
