#!/usr/bin/env python3
"""Compile a C program with vmcc and package it as a UNOS .UAP binary.

UAPP binary layout (22-byte header):
  [0..3]   "UAPP"
  [4]      kind (1 = headless VM, 2 = Z80, 3 = interactive VM GUI w/ SYS_FB_DRAW)
  [5]      input_off_div4 (byte offset / 4 of `input` global in VM_DATA, 0 if none)
  [6..7]   entry_pc (LE16, word address in VM_CODE)
  [8..9]   code_len (LE16, bytes of VM_CODE)
  [10..11] data_len (LE16, bytes of initial VM_DATA; for kind 1/2 this is part of title)
  [12..21] title (10 ASCII bytes, NUL-padded)
  [22..]   code_bytes + data_bytes (for kind 3)
"""
import argparse
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
ROOT = SCRIPT_DIR.parents[2] if len(SCRIPT_DIR.parents) >= 3 else SCRIPT_DIR
VMCC = SCRIPT_DIR / "vmcc" / "vmcc.py"
if not VMCC.exists():
    VMCC = ROOT / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"
if not VMCC.exists():
    VMCC = ROOT.parent / "uzenet-main-vmcc" / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"
if not VMCC.exists():
    VMCC = pathlib.Path.home() / "dev" / "uzenet-main-vmcc" / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"


def build_uapp(src_path: pathlib.Path, out_path: pathlib.Path, title: str | None = None,
               kind: int | None = None, stack: int = 256) -> dict:
    with tempfile.TemporaryDirectory(prefix="vmcc-uapp-") as td:
        stem = pathlib.Path(td) / "app"
        cmd = [sys.executable, str(VMCC), str(src_path), "-o", str(stem), "--stack", str(stack)]
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            raise RuntimeError(res.stderr.strip() or res.stdout.strip() or "vmcc failed")
        code = (stem.parent / "app.code.bin").read_bytes()
        data = (stem.parent / "app.data.bin").read_bytes()
        hdr_text = (stem.parent / "app.h").read_text()

        m_entry = re.search(r"#define\s+\w+_ENTRY_main\s+(\d+)", hdr_text)
        if not m_entry:
            raise RuntimeError("missing main entry point in vmcc output")
        entry_pc = int(m_entry.group(1))

        m_input = re.search(r"#define\s+\w+_input\s+(\d+)", hdr_text)
        input_off = int(m_input.group(1)) if m_input else 0

        if kind is None:
            src_txt = src_path.read_text(encoding="utf-8", errors="ignore")
            if m_input and ("unos_app.h" in src_txt or "UnosAppInput" in src_txt):
                kind = 5
            elif m_input and "UnosTerm80" in src_txt:
                kind = 4
            else:
                kind = 3 if m_input else 1

        is_vm_app = kind in (3, 4, 5)

        # Trim trailing zero bytes from data image (ESP arena zeroes tail automatically)
        trimmed_data = data.rstrip(b"\x00")
        # Align trimmed_data up to 4 bytes
        if len(trimmed_data) & 3:
            trimmed_data += b"\x00" * (4 - (len(trimmed_data) & 3))

        if len(code) > 7680:
            raise RuntimeError(f"code too large ({len(code)} B > 7680 B)")
        if is_vm_app and len(trimmed_data) > 1600:
            raise RuntimeError(f"init data too large ({len(trimmed_data)} B > 1600 B)")

        t = (title or src_path.stem.upper())[:10].encode("ascii", "ignore").ljust(10, b"\x00")
        hdr = struct.pack("<4sBBHHH10s",
                          b"UAPP", kind, (input_off >> 2) & 0xFF,
                          entry_pc, len(code), len(trimmed_data) if is_vm_app else 0, t)
        blob = hdr + code + (trimmed_data if is_vm_app else b"")
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_bytes(blob)
        return {
            "kind": kind,
            "entry_pc": entry_pc,
            "input_off": input_off,
            "code_len": len(code),
            "data_len": len(trimmed_data),
            "full_data_len": len(data),
            "total_bytes": len(blob),
        }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source", type=pathlib.Path)
    ap.add_argument("-o", "--output", type=pathlib.Path, required=True)
    ap.add_argument("--title", default=None)
    ap.add_argument("--kind", type=int, default=None)
    ap.add_argument("--stack", type=int, default=256)
    args = ap.parse_args()
    info = build_uapp(args.source, args.output, args.title, args.kind, args.stack)
    print(f"Built {args.output}: {info}")


if __name__ == "__main__":
    main()
