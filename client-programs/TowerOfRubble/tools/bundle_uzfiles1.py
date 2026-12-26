#!/usr/bin/env python3
"""Append TOWERUBL.DAT to TOWRUBEX.uze as a UZFILES1 trailer (web emulator + SD)."""

from __future__ import annotations

import argparse
import struct
from pathlib import Path

HEADER = 512
MAX_PROGRAM = 61440
BASE = HEADER + MAX_PROGRAM  # 61952


def bundle(uze_path: Path, dat_path: Path) -> None:
    raw = uze_path.read_bytes()
    if len(raw) < HEADER or raw[:6] != b"UZEBOX":
        raise SystemExit(f"Invalid UZE header in {uze_path}")
    prog_size = struct.unpack_from("<I", raw, 8)[0]
    if not 1 <= prog_size <= MAX_PROGRAM:
        raise SystemExit(f"Program size {prog_size} out of range (1..{MAX_PROGRAM})")
    if len(raw) < HEADER + prog_size:
        raise SystemExit(f"Truncated UZE payload in {uze_path}")

    dat = dat_path.read_bytes()
    name = dat_path.name.upper()
    if len(name) > 12:
        raise SystemExit(f"Bundled filename too long: {name}")

    dep = bytearray(struct.pack("<8sHH", b"UZFILES1", 1, 0))
    dep += struct.pack("<12sI", name.encode("ascii"), len(dat))
    dep += dat

    header = bytearray(raw[:HEADER])
    struct.pack_into("<I", header, 405, len(dep))
    body = raw[HEADER : HEADER + prog_size]
    pad = b"\xff" * (MAX_PROGRAM - prog_size)
    out = bytes(header) + body + pad + bytes(dep)

    assert len(out) == BASE + len(dep)
    assert out[BASE : BASE + 8] == b"UZFILES1"
    assert struct.unpack_from("<I", out, 405)[0] == len(dep)
    uze_path.write_bytes(out)
    print(
        f"Bundled {name} ({len(dat)} B) into {uze_path.name} -> {len(out)} B "
        f"(program={prog_size} B, UZFILES1={len(dep)} B)"
    )


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--uze", type=Path, required=True)
    ap.add_argument("--dat", type=Path, required=True)
    args = ap.parse_args()
    bundle(args.uze, args.dat)


if __name__ == "__main__":
    main()
