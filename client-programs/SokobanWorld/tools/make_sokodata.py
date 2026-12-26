#!/usr/bin/env python3
from pathlib import Path
import argparse
import re
import struct

SECTOR = 512
STOCK_LEVELS = 50
STOCK_RECORD = 113
STOCK_REGION = 12 * SECTOR
EP1_OFFSET = SECTOR
EP2_OFFSET = EP1_OFFSET + STOCK_REGION

SOL_INDEX_REGION = SECTOR
EP1_SOL_INDEX = EP2_OFFSET + STOCK_REGION
EP1_SOL_DATA = EP1_SOL_INDEX + SOL_INDEX_REGION
EP1_SOL_DATA_REGION = 7 * SECTOR
EP2_SOL_INDEX = EP1_SOL_DATA + EP1_SOL_DATA_REGION
EP2_SOL_DATA = EP2_SOL_INDEX + SOL_INDEX_REGION
EP2_SOL_DATA_REGION = 10 * SECTOR

CUSTOM_OFFSET = EP2_SOL_DATA + EP2_SOL_DATA_REGION
CUSTOM_SLOTS = 52
CUSTOM_RECORD = 128
CUSTOM_BYTES = CUSTOM_SLOTS * CUSTOM_RECORD
CUSTOM_REGION = 13 * SECTOR

# v6 appends 12 mathematically proven 2-Player-Only Co-op stages right after
# the PCE5 music/VM region. Every earlier offset (stock, solutions, custom
# slots at 22528, PCE5 music at 29184) is 100% unchanged so v2..v5 custom
# levels migrate seamlessly.
MUSIC_OFFSET = CUSTOM_OFFSET + CUSTOM_REGION
MUSIC_HEADER = 64
MUSIC_REGION = 42 * SECTOR   # 21,504 B (blob 9,679 + vm_code ~10,742 + nz ~40 + hdr 64)
COOP_OFFSET = MUSIC_OFFSET + MUSIC_REGION
COOP_LEVELS = 12
COOP_RECORD = 128
COOP_REGION = 3 * SECTOR     # 1,536 B (12 x 128 B)
SIZE = COOP_OFFSET + COOP_REGION
VERSION = 6

NUM_RE = re.compile(r"(?<![A-Za-z_])(?:0[xX][0-9A-Fa-f]+|\d+)")

def extract_array(path: Path, marker: str) -> list[int]:
    text = path.read_text()
    start = text.index(marker) + len(marker)
    end = text.index("};", start)
    body = re.sub(r"//.*?$|/\*.*?\*/", "", text[start:end], flags=re.M | re.S)
    values = [int(v, 0) for v in NUM_RE.findall(body)]
    if any(v < 0 or v > 255 for v in values):
        raise SystemExit(f"{path}: byte outside 0..255")
    return values

def extract_maps(path: Path) -> bytes:
    values = extract_array(path, "const char Maps[] PROGMEM = {")
    expected = STOCK_LEVELS * STOCK_RECORD
    if len(values) != expected:
        raise SystemExit(f"{path}: expected {expected} map bytes, found {len(values)}")
    return bytes(values)

def extract_solutions(path: Path):
    values = extract_array(path, "const char Demos[] PROGMEM = {")
    offsets = [0]
    for i, value in enumerate(values):
        if value == 17:
            offsets.append(i + 1)
    if len(offsets) != STOCK_LEVELS + 1 or offsets[-1] != len(values):
        raise SystemExit(f"{path}: expected {STOCK_LEVELS} terminated solutions")
    if max(b-a for a,b in zip(offsets, offsets[1:])) >= 256:
        raise SystemExit(f"{path}: solution exceeds 255-byte runtime buffer")
    index = bytearray()
    for off in offsets:
        index += off.to_bytes(2, "little")
    return bytes(index), bytes(values)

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

def preserved_custom(path: Path):
    if not path.exists():
        return bytes(CUSTOM_BYTES)
    old = path.read_bytes()
    if len(old) < 32 or old[:8] != b"SOKOEDIT":
        raise SystemExit(f"{path}: unrecognized existing data file; use --force to replace")
    old_slots = old[9]
    old_record = int.from_bytes(old[10:12], "little")
    old_custom = int.from_bytes(old[28:32], "little")
    if old_slots != CUSTOM_SLOTS or old_record != CUSTOM_RECORD:
        raise SystemExit(f"{path}: incompatible custom-level layout; use --force to replace")
    end = old_custom + CUSTOM_BYTES
    if old_custom < SECTOR or end > len(old):
        raise SystemExit(f"{path}: invalid custom-level offset; use --force to replace")
    return old[old_custom:end]

def build(root: Path, custom: bytes | None = None):
    data = bytearray(SIZE)
    data[0:8] = b"SOKOEDIT"
    data[8] = VERSION
    data[9] = CUSTOM_SLOTS
    data[10:12] = CUSTOM_RECORD.to_bytes(2, "little")
    data[12:16] = b"SW06"
    data[16:18] = STOCK_LEVELS.to_bytes(2, "little")
    data[18:20] = STOCK_RECORD.to_bytes(2, "little")
    data[20:24] = EP1_OFFSET.to_bytes(4, "little")
    data[24:28] = EP2_OFFSET.to_bytes(4, "little")
    data[28:32] = CUSTOM_OFFSET.to_bytes(4, "little")
    data[32:36] = EP1_SOL_INDEX.to_bytes(4, "little")
    data[36:40] = EP1_SOL_DATA.to_bytes(4, "little")
    data[40:44] = EP2_SOL_INDEX.to_bytes(4, "little")
    data[44:48] = EP2_SOL_DATA.to_bytes(4, "little")

    ep1 = extract_maps(root / "data" / "ep1Maps.inc")
    ep2 = extract_maps(root / "data" / "ep2Maps.inc")
    data[EP1_OFFSET:EP1_OFFSET+len(ep1)] = ep1
    data[EP2_OFFSET:EP2_OFFSET+len(ep2)] = ep2

    ep1_idx, ep1_sol = extract_solutions(root / "data" / "ep1Demos.inc")
    ep2_idx, ep2_sol = extract_solutions(root / "data" / "ep2Demos.inc")
    if len(ep1_sol) > EP1_SOL_DATA_REGION or len(ep2_sol) > EP2_SOL_DATA_REGION:
        raise SystemExit("solution region is too small")
    data[EP1_SOL_INDEX:EP1_SOL_INDEX+len(ep1_idx)] = ep1_idx
    data[EP1_SOL_DATA:EP1_SOL_DATA+len(ep1_sol)] = ep1_sol
    data[EP2_SOL_INDEX:EP2_SOL_INDEX+len(ep2_idx)] = ep2_idx
    data[EP2_SOL_DATA:EP2_SOL_DATA+len(ep2_sol)] = ep2_sol
    data[48:50] = len(ep1_sol).to_bytes(2, "little")
    data[50:52] = len(ep2_sol).to_bytes(2, "little")

    pce_audio = build_pce_audio(root)
    data[52:56] = MUSIC_OFFSET.to_bytes(4, "little")
    data[56] = 17  # 17 authentic PCE BGM tracks + 7 SFX in PCE5 blob
    data[MUSIC_OFFSET:MUSIC_OFFSET+len(pce_audio)] = pce_audio

    import sys
    sys.path.insert(0, str(root / "tools"))
    from coop_levels import encode_all_coop_records, COOP_LEVEL_COUNT
    coop_blob = encode_all_coop_records()
    if len(coop_blob) != COOP_REGION or COOP_LEVEL_COUNT != COOP_LEVELS:
        raise SystemExit("co-op level table size mismatch")
    data[58:62] = COOP_OFFSET.to_bytes(4, "little")
    data[62] = COOP_LEVELS
    data[COOP_OFFSET:COOP_OFFSET+len(coop_blob)] = coop_blob

    # Store GameEnding text (12 lines: [x, y, NUL-terminated string]) in Sector 0 padding bytes 64..511
    end_lines = [
        (6, 4,  b"WOW44333YOU3DID3IT44"),
        (4, 5,  b"IF3YOU3DID3NOT3USE3EMUZE"),
        (8, 6,  b"THEN3GREAT3JOB444"),
        (4, 8,  b"YOU3ARE3LIKELY3THE3ONLY"),
        (4, 9,  b"PERSON3TO3EVER3SEE3THIS4"),
        (3, 12, b"CONSIDER3YOURSELF3THE3BEST"),
        (3, 13, b"SOKOBAN3WORLD3PLAYER3EVER4"),
        (3, 15, b"THANKS3FOR3PLAYING3ALL3THE"),
        (1, 16, b"WAY3THROUGH43SERIOUSLY3THANKS"),
        (3, 18, b"SORRY3FOR3THE3LAME3ENDING"),
        (3, 19, b"I3AM3JUST3OUT3OF3TIME3NOW"),
        (4, 24, b"CREATED3BY3LEE3WEBER"),
    ]
    end_blob = bytearray()
    for ex, ey, es in end_lines:
        end_blob.append(ex)
        end_blob.append(ey)
        end_blob.extend(es)
        end_blob.append(0)
    assert 64 + len(end_blob) <= SECTOR, f"ending text overflow: {len(end_blob)}"
    data[64:64+len(end_blob)] = end_blob

    if custom is not None:
        if len(custom) != CUSTOM_BYTES:
            raise SystemExit("internal custom-data length mismatch")
        data[CUSTOM_OFFSET:CUSTOM_OFFSET+CUSTOM_BYTES] = custom
    return data

def main():
    ap = argparse.ArgumentParser(description="Create/update Sokoban World stock/solution/custom/PCE-audio SD data store")
    ap.add_argument("output", nargs="?", default="SOKOWRLD.DAT")
    ap.add_argument("--force", action="store_true", help="rebuild and clear all custom levels")
    ap.add_argument("--ensure", action="store_true", help="update read-only data while preserving custom levels")
    a = ap.parse_args()
    root = Path(__file__).resolve().parents[1]
    p = Path(a.output)

    if a.force:
        custom = bytes(CUSTOM_BYTES)
    elif p.exists():
        custom = preserved_custom(p)
    else:
        custom = bytes(CUSTOM_BYTES)

    new = bytes(build(root, custom))
    if p.exists() and not a.force and p.read_bytes() == new:
        print(f"{p} already current ({SIZE} bytes)")
        return
    if p.exists() and not (a.ensure or a.force):
        raise SystemExit(f"{p} already exists; use --ensure to update without losing custom levels")
    existed = p.exists()
    p.write_bytes(new)
    action = "reset" if a.force else ("updated" if existed else "created")
    print(f"{action} {p} ({SIZE} bytes: 2x50 stock + 2x50 solutions + {CUSTOM_SLOTS} custom + PCE5 audio/VM + {COOP_LEVELS} co-op)")

if __name__ == "__main__":
    main()
