#!/usr/bin/env python3
"""Static timing contract for the release split-scroll raster."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
asm = (root / "kernel_patch/blockattackMode20/videoMode20.s").read_text()
makefile = (root / "default/Makefile").read_text()

assert "SPLIT_SCROLL ?= 1" in makefile
assert "ifeq ($(SPLIT_SCROLL),1)" in makefile
assert "VIDEO_OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(CUSTOM_VIDEO_MODE_PATH)" in makefile
assert "-DBA_STOCK_MODE3=0 -DBA_MODE3_CURSOR_SPRITES=0" in makefile
assert "VIDEO_OPTIONS = -DVIDEO_MODE=3" in makefile, "stock Mode 3 fallback must remain buildable"

start = asm.index("#if BA_EXPERIMENTAL_SPLIT_SCROLL == 0")
else_pos = asm.index("#else", start)
end = asm.index("#endif", else_pos)
release = asm[else_pos:end]
assert "WAIT ZL,1315" in release
assert "WAIT r19,239 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT" in release
assert "call render_gameplay_field_line" in release
assert "rcall ba_advance_field_scanline_fixed" in release
assert "ba_vm_p1_visible_rows_work" in release
assert "ba_vm_p2_visible_rows_work" in release
advance = release[release.index("ba_advance_field_scanline_fixed:"):]
assert "sts ba_vm_p1_visible_rows_left" not in advance
assert "sts ba_vm_p2_visible_rows_left" not in advance

print("video scanline contract: independently-scrolled custom raster is release default; Mode 3 remains fallback")
