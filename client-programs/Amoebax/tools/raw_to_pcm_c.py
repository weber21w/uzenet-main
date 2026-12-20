#!/usr/bin/env python3
"""Convert unsigned 8-bit raw PCM to Uzebox inline-mixer signed PCM C data.

Source assets use conventional unsigned PCM with silence at 0x80. The inline
mixer multiplies samples as signed bytes, so generated C data is recentered by
subtracting 128. One-shot sources are required to end with two 0x80 bytes; in
the generated array those become two zero samples suitable for a silent loop.
"""
from pathlib import Path
import argparse
import re


def macro_name(symbol: str) -> str:
    return re.sub(r"[^A-Za-z0-9]+", "_", symbol).upper()


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("input", type=Path)
    ap.add_argument("c_output", type=Path)
    ap.add_argument("h_output", type=Path)
    ap.add_argument("--symbol", required=True)
    ap.add_argument("--prefix")
    args = ap.parse_args()

    raw = args.input.read_bytes()
    if len(raw) < 2:
        raise SystemExit(f"{args.input}: PCM must contain at least two bytes")
    if raw[-2:] != b"\x80\x80":
        raise SystemExit(f"{args.input}: one-shot PCM must end with 0x80,0x80")

    signed = [b - 128 for b in raw]
    symbol = args.symbol
    prefix = args.prefix or macro_name(symbol)
    guard = prefix + "_H"
    args.h_output.parent.mkdir(parents=True, exist_ok=True)
    args.c_output.parent.mkdir(parents=True, exist_ok=True)

    args.h_output.write_text(
        f"#ifndef {guard}\n"
        f"#define {guard}\n"
        "#include <uzebox.h>\n"
        "#ifdef __AVR__\n"
        "#include <avr/pgmspace.h>\n"
        "#endif\n"
        f"#define {prefix}_SOURCE_LENGTH {len(raw)}u\n"
        f"#define {prefix}_LENGTH {len(signed)}u\n"
        f"extern const char {symbol}[{prefix}_LENGTH] PROGMEM;\n"
        "#endif\n"
    )

    lines = []
    for i in range(0, len(signed), 16):
        vals = ", ".join(str(v) for v in signed[i:i+16])
        lines.append("\t" + vals + ",")
    args.c_output.write_text(
        f'#include "{args.h_output.name}"\n\n'
        f"const char {symbol}[{prefix}_LENGTH] PROGMEM = {{\n"
        + "\n".join(lines)
        + "\n};\n"
    )
    print(f"converted {len(raw)} unsigned PCM bytes -> {len(signed)} signed PCM bytes ({symbol})")


if __name__ == "__main__":
    main()
