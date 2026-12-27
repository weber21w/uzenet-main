#!/usr/bin/env python3
"""Pack the user-provided SokobanWorld PCE bank and VM into one UZE payload."""
import re
import struct
import subprocess
import sys
from pathlib import Path
MUSIC_HEADER = 64
MUSIC_REGION = 42 * 512
def parse_vm_header(path: Path) -> dict[str, int]:
    defs = {}
    for line in path.read_text().splitlines():
        m = re.match(r"^#define\s+(PCE_VM_\w+)\s+(\d+)", line.strip())
        if m:
            defs[m.group(1)] = int(m.group(2))
    return defs

def build_pce_audio(root: Path) -> bytes:
    pce_dir = root / "pce_audio"
    blob = (pce_dir / "pce_music_blob.bin").read_bytes()
    vm_code = (pce_dir / "pce_coproc_vm.code.bin").read_bytes()
    vm_data = (pce_dir / "pce_coproc_vm.data.bin").read_bytes()
    vm_hdr = parse_vm_header(pce_dir / "pce_coproc_vm.h")

    # Verify canonical PCE blob layout: reg1(863) + periods(168) + waves(288) + songs(8360) = 9679
    if len(blob) != 9679:
        raise SystemExit(f"pce_music_blob.bin unexpected length {len(blob)} != 9679")

    # Extract minimal non-zero slice of VM .data image (saves ~11 KiB in DAT & upload!)
    nz = [i for i, b in enumerate(vm_data) if b != 0]
    if nz:
        nz_dst = min(nz)
        nz_bytes = vm_data[nz_dst : max(nz) + 1]
    else:
        nz_dst = 0
        nz_bytes = b""

    blob_off = MUSIC_HEADER
    waves_off = blob_off + 863 + 168
    waves_len = 288
    songs_off = blob_off + 863 + 168 + 288
    songs_len = len(blob) - (863 + 168 + 288)
    vm_code_off = blob_off + len(blob)
    vm_nz_off = vm_code_off + len(vm_code)

    hdr = bytearray(MUSIC_HEADER)
    hdr[0:4] = b"PCE5"
    struct.pack_into(
        "<16H", hdr, 4,
        songs_off, songs_len,
        blob_off, len(blob),
        waves_off, waves_len,
        vm_code_off, len(vm_code),
        vm_hdr["PCE_VM_DATA_BYTES"],
        nz_dst, vm_nz_off, len(nz_bytes),
        vm_hdr["PCE_VM_ENTRY_main"],
        vm_hdr["PCE_VM_ENTRY_vm_apu_tick"],
        vm_hdr["PCE_VM_pce_mbox"],
        vm_hdr["PCE_VM_pce_blob"],
    )

    out = bytes(hdr) + blob + vm_code + nz_bytes
    if len(out) > MUSIC_REGION:
        raise SystemExit(f"PCE audio region too small: {len(out)} > {MUSIC_REGION}")
    return out


elf, output = map(Path, sys.argv[1:])
size = subprocess.check_output(["avr-size", "-A", str(elf)], text=True)
sections = dict((name, int(n)) for name, n in re.findall(r"^(\.\w+)\s+(\d+)", size, re.M))
assert sections.get(".text", 0) + sections.get(".data", 0) <= 61440, "Application overlaps bootloader"
payload = bytearray(build_pce_audio(Path(__file__).resolve().parents[1]))
payload[40:48] = b"UZSWAS02"
output.write_bytes(payload)
