#!/usr/bin/env python3
"""Reconstruct binary payloads from Apple II disassembly-style text dumps.

The Oregon Trail archive contains many files rendered as lines such as:
    4000-   14 00       TRB   $00
The bytes are losslessly recoverable because the address and instruction bytes
are preserved.  This tool rebuilds the contiguous binary payload.
"""
from __future__ import annotations
import argparse
import re
from pathlib import Path

LINE_RE = re.compile(r"^\s*([0-9A-Fa-f]{4})-\s+((?:[0-9A-Fa-f]{2}(?:\s+|$)){1,8})")
BYTE_RE = re.compile(r"\b[0-9A-Fa-f]{2}\b")

def decode(path: Path):
    mem: dict[int, int] = {}
    for lineno, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
        m = LINE_RE.match(line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        data = [int(x, 16) for x in BYTE_RE.findall(m.group(2))]
        for off, value in enumerate(data):
            a = addr + off
            old = mem.get(a)
            if old is not None and old != value:
                raise ValueError(f"conflicting byte at ${a:04X} on line {lineno}")
            mem[a] = value
    if not mem:
        raise ValueError("no disassembly byte records found")
    lo, hi = min(mem), max(mem)
    gaps = [a for a in range(lo, hi + 1) if a not in mem]
    if gaps:
        first = gaps[0]
        raise ValueError(f"non-contiguous dump: first gap at ${first:04X} ({len(gaps)} gaps total)")
    return lo, bytes(mem[a] for a in range(lo, hi + 1))

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("input", type=Path)
    ap.add_argument("output", type=Path)
    ap.add_argument("--load-address-file", type=Path,
                    help="optional text file receiving the hexadecimal load address")
    ns = ap.parse_args()
    base, data = decode(ns.input)
    ns.output.parent.mkdir(parents=True, exist_ok=True)
    ns.output.write_bytes(data)
    if ns.load_address_file:
        ns.load_address_file.write_text(f"0x{base:04X}\n")
    print(f"{ns.input}: ${base:04X}, {len(data)} bytes -> {ns.output}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
