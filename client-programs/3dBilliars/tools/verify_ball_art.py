#!/usr/bin/env python3
"""Verify low-flicker and preserved high-fidelity Mode 13 ball assets."""
from __future__ import annotations
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[1]
LOW = ROOT / "mode13_ball_banks_low.inc"
HIRES = ROOT / "mode13_ball_banks_hires.inc"
SOURCE = ROOT / "mode13_ball_assets.c"
TRANSPARENT = 15
OUTLINE = 1
LOW_COUNTS = {"PoolBallBank0": 128, "PoolBallBank1": 96, "PoolBallBank2": 132}
HIRES_COUNTS = {"PoolBallBank0": 128, "PoolBallBank1": 96, "PoolBallBank2": 129}


def parse_bank(text: str, name: str) -> list[int]:
    match = re.search(rf"const u8 {name}\[\] PROGMEM=\{{(.*?)\n\}};", text, re.S)
    if not match:
        raise SystemExit(f"missing {name}")
    return [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1))]


def decode(data: list[int], tile: int) -> list[list[int]]:
    base = tile * 32
    px = [[TRANSPARENT] * 8 for _ in range(8)]
    for y in range(8):
        for pair in range(4):
            value = data[base + y * 4 + pair]
            px[y][pair * 2] = value & 15
            px[y][pair * 2 + 1] = value >> 4
    return px


def verify_contour(px: list[list[int]], label: str) -> None:
    for y in range(8):
        for x in range(8):
            if px[y][x] == TRANSPARENT:
                continue
            boundary = False
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if nx < 0 or nx >= 8 or ny < 0 or ny >= 8 or px[ny][nx] == TRANSPARENT:
                    boundary = True
                    break
            if boundary and px[y][x] != OUTLINE:
                raise SystemExit(f"{label} lacks contour at {x},{y}")


def main() -> int:
    low_text = LOW.read_text()
    checked_low = 0
    for name, count in LOW_COUNTS.items():
        data = parse_bank(low_text, name)
        if len(data) != count * 32:
            raise SystemExit(f"{name} low tile count mismatch")
        for tile in range(count):
            px = decode(data, tile)
            shift = tile & 3
            ox = 1 if shift & 1 else 0
            oy = 1 if shift & 2 else 0
            opaque = [(x, y) for y in range(8) for x in range(8) if px[y][x] != TRANSPARENT]
            if not opaque:
                raise SystemExit(f"{name} low tile {tile} is empty")
            xs = [p[0] for p in opaque]
            ys = [p[1] for p in opaque]
            if (min(xs), max(xs), min(ys), max(ys)) != (ox, ox + 6, oy, oy + 6):
                raise SystemExit(f"{name} low tile {tile} has wrong 7x7 offset")
            verify_contour(px, f"{name} low tile {tile}")
            checked_low += 1

    hires_text = HIRES.read_text()
    checked_hires = 0
    for name, count in HIRES_COUNTS.items():
        data = parse_bank(hires_text, name)
        if len(data) != count * 32:
            raise SystemExit(f"{name} high-fidelity tile count mismatch")
        for tile in range(count):
            verify_contour(decode(data, tile), f"{name} high tile {tile}")
            checked_hires += 1

    source_text = SOURCE.read_text()
    bank3 = parse_bank(source_text, "PoolBallBank3")
    for tile in range(48):
        verify_contour(decode(bank3, tile), f"PoolBallBank3 shrink tile {tile}")
    if all(value in (0x11, 0xff) for value in bank3[48 * 32:49 * 32]):
        raise SystemExit("aim-dot tile appears to have been contoured")

    print(f"Ball art verified: {checked_low} one-tile frames, {checked_hires} preserved high-fidelity frames, 48 shrink frames")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
