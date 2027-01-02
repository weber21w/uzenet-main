#!/usr/bin/env python3
"""
extract_sor3_assets.py - Authentic Asset Extractor & Packrom Archive Builder
for UzeSoR3 (Streets of Rage 3 Uzebox Port: 128 KiB SPI RAM + UzeNet Coprocessor).

Directly extracts and converts from `Streets of Rage 3 (USA).md`:
  - Raw 68K DMA metasprites for Axel, Blaze, Skate, Dr. Zan, and Stage 1 Boss Shiva
  - Nemesis-compressed metasprites for Stage 1 enemies: Galsia, Donovan, Signal
  - Authentic HUD portraits (16x16), weapons, breakable props, pickups, hit sparks
  - Nemesis-compressed Stage 1 Burning Warehouse & Docks tiles + multi-layer maps
  - Authentic Ancient Z80 DPCM combat SFX & percussion samples (bit-exact decoder)
  - 4-song Genesis industrial-techno UZM1 soundtrack (Title/Select, Stage 1, Boss, Clear)

Outputs:
  - build/SOR3DATA.BIN   (Packrom dependency= archive cached in ESP8266 FLASH_SLOT)
  - src/sor3_pack_meta.h (Tiny C metadata header: flash offsets, sizes, CRC32, palettes)
  - out/preview_*.png    (Visual verification sheets of every extracted sprite & tile)
"""
import argparse
import math
import os
import struct
import zlib
from PIL import Image, ImageDraw

DEFAULT_ROM = os.environ.get("SOR3_ROM_PATH", "Streets of Rage 3 (USA).md")
ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD_DIR = os.path.join(ROOT_DIR, "build")
SRC_DIR = os.path.join(ROOT_DIR, "src")
OUT_DIR = os.path.join(ROOT_DIR, "out")


def rgb332(r3, g3, b2):
    """Uzebox BBGGGRRR byte."""
    return ((b2 & 3) << 6) | ((g3 & 7) << 3) | (r3 & 7)


def rgb332_to_rgb888(c):
    r = ((c >> 0) & 7) * 255 // 7
    g = ((c >> 3) & 7) * 255 // 7
    b = ((c >> 6) & 3) * 255 // 3
    return (r, g, b)


# Unified 16-color SoR3 Gameplay Palette (index 0 = sky/transparent key)
# 4 stage-section variations keep character indices 1..15 stable while shifting sky/ambience!
PAL_GAME_WAREHOUSE = [
    rgb332(1, 0, 0),  # 0:  Deep smoky ember background / transparent key
    rgb332(0, 0, 0),  # 1:  Pure Black (crisp outlines, shadows, shades)
    rgb332(7, 7, 3),  # 2:  Crisp White (highlights, HUD text, Zan hair, shoes)
    rgb332(7, 5, 2),  # 3:  Light Skin / Peach highlight
    rgb332(6, 3, 1),  # 4:  Mid Skin / Warm Tan / Wood Crate
    rgb332(3, 1, 0),  # 5:  Dark Brown / Hair / Boots / Crate shadow
    rgb332(7, 1, 0),  # 6:  Crimson Red (Blaze dress, Axel gloves, Zan armor, fire)
    rgb332(4, 0, 0),  # 7:  Deep Maroon / Brick / Fire shadow
    rgb332(7, 7, 0),  # 8:  Bright Gold / Yellow (Axel shirt, Signal jacket, OK bar)
    rgb332(7, 4, 0),  # 9:  Fiery Orange (Skate jersey, flames, roast chicken)
    rgb332(1, 6, 1),  # 10: Vibrant Green (Skate cap/skates, HP bar, apple)
    rgb332(1, 3, 3),  # 11: Cobalt Denim Blue (jeans, Shiva gi light, docks water)
    rgb332(1, 1, 2),  # 12: Deep Navy / Indigo (Shiva gi dark, dark steel)
    rgb332(3, 6, 3),  # 13: Electric Cyan (Zan lightning, blade glint, neon)
    rgb332(4, 4, 2),  # 14: Mid Steel Grey (asphalt, Zan legs, girders, pipe)
    rgb332(2, 2, 1),  # 15: Dark Concrete Slate (road shadow, beams)
]

PAL_GAME_DOCKS = list(PAL_GAME_WAREHOUSE)
PAL_GAME_DOCKS[0] = rgb332(0, 0, 1)  # Midnight harbor sky!

PAL_GAME_BOSS = list(PAL_GAME_WAREHOUSE)
PAL_GAME_BOSS[0] = rgb332(2, 0, 0)   # Intense burning inferno glow for Boss Shiva!

PAL_TITLE_SELECT = list(PAL_GAME_WAREHOUSE)
PAL_TITLE_SELECT[0] = rgb332(0, 0, 1)  # Deep midnight city backdrop

ALL_PALETTES = [
    PAL_TITLE_SELECT,
    PAL_GAME_WAREHOUSE,
    PAL_GAME_DOCKS,
    PAL_GAME_BOSS,
]

PAL_RGB = [rgb332_to_rgb888(c) for c in PAL_GAME_WAREHOUSE]


def nearest_pal_idx(r, g, b):
    """Perceptually weighted nearest match into indices 1..15 (never 0!)."""
    best_i = 1
    best_d = 1 << 30
    for i in range(1, 16):
        pr, pg, pb = PAL_RGB[i]
        dr = r - pr
        dg = g - pg
        db = b - pb
        # Weighted Euclidean (redmean-like perceptual metric)
        rm = (r + pr) >> 1
        d2 = (((512 + rm) * dr * dr) >> 8) + 4 * dg * dg + (((767 - rm) * db * db) >> 8)
        if d2 < best_d:
            best_d = d2
            best_i = i
    return best_i


# =========================================================================
# Sega Genesis ROM Decoders (Nemesis + SoR3 68K Metasprite + Ancient DPCM)
# =========================================================================
def md_pal_rgb(rom, off):
    pal = []
    for i in range(16):
        w = struct.unpack_from(">H", rom, off + i * 2)[0]
        r = ((w >> 1) & 7) * 255 // 7
        g = ((w >> 5) & 7) * 255 // 7
        b = ((w >> 9) & 7) * 255 // 7
        pal.append((r, g, b))
    return pal


def nemesis_decompress(data, offset):
    pos = offset
    hdr = struct.unpack_from(">H", data, pos)[0]
    pos += 2
    xor_mode = (hdr & 0x8000) != 0
    num_tiles = hdr & 0x7FFF
    code_table = [None] * 256
    pal_idx = 0
    while pos < len(data):
        b = data[pos]
        pos += 1
        if b == 0xFF:
            break
        if b & 0x80:
            pal_idx = b & 0x0F
            b = data[pos]
            pos += 1
            if b == 0xFF:
                break
        rep = ((b >> 4) & 7) + 1
        clen = b & 0x0F
        code = data[pos]
        pos += 1
        shift = 8 - clen
        base = code << shift
        for k in range(1 << shift):
            code_table[base + k] = (clen, rep, pal_idx)
    bitbuf = 0
    bitcnt = 0

    def fill_bits(n):
        nonlocal pos, bitbuf, bitcnt
        while bitcnt < n:
            byte = data[pos] if pos < len(data) else 0
            pos += 1
            bitbuf = (bitbuf << 8) | byte
            bitcnt += 8

    def peek_bits(n):
        fill_bits(n)
        return (bitbuf >> (bitcnt - n)) & ((1 << n) - 1)

    def drop_bits(n):
        nonlocal bitcnt
        bitcnt -= n

    out = bytearray()
    total_nybbles = num_tiles * 64
    prev_row = 0
    row_val = 0
    row_nybs = 0
    nyb_done = 0
    while nyb_done < total_nybbles:
        top = peek_bits(8)
        if (top & 0xFC) == 0xFC:
            drop_bits(6)
            rep = peek_bits(3) + 1
            drop_bits(3)
            val = peek_bits(4)
            drop_bits(4)
        else:
            clen, rep, val = code_table[top]
            drop_bits(clen)
        for _ in range(rep):
            if nyb_done >= total_nybbles:
                break
            row_val = ((row_val << 4) | val) & 0xFFFFFFFF
            row_nybs += 1
            nyb_done += 1
            if row_nybs == 8:
                emit = (row_val ^ prev_row) if xor_mode else row_val
                if xor_mode:
                    prev_row = emit
                out.extend(struct.pack(">I", emit))
                row_val = 0
                row_nybs = 0
    return bytes(out)


def decode_metasprite(rom, map_addr, tile_buf, tile_base=0):
    """Decode a Streets of Rage 3 68K metasprite onto a 128x128 indexed canvas (origin 64, 112)."""
    dbra_cnt = struct.unpack_from(">H", rom, map_addr)[0]
    num_pieces = dbra_cnt + 1
    pieces = []
    pos = map_addr + 6
    for _ in range(num_pieces):
        dy = struct.unpack_from(">b", rom, pos)[0]
        sz = rom[pos + 1]
        attr = struct.unpack_from(">H", rom, pos + 2)[0]
        dx = struct.unpack_from(">b", rom, pos + 4)[0]
        w_t = ((sz >> 2) & 3) + 1
        h_t = (sz & 3) + 1
        tidx = attr & 0x7FF
        hflip = (attr >> 11) & 1
        vflip = (attr >> 12) & 1
        pieces.append((dx, dy, w_t, h_t, tidx, hflip, vflip))
        pos += 5
    W, H = 128, 128
    ox, oy = 64, 112
    buf = bytearray(W * H)
    for dx, dy, w_t, h_t, tidx, hflip, vflip in reversed(pieces):
        for tx in range(w_t):
            for ty in range(h_t):
                t = tidx + tx * h_t + ty
                toff = tile_base + t * 32
                if toff + 32 > len(tile_buf):
                    continue
                for py in range(8):
                    for px4 in range(4):
                        b = tile_buf[toff + py * 4 + px4]
                        for nib, sx in ((b >> 4, px4 * 2), (b & 15, px4 * 2 + 1)):
                            if nib == 0:
                                continue
                            lx = tx * 8 + sx
                            ly = ty * 8 + py
                            if hflip:
                                lx = w_t * 8 - 1 - lx
                            if vflip:
                                ly = h_t * 8 - 1 - ly
                            fx = ox + dx + lx
                            fy = oy + dy + ly
                            if 0 <= fx < W and 0 <= fy < H:
                                buf[fy * W + fx] = nib
    return buf, W, H


def collect_dma_frames(rom, base, scan_len):
    seen = set()
    frames = []
    pos = base
    end = min(len(rom) - 14, base + scan_len)
    while pos < end:
        if rom[pos + 8] == 0x95 and rom[pos + 10] == 0x96 and rom[pos + 12] == 0x97:
            dur = struct.unpack_from(">H", rom, pos)[0]
            mptr = struct.unpack_from(">I", rom, pos + 2)[0]
            if 0x114000 <= mptr < 0x135000 and dur < 0x0200:
                taddr = (((rom[pos + 13] & 0x7F) << 16) | (rom[pos + 11] << 8) | rom[pos + 9]) * 2
                if 0x040000 <= taddr < 0x200000 and (mptr, taddr) not in seen:
                    seen.add((mptr, taddr))
                    frames.append((mptr, taddr))
                    pos += 14
                    continue
        pos += 2
    return frames


def collect_nem_frames(rom, s_start, s_end, m_lo, m_hi):
    seen = set()
    maps = []
    for p in range(s_start, s_end, 2):
        mp = struct.unpack_from(">I", rom, p)[0]
        if m_lo <= mp < m_hi and (mp & 1) == 0 and mp not in seen:
            seen.add(mp)
            maps.append(mp)
    maps.sort()
    return maps


def scale_quantize_sprite(buf, W, H, gen_pal, dst_w=28, dst_h=34, flip_right=True, force_remap=None):
    """
    Downscale a 128x128 Genesis sprite (origin 64, 112) to dst_w x dst_h packed-4bpp.
    - Maps each Genesis palette index -> our unified 16-color RGB332 palette.
    - Preserves crisp silhouette, outlines, and vibrant colors via area-weighted mode sampling.
    - Anchors feet at bottom (y = dst_h - 1) and center at x = dst_w // 2.
    """
    # Build 16-entry palette remap table
    remap = [0] * 16
    for i in range(1, 16):
        if force_remap and i in force_remap:
            remap[i] = force_remap[i]
        else:
            r, g, b = gen_pal[i]
            remap[i] = nearest_pal_idx(r, g, b)

    # Bounding box of non-zero pixels
    min_x, max_x, min_y, max_y = W, -1, H, -1
    for y in range(H):
        row = y * W
        for x in range(W):
            if buf[row + x]:
                if x < min_x: min_x = x
                if x > max_x: max_x = x
                if y < min_y: min_y = y
                if y > max_y: max_y = y
    if max_x < min_x:
        return bytearray(dst_w * dst_h)

    # Consistent scale factor (~0.42x): 66px Genesis tall -> ~28px, max 76px -> 32px
    scale = 2.28  # src pixels per dst pixel
    # Center horizontally around origin x=64 (clamped if wide attack sticks out)
    src_w_span = max_x - min_x + 1
    src_h_span = max_y - min_y + 1
    # If wide attack (like kick or knockdown) exceeds dst_w*scale, fit slightly tighter
    eff_scale_x = max(scale, src_w_span / float(dst_w - 2))
    eff_scale_y = max(scale, src_h_span / float(dst_h - 1))
    eff_scale = max(eff_scale_x, eff_scale_y)

    # Foot anchor: align max_y to dst_h - 1 (unless airborne/lying? max_y to bottom works great for ground!)
    cx_src = (min_x + max_x) * 0.5
    # Bias slightly toward origin (64) so standing frames stay rock-steady
    if src_w_span < 52:
        cx_src = 0.65 * 64.0 + 0.35 * cx_src

    out = bytearray(dst_w * dst_h)
    for dy in range(dst_h):
        sy0 = max_y + 1.0 - (dst_h - dy) * eff_scale
        sy1 = sy0 + eff_scale
        iy0 = max(0, int(math.floor(sy0)))
        iy1 = min(H - 1, int(math.floor(sy1)))
        for dx in range(dst_w):
            # Flip horizontally if original faces left so our default sprite faces RIGHT!
            ddx = (dst_w - 1 - dx) if flip_right else dx
            sx0 = cx_src + (ddx - dst_w * 0.5) * eff_scale
            sx1 = sx0 + eff_scale
            ix0 = max(0, int(math.floor(sx0)))
            ix1 = min(W - 1, int(math.floor(sx1)))
            # Sample coverage & dominant color (favoring non-black interior if >=50% covered, else outline!)
            votes = {}
            total = 0
            solid = 0
            for sy in range(iy0, iy1 + 1):
                row = sy * W
                for sx in range(ix0, ix1 + 1):
                    total += 1
                    c = buf[row + sx]
                    if c:
                        solid += 1
                        mc = remap[c]
                        # Weight bright/saturated body colors slightly over pure black outline when mixed
                        w = 2 if mc != 1 else 1
                        votes[mc] = votes.get(mc, 0) + w
            if solid * 10 >= total * 4 and votes:  # >= 40% opaque coverage
                # Pick highest weighted color
                best_c = max(votes.items(), key=lambda kv: kv[1])[0]
                out[dy * dst_w + dx] = best_c
    return out


def pack_4bpp(pixels, w, h):
    assert w % 2 == 0
    out = bytearray((w // 2) * h)
    k = 0
    for y in range(h):
        row = y * w
        for x in range(0, w, 2):
            out[k] = ((pixels[row + x] & 0xF) << 4) | (pixels[row + x + 1] & 0xF)
            k += 1
    return bytes(out)


def extract_portrait_16x16(buf, W, H, gen_pal, force_remap=None):
    """Crop the head & shoulders of a character's idle frame into a crisp 16x16 HUD portrait!"""
    remap = [0] * 16
    for i in range(1, 16):
        if force_remap and i in force_remap:
            remap[i] = force_remap[i]
        else:
            remap[i] = nearest_pal_idx(*gen_pal[i])

    # Find top-most pixel of head
    min_y = H
    xs = []
    for y in range(H):
        for x in range(W):
            if buf[y * W + x]:
                if y < min_y:
                    min_y = y
                if y < min_y + 22:
                    xs.append(x)
    cx = (min(xs) + max(xs)) * 0.5 if xs else 64.0
    # Crop 26x26 head+shoulders box -> 16x16 portrait with dark navy frame
    out = bytearray(16 * 16)
    for dy in range(16):
        for dx in range(16):
            if dx == 0 or dx == 15 or dy == 0 or dy == 15:
                out[dy * 16 + dx] = 14 if (dx == 0 or dy == 0) else 15
                continue
            sx = int(round(cx - 12.0 + (14 - dx) * (24.0 / 14.0)))
            sy = int(round(min_y - 1.0 + (dy - 1) * (24.0 / 14.0)))
            c = 0
            if 0 <= sx < W and 0 <= sy < H:
                c = buf[sy * W + sx]
                if not c and sx + 1 < W:
                    c = buf[sy * W + sx + 1]
            out[dy * 16 + dx] = remap[c] if c else 12
    return out


# =========================================================================
# Props, Weapons, Pickups, Font, Title Logo & Stage 1 Tiles/Maps
# =========================================================================
def make_props_sheet(portraits_8):
    """Build 16 x (16x16) packed-4bpp sprites (2,048 B):
       0..7:  Portraits (Axel, Blaze, Skate, Zan, Galsia, Donovan, Signal, Shiva)
       8:     Oil Drum / Barrel (destructible)
       9:     Wooden Crate (destructible)
       10:    Knife (weapon pickup / thrown)
       11:    Lead Pipe (weapon pickup)
       12:    Apple (small heal)
       13:    Roast Chicken (full heal!)
       14:    Money Bag / Gold Bar (score)
       15:    Hit Spark / Impact Flash!
    """
    cmap = {".": 0, "1": 1, "2": 2, "3": 3, "4": 4, "5": 5, "6": 6, "7": 7,
            "8": 8, "9": 9, "A": 10, "B": 11, "C": 12, "D": 13, "E": 14, "F": 15}

    def from_art(rows):
        assert len(rows) == 16 and all(len(r) == 16 for r in rows)
        return bytes(cmap[ch] for r in rows for ch in r)

    # 8: Burning Warehouse Oil Drum
    barrel = from_art([
        "....11111111....",
        "...1E2EEEEEFE...",
        "..111111111111..",
        "..176666777771..",
        "..176626777751..",
        "..11EEEEEEEE11..",
        "..176666777771..",
        "..176898777751..",
        "..176989777751..",
        "..176666777771..",
        "..11EEEEEEEE11..",
        "..176666777751..",
        "..176667777551..",
        "..111111111111..",
        "...1FFFFFFFF1...",
        "....11111111....",
    ])
    # 9: Wooden Crate
    crate = from_art([
        "................",
        ".11111111111111.",
        ".14444444444451.",
        ".14111111111151.",
        ".14144344451551.",
        ".14144454551551.",
        ".14143445551551.",
        ".14111111111151.",
        ".14144554451551.",
        ".14145544551551.",
        ".14155444551551.",
        ".14111111111151.",
        ".15555555555551.",
        ".11111111111111.",
        "..1FFFFFFFFFF1..",
        "................",
    ])
    # 10: Combat Knife
    knife = from_art([
        "................",
        "................",
        "................",
        "................",
        "................",
        ".......11111....",
        "..11111D222D11..",
        ".154511E222EED1.",
        ".1111111EEEE11..",
        ".......11111....",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    # 11: Lead Pipe
    pipe = from_art([
        "................",
        "................",
        "................",
        "................",
        "................",
        "............11..",
        ".11111111111E21.",
        "1E22222222222E1.",
        "1FEEEEEEEEEEEF1.",
        ".1111111111111..",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    # 12: Red Apple
    apple = from_art([
        "................",
        "................",
        ".......151......",
        "........1AA1....",
        ".....1111AA1....",
        "....16661661....",
        "...1622666671...",
        "...1626666671...",
        "...1666666771...",
        "...1666667771...",
        "....16667771....",
        ".....177771.....",
        "......1111......",
        "................",
        "................",
        "................",
    ])
    # 13: Roast Chicken (Iconic SoR full heal!)
    chicken = from_art([
        "................",
        "................",
        "................",
        ".....111111.....",
        "...119889941....",
        "..19889994451...",
        "..1999944455121.",
        ".114944455512221",
        ".12214555512221.",
        ".1EE2111111E21..",
        "..1EEEEEEEEE1...",
        "...111111111....",
        "................",
        "................",
        "................",
        "................",
    ])
    # 14: Money Bag / Gold
    money = from_art([
        "................",
        "................",
        "......1111......",
        ".....188891.....",
        "......1661......",
        "....11888811....",
        "...1828888891...",
        "...1881881891...",
        "...1888118891...",
        "...1888888991...",
        "...1988889951...",
        "....19999951....",
        ".....111111.....",
        "................",
        "................",
        "................",
    ])
    # 15: Impact Hit Spark!
    spark = from_art([
        ".......2........",
        ".......8........",
        "..2....8....2...",
        "...8...2...8....",
        "....8.222.8.....",
        ".....22222......",
        "....2222222.....",
        "288222222222882.",
        "....2222222.....",
        ".....22222......",
        "....8.222.8.....",
        "...8...2...8....",
        "..2....8....2...",
        ".......8........",
        ".......2........",
        "................",
    ])

    all_16 = list(portraits_8) + [barrel, crate, knife, pipe, apple, chicken, money, spark]
    assert len(all_16) == 16
    packed = b"".join(pack_4bpp(p, 16, 16) for p in all_16)
    assert len(packed) == 2048
    return packed, all_16


def make_font_4x6():
    """Crisp 4x6 1bpp HUD font (64 glyphs: ASCII 32..95, 6 bytes/glyph = 384 B)."""
    glyphs = {
        ' ': [0, 0, 0, 0, 0, 0],
        '!': [4, 4, 4, 4, 0, 4],
        '"': [10, 10, 0, 0, 0, 0],
        '#': [10, 15, 10, 15, 10, 0],
        '$': [6, 13, 6, 11, 14, 4],
        '%': [9, 2, 4, 9, 0, 0],
        '&': [6, 9, 6, 11, 7, 0],
        "'": [4, 4, 0, 0, 0, 0],
        '(': [2, 4, 4, 4, 2, 0],
        ')': [8, 4, 4, 4, 8, 0],
        '*': [4, 14, 4, 10, 0, 0],  # Star icon!
        '+': [0, 4, 14, 4, 0, 0],
        ',': [0, 0, 0, 4, 4, 8],
        '-': [0, 0, 14, 0, 0, 0],
        '.': [0, 0, 0, 0, 4, 0],
        '/': [1, 2, 4, 8, 0, 0],
        '0': [6, 9, 9, 9, 6, 0],
        '1': [4, 12, 4, 4, 14, 0],
        '2': [14, 1, 6, 8, 15, 0],
        '3': [14, 1, 6, 1, 14, 0],
        '4': [9, 9, 15, 1, 1, 0],
        '5': [15, 8, 14, 1, 14, 0],
        '6': [6, 8, 14, 9, 6, 0],
        '7': [15, 1, 2, 4, 4, 0],
        '8': [6, 9, 6, 9, 6, 0],
        '9': [6, 9, 7, 1, 6, 0],
        ':': [0, 4, 0, 4, 0, 0],
        ';': [0, 4, 0, 4, 8, 0],
        '<': [2, 4, 8, 4, 2, 0],
        '=': [0, 14, 0, 14, 0, 0],
        '>': [8, 4, 2, 4, 8, 0],
        '?': [6, 9, 2, 0, 2, 0],
        '@': [6, 11, 11, 8, 6, 0],
        'A': [6, 9, 15, 9, 9, 0],
        'B': [14, 9, 14, 9, 14, 0],
        'C': [7, 8, 8, 8, 7, 0],
        'D': [14, 9, 9, 9, 14, 0],
        'E': [15, 8, 14, 8, 15, 0],
        'F': [15, 8, 14, 8, 8, 0],
        'G': [7, 8, 11, 9, 7, 0],
        'H': [9, 9, 15, 9, 9, 0],
        'I': [14, 4, 4, 4, 14, 0],
        'J': [7, 2, 2, 10, 4, 0],
        'K': [9, 10, 12, 10, 9, 0],
        'L': [8, 8, 8, 8, 15, 0],
        'M': [9, 15, 15, 9, 9, 0],
        'N': [9, 13, 15, 11, 9, 0],
        'O': [6, 9, 9, 9, 6, 0],
        'P': [14, 9, 14, 8, 8, 0],
        'Q': [6, 9, 9, 11, 7, 0],
        'R': [14, 9, 14, 10, 9, 0],
        'S': [7, 8, 6, 1, 14, 0],
        'T': [14, 4, 4, 4, 4, 0],
        'U': [9, 9, 9, 9, 6, 0],
        'V': [9, 9, 9, 6, 6, 0],
        'W': [9, 9, 15, 15, 9, 0],
        'X': [9, 9, 6, 9, 9, 0],
        'Y': [9, 9, 6, 4, 4, 0],
        'Z': [15, 2, 4, 8, 15, 0],
        '[': [6, 4, 4, 4, 6, 0],
        '\\': [8, 4, 2, 1, 0, 0],
        ']': [6, 2, 2, 2, 6, 0],
        '^': [4, 10, 0, 0, 0, 0],
        '_': [0, 0, 0, 0, 15, 0],
    }
    out = bytearray()
    for c in range(32, 96):
        rows = glyphs.get(chr(c), [0] * 6)
        for r in rows:
            out.append((r & 0xF) << 4)
    assert len(out) == 384
    return bytes(out)


def make_stage1_tiles_and_maps(rom):
    """
    Build 112 8x8 packed-4bpp tiles (3,584 B) combining authentic Nemesis-extracted
    Stage 1 Burning Warehouse (0x28C4D0) & Docks/Signs (0x28D77E) textures with
    crisp 2.5D street/curb/fire/girder tiles, plus:
      - Parallax distant city skyline / flames map (32 x 4 = 128 B)
      - Main Stage 1 scrollable foreground map (128 x 11 = 1,408 B; 1,024 px wide!)
        Section A (cols  0..47): Burning Warehouse (flames, girders, brick arches, cracked concrete)
        Section B (cols 48..95): Harbor Docks & Street (night skyline, steel warehouse, water edge, asphalt)
        Section C (cols 96..127): Inferno Boss Room (roaring fires, steel floor, Shiva arena!)
    """
    # Decompress authentic Stage 1 Warehouse & Docks tiles from ROM for sampling
    wh_tiles = nemesis_decompress(rom, 0x28C4D0)
    dk_tiles = nemesis_decompress(rom, 0x28D77E)
    wh_pal = md_pal_rgb(rom, 0x28C15E)
    dk_pal = md_pal_rgb(rom, 0x28C17E)

    def quant_rom_tile(tbuf, tidx, gpal):
        off = tidx * 32
        pix = bytearray(64)
        for y in range(8):
            for x4 in range(4):
                b = tbuf[off + y * 4 + x4]
                for nib, sx in ((b >> 4, x4 * 2), (b & 15, x4 * 2 + 1)):
                    pix[y * 8 + sx] = nearest_pal_idx(*gpal[nib]) if nib else 1
        return pack_4bpp(pix, 8, 8)

    cmap = {".": 0, "1": 1, "2": 2, "3": 3, "4": 4, "5": 5, "6": 6, "7": 7,
            "8": 8, "9": 9, "A": 10, "B": 11, "C": 12, "D": 13, "E": 14, "F": 15}

    def tile_from(rows):
        assert len(rows) == 8 and all(len(r) == 8 for r in rows)
        return pack_4bpp([cmap[c] for r in rows for c in r], 8, 8)

    tiles = []

    def add(tbytes):
        tiles.append(tbytes)
        return len(tiles) - 1

    # 0: Empty transparent
    add(tile_from(["........"] * 8))

    # --- Parallax Layer Tiles (1..12) ---
    # 1: Night sky subtle star
    add(tile_from([
        "........",
        ".....2..",
        "........",
        "........",
        "..D.....",
        "........",
        "........",
        "........",
    ]))
    # 2: Distant skyscraper dark silhouette
    add(tile_from([
        "........",
        "..CCCC..",
        "..C8CC..",
        "..CCCC..",
        "..CC8C..",
        ".CCCCCC.",
        ".C8CC8C.",
        ".CCCCCC.",
    ]))
    # 3: Distant skyscraper mid lit
    add(tile_from([
        ".CCCCCC.",
        ".C8C9CC.",
        ".CCCCCC.",
        ".CC8CC8.",
        ".CCCCCC.",
        ".C9CC8C.",
        ".CCCCCC.",
        ".CCCCCC.",
    ]))
    # 4: Distant warehouse crane / roof
    add(tile_from([
        "........",
        "........",
        "11111111",
        "..C..C..",
        ".CCCCCCC",
        "CCCCCCCC",
        "C9CCC9CC",
        "CCCCCCCC",
    ]))
    # 5: Distant harbor water shimmer
    add(tile_from([
        "CCCCCCCC",
        "BBDDCCBB",
        "CCCCCCCC",
        "CCBBCCDD",
        "CCCCCCCC",
        "DDCCBBCC",
        "CCCCCCCC",
        "CCCCCCCC",
    ]))
    # 6: Distant inferno smoke / glow
    add(tile_from([
        "........",
        "..777...",
        ".77677..",
        "7769677.",
        "76989677",
        "69888967",
        "66999667",
        "77666777",
    ]))
    # 7: Smoke plume upper
    add(tile_from([
        "........",
        "...11...",
        "..1FF1..",
        ".1F7F11.",
        "1FF77FF1",
        "FF7677FF",
        "7769677F",
        "76989677",
    ]))
    # 8: Solid deep night backdrop
    add(tile_from(["CCCCCCCC"] * 8))

    # --- Warehouse Wall & Fire Tiles (9..31) ---
    # 9: Red warehouse brick wall
    add(tile_from([
        "77717777",
        "77517775",
        "11111111",
        "75177771",
        "77177751",
        "11111111",
        "77717777",
        "77517755",
    ]))
    # 10: Charred brick with crack
    add(tile_from([
        "77717555",
        "75115155",
        "11111111",
        "55175177",
        "51177175",
        "11111111",
        "75177755",
        "77155511",
    ]))
    # 11: Steel vertical I-beam pillar
    add(tile_from([
        "1EFFFFF1",
        "1E2F1FF1",
        "1EFFFFF1",
        "1EFFFFF1",
        "1E2F1FF1",
        "1EFFFFF1",
        "1EFFFFF1",
        "1EFFFFF1",
    ]))
    # 12: Steel horizontal girder
    add(tile_from([
        "11111111",
        "EEEEEEEE",
        "F1F2F1F2",
        "FFFFFFFF",
        "1F1F1F1F",
        "FFFFFFFF",
        "CCCCCCCC",
        "11111111",
    ]))
    # 13: Industrial cross-brace truss
    add(tile_from([
        "1E....E1",
        ".1E..E1.",
        "..1EE1..",
        "...11...",
        "..1FF1..",
        ".1F..F1.",
        "1F....F1",
        "11111111",
    ]))
    # 14: Roaring warehouse fire top (animated palette / bright flame)
    add(tile_from([
        "77.66..7",
        "76696766",
        "69889699",
        "69828988",
        "98222828",
        "98282829",
        "69888986",
        "66999666",
    ]))
    # 15: Roaring fire base
    add(tile_from([
        "69828986",
        "98222889",
        "82282289",
        "88222896",
        "98888966",
        "69999667",
        "76666775",
        "11111111",
    ]))
    # 16: Warehouse shutter door
    add(tile_from([
        "1EEEEEE1",
        "1FFFFFF1",
        "11111111",
        "1EEEEEE1",
        "1FFFFFF1",
        "11111111",
        "1EEEEEE1",
        "1FFFFFF1",
    ]))
    # 17: Caution hazard stripe (yellow/black!)
    add(tile_from([
        "11111111",
        "88118811",
        "81188118",
        "11881188",
        "18811881",
        "88118811",
        "11111111",
        "FFFFFFFF",
    ]))
    # 18: Wall baseboard / concrete ledge
    add(tile_from([
        "EEEEEEEE",
        "11111111",
        "FFFFFFFF",
        "FF1FF1FF",
        "FFFFFFFF",
        "CCCCCCCC",
        "11111111",
        "11111111",
    ]))
    # 19: Broken window glowing fire
    add(tile_from([
        "11111111",
        "1C6989C1",
        "16982861",
        "19822891",
        "11111111",
        "16988961",
        "17699671",
        "11111111",
    ]))
    # 20: Warehouse wooden wall crates (background prop)
    add(tile_from([
        "11111111",
        "14444451",
        "14544551",
        "14455451",
        "14455451",
        "14544551",
        "15555551",
        "11111111",
    ]))

    # --- Docks & Street Wall Tiles (21..35) ---
    # 21: Docks corrugated blue-grey siding
    add(tile_from([
        "CBCCCBCC",
        "CBCCCBCC",
        "CBCCCBCC",
        "CBCCCBCC",
        "CBCCCBCC",
        "CBCCCBCC",
        "CBCCCBCC",
        "11111111",
    ]))
    # 22: Harbor chain-link fence (transparent to parallax!)
    add(tile_from([
        "EEEEEEEE",
        "1.F..F.1",
        ".F.11.F.",
        "F.1..1.F",
        ".F.11.F.",
        "1.F..F.1",
        ".F.11.F.",
        "FFFFFFFF",
    ]))
    # 23: Docks railing over water
    add(tile_from([
        "........",
        "EEEEEEEE",
        "11111111",
        "..E..E..",
        "..F..F..",
        "EEEEEEEE",
        "..F..F..",
        "CCCCCCCC",
    ]))
    # 24: Neon bar sign "BAR" / "RAGE" glow (red/cyan!)
    add(tile_from([
        "11111111",
        "1C6666C1",
        "1C6DD6C1",
        "1C6666C1",
        "1C6D6DC1",
        "1C6DD6C1",
        "1CCCCCC1",
        "11111111",
    ]))
    # 25: Neon blue window
    add(tile_from([
        "11111111",
        "1CBBBB11",
        "1CBDDB11",
        "1CB2DB11",
        "1CBBBB11",
        "1CCCCCC1",
        "11111111",
        "FFFFFFFF",
    ]))
    # 26: Street lamp post top
    add(tile_from([
        "..1111..",
        ".182281.",
        ".188881.",
        "..1EE1..",
        "...EF...",
        "...EF...",
        "...EF...",
        "...EF...",
    ]))
    # 27: Street lamp post shaft
    add(tile_from([
        "...EF...",
        "...EF...",
        "...EF...",
        "...EF...",
        "...EF...",
        "...EF...",
        "...EF...",
        "..1FF1..",
    ]))
    # 28: Warehouse door dark opening
    add(tile_from([
        "11111111",
        "1CCCCCC1",
        "1C1111C1",
        "1C1111C1",
        "1C1111C1",
        "1C1111C1",
        "1C1111C1",
        "1C1111C1",
    ]))
    # 29: Harbor bollard / pier edge
    add(tile_from([
        "BBBBBBBB",
        "BBDDBBBB",
        "CCCCCCCC",
        "EEEEEEEE",
        "FF1FF1FF",
        "FFFFFFFF",
        "11111111",
        "11111111",
    ]))

    # --- Walkable 2.5D Street & Floor Belt Tiles (30..45) ---
    # 30: Upper curb & sidewalk edge
    add(tile_from([
        "EEEEEEEE",
        "E2EEEE2E",
        "FFFFFFFF",
        "11111111",
        "FFFFFFFF",
        "FFFEFFFF",
        "FFFFFFFF",
        "FFFFEFFF",
    ]))
    # 31: Warehouse concrete floor clean
    add(tile_from([
        "FFFFFFFF",
        "FFFFFFFF",
        "FFEFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFEF",
        "FFFFFFFF",
        "FFFFFFFF",
    ]))
    # 32: Warehouse concrete floor with seam
    add(tile_from([
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
        "CCCCCCCC",
        "EEEEEEEE",
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
    ]))
    # 33: Road asphalt dark
    add(tile_from([
        "FFFFFFFF",
        "FFFCFFFF",
        "FFFFFFFF",
        "FFFFFCFF",
        "FFFFFFFF",
        "FCFFFFFF",
        "FFFFFFFF",
        "FFFFFFCF",
    ]))
    # 34: Road asphalt with yellow center lane dash!
    add(tile_from([
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
        "888888FF",
        "999999FF",
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
    ]))
    # 35: Asphalt crack / debris detail
    add(tile_from([
        "FFFFFFFF",
        "FF1FFFFF",
        "FFF11FFF",
        "FFFF1FFF",
        "FFF1FFFF",
        "FFFFFFFF",
        "FCFFFFFF",
        "FFFFFFFF",
    ]))
    # 36: Lower sidewalk / gutter edge (bottom of screen)
    add(tile_from([
        "FFFFFFFF",
        "FFFFFFFF",
        "CCCCCCCC",
        "11111111",
        "EEEEEEEE",
        "FFFFFFFF",
        "CCCCCCCC",
        "11111111",
    ]))
    # 37: Docks wooden pier planks
    add(tile_from([
        "44444444",
        "55555555",
        "11111111",
        "44454444",
        "55555555",
        "11111111",
        "44444544",
        "55555555",
    ]))
    # 38: Boss arena red-lit steel floor grate
    add(tile_from([
        "FFFFFFFF",
        "F7F7F7F7",
        "FFFFFFFF",
        "7F7F7F7F",
        "FFFFFFFF",
        "F7F7F7F7",
        "FFFFFFFF",
        "CCCCCCCC",
    ]))
    # 39: Boss arena floor glow seam
    add(tile_from([
        "FFFFFFFF",
        "FFFFFFFF",
        "77777777",
        "69889667",
        "77777777",
        "FFFFFFFF",
        "FFFFFFFF",
        "FFFFFFFF",
    ]))

    # Add 24 authentic quantized ROM detail tiles from 0x28C4D0 (Warehouse) & 0x28D77E (Docks signs!)
    rom_wh_picks = [6, 12, 20, 26, 36, 48, 52, 60, 72, 84, 96, 108]
    rom_dk_picks = [10, 11, 12, 13, 14, 24, 25, 26, 48, 49, 50, 51]
    base_rom_wh = len(tiles)
    for tid in rom_wh_picks:
        add(quant_rom_tile(wh_tiles, tid, wh_pal))
    base_rom_dk = len(tiles)
    for tid in rom_dk_picks:
        add(quant_rom_tile(dk_tiles, tid, dk_pal))

    # Pad to exactly 64 tiles (2,048 B)
    while len(tiles) < 64:
        add(tile_from(["........"] * 8))
    tiles_blob = b"".join(tiles[:64])
    assert len(tiles_blob) == 2048

    # --- Parallax Sky/Cityscape Map (32 x 4 = 128 B, y = 16..47) ---
    bg_w, bg_h = 32, 4
    bg_map = bytearray(bg_w * bg_h)
    for x in range(bg_w):
        bg_map[0 * bg_w + x] = 1 if (x % 5 == 1) else 0
        bg_map[1 * bg_w + x] = 2 if (x % 4 in (0, 2)) else (7 if x % 7 == 3 else 0)
        bg_map[2 * bg_w + x] = 3 if (x % 4 in (0, 2)) else (4 if x % 4 == 1 else 6)
        bg_map[3 * bg_w + x] = 5 if (x % 3 != 0) else 3

    # --- Main Stage 1 Map (128 x 10 = 1,280 B, dst_y = 16, height = 80 px -> y = 16..95) ---
    # Rows 0..3 (y=16..47): Background walls/buildings/flames/curb
    # Rows 4..9 (y=48..95): Walkable 2.5D street/warehouse/docks floor!
    fg_w, fg_h = 128, 10
    fg_map = bytearray(fg_w * fg_h)

    def put(x, y, t):
        if 0 <= x < fg_w and 0 <= y < fg_h:
            fg_map[y * fg_w + x] = t

    for x in range(fg_w):
        if x < 48:
            # === SECTION 1: BURNING WAREHOUSE (x = 0..383 px) ===
            put(x, 0, 12)  # Top steel girder
            if x % 8 == 0:
                for ry in range(1, 4):
                    put(x, ry, 11)  # Vertical steel I-beam
            elif x % 8 in (3, 4):
                put(x, 1, 19 if (x % 16 < 8) else 14)  # Glowing fire / burning window
                put(x, 2, 14 if (x % 16 < 8) else 15)
                put(x, 3, 15 if (x % 16 >= 8) else 17)
            elif x % 8 in (5, 6) and (x % 16 >= 8):
                put(x, 1, 16)
                put(x, 2, 20)
                put(x, 3, 18)
            else:
                put(x, 1, 9 if (x & 1) else 10)
                put(x, 2, 17 if (x % 8 == 7) else 9)
                put(x, 3, 18)
            # Warehouse floor (rows 4..9)
            put(x, 4, 30)
            put(x, 5, 31 if (x % 5) else 35)
            put(x, 6, 32)
            put(x, 7, 31)
            put(x, 8, 31 if (x % 7) else 35)
            put(x, 9, 36)
        elif x < 96:
            # === SECTION 2: HARBOR DOCKS & NIGHT STREET (x = 384..767 px) ===
            lx = x - 48
            if lx % 12 < 6:
                put(x, 0, 0)
                put(x, 1, 26 if (lx % 12 == 2) else 0)
                put(x, 2, 27 if (lx % 12 == 2) else 22)
                put(x, 3, 29)
            else:
                put(x, 0, 12)
                if lx % 12 in (7, 8, 9) and (lx // 12) % 2 == 0:
                    si = (lx % 12) - 7
                    put(x, 1, base_rom_dk + si)
                else:
                    put(x, 1, 24 if (lx % 12 == 8) else 25 if (lx % 12 == 10) else 21)
                put(x, 2, 28 if (lx % 12 in (8, 9)) else 21)
                put(x, 3, 18)
            # Night street & docks road (rows 4..9)
            put(x, 4, 30)
            put(x, 5, 33)
            put(x, 6, 34 if (x % 4 < 2) else 33)
            put(x, 7, 33 if (x % 6) else 35)
            put(x, 8, 37 if lx < 24 else 33)
            put(x, 9, 36)
        else:
            # === SECTION 3: BURNING BOSS ARENA — SHIVA (x = 768..1023 px) ===
            put(x, 0, 12)
            if x % 6 == 0:
                for ry in range(1, 4):
                    put(x, ry, 11)
            elif x % 6 in (2, 3):
                put(x, 1, 14)
                put(x, 2, 15)
                put(x, 3, 17)
            else:
                put(x, 1, 19)
                put(x, 2, 14)
                put(x, 3, 18)
            put(x, 4, 30)
            put(x, 5, 38)
            put(x, 6, 39)
            put(x, 7, 38)
            put(x, 8, 38)
            put(x, 9, 36)

    maps_blob = bytes(bg_map) + bytes(fg_map)
    assert len(maps_blob) == 1408
    return tiles_blob, maps_blob, bg_map, fg_map


def make_title_logo():
    """Create bold Streets of Rage 3 Uzebox Title Banner (112x32 packed 4bpp = 1,792 B)."""
    W, H = 112, 32
    im = Image.new("L", (W, H), 0)
    dr = ImageDraw.Draw(im)
    # Render bold blocky arcade title "STREETS OF" + "RAGE 3" with metallic fire gradient!
    # Draw custom pixel-crisp 5x7 letters at 2x scale for "STREETS OF RAGE" + giant "3"
    FONT5 = {
        'S': ["01111", "10000", "01110", "00001", "11110"],
        'T': ["11111", "00100", "00100", "00100", "00100"],
        'R': ["11110", "10001", "11110", "10010", "10001"],
        'E': ["11111", "10000", "11110", "10000", "11111"],
        'O': ["01110", "10001", "10001", "10001", "01110"],
        'F': ["11111", "10000", "11110", "10000", "10000"],
        'A': ["01110", "10001", "11111", "10001", "10001"],
        'G': ["01111", "10000", "10111", "10001", "01110"],
        '3': ["11110", "00001", "01110", "00001", "11110"],
        ' ': ["00000", "00000", "00000", "00000", "00000"],
    }
    buf = bytearray(W * H)

    def draw_str(text, x0, y0, sx, sy, grad):
        cx = x0
        for ch in text:
            pat = FONT5.get(ch, FONT5[' '])
            for ry, row in enumerate(pat):
                for rx, bit in enumerate(row):
                    if bit == '1':
                        for dy in range(sy):
                            for dx in range(sx):
                                px = cx + rx * sx + dx
                                py = y0 + ry * sy + dy
                                # Black drop-shadow first
                                if 0 <= px + 1 < W and 0 <= py + 1 < H and buf[(py + 1) * W + (px + 1)] == 0:
                                    buf[(py + 1) * W + (px + 1)] = 1
                                if 0 <= px < W and 0 <= py < H:
                                    gi = min(len(grad) - 1, (ry * sy + dy) * len(grad) // (5 * sy))
                                    buf[py * W + px] = grad[gi]
            cx += 6 * sx

    # Decorative neon divider bar
    for x in range(4, W - 4):
        buf[12 * W + x] = 13
        buf[13 * W + x] = 11

    draw_str("STREETS OF", 6, 1, 1, 2, [2, 13, 13, 11, 11])
    draw_str("RAGE", 6, 15, 3, 3, [2, 8, 8, 9, 6, 7])
    draw_str("3", 86, 12, 4, 4, [2, 8, 9, 6, 6, 7])

    # Crisp 1px black outline around all lit pixels
    out = bytearray(buf)
    for y in range(1, H - 1):
        for x in range(1, W - 1):
            if buf[y * W + x] == 0:
                if (buf[y * W + x - 1] > 1 or buf[y * W + x + 1] > 1 or
                        buf[(y - 1) * W + x] > 1 or buf[(y + 1) * W + x] > 1):
                    out[y * W + x] = 1
    return pack_4bpp(out, W, H), out


# =========================================================================
# Authentic Ancient Z80 DPCM Audio Extractor + Genesis UZM1 Soundtrack
# =========================================================================
DPCM_TAB = [0, 0, 1, 2, 6, 12, 24, 48, 96, -96, -48, -24, -12, -6, -2, -1]


def decode_sor3_dpcm(rom, bank_idx, sample_idx):
    base = 0x1D0000 + bank_idx * 0x8000
    zaddr, zlen = struct.unpack_from("<HH", rom, base + sample_idx * 4)
    raw = rom[base + (zaddr - 0x8000): base + (zaddr - 0x8000) + zlen]
    out = bytearray()
    acc = 0x80
    last_e = 0
    for b in raw:
        for nib in ((b >> 4) & 0xF, b & 0xF):
            if nib == 0:
                for _ in range(3):
                    acc = (acc + last_e) & 0xFF
                    out.append(acc)
            else:
                last_e = DPCM_TAB[nib]
                acc = (acc + last_e) & 0xFF
                out.append(acc)
    return bytes(out)


def resample_u8(pcm, src_rate, dst_rate, max_samples, gain=1.0):
    """Linear resample unsigned 8-bit PCM with DC-center preservation & smooth fade-out."""
    ratio = src_rate / float(dst_rate)
    out_n = min(max_samples, int(len(pcm) / ratio))
    if out_n < 16:
        return bytes([128] * 16)
    # Remove any small DC drift
    mean = sum(pcm) / float(len(pcm))
    out = bytearray(out_n)
    fade_start = max(0, out_n - 64)
    for i in range(out_n):
        pos = i * ratio
        i0 = int(pos)
        frac = pos - i0
        s0 = pcm[min(len(pcm) - 1, i0)] - mean
        s1 = pcm[min(len(pcm) - 1, i0 + 1)] - mean
        val = (s0 + (s1 - s0) * frac) * gain
        if i >= fade_start:
            val *= (out_n - i) / float(out_n - fade_start)
        iv = max(0, min(255, int(round(128.0 + val))))
        out[i] = iv
    return bytes(out)


def u8_to_s8_blob(pcm_u8):
    return bytes(((b - 128) & 0xFF) for b in pcm_u8)


PERIODS = {
    "C-1": 856, "C#1": 808, "D-1": 762, "D#1": 720, "E-1": 678, "F-1": 640,
    "F#1": 604, "G-1": 570, "G#1": 538, "A-1": 508, "A#1": 480, "B-1": 453,
    "C-2": 428, "C#2": 404, "D-2": 381, "D#2": 360, "E-2": 339, "F-2": 320,
    "F#2": 302, "G-2": 285, "G#2": 269, "A-2": 254, "A#2": 240, "B-2": 226,
    "C-3": 214, "C#3": 202, "D-3": 190, "D#3": 180, "E-3": 170, "F-3": 160,
    "F#3": 151, "G-3": 143, "G#3": 135, "A-3": 127, "A#3": 120, "B-3": 113,
}


def encode_mod_cell(note=None, inst=0, eff=0, param=0):
    per = PERIODS[note] if note else 0
    return bytes((
        (inst & 0xF0) | ((per >> 8) & 0x0F),
        per & 0xFF,
        ((inst & 0x0F) << 4) | (eff & 0x0F),
        param & 0xFF,
    ))


def build_pattern(ch_tracks):
    out = bytearray()
    for row in range(64):
        for ch in range(4):
            entry = ch_tracks[ch].get(row)
            out.extend(encode_mod_cell(*entry) if entry else b"\x00\x00\x00\x00")
    assert len(out) == 1024
    return bytes(out)


def make_sor3_uzm1_music(rom):
    """Build 4-song Streets of Rage 3 industrial-techno UZM1 pack using REAL extracted SoR3 drums!"""
    # 1. Gritty YM2612-style FM synth lead (32 samples, looping)
    blob_lead = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        # Classic 2-op FM modulator -> carrier brightness!
        v = math.sin(t + 1.35 * math.sin(2.0 * t)) * 0.78 + 0.28 * math.sin(3.0 * t)
        blob_lead.append(max(-118, min(118, int(round(v * 95.0)))) & 0xFF)

    # 2. Hard acid/techno stab pulse (32 samples, looping)
    blob_acid = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = (0.7 if i < 10 else -0.6) + 0.35 * math.sin(4.0 * t)
        blob_acid.append(max(-110, min(110, int(round(v * 82.0)))) & 0xFF)

    # 3. Heavy Genesis FM slap/sub bass (32 samples, looping)
    blob_bass = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = math.sin(t + 1.6 * math.sin(t)) * 0.85 + 0.25 * math.sin(2.0 * t)
        blob_bass.append(max(-120, min(120, int(round(v * 102.0)))) & 0xFF)

    # 4..6: REAL EXTRACTED STREETS OF RAGE 3 Z80 DPCM DRUMS (converted to signed 8-bit)!
    raw_kick = decode_sor3_dpcm(rom, 0, 0)   # S00: heavy SoR3 kick drum!
    raw_snare = decode_sor3_dpcm(rom, 0, 1)  # S01: punchy SoR3 snare!
    raw_hat = decode_sor3_dpcm(rom, 1, 6)    # S15: crisp SoR3 hi-hat!
    blob_kick = u8_to_s8_blob(resample_u8(raw_kick, 11025, 8287, 720, gain=0.95))
    blob_snare = u8_to_s8_blob(resample_u8(raw_snare, 11025, 8287, 680, gain=1.05))
    blob_hat = u8_to_s8_blob(resample_u8(raw_hat, 11025, 8287, 360, gain=0.90))

    blobs = [bytes(blob_lead), bytes(blob_acid), bytes(blob_bass),
             blob_kick, blob_snare, blob_hat]

    def techno_drums(fill=False):
        d = {}
        for r in range(64):
            m = r & 15
            if m in (0, 4, 8, 12):  # Four-on-the-floor SoR3 club techno!
                d[r] = ("C-2", 4, 0, 0)
            if m in (4, 12):
                d[r] = ("C-2", 5, 0, 0)
            elif m in (2, 6, 10, 14):
                d[r] = ("D-2", 6, 0xC, 36)
            if fill and r in (58, 60, 62):
                d[r] = ("C-2", 5, 0, 0)
        return d

    def boss_drums():
        d = {}
        for r in range(64):
            m = r & 7
            if m in (0, 3):
                d[r] = ("C-2", 4, 0, 0)
            elif m in (4, 7):
                d[r] = ("D-2", 5, 0, 0)
            elif m in (2, 6):
                d[r] = ("E-2", 6, 0xC, 40)
        return d

    # --- SONG 0: TITLE / CHARACTER SELECT (Cool urban synth groove, Fm) ---
    s0_lead = {
        0: ("F-2", 1, 0xF, 0x05), 4: ("G#2", 1, 0, 0), 8: ("C-3", 1, 0, 0), 12: ("A#2", 1, 0, 0),
        16: ("G#2", 1, 0, 0), 20: ("G-2", 1, 0, 0), 24: ("F-2", 1, 0x4, 0x32),
        32: ("D#2", 1, 0, 0), 36: ("G-2", 1, 0, 0), 40: ("A#2", 1, 0, 0), 44: ("C-3", 1, 0, 0),
        48: ("C#3", 1, 0, 0), 52: ("C-3", 1, 0, 0), 56: ("G-2", 1, 0x4, 0x33),
    }
    s0_acid = {
        0: ("F-1", 2, 0x0, 0x37), 16: ("C#1", 2, 0x0, 0x47),
        32: ("D#1", 2, 0x0, 0x47), 48: ("C-1", 2, 0x0, 0x37),
    }
    s0_bass = {}
    for r in range(0, 64, 4):
        bn = ["F-1", "F-2", "F-1", "G#1", "C#1", "C#2", "C#1", "F-1",
              "D#1", "D#2", "D#1", "G-1", "C-1", "C-2", "G-1", "C-2"][r // 4]
        s0_bass[r] = (bn, 3, 0, 0)

    # --- SONG 1: STAGE 1 "FUZE / BURNING WAREHOUSE" (Gritty 135 BPM SoR3 Industrial Techno!) ---
    s1a_lead = {
        0: ("E-2", 1, 0xF, 0x04), 2: ("E-2", 1, 0, 0), 6: ("G-2", 1, 0, 0), 8: ("A-2", 1, 0, 0),
        10: ("A#2", 1, 0, 0), 12: ("A-2", 1, 0, 0), 14: ("G-2", 1, 0, 0),
        16: ("E-2", 1, 0, 0), 20: ("B-2", 1, 0, 0), 22: ("A-2", 1, 0, 0), 26: ("G-2", 1, 0, 0), 28: ("F#2", 1, 0, 0),
        32: ("E-2", 1, 0, 0), 34: ("G-2", 1, 0, 0), 38: ("B-2", 1, 0, 0), 40: ("D-3", 1, 0, 0),
        42: ("C-3", 1, 0, 0), 44: ("B-2", 1, 0, 0), 46: ("A-2", 1, 0, 0),
        48: ("G-2", 1, 0, 0), 50: ("A-2", 1, 0, 0), 52: ("A#2", 1, 0, 0), 56: ("B-2", 1, 0x4, 0x43),
    }
    s1a_acid = {
        0: ("E-2", 2, 0x0, 0x37), 8: ("E-2", 2, 0x0, 0x3A),
        16: ("D-2", 2, 0x0, 0x47), 24: ("C-2", 2, 0x0, 0x47),
        32: ("E-2", 2, 0x0, 0x37), 40: ("G-2", 2, 0x0, 0x37),
        48: ("A-1", 2, 0x0, 0x37), 56: ("B-1", 2, 0x0, 0x47),
    }
    s1a_bass = {}
    for r in range(0, 64, 2):
        pat_b = ["E-1", "E-2", "E-1", "G-1", "E-1", "A-1", "E-1", "B-1"]
        s1a_bass[r] = (pat_b[(r // 2) & 7], 3, 0, 0)

    s1b_lead = {
        0: ("E-3", 1, 0, 0), 3: ("D-3", 1, 0, 0), 6: ("B-2", 1, 0, 0), 10: ("A-2", 1, 0, 0), 12: ("G-2", 1, 0, 0),
        16: ("A-2", 1, 0, 0), 19: ("B-2", 1, 0, 0), 22: ("C-3", 1, 0, 0), 26: ("B-2", 1, 0, 0), 28: ("A-2", 1, 0, 0),
        32: ("G-2", 1, 0, 0), 35: ("A-2", 1, 0, 0), 38: ("B-2", 1, 0, 0), 42: ("D-3", 1, 0, 0), 44: ("E-3", 1, 0, 0),
        48: ("F#3", 1, 0, 0), 52: ("E-3", 1, 0, 0), 56: ("D-3", 1, 0, 0), 60: ("B-2", 1, 0, 0),
    }
    s1b_acid = {
        0: ("C-2", 2, 0x0, 0x47), 16: ("D-2", 2, 0x0, 0x47),
        32: ("E-2", 2, 0x0, 0x37), 48: ("B-1", 2, 0x0, 0x47),
    }
    s1b_bass = {}
    for r in range(0, 64, 2):
        bn = ["C-2", "C-2", "D-2", "D-2", "E-1", "E-2", "B-1", "B-1"][(r // 8) & 7]
        s1b_bass[r] = (bn, 3, 0, 0)

    # --- SONG 2: BOSS BATTLE — SHIVA (High-speed aggressive industrial boss theme, speed=3!) ---
    s2_lead = {
        0: ("D-3", 1, 0xF, 0x03), 2: ("D#3", 1, 0, 0), 4: ("D-3", 1, 0, 0), 6: ("A#2", 1, 0, 0),
        8: ("A-2", 1, 0, 0), 10: ("G-2", 1, 0, 0), 12: ("A-2", 1, 0, 0), 14: ("A#2", 1, 0, 0),
        16: ("C-3", 1, 0, 0), 18: ("D-3", 1, 0, 0), 20: ("D#3", 1, 0, 0), 22: ("F-3", 1, 0, 0),
        24: ("E-3", 1, 0, 0), 28: ("C#3", 1, 0, 0),
        32: ("D-3", 1, 0, 0), 34: ("F-3", 1, 0, 0), 36: ("G-3", 1, 0, 0), 38: ("G#3", 1, 0, 0),
        40: ("G-3", 1, 0, 0), 42: ("F-3", 1, 0, 0), 44: ("D-3", 1, 0, 0), 46: ("C-3", 1, 0, 0),
        48: ("A#2", 1, 0, 0), 52: ("A-2", 1, 0, 0), 56: ("G-2", 1, 0, 0), 60: ("A-2", 1, 0, 0),
    }
    s2_acid = {
        0: ("D-2", 2, 0x0, 0x36), 16: ("C-2", 2, 0x0, 0x37),
        32: ("G-1", 2, 0x0, 0x36), 48: ("A-1", 2, 0x0, 0x47),
    }
    s2_bass = {}
    for r in range(0, 64, 2):
        bn = ["D-1", "D-2", "D#1", "D-1", "C-1", "C-2", "C#1", "A-1"][(r // 2) & 7]
        s2_bass[r] = (bn, 3, 0, 0)

    # --- SONG 3: STAGE CLEAR FANFARE ---
    s3_lead = {
        0: ("E-2", 1, 0xF, 0x04), 2: ("G-2", 1, 0, 0), 4: ("B-2", 1, 0, 0), 6: ("E-3", 1, 0, 0),
        10: ("D-3", 1, 0, 0), 12: ("E-3", 1, 0, 0), 16: ("G-3", 1, 0x4, 0x43),
        32: ("E-3", 1, 0xC, 0),
    }
    s3_acid = {0: ("E-2", 2, 0x0, 0x37), 16: ("E-2", 2, 0x0, 0x47), 32: ("E-2", 2, 0xC, 0)}
    s3_bass = {0: ("E-1", 3, 0, 0), 6: ("B-1", 3, 0, 0), 12: ("D-2", 3, 0, 0), 16: ("E-2", 3, 0, 0), 32: ("E-1", 3, 0xC, 0)}
    s3_drum = {0: ("C-2", 4, 0, 0), 4: ("C-2", 5, 0, 0), 8: ("C-2", 4, 0, 0), 12: ("C-2", 5, 0, 0), 16: ("C-2", 4, 0, 0)}

    patterns = [
        build_pattern([s0_lead, s0_acid, s0_bass, techno_drums(False)]),
        build_pattern([s1a_lead, s1a_acid, s1a_bass, techno_drums(False)]),
        build_pattern([s1b_lead, s1b_acid, s1b_bass, techno_drums(True)]),
        build_pattern([s2_lead, s2_acid, s2_bass, boss_drums()]),
        build_pattern([s3_lead, s3_acid, s3_bass, s3_drum]),
    ]

    insts = [
        (0, 56, 0, 1, 0, len(blob_lead)),   # 1: FM Lead
        (1, 34, 0, 1, 0, len(blob_acid)),   # 2: Techno Acid Arp
        (2, 60, 0, 1, 0, len(blob_bass)),   # 3: FM Slap Bass
        (3, 64, 0, 0, 0, 0),                # 4: Real SoR3 Kick
        (4, 58, 0, 0, 0, 0),                # 5: Real SoR3 Snare
        (5, 36, 0, 0, 0, 0),                # 6: Real SoR3 Hi-Hat
    ]

    num_songs, num_blobs, num_pats = 4, len(blobs), len(patterns)
    hdr_sz, song_sz, blob_sz, inst_sz = 16, 136, 8, 12
    songs_off = hdr_sz
    blobs_off = songs_off + num_songs * song_sz
    insts_off = blobs_off + num_blobs * blob_sz
    pats_off = insts_off + len(insts) * inst_sz
    sample_data_off = pats_off + num_pats * 1024

    out = bytearray()
    out.extend(struct.pack("<4sBBBBHHI", b"UZM1", num_songs, num_blobs, 5, 0, num_pats, 0, pats_off))
    # Song 0: Title/Select (pat 0)
    out.extend(struct.pack("<BBBB128sI", 1, 0, 1, len(insts), bytes([0] + [0] * 127), insts_off))
    # Song 1: Stage 1 (pats 1, 2)
    out.extend(struct.pack("<BBBB128sI", 2, 1, 2, len(insts), bytes([0, 1] + [0] * 126), insts_off))
    # Song 2: Boss Shiva (pat 3)
    out.extend(struct.pack("<BBBB128sI", 1, 3, 1, len(insts), bytes([0] + [0] * 127), insts_off))
    # Song 3: Stage Clear (pat 4)
    out.extend(struct.pack("<BBBB128sI", 1, 4, 1, len(insts), bytes([0] + [0] * 127), insts_off))

    cur_off = sample_data_off
    for b in blobs:
        out.extend(struct.pack("<II", cur_off, len(b)))
        cur_off += len(b)
    for bid, vol, ft, fl, ls, le in insts:
        out.extend(struct.pack("<BBBBII", bid, vol, ft, fl, ls, le))
    for p in patterns:
        out.extend(p)
    for b in blobs:
        out.extend(b)
    return bytes(out)


def extract_sfx_bank(rom):
    """Extract 8 authentic SoR3 DPCM combat SFX resampled to 7,867 Hz unsigned 8-bit PCM."""
    # Pick distinct iconic samples from Z80 DPCM banks (verified above!)
    specs = [
        ("PUNCH_HIT",   1, 8, 2200, 1.05),  # Crisp punch impact
        ("HEAVY_SMASH", 2, 1, 2800, 1.05),  # Heavy finisher / throw slam
        ("WHOOSH",      1, 6, 1400, 0.90),  # Punch/kick air swing
        ("WEAPON_HIT",  0, 5, 2200, 1.00),  # Metallic pipe/knife hit
        ("CRATE_BREAK", 1, 3, 2400, 1.00),  # Crate/barrel shatter
        ("VOICE_YELL",  4, 0, 4200, 1.05),  # Fighter special / knockout yell
        ("ENEMY_KO",    4, 1, 4200, 1.00),  # Enemy defeat scream
        ("PICKUP_OK",   1, 9, 1800, 0.95),  # Item pickup / menu confirm
    ]
    out = []
    for name, bi, si, max_s, gain in specs:
        raw_pcm = decode_sor3_dpcm(rom, bi, si)
        pcm_7k = resample_u8(raw_pcm, 11025, 7867, max_s, gain=gain)
        out.append((name, pcm_7k))
    return out


# =========================================================================
# Main Extraction & Packrom Archive Builder
# =========================================================================
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default=DEFAULT_ROM)
    args = ap.parse_args()

    os.makedirs(BUILD_DIR, exist_ok=True)
    os.makedirs(SRC_DIR, exist_ok=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    rom = open(args.rom, "rb").read()
    assert len(rom) == 3145728, f"Unexpected ROM size: {len(rom)}"

    # ---- 1. Extract all 4 Playable Hero Sheets (14 frames x 28x34 = 6,664 B each) ----
    # Frame slots per hero (0..13):
    #   0:Idle, 1:WalkA, 2:WalkB, 3:Dash, 4:Jab, 5:Cross, 6:Finisher,
    #   7:Blitz, 8:Special, 9:Jump, 10:JumpKick, 11:Roll, 12:Grab/Throw, 13:Hurt/Down
    hero_specs = [
        ("AXEL",  0x114B00, 0x1F00, 0x047F20, [0, 8, 11, 64, 21, 23, 27, 54, 46, 14, 17, 117, 76, 94], {1: 2, 2: 1, 6: 6, 7: 7, 11: 11, 12: 12, 13: 8, 14: 9}),
        ("BLAZE", 0x1186D0, 0x1A00, 0x047F40, [0, 11, 14, 67, 27, 32, 35, 45, 53, 16, 21, 126, 86, 98], None),
        ("SKATE", 0x11C178, 0x1C00, 0x047F60, [0, 9, 12, 55, 28, 30, 33, 22, 42, 14, 26, 17, 64, 81], None),
        ("ZAN",   0x1213E4, 0x1500, 0x047FA0, [0, 3, 6, 11, 25, 27, 29, 42, 34, 14, 22, 19, 53, 73], None),
    ]

    hero_sheets = {}
    hero_previews = {}
    portraits = []

    for hname, base, slen, poff, fids, remap in hero_specs:
        frames = collect_dma_frames(rom, base, slen)
        gpal = md_pal_rgb(rom, poff)
        sheet_bytes = bytearray()
        prev_imgs = []
        # Extract portrait from frame 0
        b0, w0, h0 = decode_metasprite(rom, frames[fids[0]][0], rom, frames[fids[0]][1])
        portraits.append(extract_portrait_16x16(b0, w0, h0, gpal, remap))
        for fid in fids:
            mptr, taddr = frames[fid]
            buf, W, H = decode_metasprite(rom, mptr, rom, taddr)
            qpix = scale_quantize_sprite(buf, W, H, gpal, 28, 34, flip_right=True, force_remap=remap)
            sheet_bytes.extend(pack_4bpp(qpix, 28, 34))
            prev_imgs.append(qpix)
        assert len(sheet_bytes) == 14 * 476
        hero_sheets[hname] = bytes(sheet_bytes)
        hero_previews[hname] = prev_imgs

    # ---- 2. Extract Stage 1 Enemies + Boss Shiva ----
    # Warehouse/Docks pack (16 frames = 7,616 B):
    #   0..4:  Galsia  (Idle, Walk, Punch, Hurt, Down)
    #   5..9:  Donovan (Idle, Walk, Uppercut/Punch, Hurt, Down)
    #   10..15: Signal (Idle, Walk, Punch, SlideKick, Hurt, Down)
    tbuf_gd = nemesis_decompress(rom, 0x200000)
    tbuf_sg = nemesis_decompress(rom, 0x2232C8)
    galsia_maps = collect_nem_frames(rom, 0x202DDE, 0x20324E, 0x20324E, 0x203732)
    donovan_maps = collect_nem_frames(rom, 0x203732, 0x203B66, 0x203B66, 0x2042F6)
    signal_maps = collect_nem_frames(rom, 0x224C6E, 0x22509C, 0x22509C, 0x226000)
    shiva_frames = collect_dma_frames(rom, 0x124DC4, 0x1D00)

    epal_galsia = md_pal_rgb(rom, 0x018D32)
    epal_shiva = md_pal_rgb(rom, 0x018D32)

    def build_nem_frames(maps, tbuf, fids, gpal):
        out_b = bytearray()
        previews = []
        b0, w0, h0 = decode_metasprite(rom, maps[fids[0]], tbuf, 0)
        port = extract_portrait_16x16(b0, w0, h0, gpal)
        for fid in fids:
            buf, W, H = decode_metasprite(rom, maps[fid], tbuf, 0)
            qpix = scale_quantize_sprite(buf, W, H, gpal, 28, 34, flip_right=True)
            out_b.extend(pack_4bpp(qpix, 28, 34))
            previews.append(qpix)
        return bytes(out_b), previews, port

    gal_b, gal_p, gal_port = build_nem_frames(galsia_maps, tbuf_gd, [0, 3, 22, 9, 13], epal_galsia)
    don_b, don_p, don_port = build_nem_frames(donovan_maps, tbuf_gd, [0, 3, 21, 9, 13], epal_galsia)
    sig_b, sig_p, sig_port = build_nem_frames(signal_maps, tbuf_sg, [0, 3, 19, 18, 11, 14], epal_galsia)

    # Shiva (11 frames): Idle, Walk1, Walk2, Guard, Chop, HighKick, FinalCrash, Backflip, SpinKick, Hurt, Down
    shiva_fids = [0, 5, 8, 9, 41, 39, 34, 14, 49, 22, 26]
    shiva_b = bytearray()
    shiva_p = []
    sb0, sw0, sh0 = decode_metasprite(rom, shiva_frames[0][0], rom, shiva_frames[0][1])
    shiva_port = extract_portrait_16x16(sb0, sw0, sh0, epal_shiva)
    for fid in shiva_fids:
        mptr, taddr = shiva_frames[fid]
        buf, W, H = decode_metasprite(rom, mptr, rom, taddr)
        qpix = scale_quantize_sprite(buf, W, H, epal_shiva, 28, 34, flip_right=True)
        shiva_b.extend(pack_4bpp(qpix, 28, 34))
        shiva_p.append(qpix)

    portraits.extend([gal_port, don_port, sig_port, shiva_port])
    assert len(portraits) == 8

    enemy_pack_stage = gal_b + don_b + sig_b          # 16 frames = 7,616 B
    enemy_pack_boss = bytes(shiva_b) + gal_b          # 16 frames = 7,616 B
    assert len(enemy_pack_stage) == 16 * 476
    assert len(enemy_pack_boss) == 16 * 476

    # ---- 3. Props/Portraits, Font, Title Logo, Stage 1 Tiles/Maps ----
    props_blob, props_previews = make_props_sheet(portraits)
    font_blob = make_font_4x6()
    title_blob, title_pix = make_title_logo()
    tiles_blob, maps_blob, bg_map, fg_map = make_stage1_tiles_and_maps(rom)

    # ---- 4. Audio: Authentic SoR3 DPCM SFX + 4-Song Genesis UZM1 Soundtrack ----
    uzm1_blob = make_sor3_uzm1_music(rom)
    sfx_list = extract_sfx_bank(rom)

    # ---- 5. Assemble SOR3DATA.BIN (Packrom dependency -> ESP8266 FLASH_SLOT!) ----
    # Layout:
    #   [0..63]: 64-byte header (magic="SOR3PK01", total_len, crc32_payload, ...)
    #   Followed by 4-byte-aligned chunks!
    chunks = [
        ("TILES_STG1",    tiles_blob),
        ("MAPS_STG1",     maps_blob),
        ("FONT_4X6",      font_blob),
        ("PROPS_SHEET",   props_blob),
        ("TITLE_LOGO",    title_blob),
        ("HERO_AXEL",     hero_sheets["AXEL"]),
        ("HERO_BLAZE",    hero_sheets["BLAZE"]),
        ("HERO_SKATE",    hero_sheets["SKATE"]),
        ("HERO_ZAN",      hero_sheets["ZAN"]),
        ("ENEMIES_STG1",  enemy_pack_stage),
        ("ENEMIES_BOSS",  enemy_pack_boss),
        ("UZM1_MUSIC",    uzm1_blob),
    ]
    for sname, spcm in sfx_list:
        chunks.append((f"SFX_{sname}", spcm))

    body = bytearray(64)  # reserve 64-byte header
    meta = {}
    for cname, cdata in chunks:
        while len(body) & 3:
            body.append(0)
        off = len(body)
        body.extend(cdata)
        meta[cname] = (off, len(cdata))

    # Pad total pack to 512-byte sector multiple for clean SD sector streaming!
    while len(body) & 511:
        body.append(0)

    # Fill header (magic="SOR3PK01", version=1, total_bytes, crc32_of_bytes_64_to_end)
    full_len = len(body)
    # Wait: FLASH_SLOT computes CRC32 over ALL bytes [0..full_len)!
    # Write header without full_crc first, compute payload crc, then whole-pack crc for FLASH_SLOT!
    struct.pack_into("<8sIIII", body, 0, b"SOR3PK01", 1, full_len, len(chunks), 0)
    pack_crc32 = zlib.crc32(body) & 0xFFFFFFFF

    pack_path = os.path.join(BUILD_DIR, "SOR3DATA.BIN")
    with open(pack_path, "wb") as f:
        f.write(body)

    # ---- 6. Write tiny src/sor3_pack_meta.h for ATmega644 ----
    hdr_path = os.path.join(SRC_DIR, "sor3_pack_meta.h")
    with open(hdr_path, "w") as f:
        f.write("/* Auto-generated by tools/extract_sor3_assets.py - DO NOT EDIT */\n")
        f.write("#ifndef SOR3_PACK_META_H\n#define SOR3_PACK_META_H\n\n")
        f.write("#include <stdint.h>\n")
        f.write("#ifdef __AVR__\n#include <avr/pgmspace.h>\n#else\n#define PROGMEM\n#endif\n\n")
        f.write(f"#define SOR3_PACK_BYTES    {full_len}UL\n")
        f.write(f"#define SOR3_PACK_SECTORS  {full_len // 512}u\n")
        f.write(f"#define SOR3_PACK_CRC32    0x{pack_crc32:08X}UL\n\n")
        f.write("#define SPR_W              28u\n")
        f.write("#define SPR_H              34u\n")
        f.write("#define SPR_STRIDE         14u\n")
        f.write("#define SPR_FRAME_BYTES    476u\n")
        f.write("#define PROP_W             16u\n")
        f.write("#define PROP_H             16u\n")
        f.write("#define PROP_STRIDE        8u\n")
        f.write("#define PROP_FRAME_BYTES   128u\n")
        f.write("#define TITLE_W            112u\n")
        f.write("#define TITLE_H            32u\n")
        f.write("#define TITLE_STRIDE       56u\n")
        f.write("#define BG_MAP_W           32u\n")
        f.write("#define BG_MAP_H           4u\n")
        f.write("#define FG_MAP_W           128u\n")
        f.write("#define FG_MAP_H           10u\n")
        f.write("#define FG_MAP_OFF         128u\n\n")

        for cname, (off, length) in meta.items():
            f.write(f"#define PK_OFF_{cname:<16s} {off}UL\n")
            f.write(f"#define PK_LEN_{cname:<16s} {length}UL\n")
        f.write("\n")

        f.write("/* 4 x 16-color Uzebox BBGGGRRR palettes: 0=Title, 1=Warehouse, 2=Docks, 3=Boss */\n")
        all_pals = [c for p in ALL_PALETTES for c in p]
        f.write(f"static const uint8_t g_sor3_palettes[{len(all_pals)}] PROGMEM = {{\n")
        for i in range(0, len(all_pals), 16):
            f.write("    " + ", ".join(f"0x{b:02X}" for b in all_pals[i:i + 16]) + ",\n")
        f.write("};\n\n")

        # SFX sample table (offset relative to flash_base, byte_len)
        f.write(f"#define NUM_SOR3_SFX {len(sfx_list)}u\n")
        f.write("static const uint32_t g_sfx_off[NUM_SOR3_SFX] PROGMEM = {\n    ")
        f.write(", ".join(f"PK_OFF_SFX_{n}" for n, _ in sfx_list) + "\n};\n")
        f.write("static const uint16_t g_sfx_len[NUM_SOR3_SFX] PROGMEM = {\n    ")
        f.write(", ".join(f"{len(d)}u" for _, d in sfx_list) + "\n};\n\n")
        f.write("#endif\n")

    # ---- 7. Save Visual Preview PNGs for immediate inspection ----
    # Sprites preview: 4 heroes (14 frames each) + Galsia(5)/Donovan(5)/Signal(6) + Shiva(11)
    all_rows = [
        hero_previews["AXEL"],
        hero_previews["BLAZE"],
        hero_previews["SKATE"],
        hero_previews["ZAN"],
        gal_p + don_p,
        sig_p,
        shiva_p,
    ]
    max_cols = max(len(r) for r in all_rows)
    sp_im = Image.new("RGB", (max_cols * 30, len(all_rows) * 36), PAL_RGB[0])
    spx = sp_im.load()
    for ri, row in enumerate(all_rows):
        for ci, qpix in enumerate(row):
            gx, gy = ci * 30 + 1, ri * 36 + 1
            for y in range(34):
                for x in range(28):
                    c = qpix[y * 28 + x]
                    if c:
                        spx[gx + x, gy + y] = PAL_RGB[c]
    sp_im.save(os.path.join(OUT_DIR, "preview_sprites.png"))

    # Props + Title preview
    pr_im = Image.new("RGB", (16 * 18, 18 + 36), PAL_RGB[0])
    ppx = pr_im.load()
    for ci, p in enumerate(props_previews):
        for y in range(16):
            for x in range(16):
                c = p[y * 16 + x]
                if c:
                    ppx[ci * 18 + 1 + x, 1 + y] = PAL_RGB[c]
    for y in range(32):
        for x in range(112):
            c = title_pix[y * 112 + x]
            if c:
                ppx[4 + x, 20 + y] = PAL_RGB[c]
    pr_im.save(os.path.join(OUT_DIR, "preview_props_title.png"))

    # Stage 1 full 1024x80 preview!
    st_im = Image.new("RGB", (128 * 8, 10 * 8), PAL_RGB[0])
    stpx = st_im.load()
    for ty in range(10):
        for tx in range(128):
            tid = fg_map[ty * 128 + tx]
            # Draw parallax underneath if tile==0 or has transparent pixels
            bgt = bg_map[(ty % 4) * 32 + (tx % 32)] if ty < 4 else 0
            for y in range(8):
                for x in range(8):
                    b_fg = tiles_blob[tid * 32 + y * 4 + (x >> 1)]
                    c_fg = (b_fg >> 4) if (x & 1) == 0 else (b_fg & 0xF)
                    if c_fg == 0 and ty < 4:
                        b_bg = tiles_blob[bgt * 32 + y * 4 + (x >> 1)]
                        c_fg = (b_bg >> 4) if (x & 1) == 0 else (b_bg & 0xF)
                    stpx[tx * 8 + x, ty * 8 + y] = PAL_RGB[c_fg]
    st_im.save(os.path.join(OUT_DIR, "preview_stage1.png"))

    print(f"Built {pack_path}: {full_len} bytes ({full_len // 512} SD sectors), CRC32=0x{pack_crc32:08X}")
    print(f"Generated {hdr_path}")
    for k, (o, l) in meta.items():
        print(f"  {k:<16s}: off={o:6d} len={l:6d}")


if __name__ == "__main__":
    main()
