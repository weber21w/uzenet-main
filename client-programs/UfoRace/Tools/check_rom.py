#!/usr/bin/env python3
"""Verify that the distributable .uze contains its padded program and payload."""
import argparse
import json
import struct
import zlib
from pathlib import Path


def check(path: Path) -> None:
    image = path.read_bytes()
    assert image[:6] == b"UZEBOX", "missing UZE header"
    program_size = struct.unpack_from("<I", image, 8)[0]
    payload_size = struct.unpack_from("<I", image, 0x195)[0]
    assert 0 < program_size <= 61440, "program exceeds bootloader application area"
    assert payload_size > 0, "missing appended data payload"
    assert len(image) == 512 + 61440 + payload_size, "incorrect padded image size"
    program = image[512:512 + program_size]
    expected_crc = struct.unpack_from("<I", image, 0x14e)[0]
    assert zlib.crc32(program) == expected_crc, "program CRC mismatch"
    assert image[512 + program_size:61952] == b"\xff" * (61440 - program_size), "incorrect padding"
    manifest = json.loads(image[61952:])
    assert manifest["rom_id"] == "UFORACE2" and manifest["uart_protocol"] == 4
    assert manifest["compatibility"] == manifest["source_sha256"][:8]
    if "late_join" in manifest:
        assert manifest["room_profile"] == 8 and manifest["application_admission_gate"] == 0
        assert manifest["players"] == 4 and manifest["snapshot_bytes"] == 14
    marker = b"UZROMID1" + manifest["rom_id"].encode() + struct.pack("<I", manifest["build"])
    assert program.count(marker) == 1, "missing or ambiguous official release identity"
    if manifest["uzenet"]:
        assert bytes.fromhex(manifest["compatibility"]) in program, "ROM/manifest compatibility mismatch"
        assert image[0x152] & 32 and image[0x193] & 32, "missing ESP peripheral hint"
    print(f"ROM OK: {program_size} program bytes, 60 KiB padded area, {payload_size} embedded data bytes; deploy only {path.name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    check(parser.parse_args().rom)
