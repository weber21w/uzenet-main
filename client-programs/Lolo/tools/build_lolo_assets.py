#!/usr/bin/env python3
"""
Asset & SD Pack Builder for Adventures of Lolo Collection (Uzebox Mode 74).

Extracts 100% of copyrighted puzzle rooms and tile/sprite artwork directly from
the user's own 4 original ROM files (loose .nes/.rom/.mx1 or .zip archives):
  - Campaign 0: Adventures of Lolo (NES)         -> 50 rooms (1-1 .. 10-5)
  - Campaign 1: Adventures of Lolo 2 (NES)       -> 54 rooms (1-1 .. 10-5, PRO-1 .. PRO-4)
  - Campaign 2: Adventures of Lolo 3 (NES)       -> 110 rooms (TRN-01..10, 1-1..20-5)
  - Campaign 3: Eggerland Mystery (MSX)          -> 115 rooms (EM-001..100, EX-01..15)

ROM search order:
  1. --roms <dir> CLI argument (or `make ROMS_DIR=/path/to/roms`)
  2. LOLO_ROMS_DIR environment variable
  3. <project>/roms/   (recommended drop-in folder for end users)
  4. <project>/data/   (legacy dev fallback)

Outputs:
  - data/generated/lolo_bg_tiles.inc  (256 Mode 74 4bpp BG/UI tiles = 8,192 B)
  - data/generated/lolo_sprites.inc   (Mode 74 4bpp sprite tiles, 32 B/tile)
  - src/lolo_assets.h                 (shared constants & tile indices)
  - default/ADV_LOLO.DAT              (appended to ADV_LOLO.uze by packrom)
"""

from __future__ import annotations

import argparse
import hashlib
import math
import os
import struct
import sys
import zipfile
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

ROOT = Path(__file__).resolve().parent.parent
ROMS_DIR = ROOT / "roms"
DATA_DIR = ROOT / "data"
GEN_DIR = DATA_DIR / "generated"
SRC_DIR = ROOT / "src"
DEFAULT_DIR = ROOT / "default"

TRANS = 0xFE  # TRANSLUCENT_COLOR in Makefile

# Canonical 11x11 room grid cell values (stored in ADV_LOLO.DAT)
T_FLOOR         = 0
T_TREE          = 1
T_ROCK          = 2
T_WATER         = 3
T_WATER_UP      = 4
T_WATER_DOWN    = 5
T_WATER_LEFT    = 6
T_WATER_RIGHT   = 7
T_LAVA          = 8
T_SAND          = 9
T_GRASS         = 10
T_ARROW_UP      = 11
T_ARROW_DOWN    = 12
T_ARROW_LEFT    = 13
T_ARROW_RIGHT   = 14
T_BRIDGE_X      = 15
T_BRIDGE_Y      = 16
T_CRUMBLE_X     = 17
T_CRUMBLE_Y     = 18
T_CRUMBLED_X    = 19
T_CRUMBLED_Y    = 20
T_CHEST         = 21
T_CHEST_OPEN    = 22
T_HEART         = 23
T_HEARTSHOT     = 24
T_STAIRS        = 25
T_BURN_BRIDGE_X = 26
T_BURN_BRIDGE_Y = 27
# Special room-load placement markers (converted into entities/masks on load)
T_EMERALD       = 28
T_WARP0         = 29  # 29..36 = 8 respawn warp slots
T_LOLO          = 37
T_SNAKEY        = 38
T_MEDUSA        = 39
T_DON_U         = 40  # 40..43: U, R, D, L
T_GOL_U         = 44  # 44..47: U, R, D, L
T_ALMA_U        = 48  # 48..51: U, R, D, L
T_LEEPER_U      = 52  # 52..55: U, R, D, L
T_SKULL_U       = 56  # 56..59: U, R, D, L
T_ROCKY_U       = 60  # 60..63: U, R, D, L
T_MOBY_U        = 64  # 64..67: U, R, D, L
T_LALA          = 68  # Player 2 (Lala) spawn in 2P Co-op rooms
# New 2P Co-op mechanics terrain tiles (>= 69: stored directly in room.grid[i])
T_ICE           = 69  # Sliding ice floor (human backstop & sliding Framers/Eggs)
T_PLATE         = 70  # Golden pressure plate (opens linked T_GATE while pressed)
T_GATE          = 71  # Retractable iron portcullis gate (closed when no plate pressed)
T_SWITCH        = 72  # Crystal polarity switch (flips all Arrows & Water Currents 180 deg)

PWR_NONE   = 0
PWR_ARROW  = 1
PWR_BRIDGE = 2
PWR_HAMMER = 3

FLAG_UNDERWORLD = 0x01
FLAG_LALA       = 0x02
FLAG_STAIRS     = 0x04
FLAG_SPECIAL    = 0x08
FLAG_COOP       = 0x10

# Password alphabet (16 unambiguous uppercase letters, classic HAL style)
PW_ALPHA = "PBTVQCYHMZGRJDKL"


def make_password(global_idx: int) -> str:
    """Bijective 4-char password in PW_ALPHA^4 for any room index 0..511."""
    # Reversible scramble so consecutive rooms don't look sequential
    code = ((global_idx * 137 + 29) & 0x3FF) ^ 0x1A5
    c0 = (code >> 0) & 0x0F
    c1 = (code >> 4) & 0x0F
    c2 = ((code >> 8) & 0x03) | (((c0 ^ c1) & 0x03) << 2)
    c3 = (c0 + c1 * 3 + c2 * 5 + 7) & 0x0F
    return PW_ALPHA[c0] + PW_ALPHA[c1] + PW_ALPHA[c2] + PW_ALPHA[c3]


def rgb_to_uze(r: int, g: int, b: int) -> int:
    """Convert 8-bit RGB to Uzebox BBGGGRRR byte (avoiding 0xFE translucent)."""
    rr = min(7, (r * 7 + 127) // 255)
    gg = min(7, (g * 7 + 127) // 255)
    bb = min(3, (b * 3 + 127) // 255)
    v = (bb << 6) | (gg << 3) | rr
    if v == TRANS:
        v = 0xFF
    return v


def uze_to_rgb(c: int) -> Tuple[int, int, int]:
    r = ((c >> 0) & 0x07) * 255 // 7
    g = ((c >> 3) & 0x07) * 255 // 7
    b = ((c >> 6) & 0x03) * 255 // 3
    return (r, g, b)


def write_png(path: Path, w: int, h: int, rgb: bytes | bytearray) -> None:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * stride : (y + 1) * stride])
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + chunk(b"IEND", b"")
    )
    path.write_bytes(png)


# Known headerless SHA-1 hashes & friendly descriptions for the 4 original ROMs
ROM_SPECS = {
    "lolo1": {
        "title": "Adventures of Lolo (USA) [NES]",
        "sha1": "adfe24b8cfb6411ddea238058d027ec0458fa3c4",
        "size": 65536,
    },
    "lolo2": {
        "title": "Adventures of Lolo 2 (USA) [NES]",
        "sha1": "fd88715a94381179834eec298f78ec3b51fe43fe",
        "size": 65536,
    },
    "lolo3": {
        "title": "Adventures of Lolo 3 (USA) [NES]",
        "sha1": "6cbd1b3018588d028f5cd69aeef791a92bbc6a95",
        "size": 262144,
    },
    "em": {
        "title": "Eggerland Mystery (Japan) [MSX]",
        "sha1": "e49f66e8ba45d0647c93a57bbc1fb7aba4665a6e",
        "size": 32768,
    },
}


def _identify_rom(data: bytes) -> Optional[Tuple[str, bytes]]:
    """
    Identify one of the 4 required ROMs by content (independent of filename or
    minor iNES header variations). Returns (key, normalized_bytes) or None.
    """
    # NES iNES ROM (16-byte header + PRG + CHR)
    if len(data) >= 16 and data[:4] == b"NES\x1a":
        prg_sz = data[4] * 16384
        chr_sz = data[5] * 8192
        body = data[16 : 16 + prg_sz + chr_sz]
        if len(body) != prg_sz + chr_sz:
            return None
        sha1 = hashlib.sha1(body).hexdigest()
        for key in ("lolo1", "lolo2", "lolo3"):
            if sha1 == ROM_SPECS[key]["sha1"]:
                return key, data
        # Structural fallback for alternate clean USA dumps
        if prg_sz == 32768 and chr_sz == 32768:
            if body[:8] == bytes.fromhex("20aed9a50029e709"):
                return "lolo1", data
            if body[:8] == bytes.fromhex("a9008df006858885"):
                return "lolo2", data
        elif prg_sz == 131072 and chr_sz == 131072:
            if body[:8] == bytes.fromhex("074cd91105af808a"):
                return "lolo3", data
        return None

    # MSX 32KB ROM (Eggerland Mystery)
    if len(data) == 32768 and data[:2] == b"AB":
        sha1 = hashlib.sha1(data).hexdigest()
        if sha1 == ROM_SPECS["em"]["sha1"] or data[:8] == bytes.fromhex("4142104000000000"):
            return "em", data
    return None


def _scan_rom_dir(directory: Path, found: Dict[str, Tuple[bytes, str]]) -> None:
    if not directory.is_dir():
        return
    rom_exts = {".nes", ".rom", ".mx1", ".msx", ".bin"}
    for entry in sorted(directory.iterdir()):
        if not entry.is_file():
            continue
        ext = entry.suffix.lower()
        if ext == ".zip":
            try:
                with zipfile.ZipFile(entry) as zf:
                    for info in zf.infolist():
                        if info.is_dir() or info.file_size > 2 * 1024 * 1024:
                            continue
                        raw = zf.read(info)
                        res = _identify_rom(raw)
                        if res and res[0] not in found:
                            found[res[0]] = (res[1], f"{entry.name}::{info.filename}")
            except zipfile.BadZipFile:
                continue
        elif ext in rom_exts:
            if entry.stat().st_size > 2 * 1024 * 1024:
                continue
            res = _identify_rom(entry.read_bytes())
            if res and res[0] not in found:
                found[res[0]] = (res[1], str(entry))


def load_roms(roms_dir: Optional[Path] = None) -> Dict[str, bytes]:
    search_dirs: List[Path] = []
    if roms_dir is not None:
        search_dirs.append(roms_dir)
    env_dir = os.environ.get("LOLO_ROMS_DIR")
    if env_dir:
        search_dirs.append(Path(env_dir))
    search_dirs.extend([ROMS_DIR, DATA_DIR])

    # Deduplicate while preserving priority order
    seen_dirs = set()
    ordered_dirs: List[Path] = []
    for d in search_dirs:
        rp = d.resolve()
        if rp not in seen_dirs:
            seen_dirs.add(rp)
            ordered_dirs.append(d)

    found: Dict[str, Tuple[bytes, str]] = {}
    for d in ordered_dirs:
        _scan_rom_dir(d, found)
        if len(found) == len(ROM_SPECS):
            break

    missing = [k for k in ("lolo1", "lolo2", "lolo3", "em") if k not in found]
    if missing:
        lines = [
            "",
            "ERROR: Missing required original ROM(s) to build Adventures of Lolo Collection.",
            "All copyrighted artwork and puzzle rooms are extracted from your own ROMs at build time.",
            "",
            "Status:",
        ]
        for k in ("lolo1", "lolo2", "lolo3", "em"):
            st = f"FOUND ({found[k][1]})" if k in found else "MISSING"
            lines.append(f"  - {ROM_SPECS[k]['title']:38s}: {st}")
        lines.extend([
            "",
            f"Searched directories: {', '.join(str(d) for d in ordered_dirs)}",
            "",
            "How to build:",
            f"  1. Place the 4 ROM files (loose .nes/.rom/.mx1 or .zip archives) in: {ROMS_DIR}",
            "     (filenames do not matter — ROMs are auto-detected by content).",
            "  2. Or pass a custom path:  make -C default ROMS_DIR=/path/to/your/roms",
            "     or set environment variable LOLO_ROMS_DIR=/path/to/your/roms",
            "",
        ])
        sys.stderr.write("\n".join(lines))
        sys.exit(1)

    print("Loaded original ROMs:")
    for k in ("lolo1", "lolo2", "lolo3", "em"):
        print(f"  [{k:5s}] {found[k][1]}")
    return {k: found[k][0] for k in ("lolo1", "lolo2", "lolo3", "em")}


def decode_hal_grid(stream: bytes, start: int = 0) -> Tuple[List[List[int]], int]:
    prev = [0] * 16
    rows: List[List[int]] = []
    pos = start
    for _ in range(15):
        row: List[int] = []
        while len(row) < 16:
            a = stream[pos]
            pos += 1
            if a < 0xF0:
                row.append(a)
            elif a == 0xFF:
                cnt = stream[pos] + 2
                val = stream[pos + 1]
                pos += 2
                row.extend([val] * cnt)
            else:
                cnt = (a - 0xEF) + 1
                row.extend([0xFF] * cnt)
        if len(row) != 16:
            raise ValueError(f"Bad HAL RLE row length {len(row)}")
        for x in range(16):
            if row[x] == 0xFF:
                row[x] = prev[x]
            prev[x] = row[x]
        rows.append(row)
    return rows, pos - start


def map_nes_tile(v: int, game: int, has_lava_nearby: bool = False) -> int:
    """Map NES Lolo 1/2/3 metatile ID to canonical T_* ID."""
    if v == 0x40:
        return T_FLOOR
    if v == 0x0E:
        return T_TREE
    if v == 0x0D:
        return T_ROCK
    if v == 0x0F:
        return T_LAVA
    if v == 0x3E:
        return T_WATER
    # Exact NES HAL mapping verified in lolo1 ($C1F3), lolo2 ($BA4A), lolo3 (0x150D0):
    #   (tile - 0x3A) -> 0=UP, 1=RIGHT, 2=DOWN, 3=LEFT!
    if v == 0x3A:
        return T_WATER_UP
    if v == 0x3B:
        return T_WATER_RIGHT
    if v == 0x3C:
        return T_WATER_DOWN
    if v == 0x3D:
        return T_WATER_LEFT
    if v == 0x41:
        return T_GRASS
    if v == 0x42:
        return T_SAND
    if v == 0x43:
        return T_BRIDGE_Y
    if v == 0x44:
        return T_BRIDGE_X
    if v == 0x47:
        return T_ARROW_DOWN
    if v == 0x48:
        return T_ARROW_LEFT
    if v == 0x49:
        return T_ARROW_UP
    if v == 0x4A:
        return T_ARROW_RIGHT
    if v == 0x4B:
        return T_EMERALD
    if v == 0x4C:
        return T_HEART
    if v == 0x4D:
        return T_HEARTSHOT
    if v == 0x70 and game == 0:
        return T_STAIRS
    if v == 0xBF and game == 1:
        return T_STAIRS
    # Auto-tiled Sand (Lolo 2 & 3: 0x6C..0x7F)
    if game in (1, 2) and 0x6C <= v <= 0x7F:
        return T_SAND
    # Auto-tiled Grass (Lolo 2: 0xA0..0xAF; Lolo 3: 0xB0..0xBF)
    if game == 1 and 0xA0 <= v <= 0xAF:
        return T_GRASS
    if game == 2 and 0xB0 <= v <= 0xBF:
        return T_GRASS
    # Crumbling bridges in Lolo 3
    if game == 2 and v == 0xAC:
        return T_CRUMBLE_X
    if game == 2 and v == 0xAE:
        return T_CRUMBLE_Y
    # Respawn warp holes
    if game == 1 and 0xC5 <= v <= 0xCC:
        return T_WARP0 + (v - 0xC5)
    if game == 2 and 0xD5 <= v <= 0xDC:
        return T_WARP0 + (v - 0xD5)
    # Player start & Chest
    if (game in (0, 1) and v == 0xC0) or (game == 2 and v == 0xD0):
        return T_LOLO
    if (game in (0, 1) and v == 0xD4) or (game == 2 and v == 0xE4):
        return T_CHEST
    # Enemies (common across Lolo 1, 2, 3)
    if 0x80 <= v <= 0x83:
        return T_LEEPER_U + (v - 0x80)
    if 0x84 <= v <= 0x87:
        return T_ROCKY_U + (v - 0x84)
    if 0x88 <= v <= 0x8B:
        return T_ALMA_U + (v - 0x88)
    if 0x8C <= v <= 0x8F:
        return T_GOL_U + (v - 0x8C)
    if 0x90 <= v <= 0x93:
        return T_DON_U + (v - 0x90)
    if v == 0x94:
        return T_MEDUSA
    if 0x98 <= v <= 0x9B:
        return T_SKULL_U + (v - 0x98)
    if v == 0x9C:
        return T_SNAKEY
    if game == 2 and 0xA0 <= v <= 0xA3:
        return T_MOBY_U + (v - 0xA0)
    raise ValueError(f"Unmapped NES tile 0x{v:02x} in game {game}")


def parse_nes_room(
    rows: List[List[int]],
    game: int,
    campaign_idx: int,
    floor_num: int,
    room_num: int,
    label: str,
    special_flag: int = 0,
) -> dict:
    # Flip vertical: r12 is top row (y=0), r2 is bottom row (y=10)
    grid = [0] * 121
    has_stairs = False
    for y in range(11):
        src_row = rows[12 - y]
        for x in range(11):
            t = map_nes_tile(src_row[2 + x], game)
            if t == T_STAIRS:
                has_stairs = True
            grid[y * 11 + x] = t

    # Top wall door is in rows[13][2..12] as tile 0x21
    door_pos = 0xFF
    for x in range(11):
        if rows[13][2 + x] == 0x21:
            door_pos = x
            break
    if door_pos == 0xFF and not has_stairs:
        # Fallback: default center door if neither door nor stairs detected
        door_pos = 5

    # Powers in rows[0]
    r0 = rows[0]
    pbase = 0xD1 if game == 2 else 0xC1
    ptypes = [0, 0, 0]
    phearts = [0, 0, 0]
    for s in range(3):
        pt = r0[s * 2] - pbase
        ph = r0[s * 2 + 1] - 0xE0
        if 1 <= pt <= 3 and ph >= 0:
            ptypes[s] = pt
            phearts[s] = min(31, ph)

    flags = special_flag
    if has_stairs:
        flags |= FLAG_STAIRS
    if r0[12] > 0xE0:
        flags |= FLAG_UNDERWORLD
    # In Lolo 3, alternating levels feature Lala (even levels >= 2, or rooms where Lala takes over)
    if game == 2 and floor_num > 0 and (floor_num % 2 == 0):
        flags |= FLAG_LALA

    return {
        "grid": grid,
        "door_pos": door_pos,
        "flags": flags,
        "campaign": campaign_idx,
        "power_type": ptypes,
        "power_hearts": phearts,
        "floor": floor_num,
        "room_in_floor": room_num,
        "label": label,
    }


def decode_eggerland_rooms(em: bytes) -> List[dict]:
    pos = 0x2D88
    rooms: List[dict] = []
    em_map = {
        0x00: T_ROCK,
        0x08: T_FLOOR,
        0x10: T_MEDUSA,
        0x18: T_SKULL_U + 2,  # Skull facing down
        0x20: T_SNAKEY,
        0x28: T_ALMA_U + 2,   # Alma facing down
        0x30: T_GOL_U + 3,    # Gol left
        0x38: T_EMERALD,
        0x40: T_HEART,
        0x48: T_GOL_U + 1,    # Gol right
        0x50: T_GOL_U + 0,    # Gol up
        0x58: T_GOL_U + 2,    # Gol down
        0x60: T_ARROW_UP,
        0x68: T_ARROW_DOWN,
        0x70: T_ARROW_RIGHT,
        0x78: T_ARROW_LEFT,
        0x80: T_WARP0,        # Respawn slot (enumerated per room)
        0x88: T_LOLO,
        0x90: T_WATER,
        0xA0: T_WATER_UP,
        0xA8: T_HEARTSHOT,
        0xB0: T_WATER_DOWN,
        0xC0: T_WATER_LEFT,
        0xD0: T_WATER_RIGHT,
        0xE0: T_BRIDGE_Y,
        0xE8: T_BRIDGE_X,
        0xF0: T_CHEST,
        0xF8: T_CHEST,
    }
    # Eggerland hdr3 power code: 0x40=Bridge(2), 0x80=Arrow(1), 0xC0=Hammer(3)
    em_pwr_map = {0: PWR_NONE, 1: PWR_BRIDGE, 2: PWR_ARROW, 3: PWR_HAMMER}

    for idx in range(115):
        h3 = em[pos : pos + 3]
        h2 = em[pos + 3 : pos + 5]
        ctrl = em[pos + 5]
        pos += 6
        n = ctrl & 0x7F
        cm = bool(ctrl & 0x80)
        raw_grid = [0] * 121
        gidx = 0
        col_rem = 11
        for _ in range(n):
            b = em[pos]
            pos += 1
            cnt = (b & 7) + 1
            tile = b & 0xF8
            for _ in range(cnt):
                raw_grid[gidx] = tile
                if not cm:
                    gidx += 1
                else:
                    gidx += 11
                    col_rem -= 1
                    if col_rem == 0:
                        gidx -= 120
                        col_rem = 11

        grid = [0] * 121
        warp_cnt = 0
        for i, v in enumerate(raw_grid):
            if v == 0x80:
                grid[i] = T_WARP0 + min(7, warp_cnt)
                warp_cnt += 1
            else:
                grid[i] = em_map[v]

        ptypes = [0, 0, 0]
        phearts = [0, 0, 0]
        for s in range(3):
            b = h3[s]
            pt = em_pwr_map[(b >> 6) & 3]
            ph = b & 0x3F
            if pt != PWR_NONE:
                ptypes[s] = pt
                phearts[s] = min(31, ph)

        # Eggerland Mystery has a chest/door right on the playfield! When opened & captured,
        # the room immediately completes (or opens the top exit door at chest X!).
        # Placing door at chest column (or center) keeps gameplay 100% consistent and rewarding!
        chest_x = (h2[1] >> 4) & 0x0F
        if chest_x > 10:
            chest_x = 5
        flags = FLAG_SPECIAL if idx >= 100 else 0
        if idx < 100:
            floor_num = idx // 10 + 1
            room_num = idx % 10 + 1
            label = f"EM-{idx+1:03d}"
        else:
            floor_num = 11
            room_num = idx - 99
            label = f"EX-{idx-99:02d}"

        rooms.append({
            "grid": grid,
            "door_pos": chest_x,
            "flags": flags,
            "campaign": 3,
            "power_type": ptypes,
            "power_hearts": phearts,
            "floor": floor_num,
            "room_in_floor": room_num,
            "label": label,
        })
    return rooms


def extract_all_rooms(roms: Dict[str, bytes]) -> Tuple[List[dict], List[Tuple[int, int]]]:
    all_rooms: List[dict] = []
    campaigns: List[Tuple[int, int]] = []

    # --- Campaign 0: Adventures of Lolo (50 rooms) ---
    c0_start = len(all_rooms)
    l1 = roms["lolo1"]
    prg1, chr1 = l1[16 : 16 + 32768], l1[16 + 32768 :]
    ptrs1 = struct.unpack_from("<50H", prg1, 0x3A5A)
    banks1 = list(prg1[0x3AF0 : 0x3AF0 + 50])
    for i in range(50):
        rows, _ = decode_hal_grid(chr1, banks1[i] * 0x1000 + ptrs1[i])
        fl = i // 5 + 1
        rm = i % 5 + 1
        all_rooms.append(parse_nes_room(rows, 0, 0, fl, rm, f"{fl}-{rm}"))
    campaigns.append((c0_start, len(all_rooms) - c0_start))

    # --- Campaign 1: Adventures of Lolo 2 (50 normal + 4 PRO = 54 rooms) ---
    c1_start = len(all_rooms)
    l2 = roms["lolo2"]
    prg2, chr2 = l2[16 : 16 + 32768], l2[16 + 32768 :]
    for i in range(50):
        p = struct.unpack_from("<H", prg2, 0x3384 + i * 2)[0]
        rows, _ = decode_hal_grid(chr2, 0x6000 + p)
        fl = i // 5 + 1
        rm = i % 5 + 1
        all_rooms.append(parse_nes_room(rows, 1, 1, fl, rm, f"{fl}-{rm}"))
    for j, p in enumerate((0x7D46, 0x7DD3, 0x7E30, 0x7EAD)):
        rows, _ = decode_hal_grid(prg2, p)
        all_rooms.append(parse_nes_room(rows, 1, 1, 11, j + 1, f"PRO-{j+1}", FLAG_SPECIAL))
    campaigns.append((c1_start, len(all_rooms) - c1_start))

    # --- Campaign 2: Adventures of Lolo 3 (10 Training + 100 Main = 110 rooms) ---
    c2_start = len(all_rooms)
    l3 = roms["lolo3"]
    prg3 = l3[16 : 16 + 131072]
    bank7 = prg3[7 * 16384 : 8 * 16384]
    lo3 = bank7[0x2DB6 : 0x2DB6 + 110]
    hi3 = bank7[0x2E24 : 0x2E24 + 110]
    for i in range(110):
        p = lo3[i] | (hi3[i] << 8)
        b = 1 if i < 40 else (2 if i < 60 else (1 if i < 80 else 6))
        rows, _ = decode_hal_grid(prg3, b * 16384 + (p - 0x8000))
        if i < 10:
            fl = 0
            rm = i + 1
            lbl = f"TRN-{rm:02d}"
            sp = FLAG_SPECIAL
        else:
            m = i - 10
            fl = m // 5 + 1
            rm = m % 5 + 1
            lbl = f"{fl}-{rm}"
            sp = 0
        all_rooms.append(parse_nes_room(rows, 2, 2, fl, rm, lbl, sp))
    campaigns.append((c2_start, len(all_rooms) - c2_start))

    # --- Campaign 3: Eggerland Mystery (100 Main + 15 Extra = 115 rooms) ---
    c3_start = len(all_rooms)
    em_rooms = decode_eggerland_rooms(roms["em"])
    all_rooms.extend(em_rooms)
    campaigns.append((c3_start, len(all_rooms) - c3_start))

    # --- Campaign 4: 2-Player Co-op (25 custom solver-proven rooms, C1-1..C5-5) ---
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from coop_levels import get_coop_rooms
    c4_start = len(all_rooms)
    coop_rooms = get_coop_rooms()
    all_rooms.extend(coop_rooms)
    campaigns.append((c4_start, len(coop_rooms)))

    # Pack valid room records (no passwords needed — Alter Ego EEPROM progress!)
    for rm in all_rooms:
        rm["password"] = "    "

    return all_rooms, campaigns


# ---------------------------------------------------------------------------
# Minimal Pure-Python 6502 CPU for Authentic 2A03 Register Stream Extraction
# Runs the native HAL sound drivers directly from the user's Lolo 1/2/3 ROMs!
# ---------------------------------------------------------------------------
def _capture_nes_2a03_track(
    prg: bytes,
    reset_addr: int,
    start_addr: int,
    play_addr: int,
    track_id: int,
    max_frames: int = 3600,
    loop_hint: bool = True,
) -> Tuple[List[List[Tuple[int, int]]], Optional[int]]:
    """
    Execute the original NES 6502 sound driver directly from PRG-ROM and capture
    60 Hz $4000-$400F register writes. Returns (frames, loop_frame_or_None).
    """
    ram = bytearray(0x800)
    writes: List[Tuple[int, int]] = []

    def rb(a: int) -> int:
        a &= 0xFFFF
        if a < 0x2000:
            return ram[a & 0x7FF]
        if a >= 0x8000:
            return prg[a - 0x8000]
        return 0

    def wb(a: int, v: int) -> None:
        a &= 0xFFFF
        v &= 0xFF
        if a < 0x2000:
            ram[a & 0x7FF] = v
        elif 0x4000 <= a <= 0x400F:
            writes.append((a - 0x4000, v))

    def jsr(target: int, a: int = 0) -> None:
        A, X, Y, SP, P = a & 0xFF, 0, 0, 0xFB, 0x24
        ram[0x1FD] = 0
        ram[0x1FC] = 0
        PC = target
        for _ in range(50000):
            if PC == 0x0001:
                break
            op = prg[PC - 0x8000] if PC >= 0x8000 else ram[PC & 0x7FF]
            PC = (PC + 1) & 0xFFFF
            if op == 0xA9: A = rb(PC); PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xA5: A = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xB5: A = ram[(rb(PC) + X) & 0xFF]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xAD: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; A = rb(ad); P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xBD: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; A = rb(ad); P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xB9: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; A = rb(ad); P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xA1: p = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF; A = rb(ram[p] | (ram[(p + 1) & 0xFF] << 8)); P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xB1: p = rb(PC); PC = (PC + 1) & 0xFFFF; A = rb((ram[p] | (ram[(p + 1) & 0xFF] << 8)) + Y); P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xA2: X = rb(PC); PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xA6: X = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xB6: X = ram[(rb(PC) + Y) & 0xFF]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xAE: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; X = rb(ad); P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xBE: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; X = rb(ad); P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xA0: Y = rb(PC); PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0xA4: Y = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0xB4: Y = ram[(rb(PC) + X) & 0xFF]; PC = (PC + 1) & 0xFFFF; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0xAC: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; Y = rb(ad); P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0xBC: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; Y = rb(ad); P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0x85: ram[rb(PC)] = A; PC = (PC + 1) & 0xFFFF
            elif op == 0x95: ram[(rb(PC) + X) & 0xFF] = A; PC = (PC + 1) & 0xFFFF
            elif op == 0x8D: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; wb(ad, A)
            elif op == 0x9D: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; wb(ad, A)
            elif op == 0x99: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; wb(ad, A)
            elif op == 0x81: p = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF; wb(ram[p] | (ram[(p + 1) & 0xFF] << 8), A)
            elif op == 0x91: p = rb(PC); PC = (PC + 1) & 0xFFFF; wb((ram[p] | (ram[(p + 1) & 0xFF] << 8)) + Y, A)
            elif op == 0x86: ram[rb(PC)] = X; PC = (PC + 1) & 0xFFFF
            elif op == 0x96: ram[(rb(PC) + Y) & 0xFF] = X; PC = (PC + 1) & 0xFFFF
            elif op == 0x8E: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; wb(ad, X)
            elif op == 0x84: ram[rb(PC)] = Y; PC = (PC + 1) & 0xFFFF
            elif op == 0x94: ram[(rb(PC) + X) & 0xFF] = Y; PC = (PC + 1) & 0xFFFF
            elif op == 0x8C: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; wb(ad, Y)
            elif op == 0xAA: X = A; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xA8: Y = A; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0x8A: A = X; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x98: A = Y; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0xBA: X = SP; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0x9A: SP = X
            elif op == 0x48: ram[0x100 + SP] = A; SP = (SP - 1) & 0xFF
            elif op == 0x68: SP = (SP + 1) & 0xFF; A = ram[0x100 + SP]; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x08: ram[0x100 + SP] = P | 0x30; SP = (SP - 1) & 0xFF
            elif op == 0x28: SP = (SP + 1) & 0xFF; P = (ram[0x100 + SP] & ~0x10) | 0x20
            elif op in (0x69, 0x65, 0x75, 0x6D, 0x7D, 0x79, 0x61, 0x71, 0xE9, 0xE5, 0xF5, 0xED, 0xFD, 0xF9, 0xE1, 0xF1):
                lo = op & 0x1F
                if lo == 0x09: v = rb(PC); PC = (PC + 1) & 0xFFFF
                elif lo == 0x05: v = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF
                elif lo == 0x15: v = ram[(rb(PC) + X) & 0xFF]; PC = (PC + 1) & 0xFFFF
                elif lo == 0x0D: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x1D: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x19: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x01: p = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF; v = rb(ram[p] | (ram[(p + 1) & 0xFF] << 8))
                else: p = rb(PC); PC = (PC + 1) & 0xFFFF; v = rb((ram[p] | (ram[(p + 1) & 0xFF] << 8)) + Y)
                if op >= 0xE0:
                    v ^= 0xFF
                r = A + v + (P & 1)
                ov = (~(A ^ v) & (A ^ r) & 0x80) != 0
                A = r & 0xFF
                P = (P & ~0xC3) | (1 if r > 0xFF else 0) | (0x40 if ov else 0) | (A & 0x80) | (2 if A == 0 else 0)
            elif op in (0x29, 0x25, 0x35, 0x2D, 0x3D, 0x39, 0x21, 0x31, 0x09, 0x05, 0x15, 0x0D, 0x1D, 0x19, 0x01, 0x11, 0x49, 0x45, 0x55, 0x4D, 0x5D, 0x59, 0x41, 0x51):
                lo = op & 0x1F
                if lo == 0x09: v = rb(PC); PC = (PC + 1) & 0xFFFF
                elif lo == 0x05: v = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF
                elif lo == 0x15: v = ram[(rb(PC) + X) & 0xFF]; PC = (PC + 1) & 0xFFFF
                elif lo == 0x0D: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x1D: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x19: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif lo == 0x01: p = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF; v = rb(ram[p] | (ram[(p + 1) & 0xFF] << 8))
                else: p = rb(PC); PC = (PC + 1) & 0xFFFF; v = rb((ram[p] | (ram[(p + 1) & 0xFF] << 8)) + Y)
                if op < 0x20: A |= v
                elif op < 0x40: A &= v
                else: A ^= v
                P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x24: v = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF; P = (P & ~0xC2) | (v & 0xC0) | (2 if (A & v) == 0 else 0)
            elif op == 0x2C: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; v = rb(ad); P = (P & ~0xC2) | (v & 0xC0) | (2 if (A & v) == 0 else 0)
            elif op in (0xC9, 0xC5, 0xD5, 0xCD, 0xDD, 0xD9, 0xC1, 0xD1, 0xE0, 0xE4, 0xEC, 0xC0, 0xC4, 0xCC):
                reg = X if op in (0xE0, 0xE4, 0xEC) else (Y if op in (0xC0, 0xC4, 0xCC) else A)
                if op in (0xC9, 0xE0, 0xC0): v = rb(PC); PC = (PC + 1) & 0xFFFF
                elif op in (0xC5, 0xE4, 0xC4): v = ram[rb(PC)]; PC = (PC + 1) & 0xFFFF
                elif op == 0xD5: v = ram[(rb(PC) + X) & 0xFF]; PC = (PC + 1) & 0xFFFF
                elif op in (0xCD, 0xEC, 0xCC): ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif op == 0xDD: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif op == 0xD9: ad = (rb(PC) | (rb(PC + 1) << 8)) + Y; PC = (PC + 2) & 0xFFFF; v = rb(ad)
                elif op == 0xC1: p = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF; v = rb(ram[p] | (ram[(p + 1) & 0xFF] << 8))
                else: p = rb(PC); PC = (PC + 1) & 0xFFFF; v = rb((ram[p] | (ram[(p + 1) & 0xFF] << 8)) + Y)
                r = (reg - v) & 0xFF
                P = (P & ~0x83) | (1 if reg >= v else 0) | (r & 0x80) | (2 if r == 0 else 0)
            elif op == 0xE8: X = (X + 1) & 0xFF; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xCA: X = (X - 1) & 0xFF; P = (P & ~0x82) | (X & 0x80) | (2 if X == 0 else 0)
            elif op == 0xC8: Y = (Y + 1) & 0xFF; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op == 0x88: Y = (Y - 1) & 0xFF; P = (P & ~0x82) | (Y & 0x80) | (2 if Y == 0 else 0)
            elif op in (0xE6, 0xF6, 0xEE, 0xFE, 0xC6, 0xD6, 0xCE, 0xDE):
                if op in (0xE6, 0xC6): ad = rb(PC); PC = (PC + 1) & 0xFFFF
                elif op in (0xF6, 0xD6): ad = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF
                elif op in (0xEE, 0xCE): ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF
                else: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF
                v = (rb(ad) + (1 if op >= 0xE0 else -1)) & 0xFF
                wb(ad, v)
                P = (P & ~0x82) | (v & 0x80) | (2 if v == 0 else 0)
            elif op == 0x0A: P = (P & ~1) | (A >> 7); A = (A << 1) & 0xFF; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x4A: P = (P & ~1) | (A & 1); A >>= 1; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x2A: c = P & 1; P = (P & ~1) | (A >> 7); A = ((A << 1) | c) & 0xFF; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op == 0x6A: c = (P & 1) << 7; P = (P & ~1) | (A & 1); A = (A >> 1) | c; P = (P & ~0x82) | (A & 0x80) | (2 if A == 0 else 0)
            elif op in (0x06, 0x16, 0x0E, 0x1E, 0x46, 0x56, 0x4E, 0x5E, 0x26, 0x36, 0x2E, 0x3E, 0x66, 0x76, 0x6E, 0x7E):
                lo = op & 0x1F
                if lo == 0x06: ad = rb(PC); PC = (PC + 1) & 0xFFFF
                elif lo == 0x16: ad = (rb(PC) + X) & 0xFF; PC = (PC + 1) & 0xFFFF
                elif lo == 0x0E: ad = rb(PC) | (rb(PC + 1) << 8); PC = (PC + 2) & 0xFFFF
                else: ad = (rb(PC) | (rb(PC + 1) << 8)) + X; PC = (PC + 2) & 0xFFFF
                v = rb(ad)
                if op < 0x20: P = (P & ~1) | (v >> 7); v = (v << 1) & 0xFF
                elif op < 0x40: c = P & 1; P = (P & ~1) | (v >> 7); v = ((v << 1) | c) & 0xFF
                elif op < 0x60: P = (P & ~1) | (v & 1); v >>= 1
                else: c = (P & 1) << 7; P = (P & ~1) | (v & 1); v = (v >> 1) | c
                wb(ad, v)
                P = (P & ~0x82) | (v & 0x80) | (2 if v == 0 else 0)
            elif op in (0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0):
                off = rb(PC); PC = (PC + 1) & 0xFFFF
                if op == 0x10: cond = (P & 0x80) == 0
                elif op == 0x30: cond = (P & 0x80) != 0
                elif op == 0x50: cond = (P & 0x40) == 0
                elif op == 0x70: cond = (P & 0x40) != 0
                elif op == 0x90: cond = (P & 0x01) == 0
                elif op == 0xB0: cond = (P & 0x01) != 0
                elif op == 0xD0: cond = (P & 0x02) == 0
                else: cond = (P & 0x02) != 0
                if cond:
                    PC = (PC + (off - 256 if off >= 128 else off)) & 0xFFFF
            elif op == 0x4C: PC = rb(PC) | (rb(PC + 1) << 8)
            elif op == 0x6C: ad = rb(PC) | (rb(PC + 1) << 8); PC = rb(ad) | (rb((ad & 0xFF00) | ((ad + 1) & 0xFF)) << 8)
            elif op == 0x20:
                t = rb(PC) | (rb(PC + 1) << 8); ret = (PC + 1) & 0xFFFF
                ram[0x100 + SP] = ret >> 8; SP = (SP - 1) & 0xFF
                ram[0x100 + SP] = ret & 0xFF; SP = (SP - 1) & 0xFF
                PC = t
            elif op == 0x60:
                SP = (SP + 1) & 0xFF; lo = ram[0x100 + SP]
                SP = (SP + 1) & 0xFF; hi = ram[0x100 + SP]
                PC = ((lo | (hi << 8)) + 1) & 0xFFFF
            elif op == 0x18: P &= ~1
            elif op == 0x38: P |= 1
            elif op == 0x58: P &= ~4
            elif op == 0x78: P |= 4
            elif op == 0xB8: P &= ~0x40
            elif op == 0xD8: P &= ~8
            elif op == 0xF8: P |= 8
            elif op == 0xEA: pass
            else:
                raise RuntimeError(f"Unhandled 6502 op 0x{op:02X}")

    jsr(reset_addr)
    jsr(start_addr, track_id)

    raw_frames: List[List[Tuple[int, int]]] = []
    seen_ram: Dict[bytes, int] = {}
    loop_start: Optional[int] = None
    prev = [-1] * 16
    silent_run = 0
    last_active = 0

    for f in range(max_frames):
        writes.clear()
        jsr(play_addr)
        # Deduplicate per-frame writes preserving final value + $4003/$4007/$400B/$400F note triggers
        per_reg: Dict[int, int] = {}
        for r, v in writes:
            per_reg[r] = v
        eff: List[Tuple[int, int]] = []
        for r in sorted(per_reg.keys()):
            v = per_reg[r]
            if r in (3, 7, 11, 15) or prev[r] != v:
                prev[r] = v
                eff.append((r, v))
        raw_frames.append(eff)
        if eff:
            last_active = f
            silent_run = 0
        else:
            silent_run += 1

        if loop_hint:
            st = bytes(ram[:0x100]) + bytes(ram[0x200:])
            if f > 60 and st in seen_ram and (f - seen_ram[st]) >= 240:
                loop_start = seen_ram[st]
                raw_frames = raw_frames[:f]
                break
            seen_ram[st] = f
        elif silent_run > 45 and f > 30:
            raw_frames = raw_frames[: last_active + 1]
            break

    # Fallback sliding-window loop detection for tracks with free-running ZP counters
    if loop_hint and loop_start is None:
        win = 180
        wseen: Dict[Tuple, int] = {}
        for f in range(len(raw_frames) - win):
            key = tuple(tuple(fr) for fr in raw_frames[f : f + win])
            if any(key) and key in wseen and (f - wseen[key]) >= 300:
                loop_start = wseen[key]
                raw_frames = raw_frames[:f]
                break
            if any(key):
                wseen[key] = f
        if loop_start is None:
            loop_start = 0

    return raw_frames, loop_start


def _encode_2a03_stream(frames: List[List[Tuple[int, int]]], loop_frame: Optional[int]) -> Tuple[bytes, int, bool]:
    """
    Encode 60 Hz 2A03 register frames into a compact streaming byte format:
      0x00..0x7F : wait (N + 1) frames with no register writes (max 128 frames/byte)
      0x80..0x8F : ((cmd & 0x0F) + 1) pairs of (reg, val) applied this frame (1..16 regs)
      0xFE       : loop back to track loop_off
      0xFF       : stop (oneshot complete)
    Returns (stream_bytes, loop_byte_offset, is_looping).
    """
    out = bytearray()
    loop_byte_off = 0
    wait_run = 0

    def flush_waits() -> None:
        nonlocal wait_run
        while wait_run > 0:
            chunk = min(128, wait_run)
            out.append(chunk - 1)  # 0x00 = 1 frame, 0x7F = 128 frames
            wait_run -= chunk

    for fi, eff in enumerate(frames):
        if loop_frame is not None and fi == loop_frame:
            flush_waits()
            loop_byte_off = len(out)
        eff = [(r, v) for (r, v) in eff if (r & 3) != 1]
        if not eff:
            wait_run += 1
        else:
            flush_waits()
            assert 1 <= len(eff) <= 12
            out.append(0x80 | (len(eff) - 1))
            for r, v in eff:
                out.append(r & 0x0F)
                out.append(v & 0xFF)

    flush_waits()
    if loop_frame is not None:
        out.append(0xFE)
        return bytes(out), loop_byte_off, True
    out.append(0xFF)
    return bytes(out), 0, False


def extract_all_2a03_songs(roms: Dict[str, bytes]) -> List[dict]:
    """Extract 9 authentic 2A03 BGM streams directly from the user's Lolo 1, 2, 3 NES ROMs."""
    prg1 = roms["lolo1"][16 : 16 + 32768]
    prg2 = roms["lolo2"][16 : 16 + 32768]
    prg3 = roms["lolo3"][16 : 16 + 131072]

    specs = [
        ("LOLO 1 STAGE",    prg1, 0xDD05, 0xDE35, 0xDE74, 0x00, True,  3600),
        ("LOLO 2 STAGE",    prg2, 0xD3AB, 0xD4D6, 0xD513, 0x01, True,  2400),
        ("LOLO 3 STAGE",    prg3, 0x8284, 0x8396, 0x83D6, 0x02, True,  3600),
        ("LOLO 3 CAVE",     prg3, 0x8284, 0x8396, 0x83D6, 0x0B, True,  2400),
        ("LOLO 3 LALA",     prg3, 0x8284, 0x8396, 0x83D6, 0x06, True,  2400),
        ("MENU / SELECT",   prg2, 0xD3AB, 0xD4D6, 0xD513, 0x08, True,  1200),
        ("FLOOR CLEAR",     prg1, 0xDD05, 0xDE35, 0xDE74, 0x04, False,  360),
        ("ENDING THEME",    prg1, 0xDD05, 0xDE35, 0xDE74, 0x05, True,  1800),
    ]
    songs: List[dict] = []
    for name, prg, r_a, s_a, p_a, tid, is_loop, mf in specs:
        frames, lf = _capture_nes_2a03_track(prg, r_a, s_a, p_a, tid, mf, is_loop)
        stream, loop_off, looping = _encode_2a03_stream(frames, lf if is_loop else None)
        songs.append({
            "name": name,
            "data": stream,
            "loop_off": loop_off,
            "looping": looping,
            "frames": len(frames),
        })
    return songs


def _encode_sfx_compact(frames: List[List[Tuple[int, int]]]) -> bytes:
    """Encode 2A03 SFX frames into compact 1-byte-header per-channel bitmask bytecode:
    0x00..0x7F: wait (cmd + 1) frames; 0xFF: end;
    0x80..0xFE: bit6=more_ch_same_frame, bits5..4=ch(0..3), bit3=rst, bit2=hi, bit1=lo, bit0=ctrl."""
    out = bytearray()
    cur_hi = [0, 0, 0, 0]
    wait = 0

    def flush_wait() -> None:
        nonlocal wait
        while wait > 0:
            chunk = min(wait, 128)
            out.append(chunk - 1)
            wait -= chunk

    for fr in frames:
        if not fr:
            wait += 1
            continue
        flush_wait()
        ch_w: Dict[int, Dict[int, int]] = {}
        for r, v in fr:
            ch = r >> 2
            ch_w.setdefault(ch, {})[r & 3] = v
        chs = sorted(ch_w.keys())
        for ci, ch in enumerate(chs):
            w = ch_w[ch]
            hdr = 0x80 | (0x40 if (ci + 1 < len(chs)) else 0) | (ch << 4)
            vals = []
            if 0 in w:
                hdr |= 0x01
                vals.append(w[0])
            if 2 in w:
                hdr |= 0x02
                vals.append(w[2])
            if 3 in w:
                hdr |= 0x08
                if ch < 3:
                    hi3 = w[3] & 0x07
                    if hi3 != cur_hi[ch]:
                        hdr |= 0x04
                        vals.append(hi3)
                        cur_hi[ch] = hi3
            out.append(hdr)
            out.extend(vals)
    flush_wait()
    out.append(0xFF)
    return bytes(out)


def extract_all_2a03_sfx(roms: Dict[str, bytes]) -> List[dict]:
    """
    Extract 18 authentic NES 2A03 SFX register streams directly from the user's
    original Lolo 1 ROM via HAL's real PlaySFX entry point ($DD4B), using the
    exact SFX IDs verified directly from Lolo 1's 6502 game logic disassembly!
    Each SFX is stored as [ch_mask, ...2A03 stream bytes..., 0xFF] in Flash.
    """
    prg1 = roms["lolo1"][16 : 16 + 32768]

    # Exact order matches SFX_* constants in src/lolo_audio.h (0..17):
    #   (name, prg, reset, play_sfx_entry, tick_entry, sfx_id, max_frames)
    specs = [
        ("SFX_HEART",      prg1, 0xDD05, 0xDD4B, 0xDE74, 0x00, 20),  # $AF8F: Regular Heart pickup chirp (9f, P2)
        ("SFX_HEARTSHOT",  prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0D, 25),  # $AF7C: Shot Heart (+2 shots) bright chime (11f, P2)
        ("SFX_SHOOT",      prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0C, 35),  # $B05D: Lolo magic shot "pyoow!" (22f, P2)
        ("SFX_EGGED",      prg1, 0xDD05, 0xDD4B, 0xDE74, 0x04, 30),  # $C32F/$C3F1: Enemy pop / egg respawn bloop (16f, P2)
        ("SFX_SPLASH",     prg1, 0xDD05, 0xDD4B, 0xDE74, 0x02, 25),  # $C163: Egg pushed into water splash (14f, TRI)
        ("SFX_FLYAWAY",    prg1, 0xDD05, 0xDD4B, 0xDE74, 0x09, 40),  # $B187: Egg blasted away rising sweep (29f, P2)
        ("SFX_CHEST_OPEN", prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0B, 55),  # $AFA8: All hearts collected / chest opens / Gols wake! (41f, P1+P2)
        ("SFX_DOOR_OPEN",  prg1, 0xDD05, 0xDD4B, 0xDE74, 0x07, 40),  # $B01B: Jewel captured / exit door opens (29f, P1+P2)
        ("SFX_POWER",      prg1, 0xDD05, 0xDD4B, 0xDE74, 0x03, 35),  # $B2F9/$B34D: Use Arrow/Bridge power shimmer (25f, P1+P2)
        ("SFX_HAMMER",     prg1, 0xDD05, 0xDD4B, 0xDE74, 0x06, 50),  # $B35F: Hammer smash rock crumble (39f, NOI)
        ("SFX_MEDUSA",     prg1, 0xDD05, 0xDD4B, 0xDE74, 0x05, 25),  # $CE71: Medusa / Don Medusa gaze zap (16f, NOI+P2)
        ("SFX_GOL_FIRE",   prg1, 0xDD05, 0xDD4B, 0xDE74, 0x08, 30),  # $C770: Gol fireball roar + swoop (19f, NOI+P2)
        ("SFX_LEEPER_ZZZ", prg1, 0xDD05, 0xDD4B, 0xDE74, 0x01, 60),  # $C47B: Leeper falls asleep warble (52f, P2)
        ("SFX_EXPLODE",    prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0A, 70),  # $B21A: Lolo petrified / enemy burst (64f, P1+P2)
        ("SFX_MENU_MOVE",  prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0F, 12),  # $952B: Crisp menu cursor blip (5f, P2)
        ("SFX_MENU_OK",    prg1, 0xDD05, 0xDD4B, 0xDE74, 0x10, 18),  # $953B: Menu confirm chime (10f, P1+P2)
        ("SFX_MENU_ERR",   prg1, 0xDD05, 0xDD4B, 0xDE74, 0x04, 25),  # $C3F1: Menu error / blocked bloop (16f, P2)
        ("SFX_VICTORY",    prg1, 0xDD05, 0xDD4B, 0xDE74, 0x0E, 80),  # $AFBE: Special power unlocked sparkling fanfare (75f, P1+P2)
    ]

    sfx_list: List[dict] = []
    for name, prg, r_a, s_a, p_a, tid, mf in specs:
        frames, _ = _capture_nes_2a03_track(prg, r_a, s_a, p_a, tid, max_frames=mf, loop_hint=False)
        # Detect which channels actually sound (vol > 0 / linear > 0) so we never hijack idle BGM channels!
        regs = [0] * 16
        active_ch = [False, False, False, False]
        for fr in frames:
            for r, v in fr:
                regs[r] = v
            if regs[0] & 0x0F: active_ch[0] = True
            if regs[4] & 0x0F: active_ch[1] = True
            if regs[8] & 0x7F: active_ch[2] = True
            if regs[12] & 0x0F: active_ch[3] = True
        ch_mask = sum((1 << c) for c in range(4) if active_ch[c])
        clean: List[List[Tuple[int, int]]] = []
        last_on = 0
        regs = [0] * 16
        for fi, fr in enumerate(frames):
            f2 = [(r, v) for (r, v) in fr if active_ch[r >> 2] and (r & 3) != 1]
            for r, v in f2:
                regs[r] = v
            clean.append(f2)
            if (regs[0] & 0x0F) or (regs[4] & 0x0F) or (regs[8] & 0x7F) or (regs[12] & 0x0F):
                last_on = fi
        clean = clean[: last_on + 2]
        stream = _encode_sfx_compact(clean)
        sfx_list.append({
            "name": name,
            "ch_mask": ch_mask,
            "frames": len(clean),
            "data": bytes([ch_mask]) + stream,
        })
    return sfx_list


SONG_NAMES_13 = [
    "LOLO 1 STAGE ", "LOLO 2 STAGE ", "LOLO 3 STAGE ", "LOLO 3 CAVE  ",
    "LOLO 3 LALA  ", "MENU / SELECT", "FLOOR CLEAR  ", "ENDING THEME ",
]
SFX_NAMES_12 = [
    "HEART PICKUP", "HEART SHOT  ", "LOLO SHOOT  ", "EGGED ENEMY ",
    "WATER SPLASH", "EGG FLY AWAY", "CHEST OPEN  ", "DOOR OPEN   ",
    "POWER USE   ", "HAMMER SMASH", "MEDUSA ZAP  ", "GOL FIREBALL",
    "LEEPER SLEEP", "ENEMY POP   ", "MENU MOVE   ", "MENU CONFIRM",
    "MENU ERROR  ", "POWER UNLOCK",
]


# UI screen scripts & dynamic labels packed into ADV_LOLO.DAT (0 B AVR Flash/RAM!)
# Format per sector (max 16 scripts/sector, 2B offset table at start):
#   ("BOX", x, y, w, h)  -> 0xFE, x, y, w, h
#   (x, y, "TEXT")       -> x, y, len, ascii...
#   end of script        -> 0xFF
UI_SCRIPT_SECTORS = [
    # Sector 0 (IDs 0..4): full menu layouts
    [
        ("UI_SCR_TITLE", [
            ("BOX", 3, 10, 18, 9),
            (5, 3, "ADVENTURES OF"),
            (7, 8, "COLLECTION"),
            (7, 11, "PLAY GAME"),
            (7, 13, "CONTINUE"),
            (7, 15, "SOUND TEST"),
            (7, 17, "ONLINE CO-OP"),
        ]),
        ("UI_SCR_CAMP", [
            ("BOX", 0, 1, 24, 24),
            (4, 3, "SELECT CAMPAIGN"),
            (4, 5, "LOLO 1"),       (20, 5, "RM"), (5, 6, "REACHED:"),
            (4, 8, "LOLO 2 + PRO"), (20, 8, "RM"), (5, 9, "REACHED:"),
            (4, 11, "LOLO 3"),      (20, 11, "RM"), (5, 12, "REACHED:"),
            (4, 14, "EGGERLAND"),   (20, 14, "RM"), (5, 15, "REACHED:"),
            (4, 17, "CO-OP 2P"),    (20, 17, "RM"), (5, 18, "REACHED:"),
            (4, 22, "A:ROOMS   B:BACK"),
        ]),
        ("UI_SCR_ONLINE", [
            ("BOX", 1, 5, 22, 16),
            (4, 7, "ONLINE CO-OP 2P"),
            (3, 10, "CONNECTING..."),
            (3, 12, "KBD:--   MIC:--"),
            (3, 14, "VOICE:WAIT"),
            (7, 19, "B:CANCEL"),
        ]),
        ("UI_SCR_PAUSE_NET", [
            ("BOX", 2, 4, 20, 17),
            (5, 6, "PAUSED BY P"),
            (4, 8, "ROOM:"),
            (4, 9, "VOX:"),
            (6, 11, "RESUME"),
            (6, 12, "RETRY ROOM"),
            (6, 13, "NEXT ROOM"),
            (6, 14, "PREV ROOM"),
            (6, 15, "DISCONNECT"),
        ]),
        ("UI_SCR_PAUSE_BRR4", [(10, 9, "BRR4 DSP "), (11, 14, "BRR4")]),
        ("UI_SCR_PAUSE_2A03", [(10, 9, "NES 2A03 "), (11, 14, "2A03")]),
    ],
    # Sector 1 (IDs 16..29): Sound Test, Ending, & status banners
    [
        ("UI_SCR_SOUNDTEST", [
            ("BOX", 0, 3, 24, 21),
            (7, 5, "SOUND TEST"),
            (4, 8, "BGM:"),
            (4, 12, "SFX:"),
            (4, 16, "MODE:"),
            (4, 19, "RETURN TO TITLE"),
            (1, 21, "L/R:SEL A:PLAY B:STOP"),
        ]),
        ("UI_SCR_ENDING", [
            ("BOX", 0, 1, 24, 24),
            (3, 9, "CAMPAIGN CLEARED!"),
            (2, 18, "LOLO AND LALA SAVED"),
            (4, 20, "EGGERLAND AGAIN!"),
            (3, 22, "PRESS START: CONT."),
        ]),
        ("UI_SCR_TITLE_CP",      [(2, 23, "COPROCESSOR ENHANCED")]),
        ("UI_SCR_TITLE_429",     [(2, 23, "429 ROOMS + 2P CO-OP")]),
        ("UI_SCR_LV_ALL",        [(0, 25, "ALL:L/R U/D A:GO B:BACK ")]),
        ("UI_SCR_LV_NORM",       [(0, 25, "L/R:RM SEL:ALL A:GO B:BK")]),
        ("UI_SCR_NET_WAIT",      [(3, 10, "WAITING FOR P2...")]),
        ("UI_SCR_NET_ERR",       [(3, 10, "LINK ERR:        ")]),
        ("UI_SCR_NET_MATCH",     [(3, 10, "MATCHED! YOU:P   ")]),
        ("UI_SCR_NET_KBD_OK",    [(7, 12, "OK")]),
        ("UI_SCR_NET_VOX_ON",    [(9, 14, "ON  ")]),
        ("UI_SCR_NET_VOX_OFF",   [(9, 14, "OFF ")]),
        ("UI_SCR_PAUSE_VOX_ON",  [(10, 9, "ON ")]),
        ("UI_SCR_PAUSE_VOX_OFF", [(10, 9, "OFF")]),
    ],
    # Sector 2 (IDs 32..46): Local Pause layout, Sound Test mode, Ending names, BGM mode labels
    [
        ("UI_SCR_PAUSE_LOC", [
            ("BOX", 2, 4, 20, 17),
            (9, 6, "PAUSED"),
            (4, 8, "ROOM:"),
            (4, 9, "CHIP:"),
            (6, 11, "RESUME"),
            (6, 12, "RETRY ROOM"),
            (6, 13, "BGM:"),
            (6, 14, "SND:"),
            (6, 15, "NEXT ROOM"),
            (6, 16, "LEVEL SELECT"),
            (6, 17, "TITLE SCREEN"),
        ]),
        ("UI_SCR_ST_BRR4",    [(10, 16, "BRR4 COPROC")]),
        ("UI_SCR_ST_2A03",    [(10, 16, "NES 2A03   ")]),
        ("UI_SCR_END_CAMP0",  [(6, 11, "LOLO 1")]),
        ("UI_SCR_END_CAMP1",  [(6, 11, "LOLO 2 + PRO")]),
        ("UI_SCR_END_CAMP2",  [(6, 11, "LOLO 3")]),
        ("UI_SCR_END_CAMP3",  [(6, 11, "EGGERLAND")]),
        ("UI_SCR_END_CAMP4",  [(6, 11, "CO-OP 2P")]),
        ("UI_SCR_BGM0",       [(11, 13, "AUTO")]),
        ("UI_SCR_BGM1",       [(11, 13, "L1  ")]),
        ("UI_SCR_BGM2",       [(11, 13, "L2  ")]),
        ("UI_SCR_BGM3",       [(11, 13, "L3  ")]),
        ("UI_SCR_BGM4",       [(11, 13, "CAVE")]),
        ("UI_SCR_BGM5",       [(11, 13, "L3L ")]),
        ("UI_SCR_BGM6",       [(11, 13, "OFF ")]),
    ],
]


def _encode_ui_sector(scripts: List[Tuple[str, list]]) -> bytes:
    assert len(scripts) <= 16
    hdr_len = len(scripts) * 2
    body = bytearray()
    offs: List[int] = []
    for _, ops in scripts:
        offs.append(hdr_len + len(body))
        for op in ops:
            if op[0] == "BOX":
                body.extend(bytes([0xFE, op[1], op[2], op[3], op[4]]))
            else:
                x, y, txt = op
                raw = txt.encode("ascii")
                body.extend(bytes([x, y, len(raw)]))
                body.extend(raw)
        body.append(0xFF)
    sec = bytearray()
    for o in offs:
        sec.extend(struct.pack("<H", o))
    sec.extend(body)
    assert len(sec) <= 512, f"UI script sector overflow: {len(sec)} > 512"
    sec.extend(bytes(512 - len(sec)))
    return bytes(sec)


def build_sfx_pack(sfx_list: List[dict]) -> Tuple[bytes, List[int], int, int, int, List[Tuple[str, int]]]:
    """Pack all 18 authentic 2A03 SFX streams + Sound Test names + UI scripts into ADV_LOLO.DAT."""
    blob = bytearray()
    seen_off: Dict[bytes, int] = {}
    offs: List[int] = []
    for s in sfx_list:
        data = s["data"]
        if data in seen_off:
            offs.append(seen_off[data])
        else:
            off = len(blob)
            seen_off[data] = off
            offs.append(off)
            blob.extend(data)
    song_names_off = len(blob)
    for nm in SONG_NAMES_13:
        blob.extend(nm.encode("ascii")[:13].ljust(13, b" "))
    sfx_names_off = len(blob)
    for nm in SFX_NAMES_12:
        blob.extend(nm.encode("ascii")[:12].ljust(12, b" "))
    # Pad to clean 512-byte sector boundary before appending UI script sectors
    if len(blob) % 512 != 0:
        blob.extend(bytes(512 - (len(blob) % 512)))
    ui_pack_sec = len(blob) // 512
    ui_ids: List[Tuple[str, int]] = []
    for si, scripts in enumerate(UI_SCRIPT_SECTORS):
        blob.extend(_encode_ui_sector(scripts))
        for idx, (nm, _) in enumerate(scripts):
            ui_ids.append((nm, (si << 4) | idx))
    return bytes(blob), offs, song_names_off, sfx_names_off, ui_pack_sec, ui_ids


def write_sfx_c_inc(
    path: Path,
    sfx_offs: List[int],
    song_names_off: int,
    sfx_names_off: int,
    ui_pack_sec: int,
    ui_ids: List[Tuple[str, int]],
) -> None:
    """Emit tiny Flash offset directory into ADV_LOLO.DAT's SFX/names/UI pack."""
    lines = [
        "// Auto-generated SFX, Sound Test & UI Script directory (data stored in ADV_LOLO.DAT!)",
        "#pragma once",
        "#include <stdint.h>",
        "#include <avr/pgmspace.h>",
        "",
        f"#define LOLO_SONG_NAMES_OFF {song_names_off}u",
        f"#define LOLO_SFX_NAMES_OFF  {sfx_names_off}u",
        f"#define LOLO_UI_PACK_SEC    {ui_pack_sec}u",
        "",
    ]
    for nm, val in ui_ids:
        lines.append(f"#define {nm:22s} {val}u")
    lines.extend([
        "",
        f"static const uint16_t LoloSfxOffs[{len(sfx_offs)}] PROGMEM = {{",
    ])
    for i in range(0, len(sfx_offs), 6):
        chunk = sfx_offs[i : min(len(sfx_offs), i + 6)]
        lines.append("    " + ", ".join(f"{o}u" for o in chunk) + ",")
    lines.append("};")
    path.write_text("\n".join(lines) + "\n")


# ---------------------------------------------------------------------------
# SNES SPC700 BRR4 Instrument Synthesizer & Encoder (for UzeNet Coprocessor)
# ---------------------------------------------------------------------------
def _encode_brr4_blocks(samples_s16: List[int], loop_block: Optional[int] = None) -> bytes:
    """
    Encode 16-sample-aligned signed PCM16 samples into authentic SNES SPC700 9-byte BRR4 blocks,
    matching uzenet_coproc.c's exact COPROC_APU_SRC_BRR4 decoder BIT-FOR-BIT!
    CRITICAL: SPC700 BRR4 decodes into signed 15-bit (-16384..+16383) and outputs (out15 << 1)
    as signed 16-bit PCM! Target samples are scaled to 15-bit (target >> 1, clamped to +/-14800)
    so out15 NEVER wraps around 15-bit signed boundaries!
    """
    assert len(samples_s16) % 16 == 0 and len(samples_s16) > 0
    # Convert 16-bit target PCM to 15-bit BRR internal scale (decoder outputs out15 << 1!)
    samples_s15 = [max(-14800, min(14800, x >> 1)) for x in samples_s16]
    num_blocks = len(samples_s15) // 16
    out = bytearray()
    s1, s2 = 0, 0

    def brr_pred(filt: int, p1: int, p2: int) -> int:
        if filt == 1:
            return p1 + ((-p1) >> 4)
        if filt == 2:
            return (p1 * 2) + ((-p1 * 3) >> 5) - p2 + (p2 >> 4)
        if filt == 3:
            return (p1 * 2) + ((-p1 * 13) >> 6) - p2 + ((p2 * 3) >> 4)
        return 0

    def brr_out15(samp: int) -> int:
        # Exact match to uzenet_coproc.c:7724:
        #   int16_t out15 = (int16_t)((int16_t)((uint16_t)apu_clamp_s16(samp) << 1) >> 1);
        c16 = max(-32768, min(32767, samp))
        u15 = c16 & 0x7FFF
        return u15 - 32768 if (u15 & 0x4000) else u15

    for bi in range(num_blocks):
        blk = samples_s15[bi * 16 : (bi + 1) * 16]
        is_last = (bi == num_blocks - 1)
        end_bits = (3 if (loop_block is not None) else 1) if is_last else 0
        # On loop start block, allow filter 0 or 1 (filter 1 converges in 2 samples and avoids
        # 4-bit raw quantization noise while remaining unconditionally stable across loop wrap!)
        allowed_filts = (0, 1) if (loop_block is not None and bi == loop_block) else (0, 1, 2, 3)
        best_err = 10**18
        best_bytes = b""
        best_s1, best_s2 = s1, s2

        for filt in allowed_filts:
            for shift in range(13):
                ts1, ts2 = s1, s2
                nibs = []
                err = 0
                scale = (1 << shift) / 2.0
                wrapped = False
                for target in blk:
                    pred = brr_pred(filt, ts1, ts2)
                    diff = target - pred
                    q = int(round(diff / scale)) if scale > 0 else 0
                    if q > 7: q = 7
                    elif q < -8: q = -8
                    raw_samp = ((q * (1 << shift)) >> 1) + pred
                    if raw_samp > 16000 or raw_samp < -16000:
                        wrapped = True
                    dec = brr_out15(raw_samp)
                    d = target - dec
                    err += d * d
                    ts2, ts1 = ts1, dec
                    nibs.append(q & 0x0F)
                if wrapped:
                    err += 10**12
                if err < best_err:
                    best_err = err
                    hdr = (shift << 4) | (filt << 2) | end_bits
                    packed = bytearray([hdr])
                    for k in range(0, 16, 2):
                        packed.append((nibs[k] << 4) | nibs[k + 1])
                    best_bytes = bytes(packed)
                    best_s1, best_s2 = ts1, ts2
        out.extend(best_bytes)
        s1, s2 = best_s1, best_s2
    return bytes(out)


def build_brr4_pack() -> Tuple[bytes, List[dict]]:
    """
    Synthesize 6 studio-grade 31.468 kHz SNES-style BRR4 instruments (~2.95 KB,
    6 sectors in ADV_LOLO.DAT, uploaded to ESP coprocessor arena slot 0 at boot):
      0: Bright SNES Music-Box Harp / Marimba Lead (64-sample loop -> phase_inc = p1_step << 5)
      1: Warm SNES Clarinet / Strings Harmony      (64-sample loop -> phase_inc = p2_step << 5)
      2: Punchy SNES Fingered / Plucked Bass       (64-sample loop -> phase_inc = tri_step << 5)
      3: Punchy Acoustic Bass / Kick Drum          (1536-sample @ 31.468 kHz one-shot, 165->46 Hz!)
      4: Tight Acoustic Snare Drum                 (2048-sample @ 31.468 kHz one-shot, shell+wire!)
      5: Crisp Closed Hi-Hat / Shaker              (640-sample  @ 31.468 kHz one-shot, 6..14 kHz!)
    """
    pack = bytearray()
    entries: List[dict] = []

    def add_inst(pcm: List[int], loop_block: Optional[int], base_rate: int) -> None:
        enc = _encode_brr4_blocks(pcm, loop_block=loop_block)
        off = len(pack)
        pack.extend(enc)
        entries.append({
            "offset": off,
            "byte_len": len(enc),
            "loop_start": (loop_block * 9) if loop_block is not None else 0,
            "base_rate": base_rate,
            "loop": loop_block is not None,
        })

    # 0: Lead — Pure Silky SNES Concert Flute / Warm Acoustic Woodwind (16 cycles = 1024 samples):
    #   - 100% band-limited pure harmonic synthesis (ZERO white-noise chiff -> zero harsh aliasing
    #     even on high F5..G6 notes in Lolo 3 Stage, Lolo 3 Cave, and Lolo 3 Lala!)
    #   - First 8 cycles: smooth 10 ms woodwind breath onset + warm H2/H3 harmonic bloom
    #   - Last 8 cycles (loop_block=32): singing concert flute/recorder formant with organic 8-cycle shimmer
    lead_raw: List[float] = []
    for i in range(16 * 64):
        th = 2.0 * math.pi * (i % 64) / 64.0
        lfo = 2.0 * math.pi * (i % 512) / 512.0
        t_cyc = i / 64.0
        atk = 1.0 - math.exp(-i / 48.0) if i < 256 else 1.0
        bloom = math.exp(-t_cyc / 2.6) if i < 8 * 64 else 0.0
        shim = 0.035 * math.sin(lfo)
        p_drift = 0.14 * math.sin(lfo)
        val = (
            (0.68 + 0.03 * bloom) * math.sin(th)
            + (0.28 + 0.07 * bloom + shim) * math.sin(2.0 * th + 0.22 + p_drift)
            + (0.11 + 0.05 * bloom - 0.5 * shim) * math.sin(3.0 * th + 0.48 - p_drift)
            + (0.038 + 0.025 * bloom * bloom) * math.sin(4.0 * th + 0.95)
            + 0.012 * math.sin(5.0 * th + 0.30)
        ) * atk
        lead_raw.append(val)
    lead_pk = max(abs(x) for x in lead_raw)
    lead_pcm = [int(round(x / lead_pk * 19800.0)) for x in lead_raw]
    add_inst(lead_pcm, loop_block=32, base_rate=31468)

    # 1: Harmony — Lush Warm SNES Chamber Strings / French Horn Ensemble (16 cycles = 1024 samples):
    #   - 100% band-limited (ZERO rosin noise aliasing -> velvety smooth across all octaves!)
    #   - Last 8 cycles (loop_block=32): gentle phase-dispersed 8-cycle string-section chorus
    harm_raw: List[float] = []
    for i in range(16 * 64):
        th = 2.0 * math.pi * (i % 64) / 64.0
        lfo = 2.0 * math.pi * (i % 512) / 512.0
        atk = 1.0 - math.exp(-i / 68.0) if i < 320 else 1.0
        c_ph = 0.30 * math.sin(lfo)
        c_am = 0.045 * math.cos(lfo)
        val = (
            0.60 * math.sin(th)
            + (0.33 + c_am) * math.sin(2.0 * th + 0.58 + c_ph)
            + (0.17 - c_am) * math.sin(3.0 * th + 1.20 - c_ph)
            + (0.075 + 0.4 * c_am) * math.sin(4.0 * th + 1.90 + 0.5 * c_ph)
            + 0.028 * math.sin(5.0 * th + 0.75 - 0.4 * c_ph)
        ) * atk
        harm_raw.append(val)
    harm_pk = max(abs(x) for x in harm_raw)
    harm_pcm = [int(round(x / harm_pk * 18800.0)) for x in harm_raw]
    add_inst(harm_pcm, loop_block=32, base_rate=31468)

    # 2: Bass — Deep, Full, Round Fingered Electric Bass Guitar (Fender P-Bass w/ Sub-Octave Body!)
    # 128-sample 2-cycle sustain loop (phase_inc = tri_step << 5 -> exact NES pitch f PLUS warm deep sub-octave f/2!):
    #   - Rich sub-octave fundamental (0.64) gives true deep bass guitar weight even on Lolo 3's higher basslines!
    #   - Strong NES fundamental (0.58) preserves exact pitch definition & woody attack with ZERO octave-fold leaps!
    #   - Soft brief H2/H3 finger pluck on attack ONLY, decaying to ultra-round pure sustain -> ZERO buzz!
    bass_raw: List[float] = []
    for i in range(10 * 64):
        th_sub = 2.0 * math.pi * (i % 128) / 128.0
        th1 = 2.0 * th_sub
        t_cyc = i / 64.0
        pluck = math.exp(-t_cyc / 2.4) if i < 8 * 64 else 0.0
        p2 = pluck * pluck
        atk = (i / 10.0) if i < 10 else 1.0
        sub = 0.64
        h1  = 0.56 + 0.08 * pluck
        h2  = 0.06 + 0.11 * pluck
        h3  = 0.045 * p2
        val = (
            sub * math.sin(th_sub)
            + h1 * math.sin(th1 + 0.06)
            + h2 * math.sin(2.0 * th1 + 0.14)
            + h3 * math.sin(3.0 * th1)
        ) * atk
        bass_raw.append(val)
    bass_peak = max(abs(x) for x in bass_raw)
    bass_pcm = [int(round(x / bass_peak * 23800.0)) for x in bass_raw]
    add_inst(bass_pcm, loop_block=32, base_rate=31468)

    # 3: Acoustic Bass / Kick Drum (1536 samples @ 31,468 Hz = 49 ms punchy sub-bass kick!)
    fs = 31468.0
    phase = 0.0
    rng = 0x71D3
    kick_pcm: List[int] = []
    for i in range(1536):
        t = i / fs
        # Punchy 165 Hz -> 48 Hz pitch drop
        freq = 48.0 + 117.0 * math.exp(-t / 0.0075)
        phase += 2.0 * math.pi * freq / fs
        body = math.sin(phase) + 0.14 * math.sin(2.0 * phase)
        # Subtle 2 ms soft beater click (never harsh)
        bit = ((rng >> 0) ^ (rng >> 2) ^ (rng >> 3) ^ (rng >> 5)) & 1
        rng = (rng >> 1) | (bit << 15)
        n = 1.0 if (rng & 1) else -1.0
        click = (0.55 * math.sin(2.0 * math.pi * 1500.0 * t) + 0.45 * n) * math.exp(-t / 0.0018)
        env = math.exp(-t / 0.022)
        if i < 16:
            env *= i / 16.0
        elif i > 1440:
            env *= (1536 - i) / 96.0
        val = (0.88 * body * env + 0.26 * click) * 24500.0
        kick_pcm.append(int(max(-26000, min(26000, val))))
    add_inst(kick_pcm, loop_block=None, base_rate=31468)

    # 4: Tight Acoustic Snare Drum (2048 samples @ 31,468 Hz = 65 ms shell + bright snare wires!)
    rng = 0x5A3C
    lp_prev = 0.0
    hp_prev = 0.0
    prev_n = 0.0
    phase = 0.0
    snare_pcm: List[int] = []
    for i in range(2048):
        t = i / fs
        freq = 155.0 + 65.0 * math.exp(-t / 0.008)
        phase += 2.0 * math.pi * freq / fs
        shell = (0.75 * math.sin(phase) + 0.25 * math.sin(1.58 * phase)) * math.exp(-t / 0.014)
        bit = ((rng >> 0) ^ (rng >> 2) ^ (rng >> 3) ^ (rng >> 5)) & 1
        rng = (rng >> 1) | (bit << 15)
        n = 1.0 if (rng & 1) else -1.0
        hp = 0.72 * (hp_prev + n - prev_n)
        prev_n = n
        hp_prev = hp
        lp = 0.35 * lp_prev + 0.65 * hp
        lp_prev = lp
        wire_env = math.exp(-t / 0.026)
        if i > 1920:
            wire_env *= (2048 - i) / 128.0
        val = (0.56 * shell + 0.76 * lp * wire_env) * 23500.0
        snare_pcm.append(int(max(-25000, min(25000, val))))
    add_inst(snare_pcm, loop_block=None, base_rate=31468)

    # 5: Crisp Closed Hi-Hat / Shaker (640 samples @ 31,468 Hz = 20 ms delicate metallic hat!)
    rng = 0x9C4F
    hp1 = 0.0
    hp2 = 0.0
    pn1 = 0.0
    pn2 = 0.0
    hat_pcm: List[int] = []
    for i in range(640):
        t = i / fs
        bit = ((rng >> 0) ^ (rng >> 2) ^ (rng >> 3) ^ (rng >> 5)) & 1
        rng = (rng >> 1) | (bit << 15)
        n = 1.0 if (rng & 1) else -1.0
        y1 = 0.50 * (hp1 + n - pn1); pn1 = n; hp1 = y1
        y2 = 0.50 * (hp2 + y1 - pn2); pn2 = y1; hp2 = y2
        ring = 0.28 * math.sin(2.0 * math.pi * 6840.0 * t) + 0.22 * math.sin(2.0 * math.pi * 9730.0 * t)
        env = math.exp(-t / 0.0070)
        if i > 576:
            env *= (640 - i) / 64.0
        val = (0.72 * y2 + 0.28 * ring) * env * 19500.0
        hat_pcm.append(int(max(-22000, min(22000, val))))
    add_inst(hat_pcm, loop_block=None, base_rate=31468)

    # 6: Punchy Retro Synth-Lead / Crisp Brass-Square (64-sample single-cycle loop, 36 B BRR4!)
    # Used for BRR4 melodic SFX (Treasure Clear, Gol Fireball growl, Medusa, Heart, Shoot)
    # so even low 65..200 Hz sweeps cut through the mix with full 2A03 power and clarity!
    sfx_lead_raw: List[float] = []
    for i in range(64):
        th = 2.0 * math.pi * i / 64.0
        val = (
            1.00 * math.sin(th)
            + 0.14 * math.sin(2.0 * th)
            + 0.44 * math.sin(3.0 * th)
            + 0.08 * math.sin(4.0 * th)
            + 0.26 * math.sin(5.0 * th)
            + 0.16 * math.sin(7.0 * th)
            + 0.10 * math.sin(9.0 * th)
        )
        sfx_lead_raw.append(val)
    sl_peak = max(abs(x) for x in sfx_lead_raw)
    sfx_lead_pcm = [int(round(x / sl_peak * 24200.0)) for x in sfx_lead_raw]
    add_inst(sfx_lead_pcm, loop_block=0, base_rate=31468)

    # 7: Looped Roaring 15-bit LFSR Flame/Explosion Noise (512 samples = 288 B BRR4, LOOPED!)
    # Continuously tracks NES $400E noise_period & $400C vol4 for roaring Gol Fireball,
    # Hammer rock-crumble, and sizzling Medusa gaze attacks with zero decay dropout!
    rng = 0x4ACE
    lp = 0.0
    n_raw: List[float] = []
    for i in range(512):
        bit = ((rng >> 0) ^ (rng >> 1)) & 1
        rng = (rng >> 1) | (bit << 14)
        s = 1.0 if (rng & 1) else -1.0
        lp = 0.36 * lp + 0.64 * s
        n_raw.append(lp)
    for k in range(16):
        a = (k + 1) / 17.0
        n_raw[512 - 16 + k] = (1.0 - a) * n_raw[512 - 16 + k] + a * n_raw[k]
    n_peak = max(abs(x) for x in n_raw)
    sfx_noise_pcm = [int(round(x / n_peak * 23800.0)) for x in n_raw]
    add_inst(sfx_noise_pcm, loop_block=0, base_rate=31468)

    return bytes(pack), entries


# ---------------------------------------------------------------------------
# Tile & Sprite Extraction / Generation (100% from original user ROMs)
# ---------------------------------------------------------------------------

def hflip_tile(tile: Sequence[int]) -> List[int]:
    return [tile[y * 8 + (7 - x)] for y in range(8) for x in range(8)]


def vflip_tile(tile: Sequence[int]) -> List[int]:
    return [tile[(7 - y) * 8 + x] for y in range(8) for x in range(8)]


def hvflip_tile(tile: Sequence[int]) -> List[int]:
    return [tile[(7 - y) * 8 + (7 - x)] for y in range(8) for x in range(8)]


def rot90_tile(tile: Sequence[int]) -> List[int]:
    """Rotate 8x8 tile 90 degrees clockwise."""
    return [tile[(7 - x) * 8 + y] for y in range(8) for x in range(8)]


def shift_tile_y(tile: Sequence[int], dy: int) -> List[int]:
    return [tile[((y - dy) % 8) * 8 + x] for y in range(8) for x in range(8)]


def shift_tile_x(tile: Sequence[int], dx: int) -> List[int]:
    return [tile[y * 8 + ((x - dx) % 8)] for y in range(8) for x in range(8)]


# Crisp 8x8 pixel font bitmaps (MSB left, 8 rows each)
FONT_GLYPHS: Dict[str, List[str]] = {
    "0": ["01111100","11000110","11001110","11011110","11110110","11100110","01111100","00000000"],
    "1": ["00111000","01111000","00011000","00011000","00011000","00011000","01111110","00000000"],
    "2": ["01111100","11000110","00000110","00111100","01100000","11000000","11111110","00000000"],
    "3": ["01111100","11000110","00000110","00111100","00000110","11000110","01111100","00000000"],
    "4": ["00011100","00111100","01101100","11001100","11111110","00001100","00001100","00000000"],
    "5": ["11111110","11000000","11111100","00000110","00000110","11000110","01111100","00000000"],
    "6": ["00111100","01100000","11111100","11000110","11000110","11000110","01111100","00000000"],
    "7": ["11111110","11000110","00001100","00011000","00110000","00110000","00110000","00000000"],
    "8": ["01111100","11000110","11000110","01111100","11000110","11000110","01111100","00000000"],
    "9": ["01111100","11000110","11000110","01111110","00000110","00001100","01111000","00000000"],
    "A": ["00111000","01101100","11000110","11000110","11111110","11000110","11000110","00000000"],
    "B": ["11111100","11000110","11000110","11111100","11000110","11000110","11111100","00000000"],
    "C": ["01111100","11000110","11000000","11000000","11000000","11000110","01111100","00000000"],
    "D": ["11111000","11001100","11000110","11000110","11000110","11001100","11111000","00000000"],
    "E": ["11111110","11000000","11000000","11111100","11000000","11000000","11111110","00000000"],
    "F": ["11111110","11000000","11000000","11111100","11000000","11000000","11000000","00000000"],
    "G": ["01111100","11000110","11000000","11011110","11000110","11000110","01111100","00000000"],
    "H": ["11000110","11000110","11000110","11111110","11000110","11000110","11000110","00000000"],
    "I": ["01111100","00011000","00011000","00011000","00011000","00011000","01111100","00000000"],
    "J": ["00111110","00001100","00001100","00001100","11001100","11001100","01111000","00000000"],
    "K": ["11000110","11001100","11011000","11110000","11011000","11001100","11000110","00000000"],
    "L": ["11000000","11000000","11000000","11000000","11000000","11000000","11111110","00000000"],
    "M": ["11000110","11101110","11111110","11010110","11000110","11000110","11000110","00000000"],
    "N": ["11000110","11100110","11110110","11011110","11001110","11000110","11000110","00000000"],
    "O": ["01111100","11000110","11000110","11000110","11000110","11000110","01111100","00000000"],
    "P": ["11111100","11000110","11000110","11111100","11000000","11000000","11000000","00000000"],
    "Q": ["01111100","11000110","11000110","11000110","11010110","11001100","01110110","00000000"],
    "R": ["11111100","11000110","11000110","11111100","11011000","11001100","11000110","00000000"],
    "S": ["01111100","11000110","11000000","01111100","00000110","11000110","01111100","00000000"],
    "T": ["11111110","00011000","00011000","00011000","00011000","00011000","00011000","00000000"],
    "U": ["11000110","11000110","11000110","11000110","11000110","11000110","01111100","00000000"],
    "V": ["11000110","11000110","11000110","11000110","01101100","00111000","00010000","00000000"],
    "W": ["11000110","11000110","11000110","11010110","11111110","11101110","11000110","00000000"],
    "X": ["11000110","01101100","00111000","00111000","01101100","11000110","11000110","00000000"],
    "Y": ["11000110","11000110","01101100","00111000","00011000","00011000","00011000","00000000"],
    "Z": ["11111110","00001100","00011000","00110000","01100000","11000000","11111110","00000000"],
    "-": ["00000000","00000000","00000000","01111100","00000000","00000000","00000000","00000000"],
    ":": ["00000000","00110000","00110000","00000000","00110000","00110000","00000000","00000000"],
    "!": ["00111000","00111000","00111000","00111000","00000000","00111000","00111000","00000000"],
    "/": ["00000110","00001100","00011000","00110000","01100000","11000000","10000000","00000000"],
    ".": ["00000000","00000000","00000000","00000000","00000000","00110000","00110000","00000000"],
    ">": ["01100000","00111000","00011100","00001110","00011100","00111000","01100000","00000000"],
    "+": ["00000000","00011000","00011000","01111110","00011000","00011000","00000000","00000000"],
}
FONT_ORDER = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-:!/.>+"


def make_font_tile(ch: str, fg_hi: int = 0xFF, fg_lo: int = 0xF6, bg: int = 0x00) -> List[int]:
    rows = FONT_GLYPHS[ch]
    out = [bg] * 64
    for y in range(8):
        col = fg_hi if y < 4 else fg_lo
        for x in range(8):
            if rows[y][x] == "1":
                out[y * 8 + x] = col
    return out


def make_menu_frame_tiles() -> List[List[int]]:
    """8 crisp menu border tiles (TL, T, TR, L, R, BL, B, BR) in Lolo blue/white."""
    BG = 0x00
    OUT = rgb_to_uze(64, 144, 255)
    INN = 0xFF
    SHD = rgb_to_uze(32, 64, 160)

    def blank():
        return [BG] * 64

    # Horizontal bar (T/B)
    t_bar = blank()
    for x in range(8):
        t_bar[1 * 8 + x] = OUT
        t_bar[2 * 8 + x] = INN
        t_bar[3 * 8 + x] = SHD
    b_bar = blank()
    for x in range(8):
        b_bar[4 * 8 + x] = SHD
        b_bar[5 * 8 + x] = INN
        b_bar[6 * 8 + x] = OUT
    # Vertical bar (L/R)
    l_bar = blank()
    for y in range(8):
        l_bar[y * 8 + 1] = OUT
        l_bar[y * 8 + 2] = INN
        l_bar[y * 8 + 3] = SHD
    r_bar = blank()
    for y in range(8):
        r_bar[y * 8 + 4] = SHD
        r_bar[y * 8 + 5] = INN
        r_bar[y * 8 + 6] = OUT
    # Corners
    tl = blank()
    for i in range(1, 8):
        tl[1 * 8 + i] = OUT
        tl[i * 8 + 1] = OUT
    for i in range(2, 8):
        tl[2 * 8 + i] = INN
        tl[i * 8 + 2] = INN
    for i in range(3, 8):
        tl[3 * 8 + i] = SHD
        tl[i * 8 + 3] = SHD
    tl[1 * 8 + 1] = BG
    tr = hflip_tile(tl)
    bl = [tl[(7 - y) * 8 + x] for y in range(8) for x in range(8)]
    br = hflip_tile(bl)
    return [tl, t_bar, tr, l_bar, r_bar, bl, b_bar, br]


def make_icon_tile(art: List[str], cmap: Dict[str, int]) -> List[int]:
    out = [0] * 64
    for y in range(8):
        for x in range(8):
            out[y * 8 + x] = cmap[art[y][x]]
    return out


# ---------------------------------------------------------------------------
# Mode 74 4bpp Palette (16 RGB332 colors, lossless for lolotiles.inc + NES sprites!)
#   0 = Black (BG) / Transparent (Sprites)
#   1 = Opaque Black (Sprite outlines & pupils!)
# ---------------------------------------------------------------------------
M74_PAL_UZE = [
    0x00,  # 0: Black (BG) / Sprite Transparent
    0x00,  # 1: Opaque Black (Sprite outlines / pupils)
    0xFF,  # 2: Pure White (Eyes, shoes, eggs, skulls, font)
    0x03,  # 3: Dark Brick Red (playfield castle bricks)
    0x07,  # 4: Bright Red (Lava, Alma, Angry Medusa, Skull eyes)
    0x9F,  # 5: Lolo Pink (Gol, Lala, Hearts)
    0xAF,  # 6: Cream / Peach (Trees/Grass/Sand/Rocks/Bridges/EF highlight)
    0x16,  # 7: Warm Orange-Brown (Bricks, Walls, Bridges, Rocky)
    0x3F,  # 8: Bright Yellow (Stars, Burn, Gold, Angry glare)
    0x20,  # 9: Classic Lolo Green (Trees, Grass, EFs, Arrows)
    0x38,  # 10: Bright Leaf Green (Snakey, Leeper, foliage bright)
    0x80,  # 11: Deep Navy Blue (Water shadow, Moby dark, HUD divider)
    0xD8,  # 12: Royal Lolo Blue (Lolo, Water body, Moby body, Menu border)
    0xE9,  # 13: Sky Cyan (Water foam, Warps, Moby hi, Calm Medusa base)
    0xAD,  # 14: Cool Silver Gray (Medusa calm, Petrified Lolo, Chest metal)
    0xC5,  # 15: Vivid Purple (Don Medusa, Lala accent)
]
M74_PAL_RGB = [uze_to_rgb(c) for c in M74_PAL_UZE]
_EXACT_BG = {c: i for i, c in enumerate(M74_PAL_UZE) if i != 1}
_EXACT_SP = {c: i for i, c in enumerate(M74_PAL_UZE) if i != 0}


def uze_to_m74_idx(uze_byte: int, allow_zero: bool = True) -> int:
    if uze_byte == TRANS:
        return 0
    if uze_byte == 0x00:
        return 0 if allow_zero else 1
    exact = _EXACT_BG if allow_zero else _EXACT_SP
    if uze_byte in exact:
        return exact[uze_byte]
    r, g, b = uze_to_rgb(uze_byte)
    best_i, best_d = 1, 10**9
    start = 0 if allow_zero else 1
    for i in range(start, 16):
        if i == 1 and allow_zero:
            continue
        pr, pg, pb = M74_PAL_RGB[i]
        d = (r - pr) ** 2 * 3 + (g - pg) ** 2 * 4 + (b - pb) ** 2 * 3
        if d < best_d:
            best_d, best_i = d, i
    return best_i


def tile_uze_to_m74(tile_uze: List[int], allow_zero: bool = True) -> List[int]:
    return [uze_to_m74_idx(px, allow_zero) for px in tile_uze]


def nes_tile_to_m74(chr_data: bytes, tile_id: int, pal4: Sequence[int]) -> List[int]:
    base = tile_id * 16
    out = []
    for y in range(8):
        p0 = chr_data[base + y]
        p1 = chr_data[base + 8 + y]
        for x in range(8):
            bit = 7 - x
            v = ((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1)
            out.append(pal4[v])
    return out


def composite_m74_on_bg(fg: List[int], bg: List[int]) -> List[int]:
    return [bg[i] if fg[i] == 0 else (0 if fg[i] == 1 else fg[i]) for i in range(64)]


def pack_m74_tile(tile_idx64: List[int]) -> bytes:
    """Pack 64 4-bit palette indices into 32 Mode 74 bytes (high nibble = left pixel)."""
    out = bytearray(32)
    for i in range(32):
        out[i] = ((tile_idx64[i * 2] & 0x0F) << 4) | (tile_idx64[i * 2 + 1] & 0x0F)
    return bytes(out)


def build_bg_tiles(chr1: bytes, chr2: bytes, chr3: bytes) -> Tuple[List[List[int]], Dict[str, int], Dict[str, int]]:
    """
    Build 5 Mode 74 4bpp ROM banks (4 x 64 + 19 = 275 tiles = 8,800 bytes) 100% from original ROMs:
      Bank A (0..63):     Playfield core terrain + Lolo 3 9-tile rounded Grass & Sand (Descriptor 0x80)
      Bank B (64..127):   Shared playfield/HUD/Menus + Directional Moby + Flowing Water Currents
      Bank C (128..191):  Stationary BG enemies incl. Sleeping Skull & Moby Down (slots 0x80..0xBF)
      Bank D (192..255):  HUD & Menu UI + 43-char Font (Descriptor 0x85 slot 0 -> VRAM 0x00..0x3F!)
      Bank E (256..274):  Top/Bottom Castle Border & Exit Doors (Descriptor 0x8A slot 0 -> VRAM 0x00..0x12!)
    """
    def t_nes(chr_data: bytes, bank4k: int, tid: int, pal4: Sequence[int]) -> List[int]:
        return nes_tile_to_m74(chr_data[bank4k * 0x1000 : (bank4k + 1) * 0x1000], tid, pal4)

    def pair_8x16(chr_data: bytes, bank4k: int, row: int, col: int, pal4: Sequence[int]) -> Tuple[List[int], List[int]]:
        bank = chr_data[bank4k * 0x1000 : (bank4k + 1) * 0x1000]
        return (
            nes_tile_to_m74(bank, (row * 16 + col) * 2 + 0, pal4),
            nes_tile_to_m74(bank, (row * 16 + col) * 2 + 1, pal4),
        )

    def art16_to_4m74(art16: List[str], cmap: Dict[str, int], bg: List[int] | None = None) -> List[List[int]]:
        quads = []
        for qy in (0, 8):
            for qx in (0, 8):
                t = [cmap[art16[qy + y][qx + x]] for y in range(8) for x in range(8)]
                if bg is not None:
                    t = composite_m74_on_bg(t, bg)
                quads.append(t)
        return quads

    def comp_quad(tl: List[int], tr: List[int], bl: List[int], br: List[int], bg: List[int]) -> List[List[int]]:
        return [
            composite_m74_on_bg(tl, bg),
            composite_m74_on_bg(tr, bg),
            composite_m74_on_bg(bl, bg),
            composite_m74_on_bg(br, bg),
        ]

    # Authentic Lolo 1 castle brick floor (chr1 bank 1 tile 0x90) & shaded brick (chr3 bank 23 0xCC HV)
    brick_bg = t_nes(chr1, 1, 0x90, [0, 0, 3, 9])
    brick_sh = hvflip_tile(t_nes(chr3, 23, 0xCC, [0, 0, 3, 0]))

    p_tree = [0, 6, 3, 9]
    p_rock = [0, 6, 3, 7]
    p_door = [0, 6, 7, 3]
    p_chest = [0, 2, 4, 3]
    p_bridge = [0, 6, 7, 3]
    p_burn = [0, 8, 4, 0]

    # --- BANK A (0..63): Playfield Core Terrain (64/64 exact fit) ---
    bank_a: List[List[int]] = []
    bg_idx: Dict[str, int] = {}

    def add_a(name: str, tlist: List[List[int]]) -> None:
        bg_idx[name] = len(bank_a)
        bank_a.extend(tlist)

    add_a("BG_BLACK", [[0] * 64])
    add_a("BG_BRICK", [brick_bg, brick_sh])
    add_a("BG_TREE", [t_nes(chr1, 1, x, p_tree) for x in (0x4C, 0x5C, 0x4D, 0x5D, 0x09)])
    add_a("BG_ROCK", [t_nes(chr1, 1, x, p_rock) for x in (0x2E, 0x3E, 0x2F, 0x3F, 0x18, 0x19)])
    # Playfield side-wall stones (cols 0 & 23 on rows 3..24; top/bottom border & doors live in Bank E!)
    add_a("BG_SIDE_WALL", [t_nes(chr1, 1, x, p_rock) for x in (0xA1, 0xB1)])
    # Authentic NES Lolo 1 sparkling pond water (4-frame sparkle cycle, freeing 2 Bank A slots for Co-op tiles)
    add_a("BG_WATER", [
        t_nes(chr1, 1, 0x58, [0, 12, 13, 12]),
        t_nes(chr1, 1, 0x58, [0, 13, 13, 12]),
        t_nes(chr1, 1, 0x58, [0,  2, 12, 12]),
        t_nes(chr1, 1, 0x58, [0,  2, 13, 12]),
    ])
    add_a("BG_WATER_SHAD", [
        t_nes(chr1, 1, 0x1A, [0, 12, 12, 13]),
        t_nes(chr1, 1, 0x1A, [0, 13, 12, 13]),
        t_nes(chr1, 1, 0x1A, [0,  2, 12, 12]),
        t_nes(chr1, 1, 0x1A, [0,  2, 12, 13]),
    ])
    # Authentic NES Lolo 3 9-tile rounded auto-tiled Grass & Sand (chr3 bank 17, 0x15C5C):
    #   [0]=Interior, [1]=TL, [2]=L, [3]=TR, [4]=R, [5]=BL, [6]=T, [7]=BR, [8]=B
    add_a("BG_GRASS", [
        t_nes(chr3, 17, x, [0, 10, 9, 3])
        for x in (0xA8, 0x6C, 0x6D, 0x7C, 0x7D, 0x6E, 0x6F, 0x7E, 0x7F)
    ])
    add_a("BG_SAND", [
        t_nes(chr3, 17, x, [0, 6, 3, 7])
        for x in (0xA9, 0x4C, 0x4D, 0x5C, 0x5D, 0x4E, 0x4F, 0x5E, 0x5F)
    ])
    add_a("BG_LAVA", [
        t_nes(chr1, 1, 0x59, [0, 4, 4, 3]),
        t_nes(chr1, 1, 0x59, [0, 4, 3, 3]),
        t_nes(chr1, 1, 0x59, [0, 3, 4, 3]),
    ])
    add_a("BG_LAVA_SHAD", [
        t_nes(chr1, 1, 0x1B, [0, 4, 4, 3]),
        t_nes(chr1, 1, 0x1B, [0, 4, 3, 3]),
        t_nes(chr1, 1, 0x1B, [0, 3, 4, 3]),
    ])
    # Authentic NES Lolo 1 Stairs ($BEE2[0x70] = BG Pal 0: Black, White Marble, Dark Brown, Red accents!)
    add_a("BG_STAIRS", [t_nes(chr1, 1, x, [0, 2, 3, 4]) for x in (0xC4, 0xD4, 0xC5, 0xD5)])
    # Subtle mostly-brick respawn marker (1 tile in quadrant 0 on Level Select, freeing 3 Bank A slots!)
    warp_tile = list(brick_bg)
    for y in range(2, 6):
        for x in range(2, 6):
            warp_tile[y * 8 + x] = 6 if (2 < x < 5 and 2 < y < 5) else 1
    add_a("BG_WARP_FLOOR", [warp_tile])
    # Playfield-only crumbling bridge tiles (moved to Bank A to make room for Directional Moby + Currents in Bank B)
    add_a("BG_BRIDGE_WEAK", [t_nes(chr3, 17, 0xAD, p_bridge)])
    add_a("BG_BRIDGE_CRACK", [t_nes(chr3, 17, 0xAF, p_bridge), t_nes(chr3, 17, 0xBF, p_bridge)])
    # New 2P Co-op Terrain Tiles (0 extra Flash bytes — fills exact remaining Bank A 56..63!)
    ice_m = {"C": 13, "W": 2, "B": 12, "N": 11}
    ice_tile = [ice_m[row[x]] for row in [
        "CCCCCCCW",
        "CWCCCCCB",
        "WWCCCCCB",
        "WCCCCWCB",
        "CCCCWWCB",
        "CCCWCCCB",
        "CCCCCCCB",
        "BBBBBBBB",
    ] for x in range(8)]
    ice_sh = list(ice_tile)
    for y in range(8):
        ice_sh[y * 8 + 0] = 11
        ice_sh[y * 8 + 1] = 12
    add_a("BG_ICE", [ice_tile, ice_sh])

    gate_m = {".": 0, "S": 14, "W": 2, "G": 8, "O": 7}
    gate_closed = [gate_m[row[x]] for row in [
        ".WS..WS.",
        ".WS..WS.",
        "OOOOOOOO",
        "GGOGGOGG",
        "OOOOOOOO",
        ".WS..WS.",
        ".WS..WS.",
        ".WS..WS.",
    ] for x in range(8)]
    gate_open = list(brick_bg)
    for x in range(8):
        gate_open[0 * 8 + x] = 14 if (x in (1, 2, 5, 6)) else 0
        gate_open[7 * 8 + x] = 14 if (x in (1, 2, 5, 6)) else 0
    add_a("BG_GATE_CLOSED", [gate_closed])
    add_a("BG_GATE_OPEN",   [gate_open])

    # Symmetrical twin-pill 16x16 Polarity Switch (rows swap cleanly via q ^ 2 when toggled!)
    switch_tiles = art16_to_4m74([
        ".KKKKKKKKKKKKKK.",
        "KSSWWWWWWWWWWSSK",
        "KSWCCCCCCCCCCWSK",
        "KSWCCCWWWWCCCWSK",
        "KSWCCWWWWWWCCWSK",
        "KSWCCCCCCCCCCWSK",
        "KSSCCCCCCCCCCSSK",
        ".KKKKKKKKKKKKKK.",
        ".KKKKKKKKKKKKKK.",
        "KSSPPPPPPPPPPSSK",
        "KSPNNNNNNNNNNPSK",
        "KSPNNNPPPPNNNPSK",
        "KSPNNNPPPPNNNPSK",
        "KSPNNNNNNNNNNPSK",
        "KSSNNNNNNNNNNSSK",
        ".KKKKKKKKKKKKKK.",
    ], {".": 0, "K": 1, "S": 14, "W": 2, "C": 13, "P": 15, "N": 11}, brick_bg)
    add_a("BG_SWITCH", switch_tiles)
    assert len(bank_a) <= 64, f"Bank A overflow: {len(bank_a)}"
    while len(bank_a) < 64:
        bank_a.append([0] * 64)

    # --- BANK B (64..127 -> VRAM 0x40..0x7F): Shared Playfield + HUD + Menus + Moby + Currents (64/64) ---
    bank_b: List[List[int]] = []

    def add_b(name: str, tlist: List[List[int]]) -> None:
        bg_idx[name] = 64 + len(bank_b)
        bank_b.extend(tlist)

    add_b("BG_CHEST", [t_nes(chr3, 17, x, p_chest) for x in (0x86, 0x96, 0x87, 0x97)])

    # Open Chest (chr3 b17 0xA6/B6/A7/B7) with authentic NES glowing pink pearl (chr3 b16 r2 c0) composited inside!
    chest_open_raw = [t_nes(chr3, 17, x, p_chest) for x in (0xA6, 0xB6, 0xA7, 0xB7)]
    pearl_t, pearl_b = pair_8x16(chr3, 16, 2, 0, [0, 2, 5, 1])
    pearl_16 = [[0] * 16 for _ in range(16)]
    for y in range(8):
        for x in range(8):
            pearl_16[y][x] = pearl_t[y * 8 + x]
            pearl_16[y][15 - x] = pearl_t[y * 8 + x]
            pearl_16[8 + y][x] = pearl_b[y * 8 + x]
            pearl_16[8 + y][15 - x] = pearl_b[y * 8 + x]
    chest_16 = [[0] * 16 for _ in range(16)]
    for qy in range(2):
        for qx in range(2):
            qt = chest_open_raw[qy * 2 + qx]
            for y in range(8):
                for x in range(8):
                    chest_16[qy * 8 + y][qx * 8 + x] = qt[y * 8 + x]
    for y in range(10):  # keep bottom chest rim in front of the pearl
        sy = y + 1  # shift pearl 1px up inside open lid
        for x in range(16):
            pv = pearl_16[sy][x]
            if pv != 0:
                chest_16[y][x] = 0 if pv == 1 else pv
    # Clean stray 2px dark-red bottom-left floor shadow so Open Chest sits cleanly on pure black (Title) & brick!
    chest_16[15][0] = 0
    chest_16[15][1] = 0
    chest_open = [
        [chest_16[qy * 8 + y][qx * 8 + x] for y in range(8) for x in range(8)]
        for qy in range(2) for qx in range(2)
    ]
    add_b("BG_CHEST_OPEN", chest_open)

    add_b("BG_BRIDGE_X", [t_nes(chr3, 17, 0x8C, [0, 6, 7, 0]), t_nes(chr1, 1, 0x5A, [0, 6, 7, 0])])
    add_b("BG_BRIDGE_Y", [t_nes(chr3, 17, 0x8D, [0, 6, 7, 0]), t_nes(chr1, 1, 0x5B, [0, 6, 7, 0])])
    add_b("BG_BURN_X",   [t_nes(chr3, 17, 0x8C, p_burn),       t_nes(chr1, 1, 0x5A, p_burn)])
    add_b("BG_BURN_Y",   [t_nes(chr3, 17, 0x8D, p_burn),       t_nes(chr1, 1, 0x5B, p_burn)])
    add_b("BG_ARROWS",   [t_nes(chr1, 1, x, p_tree) for x in (0x24, 0x34, 0x27, 0x37, 0x26, 0x36, 0x25, 0x35)])
    add_b("BG_HEART",    [composite_m74_on_bg(t_nes(chr3, 17, x, [0, 2, 4, 1]), brick_bg) for x in (0xEC, 0xFC, 0xED, 0xFD)])
    add_b("BG_EMERALD",  [t_nes(chr1, 1, x, p_tree) for x in (0x42, 0x52, 0x43, 0x53)])
    # Authentic Sleeping Leeper snoring frame 2 (open mouth yawn from chr3 bank 16 r6 c5!)
    # Fits cleanly in Bank B now that HUD powerups are sleek 8x8 cards in Bank D!
    sl2_lt, sl2_lb = pair_8x16(chr3, 16, 6, 5, [0, 2, 10, 1])
    add_b("BG_LEEPER_SLEEP2", comp_quad(sl2_lt, hflip_tile(sl2_lt), sl2_lb, hflip_tile(sl2_lb), brick_bg))

    # Authentic NES Lolo 3 Moby Whales (chr3 bank 20; r2c1 is left-curved so hflip pairs seamlessly with r2c0!)
    p_moby = [0, 2, 12, 1]
    moby_ut, moby_ub = pair_8x16(chr3, 20, 2, 4, p_moby)
    moby_lt, moby_lb = pair_8x16(chr3, 20, 2, 0, p_moby)
    moby_rt, moby_rb = pair_8x16(chr3, 20, 2, 1, p_moby)
    add_b("BG_MOBY_UP",    comp_quad(moby_ut, hflip_tile(moby_ut), moby_ub, hflip_tile(moby_ub), brick_bg))
    add_b("BG_MOBY_LEFT",  comp_quad(moby_lt, hflip_tile(moby_rt), moby_lb, hflip_tile(moby_rb), brick_bg))
    add_b("BG_MOBY_RIGHT", comp_quad(moby_rt, hflip_tile(moby_lt), moby_rb, hflip_tile(moby_lb), brick_bg))

    # 3-frame smooth unidirectional scrolling water currents (UP, DOWN, LEFT, RIGHT)
    wcm = {"B": 12, "C": 13, "D": 11, "W": 2}
    flow_base_u = [wcm[row[x]] for row in [
        "BBBBBBBB",
        "BBBWWBBB",
        "BBCCCCBB",
        "BCCDDCCB",
        "CCDBBDCC",
        "CBBBBBBC",
        "BBBBBBBB",
        "BBBBBBBB",
    ] for x in range(8)]
    flow_base_d = vflip_tile(flow_base_u)
    flow_base_r = rot90_tile(flow_base_u)
    flow_base_l = hflip_tile(flow_base_r)
    add_b("BG_FLOW_U", [shift_tile_y(flow_base_u, -d) for d in (0, 3, 5)])
    add_b("BG_FLOW_D", [shift_tile_y(flow_base_d, +d) for d in (0, 3, 5)])
    add_b("BG_FLOW_L", [shift_tile_x(flow_base_l, -d) for d in (0, 3, 5)])
    add_b("BG_FLOW_R", [shift_tile_x(flow_base_r, +d) for d in (0, 3, 5)])

    # Full 16x16 Golden Pressure Plate (fills exact remaining Bank B 124..127!)
    plate_tiles = art16_to_4m74([
        ".KKKKKKKKKKKKKK.",
        "KWWWWWWWWWWWWWOK",
        "KWGGGGGGGGGGGGOK",
        "KWGOKKKKKKKKOGOK",
        "KWGOKGGGGGGKOGOK",
        "KWGOKGGWWGGKOGOK",
        "KWGOKGWRRWGKOGOK",
        "KWGOKWRRRRWKOGOK",
        "KWGOKWRRRRWKOGOK",
        "KWGOKGWRRWGKOGOK",
        "KWGOKGGWWGGKOGOK",
        "KWGOKGGGGGGKOGOK",
        "KWGOKKKKKKKKOGOK",
        "KWGGGGGGGGGGGGOK",
        "KOOOOOOOOOOOOOOK",
        ".KKKKKKKKKKKKKK.",
    ], {".": 0, "K": 1, "W": 6, "G": 8, "O": 7, "R": 4}, brick_bg)
    add_b("BG_PLATE", plate_tiles)

    assert len(bank_b) <= 64, f"Bank B overflow: {len(bank_b)}"
    while len(bank_b) < 64:
        bank_b.append([0] * 64)

    # --- BANK C (128..191 -> VRAM 0x80..0xBF): Stationary BG Enemies (0 RAM tiles! 64/64 exact fit) ---
    bank_c: List[List[int]] = []

    def add_c(name: str, tlist: List[List[int]]) -> None:
        bg_idx[name] = 128 + len(bank_c)
        bank_c.extend(tlist)

    # Medusa calm & alarmed (chr3 bank 16)
    med_lt, med_lb = pair_8x16(chr3, 16, 5, 2, [0, 13, 14, 1])
    add_c("BG_MEDUSA_CALM", comp_quad(med_lt, hflip_tile(med_lt), med_lb, hflip_tile(med_lb), brick_bg))
    meda_lt, meda_lb = pair_8x16(chr3, 16, 5, 3, [0, 8, 4, 1])
    add_c("BG_MEDUSA_ANG", comp_quad(meda_lt, hflip_tile(meda_lt), meda_lb, hflip_tile(meda_lb), brick_bg))

    # Snakey L & R (authentic classic Lolo 1 NES forest-green + peach from chr1 bank 0!)
    p_snak = [0, 6, 1, 9]
    sn_tl = t_nes(chr1, 0, 0x46, p_snak)
    sn_tr = t_nes(chr1, 0, 0x56, p_snak)
    sn_bl = t_nes(chr1, 0, 0x47, p_snak)
    sn_br = t_nes(chr1, 0, 0x57, p_snak)
    add_c("BG_SNAKEY_L", comp_quad(sn_tl, sn_tr, sn_bl, sn_br, brick_bg))
    add_c("BG_SNAKEY_R", comp_quad(hflip_tile(sn_tr), hflip_tile(sn_tl), hflip_tile(sn_br), hflip_tile(sn_bl), brick_bg))

    # Gol asleep & awake (4 directions, authentic NES pink Gol from chr2 bank 1 & bank 2!)
    p_gol = [0, 2, 5, 1]
    gu_t, gu_b = t_nes(chr2, 1, 0x10, p_gol), t_nes(chr2, 1, 0x11, p_gol)
    add_c("BG_GOL_UP", comp_quad(hflip_tile(gu_t), gu_t, hflip_tile(gu_b), gu_b, brick_bg))
    gds_t, gds_b = t_nes(chr2, 1, 0x00, p_gol), t_nes(chr2, 1, 0x01, p_gol)
    add_c("BG_GOL_DOWN_SL", comp_quad(gds_t, hflip_tile(gds_t), gds_b, hflip_tile(gds_b), brick_bg))
    gls_tl, gls_tr = t_nes(chr2, 1, 0x20, p_gol), t_nes(chr2, 1, 0x30, p_gol)
    gls_bl, gls_br = t_nes(chr2, 1, 0x21, p_gol), t_nes(chr2, 1, 0x31, p_gol)
    add_c("BG_GOL_LEFT_SL",  comp_quad(gls_tl, gls_tr, gls_bl, gls_br, brick_bg))
    add_c("BG_GOL_RIGHT_SL", comp_quad(hflip_tile(gls_tr), hflip_tile(gls_tl), hflip_tile(gls_br), hflip_tile(gls_bl), brick_bg))
    gda_t, gda_b = t_nes(chr2, 2, 0x40, p_gol), t_nes(chr2, 2, 0x41, p_gol)
    add_c("BG_GOL_DOWN_AW", comp_quad(gda_t, hflip_tile(gda_t), gda_b, hflip_tile(gda_b), brick_bg))
    gla_tl, gla_tr = t_nes(chr2, 2, 0x60, p_gol), t_nes(chr2, 2, 0x70, p_gol)
    gla_bl, gla_br = t_nes(chr2, 2, 0x61, p_gol), t_nes(chr2, 2, 0x71, p_gol)
    add_c("BG_GOL_LEFT_AW",  comp_quad(gla_tl, gla_tr, gla_bl, gla_br, brick_bg))
    add_c("BG_GOL_RIGHT_AW", comp_quad(hflip_tile(gla_tr), hflip_tile(gla_tl), hflip_tile(gla_br), hflip_tile(gla_bl), brick_bg))

    # Authentic NES Stationary Egg (0x68) & Cracked Egg (0x6B) from Lolo 1 CHR bank 0 ($9A80 Pal 2: White + Pink!)
    p_egg = [0, 2, 5, 1]
    egg_tl, egg_tr = t_nes(chr1, 0, 0xE6, p_egg), t_nes(chr1, 0, 0xF6, p_egg)
    egg_bl, egg_br = t_nes(chr1, 0, 0xE7, p_egg), t_nes(chr1, 0, 0xF7, p_egg)
    add_c("BG_EGG", comp_quad(egg_tl, egg_tr, egg_bl, egg_br, brick_bg))
    egc_tl, egc_tr = t_nes(chr1, 0, 0xC6, p_egg), t_nes(chr1, 0, 0xD6, p_egg)
    egc_bl, egc_br = t_nes(chr1, 0, 0xC7, p_egg), t_nes(chr1, 0, 0xD7, p_egg)
    add_c("BG_EGG_CRACK", comp_quad(egc_tl, egc_tr, egc_bl, egc_br, brick_bg))

    # Sleeping Leeper on brick_bg (chr3 bank 16)
    sl_lt, sl_lb = pair_8x16(chr3, 16, 6, 13, [0, 2, 10, 1])
    add_c("BG_LEEPER_SLEEP", comp_quad(sl_lt, hflip_tile(sl_lt), sl_lb, hflip_tile(sl_lb), brick_bg))

    # Authentic NES Sleeping Skull on brick_bg (chr3 bank 20 r0c6, NES palette $0F $30 $00 $0F!)
    sk_lt, sk_lb = pair_8x16(chr3, 20, 0, 6, [0, 2, 14, 1])
    add_c("BG_SKULL_SLEEP", comp_quad(sk_lt, hflip_tile(sk_lt), sk_lb, hflip_tile(sk_lb), brick_bg))

    # Authentic NES Lolo 3 Moby facing DOWN (chr3 bank 20 r6 c13 is the right half -> mirror on left!)
    moby_dt, moby_db = pair_8x16(chr3, 20, 6, 13, p_moby)
    add_c("BG_MOBY_DOWN", comp_quad(hflip_tile(moby_dt), moby_dt, hflip_tile(moby_db), moby_db, brick_bg))

    assert len(bank_c) <= 64, f"Bank C overflow: {len(bank_c)}"
    while len(bank_c) < 64:
        bank_c.append([0] * 64)

    # --- BANK D (192..255 -> VRAM 0x00..0x3F under UI/HUD Row Descriptor 0x85!) ---
    bank_d: List[List[int]] = []
    ui_idx: Dict[str, int] = {}

    def add_d(name: str, tlist: List[List[int]]) -> None:
        ui_idx[name] = len(bank_d)
        bank_d.extend(tlist)

    add_d("UI_BLACK", [[0] * 64])
    add_d("UI_HUD_SHOT", [t_nes(chr3, 8, 0xCF, p_chest), t_nes(chr3, 8, 0xDF, p_chest)])
    add_d("UI_MENU_BOX", [tile_uze_to_m74(t, True) for t in make_menu_frame_tiles()])

    # Crisp 8x8 Compact 1-Row HUD Powerup Cards (frees 8 full scanlines for VBlank!)
    pwr_cm = {".": 0, "K": 1, "W": 2, "G": 9, "g": 10, "O": 7, "T": 6, "S": 14, "R": 4}
    ui_pwr_blank = make_icon_tile([
        ".WWWWWW.",
        "WKWWWWKW",
        "WWWWWWWW",
        "WWWWWWWW",
        "WWWWWWWW",
        "WWWWWWWW",
        "WKWWWWKW",
        ".WWWWWW.",
    ], pwr_cm)
    ui_pwr_arrow = make_icon_tile([
        ".WWWWWW.",
        "WWWGGWWW",
        "WWGggGWW",
        "WGggggGW",
        "WWWGgGWW",
        "WWWGgGWW",
        "WWWGGWWW",
        ".WWWWWW.",
    ], pwr_cm)
    ui_pwr_bridge = make_icon_tile([
        ".WWWWWW.",
        "WOOOOOOW",
        "WOTTTTWW",
        "WOKKKKOW",
        "WOTTTTWW",
        "WOKKKKOW",
        "WOOOOOOW",
        ".WWWWWW.",
    ], pwr_cm)
    ui_pwr_hammer = make_icon_tile([
        ".WWWWWW.",
        "WWKKKKWW",
        "WKSSSKKW",
        "WWKKOOKW",
        "WWWOOTWW",
        "WWWOOTWW",
        "WWWOOOWW",
        ".WWWWWW.",
    ], pwr_cm)
    add_d("UI_PWR_BLANK",  [ui_pwr_blank])
    add_d("UI_PWR_ARROW",  [ui_pwr_arrow])
    add_d("UI_PWR_BRIDGE", [ui_pwr_bridge])
    add_d("UI_PWR_HAMMER", [ui_pwr_hammer])

    cur_heart = make_icon_tile([
        "........",
        ".PP..PP.",
        "PWWPPPPP",
        "PWPPPPPP",
        "PPPPPPPP",
        ".PPPPPP.",
        "..PPPP..",
        "...PP...",
    ], {".": 0, "P": 5, "W": 2})
    check_tile = make_icon_tile([
        "........",
        "......GG",
        ".....GG.",
        "....GG..",
        "GG.GG...",
        ".GGG....",
        "..G.....",
        "........",
    ], {".": 0, "G": 10})
    star_tile = make_icon_tile([
        "...YY...",
        "...YY...",
        "YYYYYYYY",
        ".YYYYYY.",
        "..YYYY..",
        ".YY..YY.",
        "YY....YY",
        "........",
    ], {".": 0, "Y": 8})
    add_d("UI_ICON_HEART", [cur_heart])
    add_d("UI_ICON_CHECK", [check_tile])
    add_d("UI_ICON_STAR", [star_tile])

    # Crisp 8x8 4bpp Font (43 tiles: bright white top, cool silver-white bevel!)
    add_d("UI_FONT", [make_font_tile(ch, fg_hi=2, fg_lo=2, bg=0) for ch in FONT_ORDER])
    assert len(bank_d) <= 64, f"Bank D overflow: {len(bank_d)}"
    while len(bank_d) < 64:
        bank_d.append([0] * 64)

    # --- BANK E (256..274 -> VRAM 0x00..0x12 under Border Row Descriptor 0x8A! 19 tiles = 608 B Flash) ---
    bank_e: List[List[int]] = []

    def add_e(name: str, tlist: List[List[int]]) -> None:
        bg_idx[name] = len(bank_e)
        bank_e.extend(tlist)

    add_e("BG_DOOR_OPEN",   [t_nes(chr3, 17, x, p_door) for x in (0xEA, 0xFA, 0xEB, 0xFB)])
    add_e("BG_DOOR_CLOSED", [t_nes(chr3, 17, x, p_door) for x in (0x48, 0x58, 0x49, 0x59)])
    add_e("BG_BORDER",      [t_nes(chr1, 1, x, p_rock) for x in (0xA1, 0xA0, 0xB0, 0x81, 0xB1, 0x60, 0x6A, 0x7E, 0x61, 0x6B, 0x7F)])
    assert len(bank_e) <= 64, f"Bank E overflow: {len(bank_e)}"

    all_tiles = bank_a + bank_b + bank_c + bank_d + bank_e
    assert len(all_tiles) == 256 + len(bank_e)
    return all_tiles, bg_idx, ui_idx


def build_sprites(chr1: bytes, chr3: bytes) -> Tuple[List[List[int]], Dict[str, int]]:
    """
    Build authentic Mode 74 4bpp sprite bank directly from NES CHR-ROM!
    Index 0 = Transparent, Index 1 = Opaque Black outline!
    """
    chr3_sp = chr3[16 * 0x1000 : 17 * 0x1000]
    chr3_b20 = chr3[20 * 0x1000 : 21 * 0x1000]
    sprites: List[List[int]] = []
    idx: Dict[str, int] = {}

    def add_sp(name: str, tlist: List[List[int]]) -> int:
        start = len(sprites)
        idx[name] = start
        sprites.extend(tlist)
        return start

    def grab_sym(row: int, col: int, pal4: Sequence[int], flip_left: bool = False) -> List[List[int]]:
        tl = nes_tile_to_m74(chr3_sp, (row * 16 + col) * 2 + 0, pal4)
        bl = nes_tile_to_m74(chr3_sp, (row * 16 + col) * 2 + 1, pal4)
        if flip_left:
            tl = hflip_tile(tl)
            bl = hflip_tile(bl)
        return [tl, bl]

    def grab_asym(row: int, col_l: int, col_r: int, pal4: Sequence[int], flip_l: bool = False, flip_r: bool = False) -> List[List[int]]:
        tl = nes_tile_to_m74(chr3_sp, (row * 16 + col_l) * 2 + 0, pal4)
        bl = nes_tile_to_m74(chr3_sp, (row * 16 + col_l) * 2 + 1, pal4)
        tr = nes_tile_to_m74(chr3_sp, (row * 16 + col_r) * 2 + 0, pal4)
        br = nes_tile_to_m74(chr3_sp, (row * 16 + col_r) * 2 + 1, pal4)
        if flip_l:
            tl = hflip_tile(tl); bl = hflip_tile(bl)
        if flip_r:
            tr = hflip_tile(tr); br = hflip_tile(br)
        return [tl, tr, bl, br]

    def grab_pair_2r(r_l: int, c_l: int, fl: bool, r_r: int, c_r: int, fr: bool, pal4: Sequence[int]) -> List[List[int]]:
        tl = nes_tile_to_m74(chr3_sp, (r_l * 16 + c_l) * 2 + 0, pal4)
        bl = nes_tile_to_m74(chr3_sp, (r_l * 16 + c_l) * 2 + 1, pal4)
        tr = nes_tile_to_m74(chr3_sp, (r_r * 16 + c_r) * 2 + 0, pal4)
        br = nes_tile_to_m74(chr3_sp, (r_r * 16 + c_r) * 2 + 1, pal4)
        if fl:
            tl = hflip_tile(tl); bl = hflip_tile(bl)
        if fr:
            tr = hflip_tile(tr); br = hflip_tile(br)
        return [tl, tr, bl, br]

    def art8(art: List[str], cmap: Dict[str, int]) -> List[int]:
        return [cmap[art[y][x]] for y in range(8) for x in range(8)]

    def half16(art: List[str], cm: Dict[str, int]) -> List[List[int]]:
        return [
            [cm[art[y][x]] for y in range(8) for x in range(8)],
            [cm[art[8 + y][x]] for y in range(8) for x in range(8)],
        ]

    # Exact NES 2bpp -> Mode 74 4bpp palettes (verified visually on zoomed CHR sheets!)
    P_LOLO     = [0, 2, 12, 1]  # White eyes/shoes/gloves, Blue body, Black outline
    P_LALA     = [0, 2,  5, 1]  # White bow/eyes/shoes, Pink body, Black outline
    P_DON      = [0, 2, 15, 1]  # Consistent purplish Don Medusa (White eyes/horns, Purple body, Black outline)
    P_ALMA_RED = [0, 2,  4, 1]  # Red Eggerland Mystery Alma (White eyes, Bright Red body, Black outline)
    P_LEEPER   = [0, 2, 10, 1]  # White eyes/paws, Green Leeper, Black outline
    P_SKULL_AW = [0, 2,  4, 1]  # White skull bone, Glowing Red eyes, Black sockets/outline
    P_ROCKY    = [0, 2, 14, 1]  # Exact NES SP Pal 3 ($0F $30 $10 $03): White bevel/eyes, Gray body, Black outline!

    # --- LOLO (true NES asymmetric 16x16 pairs with authentic single top-left specular shine!) ---
    add_sp("SP_LOLO_D0",   grab_asym(0, 0,  8, P_LOLO))
    add_sp("SP_LOLO_D1",   grab_asym(0, 1,  9, P_LOLO))
    add_sp("SP_LOLO_D2",   grab_asym(0, 3, 11, P_LOLO))
    add_sp("SP_LOLO_U0",   grab_asym(0, 5, 13, P_LOLO))
    add_sp("SP_LOLO_U1",   grab_asym(0, 6, 14, P_LOLO))
    add_sp("SP_LOLO_U2",   grab_asym(1, 0,  8, P_LOLO))
    add_sp("SP_LOLO_R0",   grab_asym(1, 10, 2, P_LOLO, flip_l=True, flip_r=True))
    add_sp("SP_LOLO_R1",   grab_asym(1, 11, 3, P_LOLO, flip_l=True, flip_r=True))

    # --- LALA (reuses Lolo's 3 non-bow tiles via runtime remap {12->5}, storing ONLY the 6 ribbon-bow tiles -> -576 B!) ---
    add_sp("SP_LALA_BOW", [
        nes_tile_to_m74(chr3_sp, (2 * 16 +  3) * 2 + 0, P_LALA),            # 0: D0 TR
        nes_tile_to_m74(chr3_sp, (2 * 16 +  4) * 2 + 0, P_LALA),            # 1: D1 TR
        nes_tile_to_m74(chr3_sp, (2 * 16 + 11) * 2 + 0, P_LALA),            # 2: U0 TL
        nes_tile_to_m74(chr3_sp, (2 * 16 + 12) * 2 + 0, P_LALA),            # 3: U1 TL
        hflip_tile(nes_tile_to_m74(chr3_sp, (3 * 16 + 3) * 2 + 0, P_LALA)), # 4: R0 TL
        hflip_tile(nes_tile_to_m74(chr3_sp, (3 * 16 + 4) * 2 + 0, P_LALA)), # 5: R1 TL
    ])

    # --- LOLO & LALA VICTORY DANCE ($1C/$1D), DEATH ($14..$17), & MEDUSA ZAPPED ($18..$1B) ---
    # Lolo 1 SP Pal 0 maps bit-pair 1=White, 2=Black outline, 3=Blue/Pink body (indices 2 & 3 swapped vs Lolo 3!)
    chr1_sp = chr1[0:4096]
    chr1_b1 = chr1[4096:8192]
    P_LOLO_CHR1 = [0, 2, 1, 12]
    P_LALA_CHR1 = [0, 2, 1,  5]
    P_ZAP       = [0, 2, 5,  1]  # Lolo 1 SP Pal 2 ($0F $30 $25 $0F): White eyes, Pink outline, Black charred body!

    def grab_chr1_quad(bank: bytes, tl_id: int, tr_id: int, pal4: Sequence[int], flip: bool = False) -> List[List[int]]:
        tl = nes_tile_to_m74(bank, tl_id,     pal4)
        bl = nes_tile_to_m74(bank, tl_id + 1, pal4)
        tr = nes_tile_to_m74(bank, tr_id,     pal4)
        br = nes_tile_to_m74(bank, tr_id + 1, pal4)
        if flip:
            tl = hflip_tile(tl); bl = hflip_tile(bl)
            tr = hflip_tile(tr); br = hflip_tile(br)
        return [tl, tr, bl, br]

    add_sp("SP_LOLO_WIN0",  grab_chr1_quad(chr1_sp, 0xA2, 0xB2, P_LOLO_CHR1))
    add_sp("SP_LOLO_WIN1",  grab_chr1_quad(chr1_sp, 0xA0, 0xB0, P_LOLO_CHR1))

    # Authentic Lolo 1 ($B1F6) 4-pose death animation: $14 shocked, $15/$16 flailing, $17 dizzy
    # (Lala reuses SP_LOLO_WIN0..DIE2 via 1-nibble runtime remap {12->5}, saving 768 B Flash!)
    add_sp("SP_LOLO_SHOCK", grab_chr1_quad(chr1_sp, 0x42, 0x52, P_LOLO_CHR1))
    add_sp("SP_LOLO_DIE0",  grab_chr1_quad(chr1_sp, 0xC0, 0xD0, P_LOLO_CHR1))
    add_sp("SP_LOLO_DIE1",  grab_chr1_quad(chr1_sp, 0xC2, 0xD2, P_LOLO_CHR1))
    add_sp("SP_LOLO_DIE2",  grab_chr1_quad(chr1_sp, 0xC4, 0xD4, P_LOLO_CHR1))

    # Authentic Lolo 1 ($AC36) Medusa/Don Medusa charred/zapped poses ($18=U, $19=R, $1A=D [bank 1!], $1B=hflip R)
    add_sp("SP_LOLO_ZAP_U", grab_chr1_quad(chr1_sp, 0x44, 0x54, P_ZAP))
    add_sp("SP_LOLO_ZAP_R", grab_chr1_quad(chr1_sp, 0x50, 0x40, P_ZAP, flip=True))
    add_sp("SP_LOLO_ZAP_D", grab_chr1_quad(chr1_b1, 0xC0, 0xD0, P_ZAP))

    # --- AUTHENTIC NES EGGS (Lolo 1 CHR bank 0 metasprites 0x68/0x6B/0x69/0x6A, Pal 2: White + Pink!) ---
    P_EGG = [0, 2, 5, 1]
    add_sp("SP_EGG", [
        nes_tile_to_m74(chr1_sp, 0xE6, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xF6, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xE7, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xF7, P_EGG),
    ])
    add_sp("SP_EGG_CRACK", [
        nes_tile_to_m74(chr1_sp, 0xC6, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xD6, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xC7, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xD7, P_EGG),
    ])
    add_sp("SP_EGG_SINK1_H", [
        nes_tile_to_m74(chr1_sp, 0xE8, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xE9, P_EGG),
    ])
    add_sp("SP_EGG_SINK2_H", [
        nes_tile_to_m74(chr1_sp, 0xF8, P_EGG),
        nes_tile_to_m74(chr1_sp, 0xF9, P_EGG),
    ])

    # --- AUTHENTIC NES SNAKEY FRONT POSE (Lolo 1 CHR bank 1 0xC2/D2/C3/D3 -> 4-frame smooth turn & panic!) ---
    P_SNAK = [0, 6, 1, 9]
    add_sp("SP_SNAKEY_FL", [
        nes_tile_to_m74(chr1_b1, 0xC2, P_SNAK),
        nes_tile_to_m74(chr1_b1, 0xD2, P_SNAK),
        nes_tile_to_m74(chr1_b1, 0xC3, P_SNAK),
        nes_tile_to_m74(chr1_b1, 0xD3, P_SNAK),
    ])

    # --- DON MEDUSA (authentic horned Don Medusa closed/open jaw in consistent purplish palette!) ---
    add_sp("SP_DON_0_H", grab_sym(5, 5,  P_DON))
    add_sp("SP_DON_1_H", grab_sym(5, 13, P_DON))

    # --- ALMA (authentic NES Lolo 1 $3E..$4D: Gray in Lolo 1/2/3, Red in Eggerland Mystery!) ---
    # Exact 28-tile layout repeated identically for Gray & Red so RenderEnemySprite uses a single stride offset!
    def add_alma_set(prefix: str, pal4: Sequence[int]) -> None:
        add_sp(f"{prefix}_D0_H",  [nes_tile_to_m74(chr1_sp, 0x68, pal4), nes_tile_to_m74(chr1_sp, 0x69, pal4)])
        add_sp(f"{prefix}_D1_H",  [nes_tile_to_m74(chr1_sp, 0x78, pal4), nes_tile_to_m74(chr1_sp, 0x79, pal4)])
        add_sp(f"{prefix}_U0_H",  [nes_tile_to_m74(chr1_sp, 0x6A, pal4), nes_tile_to_m74(chr1_sp, 0x6B, pal4)])
        add_sp(f"{prefix}_U1_H",  [nes_tile_to_m74(chr1_sp, 0x7A, pal4), nes_tile_to_m74(chr1_sp, 0x7B, pal4)])
        add_sp(f"{prefix}_R0",    grab_chr1_quad(chr1_sp, 0x58, 0x48, pal4, flip=True))
        add_sp(f"{prefix}_R1",    grab_chr1_quad(chr1_b1, 0xA6, 0xB6, pal4, flip=False))
        add_sp(f"{prefix}_R2",    grab_chr1_quad(chr1_sp, 0x18, 0x08, pal4, flip=True))
        add_sp(f"{prefix}_ROLL0", grab_chr1_quad(chr1_sp, 0x3A, 0x2A, pal4, flip=True))
        add_sp(f"{prefix}_ROLL1", grab_chr1_quad(chr1_sp, 0x1A, 0x0A, pal4, flip=True))

    # Eggerland Mystery Red Alma reuses SP_ALMA_* via 1-nibble runtime remap {14->4}, saving 896 B Flash!
    add_alma_set("SP_ALMA",     P_ROCKY)

    # --- LEEPER (authentic NES Lolo 1 $4E..$55 2-frame hopping green cat-eared Leeper!) ---
    P_LEEPER_CHR1 = [0, 2, 1, 10]  # White eyes/paws, Black outline/pupils, Bright Green body!
    add_sp("SP_LEEPER_U0_H", [nes_tile_to_m74(chr1_b1, 0x62, P_LEEPER_CHR1), nes_tile_to_m74(chr1_b1, 0x63, P_LEEPER_CHR1)])
    add_sp("SP_LEEPER_U1_H", [nes_tile_to_m74(chr1_sp, 0xB8, P_LEEPER_CHR1), nes_tile_to_m74(chr1_sp, 0xB9, P_LEEPER_CHR1)])
    add_sp("SP_LEEPER_D0_H", [nes_tile_to_m74(chr1_b1, 0x44, P_LEEPER_CHR1), nes_tile_to_m74(chr1_b1, 0x45, P_LEEPER_CHR1)])
    add_sp("SP_LEEPER_D1_H", [nes_tile_to_m74(chr1_sp, 0x98, P_LEEPER_CHR1), nes_tile_to_m74(chr1_sp, 0x99, P_LEEPER_CHR1)])
    add_sp("SP_LEEPER_R0",   grab_chr1_quad(chr1_sp, 0xBA, 0xAA, P_LEEPER_CHR1, flip=True))
    add_sp("SP_LEEPER_R1",   grab_chr1_quad(chr1_b1, 0x64, 0x74, P_LEEPER_CHR1, flip=False))

    # --- SKULL (awake sprites from chr3 bank 20 r1c9/r1c1; sleeping skull is a BG tile!) ---
    add_sp("SP_SKULL_0_HALF", [
        nes_tile_to_m74(chr3_b20, (1 * 16 + 9) * 2 + 0, P_SKULL_AW),
        nes_tile_to_m74(chr3_b20, (1 * 16 + 9) * 2 + 1, P_SKULL_AW),
    ])
    add_sp("SP_SKULL_1_HALF", [
        nes_tile_to_m74(chr3_b20, (1 * 16 + 1) * 2 + 0, P_SKULL_AW),
        nes_tile_to_m74(chr3_b20, (1 * 16 + 1) * 2 + 1, P_SKULL_AW),
    ])

    # --- ROCKY (authentic NES Lolo 1 $26..$31 — deduplicated upper halves: 16->11 tiles, -160 B!) ---
    add_sp("SP_ROCKY_D0_H", [
        nes_tile_to_m74(chr1_sp, 0x6C, P_ROCKY),
        nes_tile_to_m74(chr1_sp, 0x6D, P_ROCKY),
    ])
    add_sp("SP_ROCKY_D1_B", [
        nes_tile_to_m74(chr1_sp, 0x7D, P_ROCKY),
    ])
    add_sp("SP_ROCKY_U0_H", [
        nes_tile_to_m74(chr1_sp, 0x8C, P_ROCKY),
        nes_tile_to_m74(chr1_sp, 0x8D, P_ROCKY),
    ])
    add_sp("SP_ROCKY_U1_B", [
        nes_tile_to_m74(chr1_sp, 0xAD, P_ROCKY),
    ])
    add_sp("SP_ROCKY_R", [
        hflip_tile(nes_tile_to_m74(chr1_sp, 0x2C, P_ROCKY)), # 0: R0/R1 TR (TL reuses SP_ROCKY_U0_H)
        hflip_tile(nes_tile_to_m74(chr1_sp, 0x3D, P_ROCKY)), # 1: R0 BL
        hflip_tile(nes_tile_to_m74(chr1_sp, 0x2D, P_ROCKY)), # 2: R0 BR
        hflip_tile(nes_tile_to_m74(chr1_sp, 0x5D, P_ROCKY)), # 3: R1 BL
        hflip_tile(nes_tile_to_m74(chr1_sp, 0x4D, P_ROCKY)), # 4: R1 BR
    ])

    # --- PROJECTILES & FX (authentic original NES CHR sprites!) ---
    # Lolo magic shot orb (Lolo 3 CHR bank 20 tile 0xFE: crisp bright white ring)
    shot_tile = nes_tile_to_m74(chr3_b20, 0xFE, [0, 2, 13, 1])
    # Authentic NES 16x16 Gol Fireball comet ($5E..$61 from Lolo 1 CHR bank 0, SP Pal 2: White + Pink!)
    P_FIRE = [0, 2, 5, 1]
    fire_d_top = nes_tile_to_m74(chr1_sp, 0xE2, P_FIRE)
    fire_d_bot = nes_tile_to_m74(chr1_sp, 0xE3, P_FIRE)
    fire_u_top = vflip_tile(fire_d_bot)
    fire_u_bot = vflip_tile(fire_d_top)
    fire_r = [
        nes_tile_to_m74(chr1_sp, 0xE0, P_FIRE),
        nes_tile_to_m74(chr1_sp, 0xF0, P_FIRE),
        nes_tile_to_m74(chr1_sp, 0xE1, P_FIRE),
        nes_tile_to_m74(chr1_sp, 0xF1, P_FIRE),
    ]
    # Medusa / Don Medusa authentic NES twin-eye laser spear (Lolo 1 CHR bank 0 0xEC/0xED & 0xFC/0xFD!)
    # Drawn 16x16 via Blit16Sym -> iconic symmetric streaks converging into a sharp spear!
    P_BEAM = [0, 2, 8, 4]  # Crisp dazzling white NES laser streaks
    beam_d_top = nes_tile_to_m74(chr1_sp, 0xEC, P_BEAM)
    beam_d_bot = nes_tile_to_m74(chr1_sp, 0xED, P_BEAM)
    beam_u_top = vflip_tile(beam_d_bot)
    beam_u_bot = vflip_tile(beam_d_top)
    beam_h_top = nes_tile_to_m74(chr1_sp, 0xFC, P_BEAM)
    beam_h_bot = nes_tile_to_m74(chr1_sp, 0xFD, P_BEAM)
    pop0 = art8([
        "Y......Y",
        ".Y.WW.Y.",
        "..WWWW..",
        ".WWWWWW.",
        ".WWWWWW.",
        "..WWWW..",
        ".Y.WW.Y.",
        "Y......Y",
    ], {".": 0, "Y": 8, "W": 2})
    pop1 = art8([
        "..Y..Y..",
        ".Y....Y.",
        "Y..WW..Y",
        "..W..W..",
        "..W..W..",
        "Y..WW..Y",
        ".Y....Y.",
        "..Y..Y..",
    ], {".": 0, "Y": 7, "W": 2})

    add_sp("SP_SHOT",     [shot_tile])
    add_sp("SP_FIRE_D_H", [fire_d_top, fire_d_bot])
    add_sp("SP_FIRE_U_H", [fire_u_top, fire_u_bot])
    add_sp("SP_FIRE_R",   fire_r)
    add_sp("SP_BEAM_D_H", [beam_d_top, beam_d_bot])
    add_sp("SP_BEAM_U_H", [beam_u_top, beam_u_bot])
    add_sp("SP_BEAM_H_H", [beam_h_top, beam_h_bot])
    # Authentic NES ($6C) 16x16 Hollow White+Blue Square Respawn Framer (chr1 bank 1 0xA2/A3, symmetric!)
    add_sp("SP_RESPAWN_H", [
        nes_tile_to_m74(chr1_b1, 0xA2, P_LOLO_CHR1),
        nes_tile_to_m74(chr1_b1, 0xA3, P_LOLO_CHR1),
    ])
    add_sp("SP_POP0",     [pop0])
    add_sp("SP_POP1",     [pop1])

    assert len(sprites) <= 255, f"Sprite bank too large ({len(sprites)} tiles)"
    return sprites, idx


# ---------------------------------------------------------------------------
# Colorful 4bpp Pixel-Art Banners for ADV_LOLO.DAT (24 RAM tiles = 768 B -> 2 sectors)
# ---------------------------------------------------------------------------
def build_banner(
    title_mode: bool,
    bg_tiles: Optional[List[List[int]]] = None,
    bg_idx: Optional[Dict[str, int]] = None,
) -> bytes:
    """Build a 1024-byte (2-sector) 4bpp Mode 74 banner asset (24 banner tiles + 8 pre-keyed title icons)."""
    W, H = 96, 16
    img = [[0] * W for _ in range(H)]

    if title_mode:
        # Classic NES "Adventures of Lolo" inspired chunky 3D beveled title logo (NO hearts, NO rainbow!)
        # Authentic Lolo title palette ($83CD/$83D1): White specular (2), Sky Cyan (13), Royal Blue (12), Deep Navy 3D extrusion (11)
        glyphs_lolo = {
            "L": [
                "..2222222.........",
                ".2CCCCCCC1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1........",
                ".2CCBBBBB1..2222..",
                ".2CCBBBBB222CCCC1.",
                ".2CCBBBBBBBBBBBB1.",
                ".2CCBBBBBBBBBBBB1.",
                "..111111111111111.",
                "...11111111111111.",
            ],
            "O": [
                "....2222222222....",
                "..22CCCCCCCCCC21..",
                ".2CCCCBBBBBBCCC1..",
                ".2CCBB111111BBC1..",
                ".2CCBB1....1BBB1..",
                ".2CCBB1....1BBB1..",
                ".2CCBB1....1BBB1..",
                ".2CCBB1....1BBB1..",
                ".2CCBB1....1BBB1..",
                ".2CCBB122221BBB1..",
                ".2CCBBBBBBBBBBB1..",
                "..2BBBBBBBBBBBB1..",
                "...111111111111...",
                "....1111111111....",
            ],
        }
        cm = {".": 0, "2": 2, "C": 13, "B": 12, "1": 11}
        xs = [4, 27, 51, 74]
        for ch, ox in zip("LOLO", xs):
            g = glyphs_lolo[ch]
            # Crisp 2px deep-navy 3D drop extrusion down-right first
            for y, row in enumerate(g):
                for x, chp in enumerate(row):
                    if chp != "." and ox + x + 2 < W and y + 2 < H:
                        img[y + 2][ox + x + 2] = 11
                    if chp != "." and ox + x + 1 < W and y + 2 < H:
                        img[y + 2][ox + x + 1] = 11
            # Sculpted beveled letter face
            for y, row in enumerate(g):
                for x, chp in enumerate(row):
                    v = cm[chp]
                    if v != 0 and ox + x < W and y + 1 < H:
                        img[y + 1][ox + x] = v
    else:
        word = "VICTORY!"
        grad = [2, 8, 8, 7, 13, 12, 15, 5]
        ox = 16
        for i, ch in enumerate(word):
            g = FONT_GLYPHS[ch]
            for y in range(8):
                for x in range(8):
                    if g[y][x] == "1":
                        px = ox + i * 8 + x
                        if px + 1 < W and y * 2 + 1 < H:
                            img[y * 2 + 1][px + 1] = 11
                        img[y * 2][px] = grad[y]
                        if y * 2 + 1 < H:
                            img[y * 2 + 1][px] = grad[min(7, y + 1)]
        for hx in (3, 85):
            for y in range(6):
                for x in range(6):
                    if (y == 0 and x in (1, 4)) or (y in (1, 2)) or (y == 3 and 1 <= x <= 4) or (y == 4 and 2 <= x <= 3):
                        img[y + 5][hx + x] = 5

    out = bytearray(1024)
    for ty in range(2):
        for tx in range(12):
            tid = ty * 12 + tx
            tile64 = [img[ty * 8 + py][tx * 8 + px] for py in range(8) for px in range(8)]
            out[tid * 32 : (tid + 1) * 32] = pack_m74_tile(tile64)

    # Pre-bake brick-keyed Snakey (tiles 24..27) and Gol (tiles 28..31) into existing padding of title_sector!
    if title_mode and bg_tiles is not None and bg_idx is not None:
        brk = bg_tiles[bg_idx["BG_BRICK"]]
        for rt_base, key_name in ((24, "BG_SNAKEY_R"), (28, "BG_GOL_LEFT_AW")):
            b0 = bg_idx[key_name]
            for q in range(4):
                src = bg_tiles[b0 + q]
                keyed = list(src)
                for r in range(8):
                    row_off = r * 8
                    for c in range(8):
                        p = src[row_off + c]
                        if p == 3:
                            keyed[row_off + c] = 0
                        elif p == 9 and brk[row_off + c] == 9 and c < 7 and src[row_off + c + 1] == 3:
                            keyed[row_off + c] = 0
                out[(rt_base + q) * 32 : (rt_base + q + 1) * 32] = pack_m74_tile(keyed)
    return bytes(out)


def pack_room_record(rm: dict) -> bytes:
    buf = bytearray(144)
    buf[0:121] = bytes(rm["grid"])
    buf[121] = rm["door_pos"] & 0xFF
    buf[122] = rm["flags"] & 0xFF
    buf[123] = rm["campaign"] & 0xFF
    buf[124:127] = bytes(rm["power_type"])
    buf[127:130] = bytes(rm["power_hearts"])
    buf[130] = rm["floor"] & 0xFF
    buf[131] = rm["room_in_floor"] & 0xFF
    lbl = rm["label"].encode("ascii")[:8].ljust(8, b" ")
    buf[132:140] = lbl
    pw = rm["password"].encode("ascii")[:4]
    buf[140:144] = pw
    return bytes(buf)


def build_adv_lolo_dat(
    rooms: List[dict],
    campaigns: List[Tuple[int, int]],
    brr_pack: bytes,
    brr_entries: List[dict],
    songs: List[dict],
    sfx_pack: bytes,
    bg_tiles: List[List[int]],
    bg_idx: Dict[str, int],
) -> bytes:
    total_rooms = len(rooms)
    # Pack all 429 rooms tightly at 144 B/room (0 B wasted padding!) so the ENTIRE pack fits in 128 KB SPI RAM!
    rooms_blob = bytearray()
    for rm in rooms:
        rooms_blob.extend(pack_room_record(rm))
    rooms_blob.extend(bytes((-len(rooms_blob)) % 512))
    room_sectors = len(rooms_blob) // 512

    title_sector = 1 + room_sectors
    ending_sector = title_sector + 2       # 2 sectors per 4bpp banner (768 B active)
    brr_sector = ending_sector + 2
    brr_padded = brr_pack + bytes((-len(brr_pack)) % 512)
    brr_sectors = len(brr_padded) // 512

    # Pack all 2A03 BGM streams contiguously with flat 32-bit SPI RAM byte addresses (0 padding!)
    song_base_addr = (brr_sector + brr_sectors) * 512
    song_blob = bytearray()
    song_meta = []
    cur_addr = song_base_addr
    for s in songs:
        data = s["data"]
        start_addr = cur_addr
        loop_addr = cur_addr + s["loop_off"]
        flags = 1 if s["looping"] else 0
        song_meta.append((start_addr, loop_addr, flags))
        song_blob.extend(data)
        cur_addr += len(data)

    # Pack SFX + Sound Test names + UI Scripts contiguously right after songs (flat 32-bit SPI RAM address!)
    sfx_base_addr = cur_addr
    tail_blob = bytearray(song_blob)
    tail_blob.extend(sfx_pack)
    tail_blob.extend(bytes((-len(tail_blob)) % 512))

    total_sectors = (brr_sector + brr_sectors) + (len(tail_blob) // 512)
    assert total_sectors <= 256, f"ADV_LOLO.DAT exceeds 128 KB SPI RAM: {total_sectors} sectors ({total_sectors*512} B)"

    # Sector 0: Header v4 (512 bytes, loaded verbatim at SPI RAM 0x00000!)
    hdr = bytearray(512)
    hdr[0:4] = b"ADVO"
    struct.pack_into("<HHHH", hdr, 4, 4, total_rooms, title_sector, ending_sector)
    for ci, (start, count) in enumerate(campaigns[:4]):
        struct.pack_into("<HH", hdr, 12 + ci * 4, start, count)
    if len(campaigns) > 4:
        struct.pack_into("<HH", hdr, 292, campaigns[4][0], campaigns[4][1])
    struct.pack_into("<I", hdr, 296, sfx_base_addr)
    struct.pack_into("<HH", hdr, 28, brr_sector, len(brr_pack))
    for bi, ent in enumerate(brr_entries[:4]):
        flags_b = 1 if ent["loop"] else 0
        struct.pack_into("<HHHH", hdr, 32 + bi * 8,
                         ent["offset"], ent["byte_len"], ent["loop_start"],
                         (ent["base_rate"] & 0x7FFF) | (flags_b << 15))
    # Extended BRR4 table entries 4..7 stored cleanly at offset 260..291 (hdr[258] = total BRR4 count)
    struct.pack_into("<H", hdr, 258, len(brr_entries))
    for bi, ent in enumerate(brr_entries[4:8]):
        flags_b = 1 if ent["loop"] else 0
        struct.pack_into("<HHHH", hdr, 260 + bi * 8,
                         ent["offset"], ent["byte_len"], ent["loop_start"],
                         (ent["base_rate"] & 0x7FFF) | (flags_b << 15))
    struct.pack_into("<HH", hdr, 64, len(songs), total_sectors)
    for si, (sa, la, fl) in enumerate(song_meta[:16]):
        struct.pack_into("<IIBBBB", hdr, 68 + si * 12, sa, la, fl, 0, 0, 0)

    out = bytearray(hdr)
    out.extend(rooms_blob)
    out.extend(build_banner(True, bg_tiles, bg_idx))
    out.extend(build_banner(False))
    out.extend(brr_padded)
    out.extend(tail_blob)
    assert len(out) == total_sectors * 512
    return bytes(out)


def write_m74_packed_tiles(bg_path: Path, sp_path: Path, bg_tiles: List[List[int]], sp_tiles: List[List[int]]) -> None:
    """Emit M74BgTiles (256B-aligned) + LoloSprites + M74Palette as pure GAS data for lolo_video_core.S
    so they link right after .vectors/.progmem.gcc* with minimal leading fill and 16B tail pad."""
    def emit_tiles(lines: List[str], tiles: List[List[int]]) -> None:
        for t in tiles:
            packed = pack_m74_tile(t)
            for r in range(4):
                row = ",".join(f"0x{packed[r*8+c]:02X}" for c in range(8))
                lines.append(f"  .byte {row}")

    lines = [
        f"; Auto-generated Mode 74 4bpp BG ({len(bg_tiles)}) + Sprite ({len(sp_tiles)}) pack by tools/build_lolo_assets.py",
        '.section .progmem.data.M74Pack,"a",@progbits',
        ".balign 256",
        ".global M74BgTiles",
        "M74BgTiles:",
    ]
    emit_tiles(lines, bg_tiles)
    lines.extend([".global LoloSprites", "LoloSprites:"])
    emit_tiles(lines, sp_tiles)
    pal_hex = ",".join(f"0x{c:02X}" for c in M74_PAL_UZE)
    lines.extend([".global M74Palette", "M74Palette:", f"  .byte {pal_hex}", ".text"])
    bg_path.write_text("\n".join(lines) + "\n")
    sp_path.write_text("// M74BgTiles, LoloSprites, and M74Palette are assembled in lolo_video_core.S via lolo_bg_tiles.inc.\n")


def write_assets_header(
    bg_idx: Dict[str, int],
    ui_idx: Dict[str, int],
    sp_idx: Dict[str, int],
    n_bg: int,
    n_sp: int,
    campaigns: List[Tuple[int, int]],
    total_rooms: int,
) -> None:
    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "",
        "// Auto-generated Mode 74 4bpp asset indices by tools/build_lolo_assets.py",
        f"#define NUM_BG_TILES      {n_bg}",
        f"#define NUM_SPRITE_TILES  {n_sp}",
        f"#define TOTAL_ROOMS       {total_rooms}",
        f"#define NUM_CAMPAIGNS     {len(campaigns)}",
        "",
    ]
    for ci, (st, cnt) in enumerate(campaigns):
        lines.append(f"#define CAMP{ci}_START       {st}")
        lines.append(f"#define CAMP{ci}_COUNT       {cnt}")
    lines.append("")
    lines.append("// Canonical grid & placement IDs (ADV_LOLO.DAT)")
    consts = [
        ("T_FLOOR", T_FLOOR), ("T_TREE", T_TREE), ("T_ROCK", T_ROCK),
        ("T_WATER", T_WATER), ("T_WATER_UP", T_WATER_UP), ("T_WATER_DOWN", T_WATER_DOWN),
        ("T_WATER_LEFT", T_WATER_LEFT), ("T_WATER_RIGHT", T_WATER_RIGHT),
        ("T_LAVA", T_LAVA), ("T_SAND", T_SAND), ("T_GRASS", T_GRASS),
        ("T_ARROW_UP", T_ARROW_UP), ("T_ARROW_DOWN", T_ARROW_DOWN),
        ("T_ARROW_LEFT", T_ARROW_LEFT), ("T_ARROW_RIGHT", T_ARROW_RIGHT),
        ("T_BRIDGE_X", T_BRIDGE_X), ("T_BRIDGE_Y", T_BRIDGE_Y),
        ("T_CRUMBLE_X", T_CRUMBLE_X), ("T_CRUMBLE_Y", T_CRUMBLE_Y),
        ("T_CRUMBLED_X", T_CRUMBLED_X), ("T_CRUMBLED_Y", T_CRUMBLED_Y),
        ("T_CHEST", T_CHEST), ("T_CHEST_OPEN", T_CHEST_OPEN),
        ("T_HEART", T_HEART), ("T_HEARTSHOT", T_HEARTSHOT),
        ("T_STAIRS", T_STAIRS), ("T_BURN_BRIDGE_X", T_BURN_BRIDGE_X), ("T_BURN_BRIDGE_Y", T_BURN_BRIDGE_Y),
        ("T_EMERALD", T_EMERALD), ("T_WARP0", T_WARP0),
        ("T_LOLO", T_LOLO), ("T_SNAKEY", T_SNAKEY), ("T_MEDUSA", T_MEDUSA),
        ("T_DON_U", T_DON_U), ("T_GOL_U", T_GOL_U), ("T_ALMA_U", T_ALMA_U),
        ("T_LEEPER_U", T_LEEPER_U), ("T_SKULL_U", T_SKULL_U),
        ("T_ROCKY_U", T_ROCKY_U), ("T_MOBY_U", T_MOBY_U), ("T_LALA", T_LALA),
        ("T_ICE", T_ICE), ("T_PLATE", T_PLATE), ("T_GATE", T_GATE), ("T_SWITCH", T_SWITCH),
        ("PWR_NONE", PWR_NONE), ("PWR_ARROW", PWR_ARROW),
        ("PWR_BRIDGE", PWR_BRIDGE), ("PWR_HAMMER", PWR_HAMMER),
        ("FLAG_UNDERWORLD", FLAG_UNDERWORLD), ("FLAG_LALA", FLAG_LALA),
        ("FLAG_STAIRS", FLAG_STAIRS), ("FLAG_SPECIAL", FLAG_SPECIAL),
        ("FLAG_COOP", FLAG_COOP),
    ]
    for k, v in consts:
        lines.append(f"#define {k:18s} {v}")
    lines.append("")
    lines.append("// Mode 74 Playfield BG tile indices (Descriptor 0x80: Banks A, B, C -> VRAM 0x00..0xBF)")
    for k, v in bg_idx.items():
        lines.append(f"#define {k:18s} {v}")
    lines.append("")
    lines.append("// Mode 74 HUD/Menu UI tile indices (Descriptor 0x85: Bank D -> VRAM 0x00..0x3F)")
    for k, v in ui_idx.items():
        lines.append(f"#define {k:18s} {v}")
    lines.append("")
    lines.append("// Mode 74 4bpp Sprite tile indices (LoloSprites, 32 bytes/tile)")
    for k, v in sp_idx.items():
        lines.append(f"#define {k:18s} {v}")
    lines.append("")
    (SRC_DIR / "lolo_assets.h").write_text("\n".join(lines) + "\n")


def render_sheet_png(tiles: List[List[int]], out_path: Path, is_sprite: bool = False, cols: int = 16, scale: int = 3) -> None:
    nt = len(tiles)
    rows = (nt + cols - 1) // cols
    cell = 8 * scale + 2
    w, h = cols * cell, rows * cell
    buf = bytearray([36, 28, 44] * (w * h))
    for i, t in enumerate(tiles):
        tx = (i % cols) * cell + 1
        ty = (i // cols) * cell + 1
        for py in range(8):
            for px in range(8):
                c = t[py * 8 + px]
                r, g, b = (60, 20, 60) if (is_sprite and c == 0) else M74_PAL_RGB[c]
                for sy in range(scale):
                    for sx in range(scale):
                        off = ((ty + py * scale + sy) * w + (tx + px * scale + sx)) * 3
                        buf[off] = r; buf[off + 1] = g; buf[off + 2] = b
    write_png(out_path, w, h, buf)


def render_banner_png(banner_bytes: bytes, out_path: Path, scale: int = 3) -> None:
    w, h = 96 * scale, 16 * scale
    buf = bytearray(w * h * 3)
    for ty in range(2):
        for tx in range(12):
            base = (ty * 12 + tx) * 32
            for py in range(8):
                for px in range(8):
                    b = banner_bytes[base + py * 4 + (px >> 1)]
                    ci = (b >> 4) if ((px & 1) == 0) else (b & 0x0F)
                    r, g, b_c = M74_PAL_RGB[ci]
                    for sy in range(scale):
                        for sx in range(scale):
                            off = (((ty * 8 + py) * scale + sy) * w + ((tx * 8 + px) * scale + sx)) * 3
                            buf[off] = r; buf[off + 1] = g; buf[off + 2] = b_c
    write_png(out_path, w, h, buf)


def main() -> None:
    parser = argparse.ArgumentParser(description="Build Uzebox Mode 74 assets & ADV_LOLO.DAT from original Lolo/Eggerland ROMs.")
    parser.add_argument("--roms", type=Path, default=None, help="Directory containing the 4 original ROMs (loose or .zip)")
    parser.add_argument("--preview", type=Path, default=None, help="Optional directory to write PNG tile/banner previews")
    args = parser.parse_args()

    GEN_DIR.mkdir(parents=True, exist_ok=True)
    SRC_DIR.mkdir(parents=True, exist_ok=True)
    DEFAULT_DIR.mkdir(parents=True, exist_ok=True)

    roms = load_roms(args.roms)
    rooms, campaigns = extract_all_rooms(roms)
    print(f"Extracted {len(rooms)} rooms across {len(campaigns)} campaigns:")
    names = ["Adventures of Lolo", "Adventures of Lolo 2", "Adventures of Lolo 3", "Eggerland Mystery", "2-Player Co-op"]
    for i, (st, cnt) in enumerate(campaigns):
        print(f"  [{i}] {names[i]:22s}: start={st:3d} count={cnt:3d}")

    songs = extract_all_2a03_songs(roms)
    print(f"Extracted {len(songs)} authentic 2A03 register streams from original NES ROMs:")
    tot_song_b = 0
    for si, s in enumerate(songs):
        tot_song_b += len(s["data"])
        mode = f"loop@{s['loop_off']}" if s["looping"] else "oneshot"
        print(f"  [{si}] {s['name']:16s}: {s['frames']:4d}f ({s['frames']/60:5.1f}s) -> {len(s['data']):5d} B ({mode})")
    print(f"  Total 2A03 stream data: {tot_song_b} B")

    sfx_list = extract_all_2a03_sfx(roms)
    tot_sfx_b = sum(len(s["data"]) for s in sfx_list)
    print(f"Extracted {len(sfx_list)} authentic 2A03 SFX streams from Lolo 1 & 2 ROMs: {tot_sfx_b} B")

    brr_pack, brr_entries = build_brr4_pack()
    print(f"Built {len(brr_entries)} SNES BRR4 instruments: {len(brr_pack)} B")

    chr1 = roms["lolo1"][16 + 32768 :]
    chr2 = roms["lolo2"][16 + 32768 :]
    chr3 = roms["lolo3"][16 + 131072 :]

    bg_tiles, bg_idx, ui_idx = build_bg_tiles(chr1, chr2, chr3)
    sp_tiles, sp_idx = build_sprites(chr1, chr3)
    print(f"Built Mode 74 4bpp BG tiles: {len(bg_tiles)} tiles (5 banks = {len(bg_tiles)*32} bytes)")
    print(f"Built Mode 74 4bpp Sprite tiles: {len(sp_tiles)} tiles ({len(sp_tiles)*32} bytes)")

    sfx_pack, sfx_offs, song_names_off, sfx_names_off, ui_pack_sec, ui_ids = build_sfx_pack(sfx_list)
    write_m74_packed_tiles(GEN_DIR / "lolo_bg_tiles.inc", GEN_DIR / "lolo_sprites.inc", bg_tiles, sp_tiles)
    write_sfx_c_inc(GEN_DIR / "lolo_sfx.inc", sfx_offs, song_names_off, sfx_names_off, ui_pack_sec, ui_ids)
    write_assets_header(bg_idx, ui_idx, sp_idx, len(bg_tiles), len(sp_tiles), campaigns, len(rooms))

    dat = build_adv_lolo_dat(rooms, campaigns, brr_pack, brr_entries, songs, sfx_pack, bg_tiles, bg_idx)
    (DEFAULT_DIR / "ADV_LOLO.DAT").write_bytes(dat)
    print(f"Wrote {DEFAULT_DIR / 'ADV_LOLO.DAT'}: {len(dat)} bytes ({len(dat)//512} sectors)")

    if args.preview is not None:
        args.preview.mkdir(parents=True, exist_ok=True)
        render_sheet_png(bg_tiles, args.preview / "m74_bg_banks.png", is_sprite=False)
        render_sheet_png(sp_tiles, args.preview / "m74_sprites.png", is_sprite=True)
        render_banner_png(build_banner(True), args.preview / "m74_title_banner.png")
        render_banner_png(build_banner(False), args.preview / "m74_ending_banner.png")
        print(f"Wrote preview PNGs to {args.preview}")


if __name__ == "__main__":
    main()
