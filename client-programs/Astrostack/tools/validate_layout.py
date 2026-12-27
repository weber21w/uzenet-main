#!/usr/bin/env python3
"""Static bounds check for constant-position Astrostack big-font calls."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

STRING_CALL = re.compile(
    r'DrawBigString\s*\(\s*([^,]+)\s*,\s*([^,]+)\s*,\s*PSTR\("([^"]*)"\)\s*\)'
)
CHAR_CALL = re.compile(
    r"DrawBigChar\s*\(\s*([^,]+)\s*,\s*([^,]+)\s*,\s*('[^']*'|0x[0-9A-Fa-f]+|\d+)\s*\)"
)
WIDE_VALUE_CALL = re.compile(
    r"(DrawHexByte|DrawDec2)\s*\(\s*([^,]+)\s*,\s*([^,]+)\s*,"
)


def constant_int(expr: str) -> int | None:
    expr = expr.strip()
    try:
        return int(expr, 0)
    except ValueError:
        return None


def line_number(text: str, offset: int) -> int:
    return text.count("\n", 0, offset) + 1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("--width", type=int, default=30)
    parser.add_argument("--height", type=int, default=26)
    args = parser.parse_args()

    text = args.source.read_text(encoding="utf-8")
    errors: list[str] = []

    for match in STRING_CALL.finditer(text):
        x = constant_int(match.group(1))
        y = constant_int(match.group(2))
        if x is None or y is None:
            continue
        label = match.group(3)
        # DrawBigString advances two tiles for every character, including spaces.
        right = x + (len(label) * 2)
        bottom = y + 2
        if x < 0 or y < 0 or right > args.width or bottom > args.height:
            errors.append(
                f"{args.source}:{line_number(text, match.start())}: "
                f'DrawBigString({x},{y},"{label}") occupies x={x}..{right - 1}, '
                f"y={y}..{bottom - 1} on a {args.width}x{args.height} screen"
            )

    for match in CHAR_CALL.finditer(text):
        x = constant_int(match.group(1))
        y = constant_int(match.group(2))
        if x is None or y is None:
            continue
        if x < 0 or y < 0 or x + 2 > args.width or y + 2 > args.height:
            errors.append(
                f"{args.source}:{line_number(text, match.start())}: "
                f"DrawBigChar({x},{y},...) exceeds a {args.width}x{args.height} screen"
            )

    for match in WIDE_VALUE_CALL.finditer(text):
        x = constant_int(match.group(2))
        y = constant_int(match.group(3))
        if x is None or y is None:
            continue
        # Both wrappers emit two adjacent 2x2 big-font glyphs.
        if x < 0 or y < 0 or x + 4 > args.width or y + 2 > args.height:
            errors.append(
                f"{args.source}:{line_number(text, match.start())}: "
                f"{match.group(1)}({x},{y},...) exceeds a {args.width}x{args.height} screen"
            )

    if errors:
        print("Astrostack layout validation failed:", file=sys.stderr)
        for error in errors:
            print(f"  {error}", file=sys.stderr)
        return 1

    print(
        f"Astrostack layout validation passed: no constant-position 2x2 big-font "
        f"calls exceed {args.width}x{args.height}."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
