#!/usr/bin/env python3
"""Build Tower's exact 30x16 title map as a 5-bit packed SD asset.

The original RLE map expands to 480 tile IDs and every ID is 0..31. Packing
five bits per tile keeps the persistent redraw cache to 300 SRAM bytes while
preserving the original map exactly.
"""
from __future__ import annotations
import argparse
import re
from pathlib import Path

WIDTH = 30
HEIGHT = 16
RAW_TILES = WIDTH * HEIGHT
PACKED_BYTES = (RAW_TILES * 5 + 7) // 8


def parse_nums(body: str) -> list[int]:
    # Generated .inc contains no numeric comments in title_map, but strip C/C++
    # comments anyway so future generator comments cannot become data.
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    body = re.sub(r'//.*', '', body)
    return [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|0b[01]+|\b\d+\b', body)]


def expand_title_map(src: str) -> list[int]:
    m = re.search(
        r'const\s+unsigned\s+char\s+title_map\[\]\s+PROGMEM\s*=\s*\{(.*?)\};',
        src,
        re.S,
    )
    if not m:
        raise SystemExit('title_map not found')
    vals = parse_nums(m.group(1))
    if len(vals) < 3:
        raise SystemExit('title_map too short')
    w, h, maxv = vals[:3]
    if (w, h) != (WIDTH, HEIGHT):
        raise SystemExit(f'unexpected title geometry {w}x{h}')

    enc = vals[3:]
    out: list[int] = []
    i = 0
    while len(out) < w * h:
        if i >= len(enc):
            raise SystemExit('truncated title RLE')
        v = enc[i]
        i += 1
        if v > maxv:
            # DrawMapRLE emits the following tile once immediately and then
            # repeatLen more times on subsequent output positions.
            run = v - maxv + 1
            if i >= len(enc):
                raise SystemExit('truncated title RLE run')
            tile = enc[i]
            i += 1
            out.extend([tile] * run)
        else:
            out.append(v)
    if len(out) != w * h:
        raise SystemExit(f'title expands to {len(out)} tiles, expected {w*h}')
    if max(out) > 31:
        raise SystemExit(f'title tile {max(out)} does not fit 5 bits')
    return out


def pack_5bit(tiles: list[int]) -> bytes:
    out = bytearray()
    bits = 0
    nbits = 0
    for tile in tiles:
        bits |= tile << nbits
        nbits += 5
        while nbits >= 8:
            out.append(bits & 0xFF)
            bits >>= 8
            nbits -= 8
    if nbits:
        out.append(bits & 0xFF)
    if len(out) != PACKED_BYTES:
        raise AssertionError((len(out), PACKED_BYTES))
    return bytes(out)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('--project', type=Path, required=True)
    args = ap.parse_args()
    root = args.project.resolve()
    tiles = expand_title_map((root / 'data/inc/tiles.inc').read_text())
    packed = pack_5bit(tiles)
    dest = root / 'data/generated/title-map.raw'
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(packed)
    print(f'wrote {dest} ({len(packed)} bytes, 480 exact 5-bit tile IDs)')


if __name__ == '__main__':
    main()
