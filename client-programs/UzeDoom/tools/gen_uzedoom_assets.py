#!/usr/bin/env python3
"""Generate UzeDoom's 256-color RGB332 palette LUT, 16x16 4bpp wall textures (16),
16x16 4bpp 3D billboard sprites (8), 16x16 4bpp floor/ceiling flats (12),
64x32 4bpp cylindrical Phobos parallax skybox, and 32x24 8bpp first-person weapons (5).

All packing matches custom-firmware/src/uzenet_coproc.c COPROC_CMD_PORTAL_RENDER:
  - Wall textures & billboard sprites (tex_slot): column-major (u * H + v), 4bpp MSB-first
  - Floor/ceiling flats (flat_slot): row-major (v * W + u), 4bpp MSB-first
  - Skybox (sky_slot): column-major (u * H + v), 4bpp MSB-first
  - Light LUT (pal_slot): 8 bands x 16 bytes (band 0 = brightest, band 7 = darkest)
  - Weapons (weapon_slot): row-major 32x24 8bpp RGB332 (0x00 = transparent)
"""

import math
from pathlib import Path


def rgb_to_rgb332(r: int, g: int, b: int) -> int:
    r3 = max(0, min(7, (r * 7 + 127) // 255))
    g3 = max(0, min(7, (g * 7 + 127) // 255))
    b2 = max(0, min(3, (b * 3 + 127) // 255))
    return r3 | (g3 << 3) | (b2 << 6)


# Base 16-color Doom palette (R, G, B, emissive_floor)
BASE_PAL = [
    (  0,   0,   0, 0.00),  # 0: transparent / void black
    ( 44,  48,  52, 0.15),  # 1: dark charcoal steel
    (104, 112, 120, 0.18),  # 2: industrial slate grey
    (184, 192, 200, 0.20),  # 3: bright concrete / steel highlight
    (188, 156, 112, 0.18),  # 4: STARTAN warm tan
    (132,  72,  40, 0.18),  # 5: rust / brown brick
    ( 44, 124,  40, 0.20),  # 6: Doom marine olive green
    ( 52, 232,  44, 0.65),  # 7: glowing toxic nukage emerald (emissive!)
    ( 36,  76, 188, 0.25),  # 8: E1M1 UAC carpet / tech blue
    ( 48, 220, 248, 0.70),  # 9: glowing plasma / CRT cyan (emissive!)
    (212,  32,  32, 0.35),  # 10: Doom crimson red
    (244, 120,  24, 0.65),  # 11: fireball / Phobos orange (emissive!)
    (252, 224,  48, 0.70),  # 12: gold / lamp / muzzle yellow (emissive!)
    (220, 156, 116, 0.22),  # 13: skin / peach
    ( 88,  56, 116, 0.45),  # 14: Phobos twilight purple
    (248, 248, 248, 0.55),  # 15: bright white highlight
]


def build_pal_lut() -> list[int]:
    lut = []
    for band in range(8):
        t = 1.0 - (band / 7.0) * 0.78  # 1.00 -> 0.22
        for idx, (r, g, b, em) in enumerate(BASE_PAL):
            if idx == 0:
                lut.append(0x00)
                continue
            s = max(t, em)
            col = rgb_to_rgb332(int(r * s), int(g * s), int(b * s))
            if col == 0:
                col = 1  # never accidentally turn non-black into 0
            lut.append(col)
    return lut


def pack_4bpp_col_major(grid: list[list[int]]) -> list[int]:
    """grid[y][x], returns column-major MSB-first 4bpp packed bytes."""
    h = len(grid)
    w = len(grid[0])
    nibbles = []
    for u in range(w):
        for v in range(h):
            nibbles.append(grid[v][u] & 0x0F)
    out = []
    for i in range(0, len(nibbles), 2):
        out.append(((nibbles[i] & 0x0F) << 4) | (nibbles[i + 1] & 0x0F))
    return out


def pack_4bpp_row_major(grid: list[list[int]]) -> list[int]:
    """grid[y][x], returns row-major MSB-first 4bpp packed bytes."""
    h = len(grid)
    w = len(grid[0])
    nibbles = []
    for v in range(h):
        for u in range(w):
            nibbles.append(grid[v][u] & 0x0F)
    out = []
    for i in range(0, len(nibbles), 2):
        out.append(((nibbles[i] & 0x0F) << 4) | (nibbles[i + 1] & 0x0F))
    return out


def make_grid(w: int, h: int, fill: int = 0) -> list[list[int]]:
    return [[fill for _ in range(w)] for _ in range(h)]


def hsh(x: int, y: int, seed: int) -> int:
    v = (x * 73856093) ^ (y * 19349663) ^ (seed * 83492791)
    return (v ^ (v >> 13)) & 0xFF


def gen_wall_textures() -> list[list[list[int]]]:
    texs = []

    # 0: TEX_STARTAN - Classic E1M1 tan paneled techbase wall
    g = make_grid(16, 16, 4)
    for y in range(16):
        for x in range(16):
            if y in (0, 15) or x in (0, 15):
                g[y][x] = 5
            elif y in (1, 8):
                g[y][x] = 3 if y == 1 else 1
            elif x == 8 and y > 1 and y < 15:
                g[y][x] = 5
            elif (x in (2, 13) and y in (3, 6, 10, 13)):
                g[y][x] = 1
            elif hsh(x, y, 1) < 36:
                g[y][x] = 5
            elif hsh(x, y, 2) < 28:
                g[y][x] = 3
    texs.append(g)

    # 1: TEX_STONE - Grey concrete stone blocks with mortar
    g = make_grid(16, 16, 2)
    for y in range(16):
        row = y // 4
        off = (row & 1) * 4
        for x in range(16):
            if (y % 4) == 0 or ((x + off) % 8) == 0:
                g[y][x] = 1
            elif (y % 4) == 1:
                g[y][x] = 3 if (hsh(x, y, 3) & 3) else 2
            elif hsh(x, y, 4) < 40:
                g[y][x] = 1
    texs.append(g)

    # 2: TEX_METAL - Dark ribbed industrial steel
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if y in (0, 7, 8, 15) or x in (0, 15):
                g[y][x] = 2
            elif (x % 4) == 1 and 2 <= y <= 13:
                g[y][x] = 2
            elif (x % 4) == 2 and y in (3, 12):
                g[y][x] = 3
            elif x == y or x == (15 - y):
                if 2 <= y <= 5 or 10 <= y <= 13:
                    g[y][x] = 2
    texs.append(g)

    # 3: TEX_COMP - Glowing cyan/blue UAC computer terminal wall
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                g[y][x] = 2
            elif 2 <= x <= 13 and 2 <= y <= 8:
                g[y][x] = 8
                if y in (3, 5, 7) and (x % 3 != 0):
                    g[y][x] = 9
                if y == 4 and x in (4, 5, 9, 10, 11):
                    g[y][x] = 7
            elif y in (10, 11) and x in (3, 4):
                g[y][x] = 10
            elif y in (10, 11) and x in (6, 7):
                g[y][x] = 12
            elif y in (10, 11) and x in (9, 10, 11, 12):
                g[y][x] = 9 if (x & 1) else 2
            elif y == 13 and 2 <= x <= 13:
                g[y][x] = 2
    texs.append(g)

    # 4: TEX_BROWN - Rugged brown canyon brick
    g = make_grid(16, 16, 5)
    for y in range(16):
        off = ((y // 4) & 1) * 4
        for x in range(16):
            if (y % 4) == 0 or ((x + off) % 8) == 0:
                g[y][x] = 1
            elif (y % 4) == 1:
                g[y][x] = 4 if hsh(x, y, 5) < 150 else 5
            elif hsh(x, y, 6) < 42:
                g[y][x] = 1
    texs.append(g)

    # 5: TEX_DOOR - Iconic ribbed metallic Doom security door
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if x in (0, 15):
                g[y][x] = 1
            elif x in (1, 14):
                g[y][x] = 3
            elif y in (0, 1, 14, 15):
                g[y][x] = 1
            elif y in (2, 13):
                g[y][x] = 12 if ((x >> 1) & 1) else 1
            elif x in (7, 8):
                g[y][x] = 1
            elif y in (6, 9) and 3 <= x <= 12:
                g[y][x] = 3
            elif y in (7, 8) and 4 <= x <= 11:
                g[y][x] = 10 if x in (5, 10) else 1
    texs.append(g)

    # 6: TEX_DOORTRAK - Vertical ribbed door jamb track
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if (y & 1) == 0:
                g[y][x] = 2 if (x & 3) != 0 else 1
            elif (x % 4) == 2:
                g[y][x] = 3
    texs.append(g)

    # 7: TEX_STEP - Bronze/steel stair riser trim
    g = make_grid(16, 16, 5)
    for y in range(16):
        for x in range(16):
            if y in (0, 1, 8, 9):
                g[y][x] = 4
            elif y in (2, 10):
                g[y][x] = 3
            elif y in (7, 15):
                g[y][x] = 1
            elif (x % 4) == 0:
                g[y][x] = 1
    texs.append(g)

    # 8: TEX_NUKAGE_W - Slime-stained stone wall
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if (y % 4) == 0:
                g[y][x] = 1
            drip = 9 + (hsh(x, 0, 11) % 6)
            if y >= drip:
                g[y][x] = 7 if ((x + y) & 1) else 6
            elif y >= drip - 2:
                g[y][x] = 6
    texs.append(g)

    # 9: TEX_PIPE - Industrial conduit pipes on grey plate
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if y in (3, 11):
                g[y][x] = 3
            elif y in (4, 12):
                g[y][x] = 2
            elif y in (5, 13):
                g[y][x] = 5
            elif x in (3, 12):
                g[y][x] = 2
            elif hsh(x, y, 9) < 30:
                g[y][x] = 2
    texs.append(g)

    # 10: TEX_LIFT - Yellow & black industrial hazard stripes
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if y in (0, 1, 14, 15):
                g[y][x] = 2
            elif ((x + y) & 4) != 0:
                g[y][x] = 12 if (y > 3 and y < 12) else 11
            else:
                g[y][x] = 1
    texs.append(g)

    # 11: TEX_RED_TECH - Crimson warning trim / exit room
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if y in (0, 15) or x in (0, 15):
                g[y][x] = 2
            elif y in (4, 5, 10, 11) and 2 <= x <= 13:
                g[y][x] = 10
            elif y in (6, 9) and 3 <= x <= 12:
                g[y][x] = 11
            elif y in (7, 8) and (x & 2):
                g[y][x] = 12
    texs.append(g)

    # 12: TEX_CRATE - Cargo crate
    g = make_grid(16, 16, 4)
    for y in range(16):
        for x in range(16):
            if x in (0, 1, 14, 15) or y in (0, 1, 14, 15):
                g[y][x] = 5
            elif x == y or x == (15 - y):
                g[y][x] = 5
            elif x in (2, 13) or y in (2, 13):
                g[y][x] = 1
    texs.append(g)

    # 13: TEX_SUPPORT - Dark vertical structural support girder
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if x in (1, 14):
                g[y][x] = 3
            elif x in (2, 6, 9, 13):
                g[y][x] = 2
            elif (y % 4) == 0 and 3 <= x <= 12:
                g[y][x] = 2
    texs.append(g)

    # 14: TEX_BRICK_GRY - Weathered dark grey bricks
    g = make_grid(16, 16, 2)
    for y in range(16):
        off = ((y // 4) & 1) * 3
        for x in range(16):
            if (y % 4) == 0 or ((x + off) % 6) == 0:
                g[y][x] = 1
            elif hsh(x, y, 14) < 55:
                g[y][x] = 1
            elif hsh(x, y, 15) < 35:
                g[y][x] = 3
    texs.append(g)

    # 15: TEX_WINDOW - Upper sky-frame metal lintel
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if y in (0, 14, 15):
                g[y][x] = 1
            elif y in (1, 13):
                g[y][x] = 3
            elif y in (7, 8):
                g[y][x] = 5
            elif (x % 4) == 0:
                g[y][x] = 1
    texs.append(g)

    return texs


def parse_ascii_sprite(rows: list[str]) -> list[list[int]]:
    ch_map = {
        '.': 0, '1': 1, '2': 2, '3': 3, '4': 4, '5': 5, '6': 6, '7': 7,
        '8': 8, '9': 9, 'A': 10, 'B': 11, 'C': 12, 'D': 13, 'E': 14, 'F': 15,
    }
    assert len(rows) == 16
    g = []
    for r in rows:
        assert len(r) == 16
        g.append([ch_map[c] for c in r])
    return g


def gen_billboard_sprites() -> list[list[list[int]]]:
    sprites = []

    # 16: SPR_MARINE_IDLE - Classic green Doom Marine
    sprites.append(parse_ascii_sprite([
        ".....666666.....",
        "....66666666....",
        "....61999916....",
        "....619FF916....",
        ".....666666.....",
        "...6663663666...",
        "..666666666666..",
        "..66D666666D66..",
        "..66D622226D66..",
        "...6161111616...",
        "....66666666....",
        "....666..666....",
        "....666..666....",
        "....555..555....",
        "...5555..5555...",
        "...1111..1111...",
    ]))

    # 17: SPR_MARINE_FIRE - Doom Marine firing with bright muzzle flash
    sprites.append(parse_ascii_sprite([
        ".....666666.....",
        "....66666666....",
        "....61999916....",
        "....619FF916....",
        ".....666666.....",
        "...6663663666...",
        "..666666CBB666..",
        "..66D66CFFCB66..",
        "..66D622CBB266..",
        "...6161111616...",
        "....66666666....",
        "....666..666....",
        "....666..666....",
        "....555..555....",
        "...5555..5555...",
        "...1111..1111...",
    ]))

    # 18: SPR_MARINE_HURT - Hit flash / bloodied marine
    sprites.append(parse_ascii_sprite([
        ".....AAAAAA.....",
        "....AA6666AA....",
        "....A1FFFF1A....",
        "....A1A99A1A....",
        ".....AAAAAA.....",
        "...AAAFFFFAAA...",
        "..AA66AAAA66AA..",
        "..AAFA6AA6AFAA..",
        "..AA6A2AA2A6AA..",
        "...A1A1111A1A...",
        "....AA6AA6AA....",
        "....A6A..A6A....",
        "....666..666....",
        "....555..555....",
        "...5555..5555...",
        "...1111..1111...",
    ]))

    # 19: SPR_MEDKIT - White UAC Medkit with red cross
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        ".....222222.....",
        "....21....12....",
        "..333333333333..",
        ".3FFFFFFFFFFFF3.",
        ".3FFFFFAAFFFFF3.",
        ".3FFFFFAAFFFFF3.",
        ".3FFFAAAAAAFFF3.",
        ".3FFFAAAAAAFFF3.",
        ".3FFFFFAAFFFFF3.",
        ".3FFFFFAAFFFFF3.",
        ".3FFFFFFFFFFFF3.",
        "..222222222222..",
        "..111111111111..",
        "................",
    ]))

    # 20: SPR_ARMOR - Green Security Armor vest
    sprites.append(parse_ascii_sprite([
        "................",
        "...666....666...",
        "..67766..66776..",
        "..676666666676..",
        "..666777777666..",
        "..667666666766..",
        "...6766FF6676...",
        "...6766666676...",
        "...6667777666...",
        "...6666666666...",
        "...6166666616...",
        "....66666666....",
        "....16666661....",
        ".....111111.....",
        "................",
        "................",
    ]))

    # 21: SPR_AMMO - Golden shells / bullet box
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "................",
        "................",
        "..555555555555..",
        ".54444444444445.",
        ".54CC1CC1CC1C45.",
        ".54BB1BB1BB1B45.",
        ".54444444444445.",
        ".55555555555555.",
        ".544CCCCCCCC445.",
        ".544BBBBBBBB445.",
        ".55555555555555.",
        "..111111111111..",
        "................",
        "................",
    ]))

    # 22: SPR_WEAPON - Weapon pickup
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "................",
        "................",
        "................",
        "......33333333..",
        "..5555222222222.",
        ".54445233332222.",
        ".5445112222111..",
        ".5551..111......",
        "..11............",
        "................",
        "................",
        "................",
        "................",
        "................",
    ]))

    # 23: SPR_PROJ - Glowing plasma/rocket fireball
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "......AAAA......",
        "....AABBBBAA....",
        "...ABBBCCBBBA...",
        "..ABBCCFFCCBBA..",
        "..ABCFFFFFFCBA..",
        "..ABCFFFFFFCBA..",
        "..ABBCCFFCCBBA..",
        "...ABBBCCBBBA...",
        "....AABBBBAA....",
        "......AAAA......",
        "................",
        "................",
        "................",
        "................",
    ]))

    # 24: SPR_SPARK - Bright hitscan wall impact spark burst
    sprites.append(parse_ascii_sprite([
        "................",
        ".......C........",
        "..B....C....B...",
        "...B...F...B....",
        "....C.CFC.C.....",
        ".....CFFFC......",
        "....CFFFFFC.....",
        ".CCFFFFFFFFFCC..",
        "....CFFFFFC.....",
        ".....CFFFC......",
        "....C.CFC.C.....",
        "...B...F...B....",
        "..B....C....B...",
        ".......C........",
        "................",
        "................",
    ]))

    # 25: SPR_PUFF - Classic Doom grey/white bullet impact smoke puff
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "......232.......",
        "....233F332.....",
        "...23FFFFF32....",
        "..23FFFFFFF32...",
        "..33FF333FF33...",
        "..23FFFFFFF32...",
        "...233FFF332....",
        "....2233322.....",
        ".....22222......",
        "................",
        "................",
        "................",
        "................",
        "................",
    ]))

    # 26: SPR_BLOOD - Crimson hitscan blood splatter on enemy hit
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "......A.........",
        "....AA.AA.......",
        "...AAAAAAA..A...",
        "..AAABAAAAA.....",
        "..AAAAAAAAA.....",
        "...AAAAAAA......",
        "....AAAAA.A.....",
        ".....AAA........",
        "...A..A.........",
        "................",
        "................",
        "................",
        "................",
        "................",
    ]))

    # 27: SPR_RAIL - Electric cyan/white railgun particle beam orb
    sprites.append(parse_ascii_sprite([
        "................",
        ".......9........",
        ".....89998......",
        "....899F998.....",
        "...89FFFFF98....",
        "..89FFFFFFF98...",
        "..99FFFFFFF99...",
        ".99FFFFFFFFF99..",
        "..99FFFFFFF99...",
        "..89FFFFFFF98...",
        "...89FFFFF98....",
        "....899F998.....",
        ".....89998......",
        ".......9........",
        "................",
        "................",
    ]))

    # 28: SPR_GIB - Chunky flying crimson/bone Doom gib chunk
    sprites.append(parse_ascii_sprite([
        "................",
        "................",
        "................",
        ".....15551......",
        "....15AAA51.....",
        "...15AAFFA51....",
        "...5AAADAA51....",
        "..15AAAAA5A51...",
        "..15A5AAA5AA1...",
        "...155AAAA51....",
        "....155AA51.....",
        ".....11551..A...",
        "....A..11.......",
        "................",
        "................",
        "................",
    ]))

    return sprites


def gen_flats() -> list[list[list[int]]]:
    flats = []

    # 0: FLAT_TILE_GRY - Grey concrete floor tiles
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if x in (0, 8) or y in (0, 8):
                g[y][x] = 1
            elif x in (1, 9) or y in (1, 9):
                g[y][x] = 3
            elif hsh(x, y, 20) < 32:
                g[y][x] = 1
    flats.append(g)

    # 1: FLAT_CARPET_B - Iconic E1M1 blue floor carpet!
    g = make_grid(16, 16, 8)
    for y in range(16):
        for x in range(16):
            if ((x ^ y) & 1) == 0 and hsh(x, y, 21) < 90:
                g[y][x] = 14
            elif x in (0, 15) or y in (0, 15):
                g[y][x] = 1
            elif hsh(x, y, 22) < 28:
                g[y][x] = 9
    flats.append(g)

    # 2: FLAT_CEIL_TEC - Grey paneled tech ceiling
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                g[y][x] = 2
            elif 3 <= x <= 12 and 3 <= y <= 12:
                g[y][x] = 2 if ((x + y) & 3) else 1
    flats.append(g)

    # 3: FLAT_NUKAGE - Glowing swirling emerald green acid!
    g = make_grid(16, 16, 6)
    for y in range(16):
        for x in range(16):
            v = math.sin(x * 0.7) + math.cos(y * 0.7) + math.sin((x + y) * 0.4)
            if v > 0.75:
                g[y][x] = 12
            elif v > -0.2:
                g[y][x] = 7
            else:
                g[y][x] = 6
    flats.append(g)

    # 4: FLAT_HEX_MTL - Dark steel grate floor
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if ((x + y) & 3) == 0 or ((x - y) & 3) == 0:
                g[y][x] = 2
            elif (x & 3) == 2 and (y & 3) == 2:
                g[y][x] = 3
    flats.append(g)

    # 5: FLAT_BROWN_FL - Outdoor brown dirt / rock
    g = make_grid(16, 16, 5)
    for y in range(16):
        for x in range(16):
            r = hsh(x, y, 25)
            if r < 60:
                g[y][x] = 1
            elif r > 185:
                g[y][x] = 4
    flats.append(g)

    # 6: FLAT_CEIL_LIT - Bright fluorescent ceiling light panel
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                g[y][x] = 1
            elif 4 <= x <= 11 and 4 <= y <= 11:
                g[y][x] = 15 if (5 <= x <= 10 and 5 <= y <= 10) else 12
    flats.append(g)

    # 7: FLAT_DOOR_CL - Dark ribbed door underside
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if (x & 2):
                g[y][x] = 2
    flats.append(g)

    # 8: FLAT_LIFT_TOP - Hazard steel lift platform
    g = make_grid(16, 16, 2)
    for y in range(16):
        for x in range(16):
            if x in (0, 1, 14, 15) or y in (0, 1, 14, 15):
                g[y][x] = 12 if ((x + y) & 2) else 1
            elif (x & 3) == 0 or (y & 3) == 0:
                g[y][x] = 1
    flats.append(g)

    # 9: FLAT_STEP_TOP - Concrete stair tread
    g = make_grid(16, 16, 4)
    for y in range(16):
        for x in range(16):
            if y in (0, 8):
                g[y][x] = 3
            elif y in (7, 15):
                g[y][x] = 5
            elif hsh(x, y, 29) < 40:
                g[y][x] = 5
    flats.append(g)

    # 10: FLAT_WATER - Rippling blue Doom courtyard water (FWATER)
    g = make_grid(16, 16, 8)
    for y in range(16):
        for x in range(16):
            v = math.sin(x * 0.78 + y * 0.35) + math.cos(y * 0.85 - x * 0.25)
            if v > 1.25:
                g[y][x] = 15  # bright white specular ripple glint
            elif v > 0.35:
                g[y][x] = 9   # bright cyan water crest
            elif v < -0.95:
                g[y][x] = 1   # deep water trough
            else:
                g[y][x] = 8   # rich cobalt water
    flats.append(g)

    # 11: FLAT_DARK_CL - Deep industrial ceiling
    g = make_grid(16, 16, 1)
    for y in range(16):
        for x in range(16):
            if x == 0 or y == 0:
                g[y][x] = 2
            elif hsh(x, y, 31) < 25:
                g[y][x] = 2
    flats.append(g)

    return flats


def gen_skybox_64x32() -> list[list[int]]:
    """Classic Phobos mountain range under crimson-indigo hazy sky + stars."""
    w, h = 64, 32
    g = make_grid(w, h, 14)
    for u in range(w):
        ang = (u / w) * 2.0 * math.pi
        # Layered jagged Phobos ridges
        far_ridge = int(17.0 - 4.5 * math.sin(ang * 2.0 + 0.3) - 2.5 * math.sin(ang * 5.0) - 1.5 * math.cos(ang * 9.0))
        near_ridge = int(22.0 - 3.5 * math.cos(ang * 3.0 - 0.5) - 2.0 * math.sin(ang * 7.0 + 1.1))
        for v in range(h):
            if v >= near_ridge:
                # Foreground dark craggy peaks
                g[v][u] = 1 if (v > near_ridge + 2 or ((u + v) & 1)) else 5
            elif v >= far_ridge:
                # Midground dusty brown-purple ridges
                g[v][u] = 5 if (v > far_ridge + 1) else 4
            else:
                # Atmospheric Martian sky gradient: zenith indigo -> crimson -> orange horizon
                if v < 5:
                    g[v][u] = 15 if hsh(u, v, 99) < 14 else (1 if v < 2 else 14)
                elif v < 10:
                    g[v][u] = 14 if ((u + v) & 1 or v < 8) else 10
                elif v < 14:
                    g[v][u] = 10 if (v < 12 or ((u + v) & 1)) else 11
                else:
                    g[v][u] = 11 if (v < 16 or (u & 1)) else 12
    return g


def gen_weapons_32x24_4bpp() -> tuple[list[int], list[list[int]]]:
    """6 classic first-person weapons (32x24, 4bpp indexed into 16-color weapon palette)."""
    # Exact 16-color weapon palette (0 = transparent)
    w_pal = [
        0x00,                       #  0: C_TR
        rgb_to_rgb332( 28,  28,  32),  #  1: C_BLK
        rgb_to_rgb332( 72,  76,  84),  #  2: C_DGRY
        rgb_to_rgb332(132, 140, 148),  #  3: C_MGRY
        rgb_to_rgb332(208, 216, 224),  #  4: C_LGRY
        rgb_to_rgb332(248, 248, 248),  #  5: C_WHT
        rgb_to_rgb332(148,  84,  40),  #  6: C_WOOD
        rgb_to_rgb332( 92,  48,  20),  #  7: C_DWD
        rgb_to_rgb332(224, 160, 120),  #  8: C_SKIN
        rgb_to_rgb332(168, 108,  76),  #  9: C_DSKN
        rgb_to_rgb332(116,  88,  60),  # 10: C_GLV
        rgb_to_rgb332(216, 176,  56),  # 11: C_BRS
        rgb_to_rgb332( 56, 112,  48),  # 12: C_OLV
        rgb_to_rgb332(212,  36,  32),  # 13: C_RED
        rgb_to_rgb332( 48, 228, 252),  # 14: C_CYN
        rgb_to_rgb332( 36,  92, 208),  # 15: C_BLU
    ]
    C_TR, C_BLK, C_DGRY, C_MGRY, C_LGRY, C_WHT, C_WOOD, C_DWD = range(8)
    C_SKIN, C_DSKN, C_GLV, C_BRS, C_OLV, C_RED, C_CYN, C_BLU = range(8, 16)

    def rect(buf, x0, y0, w, h, c):
        for y in range(max(0, y0), min(24, y0 + h)):
            for x in range(max(0, x0), min(32, x0 + w)):
                buf[y * 32 + x] = c

    def pack_4bpp(buf):
        out = []
        for i in range(0, len(buf), 2):
            out.append(((buf[i] & 0x0F) << 4) | (buf[i + 1] & 0x0F))
        return out

    weapons = []

    # 0: PISTOL
    b = [C_TR] * (32 * 24)
    rect(b, 13, 2, 6, 12, C_DGRY)
    rect(b, 14, 2, 4, 11, C_MGRY)
    rect(b, 15, 2, 2, 10, C_LGRY)
    rect(b, 15, 1, 2, 2, C_BLK)   # iron sight
    rect(b, 12, 10, 8, 5, C_BLK)  # slide rear
    rect(b, 13, 11, 6, 3, C_DGRY)
    rect(b, 10, 14, 12, 10, C_GLV)  # gloved hands
    rect(b, 11, 15, 10, 8, C_SKIN)
    rect(b, 12, 17, 8, 6, C_DSKN)
    rect(b, 14, 15, 4, 5, C_BLK)  # grip
    weapons.append(pack_4bpp(b))

    # 1: SHOTGUN
    b = [C_TR] * (32 * 24)
    rect(b, 13, 0, 6, 13, C_BLK)
    rect(b, 14, 0, 4, 12, C_DGRY)
    rect(b, 15, 0, 2, 11, C_LGRY)
    rect(b, 15, 0, 2, 1, C_WHT)    # bead sight
    rect(b, 11, 10, 10, 6, C_DWD)  # wooden pump forend
    rect(b, 12, 11, 8, 4, C_WOOD)
    rect(b, 12, 13, 8, 1, C_DWD)
    rect(b, 10, 16, 12, 8, C_BLK)  # receiver
    rect(b, 11, 17, 10, 6, C_DGRY)
    rect(b, 8, 18, 5, 6, C_SKIN)   # left support hand
    rect(b, 19, 18, 5, 6, C_GLV)   # right grip hand
    weapons.append(pack_4bpp(b))

    # 2: CHAINGUN
    b = [C_TR] * (32 * 24)
    # 4 rotary barrels + brass clamp bands
    for bx in (9, 13, 17, 21):
        rect(b, bx, 2, 3, 13, C_BLK)
        rect(b, bx + 1, 2, 1, 12, C_LGRY)
    rect(b, 8, 4, 16, 2, C_BRS)
    rect(b, 8, 10, 16, 2, C_BRS)
    rect(b, 7, 14, 18, 10, C_BLK)
    rect(b, 8, 15, 16, 8, C_DGRY)
    rect(b, 10, 16, 12, 5, C_MGRY)
    rect(b, 12, 17, 8, 3, C_BRS)   # ammo belt feed
    weapons.append(pack_4bpp(b))

    # 3: ROCKET LAUNCHER
    b = [C_TR] * (32 * 24)
    rect(b, 9, 1, 14, 16, C_BLK)
    rect(b, 10, 2, 12, 14, C_OLV)
    rect(b, 12, 2, 8, 13, C_DGRY)
    rect(b, 14, 3, 4, 10, C_MGRY)
    rect(b, 10, 5, 12, 2, C_RED)   # red warning stripe
    rect(b, 10, 11, 12, 2, C_RED)
    rect(b, 13, 1, 6, 3, C_BLK)    # warhead muzzle bore
    rect(b, 7, 16, 18, 8, C_DGRY)
    rect(b, 9, 17, 14, 7, C_BLK)
    rect(b, 12, 18, 8, 6, C_OLV)
    weapons.append(pack_4bpp(b))

    # 4: PLASMA RIFLE
    b = [C_TR] * (32 * 24)
    rect(b, 10, 2, 12, 14, C_BLK)
    rect(b, 11, 3, 10, 12, C_DGRY)
    # Glowing cyan plasma cooling coils!
    for cy in (4, 7, 10):
        rect(b, 12, cy, 8, 2, C_BLU)
        rect(b, 13, cy, 6, 1, C_CYN)
    rect(b, 14, 1, 4, 3, C_CYN)
    rect(b, 15, 1, 2, 2, C_WHT)
    rect(b, 8, 15, 16, 9, C_BLK)
    rect(b, 9, 16, 14, 8, C_DGRY)
    rect(b, 11, 17, 10, 5, C_MGRY)
    rect(b, 13, 18, 6, 3, C_CYN)
    weapons.append(pack_4bpp(b))

    # 5: RAILGUN / PARTICLE CANNON (twin parallel EM rails + glowing cyan-white core!)
    b = [C_TR] * (32 * 24)
    # Twin long heavy gunmetal electromagnetic rails
    rect(b, 8, 0, 5, 16, C_BLK)
    rect(b, 9, 0, 3, 15, C_DGRY)
    rect(b, 10, 0, 1, 14, C_LGRY)
    rect(b, 19, 0, 5, 16, C_BLK)
    rect(b, 20, 0, 3, 15, C_DGRY)
    rect(b, 21, 0, 1, 14, C_LGRY)
    # Central glowing particle beam accelerator channel
    rect(b, 13, 1, 6, 14, C_BLU)
    rect(b, 14, 1, 4, 14, C_CYN)
    rect(b, 15, 0, 2, 14, C_WHT)
    # Cross-mounted EM induction coil rings
    for cy in (3, 7, 11):
        rect(b, 8, cy, 16, 2, C_DGRY)
        rect(b, 9, cy, 14, 1, C_BRS)
        rect(b, 14, cy, 4, 2, C_CYN)
        rect(b, 15, cy, 2, 1, C_WHT)
    # Heavy accelerator breech + capacitor core
    rect(b, 6, 15, 20, 9, C_BLK)
    rect(b, 7, 16, 18, 8, C_DGRY)
    rect(b, 9, 17, 14, 6, C_MGRY)
    rect(b, 12, 17, 8, 5, C_BLU)
    rect(b, 13, 18, 6, 3, C_CYN)
    rect(b, 15, 19, 2, 1, C_WHT)
    rect(b, 8, 18, 2, 2, C_RED)   # warning charge LEDs
    rect(b, 22, 18, 2, 2, C_RED)
    weapons.append(pack_4bpp(b))

    return w_pal, weapons


def fmt_c_bytes(data: list[int], per_line: int = 16) -> str:
    rows = []
    for i in range(0, len(data), per_line):
        rows.append("    " + ", ".join(f"0x{b:02X}u" for b in data[i:i + per_line]) + ",")
    return "\n".join(rows)


def main() -> None:
    pal_lut = build_pal_lut()
    walls = gen_wall_textures()
    sprites = gen_billboard_sprites()
    flats = gen_flats()
    sky = gen_skybox_64x32()
    w_pal, weapons = gen_weapons_32x24_4bpp()

    tex_blob = []
    for g in walls + sprites:
        tex_blob.extend(pack_4bpp_col_major(g))

    flat_blob = []
    for g in flats:
        flat_blob.extend(pack_4bpp_row_major(g))

    sky_blob = pack_4bpp_col_major(sky)

    out_path = Path(__file__).resolve().parents[1] / "src/doom_assets_data.h"
    lines = [
        "/* AUTO-GENERATED by tools/gen_uzedoom_assets.py */",
        "#ifndef UZEDOOM_ASSETS_DATA_H",
        "#define UZEDOOM_ASSETS_DATA_H",
        "#include <stdint.h>",
        "#include <avr/pgmspace.h>",
        "",
        f"#define UZ_PAL_BYTES           {len(pal_lut)}u",
        f"#define UZ_TEX_BYTES           {len(tex_blob)}u   /* 16 walls + 13 billboard sprites, 16x16 4bpp */",
        f"#define UZ_FLAT_BYTES          {len(flat_blob)}u   /* 12 floor/ceiling flats, 16x16 4bpp */",
        f"#define UZ_SKY_BYTES           {len(sky_blob)}u   /* 64x32 4bpp Phobos parallax skybox */",
        f"#define UZ_WEAPON_COUNT        {len(weapons)}u",
        "#define UZ_WEAPON_W            32u",
        "#define UZ_WEAPON_H            24u",
        "#define UZ_WEAPON_BYTES        768u",
        "#define UZ_WEAPON_PACKED_BYTES 384u  /* 4bpp nibble-packed, expanded on upload */",
        "",
        "/* Billboard sprite material IDs in UCP_SLOT_TEX */",
        "#define SPR_MARINE_IDLE  16u",
        "#define SPR_MARINE_FIRE  17u",
        "#define SPR_MARINE_HURT  18u",
        "#define SPR_MEDKIT       19u",
        "#define SPR_ARMOR        20u",
        "#define SPR_AMMO         21u",
        "#define SPR_WEAPON       22u",
        "#define SPR_PROJ         23u",
        "#define SPR_SPARK        24u",
        "#define SPR_PUFF         25u",
        "#define SPR_BLOOD        26u",
        "#define SPR_RAIL         27u",
        "#define SPR_GIB          28u",
        "",
        "static const uint8_t uz_pal_lut[UZ_PAL_BYTES] PROGMEM = {",
        fmt_c_bytes(pal_lut),
        "};",
        "",
        "static const uint8_t uz_tex_atlas[UZ_TEX_BYTES] PROGMEM = {",
        fmt_c_bytes(tex_blob),
        "};",
        "",
        "static const uint8_t uz_flat_atlas[UZ_FLAT_BYTES] PROGMEM = {",
        fmt_c_bytes(flat_blob),
        "};",
        "",
        "static const uint8_t uz_sky_phobos[UZ_SKY_BYTES] PROGMEM = {",
        fmt_c_bytes(sky_blob),
        "};",
        "",
        "static const uint8_t uz_weapon_pal[16] PROGMEM = {",
        fmt_c_bytes(w_pal),
        "};",
        "",
        "static const uint8_t uz_weapons[UZ_WEAPON_COUNT][UZ_WEAPON_PACKED_BYTES] PROGMEM = {",
    ]
    for w_idx, wb in enumerate(weapons):
        lines.append(f"  {{ /* Weapon {w_idx} (4bpp packed) */")
        lines.append(fmt_c_bytes(wb))
        lines.append("  },")
    lines.append("};")
    lines.append("")
    lines.append("#endif /* UZEDOOM_ASSETS_DATA_H */")

    out_path.write_text("\n".join(lines) + "\n")
    total_arena = len(pal_lut) + len(tex_blob) + len(flat_blob) + len(sky_blob) + 768
    print(f"Generated {out_path}: pal={len(pal_lut)}B, tex={len(tex_blob)}B, "
          f"flat={len(flat_blob)}B, sky={len(sky_blob)}B, weapons={len(weapons)}x384B (4bpp) | "
          f"active arena assets = {total_arena} B")


if __name__ == "__main__":
    main()
