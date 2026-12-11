#!/usr/bin/env python3
"""Prepare the fixed UzeSpy updater/recovery files for an SD-card root."""
from __future__ import annotations
import argparse
from pathlib import Path

HEADER = 512
MAX_PROGRAM = 61440
PADDED = HEADER + MAX_PROGRAM
JOURNAL = 512


def fixed_uze(data: bytes) -> bytes:
    if len(data) < HEADER or data[:6] != b"UZEBOX":
        raise SystemExit("not a valid UZE file")
    program = int.from_bytes(data[8:12], "little")
    if not 0 < program <= MAX_PROGRAM:
        raise SystemExit(f"invalid UZE program size {program}")
    used = HEADER + program
    if len(data) < used:
        raise SystemExit(f"truncated UZE: need {used} bytes, got {len(data)}")
    if used > PADDED:
        raise SystemExit("UZE exceeds fixed updater slot")
    return data[:used] + b"\xff" * (PADDED - used)


def main() -> None:
    ap = argparse.ArgumentParser(
        description="Create UZESPY.UZE, UZRECOVR.UZE and UZUPD.JRN for the recovery-safe updater"
    )
    ap.add_argument("input", type=Path, help="freshly built UzeSpy .uze")
    ap.add_argument("output_dir", type=Path, help="SD-root staging directory")
    args = ap.parse_args()

    image = fixed_uze(args.input.read_bytes())
    args.output_dir.mkdir(parents=True, exist_ok=True)
    journal = args.output_dir / "UZUPD.JRN"
    if journal.exists() and any(journal.read_bytes()):
        raise SystemExit("Existing update journal is not empty. Recover the interrupted update before preparing this directory.")
    (args.output_dir / "UZESPY.UZE").write_bytes(image)
    (args.output_dir / "UZRECOVR.UZE").write_bytes(image)
    (args.output_dir / "UZUPD.JRN").write_bytes(bytes(JOURNAL))
    print(f"UZESPY.UZE={len(image)} bytes")
    print(f"UZRECOVR.UZE={len(image)} bytes")
    print(f"UZUPD.JRN={JOURNAL} bytes")


if __name__ == "__main__":
    main()
