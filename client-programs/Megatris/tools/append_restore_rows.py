#!/usr/bin/env python3
"""Append a compact random-access row index for Megatris' RLE map_main.

Mode 1's RestoreTile needs the original background tile at arbitrary screen
coordinates, while gconvert's map_main is stored in kernel DrawMapRLE format.
This tool preserves the RLE map and adds only two 16-bit words per row:

  word 0: stream-word offset at the start of the row
  word 1: packed decoder state: bits 0..8 repeat value, bits 9..15 repeat count

The table is regenerated after gconvert and is intentionally idempotent.
"""
from __future__ import annotations

import argparse
import re
from pathlib import Path

BEGIN = "/* BEGIN GENERATED MAP_MAIN RESTORE ROWS */"
END = "/* END GENERATED MAP_MAIN RESTORE ROWS */"
ARRAY_RE = re.compile(r"const\s+int\s+map_main\s*\[\s*\]\s*PROGMEM\s*=\s*\{(.*?)\};", re.S)
TOKEN_RE = re.compile(r"0x[0-9A-Fa-f]+|\b\d+\b")


def parse_map(text: str) -> list[int]:
    m = ARRAY_RE.search(text)
    if not m:
        raise SystemExit("map_main[] not found in gconvert output")
    return [int(tok, 0) for tok in TOKEN_RE.findall(m.group(1))]


def build_rows(values: list[int]) -> tuple[int, int, int, list[tuple[int, int]]]:
    if len(values) < 3:
        raise SystemExit("map_main[] header is truncated")
    width, height, max_val = values[:3]
    stream = values[3:]
    if width <= 0 or height <= 0:
        raise SystemExit("invalid map dimensions")
    if max_val > 0x1FF:
        raise SystemExit(f"map_main max tile {max_val} exceeds 9-bit restore state")

    pos = 0
    repeat_val = 0
    repeat_len = 0
    rows: list[tuple[int, int]] = []
    decoded: list[int] = []

    for _y in range(height):
        if pos > 0xFFFF:
            raise SystemExit("RLE stream offset exceeds 16 bits")
        if repeat_val > 0x1FF or repeat_len > 0x7F:
            raise SystemExit("RLE row state exceeds packed restore-state range")
        rows.append((pos, repeat_val | (repeat_len << 9)))

        for _x in range(width):
            if repeat_len:
                repeat_len -= 1
            else:
                if pos >= len(stream):
                    raise SystemExit("RLE stream ended before map dimensions were filled")
                repeat_val = stream[pos]
                pos += 1
                if repeat_val > max_val:
                    repeat_len = repeat_val - max_val
                    if repeat_len > 0x7F:
                        raise SystemExit("RLE run exceeds packed restore-state range")
                    if pos >= len(stream):
                        raise SystemExit("RLE repeat marker has no value")
                    repeat_val = stream[pos]
                    pos += 1
                    if repeat_val > max_val:
                        raise SystemExit("RLE repeat value exceeds map max tile")
            decoded.append(repeat_val)

    if pos != len(stream):
        # A final run may legally extend exactly beyond the last decoded cell,
        # but there must not be unread encoded words.
        raise SystemExit(f"RLE stream has {len(stream)-pos} unread word(s)")

    # Verify every row descriptor independently reproduces its 40 tiles.
    for y, (row_pos, packed) in enumerate(rows):
        p = row_pos
        rv = packed & 0x1FF
        rl = packed >> 9
        for x in range(width):
            if rl:
                rl -= 1
            else:
                rv = stream[p]
                p += 1
                if rv > max_val:
                    rl = rv - max_val
                    rv = stream[p]
                    p += 1
            want = decoded[y * width + x]
            if rv != want:
                raise SystemExit(f"row descriptor mismatch at ({x},{y}): {rv} != {want}")

    return width, height, max_val, rows


def emit(width: int, height: int, max_val: int, rows: list[tuple[int, int]]) -> str:
    lines = [
        BEGIN,
        f"#define MAP_MAIN_RESTORE_WIDTH {width}",
        f"#define MAP_MAIN_RESTORE_HEIGHT {height}",
        f"#define MAP_MAIN_RESTORE_MAX {max_val}",
        "const unsigned int map_main_restore_rows[] PROGMEM = {",
    ]
    for i, (offset, state) in enumerate(rows):
        suffix = "," if i + 1 < len(rows) else ""
        lines.append(f"\t{offset}, 0x{state:04X}{suffix} /* row {i} */")
    lines += ["};", END, ""]
    return "\n".join(lines)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("graphics_inc", type=Path)
    args = ap.parse_args()

    text = args.graphics_inc.read_text(encoding="utf-8", errors="replace")
    # Remove a previous generated block when the script is run directly twice.
    text = re.sub(re.escape(BEGIN) + r".*?" + re.escape(END) + r"\s*", "", text, flags=re.S)
    values = parse_map(text)
    width, height, max_val, rows = build_rows(values)
    args.graphics_inc.write_text(text.rstrip() + "\n\n" + emit(width, height, max_val, rows), encoding="utf-8")
    print(f"map_main restore index: {width}x{height}, {len(rows)*4} bytes")


if __name__ == "__main__":
    main()
