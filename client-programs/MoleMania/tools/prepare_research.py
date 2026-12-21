#!/usr/bin/env python3
"""Prepare local captures from a user-supplied ROM; never distribute ROMs.

Expects serverboy.tgz and dx.zip in build/research. Only emulator source and
license files are extracted, excluding its bundled example ROMs. BPS source,
target and patch CRCs are checked before writing the patched research ROM.
"""
from pathlib import Path
import argparse
import struct
import tarfile
import zipfile
import zlib


def apply_bps(source: bytes, patch: bytes) -> bytes:
    if patch[:4] != b"BPS1":
        raise ValueError("not a BPS patch")
    source_crc, target_crc, patch_crc = struct.unpack("<III", patch[-12:])
    if zlib.crc32(source) != source_crc or zlib.crc32(patch[:-4]) != patch_crc:
        raise ValueError("BPS source/patch CRC mismatch")
    pos = 4

    def number():
        nonlocal pos
        value, shift = 0, 1
        while True:
            byte = patch[pos]
            pos += 1
            value += (byte & 0x7f) * shift
            if byte & 0x80:
                return value
            shift <<= 7
            value += shift

    if number() != len(source):
        raise ValueError("BPS source size mismatch")
    target_size = number()
    metadata_size = number()
    pos += metadata_size
    result = bytearray()
    source_relative = target_relative = 0
    while len(result) < target_size:
        command = number()
        mode, count = command & 3, (command >> 2) + 1
        if mode == 0:
            result.extend(source[len(result):len(result) + count])
        elif mode == 1:
            result.extend(patch[pos:pos + count])
            pos += count
        else:
            offset = number()
            delta = -(offset >> 1) if offset & 1 else offset >> 1
            if mode == 2:
                source_relative += delta
                result.extend(source[source_relative:source_relative + count])
                source_relative += count
            else:
                target_relative += delta
                for _ in range(count):
                    result.append(result[target_relative])
                    target_relative += 1
    if len(result) != target_size or zlib.crc32(result) != target_crc:
        raise ValueError("BPS target CRC/size mismatch")
    return bytes(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--directory", type=Path, default=Path("build/research"))
    args = parser.parse_args()
    root = args.directory
    with tarfile.open(root / "serverboy.tgz") as archive:
        for entry in archive:
            if not entry.isfile():
                continue
            relative = Path(entry.name).relative_to("package")
            if ".." in relative.parts or relative.is_absolute():
                raise ValueError("unsafe archive member")
            if relative.parts[0] != "src" and str(relative) not in ("LICENSE", "package.json"):
                continue
            target = root / "node_modules/serverboy" / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.extractfile(entry).read())
    with zipfile.ZipFile(root / "dx.zip") as archive:
        patches = [name for name in archive.namelist() if name.endswith(".bps")]
        if len(patches) != 1:
            raise ValueError("expected one BPS patch")
        patched = apply_bps(args.rom.read_bytes(), archive.read(patches[0]))
    (root / "mole_mania_dx.gbc").write_bytes(patched)
    print("PASS BPS source, patch and target CRCs; prepared research emulator and DX ROM")


if __name__ == "__main__":
    main()
