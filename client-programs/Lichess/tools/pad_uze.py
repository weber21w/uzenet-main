#!/usr/bin/env python3
"""Validate and pad one packrom image, preserving any appended dependency."""

from pathlib import Path
import sys
import zlib

HEADER_SIZE = 512
PROGRAM_CAPACITY = 61440
DEPENDENCY_OFFSET = HEADER_SIZE + PROGRAM_CAPACITY


def pad_image(path: Path) -> None:
    image = path.read_bytes()
    if len(image) < HEADER_SIZE or image[:6] != b"UZEBOX":
        raise ValueError("invalid UZE header")
    program_size = int.from_bytes(image[8:12], "little")
    dependency_size = int.from_bytes(image[405:409], "little")
    if program_size > PROGRAM_CAPACITY or len(image) < HEADER_SIZE + program_size:
        raise ValueError("program exceeds the Uzebox flash slot or is truncated")
    expected_crc = int.from_bytes(image[334:338], "little")
    if zlib.crc32(image[HEADER_SIZE:HEADER_SIZE + program_size]) != expected_crc:
        raise ValueError("program checksum mismatch")
    if dependency_size:
        if len(image) != DEPENDENCY_OFFSET + dependency_size:
            raise ValueError("packrom dependency is truncated or incorrectly placed")
    else:
        if len(image) > DEPENDENCY_OFFSET:
            raise ValueError("unexpected data outside the program slot")
        if any(byte != 0xFF for byte in image[HEADER_SIZE + program_size:]):
            raise ValueError("unexpected bytes after the program")
        image += b"\xff" * (DEPENDENCY_OFFSET - len(image))
        path.write_bytes(image)
    print(f"Packaged {path.name}: {len(image)} bytes, {dependency_size} dependency bytes")


if __name__ == "__main__":
    pad_image(Path(sys.argv[1]))
