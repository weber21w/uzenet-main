#!/usr/bin/env python3
"""Convert a binary P6 PPM to an RGB PNG using only the Python standard library."""
from __future__ import annotations

import argparse
import binascii
import struct
import zlib
from pathlib import Path


def read_token(data: bytes, pos: int) -> tuple[bytes, int]:
    while pos < len(data):
        if data[pos:pos + 1] == b"#":
            pos = data.find(b"\n", pos)
            if pos < 0:
                raise ValueError("unterminated PPM comment")
        elif data[pos] in b" \t\r\n":
            pos += 1
        else:
            break
    end = pos
    while end < len(data) and data[end] not in b" \t\r\n":
        end += 1
    return data[pos:end], end


def chunk(kind: bytes, payload: bytes) -> bytes:
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", binascii.crc32(kind + payload) & 0xFFFFFFFF)


def convert(src: Path, dst: Path, scale: int = 1) -> None:
    data = src.read_bytes()
    pos = 0
    magic, pos = read_token(data, pos)
    width_s, pos = read_token(data, pos)
    height_s, pos = read_token(data, pos)
    max_s, pos = read_token(data, pos)
    if magic != b"P6" or max_s != b"255":
        raise ValueError("expected an 8-bit binary P6 PPM")
    width = int(width_s)
    height = int(height_s)
    while pos < len(data) and data[pos] in b" \t\r\n":
        pos += 1
    pixels = data[pos:]
    if len(pixels) != width * height * 3:
        raise ValueError(f"pixel payload is {len(pixels)} bytes, expected {width * height * 3}")
    if scale < 1:
        raise ValueError("scale must be at least 1")
    if scale != 1:
        scaled_rows = []
        for y in range(height):
            src_row = pixels[y * width * 3:(y + 1) * width * 3]
            dst_row = b"".join(src_row[x * 3:(x + 1) * 3] * scale for x in range(width))
            scaled_rows.extend([dst_row] * scale)
        pixels = b"".join(scaled_rows)
        width *= scale
        height *= scale
    raw = b"".join(b"\x00" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    dst.write_bytes(png)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--scale", type=int, default=1)
    parser.add_argument("src", type=Path)
    parser.add_argument("dst", type=Path)
    args = parser.parse_args()
    convert(args.src, args.dst, args.scale)
    print(f"wrote {args.dst}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
