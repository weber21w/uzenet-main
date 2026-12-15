#!/usr/bin/env python3
"""Validate Pass 16's cached 16-bit sprite-mask row walker.

The AVR fast path fetches two mask bytes once per 16-pixel rabbit row and then
walks the bits in display-X order.  Check that this produces exactly the same
opaque spans as the original per-pixel mask lookup for every generated rabbit
frame, row, horizontal orientation, and horizontal clipping window.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
INC = ROOT / "data" / "mode18_sprites.inc"
MAKE = ROOT / "default" / "Makefile"
SRC = ROOT / "rcproam_spivram_mode.c"

text = INC.read_text(encoding="utf-8")
m = re.search(r"const unsigned char jnb_m18_player_masks\[[^]]*\] PROGMEM = \{(.*?)\};", text, re.S)
if not m:
    raise SystemExit("PASS16: missing jnb_m18_player_masks")
mask_bytes = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
if len(mask_bytes) != 9 * 16 * 2:
    raise SystemExit(f"PASS16: expected 288 shared mask bytes, found {len(mask_bytes)}")


def opaque(mask: int, display_x: int, flip: bool) -> bool:
    source_x = 15 - display_x if flip else display_x
    return bool(mask & (0x8000 >> source_x))


def reference_spans(mask: int, lo: int, hi: int, flip: bool):
    out = []
    x = lo
    while x <= hi:
        while x <= hi and not opaque(mask, x, flip):
            x += 1
        if x > hi:
            break
        first = x
        while x <= hi and opaque(mask, x, flip):
            x += 1
        out.append((first, x - first))
    return out


def fast_spans(mask: int, lo: int, hi: int, flip: bool):
    out = []
    x = lo
    if mask == 0:
        return out
    if flip:
        bit = 1
        for _ in range(x):
            bit = (bit << 1) & 0xFFFF
    else:
        bit = 0x8000
        for _ in range(x):
            bit >>= 1
    while x <= hi:
        while x <= hi and not (mask & bit):
            x += 1
            bit = ((bit << 1) & 0xFFFF) if flip else (bit >> 1)
        if x > hi:
            break
        first = x
        while x <= hi and (mask & bit):
            x += 1
            bit = ((bit << 1) & 0xFFFF) if flip else (bit >> 1)
        out.append((first, x - first))
    return out

checks = 0
for frame in range(9):
    for y in range(16):
        off = (frame * 16 + y) * 2
        mask = (mask_bytes[off] << 8) | mask_bytes[off + 1]
        for flip in (False, True):
            for lo in range(16):
                for hi in range(lo, 16):
                    a = reference_spans(mask, lo, hi, flip)
                    b = fast_spans(mask, lo, hi, flip)
                    if a != b:
                        raise SystemExit(
                            f"PASS16 span mismatch frame={frame} row={y} flip={flip} "
                            f"clip={lo}..{hi}: {a} != {b}"
                        )
                    checks += 1

mk = MAKE.read_text(encoding="utf-8")
src = SRC.read_text(encoding="utf-8")
if "M18_MASK16_ROW_CACHE ?= 1" not in mk:
    raise SystemExit("PASS16: Makefile does not enable M18_MASK16_ROW_CACHE")
if "#if M18_MASK16_ROW_CACHE" not in src:
    raise SystemExit("PASS16: cached mask-row source path missing")
if "RCPROAM_VM_PGM_READ8(ma+1u)" not in src:
    raise SystemExit("PASS16: expected two-byte row fetch missing")

print("Mode 18 Pass 16 mask-row fast path: PASS")
print(f"  verified {checks} frame/row/flip/clip span cases")
print("  hot path: 2 PROGMEM mask-byte reads per 16-pixel rabbit row")
