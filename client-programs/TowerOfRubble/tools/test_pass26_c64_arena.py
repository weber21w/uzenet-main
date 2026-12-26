#!/usr/bin/env python3
"""Regressions for Pass 26 C64-style flat opening arena."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    arena = re.search(r"const u8 game_map\[\] PROGMEM = \{(.*?)\n\};", HEADER, re.S)
    require(arena is not None, "game_map not found")
    data_line = next(line for line in arena.group(1).splitlines()
                     if re.match(r"\s*2,", line))
    header_values = [int(x) for x in re.findall(r"\d+", data_line)]
    require(header_values == [2, 6, 2, 11, 2, 17, 2, 22, 2],
            "game_map height or player starts no longer match the flat arena")

    row_tokens = re.findall(r"0b[01]+", arena.group(1))
    require(len(row_tokens) == 8, "flat arena must contain exactly two packed rows")
    rows = []
    for offset in range(0, 8, 4):
        bits = []
        for token in row_tokens[offset:offset + 4]:
            value = int(token[2:], 2)
            bits.extend((value >> bit) & 1 for bit in range(7, -1, -1))
        rows.append(bits[:30])

    expected = [0, 0] + [1] * 26 + [0, 0]
    require(rows[0] == expected and rows[1] == expected,
            "game_map is not a two-tile-high 26-column flat platform")

    print("PASS: Pass 26 C64 flat-arena regressions")


if __name__ == "__main__":
    main()
