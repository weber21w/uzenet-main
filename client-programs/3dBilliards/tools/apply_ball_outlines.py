#!/usr/bin/env python3
"""Apply the one-pixel contour to preserved ball art and regenerate live art."""
from __future__ import annotations
import pathlib
import re
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRANSPARENT = 15
OUTLINE = 1


def decode_tile(data: list[int], tile: int) -> list[list[int]]:
    base = tile * 32
    out = [[TRANSPARENT] * 8 for _ in range(8)]
    for y in range(8):
        for pair in range(4):
            value = data[base + y * 4 + pair]
            out[y][pair * 2] = value & 15
            out[y][pair * 2 + 1] = value >> 4
    return out


def encode_tile(data: list[int], tile: int, px: list[list[int]]) -> None:
    base = tile * 32
    for y in range(8):
        for pair in range(4):
            data[base + y * 4 + pair] = px[y][pair * 2] | (px[y][pair * 2 + 1] << 4)


def contour(px: list[list[int]]) -> list[list[int]]:
    result = [row[:] for row in px]
    for y in range(8):
        for x in range(8):
            if px[y][x] == TRANSPARENT:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if nx < 0 or nx >= 8 or ny < 0 or ny >= 8 or px[ny][nx] == TRANSPARENT:
                    result[y][x] = OUTLINE
                    break
    return result


def format_body(data: list[int]) -> str:
    lines: list[str] = []
    for tile in range(len(data) // 32):
        lines.append(f"\t/* tile {tile} */")
        base = tile * 32
        for row in range(8):
            chunk = data[base + row * 4:base + row * 4 + 4]
            lines.append("\t" + ",".join(f"0x{value:02x}" for value in chunk) + ",")
    return "\n".join(lines)


def update_file(path: pathlib.Path, counts: dict[str, int]) -> None:
    text = path.read_text()
    for name, ball_tiles in counts.items():
        pattern = re.compile(rf"(const u8 {name}\[\] PROGMEM=\{{\n)(.*?)(\n\}};)", re.S)
        match = pattern.search(text)
        if not match:
            raise SystemExit(f"could not find {name} in {path.name}")
        data = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", match.group(2))]
        for tile in range(ball_tiles):
            encode_tile(data, tile, contour(decode_tile(data, tile)))
        replacement = match.group(1) + format_body(data) + match.group(3)
        text = text[:match.start()] + replacement + text[match.end():]
    path.write_text(text)


def main() -> int:
    update_file(ROOT / "mode13_ball_banks_hires.inc", {
        "PoolBallBank0": 128,
        "PoolBallBank1": 96,
        "PoolBallBank2": 129,
    })
    update_file(ROOT / "mode13_ball_assets.c", {"PoolBallBank3": 48})
    subprocess.run(["python3", str(ROOT / "tools/gen_low_flicker_ball_tiles.py")], check=True)
    subprocess.run(["python3", str(ROOT / "tools/gen_static_rack_tiles.py")], check=True)
    print("Applied Mode 13 ball contours and regenerated low-flicker/static-rack assets")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
