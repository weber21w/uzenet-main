#!/usr/bin/env python3
"""
gen_assets.py - Generate 16-color 3D billboards (8bpp for BILLBOARD_Z), packed-4bpp
Crash Bandicoot & Aku Aku sprites, 4 curving 3D Island Stages, perspective 1/Z LUT,
4x6 HUD font, and a 4-song tropical marimba/tribal-drum UZM1 chiptune pack for UzeCrash.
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


# 4 Distinct 16-Color 3D Island Palettes (index 0 = sky / transparent key!)
# Core character & crate colors stay iconic in EVERY stage:
#   1=Black, 2=White, 9=Warm Wood/Road, A=Bright Timber, B=Crash Orange,
#   C=TNT/Sneaker Red, D=Crash Peach, E=Gold/Wumpa, F=Crash Denim Blue/Portal!
PALETTES = [
    # Stage 1: N. SANITY JUNGLE (Bright turquoise tropical sky, emerald jungle, sunlit dirt!)
    [
        rgb332(1, 5, 3),  # 0:  Tropical Cyan-Blue Sky (transparent key)
        rgb332(0, 0, 0),  # 1:  Pure Black (outlines, drop shadow, nail corners)
        rgb332(7, 7, 3),  # 2:  Pure White (clouds, sneaker soles, ?/TNT text)
        rgb332(4, 7, 3),  # 3:  Sunlit Coastal Horizon Mist
        rgb332(1, 3, 2),  # 4:  Distant Volcano Shadow
        rgb332(2, 5, 2),  # 5:  Distant Sunlit Island Peak
        rgb332(0, 3, 0),  # 6:  Deep Jungle Canopy / Shaded Embankment
        rgb332(1, 6, 0),  # 7:  Lush Tropical Palm / Sunlit Jungle Grass
        rgb332(3, 2, 0),  # 8:  Shaded Jungle Dirt Road Band
        rgb332(5, 3, 0),  # 9:  Sunlit Jungle Dirt Road / Crate Wood Base
        rgb332(6, 5, 1),  # A:  Bright Crate Plank / Sand Highlight
        rgb332(7, 3, 0),  # B:  Iconic Crash Bandicoot Orange Fur & Wumpa!
        rgb332(7, 1, 0),  # C:  TNT Red / Crash Sneakers / Jungle Crab
        rgb332(7, 5, 1),  # D:  Crash Peach Belly & Muzzle
        rgb332(7, 6, 0),  # E:  Radiant Gold / Wumpa Shine / Aku Aku Gold
        rgb332(1, 3, 3),  # F:  Crash Denim Blue Jeans / Warp Portal Blue
    ],
    # Stage 2: LOST TEMPLE RUINS (Warm amber sunset, ancient mossy stone, glowing chasm!)
    [
        rgb332(5, 2, 1),  # 0:  Golden-Amber Sunset Sky
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White
        rgb332(7, 4, 1),  # 3:  Warm Sunset Horizon Glow
        rgb332(2, 1, 2),  # 4:  Distant Ruin Pyramid Shadow
        rgb332(4, 2, 2),  # 5:  Distant Sunset Temple Ridge
        rgb332(0, 3, 1),  # 6:  Deep Ancient Ruin Moss
        rgb332(1, 5, 1),  # 7:  Sunlit Temple Vines
        rgb332(2, 2, 2),  # 8:  Shaded Carved Temple Stone Slab
        rgb332(4, 4, 2),  # 9:  Sunlit Temple Stone / Crate Wood
        rgb332(6, 5, 2),  # A:  Bright Stone / Crate Highlight
        rgb332(7, 3, 0),  # B:  Crash Orange Fur
        rgb332(7, 1, 0),  # C:  TNT Red / Sneakers
        rgb332(7, 5, 1),  # D:  Crash Peach
        rgb332(7, 6, 0),  # E:  Radiant Gold / Torch Flame
        rgb332(1, 3, 3),  # F:  Crash Denim Blue / Warp Portal
    ],
    # Stage 3: BOULDER CANYON (Desert canyon dusk, terracotta cliffs, sandstone trail!)
    [
        rgb332(6, 3, 1),  # 0:  Canyon Sunset Sky
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White
        rgb332(7, 5, 2),  # 3:  Dusty Canyon Horizon
        rgb332(3, 1, 1),  # 4:  Deep Mesa Shadow
        rgb332(5, 2, 1),  # 5:  Sunlit Red Mesa Cliff
        rgb332(3, 2, 0),  # 6:  Dark Canyon Rock Wall
        rgb332(5, 3, 0),  # 7:  Sunlit Terracotta Wall
        rgb332(4, 2, 0),  # 8:  Shaded Sandstone Path
        rgb332(6, 4, 1),  # 9:  Sunlit Sandstone Path / Crate Wood
        rgb332(7, 6, 2),  # A:  Bright Sand / Plank Highlight
        rgb332(7, 3, 0),  # B:  Crash Orange Fur
        rgb332(7, 1, 0),  # C:  TNT Red / Sneakers
        rgb332(7, 5, 1),  # D:  Crash Peach
        rgb332(7, 6, 0),  # E:  Radiant Gold
        rgb332(1, 3, 3),  # F:  Crash Denim Blue / Warp Portal
    ],
    # Stage 4: CORTEX CASTLE (Stormy midnight violet sky, toxic green pits, steel walkway!)
    [
        rgb332(1, 0, 1),  # 0:  Stormy Midnight-Violet Sky
        rgb332(0, 0, 0),  # 1:  Pure Black
        rgb332(7, 7, 3),  # 2:  Pure White
        rgb332(2, 1, 2),  # 3:  Eerie Castle Fog Horizon
        rgb332(1, 1, 1),  # 4:  Distant Castle Spire Shadow
        rgb332(3, 2, 2),  # 5:  Lightning-Lit Castle Tower
        rgb332(0, 3, 0),  # 6:  Dark Toxic Reactor Wall
        rgb332(1, 7, 0),  # 7:  Glowing Acid-Green Conduit
        rgb332(2, 2, 2),  # 8:  Shaded Riveted Steel Walkway
        rgb332(4, 4, 2),  # 9:  Lit Steel Deck / Crate Wood
        rgb332(6, 5, 2),  # A:  Bright Steel / Crate Highlight
        rgb332(7, 3, 0),  # B:  Crash Orange Fur
        rgb332(7, 1, 0),  # C:  TNT Red / Sneakers
        rgb332(7, 5, 1),  # D:  Crash Peach
        rgb332(7, 6, 0),  # E:  Radiant Gold
        rgb332(1, 3, 3),  # F:  Crash Denim Blue / Warp Portal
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
            out.append((CHAR_MAP[r[x]] << 4) | CHAR_MAP[r[x + 1]])
    return bytes(out)


def pack_8bpp_rows(rows):
    out = bytearray()
    for r in rows:
        for ch in r:
            out.append(CHAR_MAP[ch])
    return bytes(out)


def make_billboards_8bpp():
    """Generate 8bpp 3D textures (MODE7 floor at offset 0, TRI_TEX road/wall) + scaled 3D billboards."""
    blob = bytearray()
    meta = {}

    def add_bb(name, rows):
        h = len(rows)
        w = len(rows[0])
        assert all(len(r) == w for r in rows), f"Bad billboard {name}: {[len(r) for r in rows]}"
        meta[name] = (len(blob), w, h)
        blob.extend(pack_8bpp_rows(rows))

    # 0. MODE7 PERSPECTIVE 3D VALLEY / JUNGLE FLOOR TEXTURE (16x16 = 256 B, MUST BE OFFSET 0!)
    add_bb("TEX_FLOOR_M7", [
        "6666776666677666",
        "6677776666777766",
        "6777666667766766",
        "6676666666666666",
        "6666666644666666",
        "6666677644466666",
        "6667777764666676",
        "6666776666666777",
        "6666666666666676",
        "4666666776666666",
        "4466667777666666",
        "6466667767666446",
        "6666666666664446",
        "6677666666666466",
        "6777766666666666",
        "6677666666666666",
    ])

    # 1. TRI_TEX 3D ROAD COBBLESTONE / JUNGLE TRAIL TEXTURE (16x16 = 256 B, even-aligned RLE runs!)
    add_bb("TEX_ROAD", [
        "9999998899999988",
        "99AA998899AA9988",
        "9999998899999988",
        "8888888888888888",
        "9988999999889999",
        "998899AA998899AA",
        "9988999999889999",
        "8888888888888888",
        "9999998899999988",
        "99AA998899AA9988",
        "9999998899999988",
        "8888888888888888",
        "9988999999889999",
        "998899AA998899AA",
        "9988999999889999",
        "8888888888888888",
    ])

    # 2. TRI_TEX 3D CLIFF / STONE ARCHWAY MASONRY TEXTURE (16x16 = 256 B, even-aligned stone blocks!)
    add_bb("TEX_WALL", [
        "7777777777777777",
        "6666666666666666",
        "4444444444444444",
        "4455555544555555",
        "4455555544555555",
        "4444444444444444",
        "5555445555554455",
        "5555445555554455",
        "4444444444444444",
        "4455555544555555",
        "4455555544555555",
        "4444444444444444",
        "5555445555554455",
        "5555445555554455",
        "4444444444444444",
        "4444444444444444",
    ])

    # 3. WOODEN CRATE (14x14 = 196 B) - Also used as TRI_TEX wooden lid/side & bridge planks!
    add_bb("CRATE_WOOD", [
        "1AAAAAAAAAAAA1",
        "A111111111111A",
        "A199999999991A",
        "A19AA9999AA91A",
        "A199AA99AA991A",
        "A1999AAAA9991A",
        "A19999AA99991A",
        "A19999AA99991A",
        "A1999AAAA9991A",
        "A199AA99AA991A",
        "A19AA9999AA91A",
        "A188888888881A",
        "A111111111111A",
        "18888888888881",
    ])

    # 4. '?' WUMPA CRATE (14x14 = 196 B)
    add_bb("CRATE_Q", [
        "1AAAAAAAAAAAA1",
        "A111111111111A",
        "A1991EEEE1991A",
        "A191E2222E191A",
        "A191E1991E191A",
        "A1991991EE191A",
        "A199991EE1991A",
        "A19991E219991A",
        "A19991E199991A",
        "A199991999991A",
        "A19991E199991A",
        "A188811188881A",
        "A111111111111A",
        "18888888888881",
    ])

    # 5. RED TNT CRATE (14x14 = 196 B)
    add_bb("CRATE_TNT", [
        "1CCCCCCCCCCCC1",
        "C111111111111C",
        "C1CCCCCCCCCC1C",
        "C111111111111C",
        "C122212121221C",
        "C112112221121C",
        "C112112221121C",
        "C112112121121C",
        "C112112121121C",
        "C111111111111C",
        "C1CCCCCCCCCC1C",
        "C188888888881C",
        "C111111111111C",
        "18888888888881",
    ])

    # 6. LIT FLASHING TNT CRATE (14x14 = 196 B)
    add_bb("CRATE_TNT_LIT", [
        "1EEEEEEEEEEEE1",
        "E111111111111E",
        "E12EEEEEEEE21E",
        "E111111111111E",
        "E122212121221E",
        "E112112221121E",
        "E112112221121E",
        "E112112121121E",
        "E112112121121E",
        "E111111111111E",
        "E12EEEEEEEE21E",
        "E1CCCCCCCCCC1E",
        "E111111111111E",
        "1CCCCCCCCCCCC1",
    ])

    # 7. BOUNCE CRATE (14x14 = 196 B)
    add_bb("CRATE_BOUNCE", [
        "1EEEEEEEEEEEE1",
        "E111111111111E",
        "E199992299991E",
        "E19992EE29991E",
        "E1992EEEE2991E",
        "E192EE22EE291E",
        "E199992299991E",
        "E19992EE29991E",
        "E1992EEEE2991E",
        "E192EE22EE291E",
        "E199999999991E",
        "E188888888881E",
        "E111111111111E",
        "18888888888881",
    ])

    # 8. AKU AKU MASK CRATE (14x14 = 196 B)
    add_bb("CRATE_AKU", [
        "1AAAAAAAAAAAA1",
        "A111111111111A",
        "A19C1E171F191A",
        "A191999999191A",
        "A119AAAAAA911A",
        "A11A1EE1EE1A1A",
        "A11A1E11E1A11A",
        "A11A99BB99A11A",
        "A11A922229A11A",
        "A119888888911A",
        "A199111111991A",
        "A188888888881A",
        "A111111111111A",
        "18888888888881",
    ])

    # 9. CHECKPOINT 'C' CRATE (14x14 = 196 B)
    add_bb("CRATE_CKPT", [
        "1FFFFFFFFFFFF1",
        "F111111111111F",
        "F199122221991F",
        "F1912EEEE2191F",
        "F112E11112E11F",
        "F112E19991111F",
        "F112E19999991F",
        "F112E19999991F",
        "F112E19991111F",
        "F112E11112E11F",
        "F1912EEEE2191F",
        "F188122221881F",
        "F111111111111F",
        "18888888888881",
    ])

    # 10. WUMPA FRUIT (12x12 = 144 B)
    add_bb("WUMPA", [
        ".....1771...",
        "....17771...",
        "...11171....",
        "..1BBBBB1...",
        ".1B2EBEEB1..",
        ".1B2EBBBB1..",
        "1BBBBBBBBC1.",
        "1BBBBBBCCC1.",
        ".1BBBBCCC1..",
        ".1BBCCCC1...",
        "..1CCCC1....",
        "...1111.....",
    ])

    # 11. TROPICAL JUNGLE PALM TREE (16x20 = 320 B)
    add_bb("PALM_TREE", [
        "...111....111...",
        ".117771..177711.",
        "1777677117767771",
        "1766177777716671",
        "..16619AA91661..",
        "117719AAAA917711",
        "1761.18AA81.1671",
        "11....1991....11",
        "......1AA1......",
        "......19A1......",
        "......1891......",
        ".....19AA1......",
        ".....189A1......",
        ".....19AA1......",
        "....19AA91......",
        "....189A91......",
        "....19AA91......",
        "...189AA981.....",
        "..1668888661....",
        "..1111111111....",
    ])

    # 12. TIKI TOTEM TORCH PILLAR (12x20 = 240 B)
    add_bb("TIKI_PILLAR", [
        "....1E1.....",
        "...1E2E1....",
        "..1CE2EC1...",
        "...1CCC1....",
        ".1111111111.",
        ".1AAAAAAAA1.",
        ".1A1EE1EE11.",
        ".1A1E11E1A1.",
        ".1A99BB99A1.",
        ".1A912219A1.",
        ".1888888881.",
        ".1AAAAAAAA1.",
        ".191C11C191.",
        ".1999EE9991.",
        ".1991111991.",
        ".1888888881.",
        ".1999999991.",
        "188888888881",
        "166888888661",
        "111111111111",
    ])

    # 13. JUNGLE CRAB ENEMY (16x12 = 192 B)
    add_bb("CRAB", [
        ".1CC1......1CC1.",
        "1C22C1....1C22C1",
        "1CCCC111111CCCC1",
        ".111CCCCCCCC111.",
        "..1C21CCCC12C1..",
        "..1C22CCCC22C1..",
        ".1CCCCCCCCCCCC1.",
        ".1CCBBBBBBBBCC1.",
        ".111CCCCCCCC111.",
        "1C1..1C11C1..1C1",
        "11...11..11...11",
        "................",
    ])

    # 14. SPINY TURTLE ENEMY (16x12 = 192 B)
    add_bb("TURTLE", [
        ".....121121.....",
        "....12E11E21....",
        "..121177771121..",
        ".12E17766771E21.",
        "..11776EE67711..",
        ".17776677667771.",
        "1766677667766671",
        "1111111111111111",
        ".1DDD1DDDD1DDD1.",
        ".1D1D1DDDD1D1D1.",
        "..111..11..111..",
        "................",
    ])

    # 15. TIKI SHIELD TRIBESMAN / GUARD (14x18 = 252 B)
    add_bb("GUARD", [
        "...1C1E1F1....",
        "..11C1E1F11...",
        ".18888888881..",
        ".181EE11EE181.",
        ".18888BB88881.",
        ".188122221881.",
        "..1888888881..",
        "11111111111111",
        "1AAAAAAAAAAAA1",
        "1A991CCCC199A1",
        "1A91CE22EC19A1",
        "1A91C2EE2C19A1",
        "1A991CCCC199A1",
        "1A8888888888A1",
        "11111111111111",
        "...18811881...",
        "...18811881...",
        "..1111..1111..",
    ])

    # 16. WARP ROOM PORTAL VORTEX (16x18 = 288 B)
    portal_rows = []
    for y in range(18):
        row = []
        for x in range(16):
            dx = (x - 7.5) / 7.2
            dy = (y - 8.5) / 8.2
            d = math.hypot(dx, dy)
            if d > 1.0:
                row.append(".")
            elif d > 0.86:
                row.append("E" if ((x + y) & 1) else "1")
            elif d > 0.66:
                row.append("F")
            elif d > 0.44:
                row.append("3" if ((x ^ y) & 2) else "F")
            elif d > 0.22:
                row.append("2" if ((x + y) & 1) else "E")
            else:
                row.append("2")
        portal_rows.append("".join(row))
    add_bb("PORTAL", portal_rows)

    return bytes(blob), meta


def make_sprites_4bpp():
    """Generate full multi-directional Crash Bandicoot (back/side/front/flip/duck/slide/slam/spin) & Aku Aku."""
    sprites = bytearray()
    offsets = {}

    def add_spr(name, rows):
        w = len(rows[0])
        assert all(len(r) == w for r in rows), f"Bad sprite {name}: {[len(r) for r in rows]}"
        offsets[name] = len(sprites)
        sprites.extend(pack_4bpp_rows(rows))

    # 1. CRASH BACK IDLE (18x22 = 198 B, facing away into 3D trail!)
    add_spr("CRASH_BACK_IDLE", [
        ".......1111.......",
        "......1BBBB1......",
        "....11BBBBBB11....",
        "...1BB1BBBB1BB1...",
        "..1B1B1BBBB1B1B1..",
        "...1BB1BBBB1BB1...",
        "....1BBBBBBBB1....",
        "...1BBBBBBBBBB1...",
        "..1BBBBBBBBBBBB1..",
        ".1BB1BBBBBBBB1BB1.",
        ".1D1.1BBDDDB1.1D1.",
        ".11..1FFFFFF1..11.",
        "....1FFFFFFFF1....",
        "....1FFF11FFF1....",
        "....1FFF11FFF1....",
        "....1FF1..1FF1....",
        "....1BB1..1BB1....",
        "...1CCC1..1CCC1...",
        "..1C22C1..1C22C1..",
        "..1CCCC1..1CCCC1..",
        "..122221..122221..",
        "..111111..111111..",
    ])

    # 2. CRASH BACK RUN (18x22 = 198 B, flip X for alternating stride!)
    add_spr("CRASH_BACK_RUN", [
        ".......1111.......",
        "......1BBBB1......",
        "....11BBBBBB11....",
        "...1BB1BBBB1BB1...",
        "..1B1B1BBBB1B1B1..",
        "...1BB1BBBB1BB1...",
        ".11.1BBBBBBBB1....",
        "1BB1BBBBBBBBBB1...",
        "1D11BBBBBBBBBBB1..",
        ".11.1BBBBBBBB1BB1.",
        "....1BBDDDBBB11D1.",
        "....1FFFFFFFF1.11.",
        "...1FFFFFFFFF1....",
        "...1FFFF11FFF1....",
        "..1FFF1...1FF1....",
        "..1BB1.....1BB1...",
        ".1CCC1.....1CCC1..",
        ".1C22C1....1C22C1.",
        ".122221....122221.",
        ".111111....111111.",
        "..................",
        "..................",
    ])

    # 3. CRASH SIDE IDLE (18x22 = 198 B, facing RIGHT — SPR_FLIP_X for LEFT!)
    add_spr("CRASH_SIDE_IDLE", [
        "....1111..........",
        "...1BBBB11........",
        "..1BBBBBBB11......",
        ".1BB1BBBB2211.....",
        "..11BBBBB21211....",
        "....1BBBB22DDD1...",
        "...1BBBBBBDDDD11..",
        "....1BBBBBBDD11...",
        ".....1BBBBBBB1....",
        "....1BBBBBBDD1....",
        "...1BB1BBBBDD1....",
        "...1BB1BBBBDD1....",
        "...1D1.1FFFF1.....",
        "...11..1FFFFF1....",
        "......1FFFFFF1....",
        "......1FF11FF1....",
        "......1BB11BB1....",
        ".....1CCC11CCC1...",
        ".....1CCC21CCC21..",
        ".....1CCCC1CCCC1..",
        ".....12222122221..",
        ".....11111111111..",
    ])

    # 4. CRASH SIDE RUN 1 (18x22 = 198 B, dynamic profile stride!)
    add_spr("CRASH_SIDE_RUN1", [
        ".....1111.........",
        "....1BBBB11.......",
        "...1BBBBBBB11.....",
        "..1BB1BBBB2211....",
        "...11BBBBB21211...",
        ".....1BBBB22DDD1..",
        "....1BBBBBBDDDD11.",
        ".....1BBBBBBDD11..",
        "....1BBBBBBBB1....",
        "..11BBBBBBBBDD11..",
        ".1D11BBBBBBBB1DD1.",
        "..11.1BBBBBB1.11..",
        ".....1FFFFFF1.....",
        "....1FFFFFFFF1....",
        "...1FFF1..1FFF1...",
        "..1BB1.....1BB1...",
        ".1CCC1......1CCC1.",
        ".1CCC21.....1CCC21",
        ".122221.....122221",
        ".111111.....111111",
        "..................",
        "..................",
    ])

    # 5. CRASH SIDE RUN 2 (18x22 = 198 B, crossing legs mid-stride!)
    add_spr("CRASH_SIDE_RUN2", [
        "......1111........",
        ".....1BBBB11......",
        "....1BBBBBBB11....",
        "...1BB1BBBB2211...",
        "....11BBBBB21211..",
        "......1BBBB22DDD1.",
        ".....1BBBBBBDDDD11",
        "......1BBBBBBDD11.",
        ".....1BBBBBBB1....",
        "....1BBBBBBDD1....",
        "....1BB1BBBDD1....",
        "....1D11BBBB1.....",
        ".....11FFFFFF1....",
        "......1FFFFFF1....",
        ".....1FFF11FF1....",
        ".....1BB1.1BB1....",
        "....1CCC1.1CCC1...",
        "....1CCC211CCC21..",
        "....122221122221..",
        "....111111111111..",
        "..................",
        "..................",
    ])

    # 6. CRASH FRONT IDLE (18x22 = 198 B, facing TOWARD camera with iconic goofy grin!)
    add_spr("CRASH_FRONT_IDLE", [
        ".......1111.......",
        "......1BBBB1......",
        "....11BBBBBB11....",
        "...1BB1BBBB1BB1...",
        "..1B1B1221221B1B..",
        "...1BB1211121BB1..",
        "....1BB22122BB1...",
        "....1BDDDDDDDB1...",
        "...1BBDD111DDBB1..",
        "..1BB1D22222D1BB1.",
        ".1DD1.1BDDDDB1.1DD",
        ".111..1BDDDDB1.111",
        ".....1FFFFFFFF1...",
        ".....1FFFFFFFF1...",
        ".....1FFF11FFF1...",
        ".....1FF1..1FF1...",
        ".....1BB1..1BB1...",
        "....1CCC1..1CCC1..",
        "...1C22C1..1C22C1.",
        "...1CCCC1..1CCCC1.",
        "...122221..122221.",
        "...111111..111111.",
    ])

    # 7. CRASH FRONT RUN (18x22 = 198 B, flip X for alternating stride toward camera!)
    add_spr("CRASH_FRONT_RUN", [
        ".......1111.......",
        "......1BBBB1......",
        "....11BBBBBB11....",
        "...1BB1BBBB1BB1...",
        "..1B1B1221221B1B..",
        "...1BB1211121BB1..",
        "....1BB22122BB1...",
        ".11.1BDDDDDDDB1...",
        "1DD1BBDD111DDBB1..",
        ".11.1BD22222DB11..",
        "....1BBDDDDDBB1DD1",
        ".....1FFFFFFFF111.",
        "....1FFFFFFFFF1...",
        "....1FFFF11FFF1...",
        "...1FFF1...1FF1...",
        "...1BB1.....1BB1..",
        "..1CCC1.....1CCC1.",
        "..1C22C1....1C22C1",
        "..122221....122221",
        "..111111....111111",
        "..................",
        "..................",
    ])

    # 8. CRASH JUMP (18x22 = 198 B, upright jump!)
    add_spr("CRASH_JUMP", [
        ".......1111.......",
        ".11...1BBBB1...11.",
        "1DD111BBBBBB111DD1",
        "1BB1BB1BBBB1BB1BB1",
        ".1BB1B1BBBB1B1BB1.",
        "..11BBBBBBBBBB11..",
        "....1BBBBBBBB1....",
        "....1BBBBBBBB1....",
        "....1BBDDDBBB1....",
        "....1FFFFFFFF1....",
        "...1FFFF11FFFF1...",
        "..1FFF1....1FFF1..",
        ".1CCC1......1CCC1.",
        ".1C22C1....1C22C1.",
        ".122221....122221.",
        ".111111....111111.",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
    ])

    # 9. CRASH FORWARD FLIP 1 (18x18 = 162 B, tucked mid-somersault diving forward!)
    add_spr("CRASH_FLIP1", [
        ".....11111111.....",
        "...11CCCCCCCC11...",
        "..1CC22CCCC22CC1..",
        "..111FFFFFFFF111..",
        ".1FFFFFFFFFFFFFF1.",
        ".1FFFFF1111FFFFF1.",
        "1BBBBBBBBBBBBBBBB1",
        "1BBBB22BBBB22BBBB1",
        "1BBBBBBBBBBBBBBBB1",
        ".1BBBBBBDDDBBBBB1.",
        ".11BBBBDDDDDBBB11.",
        "..11BBBBBBBBBB11..",
        "...11122BB22111...",
        ".....11111111.....",
        "..................",
        "..................",
        "..................",
        "..................",
    ])

    # 10. CRASH FORWARD FLIP 2 (18x18 = 162 B, tucked inverted somersault!)
    add_spr("CRASH_FLIP2", [
        ".....11111111.....",
        "...11BBBBBBBB11...",
        "..1BBBB2222BBBB1..",
        ".1BBBBBBBBBBBBBB1.",
        ".1BBBDDDDDDDDBBB1.",
        "1BBBBDDDDDDDDBBBB1",
        "122FFFFFFFFFFFF221",
        "1FFFFFFFFFFFFFFFF1",
        ".1FFFF112211FFFF1.",
        ".11CC11CCCC11CC11.",
        "..1CC22CCCC22CC1..",
        "...11CCCCCCCC11...",
        ".....11222211.....",
        ".......1111.......",
        "..................",
        "..................",
        "..................",
        "..................",
    ])

    # 11. CRASH DUCK / CROUCH (18x14 = 126 B, crouched super low!)
    add_spr("CRASH_DUCK", [
        "......111111......",
        "....11BBBBBB11....",
        "...1BB1BBBB1BB1...",
        "..1B1B1BBBB1B1B1..",
        "..1BBBBBBBBBBBB1..",
        ".1BB1BBDDDDDB1BB1.",
        ".1D11FFFFFFFF11D1.",
        ".11.1FFFFFFFF1.11.",
        "...1FFFF11FFFF1...",
        "..1CCC11..11CCC1..",
        ".1C22C1....1C22C1.",
        ".1CCCC1....1CCCC1.",
        ".122221....122221.",
        ".111111....111111.",
    ])

    # 12. CRASH SLIDE KICK (20x14 = 140 B, iconic low Crash sliding kick!)
    add_spr("CRASH_SLIDE", [
        "...1111.............",
        "..1BBBB11...........",
        ".1BBBBBBB1..........",
        "1BB1BBBB211.........",
        ".11BBBBBBDD1........",
        "..1BBBBBBBBB11......",
        "...1BBBBBBBBFF11....",
        "...1DD1FFFFFFFFF1...",
        "....11.1FFFFFFFFFF1.",
        ".......1FFFFFF1CCCC1",
        "........111111C222C1",
        "..............1CCCC1",
        "..............122221",
        "..............111111",
    ])

    # 13. CRASH BELLY FLOP / BODY SLAM (20x16 = 160 B, wide mid-air belly-down slam!)
    add_spr("CRASH_SLAM", [
        ".......111111.......",
        ".....11BBBBBB11.....",
        ".11.1BBBBBBBBBB1.11.",
        "1DD1BBBB2222BBBB1DD1",
        "1BBBBBBBBBBBBBBBBBB1",
        ".11BBBBDDDDDDBBBB11.",
        "..1BBBBDDDDDDBBBB1..",
        ".1FFFFFFFFFFFFFFFF1.",
        "1FFFF11FFFFFF11FFFF1",
        "1CCC1..111111..1CCC1",
        "1C2C1..........1C2C1",
        "12221..........12221",
        "11111..........11111",
        "....................",
        "....................",
        "....................",
    ])

    # 14. CRASH TORNADO SPIN 1 (20x20 = 200 B)
    add_spr("CRASH_SPIN1", [
        "......11111111......",
        "...1122BBBBBB2211...",
        ".122BBBBBBBBBBBB221.",
        "12BBBB22222222BBBB21",
        "1BBBB2211111122BBBB1",
        "122BBBBBBBBBBBBBB221",
        ".1122BBBBBBBBBB2211.",
        "..1BBBB222222BBBB1..",
        ".122BBBBBBBBBBBB221.",
        "12BBBB22FFFF22BBBB21",
        ".1122FFFFFFFFFF2211.",
        "..122FFF2222FFF221..",
        "...1FFFFFFFFFFFF1...",
        "....122FFFFFF221....",
        ".....11FF22FF11.....",
        "......1CCCCCC1......",
        ".....1C22CC22C1.....",
        "......122CC221......",
        ".......112211.......",
        ".........11.........",
    ])

    # 15. CRASH TORNADO SPIN 2 (20x20 = 200 B)
    add_spr("CRASH_SPIN2", [
        "......11111111......",
        "...11BBBB22BBBB11...",
        ".1BBBB22222222BBBB1.",
        "122BBBBBBBBBBBBBB221",
        "1222BBBB2222BBBB2221",
        "1BBBBBB22BB22BBBBBB1",
        ".11BBBB222222BBBB11.",
        "..122BBBBBBBBBB221..",
        ".1BBBB22222222BBBB1.",
        "122BBBBBBBBBBBBBB221",
        "122FFFFFFFFFFFFFF221",
        ".11FFFF222222FFFF11.",
        "..1FFFF22FF22FFFF1..",
        "...122FFFFFFFF221...",
        "....1FFFF22FFFF1....",
        ".....1122FF2211.....",
        "......122CC221......",
        ".....1CCC22CCC1.....",
        "......1C2222C1......",
        ".......11CC11.......",
    ])

    # 16. CRASH VICTORY DANCE (18x22 = 198 B)
    add_spr("CRASH_WIN", [
        ".11....1111....11.",
        "1DD1..1BBBB1..1DD1",
        "1BB111BBBBBB111BB1",
        ".1BB1B1BBBB1B1BB1.",
        "..1BBBBBBBBBBBB1..",
        "...1BB221122BB1...",
        "...1BDDDDDDDDB1...",
        "....1BD2222DB1....",
        "....1BBDDDDBB1....",
        "....1FFFFFFFF1....",
        "....1FFFFFFFF1....",
        "....1FFF11FFF1....",
        "....1FFF11FFF1....",
        "....1FF1..1FF1....",
        "....1BB1..1BB1....",
        "...1CCC1..1CCC1...",
        "..1C22C1..1C22C1..",
        "..1CCCC1..1CCCC1..",
        "..122221..122221..",
        "..111111..111111..",
        "..................",
        "..................",
    ])

    # 17. AKU AKU FLOATING TIKI MASK (12x14 = 84 B)
    add_spr("AKU_MASK", [
        ".1C11E1171F1",
        ".1C11E1171F1",
        "..199999991.",
        ".19AAAAAAA91",
        ".1A1EE1EE1A1",
        ".1A1E11E11A1",
        ".1A999B999A1",
        ".1A9122219A1",
        ".1A9121219A1",
        ".19888888891",
        "..188888881.",
        "...1888881..",
        "....11111...",
        "............",
    ])

    return bytes(sprites), offsets


def make_stages():
    """Create 4 full 80-segment 3D Island Stages with dramatic hills, curves, 3D arches, pits & stacked crates!"""
    # Object types:
    #   1=WOOD_CRATE, 2=Q_CRATE, 3=TNT_CRATE, 4=BOUNCE_CRATE, 5=AKU_CRATE, 6=CKPT_CRATE
    #   7=WUMPA, 8=CRAB, 9=TURTLE, 10=GUARD, 11=BOULDER, 12=PORTAL
    # Segment flags: bit0=PIT GAP, bit1=WOODEN BRIDGE, bit2=3D OVERHEAD ARCHWAY!
    NUM_SEGS = 80
    MAX_OBJS = 36

    def build_stage(curve_fn, hill_fn, pit_segs, bridge_segs, arch_segs, objs_list, song_idx):
        segs = bytearray()
        for s in range(NUM_SEGS):
            cdx = max(-16, min(16, int(round(curve_fn(s)))))
            hy  = max(-14, min(14, int(round(hill_fn(s)))))
            fl = 0
            if s in pit_segs:
                fl |= 1  # BIT 0 = PIT GAP!
            if s in bridge_segs:
                fl |= 2  # BIT 1 = WOODEN BRIDGE!
            if s in arch_segs:
                fl |= 4  # BIT 2 = 3D OVERHEAD ARCHWAY!
            segs.extend(struct.pack("<bbB", cdx, hy, fl))
        assert len(objs_list) <= MAX_OBJS, f"Too many objects: {len(objs_list)}"
        ob = bytearray()
        for t, ox, sz, oy in objs_list:
            ob.extend(struct.pack("<BbBB", t, ox, sz, oy))
        while len(ob) < MAX_OBJS * 4:
            ob.extend(b"\x00\x00\x00\x00")
        return bytes(segs), bytes(ob), song_idx

    # ---- STAGE 1: N. SANITY JUNGLE ----
    o1 = [
        # Welcome Wumpa trail + stacked 3D crate tower right ahead!
        (7, 0, 5, 0), (7, 0, 7, 0),
        (2, -16, 10, 0), (1, 0, 10, 0), (2, 16, 10, 0), (2, 0, 10, 15),  # 2-high 3D crate stack!
        (5, -18, 15, 0),  # Aku Aku Mask crate!
        (8, 10, 18, 0),   # Jungle Crab!
        (7, -14, 21, 0), (7, 0, 22, 12), (7, 14, 23, 0),
        # Pit jump #1 (segs 25..26) with 3D Wumpa arc over chasm!
        (7, 0, 25, 16), (7, 0, 26, 16),
        (1, -18, 29, 0), (3, 0, 29, 0), (1, 18, 29, 0),  # Wood-TNT-Wood trap!
        (4, -14, 34, 0), (2, -14, 34, 20),               # Bounce crate + floating 3D '?' crate above!
        (8, 0, 38, 0),
        (6, 0, 41, 0),    # Checkpoint 'C' Crate!
        (7, -16, 44, 0), (7, -16, 46, 0), (2, 16, 46, 0),
        (9, -8, 50, 0),   # Spiny Turtle!
        # Suspension bridge & Pit #2 (segs 54..55)
        (7, 0, 54, 16), (7, 0, 55, 16),
        (2, -18, 59, 0), (3, 0, 59, 0), (2, 18, 59, 0),
        (8, 14, 63, 0), (10, -14, 66, 0),
        (4, 0, 69, 0), (7, 0, 70, 22),
        (1, -16, 72, 0), (2, 16, 72, 0),
        (12, 0, 77, 0),   # WARP PORTAL!
    ]
    st1 = build_stage(
        lambda s: 9.0 * math.sin(s * 0.14),
        lambda s: 9.0 * math.sin(s * 0.17),
        {25, 26, 54, 55},
        {42, 43, 44, 45, 46, 47, 48},
        {8, 19, 32, 49, 62, 74},  # 3D Jungle Totem Archways!
        o1, 0
    )

    # ---- STAGE 2: LOST TEMPLE RUINS ----
    o2 = [
        (7, -14, 5, 0), (7, 0, 7, 0), (7, 14, 9, 0),
        (2, -18, 11, 0), (3, 0, 11, 0), (2, 18, 11, 0), (2, -18, 11, 15),
        (10, 0, 16, 0),
        (5, 18, 19, 0),
        (7, 0, 22, 16), (7, 0, 23, 16),  # Pit #1 (22..23)
        (1, -16, 26, 0), (4, 0, 26, 0), (2, 0, 26, 20), (1, 16, 26, 0),
        (9, 12, 30, 0), (8, -12, 34, 0),
        (3, -16, 37, 0), (2, 0, 37, 0), (3, 16, 37, 0),
        (6, 0, 41, 0),
        (7, -16, 44, 0), (7, 0, 46, 16), (7, 16, 48, 0),  # Pit #2 (45..46)
        (10, -10, 51, 0), (2, 16, 53, 0),
        (3, -14, 57, 0), (1, 0, 57, 0), (3, 14, 57, 0),
        (9, 0, 61, 0),
        (7, 0, 64, 16), (7, 0, 65, 16),  # Pit #3 (64..65)
        (4, -14, 68, 0), (2, 14, 68, 0),
        (10, 0, 72, 0),
        (12, 0, 77, 0),
    ]
    st2 = build_stage(
        lambda s: 11.0 * math.sin(s * 0.16 + 0.7),
        lambda s: 10.0 * math.cos(s * 0.15),
        {22, 23, 45, 46, 64, 65},
        {24, 25, 26, 27, 47, 48, 49, 50},
        {7, 15, 29, 39, 55, 70},  # 3D Carved Stone Temple Archways!
        o2, 2
    )

    # ---- STAGE 3: BOULDER CANYON ----
    o3 = [
        (7, 0, 5, 0), (7, 0, 7, 0), (2, -16, 10, 0), (2, 16, 10, 0),
        (11, -12, 15, 0),  # GIANT ROLLING BOULDER #1!
        (5, 18, 17, 0),
        (7, 0, 21, 16), (7, 0, 22, 16),  # Pit #1 (21..22)
        (11, 12, 27, 0),   # GIANT ROLLING BOULDER #2!
        (4, -16, 30, 0), (2, -16, 30, 20), (3, 14, 32, 0),
        (8, 0, 35, 0),
        (11, 0, 39, 0),    # GIANT ROLLING BOULDER #3!
        (6, 16, 42, 0),
        (7, -14, 45, 16), (7, -14, 46, 16),  # Pit #2 (45..46)
        (2, -18, 49, 0), (1, 0, 49, 0), (2, 18, 49, 0), (1, 0, 49, 15),
        (11, -14, 54, 0),  # BOULDER #4!
        (9, 14, 57, 0), (3, -14, 60, 0), (4, 14, 60, 0),
        (7, 0, 64, 16), (7, 0, 65, 16),  # Pit #3 (64..65)
        (11, 12, 70, 0),   # BOULDER #5!
        (1, -16, 73, 0), (2, 0, 73, 0), (1, 16, 73, 0),
        (12, 0, 77, 0),
    ]
    st3 = build_stage(
        lambda s: 11.0 * math.sin(s * 0.19),
        lambda s: 11.0 * math.sin(s * 0.21),
        {21, 22, 45, 46, 64, 65},
        {30, 31, 32, 33, 34, 66, 67, 68},
        {8, 19, 36, 51, 69},  # 3D Canyon Natural Stone Archways!
        o3, 2
    )

    # ---- STAGE 4: CORTEX CASTLE ----
    o4 = [
        (7, 0, 5, 0), (3, -16, 9, 0), (2, 0, 9, 0), (3, 16, 9, 0), (2, 0, 9, 15),
        (10, 0, 14, 0), (5, -18, 17, 0),
        (7, 0, 20, 16), (7, 0, 21, 16),  # Pit #1 (20..21)
        (11, 14, 25, 0), (9, -14, 28, 0),
        (3, -18, 32, 0), (4, 0, 32, 0), (2, 0, 32, 20), (3, 18, 32, 0),
        (7, 0, 36, 16), (7, 0, 37, 16),  # Pit #2 (36..37)
        (6, 0, 40, 0),
        (10, -14, 44, 0), (10, 14, 48, 0),
        (2, -16, 51, 0), (3, 0, 51, 0), (2, 16, 51, 0),
        (7, 0, 55, 16), (7, 0, 56, 16),  # Pit #3 (55..56)
        (11, -12, 60, 0), (9, 14, 63, 0),
        (4, -14, 66, 0), (3, 0, 66, 0), (4, 14, 66, 0),
        (10, 0, 71, 0), (2, -16, 74, 0), (2, 16, 74, 0),
        (12, 0, 77, 0),
    ]
    st4 = build_stage(
        lambda s: 9.0 * math.cos(s * 0.17),
        lambda s: 9.0 * math.sin(s * 0.15 + 1.0),
        {20, 21, 36, 37, 55, 56},
        {10, 11, 12, 13, 41, 42, 43, 44, 68, 69, 70},
        {7, 18, 30, 45, 62, 74},  # 3D Cortex Steel Reactor Gantries!
        o4, 3
    )

    return [st1, st2, st3, st4]


def make_inv_z_lut():
    """Precomputed 256-entry perspective scale LUT: inv_z[dz] = round(256 * 56 / dz) for dz=1..255."""
    out = []
    for dz in range(256):
        if dz < 8:
            out.append(1792)
        else:
            out.append(min(2048, int(round(256.0 * 56.0 / dz))))
    return out


def make_font_4x6():
    """64 ASCII glyphs (0x20..0x5F), 4x6 1bpp row-major MSB-first (6 B/glyph = 384 B)."""
    glyphs = {
        " ": [0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "!": [0x4, 0x4, 0x4, 0x4, 0x0, 0x4],
        "-": [0x0, 0x0, 0xE, 0x0, 0x0, 0x0],
        ".": [0x0, 0x0, 0x0, 0x0, 0x0, 0x4],
        "/": [0x2, 0x2, 0x4, 0x8, 0x8, 0x0],
        ":": [0x0, 0x4, 0x0, 0x0, 0x4, 0x0],
        "+": [0x0, 0x4, 0xE, 0x4, 0x0, 0x0],
        "*": [0x0, 0xA, 0x4, 0xE, 0x4, 0xA],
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
    }
    out = bytearray()
    for code in range(0x20, 0x60):
        ch = chr(code)
        rows = glyphs.get(ch, glyphs.get(ch.upper(), [0] * 6))
        for r in rows:
            out.append((r & 0xF) << 4)
    return bytes(out)


# ---- Original Tropical Marimba & Tribal Drum 4-Song UZM1 Chiptune Pack ----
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
    return bytes(((inst & 0xF0) | ((per >> 8) & 0x0F), per & 0xFF,
                  ((inst & 0x0F) << 4) | (eff & 0x0F), param & 0xFF))


def build_pattern(ch_tracks):
    out = bytearray()
    for row in range(64):
        for ch in range(4):
            entry = ch_tracks[ch].get(row)
            out.extend(encode_mod_cell(*entry) if entry else b"\x00\x00\x00\x00")
    assert len(out) == 1024
    return bytes(out)


def make_uzm1_music():
    """Synthesize Crash-flavored tropical marimba, woody xylophone, quirky bass & tribal drums!"""
    # 1. Tropical Woody Marimba (one-shot fast woody decay with 4th-harmonic chime!)
    blob_marimba = bytearray()
    for i in range(256):
        t = 2.0 * math.pi * i / 32.0
        env = math.exp(-i / 75.0)
        over = math.exp(-i / 18.0)
        v = (0.85 * math.sin(t) + 0.45 * over * math.sin(4.0 * t)) * env
        blob_marimba.append(max(-124, min(124, int(round(v * 118.0)))) & 0xFF)

    # 2. Warm Jungle Harm / Pad Flute (32 samples, looping)
    blob_flute = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = 0.78 * math.sin(t) + 0.25 * math.sin(3.0 * t)
        blob_flute.append(max(-118, min(118, int(round(v * 92.0)))) & 0xFF)

    # 3. Quirky Bouncy Tuba/Bassoon Bass (32 samples, looping)
    blob_bass = bytearray()
    for i in range(32):
        t = 2.0 * math.pi * i / 32.0
        v = 0.65 * math.sin(t) + 0.45 * math.sin(2.0 * t) + 0.28 * math.sin(3.0 * t)
        blob_bass.append(max(-120, min(120, int(round(v * 95.0)))) & 0xFF)

    # 4. Tribal Deep Tom / Kick (180 samples, one-shot)
    blob_tom = bytearray()
    ph = 0.0
    for i in range(180):
        env = math.exp(-i / 48.0)
        ph += 0.36 * math.exp(-i / 28.0) + 0.085
        s = int(round(122 * env * math.sin(ph)))
        blob_tom.append(max(-127, min(127, s)) & 0xFF)

    # 5. Crisp Bongo / Woodblock Slap (140 samples, one-shot)
    blob_bongo = bytearray()
    ph = 0.0
    for i in range(140):
        env = math.exp(-i / 30.0)
        ph += 0.65 * math.exp(-i / 16.0) + 0.22
        s = int(round(115 * env * math.sin(ph)))
        blob_bongo.append(max(-127, min(127, s)) & 0xFF)

    # 6. Jungle Shaker (60 samples, one-shot)
    blob_shaker = bytearray()
    lfsr = 0xBEEF
    for i in range(60):
        env = math.exp(-i / 12.0)
        bit = ((lfsr >> 0) ^ (lfsr >> 2)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        n = 1.0 if (lfsr & 1) else -1.0
        blob_shaker.append(max(-127, min(127, int(round(n * 88 * env)))) & 0xFF)

    blobs = [bytes(blob_marimba), bytes(blob_flute), bytes(blob_bass),
             bytes(blob_tom), bytes(blob_bongo), bytes(blob_shaker)]

    def tribal_drums():
        d = {}
        for r in range(64):
            m = r & 15
            if m in (0, 6, 10):
                d[r] = ("C-2", 4, 0, 0)
            elif m in (3, 8, 14):
                d[r] = ("G-2", 5, 0, 0)
            elif (r & 1) == 0:
                d[r] = ("A-2", 6, 0xC, 26)
            if m == 12:
                d[r] = ("E-2", 5, 0, 0)
        return d

    # ---- SONG 0: N. SANITY MARIMBA (Playful syncopated tropical island theme!) ----
    p0_lead = {
        0: ("G-2", 1, 0xF, 0x04), 2: ("B-2", 1, 0, 0), 4: ("D-3", 1, 0, 0), 6: ("E-3", 1, 0, 0),
        8: ("D-3", 1, 0, 0), 10: ("B-2", 1, 0, 0), 12: ("G-2", 1, 0, 0), 14: ("A-2", 1, 0, 0),
        16: ("G-2", 1, 0, 0), 18: ("E-2", 1, 0, 0), 20: ("G-2", 1, 0, 0), 22: ("B-2", 1, 0, 0),
        24: ("A-2", 1, 0, 0), 28: ("F#2", 1, 0, 0),
        32: ("G-2", 1, 0, 0), 34: ("B-2", 1, 0, 0), 36: ("D-3", 1, 0, 0), 38: ("G-3", 1, 0, 0),
        42: ("E-3", 1, 0, 0), 44: ("D-3", 1, 0, 0), 46: ("C-3", 1, 0, 0),
        48: ("B-2", 1, 0, 0), 50: ("A-2", 1, 0, 0), 52: ("G-2", 1, 0, 0), 56: ("D-3", 1, 0, 0),
        60: ("B-2", 1, 0, 0), 62: ("A-2", 1, 0, 0),
    }
    p0_harm = {
        0: ("G-1", 2, 0x0, 0x47), 16: ("E-1", 2, 0x0, 0x37),
        32: ("C-2", 2, 0x0, 0x47), 48: ("D-2", 2, 0x0, 0x47),
    }
    p0_bass = {
        0: ("G-1", 3, 0, 0), 4: ("D-2", 3, 0, 0), 8: ("G-1", 3, 0, 0), 12: ("B-1", 3, 0, 0),
        16: ("E-1", 3, 0, 0), 20: ("B-1", 3, 0, 0), 24: ("D-2", 3, 0, 0), 28: ("A-1", 3, 0, 0),
        32: ("C-2", 3, 0, 0), 36: ("G-2", 3, 0, 0), 40: ("E-2", 3, 0, 0), 44: ("C-2", 3, 0, 0),
        48: ("D-2", 3, 0, 0), 52: ("A-1", 3, 0, 0), 56: ("D-2", 3, 0, 0), 60: ("F#1", 3, 0, 0),
    }

    p1_lead = {
        0: ("C-3", 1, 0, 0), 2: ("E-3", 1, 0, 0), 4: ("G-3", 1, 0, 0), 8: ("E-3", 1, 0, 0), 12: ("C-3", 1, 0, 0),
        16: ("B-2", 1, 0, 0), 18: ("D-3", 1, 0, 0), 20: ("G-3", 1, 0, 0), 24: ("D-3", 1, 0, 0), 28: ("B-2", 1, 0, 0),
        32: ("A-2", 1, 0, 0), 34: ("C-3", 1, 0, 0), 36: ("F#3", 1, 0, 0), 40: ("E-3", 1, 0, 0), 44: ("D-3", 1, 0, 0),
        48: ("G-3", 1, 0, 0), 50: ("D-3", 1, 0, 0), 52: ("B-2", 1, 0, 0), 56: ("G-2", 1, 0, 0),
    }
    p1_harm = {
        0: ("C-2", 2, 0x0, 0x47), 16: ("G-1", 2, 0x0, 0x47),
        32: ("D-2", 2, 0x0, 0x47), 48: ("G-1", 2, 0x0, 0x47),
    }
    p1_bass = {
        0: ("C-2", 3, 0, 0), 4: ("G-2", 3, 0, 0), 8: ("C-2", 3, 0, 0), 12: ("E-2", 3, 0, 0),
        16: ("G-1", 3, 0, 0), 20: ("D-2", 3, 0, 0), 24: ("G-1", 3, 0, 0), 28: ("B-1", 3, 0, 0),
        32: ("D-2", 3, 0, 0), 36: ("A-2", 3, 0, 0), 40: ("F#2", 3, 0, 0), 44: ("D-2", 3, 0, 0),
        48: ("G-1", 3, 0, 0), 52: ("D-2", 3, 0, 0), 56: ("G-1", 3, 0, 0), 60: ("D-2", 3, 0, 0),
    }

    # ---- SONG 1: WARP PORTAL VICTORY FANFARE ----
    p2_lead = {
        0: ("G-2", 1, 0xF, 0x03), 2: ("B-2", 1, 0, 0), 4: ("D-3", 1, 0, 0), 6: ("G-3", 1, 0, 0),
        10: ("E-3", 1, 0, 0), 12: ("G-3", 1, 0, 0), 16: ("A-3", 1, 0, 0), 20: ("G-3", 1, 0, 0),
        34: ("G-2", 1, 0xC, 0),
    }
    p2_harm = {
        0: ("G-1", 2, 0x0, 0x47), 10: ("C-2", 2, 0x0, 0x47), 20: ("G-2", 2, 0x0, 0x47), 34: ("G-1", 2, 0xC, 0),
    }
    p2_bass = {
        0: ("G-1", 3, 0, 0), 6: ("D-2", 3, 0, 0), 10: ("C-2", 3, 0, 0), 16: ("D-2", 3, 0, 0),
        20: ("G-1", 3, 0, 0), 34: ("G-1", 3, 0xC, 0),
    }
    p2_drum = {
        0: ("C-2", 4, 0, 0), 4: ("G-2", 5, 0, 0), 10: ("C-2", 4, 0, 0), 16: ("G-2", 5, 0, 0), 20: ("C-2", 4, 0, 0),
    }

    # ---- SONG 2: TEMPLE & BOULDER DRUMS (Frantic tribal jungle chase!) ----
    p3_lead = {
        0: ("A-2", 1, 0xF, 0x03), 2: ("C-3", 1, 0, 0), 4: ("E-3", 1, 0, 0), 6: ("D#3", 1, 0, 0),
        8: ("E-3", 1, 0, 0), 10: ("C-3", 1, 0, 0), 12: ("A-2", 1, 0, 0), 14: ("G-2", 1, 0, 0),
        16: ("A-2", 1, 0, 0), 18: ("C-3", 1, 0, 0), 20: ("E-3", 1, 0, 0), 22: ("G-3", 1, 0, 0),
        24: ("F-3", 1, 0, 0), 26: ("E-3", 1, 0, 0), 28: ("D-3", 1, 0, 0), 30: ("C-3", 1, 0, 0),
        32: ("D-3", 1, 0, 0), 34: ("F-3", 1, 0, 0), 36: ("A-3", 1, 0, 0), 40: ("G-3", 1, 0, 0), 44: ("F-3", 1, 0, 0),
        48: ("E-3", 1, 0, 0), 50: ("D#3", 1, 0, 0), 52: ("E-3", 1, 0, 0), 56: ("B-2", 1, 0, 0), 60: ("E-3", 1, 0, 0),
    }
    p3_harm = {
        0: ("A-1", 2, 0x0, 0x37), 16: ("A-1", 2, 0x0, 0x37),
        32: ("D-2", 2, 0x0, 0x37), 48: ("E-1", 2, 0x0, 0x47),
    }
    p3_bass = {}
    for r in range(0, 64, 4):
        bn = ["A-1", "E-2", "A-1", "G-1", "A-1", "E-2", "A-1", "C-2",
              "D-2", "A-2", "D-2", "F-2", "E-1", "B-1", "E-2", "G#1"][r // 4]
        p3_bass[r] = (bn, 3, 0, 0)

    # ---- SONG 3: CORTEX CASTLE MARCH (Quirky villain minor march!) ----
    p4_lead = {
        0: ("C-3", 1, 0xF, 0x04), 2: ("D#3", 1, 0, 0), 4: ("G-3", 1, 0, 0), 6: ("F#3", 1, 0, 0),
        8: ("G-3", 1, 0, 0), 10: ("D#3", 1, 0, 0), 12: ("C-3", 1, 0, 0), 14: ("B-2", 1, 0, 0),
        16: ("C-3", 1, 0, 0), 18: ("D#3", 1, 0, 0), 20: ("G-3", 1, 0, 0), 22: ("G#3", 1, 0, 0),
        24: ("G-3", 1, 0, 0), 28: ("F-3", 1, 0, 0),
        32: ("F-3", 1, 0, 0), 34: ("D#3", 1, 0, 0), 36: ("D-3", 1, 0, 0), 38: ("C-3", 1, 0, 0),
        40: ("B-2", 1, 0, 0), 42: ("D-3", 1, 0, 0), 44: ("G-3", 1, 0, 0), 46: ("F-3", 1, 0, 0),
        48: ("D#3", 1, 0, 0), 50: ("D-3", 1, 0, 0), 52: ("C-3", 1, 0, 0), 56: ("G-2", 1, 0, 0), 60: ("B-2", 1, 0, 0),
    }
    p4_harm = {
        0: ("C-2", 2, 0x0, 0x37), 16: ("G#1", 2, 0x0, 0x47),
        32: ("F-1", 2, 0x0, 0x37), 48: ("G-1", 2, 0x0, 0x47),
    }
    p4_bass = {}
    for r in range(0, 64, 4):
        bn = ["C-2", "G-2", "C-2", "B-1", "C-2", "G-2", "G#1", "D#2",
              "F-1", "C-2", "G-1", "D-2", "C-2", "G-1", "G-1", "B-1"][r // 4]
        p4_bass[r] = (bn, 3, 0, 0)

    patterns = [
        build_pattern([p0_lead, p0_harm, p0_bass, tribal_drums()]),
        build_pattern([p1_lead, p1_harm, p1_bass, tribal_drums()]),
        build_pattern([p2_lead, p2_harm, p2_bass, p2_drum]),
        build_pattern([p3_lead, p3_harm, p3_bass, tribal_drums()]),
        build_pattern([p4_lead, p4_harm, p4_bass, tribal_drums()]),
    ]

    insts = [
        (0, 62, 0, 0, 0, 0),                   # 1: Tropical Marimba (one-shot woody decay!)
        (1, 30, 0, 1, 0, len(blob_flute)),     # 2: Warm Jungle Flute Pad
        (2, 56, 0, 1, 0, len(blob_bass)),      # 3: Quirky Bassoon/Tuba Bass
        (3, 62, 0, 0, 0, 0),                   # 4: Deep Tribal Tom
        (4, 54, 0, 0, 0, 0),                   # 5: Crisp Bongo / Woodblock
        (5, 34, 0, 0, 0, 0),                   # 6: Jungle Shaker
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
    out.extend(struct.pack("<BBBB128sI", 4, 0, 2, len(insts), bytes([0, 0, 1, 0] + [0] * 124), insts_off))
    out.extend(struct.pack("<BBBB128sI", 1, 2, 1, len(insts), bytes([0] + [0] * 127), insts_off))
    out.extend(struct.pack("<BBBB128sI", 2, 3, 1, len(insts), bytes([0, 0] + [0] * 126), insts_off))
    out.extend(struct.pack("<BBBB128sI", 2, 4, 1, len(insts), bytes([0, 0] + [0] * 126), insts_off))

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


def fmt_c_array(name, data, progmem=True):
    attr = " PROGMEM" if progmem else ""
    lines = [f"static const uint8_t {name}[{len(data)}]{attr} = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def fmt_u16_array(name, vals):
    lines = [f"static const uint16_t {name}[{len(vals)}] PROGMEM = {{"]
    for i in range(0, len(vals), 12):
        lines.append("    " + ", ".join(str(v) for v in vals[i : i + 12]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    bb_blob, bb_meta = make_billboards_8bpp()
    spr_blob, spr_off = make_sprites_4bpp()
    stages = make_stages()
    inv_z = make_inv_z_lut()
    font_blob = make_font_4x6()
    uzm1_blob = make_uzm1_music()

    all_pal = bytes(c for p in PALETTES for c in p)
    all_segs = b"".join(s[0] for s in stages)
    all_objs = b"".join(s[1] for s in stages)
    stage_songs = [s[2] for s in stages]

    arena_total = len(bb_blob) + len(spr_blob) + len(font_blob) + 36
    assert arena_total <= 7360, f"Arena overflow: {arena_total} > 7360 B!"

    out_path = os.path.join(OUT_DIR, "assets_data.h")
    with open(out_path, "w") as f:
        f.write("/* Auto-generated by tools/gen_assets.py - DO NOT EDIT */\n")
        f.write("#ifndef ASSETS_DATA_H\n#define ASSETS_DATA_H\n\n")
        f.write("#include <stdint.h>\n")
        f.write("#ifdef __AVR__\n#include <avr/pgmspace.h>\n#else\n#define PROGMEM\n#endif\n\n")
        f.write(f"#define NUM_STAGES {len(stages)}u\n")
        f.write("#define STAGE_SEGS 80u\n")
        f.write("#define STAGE_SEG_BYTES (STAGE_SEGS * 3u)\n")
        f.write("#define STAGE_MAX_OBJS 36u\n")
        f.write("#define STAGE_OBJ_BYTES (STAGE_MAX_OBJS * 4u)\n\n")
        for name, (off, w, h) in bb_meta.items():
            f.write(f"#define BB_OFF_{name} {off}u\n")
            f.write(f"#define BB_W_{name} {w}u\n")
            f.write(f"#define BB_H_{name} {h}u\n")
        f.write("\n")
        for name, off in spr_off.items():
            f.write(f"#define SPR_OFF_{name} {off}u\n")
        f.write("\n")
        f.write(fmt_c_array("g_palettes_rgb332", all_pal) + "\n\n")
        f.write(fmt_c_array("g_billboards_8bpp", bb_blob) + "\n\n")
        f.write(fmt_c_array("g_sprites_4bpp", spr_blob) + "\n\n")
        f.write(fmt_c_array("g_font_4x6", font_blob) + "\n\n")
        f.write(fmt_c_array("g_stage_segs", all_segs) + "\n\n")
        f.write(fmt_c_array("g_stage_objs", all_objs) + "\n\n")
        f.write("static const uint8_t g_stage_song[NUM_STAGES] PROGMEM = { " +
                ", ".join(str(x) for x in stage_songs) + " };\n\n")
        f.write(fmt_u16_array("g_inv_z_lut", inv_z) + "\n\n")
        f.write(f"#define UZM1_PACK_LEN {len(uzm1_blob)}UL\n")
        f.write(f"#define UZM1_PACK_CRC32 0x{(zlib.crc32(uzm1_blob) & 0xFFFFFFFF):08X}UL\n\n")
        f.write(fmt_c_array("g_uzm1_pack", uzm1_blob) + "\n\n")
        f.write("#endif\n")

    print(f"Generated {out_path}:")
    print(f"  8bpp 3D Billboards: {len(bb_blob)} B")
    print(f"  4bpp Crash/Aku Sprites: {len(spr_blob)} B")
    print(f"  ESP8266 Arena Total: {arena_total} / 7360 B (0 B heap!)")
    print(f"  4 3D Stages (80 segs + 36 objs each): {len(all_segs) + len(all_objs)} B")
    print(f"  UZM1 Tropical Marimba Pack (4 songs): {len(uzm1_blob)} B")


if __name__ == "__main__":
    main()
