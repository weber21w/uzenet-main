#!/usr/bin/env python3
"""Validate and inventory the supplied Mole Mania Game Boy cartridge."""

from __future__ import annotations

import argparse
import json
import math
from collections import Counter
from pathlib import Path

EXPECTED_TITLE = b"MOGURANYA"


def entropy(block: bytes) -> float:
    counts = Counter(block)
    size = len(block)
    return -sum((n / size) * math.log2(n / size) for n in counts.values())


def checksum(data: bytes) -> int:
    value = 0
    for byte in data[0x134:0x14D]:
        value = (value - byte - 1) & 0xFF
    return value


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path("data/research/rom_report.json"))
    args = parser.parse_args()

    rom = args.rom.read_bytes()
    if len(rom) != 512 * 1024:
        raise SystemExit(f"unexpected ROM size: {len(rom)}")
    title = rom[0x134:0x144].rstrip(b"\0")
    if not title.startswith(EXPECTED_TITLE):
        raise SystemExit(f"unexpected title: {title!r}")
    if checksum(rom) != rom[0x14D]:
        raise SystemExit("header checksum mismatch")

    banks = []
    for bank in range(32):
        block = rom[bank * 0x4000:(bank + 1) * 0x4000]
        banks.append({
            "bank": bank,
            "offset": f"0x{bank * 0x4000:05x}",
            "entropy_bits_per_byte": round(entropy(block), 4),
            "zero_bytes": block.count(0),
            "ff_bytes": block.count(0xFF),
        })

    report = {
        "title": title.decode("ascii", "replace"),
        "size_bytes": len(rom),
        "rom_banks_16k": 32,
        "cartridge_type": "MBC1+RAM+BATTERY",
        "cartridge_type_byte": f"0x{rom[0x147]:02x}",
        "rom_size_byte": f"0x{rom[0x148]:02x}",
        "ram_size_byte": f"0x{rom[0x149]:02x}",
        "sgb_enhanced": rom[0x146] == 3,
        "destination": "non-Japanese" if rom[0x14A] else "Japanese",
        "header_checksum": f"0x{rom[0x14D]:02x}",
        "banks": banks,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({k: v for k, v in report.items() if k != "banks"}, indent=2))
    print("wrote", args.output)


if __name__ == "__main__":
    main()
