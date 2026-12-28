#!/usr/bin/env python3
"""Build Dig Dug's Mode 13 sprite atlas without changing its tile-number ABI.

The original ddsprites.xml uses ``mode13-extended``.  That encoding is correct
for background tiles, but Mode 13's sprite blitter expects ordinary packed
4-bpp pixels (left pixel in the low nibble, right pixel in the high nibble).
The source sheet also uses RGB 182,72,170 as its transparent matte; because
that color is deliberately absent from ddpalette.png, gconvert replaced it
with color zero and produced opaque sprite rectangles.

We still use gconvert's deduplication result as the stable tile-number ABI.
This module decodes that result, identifies each source tile that produced it,
and re-encodes the same unique-tile order as standard sprite pixels with
transparent color 15.  Existing hand-authored sprite maps therefore remain
valid byte-for-byte.
"""
from __future__ import annotations

import struct
import zlib
from pathlib import Path
from typing import Dict, Iterable, List, Sequence, Tuple

TILE_BYTES = 32
TRANSPARENT_RGB = (182, 72, 170)
TRANSPARENT_INDEX = 15

# Two legacy source colors are present in only a handful of vegetable pixels
# but are not members of ddpalette.png.  These aliases preserve their intended
# hue instead of silently turning them black.
COLOR_ALIASES: Dict[Tuple[int, int, int], int] = {
    (36, 0, 170): 11,     # dark blue/purple accent
    (182, 145, 85): 13,   # muted tan accent
}

# Mode 13 extended-background byte -> conventional packed 4-bpp pair.
# The converter emits only values 0..224 for a 15-color palette.
EXTENDED_TO_STANDARD = (
    0x00,0x10,0x11,0x21,0x22,0x32,0x33,0x43,0x44,0x54,0x55,0x65,0x66,0x76,0x77,0x87,
    0x88,0x98,0x99,0xA9,0xAA,0xBA,0xBB,0xCB,0xCC,0xDC,0xDD,0xED,0xEE,0x1E,0x31,0x53,
    0x75,0x97,0xB9,0xDB,0x2D,0x42,0x64,0x86,0xA8,0xCA,0xEC,0x2E,0x52,0x85,0xB8,0xEB,
    0x3E,0x63,0x96,0xC9,0x1C,0x41,0x74,0xA7,0xDA,0x1D,0x51,0x95,0xD9,0x3D,0x73,0xB7,
    0x2B,0x62,0xA6,0xEA,0x4E,0x84,0xC8,0x2C,0x72,0xC7,0x3C,0x83,0xD8,0x4D,0x94,0xE9,
    0x5E,0xA5,0x1A,0x61,0xB6,0x1B,0x71,0xD7,0x5D,0xB5,0x3B,0x93,0x29,0x82,0xE8,0x6E,
    0xC6,0x4C,0xA4,0x2A,0x92,0x19,0x81,0x38,0xA3,0x4A,0xB4,0x5B,0xC5,0x6C,0xD6,0x7D,
    0xE7,0x7E,0x17,0x91,0x39,0xB3,0x4B,0xC4,0x5C,0xD5,0x6D,0xE6,0x8E,0x28,0xA2,0x3A,
    0xC3,0x7C,0x27,0xB2,0x6B,0x16,0xA1,0x5A,0xE5,0x9E,0x49,0xD4,0x8D,0x18,0xB1,0x7B,
    0x37,0xD3,0x9D,0x59,0x25,0xC2,0x8C,0x48,0xE4,0xAE,0x6A,0x26,0xD2,0xAD,0x7A,0x47,
    0x14,0xC1,0x9C,0x69,0x36,0xE3,0xBE,0x8B,0x58,0x15,0xD1,0xBD,0x9B,0x79,0x57,0x35,
    0x23,0xE2,0xCE,0xAC,0x8A,0x68,0x46,0x24,0x12,0xE1,0xDE,0xCD,0xBC,0xAB,0x9A,0x89,
    0x78,0x67,0x56,0x45,0x34,0x13,0x01,0x20,0x02,0x30,0x03,0x40,0x04,0x50,0x05,0x60,
    0x06,0x70,0x07,0x80,0x08,0x90,0x09,0xA0,0x0A,0xB0,0x0B,0xC0,0x0C,0xD0,0x0D,0xE0,
    0x0E,
)


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def read_indexed_png(path: Path) -> Tuple[int, int, List[Tuple[int, int, int]]]:
    """Read an 8-bit, non-interlaced indexed PNG using only stdlib modules."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise RuntimeError(f"{path} is not a PNG")

    pos = 8
    width = height = bit_depth = color_type = interlace = None
    palette: List[Tuple[int, int, int]] = []
    compressed = bytearray()
    while pos < len(data):
        if pos + 12 > len(data):
            raise RuntimeError(f"truncated PNG chunk in {path}")
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, color_type, _, _, interlace = struct.unpack(">IIBBBBB", payload)
        elif kind == b"PLTE":
            if len(payload) % 3:
                raise RuntimeError(f"invalid PLTE length in {path}")
            palette = [tuple(payload[i:i + 3]) for i in range(0, len(payload), 3)]  # type: ignore[list-item]
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break

    if (width is None or height is None or bit_depth != 8 or color_type != 3
            or interlace != 0 or not palette):
        raise RuntimeError(
            f"{path} must be an 8-bit, non-interlaced indexed PNG"
        )

    raw = zlib.decompress(bytes(compressed))
    stride = width
    expected = height * (stride + 1)
    if len(raw) != expected:
        raise RuntimeError(f"{path} decoded to {len(raw)} bytes, expected {expected}")

    pixels: List[Tuple[int, int, int]] = []
    prior = bytearray(stride)
    offset = 0
    for _ in range(height):
        filter_type = raw[offset]
        encoded = raw[offset + 1:offset + 1 + stride]
        offset += stride + 1
        scan = bytearray(stride)
        for x, value in enumerate(encoded):
            left = scan[x - 1] if x else 0
            up = prior[x]
            upper_left = prior[x - 1] if x else 0
            if filter_type == 0:
                decoded = value
            elif filter_type == 1:
                decoded = (value + left) & 0xFF
            elif filter_type == 2:
                decoded = (value + up) & 0xFF
            elif filter_type == 3:
                decoded = (value + ((left + up) >> 1)) & 0xFF
            elif filter_type == 4:
                decoded = (value + _paeth(left, up, upper_left)) & 0xFF
            else:
                raise RuntimeError(f"unsupported PNG filter {filter_type} in {path}")
            if decoded >= len(palette):
                raise RuntimeError(f"palette index {decoded} outside PLTE in {path}")
            scan[x] = decoded
            pixels.append(palette[decoded])
        prior = scan
    return width, height, pixels


def _tiles_from_pixels(
    width: int,
    height: int,
    pixels: Sequence[Tuple[int, int, int]],
    palette: Sequence[Tuple[int, int, int]],
    corrected: bool,
) -> List[Tuple[int, ...]]:
    if width % 8 or height % 8:
        raise RuntimeError("sprite sheet dimensions must be multiples of eight")
    palette_index = {rgb: index for index, rgb in enumerate(palette)}
    if len(palette_index) != len(palette) or len(palette) != 15:
        raise RuntimeError("ddpalette.png must contain exactly 15 unique colors")

    result: List[Tuple[int, ...]] = []
    for tile_y in range(height // 8):
        for tile_x in range(width // 8):
            encoded: List[int] = []
            for y in range(8):
                row = (tile_y * 8 + y) * width + tile_x * 8
                for x in range(0, 8, 2):
                    pair: List[int] = []
                    for pixel in (pixels[row + x], pixels[row + x + 1]):
                        if pixel in palette_index:
                            pair.append(palette_index[pixel])
                        elif not corrected:
                            # Match gconvert's warning behavior so its unique
                            # tile order can be recovered exactly.
                            pair.append(0)
                        elif pixel == TRANSPARENT_RGB:
                            pair.append(TRANSPARENT_INDEX)
                        elif pixel in COLOR_ALIASES:
                            pair.append(COLOR_ALIASES[pixel])
                        else:
                            raise RuntimeError(
                                f"unmapped sprite source color {pixel}; add an explicit alias"
                            )
                    encoded.append(pair[0] | (pair[1] << 4))
            result.append(tuple(encoded))
    return result


def build_corrected_sprite_tiles(
    graphics_dir: Path,
    gconvert_extended: Sequence[int],
) -> Tuple[List[int], int, int]:
    """Return standard 4-bpp unique tiles in the exact gconvert tile order.

    Returns ``(bytes, source_tile_count, unique_tile_count)``.
    """
    if len(gconvert_extended) % TILE_BYTES:
        raise RuntimeError("gconvert sprite array is not a whole tile set")
    try:
        old_unique = [
            tuple(EXTENDED_TO_STANDARD[value] for value in gconvert_extended[start:start + TILE_BYTES])
            for start in range(0, len(gconvert_extended), TILE_BYTES)
        ]
    except IndexError as exc:
        raise RuntimeError("gconvert emitted an unsupported extended-palette byte") from exc

    sw, sh, sprite_pixels = read_indexed_png(graphics_dir / "ddsprites.png")
    pw, ph, palette_pixels = read_indexed_png(graphics_dir / "ddpalette.png")
    if ph != 1 or pw != 15:
        raise RuntimeError("ddpalette.png must be 15x1")

    source_old = _tiles_from_pixels(sw, sh, sprite_pixels, palette_pixels, corrected=False)
    source_new = _tiles_from_pixels(sw, sh, sprite_pixels, palette_pixels, corrected=True)

    unique_old: List[Tuple[int, ...]] = []
    old_index_by_tile: Dict[Tuple[int, ...], int] = {}
    source_to_old: List[int] = []
    for tile in source_old:
        index = old_index_by_tile.get(tile)
        if index is None:
            index = len(unique_old)
            old_index_by_tile[tile] = index
            unique_old.append(tile)
        source_to_old.append(index)

    if unique_old != old_unique:
        raise RuntimeError(
            "ddsprites.inc no longer matches ddsprites.png's gconvert deduplication order"
        )

    corrected_by_old: List[Tuple[int, ...] | None] = [None] * len(old_unique)
    for old_index, corrected_tile in zip(source_to_old, source_new):
        prior = corrected_by_old[old_index]
        if prior is None:
            corrected_by_old[old_index] = corrected_tile
        elif prior != corrected_tile:
            raise RuntimeError(
                f"old sprite tile {old_index} merges distinct transparent/opaque source tiles"
            )

    if any(tile is None for tile in corrected_by_old):
        raise RuntimeError("one or more gconvert sprite tiles had no source representative")

    output: List[int] = []
    for tile in corrected_by_old:
        output.extend(tile or ())
    return output, len(source_old), len(old_unique)
