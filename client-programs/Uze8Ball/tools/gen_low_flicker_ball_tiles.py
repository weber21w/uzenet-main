#!/usr/bin/env python3
"""Generate tile-aligned 7x7 live-ball frames from the preserved 8x8 art.

Each appearance receives four position variants at internal offsets (0,0),
(1,0), (0,1), and (1,1). The game places the sprite descriptor on an 8-pixel
boundary, so a full-size ball always touches exactly one Mode 13 background
cell. Stripe frames are reduced from 32 to 8; spot frames from 16 to 4.
"""
from __future__ import annotations
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = ROOT / "mode13_ball_banks_hires.inc"
OUTPUT = ROOT / "mode13_ball_banks_low.inc"
COMPACT_OUTPUT = ROOT / "mode13_ball_banks_net.inc"
TRANSPARENT = 15
OUTLINE = 1
SHIFTS = ((0, 0), (1, 0), (0, 1), (1, 1))
# At seven pixels, a physically foreshortened stripe can fill the whole face.
# Keep a visible white cap on each side of a narrow belt in every rolling pose.
BELT_NORMALS = ((0, 2), (1, 2), (2, 2), (2, 1),
                (2, 0), (2, -1), (2, -2), (1, -2))
BALL_COLORS = (9, 10, 11, 12, 13, 14, 11)
# A 7x7 circle is substantially more readable than the earlier 6x6 profile,
# while the aligned 8x8 descriptor still guarantees one RAM tile per ball.
MASK = (
    (0, 0, 1, 1, 1, 0, 0),
    (0, 1, 1, 1, 1, 1, 0),
    (1, 1, 1, 1, 1, 1, 1),
    (1, 1, 1, 1, 1, 1, 1),
    (1, 1, 1, 1, 1, 1, 1),
    (0, 1, 1, 1, 1, 1, 0),
    (0, 0, 1, 1, 1, 0, 0),
)
# The center output sample combines the two center source rows/columns so the
# 8-to-7 reduction does not bias the artwork left or right.
SAMPLE_CHOICES = ((0,), (1,), (2,), (3, 4), (5,), (6,), (7,))


def parse_bank(text: str, name: str) -> list[int]:
    match = re.search(rf"const u8 {name}\[\] PROGMEM=\{{(.*?)\n\}};", text, re.S)
    if not match:
        raise SystemExit(f"missing {name}")
    return [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1))]


def decode(data: list[int], tile: int) -> list[list[int]]:
    base = tile * 32
    out = [[TRANSPARENT] * 8 for _ in range(8)]
    for y in range(8):
        for pair in range(4):
            value = data[base + y * 4 + pair]
            out[y][pair * 2] = value & 15
            out[y][pair * 2 + 1] = value >> 4
    return out


def encode(px: list[list[int]]) -> list[int]:
    return [px[y][pair * 2] | (px[y][pair * 2 + 1] << 4)
            for y in range(8) for pair in range(4)]


def sampled_color(src: list[list[int]], x: int, y: int) -> int:
    values = [src[sy][sx]
              for sy in SAMPLE_CHOICES[y]
              for sx in SAMPLE_CHOICES[x]
              if src[sy][sx] not in (TRANSPARENT, OUTLINE)]
    if not values:
        return 8
    # Stable mode: preserve the first source color when counts tie.
    return max(values, key=lambda value: (values.count(value), -values.index(value)))


def reduce7(src: list[list[int]]) -> list[list[int]]:
    out = [[TRANSPARENT] * 7 for _ in range(7)]
    for y in range(7):
        for x in range(7):
            if not MASK[y][x]:
                continue
            boundary = False
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if nx < 0 or nx >= 7 or ny < 0 or ny >= 7 or not MASK[ny][nx]:
                    boundary = True
                    break
            out[y][x] = OUTLINE if boundary else sampled_color(src, x, y)
    return out


def readable_object(core: list[list[int]], color: int,
                    stripe_rotation: int | None = None) -> list[list[int]]:
    """Keep group identity visible independently of the number/stripe pose."""
    out = [row[:] for row in core]
    for y in range(7):
        for x in range(7):
            if core[y][x] in (TRANSPARENT, OUTLINE):
                continue
            if stripe_rotation is None:
                # Solids have a coloured face and one fixed light glint,
                # never a white number patch as large as a stripe's cap.
                out[y][x] = 8 if (x, y) == (2, 2) else color
            else:
                nx, ny = BELT_NORMALS[stripe_rotation]
                limit = 2 if abs(nx) == abs(ny) else 1
                belt = abs(nx * (x - 3) + ny * (y - 3)) <= limit
                out[y][x] = color if belt else 8
    return out


def shift(core: list[list[int]], ox: int, oy: int) -> list[list[int]]:
    out = [[TRANSPARENT] * 8 for _ in range(8)]
    for y in range(7):
        for x in range(7):
            out[oy + y][ox + x] = core[y][x]
    return out


def emit_array(name: str, data: list[int]) -> str:
    lines = [f"const u8 {name}[] PROGMEM={{"]
    for tile in range(len(data) // 32):
        lines.append(f"\t/* tile {tile} */")
        base = tile * 32
        for y in range(8):
            row = data[base + y * 4:base + y * 4 + 4]
            lines.append("\t" + ",".join(f"0x{v:02x}" for v in row) + ",")
    lines.append("};")
    return "\n".join(lines) + "\n"


def generate() -> str:
    text = SOURCE.read_text()
    source = [parse_bank(text, f"PoolBallBank{i}") for i in range(3)]
    banks: list[list[int]] = [[], [], []]

    for bank, colors in ((0, 4), (1, 3)):
        for color in range(colors):
            for rotation in range(8):
                core = reduce7(decode(source[bank], color * 32 + rotation * 4))
                core = readable_object(core, BALL_COLORS[color + (4 if bank else 0)], rotation)
                for ox, oy in SHIFTS:
                    banks[bank].extend(encode(shift(core, ox, oy)))

    core = reduce7(decode(source[2], 0))
    for ox, oy in SHIFTS:
        banks[2].extend(encode(shift(core, ox, oy)))
    for rotation in range(4):
        core = reduce7(decode(source[2], 1 + rotation * 4))
        for ox, oy in SHIFTS:
            banks[2].extend(encode(shift(core, ox, oy)))
    for number in range(1, 8):
        for rotation in range(4):
            core = reduce7(decode(source[2], 17 + (number - 1) * 16 + rotation * 4))
            core = readable_object(core, BALL_COLORS[number - 1])
            for ox, oy in SHIFTS:
                banks[2].extend(encode(shift(core, ox, oy)))

    expected = (128, 96, 132)
    actual = tuple(len(bank) // 32 for bank in banks)
    if actual != expected:
        raise SystemExit(f"unexpected low-flicker bank counts: {actual}")
    result = "/* Generated by tools/gen_low_flicker_ball_tiles.py. */\n"
    for i, bank in enumerate(banks):
        result += emit_array(f"PoolBallBank{i}", bank)
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    generated = generate()
    compact = "/* Generated by tools/gen_low_flicker_ball_tiles.py: one position per appearance. */\n"
    for i in range(3):
        data = parse_bank(generated, f"PoolBallBank{i}")
        reduced = [byte for pos in range(0, len(data), 128) for byte in data[pos:pos+32]]
        compact += emit_array(f"PoolBallBank{i}", reduced)
    if args.check:
        if (not OUTPUT.exists() or OUTPUT.read_text() != generated or
                not COMPACT_OUTPUT.exists() or COMPACT_OUTPUT.read_text() != compact):
            print("low-flicker ball include is stale", file=sys.stderr)
            return 1
        print("Low-flicker ball assets verified: 356 tile-aligned 7x7 frames")
        return 0
    OUTPUT.write_text(generated)
    COMPACT_OUTPUT.write_text(compact)
    print("Generated 356 tile-aligned 7x7 low-flicker ball frames")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
