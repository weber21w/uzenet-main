#!/usr/bin/env python3
"""Fail an Uzebox build when linked static SRAM leaves too little stack space."""
from __future__ import annotations

import argparse
import re
import subprocess


SECTIONS = {".data", ".bss", ".noinit"}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("elf")
    parser.add_argument("--sram", type=int, default=4096)
    parser.add_argument("--reserve", type=int, default=512)
    parser.add_argument("--avr-size", default="avr-size")
    args = parser.parse_args()

    report = subprocess.check_output(
        [args.avr_size, "-A", args.elf], text=True
    )
    used = 0
    found = set()
    for line in report.splitlines():
        match = re.match(r"^\s*(\.\S+)\s+(\d+)\s+", line)
        if match and match.group(1) in SECTIONS:
            used += int(match.group(2))
            found.add(match.group(1))

    if not found:
        raise SystemExit("ERROR: avr-size did not report SRAM sections")

    free = args.sram - used
    print(
        f"Static SRAM: {used} bytes; linked headroom: {free} bytes; "
        f"required: {args.reserve} bytes"
    )
    if free < args.reserve:
        raise SystemExit(
            f"ERROR: linked SRAM leaves only {free} bytes; "
            f"need at least {args.reserve}"
        )


if __name__ == "__main__":
    main()
