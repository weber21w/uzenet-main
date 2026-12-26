#!/usr/bin/env python3
"""
gen_assets.py - Generate 16-color packed-4bpp parallax tiles, 4 Sonic-inspired Zones,
packed-4bpp Sonic & Badnik sprites, 4x6 HUD font, and an original 4-song Genesis-style
UZM1 ProTracker chiptune pack for UzeSonic16.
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


# 4 Distinct 16-Color Sonic Zone Palettes (index 0 = sky/bg & transparent key!)
# Core character & pickup indices remain iconic across all 4 Zones:
#   1=Black, 2=White, B(11)=Sonic Peach, C(12)=Sonic Red, D(13)=Dark Red,
#   E(14)=Ring Gold, F(15)=Sonic Cobalt Blue!
PALETTES = [
    # Zone 1: GREEN HILL ZONE (Azure sky, waterfalls, checkerboard soil, lush emerald grass!)
    [
        rgb332(1, 4, 3),  # 0:  Bright Azure Sky (transparent key)
        rgb332(0, 0, 0),  # 1:  Pure Black (outlines, eyes)
        rgb332(7, 7, 3),  # 2:  Pure White (gloves, clouds, shoe buckles, ring glint)
        rgb332(4, 6, 3),  # 3:  Sparkling Cyan Ocean Horizon / Cloud Shadow
        rgb332(1, 2, 2),  # 4:  Distant Azure-Slate Mountain Shadow
        rgb332(2, 4, 3),  # 5:  Distant Sunlit Blue Mountain Ridge / Ocean Mid
        rgb332(0, 3, 0),  # 6:  Deep Emerald Green (grass shade, palms)
        rgb332(1, 6, 0),  # 7:  Lush Green Hill Grass / Foliage
        rgb332(4, 7, 0),  # 8:  Sunlit Lime Grass Rim / Highlight
        rgb332(3, 1, 0),  # 9:  Dark Checkerboard Soil Brown
        rgb332(6, 3, 0),  # A:  Warm Checkerboard Soil Tan/Ochre
        rgb332(7, 5, 1),  # B:  Sonic Peach / Muzzle / Soil Rim
        rgb332(7, 1, 0),  # C:  Sonic Red Sneakers / Red Spring / Motobug
        rgb332(4, 0, 0),  # D:  Deep Crimson Shadow
        rgb332(7, 6, 0),  # E:  Radiant Ring Gold / Sunflower / Yellow Spring
        rgb332(1, 3, 3),  # F:  Vibrant Sonic Cobalt Blue!
    ],
    # Zone 2: MARBLE RUINS ZONE (Volcanic sunset sky, Greco-Roman purple-grey marble, lava!)
    [
        rgb332(3, 1, 2),  # 0:  Volcanic Violet-Dusk Sky (transparent key)
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White
        rgb332(6, 3, 1),  # 3:  Warm Sunset Amber Mist
        rgb332(2, 1, 1),  # 4:  Distant Volcanic Peak Shadow
        rgb332(4, 2, 2),  # 5:  Distant Sunset Ridge / Aqueducts
        rgb332(0, 3, 1),  # 6:  Deep Ancient Moss Green
        rgb332(1, 5, 1),  # 7:  Weathered Ruin Grass / Vines
        rgb332(4, 6, 1),  # 8:  Sunlit Moss Highlight
        rgb332(2, 2, 2),  # 9:  Dark Carved Marble Shadow
        rgb332(4, 4, 2),  # A:  Light Carved Marble Stone
        rgb332(7, 5, 1),  # B:  Sonic Peach / Muzzle
        rgb332(7, 1, 0),  # C:  Sonic Red / Molten Lava Core
        rgb332(4, 0, 0),  # D:  Deep Magma Crimson
        rgb332(7, 6, 0),  # E:  Ring Gold / Lava Crest
        rgb332(1, 3, 3),  # F:  Vibrant Sonic Cobalt Blue!
    ],
    # Zone 3: STAR LIGHT ZONE (Midnight indigo city skyline, steel girders, neon lights!)
    [
        rgb332(0, 0, 1),  # 0:  Midnight Indigo City Sky (transparent key)
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White (stars, moon, gloves)
        rgb332(1, 2, 3),  # 3:  City Horizon Neon Blue Mist
        rgb332(1, 1, 2),  # 4:  Distant Skyscraper Silhouette
        rgb332(2, 2, 3),  # 5:  Lit Skyscraper Towers
        rgb332(0, 3, 2),  # 6:  Deep Neon Teal Girder Trim
        rgb332(0, 6, 3),  # 7:  Electric Cyan Highway Rail
        rgb332(4, 7, 3),  # 8:  Bright Neon Cyan Highlight
        rgb332(1, 1, 1),  # 9:  Dark Midnight Steel Girder
        rgb332(3, 3, 2),  # A:  Brushed Steel Deck Plating
        rgb332(7, 5, 1),  # B:  Sonic Peach / Muzzle
        rgb332(7, 1, 0),  # C:  Sonic Red Sneakers / Neon Red
        rgb332(4, 0, 0),  # D:  Dark Red Shadow
        rgb332(7, 6, 0),  # E:  Ring Gold / Streetlamp Glow
        rgb332(1, 3, 3),  # F:  Vibrant Sonic Cobalt Blue!
    ],
    # Zone 4: SCRAP BRAIN ZONE (Storm-slate fortress sky, factory gears, toxic conduits!)
    [
        rgb332(1, 1, 1),  # 0:  Storm Industrial Slate Sky (transparent key)
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White
        rgb332(3, 2, 1),  # 3:  Smog / Searchlight Haze
        rgb332(2, 1, 1),  # 4:  Distant Smokestack Shadow
        rgb332(4, 2, 1),  # 5:  Distant Factory Steel / Copper Glow
        rgb332(0, 3, 0),  # 6:  Dark Toxic Conduit Green
        rgb332(1, 6, 0),  # 7:  Glowing Chemical Pipe Green
        rgb332(5, 7, 1),  # 8:  Neon Acid Highlight
        rgb332(2, 1, 1),  # 9:  Dark Riveted Iron Plate
        rgb332(4, 3, 1),  # A:  Weathered Brass/Copper Girder
        rgb332(7, 5, 1),  # B:  Sonic Peach / Muzzle
        rgb332(7, 1, 0),  # C:  Sonic Red / Plasma Reactor Core
        rgb332(4, 0, 0),  # D:  Deep Reactor Crimson
        rgb332(7, 6, 0),  # E:  Ring Gold / Hazard Stripes
        rgb332(1, 3, 3),  # F:  Vibrant Sonic Cobalt Blue!
    ],
]

CHAR_MAP = {
    ".": 0, "0": 0,
    "1": 1, "2": 2, "3": 3, "4": 4, "5": 5, "6": 6, "7": 7,
    "8": 8, "9": 9, "A": 10, "B": 11, "C": 12, "D": 13, "E": 14, "F": 15,
}


def pack_4bpp_rows(rows):
    out = bytearray()
    for r in rows:
        assert len(r) % 2 == 0, f"Row width must be even: {len(r)}"
        for x in range(0, len(r), 2):
            hi = CHAR_MAP[r[x]]
            lo = CHAR_MAP[r[x + 1]]
            out.append((hi << 4) | lo)
    return bytes(out)


def make_tiles():
    """Create 68 richly detailed 8x8 packed-4bpp tiles (32 B each = 2,176 B)."""
    tiles = []

    def add(rows):
        assert len(rows) == 8 and all(len(r) == 8 for r in rows), f"Bad tile {len(tiles)}"
        tiles.append(pack_4bpp_rows(rows))
        return len(tiles) - 1

    # 0: Empty / transparent
    add(["........"] * 8)

    # ---- Layer 0: Fluffy Clouds & Sun/Stars (tiles 1..10) ----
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
        "33222233",
        "33333333",
        "33333333",
        "........",
        "........",
    ])
    # 6: Cloud bottom-right
    add([
        "22222222",
        "22222222",
        "22222223",
        "2222233.",
        "333333..",
        "3333....",
        "........",
        "........",
    ])
    # 7..10: Radiant Sun / Crescent Moon / Starfield 2x2
    add([
        "........",
        "....EE..",
        "...E22E.",
        "..E2222E",
        "..E22222",
        ".E222222",
        ".E222222",
        ".E222222",
    ])
    add([
        "........",
        "..EE....",
        ".E22E...",
        "E2222E..",
        "22222E..",
        "222222E.",
        "222222E.",
        "222222E.",
    ])
    add([
        ".E222222",
        ".E222222",
        "..E22222",
        "..E2222E",
        "...E22E.",
        "....EE..",
        "........",
        "........",
    ])
    add([
        "222222E.",
        "222222E.",
        "22222E..",
        "E2222E..",
        ".E22E...",
        "..EE....",
        "........",
        "........",
    ])

    # ---- Layer 1: Distant Jagged Mountains & Waterfalls (tiles 11..18) ----
    # 11: Mountain peak left
    add([
        ".......5",
        "......55",
        ".....555",
        "....5554",
        "...55544",
        "..555444",
        ".5554444",
        "55544444",
    ])
    # 12: Mountain peak right
    add([
        "5.......",
        "45......",
        "445.....",
        "4445....",
        "44445...",
        "444445..",
        "4444445.",
        "44444445",
    ])
    # 13: Mountain snow/sunlit peak cap
    add([
        "...22...",
        "..2222..",
        ".222522.",
        ".555554.",
        "55554444",
        "55544444",
        "55444444",
        "54444444",
    ])
    # 14: Mountain solid ridge fill
    add([
        "55444444",
        "54444444",
        "44444444",
        "44445444",
        "44455444",
        "44444444",
        "44444444",
        "44444444",
    ])
    # 15: Distant Waterfall Top (Green Hill signature!)
    add([
        "44322344",
        "44322344",
        "44232344",
        "44323244",
        "44322344",
        "44232344",
        "44323244",
        "44322344",
    ])
    # 16: Distant Waterfall Splash
    add([
        "44322344",
        "44232344",
        "44323244",
        "43322334",
        "32233223",
        "33333333",
        "55555555",
        "55355355",
    ])
    # 17: Mountain valley saddle
    add([
        "5......5",
        "45....55",
        "445..554",
        "44455544",
        "44444444",
        "44444444",
        "44444444",
        "44444444",
    ])
    # 18: Lit tower / skyline ridge accent
    add([
        "..4554..",
        "..4E54..",
        "..4554..",
        ".445544.",
        ".4E55E4.",
        "44455444",
        "44455444",
        "44455444",
    ])

    # ---- Layer 2: Sparkling Ocean Horizon & Distant Green Islands (tiles 19..28) ----
    # 19: Sparkling ocean horizon top
    add([
        "........",
        "........",
        "33333333",
        "55225555",
        "55555225",
        "55335555",
        "55555335",
        "FFFFFFFF",
    ])
    # 20: Sparkling ocean deep band
    add([
        "FF55FFFF",
        "FFFFFF55",
        "FFF33FFF",
        "FFFFFFFF",
        "F55FFFFF",
        "FFFF55FF",
        "FFFFFFFF",
        "33FFFF33",
    ])
    # 21: Distant Green Island Left
    add([
        "........",
        "........",
        "......88",
        "....8877",
        "..887777",
        ".8777666",
        "77766666",
        "33333333",
    ])
    # 22: Distant Green Island Mid
    add([
        "........",
        "..8888..",
        "88777788",
        "77777777",
        "77766777",
        "66666666",
        "66666666",
        "33333333",
    ])
    # 23: Distant Green Island Right
    add([
        "........",
        "........",
        "88......",
        "7788....",
        "777788..",
        "6667778.",
        "66666777",
        "33333333",
    ])
    # 24: Distant Island Palm Silhouette
    add([
        "..7667..",
        ".776677.",
        "...66...",
        "...66...",
        "..8888..",
        "88777788",
        "77666677",
        "33333333",
    ])
    # 25: Midground Ocean Wave Shimmer A
    add([
        "55555555",
        "52255555",
        "55555225",
        "55335555",
        "FFFFFFFF",
        "FFF55FFF",
        "FFFFFFFF",
        "F33FFFFF",
    ])
    # 26: Midground Ocean Wave Shimmer B
    add([
        "55555555",
        "55522555",
        "55555522",
        "53355555",
        "FFFFFFFF",
        "F55FFFFF",
        "FFFFF55F",
        "FFFFFFFF",
    ])
    # 27: Distant Cliff / Ruin Arch Left
    add([
        "........",
        "....6666",
        "...67777",
        "..677666",
        "..676666",
        ".6666666",
        ".6666666",
        "33333333",
    ])
    # 28: Distant Cliff / Ruin Arch Right
    add([
        "........",
        "6666....",
        "77776...",
        "666776..",
        "666676..",
        "6666666.",
        "6666666.",
        "33333333",
    ])

    # ---- Layer 3: Playfield 1.0x Tiles (29..59) ----
    # 29: GREEN HILL CHECKERBOARD TOP (Iconic lush grass overhang + checkerboard dirt!)
    add([
        "88888888",
        "77887788",
        "77777777",
        "67766776",
        "61661661",
        "9999AAAA",
        "9999AAAA",
        "9999AAAA",
    ])
    # 30: GREEN HILL CHECKERBOARD FILL (Iconic 4x4 brown/tan Genesis checkerboard!)
    add([
        "AAAA9999",
        "AAAA9999",
        "AAAA9999",
        "AAAA9999",
        "9999AAAA",
        "9999AAAA",
        "9999AAAA",
        "9999AAAA",
    ])
    # 31: SLOPE UP 45 deg (/) - Walkable grass-topped checkerboard ramp!
    add([
        ".......8",
        "......87",
        ".....877",
        "....8776",
        "...87769",
        "..87769A",
        ".87769AA",
        "87769AAA",
    ])
    # 32: SLOPE DOWN 45 deg (\) - Walkable grass-topped checkerboard ramp!
    add([
        "8.......",
        "78......",
        "778.....",
        "6778....",
        "96778...",
        "A96778..",
        "AA96778.",
        "AAA96778",
    ])
    # 33: HIGH-SPEED SUSPENSION BRIDGE / STEEL GIRDER (one-way / solid bridge deck)
    add([
        "1BBBBBB1",
        "1AAEEAA1",
        "19999991",
        "11111111",
        ".1....1.",
        "........",
        "........",
        "........",
    ])
    # 34: CHECKERED STONE / LOOP ARCH BLOCK (solid)
    add([
        "1BBBBBB1",
        "BAAA9991",
        "BAAA9991",
        "B999AAA1",
        "B999AAA1",
        "B999AAA1",
        "B999AAA1",
        "11111111",
    ])
    # 35: GOLDEN RING (Iconic sparkling Sonic ring!)
    add([
        "..1EE1..",
        ".1E22E1.",
        "1E211EE1",
        "1E1..1E1",
        "1E1..1E1",
        "1EE11AE1",
        ".1EAAE1.",
        "..1AA1..",
    ])
    # 36: RED UPWARD SPRING (Classic bouncy pad!)
    add([
        "1CCCCCC1",
        "1C222CC1",
        "1DDDDDD1",
        "..1EE1..",
        ".1E11E1.",
        "..1EE1..",
        "1AAAAAA1",
        "11111111",
    ])
    # 37: YELLOW SUPER SPRING (Mega height bounce!)
    add([
        "1EEEEEE1",
        "1E222EE1",
        "1CCCCCC1",
        "..1AA1..",
        ".1A11A1.",
        "..1AA1..",
        "1AAAAAA1",
        "11111111",
    ])
    # 38: SPEED DASH PANEL (>>> Turbo Boost Pad embedded in floor!)
    add([
        "11111111",
        "1CE2CE21",
        "1ECE2CE1",
        "1CE2CE21",
        "11111111",
        "9999AAAA",
        "9999AAAA",
        "9999AAAA",
    ])
    # 39: ITEM MONITOR - +10 RINGS (CRT Box!)
    add([
        "1AAAAAA1",
        "A111111A",
        "A1.EE.1A",
        "A1E11E1A",
        "A1E11E1A",
        "A1.EE.1A",
        "A111111A",
        "19999991",
    ])
    # 40: ITEM MONITOR - BLUE SHIELD (CRT Box!)
    add([
        "1AAAAAA1",
        "A111111A",
        "A1.FF.1A",
        "A1F22F1A",
        "A1F22F1A",
        "A1.FF.1A",
        "A111111A",
        "19999991",
    ])
    # 41: ITEM MONITOR - SPEED SHOES (CRT Box!)
    add([
        "1AAAAAA1",
        "A111111A",
        "A1..CC1A",
        "A1.C2C1A",
        "A1CCCC1A",
        "A122221A",
        "A111111A",
        "19999991",
    ])
    # 42: ITEM MONITOR - INVINCIBILITY STARS (CRT Box!)
    add([
        "1AAAAAA1",
        "A111111A",
        "A1.2..1A",
        "A12E2.1A",
        "A1.2.E1A",
        "A1..E21A",
        "A111111A",
        "19999991",
    ])
    # 43: SMASHED MONITOR PEDESTAL (non-solid debris)
    add([
        "........",
        "........",
        "........",
        "........",
        "........",
        ".1.11.1.",
        "199AA991",
        "11111111",
    ])
    # 44: SPIKES (Sharp metallic upward hazard!)
    add([
        ".1....1.",
        ".21..12.",
        "12A11A21",
        "12A11A21",
        "12AA1AA1",
        "12AA1AA1",
        "19999991",
        "11111111",
    ])
    # 45: PALM TREE TRUNK (Green Hill decorative!)
    add([
        "..1AA1..",
        "..19A1..",
        "..1AA1..",
        "..19A1..",
        "..1AA1..",
        "..19A1..",
        "..1AA1..",
        "..19A1..",
    ])
    # 46: PALM CANOPY LEFT
    add([
        "....8888",
        "..887777",
        ".8777667",
        "87766677",
        "766..66.",
        "6.......",
        "........",
        "........",
    ])
    # 47: PALM CANOPY CENTER
    add([
        ".888888.",
        "87777778",
        "77677677",
        "66199166",
        "..1A91..",
        "..19A1..",
        "..1AA1..",
        "..19A1..",
    ])
    # 48: PALM CANOPY RIGHT
    add([
        "8888....",
        "777788..",
        "7667778.",
        "77666778",
        ".66..667",
        ".......6",
        "........",
        "........",
    ])
    # 49: GIANT SUNFLOWER TOP
    add([
        "..EEEE..",
        ".EE99EE.",
        "EE9AA9EE",
        "EE9AA9EE",
        ".EE99EE.",
        "..EEEE..",
        "...77...",
        "..7777..",
    ])
    # 50: SUNFLOWER STEM
    add([
        "...77...",
        "..877...",
        "...778..",
        "...77...",
        "..677...",
        "...776..",
        "...66...",
        "...66...",
    ])
    # 51: GOAL SIGNPOST POLE
    add([
        "...121..",
        "...1A1..",
        "...121..",
        "...1A1..",
        "...121..",
        "...1A1..",
        "..1AAA1.",
        ".1111111",
    ])
    # 52: SIGNPOST TOP (EGGMAN / ROBOTNIK!)
    add([
        "1EEEEEE1",
        "E1CCCC1E",
        "E1C22C1E",
        "E1BBBB1E",
        "E199991E",
        "E1CBB91E",
        "E111111E",
        "1EEEEEE1",
    ])
    # 53: SIGNPOST TOP (SONIC VICTORY FACE!)
    add([
        "1EEEEEE1",
        "E1FFFF1E",
        "E1F22F1E",
        "E1F11F1E",
        "E1BBBB1E",
        "E1B11B1E",
        "E111111E",
        "1EEEEEE1",
    ])
    # 54: MOLTEN LAVA / TOXIC PLASMA SURFACE (hazard!)
    add([
        "........",
        ".EE..EE.",
        "ECCEECCE",
        "CCCCCCCC",
        "CCEECCEC",
        "CDCCCCDC",
        "DDCDDDCD",
        "DDDDDDDD",
    ])
    # 55: MOLTEN LAVA / PLASMA DEEP FILL (hazard!)
    add([
        "DDCDDDCD",
        "DDDDDDDD",
        "CCDDDDCC",
        "DDDCCDDD",
        "DDDDDDDD",
        "CDDDDDDC",
        "DDDDDDDD",
        "DDDDDDDD",
    ])
    # 56: LOOP ARCH UPPER-LEFT (classic checkerboard decorative arch!)
    add([
        "....1888",
        "..187766",
        ".18769AA",
        ".1769AAA",
        "1876AA99",
        "1769AA99",
        "176999..",
        "1699....",
    ])
    # 57: LOOP ARCH UPPER-RIGHT
    add([
        "8881....",
        "667781..",
        "AA96781.",
        "AAA9671.",
        "99AA6781",
        "99AA9671",
        "..999671",
        "....9961",
    ])
    # 58: STARPOST / CHECKPOINT LAMP
    add([
        "..1CC1..",
        ".1C22C1.",
        "..1CC1..",
        "...121..",
        "...1F1..",
        "...121..",
        "..1AAA1.",
        ".1111111",
    ])
    # 59: DECORATIVE TOTEM / RUIN PILLAR / LAMP POST
    add([
        "..1AA1..",
        ".1AEEAA1",
        "..1991..",
        "..1AA1..",
        ".1A22AA1",
        "..1991..",
        "..1AA1..",
        ".1999991",
    ])

    # ---- Layer 4: 1.5x Foreground Parallax Overlay Tiles (60..67) ----
    # 60: Foreground overhanging palm frond / vine left
    add([
        "66667777",
        "66777887",
        ".6778766",
        "..6766..",
        "...66...",
        "........",
        "........",
        "........",
    ])
    # 61: Foreground overhanging palm frond / vine right
    add([
        "77776666",
        "78877766",
        "6678776.",
        "..6676..",
        "...66...",
        "........",
        "........",
        "........",
    ])
    # 62: Foreground grass tuft / foliage bottom-left
    add([
        "........",
        "........",
        "........",
        "........",
        "..8...8.",
        ".876.876",
        "67766776",
        "66666666",
    ])
    # 63: Foreground grass tuft / flower bottom-right
    add([
        "........",
        "........",
        "........",
        "....EE..",
        ".8..E9E.",
        "876.876.",
        "67766776",
        "66666666",
    ])
    # 64: Foreground marble arch / girder top
    add([
        "199AA991",
        "1AAAAAA1",
        "19999991",
        ".1....1.",
        "........",
        "........",
        "........",
        "........",
    ])
    # 65: Foreground hanging lantern / glowing chain
    add([
        "...191..",
        "...191..",
        "..1EE1..",
        "..1221..",
        "...11...",
        "........",
        "........",
        "........",
    ])
    # 66: Foreground marble ruin / steel girder bottom
    add([
        "........",
        "........",
        "........",
        "........",
        ".1AAAA1.",
        "1AA99AA1",
        "199AA991",
        "11111111",
    ])
    # 67: Foreground industrial hazard pipe bottom
    add([
        "........",
        "........",
        "........",
        "........",
        "1EE11EE1",
        "11EE11EE",
        "19999991",
        "11111111",
    ])

    assert len(tiles) == 68, f"Expected 68 tiles, got {len(tiles)}"
    return tiles


def make_parallax_maps():
    """Create 32-wide wrapping parallax BG layers + 4 distinct 128x14 Sonic Zones + 1.5x overlays."""
    # Layer 0: Clouds & Radiant Sun (32 x 5 = 160 B)
    clouds = [[0] * 32 for _ in range(5)]
    clouds[1][26] = 7; clouds[1][27] = 8
    clouds[2][26] = 9; clouds[2][27] = 10
    for cx, cy in [(2, 1), (11, 2), (19, 1), (28, 3)]:
        clouds[cy][cx % 32] = 1
        clouds[cy][(cx + 1) % 32] = 2
        clouds[cy][(cx + 2) % 32] = 3
        clouds[cy + 1][cx % 32] = 4
        clouds[cy + 1][(cx + 1) % 32] = 5
        clouds[cy + 1][(cx + 2) % 32] = 6

    # Layer 1: Distant Jagged Mountains + Waterfalls + Skyline Towers (32 x 7 = 224 B)
    mtn = [[0] * 32 for _ in range(7)]
    peaks = [
        (3, 1), (10, 2), (17, 1), (24, 2), (30, 1)
    ]
    for px, py in peaks:
        mtn[py][px % 32] = 13
        for dy in range(1, 7 - py):
            mtn[py + dy][(px - dy) % 32] = 11
            mtn[py + dy][(px + dy) % 32] = 12
            for dx in range(-dy + 1, dy):
                mtn[py + dy][(px + dx) % 32] = 14
    # Add signature waterfalls & lit ridge accents!
    for wx in (6, 20):
        for wy in range(3, 6):
            mtn[wy][wx] = 15
        mtn[6][wx] = 16
    mtn[4][13] = 18
    mtn[4][27] = 18

    # Layer 2: Sparkling Ocean Horizon & Distant Tropical Islands (32 x 8 = 256 B)
    ocean = [[0] * 32 for _ in range(8)]
    for x in range(32):
        ocean[4][x] = 19
        ocean[5][x] = 25 if (x & 1) == 0 else 26
        ocean[6][x] = 20
        ocean[7][x] = 20
    # Distant green islands with palms!
    for ix in (2, 13, 24):
        ocean[3][ix % 32] = 21
        ocean[3][(ix + 1) % 32] = 22
        ocean[3][(ix + 2) % 32] = 24
        ocean[3][(ix + 3) % 32] = 23
    # Distant arch ruins
    ocean[3][8] = 27; ocean[3][9] = 28

    # ---- Helper for building 128 x 14 Sonic Zones ----
    # Note: Playfield rows 0..13 (row 0..1 = top sky/HUD, rows 2..11 = playable area, rows 12..13 = ground base)
    # Wait: FB_H=96 px = 12 tiles tall! Viewport shows rows 0..11 (or scroll y=16 -> rows 2..13!).
    # Just like UzeMario16: fg_sy = 16 -> screen Y=0..95 shows FG rows 2..13!
    # So row 2 is top of screen (HUD is Y=0..7 = row 2), row 12 is main ground top, row 13 is deep fill!
    W, H = 128, 14

    def new_fg():
        return [[0] * W for _ in range(H)]

    def fill_ground(fg, x0, x1, top_y=12):
        for x in range(max(0, x0), min(W, x1)):
            fg[top_y][x] = 29
            for y in range(top_y + 1, H):
                fg[y][x] = 30

    def add_hill(fg, x_start, flat_w, top_y=10, base_y=12):
        """Smooth walkable 45-degree up-ramp, flat plateau, and 45-degree down-ramp!"""
        h = base_y - top_y
        # Up slope
        for i in range(h):
            x = x_start + i
            y = base_y - 1 - i
            if 0 <= x < W and 0 <= y < H:
                fg[y][x] = 31
                for fy in range(y + 1, H):
                    fg[fy][x] = 30
        # Flat plateau
        px0 = x_start + h
        for x in range(px0, px0 + flat_w):
            if 0 <= x < W:
                fg[top_y][x] = 29
                for fy in range(top_y + 1, H):
                    fg[fy][x] = 30
        # Down slope
        dx0 = px0 + flat_w
        for i in range(h):
            x = dx0 + i
            y = top_y + i
            if 0 <= x < W and 0 <= y < H:
                fg[y][x] = 32
                for fy in range(y + 1, H):
                    fg[fy][x] = 30

    def add_bridge(fg, x0, x1, y):
        for x in range(max(0, x0), min(W, x1)):
            fg[y][x] = 33

    def add_rings_line(fg, x0, count, y, step=2):
        for i in range(count):
            x = x0 + i * step
            if 0 <= x < W and 0 <= y < H and fg[y][x] == 0:
                fg[y][x] = 35

    def add_rings_arc(fg, x_center, y_peak, span=5):
        for i in range(span):
            dx = i - span // 2
            x = x_center + dx * 2
            y = y_peak + (1 if abs(dx) == 2 else 0)
            if 0 <= x < W and 0 <= y < H and fg[y][x] == 0:
                fg[y][x] = 35

    def add_palm(fg, x, ground_y=12, h=4):
        for dy in range(1, h):
            if 0 <= ground_y - dy < H:
                fg[ground_y - dy][x] = 45
        ty = ground_y - h
        if 0 <= ty < H:
            if x - 1 >= 0 and fg[ty][x - 1] == 0: fg[ty][x - 1] = 46
            fg[ty][x] = 47
            if x + 1 < W and fg[ty][x + 1] == 0: fg[ty][x + 1] = 48

    def add_sunflower(fg, x, ground_y=12):
        if ground_y - 1 >= 0 and fg[ground_y - 1][x] == 0: fg[ground_y - 1][x] = 50
        if ground_y - 2 >= 0 and fg[ground_y - 2][x] == 0: fg[ground_y - 2][x] = 49

    def add_loop_arch(fg, x0, ground_y=12):
        """Decorative checkered half-pipe/loop arch backdrop!"""
        if ground_y - 3 >= 0 and x0 + 3 < W:
            fg[ground_y - 3][x0] = 56
            fg[ground_y - 3][x0 + 1] = 34
            fg[ground_y - 3][x0 + 2] = 34
            fg[ground_y - 3][x0 + 3] = 57

    def add_lava(fg, x0, x1, top_y=12):
        for x in range(max(0, x0), min(W, x1)):
            fg[top_y][x] = 54
            for y in range(top_y + 1, H):
                fg[y][x] = 55

    def add_signpost(fg, x, ground_y=12):
        fg[ground_y - 1][x] = 51
        fg[ground_y - 2][x] = 52

    def make_overlay(top_l, top_r, bot_l, bot_r, spacing=8):
        top = [0] * 32
        bot = [0] * 32
        for x in range(0, 32, spacing):
            top[x % 32] = top_l
            top[(x + 1) % 32] = top_r
        for x in range(3, 32, spacing):
            bot[x % 32] = bot_l
            bot[(x + 1) % 32] = bot_r
        return bytes(top + bot)

    # Enemy type IDs: 1=MOTOBUG, 2=BUZZBOMBER, 3=CRABMEAT, 4=CHOPPER
    # =========================================================================
    # ZONE 1: GREEN HILL ZONE (Act 1) - Iconic high-speed hills, springs, rings!
    # =========================================================================
    fg0 = new_fg()
    fill_ground(fg0, 0, 44, 12)
    fill_ground(fg0, 47, 78, 12)   # bridge over gap 44..47
    fill_ground(fg0, 82, 128, 12)  # spring/gap jump 78..82

    # Scenic palms, sunflowers & iconic checkered archways
    for px in (4, 19, 51, 88, 108, 122):
        add_palm(fg0, px, 12, 4)
    for sx in (8, 29, 64, 96):
        add_sunflower(fg0, sx, 12)
    add_loop_arch(fg0, 34, 12)
    add_loop_arch(fg0, 92, 12)

    # Speed Dash Pad right near the start for instant Sonic thrill!
    fg0[12][10] = 38
    fg0[12][11] = 38
    add_rings_line(fg0, 12, 5, 11, step=2)

    # Rolling 45-degree Green Hill slope #1 + upper ring arc
    add_hill(fg0, 22, 5, top_y=10, base_y=12)
    add_rings_arc(fg0, 26, 8, span=5)

    # Red Spring launching to high-speed upper suspension bridge!
    fg0[11][32] = 36
    add_bridge(fg0, 34, 52, 6)
    add_rings_line(fg0, 36, 7, 5, step=2)
    fg0[5][49] = 39  # +10 Rings Monitor on high route!

    # Lower suspension bridge across waterfall gap (44..47)
    add_bridge(fg0, 43, 48, 11)
    add_rings_line(fg0, 44, 3, 10, step=1)

    # Item Monitors & Speed Pad mid-stage
    fg0[11][55] = 40  # Blue Shield Monitor!
    fg0[11][58] = 58  # Starpost Checkpoint!
    fg0[12][60] = 38  # Speed Boost Pad!

    # Big Green Hill slope #2 + Yellow Super Spring to sky route!
    add_hill(fg0, 62, 6, top_y=9, base_y=12)
    add_rings_arc(fg0, 68, 7, span=5)
    fg0[11][76] = 37  # Yellow Super Spring over gap 78..82!
    add_bridge(fg0, 79, 98, 6)
    add_rings_line(fg0, 81, 6, 5, step=2)
    fg0[5][94] = 41  # Speed Shoes Monitor!

    # Lower spikes hazard + final sprint hills
    fg0[11][86] = 44
    fg0[11][87] = 44
    add_hill(fg0, 99, 4, top_y=10, base_y=12)
    fg0[12][107] = 38
    add_rings_line(fg0, 109, 5, 11, step=2)
    fg0[11][115] = 42  # Invincibility Monitor!

    add_signpost(fg0, 120, 12)
    over0 = make_overlay(60, 61, 62, 63, spacing=8)
    en0_x = [160, 296, 360, 456, 540, 624, 720, 816, 888, 928]
    en0_y = [84,  84,  38,  84,  76,  84,  40,  84,  40,  84]
    en0_t = [1,   3,   2,   1,   4,   3,   2,   1,   2,   3]  # Motobug, Crabmeat, Buzzbomber, Chopper

    # =========================================================================
    # ZONE 2: MARBLE RUINS ZONE (Act 2) - Ancient columns, lava pools, springs!
    # =========================================================================
    fg1 = new_fg()
    fill_ground(fg1, 0, 26, 12)
    add_lava(fg1, 26, 36, 12)
    fill_ground(fg1, 36, 60, 12)
    add_lava(fg1, 60, 72, 12)
    fill_ground(fg1, 72, 95, 12)
    add_lava(fg1, 95, 104, 12)
    fill_ground(fg1, 104, 128, 12)

    # Marble columns & ruins
    for rx in (6, 18, 42, 76, 110, 123):
        fg1[11][rx] = 59
        fg1[10][rx] = 59
        fg1[9][rx] = 34
    add_loop_arch(fg1, 46, 12)

    fg1[12][10] = 38
    add_rings_line(fg1, 12, 5, 11, step=2)
    fg1[11][24] = 36  # Red spring over lava pool 1!
    add_bridge(fg1, 27, 35, 8)
    add_rings_line(fg1, 28, 4, 7, step=2)

    # Stepping marble platforms & high sanctuary
    add_hill(fg1, 38, 5, top_y=10, base_y=12)
    fg1[9][41] = 40  # Shield Monitor
    fg1[11][52] = 58  # Starpost
    fg1[11][58] = 37  # Super Spring over wide lava pool 2!
    add_bridge(fg1, 61, 71, 6)
    add_rings_line(fg1, 62, 5, 5, step=2)
    fg1[5][69] = 39  # +10 Rings

    # Lower marble stepping blocks inside lava pool 2
    for bx in (63, 64, 68, 69):
        fg1[10][bx] = 34
        fg1[11][bx] = 30

    # Fast ruin gauntlet
    fg1[11][79] = 44
    fg1[11][80] = 44
    add_hill(fg1, 82, 5, top_y=10, base_y=12)
    add_rings_arc(fg1, 86, 8, span=5)
    fg1[11][93] = 36  # Spring over lava pool 3
    add_bridge(fg1, 96, 103, 8)
    add_rings_line(fg1, 97, 3, 7, step=2)

    fg1[12][107] = 38
    fg1[11][113] = 42  # Invincibility
    add_rings_line(fg1, 109, 4, 11, step=2)
    add_signpost(fg1, 120, 12)
    over1 = make_overlay(64, 65, 66, 62, spacing=8)
    en1_x = [144, 240, 320, 392, 512, 544, 608, 704, 792, 888]
    en1_y = [84,  88,  84,  38,  88,  88,  84,  40,  88,  84]
    en1_t = [3,   4,   1,   2,   4,   4,   3,   2,   4,   1]

    # =========================================================================
    # ZONE 3: STAR LIGHT ZONE (Act 3) - Midnight neon skyway & turbo highways!
    # =========================================================================
    fg2 = new_fg()
    fill_ground(fg2, 0, 30, 12)
    fill_ground(fg2, 34, 64, 12)
    fill_ground(fg2, 69, 98, 12)
    fill_ground(fg2, 103, 128, 12)

    # Golden streetlamps along highway
    for lx in (5, 16, 40, 56, 75, 91, 112, 123):
        fg2[11][lx] = 59
        fg2[10][lx] = 58

    # Hyper-speed opening highway!
    fg2[12][9] = 38; fg2[12][10] = 38
    add_rings_line(fg2, 11, 7, 11, step=2)
    add_hill(fg2, 19, 5, top_y=10, base_y=12)
    fg2[11][28] = 37  # Super Spring to upper neon highway!

    # Upper skyway span 1 (long high-speed girder!)
    add_bridge(fg2, 30, 56, 5)
    add_rings_line(fg2, 32, 9, 4, step=2)
    fg2[4][52] = 41  # Speed Shoes!

    # Mid-level bridge across gap 30..34
    add_bridge(fg2, 30, 35, 10)
    fg2[11][45] = 40  # Shield
    fg2[12][48] = 38
    add_loop_arch(fg2, 50, 12)

    # Spring chain over gap 64..69!
    fg2[11][62] = 36
    add_bridge(fg2, 65, 70, 8)
    add_rings_arc(fg2, 67, 6, span=5)

    # Twin-deck Star Light highway
    add_hill(fg2, 74, 6, top_y=9, base_y=12)
    fg2[11][86] = 44; fg2[11][87] = 44
    fg2[11][96] = 37
    add_bridge(fg2, 98, 114, 6)
    add_rings_line(fg2, 100, 6, 5, step=2)
    fg2[5][112] = 39  # +10 Rings

    fg2[12][106] = 38
    add_rings_line(fg2, 108, 5, 11, step=2)
    add_signpost(fg2, 120, 12)
    over2 = make_overlay(65, 64, 66, 67, spacing=8)
    en2_x = [176, 280, 344, 424, 488, 576, 640, 736, 840, 912]
    en2_y = [84,  34,  84,  34,  84,  40,  84,  76,  38,  84]
    en2_t = [1,   2,   3,   2,   1,   2,   3,   1,   2,   3]

    # =========================================================================
    # ZONE 4: SCRAP BRAIN ZONE (Act 4) - Industrial fortress, plasma & gauntlet!
    # =========================================================================
    fg3 = new_fg()
    fill_ground(fg3, 0, 24, 12)
    add_lava(fg3, 24, 33, 12)
    fill_ground(fg3, 33, 55, 12)
    add_lava(fg3, 55, 66, 12)
    fill_ground(fg3, 66, 89, 12)
    add_lava(fg3, 89, 99, 12)
    fill_ground(fg3, 99, 128, 12)

    # Industrial girders & arches
    add_loop_arch(fg3, 12, 12)
    add_loop_arch(fg3, 72, 12)
    for gx in (5, 39, 80, 112):
        fg3[11][gx] = 59
        fg3[10][gx] = 34

    fg3[12][8] = 38
    add_rings_line(fg3, 10, 5, 11, step=2)
    fg3[11][22] = 36
    add_bridge(fg3, 25, 32, 8)
    add_rings_line(fg3, 26, 3, 7, step=2)

    # Spikes + high girder catwalk
    fg3[11][37] = 44; fg3[11][38] = 44
    fg3[11][42] = 40  # Blue Shield!
    add_hill(fg3, 44, 4, top_y=10, base_y=12)
    fg3[11][53] = 37  # Super spring over reactor vat!
    add_bridge(fg3, 56, 70, 5)
    add_rings_line(fg3, 58, 6, 4, step=2)
    fg3[4][68] = 42  # Invincibility Stars for the final stretch!

    # Lower reactor piers
    for bx in (59, 60, 63, 64):
        fg3[10][bx] = 34
        fg3[11][bx] = 30

    fg3[11][71] = 58  # Final Starpost
    fg3[11][77] = 44; fg3[11][78] = 44
    fg3[12][81] = 38
    fg3[11][87] = 36
    add_bridge(fg3, 90, 98, 7)
    add_rings_arc(fg3, 94, 5, span=5)

    # Final fortress sprint to Goal Signpost!
    fg3[12][102] = 38; fg3[12][103] = 38
    add_rings_line(fg3, 104, 6, 11, step=2)
    fg3[11][114] = 39
    add_signpost(fg3, 121, 12)
    over3 = make_overlay(64, 65, 67, 66, spacing=8)
    en3_x = [144, 216, 328, 416, 464, 496, 576, 656, 752, 864]
    en3_y = [84,  88,  84,  38,  88,  88,  84,  40,  88,  84]
    en3_t = [1,   4,   3,   2,   4,   4,   1,   2,   4,   3]

    # (fg_bytes, over_bytes, en_x, en_y, en_type, song_idx, sign_x_px)
    levels = [
        (bytes(c for r in fg0 for c in r), over0, en0_x, en0_y, en0_t, 0, 120 * 8),
        (bytes(c for r in fg1 for c in r), over1, en1_x, en1_y, en1_t, 2, 120 * 8),
        (bytes(c for r in fg2 for c in r), over2, en2_x, en2_y, en2_t, 2, 120 * 8),
        (bytes(c for r in fg3 for c in r), over3, en3_x, en3_y, en3_t, 3, 121 * 8),
    ]

    return (
        bytes(c for r in clouds for c in r),
        bytes(c for r in mtn for c in r),
        bytes(c for r in ocean for c in r),
        levels,
    )


def make_sprites():
    """Create crisp 16-color Sonic, Badnik, Ring, Shield, and Signpost sprites (<= 1,920 B)."""
    sprites = bytearray()
    offsets = {}

    def add_spr(name, rows):
        w = len(rows[0])
        assert all(len(r) == w for r in rows), f"Bad sprite {name}"
        offsets[name] = len(sprites)
        sprites.extend(pack_4bpp_rows(rows))

    # ---- SONIC IDLE (14x16 = 112 B, grounded flat on row 15!) ----
    add_spr("SONIC_IDLE", [
        "....11111.....",
        "..11FFFFF1....",
        ".1FFFFFF221...",
        "1FFF1FFF2121..",
        ".11FFFFF2121..",
        "..1FFFFF22B1..",
        ".1FFFF1BBBB1..",
        "..1111FF111...",
        "....1FBBF1....",
        "...12FBBF21...",
        "...12FFFF21...",
        "....1F11F1....",
        "....1F..1F....",
        "...1CC11CC1...",
        "..1C2C11C2C1..",
        "..1111..1111..",
    ])

    # ---- SONIC WALK 1 (14x16 = 112 B, grounded on row 15!) ----
    add_spr("SONIC_WALK1", [
        "....11111.....",
        "..11FFFFF1....",
        ".1FFFFFF221...",
        "1FFF1FFF2121..",
        ".11FFFFF2121..",
        "..1FFFFF22B1..",
        ".1FFFF1BBBB1..",
        "..1111FF111...",
        "...12FBBF1....",
        "..122FBBF21...",
        "...11FFFF21...",
        "...1F1..1F1...",
        "..1F1....1F1..",
        ".1CC1....1CC1.",
        ".1C2C1...1C2C1",
        ".1111....1111.",
    ])

    # ---- SONIC WALK 2 (14x16 = 112 B, grounded on row 15!) ----
    add_spr("SONIC_WALK2", [
        ".....11111....",
        "...11FFFFF1...",
        "..1FFFFFF221..",
        ".1FFF1FFF2121.",
        "..11FFFFF2121.",
        "...1FFFFF22B1.",
        "..1FFFF1BBBB1.",
        "...1111FF111..",
        "....1FBBF21...",
        "....1FBBF21...",
        "....1FFFF1....",
        "....1F11F1....",
        "....1F11F1....",
        "...1CC1CC1....",
        "...1C2CC2C1...",
        "...1111111....",
    ])

    # ---- SONIC SUPER-RUN 1 (14x16 = 112 B, leaning forward + iconic figure-8 sneaker blur!) ----
    add_spr("SONIC_RUN1", [
        ".....11111....",
        "..111FFFFF1...",
        ".1FFFFFFF221..",
        "1FFFF1FFF2121.",
        "111FFFFFF2121.",
        ".1FFFFFFF22B1.",
        "..111F1BBBB1..",
        "....1FBBF11...",
        "..122FBBF1....",
        "...11FFFF1....",
        "....1CCCC1....",
        "...1C2222C1...",
        "..1C2CCCC2C1..",
        "..1CC2222CC1..",
        "...1CCCCCC1...",
        "...11111111...",
    ])

    # ---- SONIC SUPER-RUN 2 (14x16 = 112 B, alternating blur phase!) ----
    add_spr("SONIC_RUN2", [
        "......11111...",
        "...111FFFFF1..",
        "..1FFFFFFF221.",
        ".1FFFF1FFF2121",
        ".111FFFFFF2121",
        "..1FFFFFFF22B1",
        "...111F1BBBB1.",
        ".....1FBBF11..",
        "...122FBBF1...",
        "....11FFFF1...",
        "....1C22C1....",
        "...1CC22CC1...",
        "..122CCCC221..",
        "..1CC2222CC1..",
        "...1C2222C1...",
        "...11111111...",
    ])

    # ---- SONIC SPIN BALL 1 (12x12 = 72 B) ----
    add_spr("SONIC_SPIN1", [
        "...111111...",
        ".11FF22FF11.",
        ".1FF2FFFFF1.",
        "1FF2FFFFFFF1",
        "1FFFF11FFFF1",
        "1FFF1FF1FFF1",
        "1FFF1FF1FFF1",
        "1FFFF11FFFF1",
        "1FFFFFFF2FF1",
        ".1FFFFF2FF1.",
        ".11FF22FF11.",
        "...111111...",
    ])

    # ---- SONIC SPIN BALL 2 (12x12 = 72 B) ----
    add_spr("SONIC_SPIN2", [
        "...111111...",
        ".11FFFFFF11.",
        ".1FFFFFF2F1.",
        "1FFFFFF2FFF1",
        "1F2FF11FFFF1",
        "1F2F1221FFF1",
        "1FFF1221F2F1",
        "1FFFF11FF2F1",
        "1FFF2FFFFFF1",
        ".1F2FFFFFF1.",
        ".11FFFFFF11.",
        "...111111...",
    ])

    # ---- SONIC HURT (14x16 = 112 B) ----
    add_spr("SONIC_HURT", [
        "...11111......",
        ".11FFFFF1.....",
        "1FFFFFF221....",
        "1FFF1FF2121...",
        ".11FFFF2221...",
        "..1FFFFBBBB1..",
        ".121FF1B11B1..",
        "1221FBBF11....",
        ".11.1FBBF21...",
        "....1FFFF221..",
        "...1F1..1F1...",
        "..1CC1...1CC1.",
        ".1C2C1...1C2C1",
        ".1111....1111.",
        "..............",
        "..............",
    ])

    # ---- SONIC WIN POSE (14x16 = 112 B, confident victory pose!) ----
    add_spr("SONIC_WIN", [
        "....11111..121",
        "..11FFFFF1.121",
        ".1FFFFFF221121",
        "1FFF1FFF212221",
        ".11FFFFF21211.",
        "..1FFFFF22B1..",
        ".1FFFF1BBBB1..",
        "..1111FF111...",
        "...12FBBF1....",
        "...12FBBF1....",
        "....1FFFF1....",
        "....1F11F1....",
        "....1F..1F....",
        "...1CC11CC1...",
        "..1C2C11C2C1..",
        "..1111..1111..",
    ])

    # ---- BADNIK 1: MOTOBUG (14x12 = 84 B x 2) ----
    add_spr("MOTOBUG1", [
        "....111111....",
        "..11CCCCCC11..",
        ".1CC22CCCC1C1.",
        "11CC22CCCC1CC1",
        "1E1CCCCCCCC1C1",
        "1111DDDDDDDD11",
        ".111111111111.",
        "..1999119991..",
        "...19299291...",
        "...19922991...",
        "....199991....",
        ".....1111.....",
    ])
    add_spr("MOTOBUG2", [
        "....111111....",
        "..11CCCCCC11..",
        ".1CC22CCCC1C1.",
        "11CC22CCCC1CC1",
        "121CCCCCCCC1C1",
        "1111DDDDDDDD11",
        ".111111111111.",
        "..1999119991..",
        "...19922991...",
        "...19299291...",
        "....199991....",
        ".....1111.....",
    ])

    # ---- BADNIK 2: BUZZ BOMBER (14x10 = 70 B x 2) ----
    add_spr("BUZZ1", [
        "....1221221...",
        "...122212221..",
        "..111111111...",
        ".1FF1E1E1EE1..",
        "1F2F1E1E1EEE1.",
        "1FFF1E1E1EE1C1",
        ".111111111111.",
        "........11C1..",
        ".........1E1..",
        "..........1...",
    ])
    add_spr("BUZZ2", [
        "..............",
        "...12211221...",
        "..111111111...",
        ".1FF1E1E1EE1..",
        "1F2F1E1E1EEE1.",
        "1FFF1E1E1EE1C1",
        ".111111111111.",
        ".......111C1..",
        "........1E1...",
        ".........1....",
    ])

    # ---- BADNIK 3: CRABMEAT (14x12 = 84 B x 2) ----
    add_spr("CRAB1", [
        ".1CC1....1CC1.",
        "1C2C1....1C2C1",
        "1CCC111111CCC1",
        ".111CCCCCC111.",
        "..1C21CC12C1..",
        "..1CCCCCCCC1..",
        "..1DDDDDDDD1..",
        "..111FFFF111..",
        ".1F1.1FF1.1F1.",
        "1F1..1FF1..1F1",
        "11...1111...11",
        "..............",
    ])
    add_spr("CRAB2", [
        "1CC1......1CC1",
        "1C21......12C1",
        "1CCC111111CCC1",
        ".111CCCCCC111.",
        "..1C21CC12C1..",
        "..1CCCCCCCC1..",
        "..1DDDDDDDD1..",
        "..111FFFF111..",
        "..1F11FF11F1..",
        "..1F11FF11F1..",
        "..11.1111.11..",
        "..............",
    ])

    # ---- BADNIK 4: CHOPPER (Robotic Piranha, 12x12 = 72 B x 2) ----
    add_spr("CHOPPER1", [
        "..121..121..",
        ".1C21..12C1.",
        ".1CC1111CC1.",
        "1CC21CC12CC1",
        "1CCCCCCCCCC1",
        "1CC222222CC1",
        "1CDDDDDDDDC1",
        ".1CCCCCCCC1.",
        "..1CCCCCC1..",
        "...11CC11...",
        "..1CC11CC1..",
        "..111..111..",
    ])
    add_spr("CHOPPER2", [
        "...112211...",
        "..1CC22CC1..",
        ".1CCCCCCCC1.",
        "1CC21CC12CC1",
        "1CCCCCCCCCC1",
        "1CC222222CC1",
        "1CDDDDDDDDC1",
        ".1CCCCCCCC1.",
        "..1CCCCCC1..",
        "...11CC11...",
        "...1CCCC1...",
        "...111111...",
    ])

    # ---- SCATTERED PHYSICAL RINGS (8x8 = 32 B x 2) ----
    add_spr("RING1", [
        "..1EE1..",
        ".1E22E1.",
        "1E211EE1",
        "1E1..1E1",
        "1E1..1E1",
        "1EE11AE1",
        ".1EAAE1.",
        "..1AA1..",
    ])
    add_spr("RING2", [
        "...11...",
        "..1E21..",
        "..1E21..",
        "..1EE1..",
        "..1EE1..",
        "..1EA1..",
        "..1AA1..",
        "...11...",
    ])

    # ---- BADNIK POP PUFF & FLICKY (12x12 = 72 B x 2) ----
    add_spr("POP1", [
        "....1221....",
        "..12222221..",
        ".122E22E221.",
        ".12E2222E21.",
        "12222EE22221",
        "12E2EEEE2E21",
        "12222EE22221",
        ".12E2222E21.",
        ".122E22E221.",
        "..12222221..",
        "....1221....",
        "............",
    ])
    add_spr("FLICKY", [
        "....1111....",
        "...1FFFF1...",
        "..1FF21FF1..",
        ".1FF222FFF1.",
        "1FF22222FF1.",
        ".11222222E1.",
        "..1FFFFF11..",
        "..1F222F1...",
        "...11111....",
        "...1E.1E....",
        "............",
        "............",
    ])

    # ---- BADNIK PLASMA ORB (6x6 = 18 B) ----
    add_spr("ORB", [
        ".1EE1.",
        "1E22E1",
        "1C22C1",
        "1CEEC1",
        "1CCCC1",
        ".1111.",
    ])

    # ---- BLUE SHIELD AURA RING (16x16 = 128 B) ----
    add_spr("SHIELD", [
        "....22FFFF22....",
        "..2F........F2..",
        ".2F..........F2.",
        ".F............F.",
        "2..............2",
        "F..............F",
        "F..............F",
        "F..............F",
        "F..............F",
        "F..............F",
        "F..............F",
        "2..............2",
        ".F............F.",
        ".2F..........F2.",
        "..2F........F2..",
        "....22FFFF22....",
    ])

    # ---- SIGNPOST SPIN EDGE (8x10 = 40 B) ----
    add_spr("SIGN_EDGE", [
        "..1EE1..",
        "..12E1..",
        "..1EE1..",
        "..12E1..",
        "..1EE1..",
        "..12E1..",
        "..1EE1..",
        "..12E1..",
        "..1EE1..",
        "..1111..",
    ])

    assert len(sprites) <= 1980, f"Sprites too large for 0-heap arena: {len(sprites)} B"
    return bytes(sprites), offsets


def make_font_4x6():
    """64 ASCII glyphs (0x20..0x5F), 4x6 1bpp row-major MSB-first (6 B/glyph = 384 B)."""
    glyphs = {
        " ": [0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "!": [0x4, 0x4, 0x4, 0x4, 0x0, 0x4],
        "-": [0x0, 0x0, 0xE, 0x0, 0x0, 0x0],
        ".": [0x0, 0x0, 0x0, 0x0, 0x0, 0x4],
        "/": [0x2, 0x2, 0x4, 0x8, 0x8, 0x0],
        ":": [0x0, 0x4, 0x0, 0x0, 0x4, 0x0],
        "0": [0x6, 0x9, 0x9, 0x9, 0x9, 0x6],
        "1": [0x4, 0xC, 0x4, 0x4, 0x4, 0xE],
        "2": [0x6, 0x9, 0x2, 0x4, 0x8, 0xF],
        "3": [0xE, 0x1, 0x6, 0x1, 0x9, 0x6],
        "4": [0x2, 0x6, 0xA, 0xF, 0x2, 0x2],
        "5": [0xF, 0x8, 0xE, 0x1, 0x9, 0x6],
        "6": [0x6, 0x8, 0xE, 0x9, 0x9, 0x6],
        "7": [0xF, 0x1, 0x2, 0x4, 0x4, 0x4],
        "8": [0x6, 0x9, 0x6, 0x9, 0x9, 0x6],
        "9": [0x6, 0x9, 0x7, 0x1, 0x9, 0x6],
        "A": [0x6, 0x9, 0x9, 0xF, 0x9, 0x9],
        "B": [0xE, 0x9, 0xE, 0x9, 0x9, 0xE],
        "C": [0x6, 0x9, 0x8, 0x8, 0x9, 0x6],
        "D": [0xE, 0x9, 0x9, 0x9, 0x9, 0xE],
        "E": [0xF, 0x8, 0xE, 0x8, 0x8, 0xF],
        "F": [0xF, 0x8, 0xE, 0x8, 0x8, 0x8],
        "G": [0x6, 0x9, 0x8, 0xB, 0x9, 0x6],
        "H": [0x9, 0x9, 0xF, 0x9, 0x9, 0x9],
        "I": [0xE, 0x4, 0x4, 0x4, 0x4, 0xE],
        "J": [0x7, 0x2, 0x2, 0x2, 0xA, 0x4],
        "K": [0x9, 0xA, 0xC, 0xA, 0x9, 0x9],
        "L": [0x8, 0x8, 0x8, 0x8, 0x8, 0xF],
        "M": [0x9, 0xF, 0xF, 0x9, 0x9, 0x9],
        "N": [0x9, 0xD, 0xF, 0xB, 0x9, 0x9],
        "O": [0x6, 0x9, 0x9, 0x9, 0x9, 0x6],
        "P": [0xE, 0x9, 0x9, 0xE, 0x8, 0x8],
        "Q": [0x6, 0x9, 0x9, 0xB, 0xA, 0x5],
        "R": [0xE, 0x9, 0x9, 0xE, 0xA, 0x9],
        "S": [0x7, 0x8, 0x6, 0x1, 0x9, 0x6],
        "T": [0xE, 0x4, 0x4, 0x4, 0x4, 0x4],
        "U": [0x9, 0x9, 0x9, 0x9, 0x9, 0x6],
        "V": [0x9, 0x9, 0x9, 0x9, 0x6, 0x6],
        "W": [0x9, 0x9, 0x9, 0xF, 0xF, 0x9],
        "X": [0x9, 0x9, 0x6, 0x6, 0x9, 0x9],
        "Y": [0xA, 0xA, 0x4, 0x4, 0x4, 0x4],
        "Z": [0xF, 0x1, 0x2, 0x4, 0x8, 0xF],
        "+": [0x0, 0x4, 0xE, 0x4, 0x0, 0x0],
        "*": [0x0, 0xA, 0x4, 0xE, 0x4, 0xA],
        ">": [0x8, 0x4, 0x2, 0x4, 0x8, 0x0],
        "x": [0x0, 0x9, 0x6, 0x6, 0x9, 0x0],
    }
    out = bytearray()
    for code in range(0x20, 0x60):
        ch = chr(code)
        rows = glyphs.get(ch, glyphs.get(ch.upper(), [0] * 6))
        for r in rows:
            out.append((r & 0xF) << 4)
    return bytes(out)


# ---- Original Genesis-Inspired 4-Song UZM1 ProTracker Chiptune Pack ----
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
    b0 = (inst & 0xF0) | ((per >> 8) & 0x0F)
    b1 = per & 0xFF
    b2 = ((inst & 0x0F) << 4) | (eff & 0x0F)
    b3 = param & 0xFF
    return bytes((b0, b1, b2, b3))


def build_pattern(ch_tracks):
    out = bytearray()
    for row in range(64):
        for ch in range(4):
            entry = ch_tracks[ch].get(row)
            if entry is None:
                out.extend(b"\x00\x00\x00\x00")
            else:
                out.extend(encode_mod_cell(*entry))
    assert len(out) == 1024
    return bytes(out)


def make_uzm1_music():
    """Synthesize Genesis FM-flavored waveforms & 4 energetic Sonic-style chiptune songs."""
    # 1. FM-style bright brassy lead (32 samples, looping)
    blob_fm_lead = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = (0.55 * math.sin(t) + 0.42 * math.sin(2.0 * t) +
             0.30 * math.sin(3.0 * t) + 0.18 * math.sin(5.0 * t))
        s = max(-118, min(118, int(round(v * 90.0))))
        blob_fm_lead.append(s & 0xFF)

    # 2. Crisp 25% pulse shimmer arp (32 samples, looping)
    blob_arp = bytes((88 if i < 8 else (256 - 88)) for i in range(32))

    # 3. Punchy Genesis slap-bass (32 samples, looping)
    blob_slap = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = 0.72 * math.sin(t) + 0.48 * math.sin(2.0 * t) + 0.25 * math.sin(4.0 * t)
        s = max(-120, min(120, int(round(v * 96.0))))
        blob_slap.append(s & 0xFF)

    # 4. Tight punchy kick drum (180 samples, one-shot)
    blob_kick = bytearray()
    ph = 0.0
    for i in range(180):
        env = math.exp(-i / 36.0)
        freq = 0.48 * math.exp(-i / 22.0) + 0.065
        ph += freq
        s = int(round(122 * env * math.sin(ph)))
        blob_kick.append(max(-127, min(127, s)) & 0xFF)

    # 5. Punchy gated snare (180 samples, one-shot)
    blob_snare = bytearray()
    lfsr = 0x5A3C
    for i in range(180):
        env = math.exp(-i / 40.0)
        bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        n = 1.0 if (lfsr & 1) else -1.0
        tone = math.sin(i * 0.42) * math.exp(-i / 14.0)
        s = int(round((n * 0.72 + tone * 0.50) * 116 * env))
        blob_snare.append(max(-127, min(127, s)) & 0xFF)

    # 6. Crisp metallic hi-hat (60 samples, one-shot)
    blob_hat = bytearray()
    lfsr = 0xACE1
    for i in range(60):
        env = math.exp(-i / 11.0)
        bit = ((lfsr >> 0) ^ (lfsr >> 1)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        n = 1.0 if (lfsr & 1) else -1.0
        s = int(round(n * 96 * env))
        blob_hat.append(max(-127, min(127, s)) & 0xFF)

    blobs = [bytes(blob_fm_lead), blob_arp, bytes(blob_slap),
             bytes(blob_kick), bytes(blob_snare), bytes(blob_hat)]

    def sonic_drums():
        d = {}
        for r in range(64):
            m = r & 15
            if m in (0, 6, 10):
                d[r] = ("C-2", 4, 0, 0)
            elif m in (4, 12):
                d[r] = ("E-2", 5, 0, 0)
            elif (r & 1) == 0:
                d[r] = ("A-2", 6, 0xC, 28)
            if r in (30, 62):
                d[r] = ("G-2", 5, 0, 0)
        return d

    # ---- SONG 0: GREEN HILL DASH (Upbeat joyful C-major Genesis groove, speed=4!) ----
    p0_lead = {
        0: ("G-2", 1, 0xF, 0x04), 2: ("E-2", 1, 0, 0), 4: ("G-2", 1, 0, 0), 6: ("C-3", 1, 0, 0),
        10: ("B-2", 1, 0, 0), 12: ("C-3", 1, 0, 0), 14: ("B-2", 1, 0, 0),
        16: ("G-2", 1, 0x4, 0x32), 22: ("E-2", 1, 0, 0), 24: ("G-2", 1, 0, 0), 28: ("A-2", 1, 0, 0),
        32: ("C-3", 1, 0, 0), 34: ("B-2", 1, 0, 0), 36: ("A-2", 1, 0, 0), 38: ("G-2", 1, 0, 0),
        42: ("E-2", 1, 0, 0), 44: ("G-2", 1, 0, 0), 46: ("A-2", 1, 0, 0),
        48: ("B-2", 1, 0, 0), 52: ("D-3", 1, 0, 0), 56: ("G-3", 1, 0x4, 0x33), 62: ("D-3", 1, 0, 0),
    }
    p0_arp = {
        0: ("C-2", 2, 0x0, 0x47), 16: ("A-1", 2, 0x0, 0x37),
        32: ("F-1", 2, 0x0, 0x47), 48: ("G-1", 2, 0x0, 0x47),
    }
    p0_bass = {
        0: ("C-2", 3, 0, 0), 3: ("C-2", 3, 0, 0), 6: ("G-2", 3, 0, 0), 10: ("E-2", 3, 0, 0), 12: ("G-2", 3, 0, 0),
        16: ("A-1", 3, 0, 0), 19: ("A-1", 3, 0, 0), 22: ("E-2", 3, 0, 0), 26: ("C-2", 3, 0, 0), 28: ("E-2", 3, 0, 0),
        32: ("F-1", 3, 0, 0), 35: ("F-1", 3, 0, 0), 38: ("C-2", 3, 0, 0), 42: ("A-1", 3, 0, 0), 44: ("C-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 51: ("G-1", 3, 0, 0), 54: ("D-2", 3, 0, 0), 58: ("B-1", 3, 0, 0), 60: ("G-2", 3, 0, 0),
    }

    p1_lead = {
        0: ("E-3", 1, 0, 0), 2: ("D-3", 1, 0, 0), 4: ("C-3", 1, 0, 0), 6: ("G-2", 1, 0, 0),
        10: ("A-2", 1, 0, 0), 12: ("C-3", 1, 0, 0), 14: ("E-3", 1, 0, 0),
        16: ("D-3", 1, 0, 0), 20: ("B-2", 1, 0, 0), 24: ("G-2", 1, 0, 0), 28: ("B-2", 1, 0, 0),
        32: ("A-2", 1, 0, 0), 34: ("C-3", 1, 0, 0), 36: ("F-3", 1, 0, 0), 40: ("E-3", 1, 0, 0), 44: ("D-3", 1, 0, 0),
        48: ("C-3", 1, 0, 0), 50: ("E-3", 1, 0, 0), 52: ("G-3", 1, 0, 0), 56: ("C-3", 1, 0x4, 0x42),
    }
    p1_arp = {
        0: ("C-2", 2, 0x0, 0x47), 16: ("G-1", 2, 0x0, 0x47),
        32: ("F-1", 2, 0x0, 0x47), 48: ("C-2", 2, 0x0, 0x47),
    }
    p1_bass = {
        0: ("C-2", 3, 0, 0), 4: ("G-2", 3, 0, 0), 8: ("E-2", 3, 0, 0), 12: ("C-2", 3, 0, 0),
        16: ("G-1", 3, 0, 0), 20: ("D-2", 3, 0, 0), 24: ("B-1", 3, 0, 0), 28: ("G-1", 3, 0, 0),
        32: ("F-1", 3, 0, 0), 36: ("C-2", 3, 0, 0), 40: ("A-1", 3, 0, 0), 44: ("G-1", 3, 0, 0),
        48: ("C-2", 3, 0, 0), 52: ("G-2", 3, 0, 0), 56: ("C-2", 3, 0, 0), 60: ("G-1", 3, 0, 0),
    }

    p2_lead = {
        0: ("A-2", 1, 0, 0), 4: ("C-3", 1, 0, 0), 6: ("E-3", 1, 0, 0), 10: ("D-3", 1, 0, 0), 12: ("C-3", 1, 0, 0),
        16: ("B-2", 1, 0, 0), 20: ("D-3", 1, 0, 0), 22: ("G-3", 1, 0, 0), 26: ("F-3", 1, 0, 0), 28: ("D-3", 1, 0, 0),
        32: ("E-3", 1, 0, 0), 36: ("C-3", 1, 0, 0), 40: ("A-2", 1, 0, 0), 44: ("C-3", 1, 0, 0),
        48: ("D-3", 1, 0, 0), 52: ("E-3", 1, 0, 0), 56: ("F-3", 1, 0, 0), 60: ("G-3", 1, 0, 0),
    }
    p2_arp = {
        0: ("A-1", 2, 0x0, 0x37), 16: ("G-1", 2, 0x0, 0x47),
        32: ("F-1", 2, 0x0, 0x47), 48: ("G-1", 2, 0x0, 0x47),
    }
    p2_bass = {
        0: ("A-1", 3, 0, 0), 4: ("E-2", 3, 0, 0), 8: ("A-2", 3, 0, 0), 12: ("E-2", 3, 0, 0),
        16: ("G-1", 3, 0, 0), 20: ("D-2", 3, 0, 0), 24: ("G-2", 3, 0, 0), 28: ("D-2", 3, 0, 0),
        32: ("F-1", 3, 0, 0), 36: ("C-2", 3, 0, 0), 40: ("F-2", 3, 0, 0), 44: ("C-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 52: ("D-2", 3, 0, 0), 56: ("G-2", 3, 0, 0), 60: ("B-1", 3, 0, 0),
    }

    # ---- SONG 1: ACT CLEAR FANFARE (Energetic Sonic Victory Jingle!) ----
    p3_lead = {
        0: ("G-2", 1, 0xF, 0x03), 2: ("C-3", 1, 0, 0), 4: ("E-3", 1, 0, 0), 6: ("G-3", 1, 0, 0),
        10: ("E-3", 1, 0, 0), 12: ("F-3", 1, 0, 0), 14: ("G-3", 1, 0, 0),
        18: ("A-3", 1, 0, 0), 22: ("G-3", 1, 0x4, 0x43), 36: ("C-3", 1, 0xC, 0),
    }
    p3_arp = {
        0: ("C-2", 2, 0x0, 0x47), 12: ("F-2", 2, 0x0, 0x47), 22: ("C-3", 2, 0x0, 0x47), 36: ("C-2", 2, 0xC, 0),
    }
    p3_bass = {
        0: ("C-2", 3, 0, 0), 6: ("G-2", 3, 0, 0), 12: ("F-2", 3, 0, 0), 18: ("G-2", 3, 0, 0),
        22: ("C-2", 3, 0, 0), 36: ("C-2", 3, 0xC, 0),
    }
    p3_drum = {
        0: ("C-2", 4, 0, 0), 6: ("E-2", 5, 0, 0), 12: ("C-2", 4, 0, 0), 18: ("E-2", 5, 0, 0), 22: ("C-2", 4, 0, 0),
    }

    # ---- SONG 2: MARBLE & STAR LIGHT GROOVE (Funky synth-pop Em/G groove!) ----
    p4_lead = {
        0: ("E-2", 1, 0xF, 0x04), 3: ("G-2", 1, 0, 0), 6: ("B-2", 1, 0, 0), 10: ("D-3", 1, 0, 0), 12: ("B-2", 1, 0, 0),
        16: ("C-3", 1, 0, 0), 20: ("B-2", 1, 0, 0), 24: ("A-2", 1, 0, 0), 28: ("G-2", 1, 0, 0),
        32: ("A-2", 1, 0, 0), 35: ("C-3", 1, 0, 0), 38: ("E-3", 1, 0, 0), 42: ("D-3", 1, 0, 0), 44: ("C-3", 1, 0, 0),
        48: ("B-2", 1, 0, 0), 52: ("F#2", 1, 0, 0), 56: ("B-2", 1, 0x4, 0x33), 60: ("D#3", 1, 0, 0),
    }
    p4_arp = {
        0: ("E-2", 2, 0x0, 0x37), 16: ("C-2", 2, 0x0, 0x47),
        32: ("A-1", 2, 0x0, 0x37), 48: ("B-1", 2, 0x0, 0x47),
    }
    p4_bass = {
        0: ("E-1", 3, 0, 0), 2: ("E-2", 3, 0, 0), 6: ("E-1", 3, 0, 0), 10: ("B-1", 3, 0, 0), 12: ("E-2", 3, 0, 0),
        16: ("C-2", 3, 0, 0), 18: ("C-3", 3, 0, 0), 22: ("C-2", 3, 0, 0), 26: ("G-2", 3, 0, 0), 28: ("C-3", 3, 0, 0),
        32: ("A-1", 3, 0, 0), 34: ("A-2", 3, 0, 0), 38: ("A-1", 3, 0, 0), 42: ("E-2", 3, 0, 0), 44: ("A-2", 3, 0, 0),
        48: ("B-1", 3, 0, 0), 50: ("B-2", 3, 0, 0), 54: ("F#2", 3, 0, 0), 58: ("B-1", 3, 0, 0), 60: ("D#2", 3, 0, 0),
    }

    p5_lead = {
        0: ("G-3", 1, 0, 0), 4: ("F#3", 1, 0, 0), 8: ("E-3", 1, 0, 0), 12: ("D-3", 1, 0, 0),
        16: ("E-3", 1, 0, 0), 20: ("B-2", 1, 0, 0), 24: ("G-2", 1, 0, 0), 28: ("B-2", 1, 0, 0),
        32: ("C-3", 1, 0, 0), 36: ("D-3", 1, 0, 0), 40: ("E-3", 1, 0, 0), 44: ("G-3", 1, 0, 0),
        48: ("F#3", 1, 0, 0), 52: ("D#3", 1, 0, 0), 56: ("B-2", 1, 0x4, 0x42),
    }
    p5_arp = {
        0: ("G-1", 2, 0x0, 0x47), 16: ("E-2", 2, 0x0, 0x37),
        32: ("C-2", 2, 0x0, 0x47), 48: ("B-1", 2, 0x0, 0x47),
    }
    p5_bass = {
        0: ("G-1", 3, 0, 0), 4: ("D-2", 3, 0, 0), 8: ("G-2", 3, 0, 0), 12: ("D-2", 3, 0, 0),
        16: ("E-1", 3, 0, 0), 20: ("B-1", 3, 0, 0), 24: ("E-2", 3, 0, 0), 28: ("B-1", 3, 0, 0),
        32: ("C-2", 3, 0, 0), 36: ("G-2", 3, 0, 0), 40: ("E-2", 3, 0, 0), 44: ("C-2", 3, 0, 0),
        48: ("B-1", 3, 0, 0), 52: ("F#2", 3, 0, 0), 56: ("B-2", 3, 0, 0), 60: ("B-1", 3, 0, 0),
    }

    # ---- SONG 3: SCRAP BRAIN OVERDRIVE (Driving high-speed industrial rock, speed=3!) ----
    p6_lead = {
        0: ("D-3", 1, 0xF, 0x03), 2: ("D-3", 1, 0, 0), 4: ("F-3", 1, 0, 0), 6: ("E-3", 1, 0, 0),
        8: ("D-3", 1, 0, 0), 10: ("C-3", 1, 0, 0), 12: ("A#2", 1, 0, 0), 14: ("A-2", 1, 0, 0),
        16: ("A#2", 1, 0, 0), 20: ("C-3", 1, 0, 0), 24: ("D-3", 1, 0, 0), 28: ("F-3", 1, 0, 0),
        32: ("G-3", 1, 0, 0), 34: ("F-3", 1, 0, 0), 36: ("E-3", 1, 0, 0), 38: ("D-3", 1, 0, 0),
        40: ("C#3", 1, 0, 0), 44: ("E-3", 1, 0, 0), 48: ("A-3", 1, 0x4, 0x44), 56: ("G-3", 1, 0, 0), 60: ("E-3", 1, 0, 0),
    }
    p6_arp = {
        0: ("D-2", 2, 0x0, 0x37), 16: ("A#1", 2, 0x0, 0x47),
        32: ("G-1", 2, 0x0, 0x37), 40: ("A-1", 2, 0x0, 0x47),
    }
    p6_bass = {}
    for r in range(0, 64, 2):
        bn = ["D-2", "D-2", "D-2", "D-2", "A#1", "A#1", "C-2", "C-2",
              "G-1", "G-1", "A-1", "A-1", "A-1", "E-2", "A-1", "C#2"][r // 4]
        p6_bass[r] = (bn, 3, 0, 0)

    p7_lead = {
        0: ("F-3", 1, 0, 0), 4: ("E-3", 1, 0, 0), 8: ("D-3", 1, 0, 0), 12: ("C-3", 1, 0, 0),
        16: ("A#2", 1, 0, 0), 20: ("D-3", 1, 0, 0), 24: ("F-3", 1, 0, 0), 28: ("E-3", 1, 0, 0),
        32: ("E-3", 1, 0, 0), 36: ("G-3", 1, 0, 0), 40: ("F-3", 1, 0, 0), 44: ("E-3", 1, 0, 0),
        48: ("D-3", 1, 0, 0), 50: ("E-3", 1, 0, 0), 52: ("F-3", 1, 0, 0), 54: ("G-3", 1, 0, 0),
        56: ("A-3", 1, 0x4, 0x43), 60: ("C#3", 1, 0, 0),
    }
    p7_arp = {
        0: ("D-2", 2, 0x0, 0x37), 16: ("A#1", 2, 0x0, 0x47),
        32: ("C-2", 2, 0x0, 0x47), 48: ("A-1", 2, 0x0, 0x47),
    }
    p7_bass = {}
    for r in range(0, 64, 2):
        bn = ["D-2", "A-2", "D-2", "C-2", "A#1", "F-2", "A#1", "D-2",
              "C-2", "G-2", "C-2", "E-2", "A-1", "E-2", "A-1", "C#2"][r // 4]
        p7_bass[r] = (bn, 3, 0, 0)

    patterns = [
        build_pattern([p0_lead, p0_arp, p0_bass, sonic_drums()]),
        build_pattern([p1_lead, p1_arp, p1_bass, sonic_drums()]),
        build_pattern([p2_lead, p2_arp, p2_bass, sonic_drums()]),
        build_pattern([p3_lead, p3_arp, p3_bass, p3_drum]),
        build_pattern([p4_lead, p4_arp, p4_bass, sonic_drums()]),
        build_pattern([p5_lead, p5_arp, p5_bass, sonic_drums()]),
        build_pattern([p6_lead, p6_arp, p6_bass, sonic_drums()]),
        build_pattern([p7_lead, p7_arp, p7_bass, sonic_drums()]),
    ]

    insts = [
        (0, 56, 0, 1, 0, len(blob_fm_lead)),  # 1: Genesis FM brass lead
        (1, 34, 0, 1, 0, len(blob_arp)),      # 2: 25% pulse shimmer arp
        (2, 58, 0, 1, 0, len(blob_slap)),     # 3: Genesis slap bass
        (3, 62, 0, 0, 0, 0),                  # 4: kick
        (4, 54, 0, 0, 0, 0),                  # 5: snare
        (5, 34, 0, 0, 0, 0),                  # 6: hi-hat
    ]

    num_songs = 4
    num_blobs = len(blobs)
    num_pats = len(patterns)
    hdr_sz, song_sz, blob_sz, inst_sz = 16, 136, 8, 12

    songs_off = hdr_sz
    blobs_off = songs_off + num_songs * song_sz
    insts_off = blobs_off + num_blobs * blob_sz
    pats_off = insts_off + len(insts) * inst_sz
    sample_data_off = pats_off + num_pats * 1024

    out = bytearray()
    out.extend(struct.pack("<4sBBBBHHI", b"UZM1", num_songs, num_blobs, 5, 0, num_pats, 0, pats_off))

    # Song 0: Green Hill Dash (pat_base 0, orders: 0, 1, 2, 1)
    out.extend(struct.pack("<BBBB128sI", 4, 0, 3, len(insts), bytes([0, 1, 2, 1] + [0] * 124), insts_off))
    # Song 1: Act Clear Fanfare (pat_base 3, orders: 0)
    out.extend(struct.pack("<BBBB128sI", 1, 3, 1, len(insts), bytes([0] + [0] * 127), insts_off))
    # Song 2: Marble & Star Light Groove (pat_base 4, orders: 0, 1, 0, 1)
    out.extend(struct.pack("<BBBB128sI", 4, 4, 2, len(insts), bytes([0, 1, 0, 1] + [0] * 124), insts_off))
    # Song 3: Scrap Brain Overdrive (pat_base 6, orders: 0, 1, 0, 1)
    out.extend(struct.pack("<BBBB128sI", 4, 6, 2, len(insts), bytes([0, 1, 0, 1] + [0] * 124), insts_off))

    cur_off = sample_data_off
    for b in blobs:
        out.extend(struct.pack("<II", cur_off, len(b)))
        cur_off += len(b)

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

    arena_total = (len(tiles_blob) + len(map_clouds) + len(map_mtn) + len(map_hills) +
                   len(levels[0][0]) + len(levels[0][1]) + len(sprites_blob) + len(font_blob) + 36)
    assert arena_total <= 7360, f"Arena overflow ({arena_total} > 7360 B)!"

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
        f.write("static const uint8_t g_level_song[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[5]) for lv in levels) + " };\n")
        f.write("static const uint16_t g_level_sign_x[NUM_LEVELS] PROGMEM = { " +
                ", ".join(str(lv[6]) for lv in levels) + " };\n\n")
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
    print(f"  Sprites (4bpp): {len(sprites_blob)} B")
    print(f"  ESP8266 Arena Total: {arena_total} / 7360 B (0 B heap!)")
    print(f"  UZM1 Chiptune Pack (4 songs): {len(uzm1_blob)} B")
    print(f"  TOTAL PROGMEM assets: {total} B")


if __name__ == "__main__":
    main()
