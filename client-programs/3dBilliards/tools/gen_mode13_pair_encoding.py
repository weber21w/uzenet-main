#!/usr/bin/env python3
"""Generate compile-time Mode 13 extended-palette pair encodings.

Mode 13's extended-palette scanline renderer treats each background-tile byte
as an index into a 256-byte two-pixel LUT.  Sprite source graphics remain
ordinary low-nibble/high-nibble 4bpp, but ROM background and RAM-tile bytes
must use PaletteStandardToExtendedTable.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import sys


def parse_table(path: pathlib.Path) -> list[int]:
    text = path.read_text(encoding="utf-8")
    match = re.search(
        r"PaletteStandardToExtendedTable\s*\[\s*\]\s*PROGMEM\s*=\s*\{(.*?)\};",
        text,
        re.S,
    )
    if not match:
        raise SystemExit(f"could not find PaletteStandardToExtendedTable in {path}")
    values = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{1,2})", match.group(1))]
    if len(values) != 256:
        raise SystemExit(f"expected 256 conversion entries, found {len(values)}")
    return values


def generate(values: list[int], source: pathlib.Path) -> str:
    out = [
        "#ifndef UZE8BALL_MODE13_PAIR_ENCODING_H",
        "#define UZE8BALL_MODE13_PAIR_ENCODING_H",
        "",
        "/* Generated from the kernel's PaletteStandardToExtendedTable.",
        " * The first argument is the left/even pixel (low standard nibble);",
        " * the second is the right/odd pixel (high standard nibble). */",
        "#define POOL_M13_PAIR_CAT_I(a,b) POOL_M13_PAIR_##a##_##b",
        "#define POOL_M13_PAIR_CAT(a,b) POOL_M13_PAIR_CAT_I(a,b)",
        "#define POOL_M13_ENCODE_PAIR(a,b) POOL_M13_PAIR_CAT(a,b)",
        "",
    ]
    for a in range(15):
        for b in range(15):
            standard = a | (b << 4)
            out.append(f"#define POOL_M13_PAIR_{a}_{b} 0x{values[standard]:02x}")
        out.append("")
    out += ["#endif", ""]
    return "\n".join(out)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--palette-table", type=pathlib.Path, required=True)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    values = parse_table(args.palette_table)
    expected = generate(values, args.palette_table)
    if args.check:
        actual = args.output.read_text(encoding="utf-8") if args.output.exists() else ""
        if actual != expected:
            print(f"out of date: {args.output}", file=sys.stderr)
            return 1
        print("Mode 13 background pair-encoding header matches kernel paletteTable.h")
        return 0
    actual = args.output.read_text(encoding="utf-8") if args.output.exists() else ""
    if actual == expected:
        print(f"up to date: {args.output}")
    else:
        args.output.write_text(expected, encoding="utf-8")
        print(f"wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
