#!/usr/bin/env python3
"""Publish local .uze files in the bounded RomUpdater HTTPS manifest profile."""
import argparse
import json
import re
import zlib
from pathlib import Path


def build(source: Path, destination: Path, build_number: int):
    if not 0 <= build_number <= 0xFFFFFFFF:
        raise ValueError("build must fit uint32")
    files = sorted(p for p in source.iterdir() if p.suffix.lower() == ".uze")
    if not files or len(files) > 64:
        raise ValueError("provide 1..64 ROMs")
    records, payloads, names = [], {}, set()
    for path in files:
        name = path.name.upper()
        if not re.fullmatch(r"[A-Z0-9_-]{1,8}\.UZE", name) or name == "UZRECOVR.UZE" or name in names:
            raise ValueError(f"unsupported or duplicate 8.3 filename: {path.name}")
        names.add(name)
        data = path.read_bytes()
        if not data.startswith(b"UZEBOX") or len(data) < 512:
            raise ValueError(f"not a UZE ROM: {path}")
        # Ordinary images use the same fixed 60 KiB application slot as tunnel 5.
        # Preserve larger files (including dependency data) byte for byte.
        data = data.ljust(61952, b"\xff")
        if len(data) > 16777216:
            raise ValueError(f"ROM exceeds 16 MiB: {path}")
        identity = path.stem.upper().ljust(8, "_")
        records.append(dict(id=identity, build=build_number, file_size=len(data),
                            file_name=name, title=path.stem[:28],
                            crc32=f"{zlib.crc32(data):08x}", download_url=name))
        payloads[name] = data
    manifest = dict(format="UZENET-ROM-MANIFEST", format_version=1, roms=records)
    encoded = json.dumps(manifest, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    if len(encoded) > 8192:
        raise ValueError("manifest exceeds 8192 bytes; split into smaller catalogs")
    if destination.exists() and any(destination.iterdir()):
        raise ValueError("output directory must be empty (published releases are immutable)")
    destination.mkdir(parents=True, exist_ok=True)
    for name, data in payloads.items():
        (destination / name).write_bytes(data)
    (destination / "manifest.json").write_bytes(encoded)
    return manifest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom_directory", type=Path)
    parser.add_argument("output_directory", type=Path)
    parser.add_argument("--build", type=int, required=True)
    args = parser.parse_args()
    result = build(args.rom_directory, args.output_directory, args.build)
    print(f"Prepared {len(result['roms'])} ROMs and manifest.json for HTTPS hosting")
