#!/usr/bin/env python3
"""Reject bootloader overflow and verify every HEX byte survived UZE packaging."""
from pathlib import Path
import argparse
import struct
import zlib

FLASH_LIMIT = 60 * 1024


def read_hex(path):
    data = {}
    base = 0
    eof = False
    for line in path.read_text().splitlines():
        if not line:
            continue
        if eof or not line.startswith(":"):
            raise ValueError("invalid Intel HEX record ordering")
        record = bytes.fromhex(line[1:])
        if len(record) != record[0] + 5 or sum(record) & 255:
            raise ValueError("invalid Intel HEX length/checksum")
        size, kind = record[0], record[3]
        address = base + int.from_bytes(record[1:3], "big")
        if kind == 0:
            for i, value in enumerate(record[4:4+size]):
                if address+i in data and data[address+i] != value:
                    raise ValueError("conflicting Intel HEX bytes")
                data[address+i] = value
        elif kind == 1:
            eof = True
        elif kind == 2:
            base = int.from_bytes(record[4:6], "big") << 4
        elif kind == 4:
            base = int.from_bytes(record[4:6], "big") << 16
        elif kind not in (3, 5):
            raise ValueError("unsupported Intel HEX record")
    if not eof or not data:
        raise ValueError("empty or unterminated Intel HEX")
    size = max(data) + 1
    if size > FLASH_LIMIT:
        raise ValueError(f"program needs {size} bytes; standard .uze bootloader limit is {FLASH_LIMIT}. "
                         "Packaging would truncate executable code.")
    return data, size


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hex", type=Path)
    parser.add_argument("uze", type=Path, nargs="?")
    args = parser.parse_args()
    data, size = read_hex(args.hex)
    if args.uze:
        package = args.uze.read_bytes()
        if len(package) < 512 or package[:6] != b"UZEBOX":
            raise ValueError("invalid UZE header")
        declared = struct.unpack_from("<I", package, 8)[0]
        if declared != size or len(package) < 512 + size:
            raise ValueError("UZE payload size does not match HEX")
        payload = package[512:512+size]
        if any(payload[address] != byte for address, byte in data.items()):
            raise ValueError("UZE payload differs from linked HEX")
        crc = struct.unpack_from("<I", package, 0x14e)[0]
        if zlib.crc32(payload) != crc:
            raise ValueError("UZE CRC mismatch")
        print("PASS UZE payload matches every HEX byte and CRC")
    print(f"PASS bootloader flash: {size}/{FLASH_LIMIT} bytes ({FLASH_LIMIT-size} free)")


if __name__ == "__main__":
    main()
