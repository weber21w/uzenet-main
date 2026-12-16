#!/usr/bin/env python3
"""Check linked AVR static SRAM use while preserving a stack reserve."""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

STATIC_SECTIONS = {".data", ".bss", ".noinit"}


def parse_sections(text: str) -> dict[str, int]:
    sections: dict[str, int] = {}
    for raw_line in text.splitlines():
        line = raw_line.strip()
        match = re.match(r"^(\.[A-Za-z0-9_.$-]+)\s+(\d+)\s+(?:0x[0-9A-Fa-f]+|\d+)\s*$", line)
        if match:
            sections[match.group(1)] = int(match.group(2), 10)
    return sections


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", required=True, type=Path)
    parser.add_argument("--avr-size", default="avr-size")
    parser.add_argument("--sram", type=int, default=4096)
    parser.add_argument("--stack-reserve", type=int, default=512)
    args = parser.parse_args()

    if args.sram <= 0 or args.stack_reserve < 0:
        parser.error("SRAM and stack reserve must be non-negative, with SRAM greater than zero")
    if not args.elf.is_file():
        print(f"ERROR: ELF not found: {args.elf}", file=sys.stderr)
        return 2

    try:
        proc = subprocess.run(
            [args.avr_size, "-A", str(args.elf)],
            check=True,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
    except FileNotFoundError:
        print(f"ERROR: size tool not found: {args.avr_size}", file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as exc:
        sys.stderr.write(exc.stderr)
        return exc.returncode or 2

    sections = parse_sections(proc.stdout)
    missing = [name for name in (".data", ".bss") if name not in sections]
    if missing:
        print(
            "ERROR: could not parse required section(s) from avr-size output: "
            + ", ".join(missing),
            file=sys.stderr,
        )
        return 2

    static = sum(sections.get(name, 0) for name in STATIC_SECTIONS)
    remaining = args.sram - static
    print(
        f"SRAM check: static={static} bytes, remaining={remaining} bytes, "
        f"required stack reserve={args.stack_reserve} bytes"
    )
    if remaining < args.stack_reserve:
        print(
            f"ERROR: static SRAM {static} + stack reserve {args.stack_reserve} "
            f"> device SRAM {args.sram}",
            file=sys.stderr,
        )
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
