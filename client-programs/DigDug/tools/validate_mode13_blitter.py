#!/usr/bin/env python3
"""Validate the Popeye Mode 13 packed assembly blitter contract.

The AVR routine is structurally assembled with Clang when available.  A host
model of its full-tile, pair-aligned and general paths is exhaustively compared
with a simple pixel reference for every fragment offset and flip combination.
"""
from __future__ import annotations

import argparse
import random
import shutil
import subprocess
import tempfile
from pathlib import Path

TRANSPARENT = 15

SEQUENCE = [
0x0,0x0,0x1,0x1,0x2,0x2,0x3,0x3,0x4,0x4,0x5,0x5,0x6,0x6,0x7,0x7,
0x8,0x8,0x9,0x9,0xA,0xA,0xB,0xB,0xC,0xC,0xD,0xD,0xE,0xE,0x1,0x3,
0x5,0x7,0x9,0xB,0xD,0x2,0x4,0x6,0x8,0xA,0xC,0xE,0x2,0x5,0x8,0xB,
0xE,0x3,0x6,0x9,0xC,0x1,0x4,0x7,0xA,0xD,0x1,0x5,0x9,0xD,0x3,0x7,
0xB,0x2,0x6,0xA,0xE,0x4,0x8,0xC,0x2,0x7,0xC,0x3,0x8,0xD,0x4,0x9,
0xE,0x5,0xA,0x1,0x6,0xB,0x1,0x7,0xD,0x5,0xB,0x3,0x9,0x2,0x8,0xE,
0x6,0xC,0x4,0xA,0x2,0x9,0x1,0x8,0x3,0xA,0x4,0xB,0x5,0xC,0x6,0xD,
0x7,0xE,0x7,0x1,0x9,0x3,0xB,0x4,0xC,0x5,0xD,0x6,0xE,0x8,0x2,0xA,
0x3,0xC,0x7,0x2,0xB,0x6,0x1,0xA,0x5,0xE,0x9,0x4,0xD,0x8,0x1,0xB,
0x7,0x3,0xD,0x9,0x5,0x2,0xC,0x8,0x4,0xE,0xA,0x6,0x2,0xD,0xA,0x7,
0x4,0x1,0xC,0x9,0x6,0x3,0xE,0xB,0x8,0x5,0x1,0xD,0xB,0x9,0x7,0x5,
0x3,0x2,0xE,0xC,0xA,0x8,0x6,0x4,0x2,0x1,0xE,0xD,0xC,0xB,0xA,0x9,
0x8,0x7,0x6,0x5,0x4,0x3,0x1,0x0,0x2,0x0,0x3,0x0,0x4,0x0,0x5,0x0,
0x6,0x0,0x7,0x0,0x8,0x0,0x9,0x0,0xA,0x0,0xB,0x0,0xC,0x0,0xD,0x0,
0xE,0x0,
]
STD_TO_EXT = {(SEQUENCE[i] | (SEQUENCE[i + 1] << 4)): i
              for i in range(len(SEQUENCE) - 1)}
assert len(STD_TO_EXT) == 225
EXT_TO_STD = {value: key for key, value in STD_TO_EXT.items()}


def src_pixel(src: bytes, x: int, y: int) -> int:
    pair = src[y * 4 + x // 2]
    return (pair >> 4) if x & 1 else (pair & 15)


def dst_decode(dst: bytearray, x: int, y: int) -> int:
    pair = EXT_TO_STD[dst[y * 4 + x // 2]]
    return (pair >> 4) if x & 1 else (pair & 15)


def dst_set(dst: bytearray, x: int, y: int, value: int) -> None:
    offset = y * 4 + x // 2
    pair = EXT_TO_STD[dst[offset]]
    pair = ((pair & 0x0F) | (value << 4)) if x & 1 else ((pair & 0xF0) | value)
    dst[offset] = STD_TO_EXT[pair]


def fragment(dx: int, dy: int, xtile: int, ytile: int) -> tuple[int, int, int, int, int, int]:
    if xtile:
        width, sx, dx0 = dx, 8 - dx, 0
    else:
        width, sx, dx0 = 8 - dx, 0, dx
    if ytile:
        height, sy, dy0 = dy, 8 - dy, 0
    else:
        height, sy, dy0 = 8 - dy, 0, dy
    return width, sx, dx0, height, sy, dy0


def reference(src: bytes, original: bytearray, dx: int, dy: int,
              xtile: int, ytile: int, flip_x: bool, flip_y: bool) -> bytearray:
    dst = bytearray(original)
    width, sx, dx0, height, sy, dy0 = fragment(dx, dy, xtile, ytile)
    for row in range(height):
        logical_y = sy + row
        source_y = 7 - logical_y if flip_y else logical_y
        for col in range(width):
            logical_x = sx + col
            source_x = 7 - logical_x if flip_x else logical_x
            value = src_pixel(src, source_x, source_y)
            if value != TRANSPARENT:
                dst_set(dst, dx0 + col, dy0 + row, value)
    return dst


def merge_pair(dst: bytearray, offset: int, source_pair: int) -> None:
    if source_pair == 0xFF:
        return
    low, high = source_pair & 15, source_pair >> 4
    if low != TRANSPARENT and high != TRANSPARENT:
        dst[offset] = STD_TO_EXT[source_pair]
        return
    pair = EXT_TO_STD[dst[offset]]
    if low != TRANSPARENT:
        pair = (pair & 0xF0) | low
    if high != TRANSPARENT:
        pair = (pair & 0x0F) | (high << 4)
    dst[offset] = STD_TO_EXT[pair]


def optimized(src: bytes, original: bytearray, dx: int, dy: int,
              xtile: int, ytile: int, flip_x: bool, flip_y: bool) -> tuple[bytearray, str]:
    dst = bytearray(original)
    width, sx, dx0, height, sy, dy0 = fragment(dx, dy, xtile, ytile)
    if width == 0 or height == 0:
        return dst, "empty"

    if not flip_x and not flip_y and dx == 0 and dy == 0 and not xtile and not ytile:
        for offset, source_pair in enumerate(src):
            merge_pair(dst, offset, source_pair)
        return dst, "full"

    if not flip_x and (dx & 1) == 0:
        assert (sx & 1) == 0 and (dx0 & 1) == 0 and (width & 1) == 0
        for row in range(height):
            logical_y = sy + row
            source_y = 7 - logical_y if flip_y else logical_y
            src_offset = source_y * 4 + sx // 2
            dst_offset = (dy0 + row) * 4 + dx0 // 2
            for pair in range(width // 2):
                merge_pair(dst, dst_offset + pair, src[src_offset + pair])
        return dst, "pair"

    for row in range(height):
        logical_y = sy + row
        source_y = 7 - logical_y if flip_y else logical_y
        for col in range(width):
            logical_x = sx + col
            source_x = 7 - logical_x if flip_x else logical_x
            value = src_pixel(src, source_x, source_y)
            if value != TRANSPARENT:
                dst_set(dst, dx0 + col, dy0 + row, value)
    return dst, "general"


