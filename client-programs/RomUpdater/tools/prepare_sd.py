#!/usr/bin/env python3
"""Prepare a new staging folder; never overwrite an existing SD installation."""
import argparse
import json
import re
from pathlib import Path


def prepare(updater: Path, manifest: Path, output: Path, url=None, ca_slot=0):
    if output.exists() and any(output.iterdir()):
        raise ValueError("output directory must be empty; preserve existing ROMs and recovery journals")
    catalog = json.loads(manifest.read_text(encoding="utf-8"))
    files = {}
    for entry in catalog["roms"]:
        name, size = entry["file_name"].upper(), entry["file_size"]
        if not re.fullmatch(r"[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}", name) or name in {"UZRECOVR.UZE","UZUPD.JRN","ROMUPD.CFG"}:
            raise ValueError(f"unsafe filename: {name}")
        if name in files or type(size) is not int or not (1 if entry.get("kind")=="asset" else 61952) <= size <= 2147483647:
            raise ValueError(f"duplicate name or unsupported size: {name}")
        files[name] = size
    image = updater.read_bytes()
    if not image.startswith(b"UZEBOX") or not 512 <= len(image) <= 61952:
        raise ValueError("updater must be an ordinary UZE ROM")
    image = image.ljust(61952, b"\xff")
    if files.get("ROMUPD.UZE", 61952) != 61952:
        raise ValueError("ROMUPD.UZE must be an ordinary ROM")
    if url:
        from urllib.parse import urlsplit
        parsed = urlsplit(url)
        if parsed.scheme != "https" or not parsed.hostname or parsed.port or parsed.username or parsed.fragment:
            raise ValueError("URL must be HTTPS on port 443, without credentials or fragment")
        if len(url) > 127 or any(ord(c) <= 32 or ord(c) >= 127 or c in '\\"' for c in url):
            raise ValueError("URL must be printable ASCII, at most 127 characters")
        if not 0 <= ca_slot <= 9:
            raise ValueError("CA slot must be 0..9 and exist in the ESP firmware")
    output.mkdir(parents=True, exist_ok=True)
    for name, size in files.items():
        with (output / name).open("wb") as stream:
            # Allocate actual contents, not sparse holes; BL5 must not run these placeholders.
            block=bytes(1024*1024)
            for _ in range(size // len(block)): stream.write(block)
            stream.write(block[:size % len(block)])
    (output / "ROMUPD.UZE").write_bytes(image)
    (output / "UZRECOVR.UZE").write_bytes(image)
    (output / "UZUPD.JRN").write_bytes(bytes(512))
    if url:
        (output / "ROMUPD.CFG").write_text(f"{url}\n{ca_slot}\n", encoding="ascii")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("updater", type=Path)
    parser.add_argument("manifest", type=Path, help="custom manifest or extracted official MANIFEST.JSON")
    parser.add_argument("output", type=Path, help="new staging directory; copy its contents to SD")
    parser.add_argument("--url", help="custom HTTPS manifest URL; omit for preferred Uzenet server")
    parser.add_argument("--ca-slot", type=int, default=0)
    args = parser.parse_args()
    prepare(args.updater, args.manifest, args.output, args.url, args.ca_slot)
    print(f"Prepared {args.output}; placeholder ROMs become usable after verified downloads")
