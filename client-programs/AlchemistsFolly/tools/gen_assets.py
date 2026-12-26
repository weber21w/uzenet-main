#!/usr/bin/env python3
"""
gen_assets.py - Asset & dark-medieval UZM1 music generator for Alchemist's Folly.

Generates src/assets_data.h containing:
  - 16-color Gothic/Iron/Alchemy RGB332 palette
  - 48 x 8x8 packed-4bpp isometric-styled medieval tiles (1,536 B)
  - Packed-4bpp sprite atlas (<= 4,096 B) with:
      * 3 grounded hero classes (Alchemist, Artificer, Vanguard) x 2 frames (16x16)
      * 6 realistic human enemy types (Brigand, Savage, Crossbowman, Barbarian,
        Rogue Pyrotech, Ironclad Marauder) x 2 frames (16x16)
      * 1 towering Hill Giant / Goliath Boss x 2 frames (16x24)
      * Town NPCs (Apothecary, Blacksmith) & Crucible Bench (16x16)
      * Clockwork Dart Turret, Campfire Brazier (2f), Iron Chest (2f), Barrel
      * Projectiles, AoE bursts, loot icons, 8x8 skill icons, gauntlet mouse cursor
  - 64-glyph 4x6 1bpp crisp pixel font (384 B)
  - 4-song original CC0 UZM1 ProTracker dark medieval soundtrack (cached in ESP flash)
"""
import math
import os
import struct
import zlib

# ==================== 16-Color Dark Gothic / Alchemy Palette ====================
# Uzebox RGB332 format: BBGGGRRR
def rgb332(r8, g8, b8):
    r3 = min(7, int(round(r8 * 7 / 255.0)))
    g3 = min(7, int(round(g8 * 7 / 255.0)))
    b2 = min(3, int(round(b8 * 3 / 255.0)))
    return (b2 << 6) | (g3 << 3) | r3

PALETTE_RGB = [
    (0,   0,   0),    # 0: Transparent / Void Black
    (24,  24,  44),   # 1: Obsidian Slate (deep shadow / UI bg)
    (56,  56,  76),   # 2: Dark Iron / Dungeon Wall
    (104, 108, 124),  # 3: Cobble Stone / Mid-Steel
    (168, 176, 192),  # 4: Polished Steel / Silver
    (248, 240, 216),  # 5: Ivory Parchment / Bright Highlight
    (88,  48,  24),   # 6: Deep Earth / Leather / Wood
    (156, 96,  44),   # 7: Warm Bronze / Brass / Tan
    (228, 168, 112),  # 8: Warm Flesh / Sand
    (136, 16,  24),   # 9: Dark Crimson / Cloak / Deep Orb
    (236, 40,  32),   # 10: Bright Scarlet / Blood / Naphtha Core
    (244, 124, 24),   # 11: Ember Orange / Greek Fire / Torch
    (248, 212, 48),   # 12: Sulfur Gold / Coins / Boss Crown
    (36,  92,  36),   # 13: Highland Moss / Pine / Dark Acid
    (92,  212, 56),   # 14: Vitriol Lime / Acid Pool / Tonic
    (64,  216, 248),  # 15: Voltaic Cyan / Arc Lightning / Cryo-Brine
]
PALETTE_332 = [rgb332(*c) for c in PALETTE_RGB]

# Character-to-palette map for ASCII pixel art
CMAP = {
    '.': 0,  # transparent / black
    'k': 1,  # obsidian slate
    'd': 2,  # dark iron
    's': 3,  # cobble stone
    'a': 4,  # polished steel
    'w': 5,  # ivory white
    'b': 6,  # dark leather/earth
    'n': 7,  # bronze/tan
    'f': 8,  # flesh/sand
    'r': 9,  # dark crimson
    'R': 10, # bright scarlet
    'o': 11, # ember orange
    'y': 12, # sulfur gold
    'g': 13, # highland moss
    'G': 14, # vitriol lime
    'c': 15, # voltaic cyan
}

def pack_4bpp_grid(rows, w, h):
    assert len(rows) == h, f"Expected {h} rows, got {len(rows)}"
    out = bytearray()
    for y, row in enumerate(rows):
        assert len(row) == w, f"Row {y}: expected width {w}, got {len(row)}: {row!r}"
        for x in range(0, w, 2):
            hi = CMAP[row[x]]
            lo = CMAP[row[x + 1]]
            out.append((hi << 4) | lo)
    return bytes(out)

# ==================== 8x8 Isometric-Styled Medieval Tiles ====================
def make_tiles():
    raw_tiles = [
        # 0: Void / Abyss
        [
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
            "kkkkkkkk",
        ],
        # 1: Isometric Cobblestone A (Town / Courtyard - ultra-fast RLE horizontal courses)
        [
            "dddddddd",
            "ssssssss",
            "ssaaaass",
            "ssssssss",
            "dddddddd",
            "ssssssss",
            "ssssddss",
            "ssssssss",
        ],
        # 2: Isometric Cobblestone B (weathered - ultra-fast RLE)
        [
            "dddddddd",
            "ssssssss",
            "ssssssss",
            "ssssssss",
            "dddddddd",
            "ssssssss",
            "ssddssss",
            "ssssssss",
        ],
        # 3: Highland Dirt Road (warm horizontal packed earth)
        [
            "bbbbbbbb",
            "bbbbbbbb",
            "bbnnbbbb",
            "bbbbbbbb",
            "bbbbbbbb",
            "bbbbbbbb",
            "bbbbnnbb",
            "bbbbbbbb",
        ],
        # 4: Highland Grass A (clean turf bands)
        [
            "gggggggg",
            "gggggggg",
            "ggGGgggg",
            "gggggggg",
            "gggggggg",
            "gggggggg",
            "ggggggGG",
            "gggggggg",
        ],
        # 5: Highland Grass B (meadow with stone tuft)
        [
            "gggggggg",
            "gggggggg",
            "gggggggg",
            "ggddgggg",
            "gggggggg",
            "gggggggg",
            "gggggggg",
            "ggggGGgg",
        ],
        # 6: Dungeon Flagstone A (crisp beveled stone slabs)
        [
            "kkkkkkkk",
            "dddddddd",
            "ssssssss",
            "ssssssss",
            "ssssssss",
            "ssssddss",
            "dddddddd",
            "kkkkkkkk",
        ],
        # 7: Dungeon Flagstone B (moss-edged slab)
        [
            "kkkkkkkk",
            "dddddddd",
            "ssssssss",
            "ssggssss",
            "ssssssss",
            "ssssssss",
            "dddddddd",
            "kkkkkkkk",
        ],
        # 8: Foundry Iron Grate Floor (clean horizontal forged bars)
        [
            "dddddddd",
            "dddddddd",
            "kkkkkkkk",
            "dddddddd",
            "dddddddd",
            "kkookkkk",
            "dddddddd",
            "dddddddd",
        ],
        # 9: Highland Basalt Floor (dark volcanic slate courses)
        [
            "dddddddd",
            "dddddddd",
            "ddssssdd",
            "dddddddd",
            "kkkkkkkk",
            "dddddddd",
            "dddddddd",
            "dddddddd",
        ],
        # 10: Arena Sand/Stone Floor (sunlit crucible sand)
        [
            "nnnnnnnn",
            "nnnnnnnn",
            "nnffnnnn",
            "nnnnnnnn",
            "nnnnnnnn",
            "nnnnnnnn",
            "nnnnbbnn",
            "nnnnnnnn",
        ],
        # 11: Stone Wall Top (SOLID - bold horizontal battlement)
        [
            "aaaaaaaa",
            "ssssssss",
            "sskkssss",
            "ssssssss",
            "dddddddd",
            "dddddddd",
            "ddddkkdd",
            "kkkkkkkk",
        ],
        # 12: Stone Wall Front Face (SOLID - bold ashlar courses)
        [
            "ssssssss",
            "dddddddd",
            "ddddkkdd",
            "dddddddd",
            "ssssssss",
            "dddddddd",
            "kkkkkkkk",
            "dddddddd",
        ],
        # 13: Timber Palisade Wall (SOLID - horizontal braced logs)
        [
            "nnnnnnnn",
            "nnbbnnnn",
            "bbbbbbbb",
            "kkkkkkkk",
            "nnnnnnnn",
            "bbbbnnbb",
            "bbbbbbbb",
            "kkkkkkkk",
        ],
        # 14: Pine Tree / Rock Hedge (SOLID - Borderland)
        [
            "kkkggkkk",
            "kkggGgkk",
            "kgggGggk",
            "ggggGggg",
            "kggkgggk",
            "kkkbnbkk",
            "kkkbbbkk",
            "kkbkkbkk",
        ],
        # 15: Iron Foundry Pillar (SOLID)
        [
            "kaaaaaak",
            "kasddsaa",
            "kdsddsdk",
            "kdsddsdk",
            "kdsddsdk",
            "kdssssdk",
            "kddddddk",
            "kkkkkkkk",
        ],
        # 16: Basalt Cliff / Rock Wall (SOLID - Stronghold)
        [
            "kksssskk",
            "kssddssk",
            "sdddddds",
            "ddkddkdd",
            "dkddddkd",
            "ddkddkdd",
            "kkddddkk",
            "kkkkkkkk",
        ],
        # 17: Torch Sconce Wall (SOLID - glowing brazier wall)
        [
            "ddkyykdd",
            "dkoRRoKd".replace('K','k'),
            "dkkddkkd",
            "ssskssss",
            "dddkdddd",
            "dkdssdks",
            "dddddddd",
            "kkkkkkkk",
        ],
        # 18: Wooden Bridge / Plank Floor (WALKABLE)
        [
            "nnnnnnnn",
            "bbbbbbbb",
            "nbnnnnnb",
            "bbbbbbbb",
            "nnnnnnnn",
            "bbbbbbbb",
            "nnnbnnnn",
            "kkkkkkkk",
        ],
        # 19: Shallow Trench / Water (SOLID)
        [
            "kdkkkdkk",
            "dcdddcdd",
            "kdkkkdkk",
            "kkcdddkk",
            "dkkkdkkd",
            "ddcdccdd",
            "kdkkkdkk",
            "kkdkkdkk",
        ],
        # 20: Town Waystone / Zone Exit Arch (INTERACTABLE)
        [
            "kkyaaykk",
            "kacwwcak",
            "acccccca",
            "acwccwca",
            "acccccca",
            "kacwwcak",
            "kdssssdk",
            "kddddddk",
        ],
        # 21: Stairs Down (NEXT ZONE)
        [
            "dddddddd",
            "daaaaaad",
            "dssssssd",
            "dkddddkd",
            "dskkkkds",
            "dskkkkds",
            "dkkkkkkd",
            "kkkkkkkk",
        ],
        # 22: Stairs Up / Return to Town
        [
            "kkkkkkkk",
            "dkddddkd",
            "dssssssd",
            "daaaaaad",
            "dwwaawwd",
            "daaaaaad",
            "dssssssd",
            "dddddddd",
        ],
        # 23: Destructible Wooden Crate (BREAKABLE)
        [
            "kbbbbbbk",
            "bnnnnnnb",
            "bnbbbbnb",
            "bnbnbbnb",
            "bnbbnbnb",
            "bnbbbbnb",
            "bnnnnnnb",
            "kbbbbbbk",
        ],
        # 24: Destructible Oil Barrel (BREAKABLE - explodes!)
        [
            "kkbbbbkk",
            "kbnRnnnk",
            "baaaaaab",
            "bnRnnnnb",
            "bnRnnnnb",
            "baaaaaab",
            "kbnnnnnk",
            "kkbbbbkk",
        ],
        # 25: Forge Hearth / Anvil Tile (Town)
        [
            "kddddddk",
            "dkoooook",
            "dkoyyyok",
            "dkoRRook",
            "dssssssd",
            "daaaaaad",
            "kddddddk",
            "kkkkkkkk",
        ],
        # 26: Camp Tent Roof (SOLID - Town)
        [
            "kkkrrkkk",
            "kkrRrrkk",
            "krRRrrrk",
            "rRRRrrrr",
            "rrrrrrrr",
            "rkrkkrkr",
            "bkkkkkkb",
            "kkkkkkkk",
        ],
        # 27: Arena Brazier Hazard (SOLID - glowing)
        [
            "kkkyykkk",
            "kkoRRoKk".replace('K','k'),
            "kkororkk",
            "kdaaaadk",
            "kdssssdk",
            "kkddddkk",
            "kkdkkdkk",
            "kkkkkkkk",
        ],
        # 28: Blood/Scorch Floor Decal
        [
            "kkkddkkk",
            "kkdrsdkk",
            "kdrRrsdk",
            "dsrrrssd",
            "dssrsssd",
            "kdssssdk",
            "kkdssdkk",
            "kkkddkkk",
        ],
        # 29: Iron Bars / Gate (SOLID)
        [
            "aaaaaaaa",
            "kakakaka",
            "kakakaka",
            "dddddddd",
            "kakakaka",
            "kakakaka",
            "kakakaka",
            "dddddddd",
        ],
        # 30: Crushed Rubble (after crate/barrel destroyed)
        [
            "kkkkkkkk",
            "kkbkkbkk",
            "kbnkskkk",
            "kkkbkbnk",
            "kbkkbkkk",
            "kkksknbk",
            "kkbkkkkk",
            "kkkkkkkk",
        ],
        # 31: War Banner Tile (Stronghold)
        [
            "kkyyyykk",
            "kkrrrrkk",
            "kkrRrrkk",
            "kkrRrrkk",
            "kkryrrkk",
            "kkrrrrkk",
            "kkkrkkdk",
            "kkdkkdkk",
        ],
    ]
    # Pad up to 32 tiles (32 * 32 = 1024 B!)
    assert len(raw_tiles) == 32
    return [pack_4bpp_grid(t, 8, 8) for t in raw_tiles]

# ==================== Packed-4bpp Sprite Atlas ====================
def make_sprites():
    sprites = {}  # name -> (w, h, bytes)

    def add(name, rows):
        h = len(rows)
        w = len(rows[0])
        sprites[name] = (w, h, pack_4bpp_grid(rows, w, h))

    # --- 1. HERO: ALCHEMIST (16x16 x 2) — hooded leather coat, brass goggles, glowing naphtha flask ---
    add("HERO_ALCH_0", [
        ".....kkkkkk.....",
        "....kbbbbbbk....",
        "...kbnnnnnnbk...",
        "...kbfyffyfbk...",
        "...kbffffffbk...",
        "....kbbbbbbk....",
        "...kbbRyyRbbk...",
        "..kbbnoooobbbk..",
        "..kbfnbyybnfbk..",
        "..kbbnbGGbnbbk..",
        "...kbbbbbbbbk...",
        "...kbbddddbbk...",
        "....kbbkkbbk....",
        "....kbbkkbbk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("HERO_ALCH_1", [
        ".....kkkkkk.....",
        "....kbbbbbbk....",
        "...kbnnnnnnbk...",
        "...kbfyffyfbk...",
        "...kbffffffbk...",
        "....kbbbbbbk....",
        "...kbbRyyRbbk...",
        "..kbbnoooobbbk..",
        "..kbfnbyybnfbk..",
        "..kbbnbGGbnbbk..",
        "...kbbbbbbbbk...",
        "...kbbddddbbk...",
        "...kbbk..kbbk...",
        "..kddk....kddk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 2. HERO: ARTIFICER (16x16 x 2) — brass goggles, copper backpack, voltaic arc-rod ---
    add("HERO_ARTI_0", [
        ".....kkkkkk.....",
        "....kdddddk.....",
        "...kdyccccydk...",
        "...kdffffffdk...",
        "....kddddddk....",
        "..knykaaaakynk..",
        "..knykadcdaknk..",
        "..kbbkaaaakbbk..",
        "..kbfkaaaakfbk..",
        "...kddddddddk...",
        "...kddyyyyddk...",
        "...kddddddddk...",
        "....kddkkddk....",
        "....kddkkddk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    ])
    add("HERO_ARTI_1", [
        ".....kkkkkk.....",
        "....kdddddk.....",
        "...kdyccccydk...",
        "...kdffffffdk...",
        "....kddddddk....",
        "..knykaaaakynk..",
        "..knykadcdaknk..",
        "..kbbkaaaakbbk..",
        "..kbfkaaaakfbk..",
        "...kddddddddk...",
        "...kddyyyyddk...",
        "...kddddddddk...",
        "...kddk..kddk...",
        "..kbbk....kbbk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 3. HERO: VANGUARD (16x16 x 2) — horned iron helm, crimson cloak, steel broadsword & buckler ---
    add("HERO_VANG_0", [
        "...k........k...",
        "...kwkkkkkkwk...",
        "....kaaaaaak....",
        "...kadfkkfdak...",
        "...kaffffffak...",
        "..krrkaaaakrrk..",
        "..krkaasssakrk..",
        ".kawkasddsakrak.",
        ".kawkasddsakrrk.",
        ".kawkasddsakrk..",
        "..knkdddddkrk...",
        "...kddyyyyddk...",
        "....kddkkddk....",
        "....kaakkaak....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("HERO_VANG_1", [
        "...k........k...",
        "...kwkkkkkkwk...",
        "....kaaaaaak....",
        "...kadfkkfdak...",
        "...kaffffffak...",
        "..krrkaaaakrrk..",
        "..krkaasssakrk..",
        ".kawkasddsakrak.",
        ".kawkasddsakrrk.",
        ".kawkasddsakrk..",
        "..knkdddddkrk...",
        "...kddyyyyddk...",
        "...kddk..kddk...",
        "..kaak....kaak..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 4. ENEMY: BRIGAND / OUTLAW (16x16 x 2) ---
    add("EN_BRIG_0", [
        ".....kkkkkk.....",
        "....kddddddk....",
        "...kddffffddk...",
        "...kdfkffkfdk...",
        "....krrrrrrk....",
        "...kbbddddbbk...",
        "..kbbddddddbbk..",
        "..kbfddddddfbk..",
        ".kawkddddddk....",
        "..knkbbbbbbk....",
        "...kbbddddbbk...",
        "...kddddddddk...",
        "....kbbkkbbk....",
        "....kbbkkbbk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("EN_BRIG_1", [
        ".....kkkkkk.....",
        "....kddddddk....",
        "...kddffffddk...",
        "...kdfkffkfdk...",
        "....krrrrrrk....",
        "...kbbddddbbk...",
        "..kbbddddddbbk..",
        "..kbfddddddfbk..",
        "..kawkdddddk....",
        "...knkbbbbbk....",
        "...kbbddddbbk...",
        "...kddddddddk...",
        "...kbbk..kbbk...",
        "..kddk....kddk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 5. ENEMY: WILD SAVAGE (16x16 x 2) — war paint, bone club ---
    add("EN_SAVA_0", [
        "....kkbbbbkk....",
        "...kbbbbbbbbk...",
        "...kbfRffRfdk...",
        "...kbfwffwfbk...",
        "....kffffffk....",
        "..kwwkffffk.....",
        "..kwwkfnffkbb...",
        "...knkfnffkbbk..",
        "...kffnnnnffk...",
        "....kbbbbbbk....",
        "...kbbnnnnbbk...",
        "...kbbbbbbbbk...",
        "....kffkkffk....",
        "....kffkkffk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    ])
    add("EN_SAVA_1", [
        "....kkbbbbkk....",
        "...kbbbbbbbbk...",
        "...kbfRffRfdk...",
        "...kbfwffwfbk...",
        "....kffffffk....",
        "...kwwkfffk.....",
        "...kwwkfnfkbb...",
        "....knkfnfkbbk..",
        "...kffnnnnffk...",
        "....kbbbbbbk....",
        "...kbbnnnnbbk...",
        "...kbbbbbbbbk...",
        "...kffk..kffk...",
        "..kbbk....kbbk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 6. ENEMY: CROSSBOW MERCENARY (16x16 x 2) ---
    add("EN_XBOW_0", [
        "....kkkkkkkk....",
        "...kssssssssk...",
        "...ksffffffsk...",
        "...ksfkffkfsk...",
        "....kddddddk....",
        "...kggddddggk...",
        "..kggddddddggk..",
        "..kbfddaaabbbk..",
        "....kdawwabnbk..",
        "...kggddddggk...",
        "...kbbbbbbbbk...",
        "...kddddddddk...",
        "....kddkkddk....",
        "....kddkkddk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    ])
    add("EN_XBOW_1", [
        "....kkkkkkkk....",
        "...kssssssssk...",
        "...ksffffffsk...",
        "...ksfkffkfsk...",
        "....kddddddk....",
        "...kggddddggk...",
        "..kggddddddggk..",
        "..kbfddaaabbbk..",
        "....kdawwabnbk..",
        "...kggddddggk...",
        "...kbbbbbbbbk...",
        "...kddddddddk...",
        "...kddk..kddk...",
        "..kbbk....kbbk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 7. ENEMY: BARBARIAN BERSERKER (16x16 x 2) — fur pelt, twin axes ---
    add("EN_BARB_0", [
        "..kk..kkkk..kk..",
        "..kwkkoooookwk..",
        "...kboffffobk...",
        "...kbfkffkfbk...",
        "..kbbboooobbbk..",
        ".kawkbbbbbbkwak.",
        ".kawkbfnnfbkwak.",
        ".kankbfnnfbknak.",
        "..kffbbbbbbffk..",
        "...kbbbbbbbbk...",
        "...kbbryyrbbk...",
        "...kbbbbbbbbk...",
        "....kffkkffk....",
        "....kbbkkbbk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("EN_BARB_1", [
        "..kk..kkkk..kk..",
        "..kwkkoooookwk..",
        "...kboffffobk...",
        "...kbfkffkfbk...",
        "..kbbboooobbbk..",
        "..kawkbbbbkwak..",
        ".kawkbfnnfbkwak.",
        ".kankbfnnfbknak.",
        "..kffbbbbbbffk..",
        "...kbbbbbbbbk...",
        "...kbbryyrbbk...",
        "...kbbbbbbbbk...",
        "...kffk..kffk...",
        "..kbbk....kbbk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 8. ENEMY: ROGUE PYROTECH (16x16 x 2) — brass mask, naphtha tanks ---
    add("EN_PYRO_0", [
        ".....kkkkkk.....",
        "....knnnnnnk....",
        "...knyRnnRynk...",
        "...knnnnnnnnk...",
        "....kddddddk....",
        "..kRokrrrrkRnk..",
        "..kRokrrrrkoRk..",
        "..kddkrRRrkddk..",
        "..kbfkrrrrkfbk..",
        "...krrrrrrrrk...",
        "...kddooooDDk...".replace('D','d'),
        "...kddddddddk...",
        "....kddkkddk....",
        "....kbbkkbbk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("EN_PYRO_1", [
        ".....kkkkkk.....",
        "....knnnnnnk....",
        "...knyRnnRynk...",
        "...knnnnnnnnk...",
        "....kddddddk....",
        "..kRokrrrrkRnk..",
        "..kRokrrrrkoRk..",
        "..kddkrRRrkddk..",
        "..kbfkrrrrkfbk..",
        "...krrrrrrrrk...",
        "...kddooooodk...",
        "...kddddddddk...",
        "...kddk..kddk...",
        "..kbbk....kbbk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 9. ENEMY: IRONCLAD MARAUDER (16x16 x 2) — heavy plate & tower shield ---
    add("EN_IRON_0", [
        "....kkkkkkkk....",
        "...kaaaaaaaak...",
        "...kadkddkdak...",
        "...kaaaaaaaak...",
        "..ksskaaaakssk..",
        ".ksaskasssksssk.",
        ".ksaskadddksssk.",
        ".ksaskassskasak.",
        ".ksaskadddksssk.",
        ".ksaskasssksssk.",
        "..ksskddddkssk..",
        "...kddddddddk...",
        "....kaakkaak....",
        "....kddkkddk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("EN_IRON_1", [
        "....kkkkkkkk....",
        "...kaaaaaaaak...",
        "...kadkddkdak...",
        "...kaaaaaaaak...",
        "..ksskaaaakssk..",
        ".ksaskasssksssk.",
        ".ksaskadddksssk.",
        ".ksaskassskasak.",
        ".ksaskadddksssk.",
        ".ksaskasssksssk.",
        "..ksskddddkssk..",
        "...kddddddddk...",
        "...kaak..kaak...",
        "..kddk....kddk..",
        "..kkk......kkk..",
        "................",
    ])

    # --- 10. BOSS / ELITE: HILL GIANT / GOLIATH (16x24 x 2) — towering bearded giant with iron greatclub ---
    add("EN_GIANT_0", [
        "....kyykyyk.....",
        "...kyyyyyyyk....",
        "...kffffffffk...",
        "...kfkffffkfk...",
        "...kffffffffk...",
        "..kbbnnnnnnbbk..",
        "..kbbnnnnnnbbk..",
        ".kfffbbbbbbfffk.",
        ".kfffksssskfffk.",
        "kffksksddsaskffk",
        "kffksksddsaskffk",
        "kffkskssssaskfbk",
        "kffkkbbbbbbkknbk",
        ".kfkbbddddbbknbk",
        "..kkbbyyyybbknbk",
        "...kbbbbbbbbknbk",
        "...kbbddddbbkabk",
        "...kddddddddkabk",
        "...kfffkkfffkbbk",
        "...kfffkkfffkbbk",
        "...kbbbkkbbbk.k.",
        "...kbbbkkbbbk...",
        "..kdddk..kdddk..",
        "..kkkk....kkkk..",
    ])
    add("EN_GIANT_1", [
        "....kyykyyk.....",
        "...kyyyyyyyk....",
        "...kffffffffk...",
        "...kfkffffkfk...",
        "...kffffffffk...",
        "..kbbnnnnnnbbk..",
        "..kbbnnnnnnbbk..",
        ".kfffbbbbbbfffk.",
        ".kfffksssskfffk.",
        "kffksksddsaskffk",
        "kffksksddsaskffk",
        "kffkskssssaskffk",
        "kffkkbbbbbbkkffk",
        ".kfkbbddddbbkfk.",
        "..kkbbyyyybbkk..",
        "...kbbbbbbbbk...",
        "...kbbddddbbk...",
        "..kddddkkddddk..",
        "..kfffk..kfffk..",
        "..kfffk..kfffk..",
        "..kbbbk..kbbbk..",
        ".kdddk....kdddk.",
        ".kkkk......kkkk.",
        "................",
    ])

    # --- 11. TOWN NPCs & PROPS (16x16 & 12x12 & 8x8) ---
    add("NPC_APOTH", [
        ".....kkkkkk.....",
        "....kggggggk....",
        "...kggffffggk...",
        "...kgfkffkfdk...",
        "...kgfwwwwfgk...",
        "....kggggggk....",
        "...kggGyyGggk...",
        "..kgggnnnnnggk..",
        "..kbfgnGGngfbk..",
        "...kggggggggk...",
        "...kggddddggk...",
        "...kggggggggk...",
        "....kggkkggk....",
        "....kbbkkbbk....",
        "...kddk..kddk...",
        "...kkk....kkk...",
    ])
    add("NPC_SMITH", [
        ".....kkkkkk.....",
        "....kbbbbbbk....",
        "...kbbffffbbk...",
        "...kbfkffkfbk...",
        "...kbfbbbbfbk...",
        "..kffkddddkffk..",
        ".kffkddddddkffk.",
        ".kffkddddddkffk.",
        ".kankbddddbknak.",
        "..kkkbbbbbbkkk..",
        "...kbbddddbbk...",
        "...kbbbbbbbbk...",
        "....kddkkddk....",
        "....kddkkddk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    ])
    add("PROP_CRUCIBLE", [
        "....kkcckk......",
        "...kccwwcck.....",
        "....kcccck..kk..",
        ".....kcck..kGGk.",
        "....kddddk.kGGk.",
        "...kdssssdkkddk.",
        "..kbbbbbbbbbbbbk",
        "..bnnnnnnnnnnnnb",
        "..bnbbkoooobbbnb",
        "..bnbkoyyyokbbnb",
        "..bnbkoRRookbbnb",
        "..bnbbbbbbbbbbnb",
        "..bnnnnnnnnnnnnb",
        "..kbbk....kbbk..",
        "..kbbk....kbbk..",
        "..kkkk....kkkk..",
    ])
    add("PROP_TURRET", [
        "....kkkk....",
        "...knyynk...",
        "..knawwank..",
        ".knaaccaank.",
        "..knnnnnnk..",
        "...kddddk...",
        "..kddyyddk..",
        "..kddddddk..",
        ".kddkddkddk.",
        ".kdk.kk.kdk.",
        "kkk......kkk",
        "............",
    ])
    add("PROP_FIRE_0", [
        ".....kk.....",
        "....kyyk....",
        "...koyyok...",
        "..koRyyRok..",
        "..kRooooRk..",
        ".kRRoRRoRRk.",
        ".kbbRRRRbbk.",
        "kbnbbbbbbnbk",
        "kbbnbbbnnbbk",
        ".kbbbbbbbbk.",
        "..kkkkkkkk..",
        "............",
    ])
    add("PROP_FIRE_1", [
        "......kk....",
        ".....kyyk...",
        "....kooyok..",
        "...koRyyok..",
        "..koRoooRok.",
        ".kRRoRRoRRk.",
        ".kbbRRRRbbk.",
        "kbnbbbbbbnbk",
        "kbbnbbbnnbbk",
        ".kbbbbbbbbk.",
        "..kkkkkkkk..",
        "............",
    ])

    # --- 12. 8x8 PROJECTILES, LOOT, CHESTS, SKILL ICONS & MOUSE CURSOR ---
    add("CHEST_CLOSED", [
        "kbbbbbbk",
        "byyyyyyb",
        "bnnnnnnb",
        "bynyynyb",
        "bnnnnnnb",
        "bnnbbnnb",
        "byyyyyyb",
        "kbbbbbbk",
    ])
    add("CHEST_OPEN", [
        "kbbbbbbk",
        "bkkkkkkb",
        "kbyyyykk",
        "byyyyyyb",
        "bnnnnnnb",
        "bnnnnnnb",
        "byyyyyyb",
        "kbbbbbbk",
    ])
    add("PROJ_FIRE", [
        "..koRk..",
        ".koRyyk.",
        "koRyywRk",
        "koRyywRk",
        "koRyyyok",
        ".koRrok.",
        "..kRkk..",
        "........",
    ])
    add("PROJ_ACID", [
        "..kggk..",
        ".kgGGgk.",
        "kgGwGGgk",
        "kgGGGGgk",
        "kgGggGgk",
        ".kgGGgk.",
        "..kggk..",
        "........",
    ])
    add("PROJ_CRYO", [
        "...kc...",
        "..kcwc..",
        ".kcwwck.",
        "kcwwwwck",
        ".kcwwck.",
        "..kcwc..",
        "...kc...",
        "........",
    ])
    add("PROJ_VOLT", [
        "....kck.",
        "...kcwk.",
        "..kcwck.",
        ".kcwwwck",
        "..kccwk.",
        ".kcwck..",
        ".kck....",
        "........",
    ])
    add("PROJ_BOLT", [
        "........",
        "....ka..",
        "knnnnaak",
        "knnnnwwk",
        "knnnnaak",
        "....ka..",
        "........",
        "........",
    ])
    add("PROJ_AXE", [
        "..kaak..",
        ".kawwak.",
        ".kawnnk.",
        "..knnk..",
        "..knk...",
        ".knk....",
        ".kk.....",
        "........",
    ])
    add("FX_EXPLODE_0", [
        ".k.ky.k.",
        "koyyyrok",
        ".oRwwRo.",
        "kywwwwyk",
        "kywwwwyk",
        ".oRwwRo.",
        "koRyyrok",
        ".k.ko.k.",
    ])
    add("FX_EXPLODE_1", [
        "ko.kk.ok",
        "oRk..kRo",
        ".k.yy.k.",
        "k.ywwy.k",
        "k.ywwy.k",
        ".k.yy.k.",
        "oRk..kRo",
        "ko.kk.ok",
    ])
    add("LOOT_GOLD", [
        "........",
        "..kyyk..",
        ".kywwyk.",
        "kyykyyyk",
        "kywyywyk",
        "kyyyyyyk",
        ".kkkkkk.",
        "........",
    ])
    add("LOOT_SALVE", [
        "...kk...",
        "..knnk..",
        "...kk...",
        "..kRRk..",
        ".kRwwRk.",
        ".kRRRRk.",
        ".krrrrk.",
        "..kkkk..",
    ])
    add("LOOT_REAGENT", [
        "...kk...",
        "..knnk..",
        "...kk...",
        "..kcck..",
        ".kcwwck.",
        ".kcccck.",
        ".kddddk.",
        "..kkkk..",
    ])
    add("LOOT_GEAR", [
        ".....kak",
        "....kawk",
        "...kawk.",
        "..kawk..",
        ".kyyk...",
        ".knk....",
        "knk.....",
        "kk......",
    ])
    add("LOOT_CHEM", [
        "..kGGk..",
        ".kGwwGk.",
        ".kGyyGk.",
        "kGGyyGGk",
        "kGyyyyGk",
        ".kGGGGk.",
        "..kkkk..",
        "........",
    ])
    add("CURSOR_GAUNTLET", [
        "kw......",
        "kww.....",
        "kwaw....",
        "kwaaw...",
        "kwaaaw..",
        "kwakww..",
        "k..ksk..",
        "....kk..",
    ])

    # Pack into contiguous atlas and record offsets
    blob = bytearray()
    meta = {}
    for name, (w, h, data) in sprites.items():
        off = len(blob)
        blob.extend(data)
        meta[name] = (off, w, h, w // 2)
    return bytes(blob), meta

# ==================== 4x6 1bpp Crisp Pixel Font (ASCII 32..95) ====================
def make_font_4x6():
    # Each glyph is 6 rows of 4-bit MSB-first patterns (stored in upper nibble of each byte)
    raw = {
        ' ': [0x0,0x0,0x0,0x0,0x0,0x0],
        '!': [0x4,0x4,0x4,0x4,0x0,0x4],
        '"': [0xA,0xA,0x0,0x0,0x0,0x0],
        '#': [0xA,0xF,0xA,0xF,0xA,0x0],
        '$': [0x4,0xE,0xC,0x6,0xE,0x4],
        '%': [0xA,0x2,0x4,0x8,0xA,0x0],
        '&': [0x4,0xA,0x4,0xA,0x5,0x0],
        '\'':[0x4,0x4,0x0,0x0,0x0,0x0],
        '(': [0x2,0x4,0x4,0x4,0x2,0x0],
        ')': [0x8,0x4,0x4,0x4,0x8,0x0],
        '*': [0x0,0xA,0x4,0xA,0x0,0x0],
        '+': [0x0,0x4,0xE,0x4,0x0,0x0],
        ',': [0x0,0x0,0x0,0x0,0x4,0x8],
        '-': [0x0,0x0,0xE,0x0,0x0,0x0],
        '.': [0x0,0x0,0x0,0x0,0x4,0x0],
        '/': [0x2,0x2,0x4,0x8,0x8,0x0],
        '0': [0x6,0xA,0xA,0xA,0xC,0x0],
        '1': [0x4,0xC,0x4,0x4,0xE,0x0],
        '2': [0xE,0x2,0xE,0x8,0xE,0x0],
        '3': [0xE,0x2,0x6,0x2,0xE,0x0],
        '4': [0xA,0xA,0xE,0x2,0x2,0x0],
        '5': [0xE,0x8,0xE,0x2,0xE,0x0],
        '6': [0xE,0x8,0xE,0xA,0xE,0x0],
        '7': [0xE,0x2,0x4,0x4,0x4,0x0],
        '8': [0xE,0xA,0xE,0xA,0xE,0x0],
        '9': [0xE,0xA,0xE,0x2,0xE,0x0],
        ':': [0x0,0x4,0x0,0x4,0x0,0x0],
        ';': [0x0,0x4,0x0,0x4,0x8,0x0],
        '<': [0x2,0x4,0x8,0x4,0x2,0x0],
        '=': [0x0,0xE,0x0,0xE,0x0,0x0],
        '>': [0x8,0x4,0x2,0x4,0x8,0x0],
        '?': [0xE,0x2,0x6,0x0,0x4,0x0],
        '@': [0x6,0xA,0xE,0x8,0x6,0x0],
        'A': [0x4,0xA,0xE,0xA,0xA,0x0],
        'B': [0xC,0xA,0xC,0xA,0xC,0x0],
        'C': [0x6,0x8,0x8,0x8,0x6,0x0],
        'D': [0xC,0xA,0xA,0xA,0xC,0x0],
        'E': [0xE,0x8,0xC,0x8,0xE,0x0],
        'F': [0xE,0x8,0xC,0x8,0x8,0x0],
        'G': [0x6,0x8,0xA,0xA,0x6,0x0],
        'H': [0xA,0xA,0xE,0xA,0xA,0x0],
        'I': [0xE,0x4,0x4,0x4,0xE,0x0],
        'J': [0x2,0x2,0x2,0xA,0x4,0x0],
        'K': [0xA,0xA,0xC,0xA,0xA,0x0],
        'L': [0x8,0x8,0x8,0x8,0xE,0x0],
        'M': [0xA,0xE,0xE,0xA,0xA,0x0],
        'N': [0xC,0xA,0xA,0xA,0xA,0x0],
        'O': [0x4,0xA,0xA,0xA,0x4,0x0],
        'P': [0xC,0xA,0xC,0x8,0x8,0x0],
        'Q': [0x4,0xA,0xA,0xE,0x6,0x0],
        'R': [0xC,0xA,0xC,0xA,0xA,0x0],
        'S': [0x6,0x8,0x4,0x2,0xC,0x0],
        'T': [0xE,0x4,0x4,0x4,0x4,0x0],
        'U': [0xA,0xA,0xA,0xA,0xE,0x0],
        'V': [0xA,0xA,0xA,0xA,0x4,0x0],
        'W': [0xA,0xA,0xE,0xE,0xA,0x0],
        'X': [0xA,0xA,0x4,0xA,0xA,0x0],
        'Y': [0xA,0xA,0x4,0x4,0x4,0x0],
        'Z': [0xE,0x2,0x4,0x8,0xE,0x0],
        '[': [0xC,0x8,0x8,0x8,0xC,0x0],
        '\\':[0x8,0x8,0x4,0x2,0x2,0x0],
        ']': [0x6,0x2,0x2,0x2,0x6,0x0],
        '^': [0x4,0xA,0x0,0x0,0x0,0x0],
        '_': [0x0,0x0,0x0,0x0,0xE,0x0],
    }
    out = bytearray()
    for code in range(32, 96):
        ch = chr(code)
        rows = raw.get(ch, [0,0,0,0,0,0])
        for r in rows:
            out.append((r & 0x0F) << 4)
    assert len(out) == 64 * 6
    return bytes(out)

# ==================== Dark Medieval UZM1 Soundtrack (16 Patterns, 4 Multi-Section Songs) ====================
def encode_zero_rle(data: bytes) -> bytes:
    """Compact zero-run RLE: 0x00 followed by count (1..255) = N zero bytes; non-zero bytes literal."""
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        if data[i] == 0:
            run = 1
            while i + run < n and data[i + run] == 0 and run < 255:
                run += 1
            out.append(0)
            out.append(run)
            i += run
        else:
            out.append(data[i])
            i += 1
    return bytes(out)

def make_uzm1_music():
    """
    Original CC0 Dark Medieval UZM1 ProTracker Soundtrack (4 full multi-section songs, 16 patterns):
      Song 0: 'Ironhearth Camp'  (Tristram-inspired D-minor acoustic lute, harp & cello, 4 pats / 6 orders)
      Song 1: 'Outlaw Trail'     (Highland wilderness march + misty breakdown in A minor, 4 pats / 6 orders)
      Song 2: 'Foundry Depths'   (Clockwork clavichord & iron forge anvil groove in C minor, 4 pats / 6 orders)
      Song 3: 'Giant's Crucible' (Epic boss / 8P PvP duel battle anthem in E minor, 4 pats / 6 orders)
    """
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

    # Sample 0 (Inst 1): Warm Acoustic Lute (32-sample rich harmonic loop, shaped by 0xA decay!)
    blob_lute = bytes(
        int(round(max(-127, min(127,
            78.0 * math.sin(2.0 * math.pi * i / 32.0) +
            34.0 * math.sin(4.0 * math.pi * i / 32.0) +
            14.0 * math.sin(6.0 * math.pi * i / 32.0))))) & 0xFF
        for i in range(32)
    )

    # Sample 1 (Inst 2): Warm Bowed Dark Cello (64-sample mellow low-pass harmonic loop)
    blob_cello = bytes(
        int(round(max(-127, min(127,
            66.0 * math.sin(2.0 * math.pi * i / 64.0) +
            28.0 * math.sin(4.0 * math.pi * i / 64.0) +
            12.0 * math.sin(6.0 * math.pi * i / 64.0))))) & 0xFF
        for i in range(64)
    )

    # Sample 2 (Inst 3): Deep Woody Contrabass (64-sample warm loop, shaped by 0xA decay!)
    blob_bass = bytes(
        int(round(max(-127, min(127,
            106.0 * math.sin(2.0 * math.pi * i / 64.0) +
            22.0 * math.sin(4.0 * math.pi * i / 64.0) +
            10.0 * math.sin(6.0 * math.pi * i / 64.0))))) & 0xFF
        for i in range(64)
    )

    # Sample 3 (Inst 4): Heavy War-Drum / Timpani (280 samples one-shot)
    blob_drum = bytearray()
    ph = 0.0
    for i in range(280):
        env = math.exp(-i / 70.0)
        freq = 0.030 + 0.18 * math.exp(-i / 32.0)
        ph += freq * 2.0 * math.pi
        v = int(round(math.sin(ph) * 118.0 * env))
        blob_drum.append(max(-127, min(127, v)) & 0xFF)
    blob_drum = bytes(blob_drum)

    # Sample 4 (Inst 5): Metallic Anvil / Snare Clang (200 samples one-shot)
    blob_anvil = bytearray()
    lfsr = 0xBEEF
    for i in range(200):
        bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        env = math.exp(-i / 48.0)
        ring = (math.sin(i * 0.71) + 0.55 * math.sin(i * 1.19)) * 42.0 * env
        noise = (52.0 if (lfsr & 1) else -52.0) * math.exp(-i / 22.0)
        blob_anvil.append(int(round(max(-127, min(127, ring + noise)))) & 0xFF)
    blob_anvil = bytes(blob_anvil)

    # Sample 5 (Inst 6): Shimmering Baroque Harp / Clavichord (32-sample bright loop, shaped by 0xA decay!)
    blob_harp = bytes(
        int(round(max(-127, min(127,
            56.0 * math.sin(2.0 * math.pi * i / 32.0) +
            38.0 * math.sin(4.0 * math.pi * i / 32.0) +
            22.0 * math.sin(6.0 * math.pi * i / 32.0) +
            12.0 * math.sin(10.0 * math.pi * i / 32.0))))) & 0xFF
        for i in range(32)
    )

    blobs = [blob_lute, blob_cello, blob_bass, blob_drum, blob_anvil, blob_harp]

    def encode_cell(note_str=None, inst=0, eff=0, prm=0):
        per = PT_NOTES[note_str] if note_str else 0
        b0 = (inst & 0xF0) | ((per >> 8) & 0x0F)
        b1 = per & 0xFF
        b2 = ((inst & 0x0F) << 4) | (eff & 0x0F)
        b3 = prm & 0xFF
        return bytes((b0, b1, b2, b3))

    def build_pattern(ch_events):
        pat = bytearray()
        for r in range(64):
            for c in range(4):
                ev = ch_events[c].get(r)
                if ev:
                    n, inst, eff, prm = ev
                    # Give plucked Lute (1), Contrabass (3), and Harp (6) a warm natural 0xA acoustic decay!
                    if eff == 0 and prm == 0 and inst in (1, 3, 6):
                        eff, prm = 0xA, (0x04 if inst == 6 else (0x03 if inst == 1 else 0x02))
                    pat.extend(encode_cell(n, inst, eff, prm))
                else:
                    pat.extend(b"\x00\x00\x00\x00")
        assert len(pat) == 1024
        return bytes(pat)

    def seq_notes(pairs, inst, step=2, start=0, eff=0, prm=0):
        d = {}
        r = start
        for n in pairs:
            if n is not None:
                d[r] = (n, inst, eff, prm)
            r += step
        return d

    # =========================================================================
    # SONG 0: IRONHEARTH CAMP (D minor, Speed 7, 4 unique patterns, 6 orders)
    # =========================================================================
    # Pat 0 (A - Hearth Lute): Haunting Tristram-inspired fingerpicked lute
    s0_p0_c0 = seq_notes([
        "D-2","A-2","F-2","D-3","A-2","F-2","E-2","A-2",
        "A#1","F-2","D-2","A#2","F-2","D-2","C-2","G-2",
        "G-1","D-2","A#2","D-3","A#2","G-2","F-2","D-2",
        "A-1","E-2","C#3","A-2","G-2","E-2","C#2","E-2",
    ], inst=1, step=2)
    s0_p0_c0[0] = ("D-2", 1, 0xF, 0x07)
    s0_p0_c1 = {0:("D-2",2,0xC,22), 16:("A#1",2,0xC,20), 32:("G-1",2,0xC,22), 48:("A-1",2,0xC,22)}
    s0_p0_c2 = {0:("D-1",3,0,0), 12:("A-1",3,0,0), 16:("A#1",3,0,0), 28:("C-2",3,0,0),
                32:("G-1",3,0,0), 44:("A-1",3,0,0), 48:("A-1",3,0,0), 60:("E-1",3,0,0)}
    s0_p0_c3 = {0:("C-2",4,0xC,24), 24:("C-2",4,0xC,16), 32:("C-2",4,0xC,24), 56:("E-2",5,0xC,12)}

    # Pat 1 (B - Campfire Lament): Singing Baroque Harp melody over shifting Dm->C->Bb->A
    s0_p1_c0 = {
        0:("F-3",6,0,0), 6:("E-3",6,0,0), 8:("D-3",6,0,0), 12:("A-2",6,0,0),
        16:("E-3",6,0,0), 22:("D-3",6,0,0), 24:("C-3",6,0,0), 28:("G-2",6,0,0),
        32:("D-3",6,0,0), 36:("C-3",6,0,0), 40:("A#2",6,0,0), 44:("A-2",6,0,0),
        48:("A-2",6,0,0), 52:("G-2",6,0,0), 56:("E-2",6,0,0), 60:("C#3",6,0,0),
    }
    s0_p1_c1 = seq_notes([
        "D-2","A-2","F-2","A-2","C-2","G-2","E-2","G-2",
        "A#1","F-2","D-2","F-2","A-1","E-2","C#2","E-2",
    ], inst=1, step=4)
    s0_p1_c2 = {0:("D-1",3,0,0), 8:("A-1",3,0,0), 16:("C-2",3,0,0), 24:("G-1",3,0,0),
                32:("A#1",3,0,0), 40:("F-1",3,0,0), 48:("A-1",3,0,0), 56:("E-1",3,0,0)}
    s0_p1_c3 = {0:("C-2",4,0xC,26), 16:("C-2",4,0xC,20), 32:("C-2",4,0xC,26), 48:("C-2",4,0xC,22), 60:("E-2",5,0xC,14)}

    # Pat 2 (A' - Alchemist's Study): Embellished arpeggio + harp harmonic chimes
    s0_p2_c0 = seq_notes([
        "D-2","F-2","A-2","E-3","D-3","A-2","F-2","E-2",
        "F-2","A-2","C-3","F-3","C-3","A-2","G-2","F-2",
        "G-2","A#2","D-3","F-3","D-3","A#2","A-2","G-2",
        "A-2","D-3","C#3","A-2","G-2","E-2","F-2","E-2",
    ], inst=1, step=2)
    s0_p2_c1 = {4:("A-3",6,0xC,32), 12:("F-3",6,0xC,28), 20:("C-3",6,0xC,32), 28:("A-2",6,0xC,28),
                36:("D-3",6,0xC,32), 44:("A#2",6,0xC,28), 52:("E-3",6,0xC,34), 60:("C#3",6,0xC,28)}
    s0_p2_c2 = {0:("D-1",3,0,0), 16:("F-1",3,0,0), 32:("G-1",3,0,0), 48:("A-1",3,0,0), 56:("A-1",3,0,0)}
    s0_p2_c3 = {0:("C-2",4,0xC,24), 14:("C-2",4,0xC,16), 32:("C-2",4,0xC,24), 46:("E-2",5,0xC,14), 56:("C-2",4,0xC,20)}

    # Pat 3 (C - Dusk Bridge): Warm relative-major modulation (F -> C -> Dm -> Bb -> Gm -> A7)
    s0_p3_c0 = {
        0:("A-2",6,0,0), 4:("C-3",6,0,0), 8:("F-3",6,0,0), 12:("E-3",6,0,0),
        16:("G-2",6,0,0), 20:("C-3",6,0,0), 24:("E-3",6,0,0), 28:("D-3",6,0,0),
        32:("A-2",6,0,0), 36:("D-3",6,0,0), 40:("F-3",6,0,0), 44:("D-3",6,0,0),
        48:("E-3",6,0,0), 52:("C#3",6,0,0), 56:("A-2",6,0,0), 60:("G-2",6,0,0),
    }
    s0_p3_c1 = {0:("F-2",2,0xC,24), 16:("C-2",2,0xC,24), 32:("D-2",2,0xC,24), 40:("A#1",2,0xC,24), 48:("A-1",2,0xC,26)}
    s0_p3_c2 = {0:("F-1",3,0,0), 8:("C-2",3,0,0), 16:("C-2",3,0,0), 24:("G-1",3,0,0),
                32:("D-1",3,0,0), 40:("A#1",3,0,0), 48:("A-1",3,0,0), 56:("E-1",3,0,0), 60:("A-1",3,0,0)}
    s0_p3_c3 = {0:("C-2",4,0xC,26), 16:("C-2",4,0xC,22), 32:("C-2",4,0xC,26), 48:("C-2",4,0xC,26),
                54:("C-2",4,0xC,18), 60:("E-2",5,0xC,16)}

    # =========================================================================
    # SONG 1: OUTLAW TRAIL (A minor, Speed 6, 4 unique patterns, 6 orders)
    # =========================================================================
    # Pat 4 (A - Scout's March)
    s1_p0_c0 = {
        0:("A-2",1,0xF,0x06), 4:("C-3",1,0,0), 6:("E-3",1,0,0), 10:("D-3",1,0,0), 12:("C-3",1,0,0), 14:("B-2",1,0,0),
        16:("A-2",1,0,0), 20:("G-2",1,0,0), 24:("E-2",1,0,0), 28:("G-2",1,0,0),
        32:("F-2",1,0,0), 36:("A-2",1,0,0), 38:("C-3",1,0,0), 42:("B-2",1,0,0), 44:("A-2",1,0,0),
        48:("E-2",1,0,0), 52:("G#2",1,0,0), 56:("B-2",1,0,0), 60:("E-3",1,0,0),
    }
    s1_p0_c1 = {0:("A-1",2,0xC,22), 16:("G-1",2,0xC,22), 32:("F-1",2,0xC,22), 48:("E-1",2,0xC,24)}
    s1_p0_c2 = seq_notes(["A-1","A-1","E-2","A-1","G-1","G-1","D-2","G-1",
                          "F-1","F-1","C-2","F-1","E-1","E-1","B-1","G#1"], inst=3, step=4)
    s1_p0_c3 = {r: ("C-2",4,0,0) if (r&7) in (0,6) else ("E-2",5,0xC,28)
                for r in range(64) if (r&7) in (0,4,6)}

    # Pat 5 (B - Ambush Ridge): Bright harp heroic counter-melody
    s1_p1_c0 = {
        0:("E-3",6,0,0), 4:("D-3",6,0,0), 6:("C-3",6,0,0), 10:("B-2",6,0,0), 12:("A-2",6,0,0),
        16:("G-3",6,0,0), 20:("F-3",6,0,0), 24:("E-3",6,0,0), 28:("D-3",6,0,0),
        32:("C-3",6,0,0), 36:("D-3",6,0,0), 40:("E-3",6,0,0), 44:("C-3",6,0,0),
        48:("B-2",6,0,0), 52:("G#2",6,0,0), 56:("B-2",6,0,0), 60:("D-3",6,0,0),
    }
    s1_p1_c1 = seq_notes([
        "A-2","E-2","C-2","E-2","G-2","D-2","B-1","D-2",
        "F-2","C-2","A-1","C-2","E-2","B-1","G#1","B-1",
    ], inst=1, step=4)
    s1_p1_c2 = seq_notes(["A-1","E-2","A-1","C-2","G-1","D-2","G-1","B-1",
                          "F-1","C-2","F-1","A-1","E-1","B-1","E-2","G#1"], inst=3, step=4)
    s1_p1_c3 = {r: ("C-2",4,0,0) if (r&7) in (0,3,6) else ("E-2",5,0xC,30)
                for r in range(64) if (r&7) in (0,3,4,6)}

    # Pat 6 (C - Misty Hollow): Atmospheric breakdown (sparse drums, solo cello + harp call-response)
    s1_p2_c0 = {
        0:("D-2",2,0xC,32), 8:("F-2",2,0xC,32), 12:("E-2",2,0xC,30),
        16:("C-2",2,0xC,32), 24:("A-1",2,0xC,30),
        32:("F-2",2,0xC,32), 40:("E-2",2,0xC,30), 44:("D-2",2,0xC,30),
        48:("E-2",2,0xC,34), 56:("G#2",2,0xC,32),
    }
    s1_p2_c1 = {
        4:("A-2",6,0xC,30), 6:("D-3",6,0xC,30), 14:("F-3",6,0xC,26),
        20:("E-2",6,0xC,30), 22:("A-2",6,0xC,30), 30:("C-3",6,0xC,26),
        36:("C-3",6,0xC,30), 38:("A-2",6,0xC,30), 46:("F-2",6,0xC,26),
        52:("B-2",6,0xC,32), 54:("E-3",6,0xC,32), 60:("B-2",6,0xC,28),
    }
    s1_p2_c2 = {0:("D-1",3,0,0), 16:("A-1",3,0,0), 32:("F-1",3,0,0), 48:("E-1",3,0,0)}
    s1_p2_c3 = {0:("C-2",4,0xC,28), 16:("C-2",4,0xC,24), 32:("C-2",4,0xC,28), 48:("C-2",4,0xC,30),
                56:("C-2",4,0xC,28), 60:("E-2",5,0xC,32), 62:("E-2",5,0xC,38)}

    # Pat 7 (D - Borderland Charge): Climactic full-ensemble surge
    s1_p3_c0 = seq_notes([
        "A-2","C-3","E-3","A-3","G-3","E-3","C-3","E-3",
        "G-2","B-2","D-3","G-3","F-3","D-3","B-2","D-3",
        "F-2","A-2","C-3","F-3","E-3","C-3","A-2","C-3",
        "E-2","G#2","B-2","E-3","D-3","B-2","G#2","E-2",
    ], inst=6, step=2)
    s1_p3_c1 = {0:("A-2",1,0,0), 8:("C-3",1,0,0), 16:("G-2",1,0,0), 24:("B-2",1,0,0),
                32:("F-2",1,0,0), 40:("A-2",1,0,0), 48:("E-2",1,0,0), 56:("G#2",1,0,0)}
    s1_p3_c2 = seq_notes(["A-1","E-2","A-1","E-2","G-1","D-2","G-1","D-2",
                          "F-1","C-2","F-1","C-2","E-1","B-1","E-2","B-1"], inst=3, step=4)
    s1_p3_c3 = {r: ("C-2",4,0,0) if (r&3)==0 else ("E-2",5,0xC,34)
                for r in range(64) if (r&3)==0 or (r&7)==4 or r in (58,60,62)}

    # =========================================================================
    # SONG 2: FOUNDRY DEPTHS (C minor, Speed 6, 4 unique patterns, 6 orders)
    # =========================================================================
    # Pat 8 (A - Bellows & Steam)
    s2_p0_c0 = {
        0:("C-2",2,0xF,0x06), 4:("D#2",2,0,0), 8:("G-2",2,0,0), 12:("F#2",2,0,0),
        16:("F-2",2,0,0), 20:("D#2",2,0,0), 24:("D-2",2,0,0), 28:("G-1",2,0,0),
        32:("C-2",1,0,0), 36:("D#2",1,0,0), 40:("F-2",1,0,0), 44:("G-2",1,0,0),
        48:("G#2",2,0,0), 52:("G-2",2,0,0), 56:("D-2",2,0,0), 60:("B-1",2,0,0),
    }
    s2_p0_c1 = {0:("C-2",6,0xC,26), 8:("G-2",6,0xC,26), 16:("F-2",6,0xC,26), 24:("G-2",6,0xC,26),
                32:("G#2",6,0xC,26), 40:("D#2",6,0xC,26), 48:("G-2",6,0xC,28), 56:("F-2",6,0xC,26)}
    s2_p0_c2 = seq_notes(["C-1","C-2","C-1","D#1","F-1","F-2","D-1","G-1",
                          "G#1","G#1","D#2","G#1","G-1","D-2","G-1","B-1"], inst=3, step=4)
    s2_p0_c3 = {r: ("C-2",4,0,0) if (r&7) in (0,2) else ("C-3",5,0,0)
                for r in range(64) if (r&7) in (0,2,4)}

    # Pat 9 (B - Voltaic Clockwork): Crisp 16th-note clavichord/harp gears
    s2_p1_c0 = seq_notes([
        "C-3","G-2","D#3","G-2","C-3","G-2","D-3","G-2",
        "G#2","D#2","C-3","D#2","G#2","D#2","A#2","D#2",
        "F-2","C-2","G#2","C-2","F-2","C-2","G-2","C-2",
        "G-2","D-2","B-2","D-2","G-2","F-2","D#2","D-2",
    ], inst=6, step=2)
    s2_p1_c1 = {0:("C-2",2,0xC,24), 16:("G#1",2,0xC,24), 32:("F-1",2,0xC,24), 48:("G-1",2,0xC,26)}
    s2_p1_c2 = seq_notes(["C-1","G-1","C-2","G-1","G#1","D#2","G#1","D#1",
                          "F-1","C-2","F-1","G-1","G-1","D-2","G-1","B-1"], inst=3, step=4)
    s2_p1_c3 = {r: ("C-2",4,0,0) if (r&7)==0 else (("C-3",5,0xC,32) if (r&7)==4 else ("E-2",5,0xC,16))
                for r in range(64) if (r&3)==0 or (r&7)==6}

    # Pat 10 (C - Molten Crucible): Dark Phrygian tension (Cm -> Db -> Cm -> G)
    s2_p2_c0 = {
        0:("C-2",2,0xC,32), 8:("C#2",2,0xC,32), 14:("C-2",2,0xC,30),
        16:("G-2",2,0xC,34), 24:("G#2",2,0xC,32), 28:("G-2",2,0xC,30),
        32:("F-2",2,0xC,32), 38:("D#2",2,0xC,30), 42:("C#2",2,0xC,32),
        48:("C-2",2,0xC,30), 54:("B-1",2,0xC,32), 58:("G-1",2,0xC,34),
    }
    s2_p2_c1 = {4:("G-2",1,0,0), 12:("G#2",1,0,0), 20:("D#3",1,0,0), 28:("D-3",1,0,0),
                36:("C-3",1,0,0), 44:("G#2",1,0,0), 52:("G-2",1,0,0), 60:("B-2",1,0,0)}
    s2_p2_c2 = {0:("C-1",3,0,0), 8:("C#1",3,0,0), 16:("C-1",3,0,0), 24:("G-1",3,0,0),
                32:("F-1",3,0,0), 40:("C#1",3,0,0), 48:("G-1",3,0,0), 56:("G-1",3,0,0)}
    s2_p2_c3 = {0:("C-2",4,0,0), 16:("C-2",4,0,0), 28:("C-2",4,0xC,26), 32:("C-2",4,0,0),
                48:("C-2",4,0,0), 52:("C-2",4,0xC,28), 56:("C-3",5,0,0), 60:("C-3",5,0,0)}

    # Pat 11 (D - Hammerfall): Polyrhythmic forge climax
    s2_p3_c0 = {
        0:("C-3",6,0,0), 4:("D#3",6,0,0), 6:("G-3",6,0,0), 10:("F-3",6,0,0), 12:("D#3",6,0,0),
        16:("G#2",6,0,0), 20:("C-3",6,0,0), 24:("D#3",6,0,0), 28:("C-3",6,0,0),
        32:("F-2",6,0,0), 36:("G#2",6,0,0), 40:("C-3",6,0,0), 44:("D-3",6,0,0),
        48:("D#3",6,0,0), 52:("D-3",6,0,0), 56:("B-2",6,0,0), 60:("G-2",6,0,0),
    }
    s2_p3_c1 = seq_notes(["C-2","G-2","D#2","G-2","G#1","D#2","C-2","D#2",
                          "F-1","C-2","G#1","C-2","G-1","D-2","B-1","G-1"], inst=1, step=4)
    s2_p3_c2 = seq_notes(["C-1","C-2","G-1","C-1","G#1","G#1","D#2","G#1",
                          "F-1","F-2","C-2","F-1","G-1","G-2","D-2","G-1"], inst=3, step=4)
    s2_p3_c3 = {r: ("C-2",4,0,0) if (r&7) in (0,3) else ("C-3",5,0,0)
                for r in range(64) if (r&7) in (0,3,4,6)}

    # =========================================================================
    # SONG 3: GIANT'S CRUCIBLE (E minor, Speed 5, 4 unique patterns, 6 orders)
    # =========================================================================
    # Pat 12 (A - Ironhorn Call)
    s3_p0_c0 = {
        0:("E-2",6,0xF,0x05), 2:("G-2",6,0,0), 4:("B-2",6,0,0), 6:("E-3",6,0,0),
        8:("D#3",6,0,0), 10:("B-2",6,0,0), 12:("A-2",6,0,0), 14:("G-2",6,0,0),
        16:("E-2",6,0,0), 18:("G-2",6,0,0), 20:("B-2",6,0,0), 22:("E-3",6,0,0),
        24:("F#3",6,0,0), 26:("G-3",6,0,0), 28:("F#3",6,0,0), 30:("E-3",6,0,0),
        32:("C-3",6,0,0), 36:("B-2",6,0,0), 40:("A-2",6,0,0), 44:("G-2",6,0,0),
        48:("F#2",6,0,0), 50:("A-2",6,0,0), 52:("B-2",6,0,0), 54:("D#3",6,0,0),
        56:("E-3",6,0,0), 60:("B-2",6,0,0),
    }
    s3_p0_c1 = {0:("E-2",2,0xC,24), 16:("E-2",2,0xC,24), 32:("C-2",2,0xC,24), 48:("B-1",2,0xC,26)}
    s3_p0_c2 = seq_notes([
        "E-1","E-1","B-1","E-1","E-1","G-1","A-1","B-1",
        "E-1","E-1","B-1","E-1","D-2","C-2","B-1","A-1",
        "C-1","C-1","G-1","C-1","A-1","A-1","E-2","A-1",
        "B-1","B-1","F#2","B-1","B-1","F#2","D#2","B-1",
    ], inst=3, step=2)
    s3_p0_c3 = {r: ("C-2",4,0,0) if (r&3)==0 else ("E-2",5,0,0)
                for r in range(64) if (r&3)==0 or (r&7)==4 or r in (30,62)}

    # Pat 13 (B - Clash of Steel): Soaring high-register battle duel theme
    s3_p1_c0 = {
        0:("G-3",6,0,0), 4:("F#3",6,0,0), 8:("E-3",6,0,0), 12:("B-2",6,0,0),
        16:("A-3",6,0,0), 20:("G-3",6,0,0), 24:("F#3",6,0,0), 28:("D#3",6,0,0),
        32:("E-3",6,0,0), 36:("D-3",6,0,0), 40:("C-3",6,0,0), 44:("B-2",6,0,0),
        48:("A-2",6,0,0), 52:("B-2",6,0,0), 56:("D#3",6,0,0), 60:("F#3",6,0,0),
    }
    s3_p1_c1 = seq_notes(["E-2","B-2","G-2","B-2","D-2","A-2","F#2","A-2",
                          "C-2","G-2","E-2","G-2","B-1","F#2","D#2","F#2"], inst=1, step=4)
    s3_p1_c2 = seq_notes(["E-1","B-1","E-2","B-1","D-1","A-1","D-2","A-1",
                          "C-1","G-1","C-2","G-1","B-1","F#2","B-1","D#2"], inst=3, step=4)
    s3_p1_c3 = {r: ("C-2",4,0,0) if (r&7) in (0,2,6) else ("C-3",5,0,0)
                for r in range(64) if (r&7) in (0,2,4,6)}

    # Pat 14 (C - Goliath's Stomp): Heavy half-time breakdown with chromatic tension
    s3_p2_c0 = {
        0:("E-2",2,0xC,34), 8:("F-2",2,0xC,34), 16:("E-2",2,0xC,34), 24:("D#2",2,0xC,34),
        32:("E-2",2,0xC,34), 40:("G-2",2,0xC,34), 48:("F#2",2,0xC,34), 56:("D#2",2,0xC,34),
    }
    s3_p2_c1 = {4:("B-2",1,0,0), 6:("E-3",1,0,0), 12:("C-3",1,0,0), 14:("F-3",1,0,0),
                20:("B-2",1,0,0), 22:("E-3",1,0,0), 28:("A-2",1,0,0), 30:("D#3",1,0,0),
                36:("G-2",1,0,0), 44:("B-2",1,0,0), 52:("A-2",1,0,0), 60:("B-2",1,0,0)}
    s3_p2_c2 = {0:("E-1",3,0,0), 8:("F-1",3,0,0), 16:("E-1",3,0,0), 24:("B-1",3,0,0),
                32:("E-1",3,0,0), 40:("C-1",3,0,0), 48:("B-1",3,0,0), 56:("B-1",3,0,0)}
    s3_p2_c3 = {0:("C-2",4,0,0), 8:("C-3",5,0,0), 16:("C-2",4,0,0), 24:("C-3",5,0,0),
                32:("C-2",4,0,0), 40:("C-3",5,0,0), 48:("C-2",4,0,0), 52:("C-2",4,0,0),
                56:("C-3",5,0,0), 58:("C-2",4,0,0), 60:("C-3",5,0,0), 62:("C-3",5,0,0)}

    # Pat 15 (D - Final Reckoning): Blistering modulation back to Pat 12
    s3_p3_c0 = seq_notes([
        "C-3","E-3","G-3","E-3","D-3","F#3","A-3","F#3",
        "E-3","G-3","B-3" if "B-3" in PT_NOTES else "B-2","G-3","A-2","C-3","E-3","C-3",
        "B-2","D#3","F#3","B-2","C-3","E-3","G-3","E-3",
        "B-2","F#3","D#3","B-2","A-2","G-2","F#2","D#2",
    ], inst=6, step=2)
    s3_p3_c1 = {0:("C-2",2,0xC,26), 16:("D-2",2,0xC,26), 32:("E-2",2,0xC,26), 40:("A-1",2,0xC,26), 48:("B-1",2,0xC,28)}
    s3_p3_c2 = seq_notes(["C-1","G-1","C-2","G-1","D-1","A-1","D-2","A-1",
                          "E-1","B-1","A-1","E-2","B-1","F#2","B-1","D#2"], inst=3, step=4)
    s3_p3_c3 = {r: ("C-2",4,0,0) if (r&3)==0 else ("E-2",5,0,0)
                for r in range(64) if (r&3)==0 or (r&7)==4 or r >= 58}

    patterns = [
        build_pattern([s0_p0_c0, s0_p0_c1, s0_p0_c2, s0_p0_c3]),
        build_pattern([s0_p1_c0, s0_p1_c1, s0_p1_c2, s0_p1_c3]),
        build_pattern([s0_p2_c0, s0_p2_c1, s0_p2_c2, s0_p2_c3]),
        build_pattern([s0_p3_c0, s0_p3_c1, s0_p3_c2, s0_p3_c3]),
        build_pattern([s1_p0_c0, s1_p0_c1, s1_p0_c2, s1_p0_c3]),
        build_pattern([s1_p1_c0, s1_p1_c1, s1_p1_c2, s1_p1_c3]),
        build_pattern([s1_p2_c0, s1_p2_c1, s1_p2_c2, s1_p2_c3]),
        build_pattern([s1_p3_c0, s1_p3_c1, s1_p3_c2, s1_p3_c3]),
        build_pattern([s2_p0_c0, s2_p0_c1, s2_p0_c2, s2_p0_c3]),
        build_pattern([s2_p1_c0, s2_p1_c1, s2_p1_c2, s2_p1_c3]),
        build_pattern([s2_p2_c0, s2_p2_c1, s2_p2_c2, s2_p2_c3]),
        build_pattern([s2_p3_c0, s2_p3_c1, s2_p3_c2, s2_p3_c3]),
        build_pattern([s3_p0_c0, s3_p0_c1, s3_p0_c2, s3_p0_c3]),
        build_pattern([s3_p1_c0, s3_p1_c1, s3_p1_c2, s3_p1_c3]),
        build_pattern([s3_p2_c0, s3_p2_c1, s3_p2_c2, s3_p2_c3]),
        build_pattern([s3_p3_c0, s3_p3_c1, s3_p3_c2, s3_p3_c3]),
    ]

    # Instruments: looping warm acoustic tones with 0xA decay + crisp one-shot percussion
    insts = [
        (0, 56, 0, 1, 0, len(blob_lute)),    # 1: Plucked Acoustic Lute
        (1, 30, 0, 1, 0, len(blob_cello)),   # 2: Warm Bowed Dark Cello
        (2, 58, 0, 1, 0, len(blob_bass)),    # 3: Deep Plucked Contrabass
        (3, 60, 0, 0, 0, 0),                 # 4: War Drum / Timpani
        (4, 48, 0, 0, 0, 0),                 # 5: Anvil / Snare
        (5, 52, 0, 1, 0, len(blob_harp)),    # 6: Baroque Harp / Clavichord
    ]

    song_orders = [
        [0, 1, 2, 1, 3, 2],  # Song 0: Ironhearth Camp (~50s cycle)
        [0, 1, 0, 2, 3, 1],  # Song 1: Outlaw Trail (~45s cycle)
        [0, 1, 2, 3, 1, 3],  # Song 2: Foundry Depths (~45s cycle)
        [0, 1, 0, 2, 3, 1],  # Song 3: Giant's Crucible (~38s cycle)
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
    for sidx in range(num_songs):
        ord_list = song_orders[sidx]
        orders = bytes(ord_list + [0] * (128 - len(ord_list)))
        out.extend(struct.pack("<BBBB128sI", len(ord_list), sidx * 4, 4, len(insts), orders, insts_off))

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

def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_path = os.path.join(here, "..", "src", "assets_data.h")
    os.makedirs(os.path.dirname(out_path), exist_ok=True)

    tiles = make_tiles()
    tiles_blob = b"".join(tiles)
    sprites_blob, spr_meta = make_sprites()
    font_blob = make_font_4x6()
    uzm1_blob = make_uzm1_music()
    uzm1_rle = encode_zero_rle(uzm1_blob)

    assert len(tiles_blob) <= 2048, f"Tiles too large: {len(tiles_blob)}"
    assert len(sprites_blob) <= 4096, f"Sprites too large: {len(sprites_blob)}"

    with open(out_path, "w") as f:
        f.write("/* Auto-generated by tools/gen_assets.py - DO NOT EDIT BY HAND */\n")
        f.write("#ifndef ALCH_ASSETS_DATA_H\n#define ALCH_ASSETS_DATA_H\n\n")
        f.write("#include <stdint.h>\n#include <avr/pgmspace.h>\n\n")

        f.write(fmt_c_array("g_pal_alch", bytes(PALETTE_332)) + "\n\n")
        f.write(f"#define NUM_TILES {len(tiles)}u\n")
        f.write(fmt_c_array("g_tiles_4bpp", tiles_blob) + "\n\n")

        f.write("/* Sprite atlas metadata: offset, w, h, stride */\n")
        for name, (off, w, h, stride) in spr_meta.items():
            f.write(f"#define SPR_{name}_OFF    {off}u\n")
            f.write(f"#define SPR_{name}_W      {w}u\n")
            f.write(f"#define SPR_{name}_H      {h}u\n")
            f.write(f"#define SPR_{name}_STRIDE {stride}u\n")
        f.write("\n" + fmt_c_array("g_sprites_4bpp", sprites_blob) + "\n\n")
        f.write(fmt_c_array("g_font_4x6", font_blob) + "\n\n")
        f.write(f"#define UZM1_PACK_LEN {len(uzm1_blob)}UL\n")
        f.write(f"#define UZM1_RLE_LEN  {len(uzm1_rle)}u\n")
        f.write(f"#define UZM1_PACK_CRC32 0x{(zlib.crc32(uzm1_blob) & 0xFFFFFFFF):08X}UL\n\n")
        f.write(fmt_c_array("g_uzm1_rle", uzm1_rle) + "\n\n")
        f.write("#endif /* ALCH_ASSETS_DATA_H */\n")

    print(f"Generated {out_path}:")
    print(f"  Tiles  (32 x 8x8): {len(tiles_blob)} B")
    print(f"  Sprites ({len(spr_meta)}): {len(sprites_blob)} B")
    print(f"  Font   (4x6 1bpp): {len(font_blob)} B")
    print(f"  UZM1   (16 pats) : {len(uzm1_blob)} B raw -> {len(uzm1_rle)} B zero-RLE")
    print(f"  Total PROGMEM    : {len(tiles_blob)+len(sprites_blob)+len(font_blob)+len(uzm1_rle)} B")

if __name__ == "__main__":
    main()
