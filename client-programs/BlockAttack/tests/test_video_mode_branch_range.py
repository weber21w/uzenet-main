#!/usr/bin/env python3
"""Static regression for AVR short-branch failure in release split raster."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
asm = (root / "kernel_patch/blockattackMode20/videoMode20.s").read_text()

start = asm.index("#if BA_EXPERIMENTAL_SPLIT_SCROLL == 0")
else_pos = asm.index("#else", start)
end = asm.index("#endif", else_pos)
release = asm[else_pos:end]

# The release path needs nearby trampolines for its far normal-frame dispatch;
# keep this guard because AVR conditional branches have limited range.
assert "breq ba_normal_full_frame\n" not in release
assert "breq ba_normal_full_frame_trampoline" in release
assert "ba_normal_full_frame_trampoline:\n\trjmp ba_normal_full_frame" in release
assert "rjmp ba_gameplay_dispatch_done" in release
assert "WAIT ZL,1315" in release

block = release.split("ldi r19,255", 1)[1].split("ba_gameplay_dispatch_done:", 1)[0]
assert block.count("breq ba_normal_full_frame_trampoline") == 2

print("video-mode release range-safe dispatch regression passed")
