#!/usr/bin/env python3
"""Generate 256-color RGB332 Duke 3D-inspired urban textures, flats, L.A. Night
City parallax skybox, 8-band distance-fog LUT, 3D billboards, 5 first-person
Duke weapons, 14 4-bit IMA ADPCM SFX clips, and 5 seamless looping 90s
action-rock / industrial IMA ADPCM music tracks for UzeDuke!"""
from __future__ import annotations

import math
import random
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_ASSETS = ROOT / "coproc" / "duke_assets_data.h"
OUT_SFX = ROOT / "coproc" / "duke_sfx_data.h"
OUT_MUS_DIR = ROOT / "music_adpcm"


def rgb332(r: int, g: int, b: int) -> int:
    r3 = max(0, min(7, (r * 7 + 127) // 255))
    g3 = max(0, min(7, (g * 7 + 127) // 255))
    b2 = max(0, min(3, (b * 3 + 127) // 255))
    return (b2 << 6) | (g3 << 3) | r3


# Master 16-color L.A. Night / Hollywood Holocaust palette (RGB tuples)
# Index 0 is transparent for billboards / darkest shadow for walls
PAL16_RGB = [
    (12,  12,  18),   #  0: Deep night black / transparent key
    (44,  46,  54),   #  1: Dark asphalt / shadow steel
    (82,  86,  96),   #  2: Urban concrete grey
    (132, 136, 146),  #  3: Light concrete / silver metal
    (206, 212, 224),  #  4: Bright steel / specular white
    (96,  42,  32),   #  5: Dark alley brick / wood
    (152, 68,  44),   #  6: Warm Hollywood brick / crate tan
    (138, 22,  28),   #  7: Crimson theater velvet / blood
    (220, 44,  38),   #  8: Bright neon red / fire
    (244, 152, 32),   #  9: Golden marquee / hazard amber
    (252, 232, 84),   # 10: Bright neon yellow / muzzle flash
    (24,  78,  136),  # 11: Deep bathroom tile / night blue
    (44,  156, 216),  # 12: Mirror cyan / neon blue
    (112, 224, 248),  # 13: Bright mirror highlight / sky glow
    (36,  148, 64),   # 14: Alien green / medipack / shrinker
    (148, 44,  168),  # 15: Hollywood neon magenta / night sky glow
]


# High-contrast 4-shade grayscale mapping for PAL16_RGB indices (0..3)
# 0 = pure black / transparent key, 1 = dark charcoal, 2 = bright silver, 3 = crisp white
PAL16_TO_GRAY2 = [
    0,  #  0: Deep night black / transparent key
    1,  #  1: Dark asphalt / shadow steel
    2,  #  2: Urban concrete grey
    2,  #  3: Light concrete / silver metal
    3,  #  4: Bright steel / specular white
    1,  #  5: Dark alley brick / wood
    2,  #  6: Warm Hollywood brick / crate tan
    1,  #  7: Crimson theater velvet
    3,  #  8: Bright neon red / fire
    3,  #  9: Golden marquee / hazard amber
    3,  # 10: Bright neon yellow / muzzle flash
    1,  # 11: Deep bathroom tile / night blue
    2,  # 12: Mirror cyan / neon blue
    3,  # 13: Bright mirror highlight / sky glow
    2,  # 14: Alien green / medipack
    3,  # 15: Hollywood neon magenta
]


def make_fog_lut() -> list[int]:
    """8 distance-fog bands x 16 grayscale shades (0..3) for COPROC_PORTAL_OUT_FB_SOLID."""
    lut = []
    for band in range(8):
        scale = 0.25 + 0.75 * (band / 7.0)
        for idx, (r, g, b) in enumerate(PAL16_RGB):
            if idx == 0:
                lut.append(0)
            else:
                lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0
                s = min(1.0, lum * scale + (0.22 if idx in (4, 8, 9, 10, 13, 15) else 0.08))
                q = 1 if s < 0.36 else (2 if s < 0.68 else 3)
                lut.append(q)
    return lut


def pack_col_major_2bpp(grid: list[list[int]]) -> bytes:
    """Pack WxH indices column-major as 2bpp MSB-first (4 vertical pixels per byte)."""
    h = len(grid)
    w = len(grid[0])
    out = bytearray()
    for x in range(w):
        for y in range(0, h, 4):
            p0 = PAL16_TO_GRAY2[grid[y][x] & 0x0F]
            p1 = PAL16_TO_GRAY2[grid[y + 1][x] & 0x0F]
            p2 = PAL16_TO_GRAY2[grid[y + 2][x] & 0x0F]
            p3 = PAL16_TO_GRAY2[grid[y + 3][x] & 0x0F]
            out.append((p0 << 6) | (p1 << 4) | (p2 << 2) | p3)
    return bytes(out)


def pack_row_major_2bpp(grid: list[list[int]]) -> bytes:
    """Pack WxH indices row-major as 2bpp MSB-first (4 horizontal pixels per byte)."""
    out = bytearray()
    for row in grid:
        for x in range(0, len(row), 4):
            p0 = PAL16_TO_GRAY2[row[x] & 0x0F]
            p1 = PAL16_TO_GRAY2[row[x + 1] & 0x0F]
            p2 = PAL16_TO_GRAY2[row[x + 2] & 0x0F]
            p3 = PAL16_TO_GRAY2[row[x + 3] & 0x0F]
            out.append((p0 << 6) | (p1 << 4) | (p2 << 2) | p3)
    return bytes(out)


def pack_col_major_4bpp(grid: list[list[int]]) -> bytes:
    return pack_col_major_2bpp(grid)


def pack_row_major_4bpp(grid: list[list[int]]) -> bytes:
    """Pack WxH 4-bit indices row-major (used for 28x24 weapon sprites)."""
    out = bytearray()
    for row in grid:
        for x in range(0, len(row), 2):
            out.append(((row[x] & 0x0F) << 4) | (row[x + 1] & 0x0F))
    return bytes(out)


def gen_wall_textures() -> bytes:
    """20 x 16x16 4bpp column-major textures (16 walls + 4 billboards = 2,560 B)."""
    rng = random.Random(19960129)  # Duke Nukem 3D release date seed!
    blob = bytearray()

    def make_grid(fn) -> list[list[int]]:
        return [[fn(x, y) for x in range(16)] for y in range(16)]

    # 0: TEX_CONCRETE - urban concrete panels with expansion seams & weathering
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 1 if (y in (0, 8) or x in (0, 15))
        else (3 if (y in (1, 9) and x % 3 != 0)
              else (2 if ((x * 7 + y * 13) & 7) > 1 else 1))))

    # 1: TEX_BRICK - red/brown Hollywood brick masonry with mortar lines
    def f_brick(x, y):
        if y % 4 == 0:
            return 1
        off = 4 if ((y // 4) & 1) else 0
        if (x + off) % 8 == 0:
            return 1
        return 6 if ((x + y * 3) % 5) < 3 else 5
    blob += pack_col_major_4bpp(make_grid(f_brick))

    # 2: TEX_NEON - Hollywood cinema neon marquee & glowing trim
    def f_neon(x, y):
        if y in (2, 3):
            return 10 if (x % 3 != 0) else 9
        if y in (6, 7):
            return 15 if ((x + y) & 1) else 8
        if y in (11, 12):
            return 13 if (x % 4 < 2) else 12
        return 1 if (x == 0 or y in (0, 15)) else 2
    blob += pack_col_major_4bpp(make_grid(f_neon))

    # 3: TEX_THEATER - crimson plush cinema wall with gold trim wainscot
    def f_theater(x, y):
        if y in (0, 1, 12, 13):
            return 9 if ((x + y) & 1) else 6
        if y >= 14:
            return 5
        return 8 if (x % 4 == 1) else 7
    blob += pack_col_major_4bpp(make_grid(f_theater))

    # 4: TEX_BATH_TILE - glazed blue/white bathroom tiles
    def f_bath(x, y):
        if x % 4 == 0 or y % 4 == 0:
            return 1
        return 12 if (((x // 4) + (y // 4)) & 1) else 4
    blob += pack_col_major_4bpp(make_grid(f_bath))

    # 5: TEX_DOOR - heavy ribbed steel Duke blast door with hazard bar
    def f_door(x, y):
        if x in (0, 1, 14, 15) or y in (0, 15):
            return 1
        if y in (7, 8):
            return 9 if ((x // 2) & 1) else 1
        if x in (7, 8):
            return 1
        return 3 if (y % 3 == 1) else 2
    blob += pack_col_major_4bpp(make_grid(f_door))

    # 6: TEX_DOORTRAK - dark vertical ribbed door jamb
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 1 if (x % 4 == 0) else (3 if (y % 4 == 0) else 2)))

    # 7: TEX_STEP - concrete curb / bronze stair riser
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 9 if (y in (0, 1) and (x // 2) % 2 == 0)
        else (3 if y < 4 else (2 if y < 12 else 1))))

    # 8: TEX_MIRROR - sleek cyan/silver reflective mirror glass with diagonal sheen
    def f_mirror(x, y):
        if x in (0, 15) or y in (0, 15):
            return 3
        d = (x + y) % 16
        if d in (5, 6):
            return 4
        if d in (4, 7, 11):
            return 13
        return 12 if ((x ^ y) & 1) else 11
    blob += pack_col_major_4bpp(make_grid(f_mirror))

    # 9: TEX_VENT - industrial metal air vent louvers
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 3 if (x in (0, 15) or y in (0, 15))
        else (1 if (y % 3 == 0) else (2 if (y % 3 == 1) else 0))))

    # 10: TEX_LIFT - yellow & black diagonal hazard stripes
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 1 if (y in (0, 15))
        else (10 if (((x + y) // 3) & 1) else (1 if ((x + y) % 3 != 0) else 9))))

    # 11: TEX_SCREEN - glowing security monitor / cinema projection panel
    def f_screen(x, y):
        if x in (0, 1, 14, 15) or y in (0, 1, 14, 15):
            return 2
        if x in (2, 13) or y in (2, 13):
            return 1
        if y % 2 == 0:
            return 14 if (3 <= x <= 12 and y in (6, 8)) else 11
        return 12 if ((x + y) % 3 == 0) else 1
    blob += pack_col_major_4bpp(make_grid(f_screen))

    # 12: TEX_CRATE - stenciled wooden cargo crate with diagonal brace
    def f_crate(x, y):
        if x in (0, 1, 14, 15) or y in (0, 1, 14, 15):
            return 5
        if abs(x - y) <= 1 or abs(x + y - 15) <= 1:
            return 9
        return 6 if (y % 3 != 0) else 5
    blob += pack_col_major_4bpp(make_grid(f_crate))

    # 13: TEX_SUPPORT - riveted dark steel I-beam girder
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 3 if (x in (2, 13) and y % 4 == 1)
        else (2 if (3 <= x <= 12) else 1)))

    # 14: TEX_ROOFWALL - weathered rooftop concrete parapet
    blob += pack_col_major_4bpp(make_grid(
        lambda x, y: 3 if y < 2 else (1 if y == 2 else (2 if ((x * 5 + y * 11) & 3) else 1))))

    # 15: TEX_WINDOW - illuminated L.A. skyscraper office window facade
    def f_window(x, y):
        if x in (0, 7, 8, 15) or y in (0, 7, 8, 15):
            return 1
        if y in (1, 9):
            return 2
        lit = ((x // 8) + (y // 8)) % 2 == 0
        return (10 if y % 3 == 0 else 9) if lit else 11
    blob += pack_col_major_4bpp(make_grid(f_window))

    # --- 4 x 16x16 4bpp 3D Billboards (IDs 16..19; index 0 = transparent) ---
    # 16: BB_PLAYER - Duke action hero (blond flattop, shades, red tank/muscles, blue jeans, boots)
    bb_duke = [
        "000000AAAA000000",
        "00000AAAAAA00000",
        "0000099999900000",
        "0000091191100000",
        "0000009999000000",
        "0000998888990000",
        "0009988888899000",
        "0009988778899000",
        "0000988888890000",
        "0000011991100000",
        "00000BBCCBB00000",
        "00000BB00BB00000",
        "00000BB00BB00000",
        "00000BB00BB00000",
        "0000111001110000",
        "0000111001110000",
    ]
    blob += pack_col_major_4bpp([[int(c, 16) for c in row] for row in bb_duke])

    # 17: BB_PICKUP - glowing Nuke / tactical supply crate with green/gold emblem
    bb_pick = [
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
        "0000111111110000",
        "0001444444441000",
        "000133A99A331000",
        "00013AEEEEA31000",
        "000139E44E931000",
        "000139E44E931000",
        "00013AEEEEA31000",
        "000133A99A331000",
        "0001222222221000",
        "0000111111110000",
        "0000000000000000",
        "0000000000000000",
    ]
    blob += pack_col_major_4bpp([[int(c, 16) for c in row] for row in bb_pick])

    # 18: BB_PROJ - glowing RPG rocket / plasma orb
    bb_proj = [
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
        "0000008888000000",
        "0000089AA9800000",
        "000089A44A980000",
        "00089A4444A98000",
        "00089A4444A98000",
        "000089A44A980000",
        "0000089AA9800000",
        "0000008888000000",
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
        "0000000000000000",
    ]
    blob += pack_col_major_4bpp([[int(c, 16) for c in row] for row in bb_proj])

    # 19: BB_EXPLODE - fiery explosion / gib burst
    bb_exp = [
        "0000008008000000",
        "0008009889008000",
        "0009889AA9889000",
        "08899AA44AA99880",
        "009AA44AA44AA900",
        "089A44AAAA44A980",
        "89AA4AA44AA4AA98",
        "09AA4A4444A4AA90",
        "09AA4A4444A4AA90",
        "89AA4AA44AA4AA98",
        "089A44AAAA44A980",
        "009AA44AA44AA900",
        "08899AA44AA99880",
        "0009889AA9889000",
        "0008009889008000",
        "0000008008000000",
    ]
    blob += pack_col_major_4bpp([[int(c, 16) for c in row] for row in bb_exp])

    assert len(blob) == 20 * 64
    return bytes(blob)


def gen_flats() -> bytes:
    """12 x 8x8 4bpp floor/ceiling flats (384 B total!)."""
    blob = bytearray()

    def make8(fn) -> bytes:
        g = [[fn(x, y) for x in range(8)] for y in range(8)]
        return pack_row_major_2bpp(g)

    # 0: FLAT_ASPHALT (dark street with faint yellow lane dash)
    blob += make8(lambda x, y: 9 if (x == 3 and y < 4) else (2 if ((x * 3 + y * 5) & 7) == 0 else 1))
    # 1: FLAT_SIDEWALK (concrete tile)
    blob += make8(lambda x, y: 1 if (x == 0 or y == 0) else (3 if (x == 1 or y == 1) else 2))
    # 2: FLAT_CARPET (crimson cinema carpet with gold diamond)
    blob += make8(lambda x, y: 9 if ((x + y) % 8 == 4 and abs(x - y) <= 2) else (8 if ((x ^ y) & 1) else 7))
    # 3: FLAT_BATH (checkered bathroom tile)
    blob += make8(lambda x, y: 12 if (((x >> 2) ^ (y >> 2)) & 1) else 4)
    # 4: FLAT_METAL (diamond plate)
    blob += make8(lambda x, y: 3 if ((x + y) % 4 == 0) else (2 if ((x - y) % 4 == 0) else 1))
    # 5: FLAT_ROOF (rooftop gravel)
    blob += make8(lambda x, y: 2 if ((x * 5 + y * 3) & 3) else 1)
    # 6: FLAT_CEIL_LIT (fluorescent ceiling fixture)
    blob += make8(lambda x, y: 4 if (2 <= x <= 5 and 2 <= y <= 5) else (3 if (x in (1, 6) or y in (1, 6)) else 2))
    # 7: FLAT_DOOR_CL (dark ribbed underside)
    blob += make8(lambda x, y: 2 if (y & 1) else 1)
    # 8: FLAT_LIFT_TOP (hazard deck)
    blob += make8(lambda x, y: 10 if (((x + y) >> 1) & 1) else 1)
    # 9: FLAT_STEP_TOP (wood stage / stair tread)
    blob += make8(lambda x, y: 5 if (y in (0, 4)) else 6)
    # 10: FLAT_WATER (shimmering blue water)
    blob += make8(lambda x, y: 13 if ((x + y * 2) % 7 == 0) else (12 if ((x + y) & 1) else 11))
    # 11: FLAT_DARK_CL (shadow industrial ceiling)
    blob += make8(lambda x, y: 1 if (x == 0 or y == 0) else 0)

    assert len(blob) == 12 * 16
    return bytes(blob)


def gen_skybox() -> bytes:
    """32x32 4bpp column-major L.A. Night City / Hollywood Skyline parallax skybox (512 B)."""
    # Building heights across 32 columns
    bldg_h = [18, 18, 22, 22, 22, 16, 14, 24, 24, 24, 20, 15, 19, 19, 13, 13,
              21, 21, 25, 25, 25, 17, 17, 15, 23, 23, 18, 14, 16, 16, 20, 20]
    grid = [[0] * 32 for _ in range(32)]
    for x in range(32):
        top_y = 32 - bldg_h[x]
        for y in range(32):
            if y < top_y:
                # Night sky gradient: deep black -> midnight blue -> neon magenta horizon haze
                if y < 6:
                    c = 4 if ((x * 11 + y * 7) % 19 == 0) else 0
                elif y < 12:
                    c = 13 if ((x * 13 + y * 5) % 23 == 0) else (11 if ((x + y) & 1) else 0)
                elif y < 17:
                    c = 11
                else:
                    c = 15 if ((x + y) & 1) else 11
            else:
                # Skyscraper silhouette with glowing golden/cyan/neon office windows!
                if y == top_y:
                    c = 15 if (x % 6 == 0) else 1
                elif (y - top_y) % 2 == 1 and (x % 2 == 1):
                    h = (x * 7 + y * 13) & 15
                    if h < 4:
                        c = 10
                    elif h < 7:
                        c = 9
                    elif h < 9:
                        c = 12
                    else:
                        c = 1
                else:
                    c = 1 if (y < 29) else 0
            grid[y][x] = c
    data = pack_col_major_4bpp(grid)
    assert len(data) == 256
    return data


def gen_weapons() -> tuple[list[bytes], list[int]]:
    """5 first-person Duke weapons (28x24 stored 4bpp = 336 B each in Flash, 672 B 8bpp in ESP)."""
    w, h = 28, 24
    weapons = []

    def blank():
        return [[0] * w for _ in range(h)]

    def rect(g, x0, y0, x1, y1, col):
        for y in range(max(0, y0), min(h, y1)):
            for x in range(max(0, x0), min(w, x1)):
                g[y][x] = col

    # 0: Tactical Pistol (M1911)
    g = blank()
    rect(g, 11, 5, 17, 13, 2)
    rect(g, 12, 4, 16, 12, 3)
    rect(g, 13, 4, 15, 7, 4)
    rect(g, 13, 5, 15, 6, 1)  # rear sight
    rect(g, 10, 12, 18, 24, 1)
    rect(g, 11, 13, 17, 23, 5)  # wooden grip / gloved hand
    rect(g, 9, 16, 19, 24, 6)   # hands
    weapons.append(pack_row_major_4bpp(g))

    # 1: Pump Shotgun (iconic chrome/steel barrel + dark wood pump)
    g = blank()
    rect(g, 11, 2, 17, 14, 1)
    rect(g, 12, 2, 16, 13, 3)
    rect(g, 13, 2, 15, 12, 4)   # gleaming chrome top
    rect(g, 10, 11, 18, 17, 5)  # forend pump
    rect(g, 11, 12, 17, 16, 6)
    rect(g, 9, 17, 19, 24, 2)
    rect(g, 11, 18, 17, 24, 1)
    weapons.append(pack_row_major_4bpp(g))

    # 2: Ripper Triple-Barrel Chaingun
    g = blank()
    for bx in (7, 12, 17):
        rect(g, bx, 3, bx + 4, 14, 1)
        rect(g, bx + 1, 3, bx + 3, 13, 3)
        rect(g, bx + 1, 3, bx + 2, 12, 4)
    rect(g, 6, 8, 22, 10, 9)    # barrel clamp band
    rect(g, 6, 13, 22, 24, 2)   # heavy receiver
    rect(g, 8, 15, 20, 22, 1)
    rect(g, 10, 16, 18, 20, 9)  # brass ammo belt!
    weapons.append(pack_row_major_4bpp(g))

    # 3: RPG Rocket Launcher
    g = blank()
    rect(g, 8, 3, 20, 15, 1)
    rect(g, 9, 4, 19, 14, 14)   # olive military tube
    rect(g, 11, 5, 17, 12, 3)   # steel bore
    rect(g, 12, 6, 16, 10, 8)   # crimson RPG warhead tip!
    rect(g, 13, 6, 15, 8, 10)   # warhead nose highlight
    rect(g, 7, 14, 21, 24, 2)   # launcher mount
    rect(g, 10, 16, 18, 24, 1)
    weapons.append(pack_row_major_4bpp(g))

    # 4: Shrinker / Alien Plasma Railgun
    g = blank()
    rect(g, 9, 4, 19, 16, 1)
    rect(g, 10, 5, 18, 15, 15)  # purple alien chassis
    rect(g, 11, 2, 17, 10, 12)  # cyan emitter rails
    rect(g, 12, 3, 16, 11, 13)  # bright glowing core
    rect(g, 13, 4, 15, 9, 14)   # emerald shrinker crystal!
    rect(g, 8, 15, 20, 24, 2)
    rect(g, 10, 17, 18, 24, 9)  # golden trim
    weapons.append(pack_row_major_4bpp(g))

    # 16-entry weapon shade LUT for COPROC_FMT_2BPP:
    # 0 = transparent key, 4 = opaque pure black outline (4 & 3 == 0!), 1..3 = grayscale shades
    pal2 = [0] + [(4 if idx == 1 else PAL16_TO_GRAY2[idx]) for idx in range(1, 16)]
    return weapons, pal2


# =========================================================================
# 4-Bit IMA ADPCM Encoder (matches duke_audio.c bit-for-bit!)
# =========================================================================
IMA_IDX_DELTA = [-1, -1, -1, -1, 2, 4, 6, 8]
IMA_STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]


def encode_ima_adpcm(samples_f: list[float]) -> tuple[bytes, int]:
    """Encode normalized [-1, 1] PCM into nibble-packed 4-bit IMA ADPCM (hi nibble first)."""
    pred = 0
    idx = 0
    nibbles = []
    for s in samples_f:
        val = max(-32768, min(32767, int(round(s * 28000.0))))
        step = IMA_STEPS[idx]
        diff = val - pred
        code = 0
        if diff < 0:
            code = 8
            diff = -diff
        vpdiff = step >> 3
        if diff >= step:
            code |= 4
            diff -= step
            vpdiff += step
        if diff >= (step >> 1):
            code |= 2
            diff -= (step >> 1)
            vpdiff += (step >> 1)
        if diff >= (step >> 2):
            code |= 1
            vpdiff += (step >> 2)
        if code & 8:
            pred = max(-32768, pred - vpdiff)
        else:
            pred = min(32767, pred + vpdiff)
        idx = max(0, min(88, idx + IMA_IDX_DELTA[code & 7]))
        nibbles.append(code)
    if len(nibbles) & 1:
        nibbles.append(0)
    out = bytearray()
    for i in range(0, len(nibbles), 2):
        out.append((nibbles[i] << 4) | nibbles[i + 1])
    return bytes(out), len(samples_f)


def gen_sfx_pack() -> tuple[list[tuple[int, int, int]], bytes]:
    """Generate 14 punchy procedural 4-bit IMA ADPCM SFX clips (~9 KiB total in Flash)."""
    rng = random.Random(42)
    sr_base = 15734.0

    def synth_sfx(dur_s: float, div: int, fn) -> tuple[bytes, int, int]:
        sr = sr_base / div
        n = max(16, int(dur_s * sr))
        pcm = []
        for i in range(n):
            t = i / sr
            env_fade = min(1.0, (n - 1 - i) / max(1.0, sr * 0.015))
            pcm.append(max(-1.0, min(1.0, fn(t, dur_s) * env_fade)))
        data, ns = encode_ima_adpcm(pcm)
        return data, ns, div

    clips = [
        # 0: Pistol / Chaingun crack
        synth_sfx(0.08, 3, lambda t, d: (rng.uniform(-1, 1) * 0.75 + math.sin(2 * math.pi * (420 - 2400 * t) * t) * 0.5) * math.exp(-t * 32)),
        # 1: Shotgun boom + pump click
        synth_sfx(0.19, 3, lambda t, d: (rng.uniform(-1, 1) * 0.9 + math.sin(2 * math.pi * (160 - 400 * t) * t) * 0.6) * math.exp(-t * 13) + (0.35 * rng.uniform(-1, 1) * math.exp(-abs(t - 0.14) * 65))),
        # 2: RPG rocket whoosh
        synth_sfx(0.20, 3, lambda t, d: (rng.uniform(-1, 1) * 0.65 + math.sin(2 * math.pi * (110 + 90 * t) * t) * 0.45) * math.exp(-t * 7)),
        # 3: Plasma / Shrinker zap
        synth_sfx(0.13, 3, lambda t, d: math.sin(2 * math.pi * (950 * math.exp(-t * 11) + 180) * t) * 0.8 * math.exp(-t * 10)),
        # 4: Explosion rumble
        synth_sfx(0.26, 3, lambda t, d: (rng.uniform(-1, 1) * 0.95 + math.sin(2 * math.pi * (85 * math.exp(-t * 4)) * t) * 0.75) * math.exp(-t * 7.5)),
        # 5: Pickup chime
        synth_sfx(0.12, 3, lambda t, d: (math.sin(2 * math.pi * (520 if t < 0.05 else 780) * t) * 0.75) * math.exp(-t * 9)),
        # 6: Door heavy pneumatic slide
        synth_sfx(0.17, 3, lambda t, d: (math.sin(2 * math.pi * (95 + 40 * math.sin(t * 25)) * t) * 0.55 + rng.uniform(-1, 1) * 0.35) * math.exp(-t * 6)),
        # 7: Lift hydraulic hum
        synth_sfx(0.17, 3, lambda t, d: (math.sin(2 * math.pi * (72 + 55 * t) * t) * 0.65 + rng.uniform(-1, 1) * 0.25) * math.exp(-t * 5.5)),
        # 8: Hurt grunt/thud
        synth_sfx(0.13, 3, lambda t, d: (math.sin(2 * math.pi * (190 - 450 * t) * t) * 0.7 + rng.uniform(-1, 1) * 0.4) * math.exp(-t * 16)),
        # 9: Kill / frag fanfare punch
        synth_sfx(0.18, 3, lambda t, d: (math.sin(2 * math.pi * (240 - 380 * t) * t) * 0.6 + rng.uniform(-1, 1) * 0.55) * math.exp(-t * 9)),
        # 10: Railgun / Devastator high-energy crack
        synth_sfx(0.19, 3, lambda t, d: (math.sin(2 * math.pi * (1400 * math.exp(-t * 8) + 220) * t) * 0.6 + rng.uniform(-1, 1) * 0.55) * math.exp(-t * 9)),
        # 11: Gib splat
        synth_sfx(0.14, 3, lambda t, d: (rng.uniform(-1, 1) * 0.8 * (0.5 + 0.5 * math.sin(t * 90))) * math.exp(-t * 12)),
        # 12: Jetpack thruster burst
        synth_sfx(0.12, 3, lambda t, d: (rng.uniform(-1, 1) * 0.6 + math.sin(2 * math.pi * 130 * t) * 0.35) * math.exp(-t * 8)),
        # 13: Security camera / viewscreen digital beep
        synth_sfx(0.09, 3, lambda t, d: (math.sin(2 * math.pi * (1040 if t < 0.04 else 1320) * t) * 0.65) * math.exp(-t * 14)),
    ]

    table = []
    blob = bytearray()
    for data, ns, div in clips:
        table.append((len(blob), ns, div))
        blob += data
    return table, bytes(blob)


def gen_music_tracks() -> None:
    """Synthesize 5 seamless-looping 90s action-rock / industrial IMA ADPCM tracks (5.245 kHz, div=3)."""
    OUT_MUS_DIR.mkdir(parents=True, exist_ok=True)
    sr = 15734.0 / 3.0  # 5244.67 Hz

    def note_hz(midi: int) -> float:
        return 440.0 * (2.0 ** ((midi - 69) / 12.0))

    def synth_track(bpm: float, bass_seq: list[int], lead_seq: list[int], bars: int = 8) -> bytes:
        beat_s = 60.0 / bpm
        step_s = beat_s / 4.0  # 16th note
        total_steps = bars * 16
        total_n = int(round(total_steps * step_s * sr))
        # Ensure even sample count and <= 65536 bytes (131072 samples)
        total_n = min(110000, total_n & ~1)
        rng = random.Random(int(bpm * 100))
        pcm = []
        for i in range(total_n):
            t = i / sr
            step_f = t / step_s
            step = int(step_f) % total_steps
            sub = step_f - int(step_f)
            b_note = bass_seq[step % len(bass_seq)]
            l_note = lead_seq[step % len(lead_seq)]

            val = 0.0
            if b_note > 0:
                f = note_hz(b_note)
                # Gritty overdrive bass/guitar riff
                ph = (t * f) % 1.0
                saw = (2.0 * ph - 1.0)
                sq = 1.0 if ph < 0.38 else -1.0
                env = math.exp(-sub * 2.8)
                val += (0.45 * saw + 0.35 * sq) * env * 0.48
            if l_note > 0:
                f = note_hz(l_note)
                ph = (t * f) % 1.0
                sq = 1.0 if ph < 0.25 else -1.0
                env = math.exp(-sub * 3.5)
                val += sq * env * 0.28

            # Industrial rock drums (kick on 0,6,8,10; snare on 4,12; hihat every 2)
            st16 = step % 16
            if st16 in (0, 6, 8, 10):
                kt = sub * step_s
                val += math.sin(2.0 * math.pi * (120.0 * math.exp(-kt * 25.0) + 42.0) * kt) * math.exp(-kt * 22.0) * 0.42
            if st16 in (4, 12):
                kt = sub * step_s
                val += rng.uniform(-1.0, 1.0) * math.exp(-kt * 32.0) * 0.34
            elif st16 % 2 == 0:
                kt = sub * step_s
                val += rng.uniform(-1.0, 1.0) * math.exp(-kt * 65.0) * 0.12

            # Soft clip + tiny fade at loop boundary for clickless wrap
            if i < 32:
                val *= i / 32.0
            elif i > total_n - 32:
                val *= (total_n - i) / 32.0
            pcm.append(max(-0.95, min(0.95, val)))
        data, _ = encode_ima_adpcm(pcm)
        return data

    # 5 original action-rock / synth-industrial tracks (distinct grooves & keys!)
    tracks = [
        # 0: Title — driving E-minor action-hero bass riff
        ("track_00_title.adpcm", 132.0,
         [40, 0, 40, 43, 40, 0, 45, 43, 40, 0, 40, 47, 45, 43, 42, 40],
         [64, 0, 67, 0, 71, 67, 64, 0, 62, 0, 64, 0, 67, 64, 62, 59], 6),
        # 1: E1L1 Hollywood — gritty D-minor urban rock groove
        ("track_01_hollywood.adpcm", 138.0,
         [38, 38, 0, 41, 38, 0, 43, 41, 38, 38, 45, 0, 43, 41, 40, 38],
         [62, 0, 65, 62, 69, 0, 67, 65, 62, 0, 60, 62, 65, 67, 69, 0], 8),
        # 2: Street/Alley — fast A-minor thrash pulse
        ("track_02_alley.adpcm", 148.0,
         [45, 45, 45, 0, 48, 45, 50, 48, 45, 45, 52, 0, 50, 48, 47, 45],
         [69, 72, 69, 0, 74, 72, 69, 67, 69, 0, 76, 74, 72, 71, 69, 0], 8),
        # 3: Arena — heavy C-minor cyber-metal
        ("track_03_arena.adpcm", 140.0,
         [36, 0, 36, 39, 43, 0, 41, 39, 36, 36, 46, 0, 43, 41, 39, 38],
         [60, 0, 63, 67, 70, 67, 63, 0, 65, 63, 60, 0, 67, 65, 63, 62], 8),
        # 4: Rooftop — dark F#-minor synthwave combat
        ("track_04_rooftop.adpcm", 136.0,
         [42, 42, 0, 45, 42, 47, 45, 0, 42, 42, 49, 47, 45, 44, 42, 40],
         [66, 0, 69, 73, 71, 69, 66, 0, 64, 66, 69, 0, 73, 71, 69, 68], 8),
    ]
    for fname, bpm, bass, lead, bars in tracks:
        data = synth_track(bpm, bass, lead, bars)
        (OUT_MUS_DIR / fname).write_bytes(data)
        print(f"  Generated {fname}: {len(data):,} bytes")


def fmt_c_bytes(name: str, data: bytes | list[int]) -> str:
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}u" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main() -> None:
    tex = gen_wall_textures()
    flats = gen_flats()
    sky = gen_skybox()
    fog = make_fog_lut()
    weapons, wpal = gen_weapons()

    assets_h = [
        "/* AUTO-GENERATED by tools/gen_uzeduke_assets.py - 256-color Duke assets */",
        "#ifndef UZEDUKE_ASSETS_DATA_H",
        "#define UZEDUKE_ASSETS_DATA_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#define PROGMEM",
        "#endif",
        "",
        f"#define DUKE_TEX_BYTES    {len(tex)}u",
        f"#define DUKE_FLAT_BYTES   {len(flats)}u",
        f"#define DUKE_SKY_BYTES    {len(sky)}u",
        f"#define DUKE_PAL_BYTES    {len(fog)}u",
        "#define DUKE_WEAPON_W     28u",
        "#define DUKE_WEAPON_H     24u",
        "#define DUKE_WEAPON_8BPP  (DUKE_WEAPON_W * DUKE_WEAPON_H)",
        "#define DUKE_WEAPON_4BPP  (DUKE_WEAPON_8BPP / 2u)",
        "#define DUKE_WEAPON_COUNT 5u",
        "",
        "#define DUKE_BB_PLAYER    16u",
        "#define DUKE_BB_PICKUP    17u",
        "#define DUKE_BB_PROJ      18u",
        "#define DUKE_BB_EXPLODE   19u",
        "",
        fmt_c_bytes("duke_wall_textures", tex),
        "",
        fmt_c_bytes("duke_flat_textures", flats),
        "",
        fmt_c_bytes("duke_sky_texture", sky),
        "",
        fmt_c_bytes("duke_fog_palette", fog),
        "",
        fmt_c_bytes("duke_weapon_pal16", wpal),
        "",
        f"static const uint8_t duke_weapons_4bpp[DUKE_WEAPON_COUNT][DUKE_WEAPON_4BPP] PROGMEM = {{",
    ]
    for wi, wb in enumerate(weapons):
        assets_h.append(f"    {{ /* weapon {wi} */")
        for i in range(0, len(wb), 16):
            chunk = ", ".join(f"0x{b:02X}u" for b in wb[i:i + 16])
            assets_h.append(f"        {chunk},")
        assets_h.append("    },")
    assets_h.append("};")
    assets_h.append("")
    assets_h.append("#endif /* UZEDUKE_ASSETS_DATA_H */")
    OUT_ASSETS.write_text("\n".join(assets_h) + "\n")
    print(f"Wrote {OUT_ASSETS} (tex={len(tex)}B, flats={len(flats)}B, sky={len(sky)}B, fog={len(fog)}B, weapons={len(weapons)*336}B)")

    sfx_tbl, sfx_blob = gen_sfx_pack()
    sfx_h = [
        "/* AUTO-GENERATED by tools/gen_uzeduke_assets.py - 4-bit IMA ADPCM SFX */",
        "#ifndef UZEDUKE_SFX_DATA_H",
        "#define UZEDUKE_SFX_DATA_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#define PROGMEM",
        "#endif",
        "",
        f"#define DUKE_SFX_PACK_COUNT {len(sfx_tbl)}u",
        "typedef struct { uint16_t offset; uint16_t num_samples; uint8_t div; } DukeSfxEntry;",
        f"static const DukeSfxEntry duke_sfx_table[DUKE_SFX_PACK_COUNT] PROGMEM = {{",
    ]
    for ofs, ns, div in sfx_tbl:
        sfx_h.append(f"    {{ {ofs}u, {ns}u, {div}u }},")
    sfx_h.append("};")
    sfx_h.append("")
    sfx_h.append(fmt_c_bytes("duke_sfx_adpcm", sfx_blob))
    sfx_h.append("")
    sfx_h.append("#endif /* UZEDUKE_SFX_DATA_H */")
    OUT_SFX.write_text("\n".join(sfx_h) + "\n")
    print(f"Wrote {OUT_SFX} ({len(sfx_tbl)} clips, {len(sfx_blob):,} bytes)")

    gen_music_tracks()


if __name__ == "__main__":
    main()
