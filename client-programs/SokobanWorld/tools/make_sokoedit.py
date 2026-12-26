#!/usr/bin/env python3
from pathlib import Path
import argparse

SIZE = 512 + 13 * 512  # header + 52 records, four 128-byte records per sector

def build():
    data = bytearray(SIZE)
    data[0:8] = b"SOKOEDIT"
    data[8] = 1       # format version
    data[9] = 52      # slots
    data[10:12] = (128).to_bytes(2, "little")
    data[12:16] = b"SW01"
    return data

ap = argparse.ArgumentParser(description="Create a blank Sokoban World custom-level store")
ap.add_argument("output", nargs="?", default="SOKOEDIT.DAT")
ap.add_argument("--force", action="store_true")
a = ap.parse_args()
p = Path(a.output)
if p.exists() and not a.force:
    raise SystemExit(f"{p} already exists; refusing to overwrite saved levels (use --force to reset)")
p.write_bytes(build())
print(f"created {p} ({SIZE} bytes, 52 slots)")
