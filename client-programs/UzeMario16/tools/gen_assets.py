#!/usr/bin/env python3
"""
gen_assets.py - Generate 16-color packed-4bpp parallax tiles, Mario-style world maps,
packed-4bpp sprites, 4x6 HUD font, and a UZM1 ProTracker .MOD chiptune pack for UzeMario16.
"""
import math
import os
import struct
import zlib

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src")
os.makedirs(OUT_DIR, exist_ok=True)


def rgb332(r3, g3, b2):
    """Uzebox BBGGGRRR format."""
    return ((b2 & 3) << 6) | ((g3 & 7) << 3) | (r3 & 7)


# 4 Distinct 16-Color World Palettes (index 0 = sky/bg & transparent key!)
# Indices 1 (black), 2 (white), 11 (peach), 12/13 (Mario red), 14 (gold), 15 (overalls blue)
# stay crisp and readable in EVERY world while sky, mountains, hills, bricks & pipes transform!
PALETTES = [
    # World 1-1: Sunny Kingdom (Classic Overworld)
    [
        rgb332(2, 5, 3),  # 0:  Bright Sky Blue (transparent key)
        rgb332(0, 0, 0),  # 1:  Black / Outline
        rgb332(7, 7, 3),  # 2:  Pure White (clouds, highlights, HUD)
        rgb332(5, 6, 3),  # 3:  Light Cloud Cyan / Sky Horizon
        rgb332(1, 3, 2),  # 4:  Distant Mountain Teal-Blue
        rgb332(3, 5, 2),  # 5:  Distant Mountain Sunlit Ridge
        rgb332(0, 3, 0),  # 6:  Dark Green (hills, pipe shadow, bushes)
        rgb332(1, 6, 0),  # 7:  Bright Green (hills, pipes, foliage)
        rgb332(4, 7, 0),  # 8:  Lime Highlight (grass top, pipe shine)
        rgb332(2, 1, 0),  # 9:  Dark Brown (mortar, boots, goomba)
        rgb332(5, 2, 0),  # 10: Warm Brick / Terracotta
        rgb332(7, 5, 1),  # 11: Peach / Skin / Brick Highlight
        rgb332(7, 1, 0),  # 12: Mario Red / Mushroom Cap
        rgb332(4, 0, 0),  # 13: Dark Red / Shadow
        rgb332(7, 6, 0),  # 14: Gold / Coin / ?-Block Yellow
        rgb332(1, 2, 3),  # 15: Deep Blue (overalls, water)
    ],
    # World 1-2: Crystal Cavern (Underground!)
    [
        rgb332(0, 0, 1),  # 0:  Deep Cavern Indigo (bg/transparent key)
        rgb332(0, 0, 0),  # 1:  Black / Outline
        rgb332(7, 7, 3),  # 2:  Pure White (highlights, HUD)
        rgb332(1, 1, 2),  # 3:  Subtle Cavern Mist Horizon
        rgb332(0, 2, 2),  # 4:  Distant Cavern Pillar Shadow
        rgb332(1, 4, 3),  # 5:  Crystal Cyan-Blue Ridge
        rgb332(0, 2, 1),  # 6:  Deep Cavern Teal-Moss
        rgb332(0, 5, 2),  # 7:  Emerald-Teal Cavern Pipes & Hills
        rgb332(2, 7, 2),  # 8:  Glowing Mint-Cyan Highlight
        rgb332(1, 1, 2),  # 9:  Dark Slate Stone (mortar, boots)
        rgb332(2, 3, 3),  # 10: Classic SMB 1-2 Blue-Slate Brick!
        rgb332(7, 5, 1),  # 11: Warm Peach / Skin / Highlight
        rgb332(7, 1, 0),  # 12: Mario Red / Mushroom Cap
        rgb332(4, 0, 0),  # 13: Dark Red / Shadow
        rgb332(7, 6, 0),  # 14: Gold / Coin / ?-Block Yellow
        rgb332(1, 3, 3),  # 15: Royal Blue (overalls, water)
    ],
    # World 1-3: Sunset Skyway (Golden-Hour Athletic Treetops!)
    [
        rgb332(6, 3, 1),  # 0:  Warm Sunset Amber-Orange Sky
        rgb332(0, 0, 0),  # 1:  Black / Outline
        rgb332(7, 7, 3),  # 2:  Pure White (clouds, highlights, HUD)
        rgb332(7, 5, 2),  # 3:  Golden Peach Sunset Horizon
        rgb332(3, 1, 2),  # 4:  Dusk Plum Mountain Shadow
        rgb332(5, 2, 2),  # 5:  Rose-Violet Sunlit Ridge
        rgb332(1, 3, 0),  # 6:  Deep Forest Olive
        rgb332(2, 5, 0),  # 7:  Warm Autumn-Meadow Green
        rgb332(5, 7, 0),  # 8:  Sunlit Chartreuse Highlight
        rgb332(2, 1, 0),  # 9:  Dark Umber
        rgb332(5, 2, 0),  # 10: Rich Chestnut Brick
        rgb332(7, 5, 1),  # 11: Peach / Skin / Plank Highlight
        rgb332(7, 1, 0),  # 12: Mario Red / Mushroom Platforms
        rgb332(4, 0, 0),  # 13: Dark Crimson Shadow
        rgb332(7, 6, 0),  # 14: Gold / Coin / ?-Block Yellow
        rgb332(1, 2, 3),  # 15: Deep Blue (overalls, water)
    ],
    # World 1-4: Twilight Fortress (Molten Lava Citadel!)
    [
        rgb332(1, 0, 1),  # 0:  Dark Twilight Purple-Black Sky
        rgb332(0, 0, 0),  # 1:  Black / Outline
        rgb332(7, 7, 3),  # 2:  Pure White (moon/clouds, HUD)
        rgb332(3, 1, 1),  # 3:  Volcanic Ember Horizon Glow
        rgb332(2, 1, 1),  # 4:  Obsidian Mountain Shadow
        rgb332(4, 2, 1),  # 5:  Ash-Crimson Mountain Ridge
        rgb332(2, 2, 0),  # 6:  Dark Bronze Fortress Trim
        rgb332(4, 3, 0),  # 7:  Weathered Brass Pipes & Hills
        rgb332(6, 5, 1),  # 8:  Polished Brass Highlight
        rgb332(1, 1, 1),  # 9:  Dark Basalt Mortar
        rgb332(4, 2, 1),  # 10: Crimson-Lit Fortress Stone
        rgb332(7, 5, 1),  # 11: Peach / Skin / Stone Bevel
        rgb332(7, 1, 0),  # 12: Mario Red / Molten Lava Core
        rgb332(4, 0, 0),  # 13: Deep Magma Red
        rgb332(7, 6, 0),  # 14: Gold / Coin / Lava Crest
        rgb332(1, 2, 3),  # 15: Deep Blue (overalls, castle window)
    ],
]

CHAR_MAP = {
    ".": 0, "0": 0,
    "1": 1, "2": 2, "3": 3, "4": 4, "5": 5, "6": 6, "7": 7,
    "8": 8, "9": 9, "A": 10, "B": 11, "C": 12, "D": 13, "E": 14, "F": 15,
}


def pack_4bpp_rows(rows):
    """Pack list of strings (even width) into MSB-first 4bpp bytes."""
    out = bytearray()
    for r in rows:
        assert len(r) % 2 == 0, f"Row width must be even: {len(r)}"
        for x in range(0, len(r), 2):
            hi = CHAR_MAP[r[x]]
            lo = CHAR_MAP[r[x + 1]]
            out.append((hi << 4) | lo)
    return bytes(out)


def make_tiles():
    """Create 56 richly detailed 8x8 packed-4bpp tiles (32 bytes each)."""
    tiles = []

    def add(rows):
        assert len(rows) == 8 and all(len(r) == 8 for r in rows), f"Bad tile {len(tiles)}"
        tiles.append(pack_4bpp_rows(rows))
        return len(tiles) - 1

    # 0: Empty / transparent
    add(["........"] * 8)

    # ---- Layer 0: Clouds & Sun (tiles 1..10) ----
    # 1: Cloud top-left
    add([
        "........",
        "........",
        "....2222",
        "..222222",
        ".2222222",
        ".2222222",
        "22222222",
        "22222222",
    ])
    # 2: Cloud top-mid
    add([
        "..2222..",
        ".222222.",
        "22222222",
        "22222222",
        "22222222",
        "22222222",
        "22222222",
        "22222222",
    ])
    # 3: Cloud top-right
    add([
        "........",
        "........",
        "2222....",
        "222222..",
        "2222222.",
        "2222222.",
        "22222222",
        "22222222",
    ])
    # 4: Cloud bottom-left
    add([
        "22222222",
        "22222222",
        "32222222",
        ".3322222",
        "..333333",
        "....3333",
        "........",
        "........",
    ])
    # 5: Cloud bottom-mid
    add([
        "22222222",
        "22222222",
        "22222222",
        "22222222",
        "33333333",
        "33333333",
        "..3333..",
        "........",
    ])
    # 6: Cloud bottom-right
    add([
        "22222222",
        "22222222",
        "22222233",
        "2222233.",
        "333333..",
        "3333....",
        "........",
        "........",
    ])
    # 7..10: Glowing 2x2 Sun
    add([
        "......E.",
        "....EEEE",
        "...EE222",
        "..EE2222",
        ".EE22222",
        ".E222222",
        "EE222222",
        "E2222222",
    ])
    add([
        ".E......",
        "EEEE....",
        "222EE...",
        "2222EE..",
        "22222EE.",
        "222222E.",
        "222222EE",
        "2222222E",
    ])
    add([
        "E2222222",
        "EE222222",
        ".E222222",
        ".EE22222",
        "..EE2222",
        "...EE222",
        "....EEEE",
        "......E.",
    ])
    add([
        "2222222E",
        "222222EE",
        "222222E.",
        "22222EE.",
        "2222EE..",
        "222EE...",
        "EEEE....",
        ".E......",
    ])

    # ---- Layer 1: Distant Alpine Mountains (tiles 11..18) ----
    # 11: Snow peak left
    add([
        ".......2",
        "......22",
        ".....222",
        "....2222",
        "...22222",
        "..222233",
        ".5522333",
        "55555333",
    ])
    # 12: Snow peak right
    add([
        "2.......",
        "23......",
        "233.....",
        "2333....",
        "33344...",
        "334444..",
        "4444444.",
        "44444444",
    ])
    # 13: Mountain left slope (sunlit)
    add([
        ".......5",
        "......55",
        ".....555",
        "....5555",
        "...55555",
        "..555554",
        ".5555544",
        "55555444",
    ])
    # 14: Mountain right slope (shaded)
    add([
        "4.......",
        "44......",
        "444.....",
        "4444....",
        "44444...",
        "444444..",
        "4444444.",
        "44444444",
    ])
    # 15: Mountain fill sunlit (clean uniform ridge)
    add(["55555555"] * 8)
    # 16: Mountain fill shaded
    add(["44444444"] * 8)
    # 17: Mountain ridge highlight
    add([
        "55555555",
        "55555554",
        "55555544",
        "55555444",
        "55554444",
        "55544444",
        "55444444",
        "54444444",
    ])
    # 18: Subtle distant sky haze band (bottom horizon)
    add([
        "33333333",
        "33333333",
        "33333333",
        "33333333",
        "33333333",
        "33333333",
        "33333333",
        "33333333",
    ])

    # ---- Layer 2: Mid-ground Rolling Hills, Bushes & Trees (tiles 19..28) ----
    # 19: Hill top dome left
    add([
        "......88",
        "....8887",
        "...88777",
        "..887777",
        ".8777777",
        ".8777667",
        "87777667",
        "87777777",
    ])
    # 20: Hill top dome right
    add([
        "88......",
        "7788....",
        "77766...",
        "777766..",
        "7777766.",
        "7767776.",
        "77677766",
        "77777766",
    ])
    # 21: Hill left slope
    add([
        ".......8",
        "......88",
        ".....877",
        "....8777",
        "...87777",
        "..877767",
        ".8777767",
        "87777777",
    ])
    # 22: Hill right slope
    add([
        "6.......",
        "76......",
        "776.....",
        "7776....",
        "77776...",
        "767776..",
        "7677776.",
        "77777766",
    ])
    # 23: Hill fill with classic Mario spots
    add([
        "77777777",
        "77667777",
        "77667777",
        "77777777",
        "77777877",
        "77777667",
        "77777667",
        "77777777",
    ])
    # 24: Hill fill plain
    add(["77777777"] * 8)
    # 25: Bush left
    add([
        "........",
        "....888.",
        "..888778",
        ".8877777",
        "87777677",
        "77766677",
        "66666666",
        "66666666",
    ])
    # 26: Bush mid
    add([
        "..8888..",
        ".888888.",
        "88778878",
        "77777777",
        "77677767",
        "66677666",
        "66666666",
        "66666666",
    ])
    # 27: Bush right
    add([
        "........",
        ".888....",
        "877766..",
        "7777766.",
        "77677766",
        "77666666",
        "66666666",
        "66666666",
    ])
    # 28: Pine tree trunk
    add([
        "..9AA9..",
        "..9AA9..",
        "..9A99..",
        "..9AA9..",
        "..9A99..",
        "..9AA9..",
        "..9A99..",
        ".99AA99.",
    ])

    # ---- Layer 3: Foreground Interactive Mario World (tiles 29..55) ----
    # 29: Grass-topped ground block
    add([
        "11111111",
        "88888888",
        "78788787",
        "67677676",
        "16166161",
        "BAAAABAA",
        "AA9AAAA9",
        "99999999",
    ])
    # 30: Classic Mario 1-1 cobbled ground block
    add([
        "BAAAABAA",
        "AA9AAAA9",
        "AA9AAAA9",
        "A919AA91",
        "11111111",
        "AABAAAAB",
        "A9AAAA9A",
        "99999999",
    ])
    # 31: Breakable Brick Block
    add([
        "11111111",
        "BBBA1BBB",
        "AAAA1AAA",
        "AAA91AA9",
        "11111111",
        "BA1BBBBA",
        "AA1AAAAA",
        "A91AAA99",
    ])
    # 32: Golden ?-Block (crisp classic ?)
    add([
        "11111111",
        "1EEEEEEE",
        "1E2221E9",
        "1E2122E9",
        "1EE12EE9",
        "1EE11EE9",
        "1EE21EE9",
        "19999991",
    ])
    # 33: Used / Empty Metal Block
    add([
        "11111111",
        "11BBBB11",
        "1BAAAA91",
        "1BAAAA91",
        "1BAAAA91",
        "1BAAAA91",
        "11999911",
        "11111111",
    ])
    # 34: Warp Pipe Top-Left
    add([
        "11111111",
        "18822877",
        "17822877",
        "17822877",
        "17822877",
        "16788766",
        "11111111",
        ".1782877",
    ])
    # 35: Warp Pipe Top-Right
    add([
        "11111111",
        "77766661",
        "77766661",
        "77766661",
        "77766661",
        "66666661",
        "11111111",
        "7766661.",
    ])
    # 36: Warp Pipe Body-Left
    add([
        ".1782877",
        ".1782877",
        ".1782877",
        ".1782877",
        ".1782877",
        ".1782877",
        ".1782877",
        ".1782877",
    ])
    # 37: Warp Pipe Body-Right
    add([
        "7766661.",
        "7766661.",
        "7766661.",
        "7766661.",
        "7766661.",
        "7766661.",
        "7766661.",
        "7766661.",
    ])
    # 38: Beveled Hard Staircase Block
    add([
        "11111111",
        "1BBBBBB9",
        "1BAAAA99",
        "1BA11A99",
        "1BA11A99",
        "1BAAAA99",
        "19999999",
        "11111111",
    ])
    # 39: Collectible Gold Coin (in-map!)
    add([
        "..1111..",
        ".12EE91.",
        ".1E2E91.",
        ".1E2E91.",
        ".1E2E91.",
        ".1E2E91.",
        ".1E9991.",
        "..1111..",
    ])
    # 40: Flagpole Shaft
    add([
        "...181..",
        "...181..",
        "...181..",
        "...181..",
        "...181..",
        "...181..",
        "...181..",
        "...181..",
    ])
    # 41: Flagpole Finial Ball
    add([
        "..1111..",
        ".182281.",
        ".182871.",
        ".177761.",
        "..1661..",
        "...181..",
        "...181..",
        "...181..",
    ])
    # 42: Red Pennant Flag (left of pole)
    add([
        "......11",
        "....11CC",
        "..11C2CC",
        "11CCC2CC",
        "..11CCCC",
        "....11DD",
        "......11",
        "........",
    ])
    # 43: Castle Battlement Top
    add([
        "111..111",
        "1B1..1B1",
        "1A1111A1",
        "1AAAAAA1",
        "11111111",
        "BA1BBBBA",
        "AA1AAAAA",
        "A91AAA99",
    ])
    # 44: Castle Brick Wall
    add([
        "11111111",
        "BBBA1BBB",
        "AAAA1AAA",
        "AAA91AA9",
        "11111111",
        "BA1BBBBA",
        "AA1AAAAA",
        "A91AAA99",
    ])
    # 45: Castle Arch Doorway Top
    add([
        "11111111",
        "BB1111BB",
        "A111111A",
        "11111111",
        "11111111",
        "11111111",
        "11111111",
        "11111111",
    ])
    # 46: Castle Doorway Solid Dark
    add(["11111111"] * 8)
    # 47: Castle Window
    add([
        "11111111",
        "BA1111BA",
        "A11FF11A",
        "A11FF11A",
        "A11FF11A",
        "A111111A",
        "AA1111AA",
        "11111111",
    ])
    # 48: Bridge Plank (solid platform!)
    add([
        "11111111",
        "BBBBBBBB",
        "A9AAA9AA",
        "99999999",
        "11111111",
        ".9....9.",
        ".9....9.",
        "........",
    ])
    # 49: Red Mushroom Platform Left
    add([
        "...11111",
        ".11CCCC2",
        "1CC22CC2",
        "1CC22CCC",
        "1CCCCCC1",
        "1DDDDDD1",
        ".1111111",
        "........",
    ])
    # 50: Red Mushroom Platform Mid
    add([
        "11111111",
        "2CCCC22C",
        "2CCCC22C",
        "CCCCCCCC",
        "CCCCCCCC",
        "DDDDDDDD",
        "11111111",
        "........",
    ])
    # 51: Red Mushroom Platform Right
    add([
        "11111...",
        "CCCC11..",
        "C22CC1..",
        "C22CCC1.",
        "CCCCCC1.",
        "DDDDDD1.",
        "111111..",
        "........",
    ])
    # 52: Mushroom Stem (decorative)
    add([
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
        "..1BB9..",
    ])
    # 53: Shimmering Water Top
    add([
        "........",
        ".22..22.",
        "2FF22FF2",
        "FFFFFFFF",
        "F4FFFF4F",
        "FFFFFFFF",
        "44FFFF44",
        "FFFFFFFF",
    ])
    # 54: Shimmering ?-Block Frame 1 (subtle sparkle)
    add([
        "11111111",
        "1EE22EE1",
        "1E1EE121",
        "1EE11EE1",
        "1E11EE21",
        "1EE1E9E1",
        "19EEEE91",
        "11111111",
    ])
    # 55: Coin Frame 1 (narrow spinning coin)
    add([
        "...11...",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..1E91..",
        "...11...",
    ])
    # 56: Glowing Molten Lava Surface (for World 1-4 Fortress!)
    add([
        "........",
        ".EE..EE.",
        "ECCECCCC",
        "CCEECCEC",
        "CCDDCCDD",
        "CDDDCDDD",
        "DDCCDDCC",
        "DDDDDDDD",
    ])
    # ---- Layer 4: 1.5x Foreground Parallax Accents (tiles 57..68, sparse & non-obstructive!) ----
    # 57: Foreground Grass Tuft Left (bottom 5px only -> feet & ground stay readable!)
    add([
        "........",
        "........",
        "........",
        "..8.....",
        ".87..8..",
        ".76.87..",
        "666776.8",
        "16666676",
    ])
    # 58: Foreground Grass Tuft Right
    add([
        "........",
        "........",
        "........",
        ".....8..",
        "..8..78.",
        "..78.67.",
        "8.677666",
        "67666661",
    ])
    # 59: Foreground Flower / Berry Shrub (bottom 6px)
    add([
        "........",
        "........",
        "...CC...",
        "..CEEC..",
        ".8.CC.8.",
        ".786687.",
        "67766776",
        "16666661",
    ])
    # 60: Overhanging Canopy Leaves Left (top 6px right below HUD)
    add([
        "16666666",
        "66776676",
        ".6787766",
        "..67766.",
        "...166..",
        "....1...",
        "........",
        "........",
    ])
    # 61: Overhanging Canopy Leaves Right (top 6px)
    add([
        "66666661",
        "67667766",
        "6677876.",
        ".66776..",
        "..661...",
        "...1....",
        "........",
        "........",
    ])
    # 62: Hanging Crystal Stalactite Tall (W1-2 top 7px)
    add([
        "15555551",
        ".1525541",
        ".152541.",
        "..15441.",
        "..1541..",
        "...141..",
        "...11...",
        "........",
    ])
    # 63: Hanging Crystal Stalactite Short (W1-2 top 5px)
    add([
        ".155551.",
        "..15241.",
        "..1541..",
        "...141..",
        "....1...",
        "........",
        "........",
        "........",
    ])
    # 64: Cavern Floor Crystal Cluster (W1-2 bottom 6px)
    add([
        "........",
        "........",
        "...11...",
        "..1251..",
        ".152541.",
        "15554441",
        "14554441",
        "14444441",
    ])
    # 65: Hanging Fortress Iron Chain (W1-4 top 7px)
    add([
        "..1991..",
        "..1BB1..",
        "...11...",
        "..1991..",
        "..1BB1..",
        "...11...",
        "..1991..",
        "........",
    ])
    # 66: Fortress Ceiling Spike Bracket (W1-4 top 5px)
    add([
        "11111111",
        "19BBBB91",
        ".199991.",
        "..1991..",
        "...11...",
        "........",
        "........",
        "........",
    ])
    # 67: Foreground Fortress Iron Fence Spike (W1-4 bottom 6px)
    add([
        "........",
        "........",
        "...11...",
        "..1BB1..",
        "..1991..",
        "11199111",
        "19999991",
        "11199111",
    ])
    # 68: Foreground Ember Glow Tuft (W1-4 bottom 5px)
    add([
        "........",
        "........",
        "........",
        "..E..C..",
        ".EC.CE..",
        "1CDCCDC1",
        "19DDDD91",
        "19999991",
    ])

    return tiles


def make_parallax_maps():
    # Layer 0: Clouds & Sun (32 x 5 tiles, wraps horizontally, dst_y = 8, view_h = 40)
    clouds = [[0] * 32 for _ in range(5)]
    # Sun at x=24..25, y=0..1
    clouds[0][24], clouds[0][25] = 7, 8
    clouds[1][24], clouds[1][25] = 9, 10
    # Fluffy clouds at various heights
    for cx, cy, mid_w in [(2, 1, 2), (10, 0, 1), (16, 2, 2), (27, 1, 1)]:
        clouds[cy][cx] = 1
        clouds[cy + 1][cx] = 4
        for m in range(mid_w):
            clouds[cy][(cx + 1 + m) % 32] = 2
            clouds[cy + 1][(cx + 1 + m) % 32] = 5
        clouds[cy][(cx + 1 + mid_w) % 32] = 3
        clouds[cy + 1][(cx + 1 + mid_w) % 32] = 6

    # Layer 1: Distant Alpine Mountains (32 x 7 tiles, wraps horizontally, dst_y = 32, view_h = 56)
    mtn = [[0] * 32 for _ in range(7)]
    def draw_mountain(peak_x, peak_y, height):
        for dy in range(height):
            y = peak_y + dy
            if y >= 7:
                break
            lx = (peak_x - dy) % 32
            rx = (peak_x + 1 + dy) % 32
            if dy == 0:
                mtn[y][lx] = 11
                mtn[y][rx] = 12
            else:
                mtn[y][lx] = 13
                mtn[y][rx] = 14
                for mx in range(1, dy + 1):
                    mtn[y][(peak_x - dy + mx) % 32] = 15 if mx <= dy // 2 + 1 else 16
                    mtn[y][(peak_x + mx) % 32] = 16

    draw_mountain(4, 1, 6)
    draw_mountain(13, 0, 7)
    draw_mountain(21, 2, 5)
    draw_mountain(28, 1, 6)

    # Layer 2: Mid-ground Rolling Hills & Bushes (32 x 8 tiles, wraps horizontally, dst_y = 48, view_h = 64)
    hills = [[0] * 32 for _ in range(8)]
    def draw_hill(cx, top_y, h):
        for dy in range(h):
            y = top_y + dy
            if y >= 8:
                break
            lx = (cx - dy) % 32
            rx = (cx + 1 + dy) % 32
            if dy == 0:
                hills[y][lx] = 19
                hills[y][rx] = 20
            else:
                hills[y][lx] = 21
                hills[y][rx] = 22
                for k in range(1, 2 * dy + 1):
                    tx = (lx + k) % 32
                    hills[y][tx] = 23 if ((tx + y) % 3 == 0) else 24

    draw_hill(3, 2, 6)
    draw_hill(15, 1, 7)
    draw_hill(26, 3, 5)
    # Bushes along the lower groundline (row 5)
    for bx, bw in [(8, 2), (21, 1), (30, 1)]:
        hills[5][bx % 32] = 25
        for k in range(bw):
            hills[5][(bx + 1 + k) % 32] = 26
        hills[5][(bx + 1 + bw) % 32] = 27
    # Cute rounded tree accents
    for tx in (11, 23):
        hills[5][tx] = 28
        hills[4][tx] = 26

    def add_pipe(fg, px, top_y, bottom_y=12):
        fg[top_y][px] = 34
        fg[top_y][px + 1] = 35
        for y in range(top_y + 1, bottom_y):
            fg[y][px] = 36
            fg[y][px + 1] = 37

    def add_mushroom(fg, x0, w, y_top, bottom_y=12):
        fg[y_top][x0] = 49
        for x in range(x0 + 1, x0 + w - 1):
            fg[y_top][x] = 50
        fg[y_top][x0 + w - 1] = 51
        stem_x = x0 + w // 2
        for y in range(y_top + 1, bottom_y):
            fg[y][stem_x] = 52

    def add_flag_and_castle(fg, flag_x=109, castle_x=114):
        fg[11][flag_x] = 38
        for y in range(4, 11):
            fg[y][flag_x] = 40
        fg[3][flag_x] = 41
        fg[4][flag_x - 1] = 42
        for cx in range(castle_x, castle_x + 7):
            fg[8][cx] = 43
            fg[9][cx] = 44
            fg[10][cx] = 44
            fg[11][cx] = 44
        for cx in range(castle_x + 1, castle_x + 6):
            fg[6][cx] = 43
            fg[7][cx] = 44
        fg[7][castle_x + 2] = 47
        fg[7][castle_x + 4] = 47
        fg[10][castle_x + 3] = 45
        fg[11][castle_x + 3] = 46

    W, H = 128, 14

    # =========================================================================
    # LEVEL 0 (W1-1): Sunny Kingdom (Classic Overworld)
    # =========================================================================
    fg0 = [[0] * W for _ in range(H)]
    gaps0 = set(range(46, 50)) | set(range(82, 86))
    for x in range(W):
        if x in gaps0:
            fg0[12][x] = 53  # visible shimmering water in pit!
            fg0[13][x] = 53
        else:
            fg0[12][x] = 29
            fg0[13][x] = 30

    fg0[8][10] = 32
    fg0[8][14] = 31
    fg0[8][15] = 32  # Super Mushroom!
    fg0[8][16] = 31
    fg0[8][17] = 32
    fg0[8][18] = 31
    fg0[5][16] = 32
    for cx in (14, 15, 17, 18):
        fg0[6][cx] = 39

    add_pipe(fg0, 24, 10)
    add_pipe(fg0, 31, 9)
    add_pipe(fg0, 39, 8)
    fg0[6][31] = 39; fg0[5][32] = 39; fg0[6][33] = 39

    add_mushroom(fg0, 45, 4, 9)
    for cx in (46, 47, 48):
        fg0[7][cx] = 39

    for bx in range(53, 62):
        fg0[8][bx] = 31 if bx != 57 else 32
    for bx in range(55, 60):
        fg0[5][bx] = 39

    add_pipe(fg0, 66, 9)
    fg0[8][72] = 32
    fg0[8][74] = 31; fg0[8][75] = 32; fg0[8][76] = 31
    fg0[5][74] = 31; fg0[5][75] = 32; fg0[5][76] = 31

    for bx in range(81, 87):
        fg0[9][bx] = 48
    for cx in (82, 83, 84, 85):
        fg0[7][cx] = 39

    for step in range(5):
        for y in range(12 - step - 1, 12):
            fg0[y][92 + step] = 38
    for step in range(4):
        for y in range(12 - (4 - step), 12):
            fg0[y][99 + step] = 38
    add_flag_and_castle(fg0, 109, 114)

    # =========================================================================
    # LEVEL 1 (W1-2): Crystal Cavern (Underground Chambers + Secret Roof Run!)
    # =========================================================================
    fg1 = [[0] * W for _ in range(H)]
    gaps1 = set(range(38, 41)) | set(range(69, 73)) | set(range(88, 91))
    for x in range(W):
        if x in gaps1:
            fg1[12][x] = 53
            fg1[13][x] = 53
        else:
            fg1[12][x] = 30  # cobbled cavern stone floor!
            fg1[13][x] = 30
        # Classic SMB 1-2 cavern brick ceiling (with opening near start & end!)
        if 8 <= x <= 102 and x not in (54, 55, 56, 84, 85):
            fg1[2][x] = 31

    # Opening coin ?-block cluster (classic 5-block row!)
    for bx in range(11, 16):
        fg1[8][bx] = 32
    # Stepped cavern pillars
    for y in range(10, 12): fg1[y][20] = 38
    for y in range(9, 12):  fg1[y][23] = 38
    for y in range(8, 12):  fg1[y][26] = 38
    for y in range(9, 12):  fg1[y][29] = 38
    for cx in (21, 22, 24, 25, 27, 28):
        fg1[6][cx] = 39

    # Brick vault chamber + Super Mushroom at (34, 8)
    for bx in range(32, 37):
        fg1[8][bx] = 31
    fg1[8][34] = 32  # Super Mushroom!
    fg1[5][33] = 39; fg1[5][34] = 39; fg1[5][35] = 39

    # Bridge across first cavern chasm + coin arc
    for bx in range(38, 42):
        fg1[9][bx] = 48
    for cx in (39, 40):
        fg1[7][cx] = 39

    # Two-story underground brick maze with coins inside!
    for bx in range(44, 53):
        fg1[9][bx] = 31 if bx % 2 == 0 else 32
    for bx in range(46, 52):
        fg1[5][bx] = 31
        fg1[7][bx] = 39

    # Triple cavern pipes (emerald-teal!) with coins above
    add_pipe(fg1, 57, 9)
    add_pipe(fg1, 62, 8)
    add_pipe(fg1, 66, 10)
    fg1[6][58] = 39; fg1[5][62] = 39; fg1[5][63] = 39; fg1[7][66] = 39

    # Glowing mushroom platform over chasm 2
    add_mushroom(fg1, 69, 4, 9)
    for cx in (70, 71):
        fg1[6][cx] = 39

    # Upper & lower brick corridor
    for bx in range(75, 84):
        fg1[8][bx] = 31 if bx != 79 else 32
    for cx in range(76, 83):
        fg1[6][cx] = 39

    # Stepping stones over chasm 3
    fg1[10][88] = 38; fg1[9][90] = 38
    fg1[7][89] = 39; fg1[6][90] = 39

    # Exit staircase out of the cavern to the flagpole!
    for step in range(5):
        for y in range(12 - step - 1, 12):
            fg1[y][95 + step] = 38
    for y in range(7, 12):
        fg1[y][100] = 38
    add_flag_and_castle(fg1, 109, 114)

    # =========================================================================
    # LEVEL 2 (W1-3): Sunset Skyway (Athletic Mushroom Platforms & Sky Bridges!)
    # =========================================================================
    fg2 = [[0] * W for _ in range(H)]
    # Start & end islands + huge athletic chasm in the middle!
    ground2 = set(range(0, 18)) | set(range(54, 62)) | set(range(96, 128))
    for x in range(W):
        if x in ground2:
            fg2[12][x] = 29
            fg2[13][x] = 30
        else:
            fg2[12][x] = 53  # shimmering sunset river far below!
            fg2[13][x] = 53

    # Opening springboard ?-blocks (Super Mushroom at 12, 8!)
    fg2[8][10] = 31; fg2[8][11] = 32; fg2[8][12] = 32; fg2[8][13] = 31
    fg2[6][11] = 39; fg2[6][12] = 39

    # Staggered red mushroom treetops across the canyon!
    add_mushroom(fg2, 19, 5, 10)
    for cx in (20, 21, 22): fg2[8][cx] = 39

    add_mushroom(fg2, 26, 5, 8)
    for cx in (27, 28, 29): fg2[6][cx] = 39

    # High-low fork: upper wooden bridge OR lower mushroom!
    for bx in range(33, 41): fg2[6][bx] = 48
    for cx in (34, 35, 36, 37, 38, 39): fg2[4][cx] = 39
    add_mushroom(fg2, 34, 6, 10)

    add_mushroom(fg2, 43, 5, 9)
    fg2[6][45] = 32
    add_mushroom(fg2, 49, 4, 8)
    for cx in (50, 51): fg2[6][cx] = 39

    # Mid-stage resting island with pipe & bricks!
    add_pipe(fg2, 57, 9)
    fg2[8][55] = 32; fg2[8][60] = 32

    # Second skyway: alternating bridges and tall mushroom canopies!
    for bx in range(64, 70): fg2[10][bx] = 48
    for cx in (65, 66, 67, 68): fg2[8][cx] = 39

    add_mushroom(fg2, 72, 6, 8)
    for cx in (73, 74, 75, 76): fg2[6][cx] = 39

    for bx in range(80, 86): fg2[9][bx] = 48
    fg2[6][82] = 32; fg2[6][83] = 32

    add_mushroom(fg2, 88, 6, 7)
    for cx in (89, 90, 91, 92): fg2[5][cx] = 39

    # Landing staircase & summit flagpole!
    for step in range(4):
        for y in range(12 - step - 1, 12):
            fg2[y][100 + step] = 38
    add_flag_and_castle(fg2, 109, 114)

    # =========================================================================
    # LEVEL 3 (W1-4): Twilight Fortress (Molten Lava Citadel!)
    # =========================================================================
    fg3 = [[0] * W for _ in range(H)]
    lava3 = (
        set(range(16, 20)) | set(range(30, 34)) | set(range(46, 52)) |
        set(range(65, 70)) | set(range(82, 87)) | set(range(94, 98))
    )
    for x in range(W):
        if x in lava3:
            fg3[12][x] = 56  # GLOWING MOLTEN LAVA!
            fg3[13][x] = 56
        else:
            fg3[12][x] = 38  # beveled fortress stone floor!
            fg3[13][x] = 44
        # Fortress ceiling battlements along interior halls
        if 12 <= x <= 100 and (x % 4 != 0):
            fg3[2][x] = 44

    # Entry bastion + Super Mushroom at (11, 8)
    fg3[8][9] = 38; fg3[8][10] = 31; fg3[8][11] = 32; fg3[8][12] = 31; fg3[8][13] = 38
    fg3[6][10] = 39; fg3[6][12] = 39

    # Lava pit 1: stone pier + coin
    fg3[10][17] = 38; fg3[10][18] = 38
    fg3[8][17] = 39; fg3[8][18] = 39

    # Brass fortress pipe gauntlet
    add_pipe(fg3, 22, 9)
    add_pipe(fg3, 27, 8)
    fg3[6][24] = 39; fg3[5][25] = 39; fg3[6][26] = 39

    # Lava pit 2: wooden bridge over magma!
    for bx in range(30, 34): fg3[10][bx] = 48
    fg3[7][31] = 32; fg3[7][32] = 32

    # Inner keep: tiered brick & ?-block chamber
    for bx in range(37, 44): fg3[8][bx] = 31 if bx != 40 else 32
    for cx in (38, 39, 41, 42): fg3[6][cx] = 39

    # Lava pit 3 (wide 6-tile magma lake): twin stone islands!
    fg3[10][47] = 38; fg3[10][48] = 38
    fg3[9][50] = 38; fg3[9][51] = 38
    fg3[7][48] = 39; fg3[6][50] = 39

    # Citadel courtyard with pipes & brick deck
    add_pipe(fg3, 55, 9)
    for bx in range(58, 64): fg3[8][bx] = 31 if bx != 61 else 32
    for cx in (59, 60, 62): fg3[6][cx] = 39

    # Lava pit 4: high-altitude bridge + risk coins
    for bx in range(65, 70): fg3[9][bx] = 48
    for cx in (66, 67, 68): fg3[7][cx] = 39

    # Twin fortress towers
    for y in range(9, 12): fg3[y][73] = 44; fg3[y][74] = 44
    fg3[8][73] = 43; fg3[8][74] = 43
    for y in range(8, 12): fg3[y][78] = 44; fg3[y][79] = 44
    fg3[7][78] = 43; fg3[7][79] = 43
    fg3[6][75] = 39; fg3[5][76] = 39; fg3[6][77] = 39

    # Lava pit 5: narrow bridge + high ?-block
    for bx in range(83, 86): fg3[10][bx] = 48
    fg3[7][84] = 32

    # Final lava moat bridge before the grand staircase!
    for bx in range(94, 98): fg3[10][bx] = 48
    for cx in (95, 96): fg3[8][cx] = 39

    # Grand fortress staircase & Citadel Flagpole!
    for step in range(5):
        for y in range(12 - step - 1, 12):
            fg3[y][101 + step] = 38
    add_flag_and_castle(fg3, 109, 114)

    def flatten(grid):
        return bytes(cell for row in grid for cell in row)

    # Layer 4: 1.5x Foreground Parallax Overlay Maps (32x1 top + 32x1 bottom = 64 B per world!)
    # Kept sparse (~25% coverage) so depth pops dramatically without blocking gameplay!
    over_w1_top = [0] * 32
    over_w1_bot = [0] * 32
    for x in (2, 13, 24):
        over_w1_top[x] = 60; over_w1_top[(x + 1) % 32] = 61
    for x in (0, 8, 17, 25):
        over_w1_bot[x] = 57; over_w1_bot[(x + 1) % 32] = 58
    for x in (5, 14, 22, 30):
        over_w1_bot[x] = 59

    over_w2_top = [0] * 32
    over_w2_bot = [0] * 32
    for x in (1, 6, 12, 18, 23, 29):
        over_w2_top[x] = 62 if (x % 2 == 1) else 63
    for x in (3, 10, 19, 27):
        over_w2_bot[x] = 64

    over_w3_top = [0] * 32
    over_w3_bot = [0] * 32
    for x in (4, 15, 26):
        over_w3_top[x] = 60; over_w3_top[(x + 1) % 32] = 61
    for x in (2, 11, 20, 28):
        over_w3_bot[x] = 57; over_w3_bot[(x + 1) % 32] = 58
    for x in (7, 17, 25):
        over_w3_bot[x] = 59

    over_w4_top = [0] * 32
    over_w4_bot = [0] * 32
    for x in (3, 11, 19, 27):
        over_w4_top[x] = 65
    for x in (7, 15, 23, 31):
        over_w4_top[x] = 66
    for x in (1, 9, 17, 25):
        over_w4_bot[x] = 67
    for x in (5, 13, 21, 29):
        over_w4_bot[x] = 68

    # Enemy types: 1=Goomba, 2=Koopa, 5=Piranha (inside pipe!), 6=Paratroopa (hopping winged!)
    # Per-level tuple: (fg_bytes, over64_bytes, ex[10], ey[10], etype[10], mush_tx, mush_ty, song_idx, flag_px)
    levels = [
        # W1-1: Sunny Kingdom (Goombas + Koopas + Piranha Plants in pipes x=31, x=66 + Paratroopa!)
        (
            flatten(fg0), bytes(over_w1_top + over_w1_bot),
            [136, 224, 250, 290, 440, 468, 530, 565, 610, 725],
            [ 84,  84,  58,  80,  84,  84,  58,  80,  84,  80],
            [  1,   1,   5,   2,   1,   1,   5,   2,   1,   6],
            15, 8, 0, 868
        ),
        # W1-2: Crystal Cavern (Cavern Goombas + Koopas + Piranha Plants x=57, x=62 + Paratroopa!)
        (
            flatten(fg1), bytes(over_w2_top + over_w2_bot),
            [128, 252, 368, 404, 458, 498, 530, 616, 650, 748],
            [ 84,  80,  84,  60,  58,  50,  66,  80,  84,  80],
            [  1,   2,   1,   1,   5,   5,   6,   2,   1,   2],
            34, 8, 2, 868
        ),
        # W1-3: Sunset Skyway (Sky Goombas + Bouncing Paratroopas + Koopa + Pipe Piranha x=57!)
        (
            flatten(fg2), bytes(over_w3_top + over_w3_bot),
            [112, 168, 220, 292, 360, 448, 458, 592, 656, 716],
            [ 84,  68,  48,  68,  56,  84,  58,  48,  56,  40],
            [  1,   1,   6,   2,   6,   1,   5,   6,   2,   6],
            12, 8, 0, 868
        ),
        # W1-4: Twilight Fortress (Fortress Goombas + Koopas + Piranha Plants x=22, x=55 + Lava Paratroopas!)
        (
            flatten(fg3), bytes(over_w4_top + over_w4_bot),
            [104, 178, 218, 296, 332, 442, 468, 584, 652, 728],
            [ 84,  58,  50,  80,  84,  58,  80,  84,  64,  80],
            [  1,   5,   5,   2,   1,   5,   6,   2,   6,   2],
            11, 8, 3, 868
        ),
    ]

    return flatten(clouds), flatten(mtn), flatten(hills), levels


def make_sprites():
    """Create packed-4bpp sprites (Player 12x16 x5, Goomba 12x12 x3, Mushroom 10x10, Coin 8x10 x2)."""
    # Player "Uze" 12x16 frames (6 bytes/row * 16 = 96 B/frame)
    player_idle = [
        "...11111....",
        "..1CCCCC1...",
        ".1CC22CCC11.",
        ".1999BB1B1..",
        ".19B9BB1B1..",
        ".199BBBB991.",
        "..11BBBB11..",
        "..1CCFFCC1..",
        ".1CCCFFCCC1.",
        ".1BBCFFCCB1.",
        ".1BBFEFEBB1.",
        "..1FFFFFF1..",
        "..1FF11FF1..",
        "..19911991..",
        ".1999119991.",
        ".1111..1111.",
    ]
    # Grounded Stride Frame 1: wide running stride, BOTH boots firmly planted on row 15!
    player_run1 = [
        "............",
        "...11111....",
        "..1CCCCC1...",
        ".1CC22CCC11.",
        ".1999BB1B1..",
        ".19B9BB1B1..",
        ".199BBBB991.",
        "..11BBBB11..",
        ".1CCCFFCC1..",
        "1BBCCFFCCC1.",
        "1BB1FFEFCB1.",
        "..1FFFFFF1..",
        ".1FF1..1FF1.",
        "1991....1991",
        "1991....1991",
        "1111....1111",
    ]
    # Grounded Stride Frame 2: passing stride, front & back feet firmly grounded on row 15!
    player_run2 = [
        "...11111....",
        "..1CCCCC1...",
        ".1CC22CCC11.",
        ".1999BB1B1..",
        ".19B9BB1B1..",
        ".199BBBB991.",
        "..11BBBB11..",
        "..1CCFFCC1..",
        ".1CCCFFCC1..",
        ".1BBCFFCCB1.",
        "..1BFEFEB1..",
        "..1FFFFFF1..",
        "..1FF11FF1..",
        "..19911991..",
        ".1991..1991.",
        ".1111..1111.",
    ]
    player_jump = [
        "........1BB1",
        "...111111BB1",
        "..1CCCCC1CC1",
        ".1CC22CCC11.",
        ".1999BB1B1..",
        ".19B9BB1B1..",
        ".199BBBB991.",
        ".1CCCFFCC1..",
        "1BBCCFFCC1..",
        "111FFFFF1...",
        "..1FFEFE1...",
        ".1FFFFFF1...",
        "1991..1FF1..",
        "111....1991.",
        "........111.",
        "............",
    ]
    player_hurt = [
        "............",
        "...11111....",
        "..1DDDDD1...",
        ".1DD22DDD11.",
        ".1999BB1B1..",
        ".19B9BB1B1..",
        ".199BBBB991.",
        "..11BBBB11..",
        ".1DDDFFDDD1.",
        ".1BBFFFFBB1.",
        "..1FFFFFF1..",
        "..1FF11FF1..",
        ".1991..1991.",
        ".111....111.",
        "............",
        "............",
    ]

    # Goomba "Shroomp" 12x12 (6 B/row * 12 = 72 B/frame)
    goomba_w1 = [
        "....1111....",
        "..11AAAA11..",
        ".1AA9AA9AA1.",
        "1A912AA219A1",
        "1AA11AA11AA1",
        "1AAAAAAAAAA1",
        "199999999991",
        ".11BBBBBB11.",
        "..1BBBBBB1..",
        ".1991..1991.",
        "19991...191.",
        "1111.....11.",
    ]
    goomba_w2 = [
        "....1111....",
        "..11AAAA11..",
        ".1AA9AA9AA1.",
        "1A912AA219A1",
        "1AA11AA11AA1",
        "1AAAAAAAAAA1",
        "199999999991",
        ".11BBBBBB11.",
        "..1BBBBBB1..",
        ".191..1991..",
        ".191..19991.",
        ".11....1111.",
    ]
    goomba_flat = [
        "............",
        "............",
        "............",
        "............",
        "............",
        "............",
        "..11111111..",
        ".1AAAAAAAA1.",
        "1A12AAAA21A1",
        "199999999991",
        ".11BBBBBB11.",
        "..11111111..",
    ]

    # Super Mushroom 10x10 (5 B/row * 10 = 50 B)
    mushroom = [
        "..111111..",
        ".1CC22CC1.",
        "1C222222C1",
        "122CCCC221",
        "1CCCCCCCC1",
        "1111111111",
        ".1B1BB1B1.",
        ".1BBBBBB1.",
        "..1BBBB1..",
        "...1111...",
    ]

    # Pop Coin 8x10 (4 B/row * 10 = 40 B x 2)
    coin0 = [
        "..1111..",
        ".12EE91.",
        "12E22E91",
        "1E222E91",
        "1E222E91",
        "1E222E91",
        "1E222E91",
        "1EE2EE91",
        ".1E9991.",
        "..1111..",
    ]
    coin1 = [
        "...11...",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..12E1..",
        "..1E91..",
        "...11...",
    ]

    # Koopa Troopa (green turtle, 12x16 = 96 B x 2 frames, facing RIGHT; flip-X for left!)
    koopa_w1 = [
        "......1111..",
        ".....1EEEE1.",
        ".....1E21E1.",
        ".....1EE1E1.",
        "..1111EEEE1.",
        ".178871111..",
        "17877771BB1.",
        "17767771BB1.",
        "17777671BB1.",
        "16777761B1..",
        ".12222211...",
        "..111111....",
        "..1EE1.1EE1.",
        ".1EEE1..1EE1",
        ".19991..1991",
        ".1111....111",
    ]
    koopa_w2 = [
        "............",
        "......1111..",
        ".....1EEEE1.",
        ".....1E21E1.",
        ".....1EE1E1.",
        "..1111EEEE1.",
        ".178871111..",
        "17877771BB1.",
        "17767771BB1.",
        "17777671BB1.",
        "16777761B1..",
        ".12222211...",
        "..111111....",
        "...1EE11EE1.",
        "..199911991.",
        "..1111..111.",
    ]
    # Koopa Shell (12x12 = 72 B)
    koopa_shell = [
        "............",
        "............",
        "...111111...",
        "..17887771..",
        ".1787777671.",
        "177767777671",
        "177777677761",
        "166777776661",
        "122222222221",
        ".1B222222B1.",
        "..11111111..",
        "............",
    ]
    # Piranha Plant (12x14 = 84 B x 2 frames: open jaws & closed bite!)
    piranha_open = [
        "..11....11..",
        ".1C21..12C1.",
        "1CC21..12CC1",
        "1C221..122C1",
        "1CCC1111CCC1",
        "12CCCCCCC2C1",
        ".1CCCCCCCC1.",
        "..11111111..",
        "....1781....",
        ".11.1781.11.",
        "178117811871",
        "167717817761",
        ".1111781111.",
        "....1671....",
    ]
    piranha_shut = [
        "...111111...",
        "..1C2222C1..",
        ".1CC2112CC1.",
        "1CCC1221CCC1",
        "12CC1221CC21",
        "1CCC1111CCC1",
        ".1CCCCCCCC1.",
        "..11111111..",
        "....1781....",
        "..1.1781.1..",
        ".1781781871.",
        ".1671781761.",
        "..11178111..",
        "....1671....",
    ]
    # Winged Red Paratroopa (12x16 = 96 B x 2 frames: wings up & wings down!)
    para_up = [
        "111...1111..",
        "1221.1EEEE1.",
        "122211E21E1.",
        ".12221EE1E1.",
        "..1111EEEE1.",
        ".1CBB71111..",
        "1CBCCCC1BB1.",
        "1CCDCCD1BB1.",
        "1CCCCDC1BB1.",
        "1DCCCCD1B1..",
        ".12222211...",
        "..111111....",
        "..1EE1.1EE1.",
        ".1EEE1..1EE1",
        ".19991..1991",
        ".1111....111",
    ]
    para_dn = [
        "............",
        "......1111..",
        ".....1EEEE1.",
        ".....1E21E1.",
        ".....1EE1E1.",
        "..1111EEEE1.",
        ".1CBCC1111..",
        "1CBCCCC1BB1.",
        "11222CC1BB1.",
        "12222DC1BB1.",
        "12221CD1B1..",
        ".11122211...",
        "..111111....",
        "...1EE11EE1.",
        "..199911991.",
        "..1111..111.",
    ]
    # Animated Victory Pennant Flag Sprite (8x8 = 32 B)
    flag_pennant = [
        "......11",
        "....11CC",
        "..11C2CC",
        "11CCC2CC",
        "..11CCCC",
        "....11DD",
        "......11",
        "........",
    ]

    blob = bytearray()
    offsets = {}
    for name, rows in [
        ("PLAYER_IDLE", player_idle),
        ("PLAYER_RUN1", player_run1),
        ("PLAYER_RUN2", player_run2),
        ("PLAYER_JUMP", player_jump),
        ("PLAYER_HURT", player_hurt),
        ("GOOMBA_W1", goomba_w1),
        ("GOOMBA_W2", goomba_w2),
        ("GOOMBA_FLAT", goomba_flat),
        ("MUSHROOM", mushroom),
        ("COIN0", coin0),
        ("COIN1", coin1),
        ("KOOPA_W1", koopa_w1),
        ("KOOPA_W2", koopa_w2),
        ("KOOPA_SHELL", koopa_shell),
        ("PIRANHA_OPEN", piranha_open),
        ("PIRANHA_SHUT", piranha_shut),
        ("PARA_UP", para_up),
        ("PARA_DN", para_dn),
        ("FLAG_PENNANT", flag_pennant),
    ]:
        offsets[name] = len(blob)
        blob.extend(pack_4bpp_rows(rows))
    return bytes(blob), offsets


def make_font_4x6():
    """Compact 4x6 1bpp row-major MSB-first font for ASCII 32..95 (64 glyphs * 6 B = 384 B)."""
    # Each glyph is 6 rows of 4 bits (stored in bits 7..4 of each byte for TEXT_GRID glyph_w=4)
    raw = {
        " ": [0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "!": [0x4, 0x4, 0x4, 0x4, 0x0, 0x4],
        "-": [0x0, 0x0, 0xE, 0x0, 0x0, 0x0],
        ".": [0x0, 0x0, 0x0, 0x0, 0x0, 0x4],
        "/": [0x2, 0x2, 0x4, 0x4, 0x8, 0x8],
        ":": [0x0, 0x4, 0x0, 0x0, 0x4, 0x0],
        "?": [0xE, 0x2, 0x4, 0x4, 0x0, 0x4],
        "x": [0x0, 0xA, 0x4, 0x4, 0xA, 0x0],
        "0": [0x6, 0x9, 0x9, 0x9, 0x9, 0x6],
        "1": [0x4, 0xC, 0x4, 0x4, 0x4, 0xE],
        "2": [0x6, 0x9, 0x2, 0x4, 0x8, 0xF],
        "3": [0xE, 0x1, 0x6, 0x1, 0x1, 0xE],
        "4": [0xA, 0xA, 0xF, 0x2, 0x2, 0x2],
        "5": [0xF, 0x8, 0xE, 0x1, 0x1, 0xE],
        "6": [0x6, 0x8, 0xE, 0x9, 0x9, 0x6],
        "7": [0xF, 0x1, 0x2, 0x4, 0x4, 0x4],
        "8": [0x6, 0x9, 0x6, 0x9, 0x9, 0x6],
        "9": [0x6, 0x9, 0x7, 0x1, 0x2, 0xC],
        "A": [0x6, 0x9, 0x9, 0xF, 0x9, 0x9],
        "B": [0xE, 0x9, 0xE, 0x9, 0x9, 0xE],
        "C": [0x6, 0x9, 0x8, 0x8, 0x9, 0x6],
        "D": [0xE, 0x9, 0x9, 0x9, 0x9, 0xE],
        "E": [0xF, 0x8, 0xE, 0x8, 0x8, 0xF],
        "F": [0xF, 0x8, 0xE, 0x8, 0x8, 0x8],
        "G": [0x6, 0x8, 0xB, 0x9, 0x9, 0x6],
        "H": [0x9, 0x9, 0xF, 0x9, 0x9, 0x9],
        "I": [0xE, 0x4, 0x4, 0x4, 0x4, 0xE],
        "J": [0x7, 0x2, 0x2, 0x2, 0xA, 0x4],
        "K": [0x9, 0xA, 0xC, 0xA, 0x9, 0x9],
        "L": [0x8, 0x8, 0x8, 0x8, 0x8, 0xF],
        "M": [0x9, 0xF, 0xF, 0x9, 0x9, 0x9],
        "N": [0x9, 0xD, 0xF, 0xB, 0x9, 0x9],
        "O": [0x6, 0x9, 0x9, 0x9, 0x9, 0x6],
        "P": [0xE, 0x9, 0xE, 0x8, 0x8, 0x8],
        "Q": [0x6, 0x9, 0x9, 0xB, 0xA, 0x5],
        "R": [0xE, 0x9, 0xE, 0xA, 0x9, 0x9],
        "S": [0x7, 0x8, 0x6, 0x1, 0x1, 0xE],
        "T": [0xE, 0x4, 0x4, 0x4, 0x4, 0x4],
        "U": [0x9, 0x9, 0x9, 0x9, 0x9, 0x6],
        "V": [0x9, 0x9, 0x9, 0x9, 0x6, 0x6],
        "W": [0x9, 0x9, 0x9, 0xF, 0xF, 0x9],
        "X": [0x9, 0x9, 0x6, 0x6, 0x9, 0x9],
        "Y": [0xA, 0xA, 0x4, 0x4, 0x4, 0x4],
        "Z": [0xF, 0x1, 0x2, 0x4, 0x8, 0xF],
    }
    out = bytearray()
    for code in range(32, 96):
        ch = chr(code)
        rows = raw.get(ch, raw[" "])
        for r in rows:
            out.append((r & 0xF) << 4)
    return bytes(out)


def make_uzm1_music():
    """
    Build a genuine UZM1 ProTracker .MOD chiptune pack (CC0 original composition!):
      - Song 0: 'Sunny Kingdom' (upbeat 4-ch platformer overworld theme, 4 patterns)
      - Song 1: 'Stage Clear!' (1-pattern victory fanfare)
    Uses compact PCM8 looped chiptune waveforms + punchy kick/snare/hi-hat samples.
    """
    # ProTracker periods for C-1..B-3
    PT_NOTES = {}
    names = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]
    periods = [
        856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
        428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
        214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
    ]
    for octv in range(1, 4):
        for ni, nm in enumerate(names):
            PT_NOTES[f"{nm}{octv}"] = periods[(octv - 1) * 12 + ni]

    # Synthesize 6 crisp chiptune samples (signed 8-bit PCM8):
    # Blob 0 (Inst 1): 25% Duty Pulse Lead (32-sample loop -> plays 1 octave brighter at C-2 = ~262 Hz)
    blob_pulse25 = bytes((95 if i < 8 else -75) & 0xFF for i in range(32))
    # Blob 1 (Inst 2): 50% Square Harmony (32-sample loop)
    blob_square50 = bytes((72 if i < 16 else -72) & 0xFF for i in range(32))
    # Blob 2 (Inst 3): Warm Triangle Bass (64-sample loop -> rich deep bass!)
    blob_tri = bytearray()
    for i in range(64):
        t = i / 64.0
        v = (4.0 * t if t < 0.25 else (2.0 - 4.0 * t if t < 0.75 else 4.0 * t - 4.0))
        blob_tri.append(int(round(v * 110)) & 0xFF)
    blob_tri = bytes(blob_tri)
    # Blob 3 (Inst 4): Crisp Kick Drum (320 samples one-shot pitch drop)
    blob_kick = bytearray()
    phase = 0.0
    for i in range(320):
        env = math.exp(-i / 65.0)
        freq = 0.04 + 0.28 * math.exp(-i / 28.0)
        phase += freq * 2.0 * math.pi
        v = int(round(math.sin(phase) * 120 * env))
        blob_kick.append(max(-127, min(127, v)) & 0xFF)
    blob_kick = bytes(blob_kick)
    # Blob 4 (Inst 5): Snappy Noise Snare (280 samples one-shot)
    blob_snare = bytearray()
    lfsr = 0xACE1
    for i in range(280):
        bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        env = math.exp(-i / 58.0)
        tone = math.sin(i * 0.42) * 40.0 * math.exp(-i / 25.0)
        noise = (95.0 if (lfsr & 1) else -95.0) * env
        v = int(round(max(-127, min(127, tone + noise))))
        blob_snare.append(v & 0xFF)
    blob_snare = bytes(blob_snare)
    # Blob 5 (Inst 6): Short Chiptune Hi-Hat (96 samples)
    blob_hat = bytearray()
    lfsr = 0x5A3C
    for i in range(96):
        bit = ((lfsr >> 0) ^ (lfsr >> 1)) & 1
        lfsr = (lfsr >> 1) | (bit << 14)
        env = math.exp(-i / 18.0)
        v = int(round((70.0 if (lfsr & 1) else -70.0) * env))
        blob_hat.append(v & 0xFF)
    blob_hat = bytes(blob_hat)

    blobs = [blob_pulse25, blob_square50, blob_tri, blob_kick, blob_snare, blob_hat]

    def encode_cell(note_str=None, inst=0, eff=0, prm=0):
        per = PT_NOTES[note_str] if note_str else 0
        b0 = (inst & 0xF0) | ((per >> 8) & 0x0F)
        b1 = per & 0xFF
        b2 = ((inst & 0x0F) << 4) | (eff & 0x0F)
        b3 = prm & 0xFF
        return bytes((b0, b1, b2, b3))

    def build_pattern(ch_events):
        """ch_events: list of 4 dicts mapping row (0..63) -> (note, inst, eff, prm)."""
        pat = bytearray()
        for r in range(64):
            for c in range(4):
                ev = ch_events[c].get(r)
                if ev:
                    pat.extend(encode_cell(*ev))
                else:
                    pat.extend(b"\x00\x00\x00\x00")
        assert len(pat) == 1024
        return bytes(pat)

    def drum_groove(start_bpm=None):
        d = {}
        for r in range(64):
            step = r & 7
            if step == 0:
                d[r] = ("C-2", 4, 0, 0)
            elif step == 4:
                d[r] = ("E-2", 5, 0, 0)
            elif step in (2, 6):
                d[r] = ("A-2", 6, 0xC, 28)
            elif r in (30, 62):
                d[r] = ("F-2", 5, 0xC, 42)
        if start_bpm is not None:
            # Set speed/BPM on row 0 via ch 3 if needed, or put tempo on row 0
            pass
        return d

    # Pattern 0: Sunny A-Section (C major -> Am -> Dm -> G7, bright bouncy platformer!)
    p0_lead = {
        0: ("E-2", 1, 0xF, 0x05),  # speed 5 (snappy 150 BPM feel!)
        2: ("G-2", 1, 0, 0),
        4: ("C-3", 1, 0, 0),
        8: ("B-2", 1, 0, 0),
        10: ("A-2", 1, 0, 0),
        12: ("G-2", 1, 0xC, 48),
        14: ("E-2", 1, 0, 0),
        16: ("A-2", 1, 0, 0),
        18: ("C-3", 1, 0, 0),
        20: ("E-3", 1, 0, 0),
        24: ("D-3", 1, 0, 0),
        26: ("C-3", 1, 0, 0),
        28: ("A-2", 1, 0xC, 46),
        32: ("F-2", 1, 0, 0),
        34: ("A-2", 1, 0, 0),
        36: ("D-3", 1, 0, 0),
        40: ("C-3", 1, 0, 0),
        42: ("B-2", 1, 0, 0),
        44: ("A-2", 1, 0, 0),
        48: ("G-2", 1, 0, 0),
        50: ("B-2", 1, 0, 0),
        52: ("D-3", 1, 0, 0),
        56: ("G-3", 1, 0x4, 0x42),  # vibrato!
        60: ("D-3", 1, 0xC, 36),
    }
    p0_harm = {
        0: ("C-2", 2, 0x0, 0x47),   # C major arpeggio!
        8: ("E-2", 2, 0xC, 32),
        16: ("A-1", 2, 0x0, 0x37),  # A minor arpeggio!
        24: ("C-2", 2, 0xC, 32),
        32: ("D-2", 2, 0x0, 0x37),  # D minor arpeggio!
        40: ("F-2", 2, 0xC, 32),
        48: ("G-1", 2, 0x0, 0x47),  # G major arpeggio!
        56: ("B-1", 2, 0xC, 36),
    }
    p0_bass = {
        0: ("C-2", 3, 0, 0), 4: ("G-2", 3, 0, 0), 8: ("C-2", 3, 0, 0), 12: ("E-2", 3, 0, 0),
        16: ("A-1", 3, 0, 0), 20: ("E-2", 3, 0, 0), 24: ("A-1", 3, 0, 0), 28: ("C-2", 3, 0, 0),
        32: ("D-2", 3, 0, 0), 36: ("A-2", 3, 0, 0), 40: ("D-2", 3, 0, 0), 44: ("F-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 52: ("D-2", 3, 0, 0), 56: ("G-2", 3, 0, 0), 60: ("B-1", 3, 0, 0),
    }

    # Pattern 1: Sunny A'-Section (resolves joyfully to C!)
    p1_lead = {
        0: ("E-2", 1, 0, 0), 2: ("G-2", 1, 0, 0), 4: ("C-3", 1, 0, 0),
        8: ("D-3", 1, 0, 0), 10: ("E-3", 1, 0, 0), 12: ("G-3", 1, 0, 0),
        16: ("E-3", 1, 0, 0), 18: ("C-3", 1, 0, 0), 20: ("A-2", 1, 0, 0),
        24: ("C-3", 1, 0, 0), 28: ("E-3", 1, 0, 0),
        32: ("F-3", 1, 0, 0), 36: ("E-3", 1, 0, 0), 40: ("D-3", 1, 0, 0), 44: ("C-3", 1, 0, 0),
        48: ("D-3", 1, 0, 0), 52: ("B-2", 1, 0, 0), 56: ("C-3", 1, 0x4, 0x32),
        62: ("G-2", 1, 0xC, 30),
    }
    p1_harm = {
        0: ("C-2", 2, 0x0, 0x47), 16: ("A-1", 2, 0x0, 0x37),
        32: ("F-1", 2, 0x0, 0x47), 48: ("G-1", 2, 0x0, 0x47),
        56: ("C-2", 2, 0xC, 40),
    }
    p1_bass = {
        0: ("C-2", 3, 0, 0), 4: ("G-2", 3, 0, 0), 8: ("E-2", 3, 0, 0), 12: ("G-2", 3, 0, 0),
        16: ("A-1", 3, 0, 0), 20: ("E-2", 3, 0, 0), 24: ("C-2", 3, 0, 0), 28: ("E-2", 3, 0, 0),
        32: ("F-1", 3, 0, 0), 36: ("C-2", 3, 0, 0), 40: ("D-2", 3, 0, 0), 44: ("A-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 52: ("D-2", 3, 0, 0), 56: ("C-2", 3, 0, 0), 60: ("G-1", 3, 0, 0),
    }

    # Pattern 2: B-Section Bridge (F -> G -> Em -> Am -> Dm -> G7 lift!)
    p2_lead = {
        0: ("A-2", 1, 0, 0), 4: ("C-3", 1, 0, 0), 6: ("F-3", 1, 0, 0), 10: ("E-3", 1, 0, 0), 12: ("C-3", 1, 0, 0),
        16: ("B-2", 1, 0, 0), 20: ("D-3", 1, 0, 0), 22: ("G-3", 1, 0, 0), 26: ("F-3", 1, 0, 0), 28: ("D-3", 1, 0, 0),
        32: ("E-3", 1, 0, 0), 34: ("G-3", 1, 0, 0), 36: ("E-3", 1, 0, 0), 40: ("C-3", 1, 0, 0), 44: ("A-2", 1, 0, 0),
        48: ("D-3", 1, 0, 0), 52: ("E-3", 1, 0, 0), 56: ("F-3", 1, 0, 0), 60: ("G-3", 1, 0, 0),
    }
    p2_harm = {
        0: ("F-1", 2, 0x0, 0x47), 16: ("G-1", 2, 0x0, 0x47),
        32: ("E-2", 2, 0x0, 0x37), 40: ("A-1", 2, 0x0, 0x37),
        48: ("D-2", 2, 0x0, 0x37), 56: ("G-1", 2, 0x0, 0x47),
    }
    p2_bass = {
        0: ("F-1", 3, 0, 0), 4: ("C-2", 3, 0, 0), 8: ("F-2", 3, 0, 0), 12: ("C-2", 3, 0, 0),
        16: ("G-1", 3, 0, 0), 20: ("D-2", 3, 0, 0), 24: ("G-2", 3, 0, 0), 28: ("D-2", 3, 0, 0),
        32: ("E-1", 3, 0, 0), 36: ("B-1", 3, 0, 0), 40: ("A-1", 3, 0, 0), 44: ("E-2", 3, 0, 0),
        48: ("D-2", 3, 0, 0), 52: ("A-2", 3, 0, 0), 56: ("G-1", 3, 0, 0), 60: ("G-2", 3, 0, 0),
    }

    # Pattern 3: Stage Clear Fanfare (Song 1)
    p3_lead = {
        0: ("C-2", 1, 0xF, 0x04), 2: ("E-2", 1, 0, 0), 4: ("G-2", 1, 0, 0),
        6: ("C-3", 1, 0, 0), 8: ("E-3", 1, 0, 0), 10: ("G-3", 1, 0, 0),
        14: ("E-3", 1, 0, 0), 18: ("G-3", 1, 0x4, 0x43),
        32: ("C-3", 1, 0xC, 0),
    }
    p3_harm = {
        0: ("G-1", 2, 0, 0), 6: ("E-2", 2, 0, 0), 14: ("C-2", 2, 0, 0),
        18: ("C-3", 2, 0x0, 0x47), 32: ("C-2", 2, 0xC, 0),
    }
    p3_bass = {
        0: ("C-2", 3, 0, 0), 6: ("G-2", 3, 0, 0), 14: ("G-1", 3, 0, 0),
        18: ("C-2", 3, 0, 0), 32: ("C-2", 3, 0xC, 0),
    }
    p3_drum = {
        0: ("C-2", 4, 0, 0), 6: ("E-2", 5, 0, 0), 14: ("E-2", 5, 0, 0), 18: ("C-2", 4, 0, 0),
    }

    # Pattern 4 & 5: Song 2 - 'Crystal Cavern' (Funky Minor Underground Theme!)
    p4_lead = {
        0: ("C-2", 1, 0xF, 0x05), 2: ("C-3", 1, 0, 0), 4: ("A-1", 1, 0, 0), 6: ("A-2", 1, 0, 0),
        8: ("A#1", 1, 0, 0), 10: ("A#2", 1, 0, 0), 12: ("C-2", 1, 0xC, 0),
        16: ("C-2", 1, 0, 0), 18: ("C-3", 1, 0, 0), 20: ("A-1", 1, 0, 0), 22: ("A-2", 1, 0, 0),
        24: ("A#1", 1, 0, 0), 26: ("A#2", 1, 0, 0), 28: ("C-2", 1, 0xC, 0),
        32: ("F-1", 1, 0, 0), 34: ("F-2", 1, 0, 0), 36: ("D-1", 1, 0, 0), 38: ("D-2", 1, 0, 0),
        40: ("D#1", 1, 0, 0), 42: ("D#2", 1, 0, 0), 44: ("F-1", 1, 0xC, 0),
        48: ("G-2", 1, 0, 0), 50: ("F#2", 1, 0, 0), 52: ("F-2", 1, 0, 0), 54: ("D#2", 1, 0, 0),
        56: ("E-2", 1, 0, 0), 58: ("G-2", 1, 0, 0), 60: ("C-3", 1, 0x4, 0x32),
    }
    p4_harm = {
        0: ("C-2", 2, 0xC, 28), 16: ("D#2", 2, 0xC, 28),
        32: ("F-2", 2, 0xC, 28), 48: ("G-2", 2, 0x0, 0x37),
    }
    p4_bass = {
        0: ("C-2", 3, 0, 0), 2: ("C-3", 3, 0, 0), 4: ("A-1", 3, 0, 0), 6: ("A-2", 3, 0, 0),
        8: ("A#1", 3, 0, 0), 10: ("A#2", 3, 0, 0), 12: ("C-2", 3, 0xC, 0),
        16: ("C-2", 3, 0, 0), 18: ("C-3", 3, 0, 0), 20: ("A-1", 3, 0, 0), 22: ("A-2", 3, 0, 0),
        24: ("A#1", 3, 0, 0), 26: ("A#2", 3, 0, 0), 28: ("C-2", 3, 0xC, 0),
        32: ("F-1", 3, 0, 0), 34: ("F-2", 3, 0, 0), 36: ("D-1", 3, 0, 0), 38: ("D-2", 3, 0, 0),
        40: ("D#1", 3, 0, 0), 42: ("D#2", 3, 0, 0), 44: ("F-1", 3, 0xC, 0),
        48: ("G-1", 3, 0, 0), 52: ("D-2", 3, 0, 0), 56: ("G-1", 3, 0, 0), 60: ("B-1", 3, 0, 0),
    }
    p4_drum = {}
    for r in range(64):
        if (r & 15) in (0, 6, 10): p4_drum[r] = ("C-2", 4, 0, 0)
        elif (r & 7) == 4: p4_drum[r] = ("A-2", 6, 0xC, 34)
        elif r in (28, 60): p4_drum[r] = ("E-2", 5, 0xC, 38)

    p5_lead = {
        0: ("D#2", 1, 0, 0), 4: ("G-2", 1, 0, 0), 6: ("C-3", 1, 0, 0), 10: ("A#2", 1, 0, 0), 12: ("G-2", 1, 0, 0),
        16: ("F-2", 1, 0, 0), 20: ("A-2", 1, 0, 0), 22: ("C-3", 1, 0, 0), 26: ("A-2", 1, 0, 0), 28: ("F-2", 1, 0, 0),
        32: ("G-2", 1, 0, 0), 36: ("A#2", 1, 0, 0), 40: ("D-3", 1, 0, 0), 44: ("C-3", 1, 0, 0),
        48: ("B-2", 1, 0, 0), 52: ("G-2", 1, 0, 0), 56: ("D-2", 1, 0, 0), 60: ("G-2", 1, 0xC, 30),
    }
    p5_harm = {
        0: ("C-2", 2, 0x0, 0x37), 16: ("F-1", 2, 0x0, 0x47),
        32: ("G-1", 2, 0x0, 0x37), 48: ("G-1", 2, 0x0, 0x47),
    }
    p5_bass = {
        0: ("C-2", 3, 0, 0), 4: ("G-2", 3, 0, 0), 8: ("D#2", 3, 0, 0), 12: ("G-2", 3, 0, 0),
        16: ("F-1", 3, 0, 0), 20: ("C-2", 3, 0, 0), 24: ("A-1", 3, 0, 0), 28: ("C-2", 3, 0, 0),
        32: ("G-1", 3, 0, 0), 36: ("D-2", 3, 0, 0), 40: ("A#1", 3, 0, 0), 44: ("D-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 52: ("B-1", 3, 0, 0), 56: ("D-2", 3, 0, 0), 60: ("G-2", 3, 0, 0),
    }

    # Pattern 6 & 7: Song 3 - 'Twilight Fortress' (Intense Driving Castle March!)
    p6_lead = {
        0: ("D-2", 1, 0xF, 0x04), 2: ("F-2", 1, 0, 0), 4: ("A-2", 1, 0, 0), 6: ("D-3", 1, 0, 0),
        8: ("C#3", 1, 0, 0), 10: ("A-2", 1, 0, 0), 12: ("G-2", 1, 0, 0), 14: ("E-2", 1, 0, 0),
        16: ("D-2", 1, 0, 0), 18: ("F-2", 1, 0, 0), 20: ("A-2", 1, 0, 0), 22: ("D-3", 1, 0, 0),
        24: ("E-3", 1, 0, 0), 26: ("F-3", 1, 0, 0), 28: ("E-3", 1, 0, 0), 30: ("D-3", 1, 0, 0),
        32: ("C#3", 1, 0, 0), 34: ("A-2", 1, 0, 0), 36: ("E-2", 1, 0, 0), 38: ("A-2", 1, 0, 0),
        40: ("A#2", 1, 0, 0), 42: ("G-2", 1, 0, 0), 44: ("D-2", 1, 0, 0), 46: ("G-2", 1, 0, 0),
        48: ("A-2", 1, 0, 0), 52: ("E-3", 1, 0, 0), 56: ("D-3", 1, 0x4, 0x43), 60: ("C#3", 1, 0, 0),
    }
    p6_harm = {
        0: ("D-2", 2, 0x0, 0x37), 8: ("A-1", 2, 0x0, 0x47),
        16: ("D-2", 2, 0x0, 0x37), 24: ("A#1", 2, 0x0, 0x47),
        32: ("A-1", 2, 0x0, 0x47), 40: ("G-1", 2, 0x0, 0x37),
        48: ("A-1", 2, 0x0, 0x47),
    }
    p6_bass = {}
    for r in range(0, 64, 4):
        bn = ["D-2", "D-2", "A-1", "A-1", "D-2", "D-2", "A#1", "A#1",
              "A-1", "A-1", "G-1", "G-1", "A-1", "E-2", "A-1", "C#2"][r // 4]
        p6_bass[r] = (bn, 3, 0, 0)
    p6_drum = {}
    for r in range(64):
        if (r & 3) == 0: p6_drum[r] = ("C-2", 4, 0, 0)
        elif (r & 7) == 4: p6_drum[r] = ("E-2", 5, 0, 0)
        elif (r & 1) == 0: p6_drum[r] = ("A-2", 6, 0xC, 26)
        if r in (30, 62): p6_drum[r] = ("F-2", 5, 0, 0)

    p7_lead = {
        0: ("A#2", 1, 0, 0), 4: ("D-3", 1, 0, 0), 8: ("F-3", 1, 0, 0), 12: ("E-3", 1, 0, 0),
        16: ("A-2", 1, 0, 0), 20: ("C#3", 1, 0, 0), 24: ("E-3", 1, 0, 0), 28: ("D-3", 1, 0, 0),
        32: ("G-2", 1, 0, 0), 36: ("A#2", 1, 0, 0), 40: ("D-3", 1, 0, 0), 44: ("C#3", 1, 0, 0),
        48: ("D-3", 1, 0, 0), 50: ("E-3", 1, 0, 0), 52: ("F-3", 1, 0, 0), 54: ("G-3", 1, 0, 0),
        56: ("A-3", 1, 0x4, 0x44), 60: ("E-3", 1, 0, 0),
    }
    p7_harm = {
        0: ("A#1", 2, 0x0, 0x47), 16: ("A-1", 2, 0x0, 0x47),
        32: ("G-1", 2, 0x0, 0x37), 48: ("A-1", 2, 0x0, 0x47),
    }
    p7_bass = {}
    for r in range(0, 64, 4):
        bn = ["A#1", "F-2", "A#1", "D-2", "A-1", "E-2", "A-1", "C#2",
              "G-1", "D-2", "G-1", "A#1", "A-1", "A-1", "E-2", "A-1"][r // 4]
        p7_bass[r] = (bn, 3, 0, 0)

    patterns = [
        build_pattern([p0_lead, p0_harm, p0_bass, drum_groove()]),
        build_pattern([p1_lead, p1_harm, p1_bass, drum_groove()]),
        build_pattern([p2_lead, p2_harm, p2_bass, drum_groove()]),
        build_pattern([p3_lead, p3_harm, p3_bass, p3_drum]),
        build_pattern([p4_lead, p4_harm, p4_bass, p4_drum]),
        build_pattern([p5_lead, p5_harm, p5_bass, p4_drum]),
        build_pattern([p6_lead, p6_harm, p6_bass, p6_drum]),
        build_pattern([p7_lead, p7_harm, p7_bass, p6_drum]),
    ]

    # Instrument table (6 instruments shared across songs)
    # (blob_id, vol 0..64, finetune, flags (bit0=loop), loop_start, loop_end)
    insts = [
        (0, 52, 0, 1, 0, len(blob_pulse25)),   # 1: 25% pulse lead
        (1, 38, 0, 1, 0, len(blob_square50)),  # 2: 50% square arp/harm
        (2, 56, 0, 1, 0, len(blob_tri)),       # 3: triangle bass
        (3, 60, 0, 0, 0, 0),                   # 4: kick
        (4, 52, 0, 0, 0, 0),                   # 5: snare
        (5, 36, 0, 0, 0, 0),                   # 6: hi-hat
    ]

    num_songs = 4
    num_blobs = len(blobs)
    num_pats = len(patterns)

    hdr_sz = 16
    song_sz = 136
    blob_sz = 8
    inst_sz = 12

    songs_off = hdr_sz
    blobs_off = songs_off + num_songs * song_sz
    insts_off = blobs_off + num_blobs * blob_sz
    pats_off = insts_off + len(insts) * inst_sz
    sample_data_off = pats_off + num_pats * 1024

    # Header: magic[4], num_songs, num_blobs, codec(PCM8=5), flags, num_patterns(u16), reserved(u16), pat_data_off(u32)
    out = bytearray()
    out.extend(struct.pack("<4sBBBBHHI", b"UZM1", num_songs, num_blobs, 5, 0, num_pats, 0, pats_off))

    # Song 0: Sunny Kingdom Overworld (pat_base 0, orders: 0, 1, 2, 1)
    orders0 = bytes([0, 1, 2, 1] + [0] * 124)
    out.extend(struct.pack("<BBBB128sI", 4, 0, 3, len(insts), orders0, insts_off))

    # Song 1: Stage Clear Fanfare (pat_base 3, orders: 0)
    orders1 = bytes([0] + [0] * 127)
    out.extend(struct.pack("<BBBB128sI", 1, 3, 1, len(insts), orders1, insts_off))

    # Song 2: Crystal Cavern Underground (pat_base 4, orders: 0, 0, 1, 0)
    orders2 = bytes([0, 0, 1, 0] + [0] * 124)
    out.extend(struct.pack("<BBBB128sI", 4, 4, 2, len(insts), orders2, insts_off))

    # Song 3: Twilight Fortress Castle (pat_base 6, orders: 0, 1, 0, 1)
    orders3 = bytes([0, 1, 0, 1] + [0] * 124)
    out.extend(struct.pack("<BBBB128sI", 4, 6, 2, len(insts), orders3, insts_off))

    # Blob descriptors
    cur_off = sample_data_off
    for b in blobs:
        out.extend(struct.pack("<II", cur_off, len(b)))
        cur_off += len(b)

    # Instrument descriptors
    for bid, vol, ft, fl, ls, le in insts:
        out.extend(struct.pack("<BBBBII", bid, vol, ft, fl, ls, le))

    assert len(out) == pats_off
    for p in patterns:
        out.extend(p)
    assert len(out) == sample_data_off
    for b in blobs:
        out.extend(b)

    return bytes(out)


def fmt_c_array(name, data, progmem=True):
    attr = " PROGMEM" if progmem else ""
    lines = [f"static const uint8_t {name}[{len(data)}]{attr} = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    tiles = make_tiles()
    tiles_blob = b"".join(tiles)
    map_clouds, map_mtn, map_hills, levels = make_parallax_maps()
    sprites_blob, spr_off = make_sprites()
    font_blob = make_font_4x6()
    uzm1_blob = make_uzm1_music()

    all_fg = b"".join(lv[0] for lv in levels)
    all_over = b"".join(lv[1] for lv in levels)
    all_pal = bytes(c for p in PALETTES for c in p)

    out_path = os.path.join(OUT_DIR, "assets_data.h")
    with open(out_path, "w") as f:
        f.write("/* Auto-generated by tools/gen_assets.py - DO NOT EDIT */\n")
        f.write("#ifndef ASSETS_DATA_H\n#define ASSETS_DATA_H\n\n")
        f.write("#include <stdint.h>\n")
        f.write("#ifdef __AVR__\n#include <avr/pgmspace.h>\n#else\n#define PROGMEM\n#endif\n\n")
        f.write(f"#define NUM_TILES_4BPP {len(tiles)}u\n")
        f.write(f"#define NUM_LEVELS {len(levels)}u\n")
        f.write("#define FG_MAP_W 128u\n#define FG_MAP_H 14u\n")
        f.write("#define FG_MAP_BYTES (FG_MAP_W * FG_MAP_H)\n")
        f.write("#define BG_MAP_W 32u\n")
        f.write("#define CLOUDS_MAP_H 5u\n#define MTN_MAP_H 7u\n#define HILLS_MAP_H 8u\n")
        f.write("#define OVER_MAP_H 1u\n#define OVER_MAP_BYTES 64u\n")
        f.write("#define LEVEL_ENEMIES 10u\n\n")
        for k, v in spr_off.items():
            f.write(f"#define SPR_OFF_{k} {v}u\n")
        f.write("\n")
        f.write(fmt_c_array("g_palettes_rgb332", all_pal, progmem=True) + "\n\n")
        f.write(fmt_c_array("g_tiles_4bpp", tiles_blob) + "\n\n")
        f.write(fmt_c_array("g_map_clouds", map_clouds) + "\n\n")
        f.write(fmt_c_array("g_map_mtn", map_mtn) + "\n\n")
        f.write(fmt_c_array("g_map_hills", map_hills) + "\n\n")
        f.write(fmt_c_array("g_levels_fg", all_fg) + "\n\n")
        f.write(fmt_c_array("g_levels_over", all_over) + "\n\n")
        # Per-level metadata tables (PROGMEM)
        f.write("static const uint16_t g_level_enemy_x[NUM_LEVELS][LEVEL_ENEMIES] PROGMEM = {\n")
        for lv in levels:
            f.write("    { " + ", ".join(str(x) for x in lv[2]) + " },\n")
        f.write("};\n\n")
        f.write("static const uint8_t g_level_enemy_y[NUM_LEVELS][LEVEL_ENEMIES] PROGMEM = {\n")
        for lv in levels:
            f.write("    { " + ", ".join(str(y) for y in lv[3]) + " },\n")
        f.write("};\n\n")
        f.write("static const uint8_t g_level_enemy_type[NUM_LEVELS][LEVEL_ENEMIES] PROGMEM = {\n")
        for lv in levels:
            f.write("    { " + ", ".join(str(t) for t in lv[4]) + " },\n")
        f.write("};\n\n")
        f.write("static const uint8_t g_level_mush_tx[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[5]) for lv in levels) + " };\n")
        f.write("static const uint8_t g_level_mush_ty[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[6]) for lv in levels) + " };\n")
        f.write("static const uint8_t g_level_song[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[7]) for lv in levels) + " };\n")
        f.write("static const uint16_t g_level_flag_x[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[8]) for lv in levels) + " };\n\n")
        f.write(fmt_c_array("g_sprites_4bpp", sprites_blob) + "\n\n")
        f.write(fmt_c_array("g_font_4x6", font_blob) + "\n\n")
        f.write(f"#define UZM1_PACK_LEN {len(uzm1_blob)}UL\n")
        f.write(f"#define UZM1_PACK_CRC32 0x{(zlib.crc32(uzm1_blob) & 0xFFFFFFFF):08X}UL\n\n")
        f.write(fmt_c_array("g_uzm1_pack", uzm1_blob) + "\n\n")
        f.write("#endif\n")

    total = (len(all_pal) + len(tiles_blob) + len(map_clouds) + len(map_mtn) + len(map_hills) +
             len(all_fg) + len(all_over) + len(sprites_blob) + len(font_blob) + len(uzm1_blob))
    print(f"Generated {out_path}:")
    print(f"  Palettes ({len(PALETTES)} x 16B): {len(all_pal)} B")
    print(f"  Tiles ({len(tiles)} x 32B): {len(tiles_blob)} B")
    print(f"  Maps + 4 FG + 4 Overlays: {len(map_clouds)+len(map_mtn)+len(map_hills)+len(all_fg)+len(all_over)} B")
    print(f"  Sprites (4bpp): {len(sprites_blob)} B")
    print(f"  Font 4x6: {len(font_blob)} B")
    print(f"  UZM1 Chiptune Pack (4 songs): {len(uzm1_blob)} B")
    print(f"  TOTAL PROGMEM assets: {total} B")


if __name__ == "__main__":
    main()
