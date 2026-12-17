#!/usr/bin/env python3
"""Verify native packrom dependency layout for Oregon Trail.

packrom v1.5+ stores dependencyLen at UZE header offset 0x195, pads the
program reservation to 60 KiB, then appends the dependency at byte 61952.
The runtime Bootlite/Bootloader5 loader relies on that fixed sector-aligned location.
"""
from pathlib import Path
import argparse, struct

HEADER_SIZE = 512
MAX_PROGRAM_SIZE = 61440
DEPENDENCY_OFFSET = HEADER_SIZE + MAX_PROGRAM_SIZE
DEPENDENCY_LEN_OFFSET = 0x195


def fail(msg: str) -> None:
    raise SystemExit("ERROR: " + msg)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("uze", type=Path)
    ap.add_argument("dependency", type=Path)
    ns = ap.parse_args()

    if not ns.uze.exists():
        fail(f"missing UZE: {ns.uze}")
    if not ns.dependency.exists():
        fail(f"missing dependency: {ns.dependency}")

    uze = ns.uze.read_bytes()
    dep = ns.dependency.read_bytes()
    if len(uze) < HEADER_SIZE:
        fail("UZE is shorter than its 512-byte header")
    if uze[:6] != b"UZEBOX":
        fail("bad UZEBOX header marker")

    prog_size = struct.unpack_from("<I", uze, 0x08)[0]
    packed_len = struct.unpack_from("<I", uze, DEPENDENCY_LEN_OFFSET)[0]
    if prog_size > MAX_PROGRAM_SIZE:
        fail(f"program size {prog_size} exceeds 60 KiB bootloader limit")
    if packed_len != len(dep):
        fail(f"header dependencyLen={packed_len}, expected {len(dep)}")

    expected_size = DEPENDENCY_OFFSET + len(dep)
    if len(uze) != expected_size:
        fail(f"UZE size={len(uze)}, expected {expected_size}")

    program_end = HEADER_SIZE + prog_size
    padding = uze[program_end:DEPENDENCY_OFFSET]
    if any(b != 0xFF for b in padding):
        fail("program-to-dependency pad contains bytes other than 0xFF")

    packed = uze[DEPENDENCY_OFFSET:]
    if packed != dep:
        fail("appended dependency differs from source payload")

    print("UZE dependency packaging: PASS")
    print(f"  program bytes: {prog_size}")
    print(f"  dependency offset: {DEPENDENCY_OFFSET} (sector {DEPENDENCY_OFFSET // 512})")
    print(f"  dependency bytes: {packed_len}")
    print(f"  final UZE bytes: {len(uze)}")


if __name__ == "__main__":
    main()
