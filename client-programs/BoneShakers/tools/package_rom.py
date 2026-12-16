#!/usr/bin/env python3
"""Create and check the single padded UZE deployment artifact."""
from pathlib import Path
import re
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
PAYLOAD_OFFSET = 512 + 61440


def manifest():
    text = (ROOT / "BoneNetCompat.h").read_text()
    compat = int(re.search(r"BONE_NET_COMPAT 0x([0-9a-f]+)", text)[1], 16)
    return b"BSMULTI1" + struct.pack("<IBBBB", compat, 4, 2, 4, 0)


def write_changed(path, data):
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def main():
    action = sys.argv[1]
    if action == "manifest":
        write_changed(Path(sys.argv[2]), manifest())
    elif action == "info":
        text = Path(sys.argv[2]).read_text().rstrip() + "\n"
        text += "description=Link cable and 2-4 player UzeNet racing/battle\n"
        text += "dependency=network-build.dat\n"
        write_changed(Path(sys.argv[3]), text.encode())
    elif action == "verify":
        rom = Path(sys.argv[2]).read_bytes()
        assert rom[:6] == b"UZEBOX", "Invalid UZE marker"
        size = struct.unpack_from("<I", rom, 8)[0]
        length = struct.unpack_from("<I", rom, 0x195)[0]
        assert 0 < size <= 61440, "Program overlaps the bootloader"
        assert len(rom) == PAYLOAD_OFFSET + length, "Missing padded dependency"
        assert rom[PAYLOAD_OFFSET:] == manifest(), "Incorrect appended manifest"
        assert rom[512 + size:PAYLOAD_OFFSET] == b"\xff" * (61440 - size), "Bad ROM padding"
        crc = struct.unpack_from("<I", rom, 0x14e)[0]
        assert zlib.crc32(rom[512:512 + size]) == crc, "Invalid program CRC"
        header = (ROOT / "BoneNetCompat.h").read_text()
        build = int(re.search(r"BONE_ROM_BUILD ([0-9]+)", header)[1])
        identity = b"UZROMID1BONESHK1" + struct.pack("<I", build)
        assert rom[512:512 + size].count(identity) == 1, "Incorrect ROM release identity"
        print(f"Verified single UZE: {size} program bytes, {length} payload bytes, {len(rom)} total")
    else:
        raise SystemExit(f"Unknown action: {action}")


if __name__ == "__main__":
    main()
