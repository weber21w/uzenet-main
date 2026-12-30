#!/usr/bin/env python3
"""Generate SWOSCP.DAT, coproc/swos_sprites_meta.h, and optional UZFILES1 bundle
for UzeSWOS 16-Color 4bpp Coprocessor Edition.

All graphics assets are sized to fit cleanly inside the real ESP8266 16 KiB
coprocessor arena (UN_COPROC_ARENA_BYTES = 16384 B) while delivering crisp
160x96 16-color 4bpp pitch + sprite rendering with ~5-13 B/row RLE bandwidth.
"""
from pathlib import Path
import argparse
import glob
import re
import struct
import subprocess
import sys
import zlib

VMCC_PY = Path("/home/datastream/dev/uzenet-main-vmcc/custom-firmware/tools/vmcc/vmcc.py")

HEADER = 76
PLAYER = 38
TEAM = 684
ENTRY = 18

# Semantic 16-color indices (matches coproc/swos_config.h and video_4bpp.S)
# NOTE: In COPROC_FB_OP_SPRITE with flags bit0=1, pixel value 0 is transparent,
# and fb_put() in PACKED_4BPP writes (c & 0x0F). Therefore opaque BLACK pixels
# in 8bpp sprite sheets are encoded as 0x10 -> non-zero (drawn!) & 0x0F == 0!
C_BLACK_SPR = 0x10
C_KEEPER2   = 9
C_WHITE     = 11
C_BLUE      = 12
C_RED       = 13
C_YELLOW    = 14
C_SKIN      = 15

# 64-glyph 4x8 1bpp font (ASCII 32..95, MSB-first in high nibble of each byte)
FONT4X8 = [
    [0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00], # ' '
    [0x40,0x40,0x40,0x40,0x40,0x00,0x40,0x00], # '!'
    [0xA0,0xA0,0x00,0x00,0x00,0x00,0x00,0x00], # '"'
    [0xA0,0xF0,0xA0,0xA0,0xF0,0xA0,0x00,0x00], # '#'
    [0x40,0xF0,0xC0,0x60,0xF0,0x40,0x00,0x00], # '$'
    [0x90,0x20,0x40,0x40,0x80,0x90,0x00,0x00], # '%'
    [0x60,0x90,0x60,0xD0,0x90,0x70,0x00,0x00], # '&'
    [0x40,0x40,0x00,0x00,0x00,0x00,0x00,0x00], # '''
    [0x20,0x40,0x40,0x40,0x40,0x20,0x00,0x00], # '('
    [0x40,0x20,0x20,0x20,0x20,0x40,0x00,0x00], # ')'
    [0x00,0xA0,0x40,0xE0,0x40,0xA0,0x00,0x00], # '*'
    [0x00,0x40,0x40,0xE0,0x40,0x40,0x00,0x00], # '+'
    [0x00,0x00,0x00,0x00,0x00,0x40,0x40,0x80], # ','
    [0x00,0x00,0x00,0xE0,0x00,0x00,0x00,0x00], # '-'
    [0x00,0x00,0x00,0x00,0x00,0x40,0x40,0x00], # '.'
    [0x10,0x20,0x20,0x40,0x40,0x80,0x00,0x00], # '/'
    [0x60,0x90,0xB0,0xD0,0x90,0x60,0x00,0x00], # '0'
    [0x40,0xC0,0x40,0x40,0x40,0xE0,0x00,0x00], # '1'
    [0xE0,0x10,0x60,0x80,0x80,0xF0,0x00,0x00], # '2'
    [0xE0,0x10,0x60,0x10,0x10,0xE0,0x00,0x00], # '3'
    [0x90,0x90,0xF0,0x10,0x10,0x10,0x00,0x00], # '4'
    [0xF0,0x80,0xE0,0x10,0x10,0xE0,0x00,0x00], # '5'
    [0x70,0x80,0xE0,0x90,0x90,0x60,0x00,0x00], # '6'
    [0xF0,0x10,0x20,0x40,0x40,0x40,0x00,0x00], # '7'
    [0x60,0x90,0x60,0x90,0x90,0x60,0x00,0x00], # '8'
    [0x60,0x90,0x70,0x10,0x10,0xE0,0x00,0x00], # '9'
    [0x00,0x40,0x40,0x00,0x40,0x40,0x00,0x00], # ':'
    [0x00,0x40,0x00,0x00,0x40,0x40,0x80,0x00], # ';'
    [0x20,0x40,0x80,0x40,0x20,0x00,0x00,0x00], # '<'
    [0x00,0x00,0xE0,0x00,0xE0,0x00,0x00,0x00], # '='
    [0x80,0x40,0x20,0x40,0x80,0x00,0x00,0x00], # '>'
    [0x60,0x90,0x20,0x40,0x00,0x40,0x00,0x00], # '?'
    [0x60,0x90,0xB0,0xB0,0x80,0x70,0x00,0x00], # '@'
    [0x60,0x90,0x90,0xF0,0x90,0x90,0x00,0x00], # 'A'
    [0xE0,0x90,0xE0,0x90,0x90,0xE0,0x00,0x00], # 'B'
    [0x70,0x80,0x80,0x80,0x80,0x70,0x00,0x00], # 'C'
    [0xE0,0x90,0x90,0x90,0x90,0xE0,0x00,0x00], # 'D'
    [0xF0,0x80,0xE0,0x80,0x80,0xF0,0x00,0x00], # 'E'
    [0xF0,0x80,0xE0,0x80,0x80,0x80,0x00,0x00], # 'F'
    [0x70,0x80,0xB0,0x90,0x90,0x70,0x00,0x00], # 'G'
    [0x90,0x90,0xF0,0x90,0x90,0x90,0x00,0x00], # 'H'
    [0xE0,0x40,0x40,0x40,0x40,0xE0,0x00,0x00], # 'I'
    [0x10,0x10,0x10,0x90,0x90,0x60,0x00,0x00], # 'J'
    [0x90,0xA0,0xC0,0xA0,0x90,0x90,0x00,0x00], # 'K'
    [0x80,0x80,0x80,0x80,0x80,0xF0,0x00,0x00], # 'L'
    [0x90,0xF0,0xF0,0x90,0x90,0x90,0x00,0x00], # 'M'
    [0x90,0xD0,0xF0,0xB0,0x90,0x90,0x00,0x00], # 'N'
    [0x60,0x90,0x90,0x90,0x90,0x60,0x00,0x00], # 'O'
    [0xE0,0x90,0x90,0xE0,0x80,0x80,0x00,0x00], # 'P'
    [0x60,0x90,0x90,0xB0,0x60,0x10,0x00,0x00], # 'Q'
    [0xE0,0x90,0x90,0xE0,0xA0,0x90,0x00,0x00], # 'R'
    [0x70,0x80,0x60,0x10,0x10,0xE0,0x00,0x00], # 'S'
    [0xE0,0x40,0x40,0x40,0x40,0x40,0x00,0x00], # 'T'
    [0x90,0x90,0x90,0x90,0x90,0x60,0x00,0x00], # 'U'
    [0x90,0x90,0x90,0x90,0x60,0x60,0x00,0x00], # 'V'
    [0x90,0x90,0x90,0xF0,0xF0,0x90,0x00,0x00], # 'W'
    [0x90,0x90,0x60,0x60,0x90,0x90,0x00,0x00], # 'X'
    [0x90,0x90,0x60,0x40,0x40,0x40,0x00,0x00], # 'Y'
    [0xF0,0x10,0x20,0x40,0x80,0xF0,0x00,0x00], # 'Z'
    [0x60,0x40,0x40,0x40,0x40,0x60,0x00,0x00], # '['
    [0x80,0x40,0x40,0x20,0x20,0x10,0x00,0x00], # '\'
    [0x60,0x20,0x20,0x20,0x20,0x60,0x00,0x00], # ']'
    [0x40,0xA0,0x00,0x00,0x00,0x00,0x00,0x00], # '^'
    [0x00,0x00,0x00,0x00,0x00,0x00,0xF0,0x00], # '_'
]


def _arr(path: Path, name: str, signed: bool = False):
    src = path.read_text()
    m = re.search(r"\b" + re.escape(name) + r"\b[^=]*=\s*\{(.*?)\};", src, re.S)
    if not m:
        raise ValueError(f"{path}: missing {name}")
    vals = [int(t, 0) for t in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", m.group(1))]
    return vals if signed else [v & 0xFFFF for v in vals]


def parse_team_file(path: Path):
    data = path.read_bytes()
    if len(data) < 2:
        raise ValueError(f"{path}: too short")
    count = int.from_bytes(data[:2], "big")
    need = 2 + count * TEAM
    if len(data) < need:
        raise ValueError(f"{path}: truncated ({len(data)} < {need})")
    return [data[2 + i * TEAM : 2 + (i + 1) * TEAM] for i in range(count)]


def demo_record(country, ordinal, name, tactic, skills, goalie):
    r = bytearray(TEAM)
    r[0] = country
    r[1] = ordinal
    r[4] = 1
    nb = name.encode("latin1")[:16]
    r[5 : 5 + len(nb)] = nb
    r[5 + len(nb)] = 0
    r[24] = tactic
    r[26:31] = bytes([0, 5, 0, 2, 0])
    r[31:36] = bytes([0, 4, 0, 2, 0])
    r[60:76] = bytes(range(16))
    pos = [0x00,0x20,0x40,0x60,0x60,0x80,0xA0,0xC0,0xC0,0xE0,0xE0,0x60,0xC0,0xE0,0xE0,0xC0]
    for i in range(16):
        p = HEADER + i * PLAYER
        r[p + 2] = i + 1
        r[p + 26] = pos[i]
        pn = f"{name.split()[0]} {i + 1}".encode("latin1")[:22]
        r[p + 3 : p + 3 + len(pn)] = pn
        r[p + 28 : p + 32] = bytes(skills[i])
        r[p + 32] = (goalie - 1) * 7 if i == 0 else 5
    return bytes(r)


def demo_records():
    a = [
        [0x05,0x12,0x34,0x41],[0x04,0x25,0x64,0x52],[0x04,0x26,0x74,0x42],[0x05,0x36,0x64,0x43],
        [0x04,0x25,0x64,0x52],[0x06,0x44,0x46,0x64],[0x06,0x55,0x56,0x55],[0x07,0x44,0x47,0x65],
        [0x06,0x54,0x46,0x66],[0x05,0x77,0x37,0x77],[0x06,0x76,0x37,0x67],[0x04,0x26,0x64,0x52],
        [0x06,0x44,0x46,0x54],[0x06,0x53,0x36,0x75],[0x05,0x76,0x26,0x67],[0x05,0x45,0x55,0x54],
    ]
    b = [
        [0x05,0x12,0x34,0x41],[0x05,0x26,0x74,0x42],[0x04,0x35,0x65,0x53],[0x04,0x26,0x64,0x52],
        [0x05,0x25,0x55,0x42],[0x06,0x54,0x56,0x65],[0x07,0x45,0x47,0x64],[0x05,0x65,0x46,0x76],
        [0x06,0x54,0x56,0x56],[0x05,0x76,0x37,0x77],[0x06,0x67,0x37,0x66],[0x05,0x26,0x65,0x52],
        [0x06,0x54,0x56,0x65],[0x05,0x44,0x37,0x75],[0x06,0x77,0x26,0x67],[0x05,0x55,0x55,0x55],
    ]
    c = [
        [0x06,0x12,0x35,0x42],[0x05,0x26,0x75,0x53],[0x05,0x36,0x75,0x53],[0x05,0x36,0x65,0x44],
        [0x05,0x26,0x65,0x53],[0x07,0x55,0x56,0x65],[0x07,0x55,0x57,0x66],[0x06,0x55,0x57,0x76],
        [0x06,0x65,0x46,0x67],[0x06,0x77,0x37,0x77],[0x06,0x77,0x37,0x76],[0x05,0x26,0x65,0x53],
        [0x06,0x55,0x56,0x65],[0x06,0x54,0x46,0x75],[0x06,0x76,0x26,0x67],[0x05,0x55,0x55,0x55],
    ]
    d = [
        [0x05,0x12,0x34,0x41],[0x05,0x36,0x75,0x52],[0x05,0x36,0x75,0x52],[0x04,0x26,0x64,0x43],
        [0x05,0x25,0x65,0x52],[0x06,0x55,0x56,0x64],[0x06,0x65,0x47,0x65],[0x06,0x65,0x56,0x66],
        [0x07,0x66,0x46,0x76],[0x06,0x76,0x37,0x77],[0x05,0x77,0x36,0x76],[0x05,0x26,0x64,0x52],
        [0x06,0x54,0x56,0x64],[0x06,0x54,0x36,0x75],[0x06,0x76,0x26,0x67],[0x05,0x55,0x55,0x55],
    ]
    return [
        demo_record(0, 0, "BLUE UNITED",   0, a, 6),  # 4-4-2
        demo_record(1, 0, "RED CITY",      4, b, 5),  # 3-5-2
        demo_record(2, 0, "SENSIBLE ALLS", 5, c, 7),  # 4-3-3
        demo_record(3, 0, "AMIGA ROVERS",  3, d, 6),  # 5-3-2
    ]


def build_tactic_bank(root: Path) -> bytes:
    src = (root / "tactics_assets.c").read_text()
    vals = [int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", src)]
    if len(vals) < 4200:
        raise ValueError("tactics_assets.c missing 4200 tactic bytes")
    vals = vals[:4200]
    out = bytearray()
    for t in range(12):
        base = t * 350
        for q in range(35):
            for role in range(10):
                out.append(vals[base + role * 35 + q])
    return bytes(out)


def build_coproc_pitch(root: Path):
    """Build 42x55 pitch map + deduplicated 6x6 8bpp tileset using crisp 12-px
    horizontal mowed grass stripes while keeping every pitch line, circle,
    penalty box, dugout, ad board, and stadium stand 100% intact.
    """
    mp = _arr(root / "pitch_assets.c", "swosPitchMap")
    tl = _arr(root / "pitch_assets.c", "swosPitchTiles")
    assert len(mp) == 42 * 55
    assert len(tl) == 215 * 18

    raw_tiles = []
    for i in range(215):
        t = []
        for y in range(6):
            for x in range(6):
                b = tl[i * 18 + y * 3 + (x >> 1)]
                t.append((b & 15) if (x & 1) else (b >> 4))
        raw_tiles.append(t)

    W, H = 252, 330
    img = [[0] * W for _ in range(H)]
    for my in range(55):
        for mx in range(42):
            t = raw_tiles[mp[my * 42 + mx]]
            for ty in range(6):
                wy = my * 6 + ty
                stripe_col = 1 if ((wy // 12) % 2 == 0) else 2
                for tx in range(6):
                    wx = mx * 6 + tx
                    c = t[ty * 6 + tx]
                    if c in (1, 2):
                        c = stripe_col
                    img[wy][wx] = c

    uniq = {}
    tiles_out = bytearray()
    map_out = bytearray()
    for my in range(55):
        for mx in range(42):
            t = tuple(img[my * 6 + ty][mx * 6 + tx] for ty in range(6) for tx in range(6))
            tid = uniq.get(t)
            if tid is None:
                tid = len(uniq)
                uniq[t] = tid
                tiles_out.extend(t)
            map_out.append(tid)

    tile_count = len(uniq)
    assert tile_count <= 255, f"pitch tiles {tile_count} > 255"
    return bytes(map_out), bytes(tiles_out), tile_count


def map_symbol(sym: int, is_gk: bool, away: bool) -> int:
    if sym == 0:
        return 0  # Transparent
    if sym in (1, 3):
        return C_BLACK_SPR  # Drawn as color 0 (black), non-zero so not skipped!
    if sym == 2:
        return C_SKIN
    if sym == 4:
        if is_gk:
            return C_KEEPER2 if away else C_YELLOW
        return C_RED if away else C_BLUE
    if sym == 5:
        if is_gk:
            return C_BLACK_SPR
        return C_BLACK_SPR if away else C_WHITE
    if sym == 6:
        return C_RED if away else C_WHITE
    if sym == 7:
        return C_WHITE
    return C_BLACK_SPR


def build_sprite_sheets(root: Path, fn: str, pref: str, count: int, used_indices, is_gk: bool):
    """Build tight-trimmed, X-flip-deduplicated 8bpp sprite sheets (home & away)
    and per-frame metadata table (offset, w, h, cx, cy, flip).
    """
    path = root / fn
    data = _arr(path, pref + "SpriteData")
    offs = _arr(path, pref + "FrameOffset")
    ws = _arr(path, pref + "FrameWidth")
    hs = _arr(path, pref + "FrameHeight")
    bprs = _arr(path, pref + "FrameBpr")
    cxs = _arr(path, pref + "FrameCenterX", signed=True)
    cys = _arr(path, pref + "FrameCenterY", signed=True)

    used_set = set(used_indices)
    sheet_home = bytearray()
    sheet_away = bytearray()
    uniq = {}  # tuple(rows) -> (offset, w, h)
    meta = []  # length == count

    for i in range(count):
        if i not in used_set:
            meta.append((0, 0, 0, 0, 0, 0))
            continue
        w, h, bpr, off = ws[i], hs[i], bprs[i], offs[i]
        cx, cy = cxs[i], cys[i]
        grid = [
            [((data[off + y * bpr + (x >> 1)] & 15) if (x & 1) else (data[off + y * bpr + (x >> 1)] >> 4))
             for x in range(w)]
            for y in range(h)
        ]
        xs = [x for y in range(h) for x in range(w) if grid[y][x] != 0]
        ys = [y for y in range(h) for x in range(w) if grid[y][x] != 0]
        if not xs:
            meta.append((0, 0, 0, 0, 0, 0))
            continue
        x0, x1 = min(xs), max(xs) + 1
        y0, y1 = min(ys), max(ys) + 1
        tw, th = x1 - x0, y1 - y0
        tcx, tcy = cx - x0, cy - y0
        sub = tuple(tuple(grid[y][x0:x1]) for y in range(y0, y1))
        fsub = tuple(tuple(reversed(r)) for r in sub)

        if sub in uniq:
            so, sw, sh = uniq[sub]
            meta.append((so, sw, sh, tcx, tcy, 0))
        elif fsub in uniq:
            so, sw, sh = uniq[fsub]
            meta.append((so, sw, sh, tcx, tcy, 1))
        else:
            so = len(sheet_home)
            uniq[sub] = (so, tw, th)
            for row in sub:
                for sym in row:
                    sheet_home.append(map_symbol(sym, is_gk, False))
                    sheet_away.append(map_symbol(sym, is_gk, True))
            meta.append((so, tw, th, tcx, tcy, 0))

    assert len(sheet_home) == len(sheet_away)
    return bytes(sheet_home), bytes(sheet_away), meta


def build_canonical_sprites_4bpp(root: Path, fn: str, pref: str, count: int, used_indices, nib_buf: bytearray):
    """Append tight-trimmed, X-flip-deduplicated 4bpp canonical symbol sprites
    into nib_buf (2 pixels per byte, high nibble first) and return per-frame
    metadata (byte_off, w, h, cx, cy, flip).
    """
    path = root / fn
    data = _arr(path, pref + "SpriteData")
    offs = _arr(path, pref + "FrameOffset")
    ws = _arr(path, pref + "FrameWidth")
    hs = _arr(path, pref + "FrameHeight")
    bprs = _arr(path, pref + "FrameBpr")
    cxs = _arr(path, pref + "FrameCenterX", signed=True)
    cys = _arr(path, pref + "FrameCenterY", signed=True)

    used_set = set(used_indices)
    uniq = {}
    meta = []

    for i in range(count):
        if i not in used_set:
            meta.append((0, 0, 0, 0, 0, 0))
            continue
        w, h, bpr, off = ws[i], hs[i], bprs[i], offs[i]
        cx, cy = cxs[i], cys[i]
        grid = [
            [((data[off + y * bpr + (x >> 1)] & 15) if (x & 1) else (data[off + y * bpr + (x >> 1)] >> 4))
             for x in range(w)]
            for y in range(h)
        ]
        xs = [x for y in range(h) for x in range(w) if grid[y][x] != 0]
        ys = [y for y in range(h) for x in range(w) if grid[y][x] != 0]
        if not xs:
            meta.append((0, 0, 0, 0, 0, 0))
            continue
        x0, x1 = min(xs), max(xs) + 1
        y0, y1 = min(ys), max(ys) + 1
        tw, th = x1 - x0, y1 - y0
        tcx, tcy = cx - x0, cy - y0
        sub = tuple(tuple(grid[y][x0:x1] & 7 for y in range(y0, y1)) if False else tuple(grid[y][x0:x1]) for y in range(y0, y1))
        fsub = tuple(tuple(reversed(r)) for r in sub)

        if sub in uniq:
            so, sw, sh = uniq[sub]
            meta.append((so, sw, sh, tcx, tcy, 0))
        elif fsub in uniq:
            so, sw, sh = uniq[fsub]
            meta.append((so, sw, sh, tcx, tcy, 1))
        else:
            so = len(nib_buf)
            uniq[sub] = (so, tw, th)
            flat = [sym & 7 for row in sub for sym in row]
            for k in range(0, len(flat), 2):
                hi = flat[k]
                lo = flat[k + 1] if (k + 1) < len(flat) else 0
                nib_buf.append((hi << 3) | lo)
            meta.append((so, tw, th, tcx, tcy, 0))

    return meta


def write_packed_vm_meta(out_path: Path, p_meta, g_meta, nib_buf: bytes):
    """Emit compact 4-byte-per-frame packed metadata, deduplicated 4-kit 16-bit
    pair LUT (merging symbol 3 -> 1), and remapped 1-byte-per-2-pixel sprites."""
    def pack_entry(off, w, h, cx, cy, fl):
        dx = w - 2 * cx
        dy = h - 2 * cy
        n4 = (w * h + 7) >> 3
        assert 0 <= off < 2048 and 0 <= n4 < 8 and 0 <= w < 16 and 0 <= h < 16
        assert -7 <= dx <= 8 and -7 <= dy <= 8 and fl in (0, 1), (w, h, cx, cy, dx, dy)
        return (
            (off & 0x7FF)
            | ((n4 & 7) << 11)
            | ((fl & 1) << 15)
            | ((w & 15) << 16)
            | ((h & 15) << 20)
            | (((dx + 7) & 15) << 24)
            | (((dy + 7) & 15) << 28)
        )

    kit_pals = [
        [0, 0x10, 15, 0x10, 12, 11, 11, 11],
        [0, 0x10, 15, 0x10, 13, 0x10, 13, 11],
        [0, 0x10, 15, 0x10, 14, 0x10, 11, 11],
        [0, 0x10, 15, 0x10,  9, 0x10, 13, 11],
    ]

    # Deduplicate (hi, lo) pixel pairs after merging symbol 3 -> 1 (identical in all 4 kits)
    pair_to_id = {}
    pairs = []
    remapped = bytearray()
    for b in nib_buf:
        hi = b >> 3
        lo = b & 7
        if hi == 3:
            hi = 1
        if lo == 3:
            lo = 1
        key = (hi, lo)
        pid = pair_to_id.get(key)
        if pid is None:
            pid = len(pairs)
            pair_to_id[key] = pid
            pairs.append(key)
        remapped.append(pid * 2)
    n_pairs = len(pairs)
    assert n_pairs <= 64

    lines = [
        "/* Auto-generated by tools/gen_swos_coproc_pack.py — DO NOT EDIT */",
        "#ifndef SWOS_SPR_PACKED_H",
        "#define SWOS_SPR_PACKED_H",
        "",
        f"static const unsigned short swosKitLut[4][{n_pairs}] = {{",
    ]
    for pal in kit_pals:
        entries = [f"0x{(pal[hi] | (pal[lo] << 8)):04X}u" for hi, lo in pairs]
        lines.append("    {")
        for i in range(0, n_pairs, 8):
            lines.append("        " + ", ".join(entries[i : i + 8]) + ",")
        lines.append("    },")
    lines.append("};")
    lines.append("")
    all_meta = list(p_meta) + list(g_meta)
    lines.append(f"static const unsigned int swosMeta[{len(all_meta)}] = {{")
    for i in range(0, len(all_meta), 6):
        chunk = [f"0x{pack_entry(*e):08X}u" for e in all_meta[i : i + 6]]
        lines.append("    " + ", ".join(chunk) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"static const unsigned char swosSprNibbles[{len(remapped)}] = {{")
    for i in range(0, len(remapped), 16):
        chunk = [f"0x{b:02X}" for b in remapped[i : i + 16]]
        lines.append("    " + ",".join(chunk) + ",")
    lines.append("};")
    lines.append("#endif /* SWOS_SPR_PACKED_H */")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n")


def compile_swos_vm(root: Path):
    vm_src = root / "coproc/vm/swos_vm.c"
    out_base = root / "coproc/swos_vm_syms"
    cmd = [
        sys.executable,
        str(VMCC_PY),
        str(vm_src),
        "-I", str(root / "coproc"),
        "-I", str(root / "coproc/vm"),
        "--stack", "256",
        "--prefix", "SWOSVM",
        "-o", str(out_base),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"vmcc failed:\n{res.stdout}\n{res.stderr}")
    code_bin = Path(str(out_base) + ".code.bin").read_bytes()
    data_bin = Path(str(out_base) + ".data.bin").read_bytes()
    return code_bin, data_bin


def bundle_uzfiles1(uze_path: Path, dat_bytes: bytes):
    raw = bytearray(uze_path.read_bytes())
    assert len(raw) >= 512 and raw[:6] == b"UZEBOX", "invalid .uze header"
    prog = raw[512:61952]
    if len(prog) < 61440:
        prog = prog + b"\xff" * (61440 - len(prog))
    hdr = bytearray(raw[:512])
    fname = b"SWOSCP.DAT\x00\x00"
    trailer = struct.pack("<8sHH12sI", b"UZFILES1", 1, 0, fname, len(dat_bytes)) + dat_bytes
    struct.pack_into("<I", hdr, 405, len(trailer))
    hdr[0x199] = 2  # 2 SPI RAM banks (128 KiB)
    final = bytes(hdr) + bytes(prog) + trailer
    uze_path.write_bytes(final)
    print(f"Bundled UZFILES1 into {uze_path}: {len(final)} B total (trailer={len(trailer)} B)")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent)
    ap.add_argument("--out-dat", type=Path, default=None)
    ap.add_argument("--bundle-uze", type=Path, default=None)
    ap.add_argument("--teams", nargs="*", default=[], help="Optional SWOS TEAM.xxx files")
    args = ap.parse_args()

    root = args.root.resolve()
    out_dat = args.out_dat or (root / "default/SWOSCP.DAT")

    if args.teams:
        paths = []
        for item in args.teams:
            g = glob.glob(item)
            paths.extend(g if g else [item])
        records = []
        for p in sorted(dict.fromkeys(paths)):
            records.extend(parse_team_file(Path(p)))
    else:
        records = demo_records()

    assert 2 <= len(records) <= 5000

    directory = bytearray()
    for rec in records:
        name = rec[5:22]
        assert len(name) == 17
        directory += name + bytes([rec[24] if rec[24] < 12 else 0])

    tactics = build_tactic_bank(root)

    nib_buf = bytearray()
    p_meta = build_canonical_sprites_4bpp(
        root, "player_sprites.c", "swosPlayer", 92, range(92), nib_buf
    )
    used_gk = sorted(set(range(24)) | set(range(28, 33)) | set(range(42, 47)) | set(range(54, 58)))
    g_meta = build_canonical_sprites_4bpp(
        root, "goalkeeper_sprites.c", "swosGoalkeeper", 58, used_gk, nib_buf
    )
    font_bytes = bytes(b for g in FONT4X8 for b in g)
    assert len(font_bytes) == 512

    nib_buf.extend(b"\x00" * 8)
    write_packed_vm_meta(root / "coproc/vm/swos_spr_packed.h", p_meta, g_meta, bytes(nib_buf))
    vm_code, vm_data = compile_swos_vm(root)

    arena_total = len(font_bytes) + len(vm_code) + len(vm_data)
    print(
        f"VM compiled: code={len(vm_code)} B, data={len(vm_data)} B (incl. {len(nib_buf)} B 4bpp sprites) | "
        f"font={len(font_bytes)} B | total arena={arena_total} B (online limit 12288 B, standalone 16384 B)"
    )
    assert arena_total <= 12288, f"Online arena overflow: {arena_total} > 12288!"

    # Assemble SWOSCP.DAT (v2: SWOSCP02 — 3 arena slots: font, vm_code, vm_data)
    hdr_size = 48
    pos = hdr_size
    def alloc(blob: bytes):
        nonlocal pos
        ofs = pos
        pos = (pos + len(blob) + 15) & ~15
        return ofs

    dir_ofs = alloc(bytes(directory))
    rec_blob = b"".join(records)
    rec_ofs = alloc(rec_blob)
    tac_ofs = alloc(tactics)
    fnt_ofs = alloc(font_bytes)
    vmc_ofs = alloc(vm_code)
    vmd_ofs = alloc(vm_data)

    out = bytearray(pos)
    struct.pack_into(
        "<8sHHIIIIIIIII",
        out, 0,
        b"SWOSCP02",
        len(records),
        0,
        dir_ofs,
        rec_ofs,
        tac_ofs,
        fnt_ofs,
        len(font_bytes),
        vmc_ofs,
        len(vm_code),
        vmd_ofs,
        len(vm_data),
    )
    out[dir_ofs : dir_ofs + len(directory)] = directory
    out[rec_ofs : rec_ofs + len(rec_blob)] = rec_blob
    out[tac_ofs : tac_ofs + len(tactics)] = tactics
    out[fnt_ofs : fnt_ofs + len(font_bytes)] = font_bytes
    out[vmc_ofs : vmc_ofs + len(vm_code)] = vm_code
    out[vmd_ofs : vmd_ofs + len(vm_data)] = vm_data

    out_dat.write_bytes(out)
    print(
        f"Wrote {out_dat.name}: {len(out)} B | teams={len(records)} | "
        f"VM={len(vm_code)}+{len(vm_data)} B | "
        f"ESP online arena={arena_total}/12288 B ({12288 - arena_total} B free)"
    )

    if args.bundle_uze is not None:
        bundle_uzfiles1(args.bundle_uze, bytes(out))


if __name__ == "__main__":
    main()
