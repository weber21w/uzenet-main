#!/usr/bin/env python3
"""Convert the checked-in tile sheet plus derived UI/state tiles to Uzebox BBGGGRRR bytes."""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Assets" / "blockattack_tileset_placeholder_8x8_order.png"
OUT_C = ROOT / "data" / "blockattack_tiles.c"
OUT_H = ROOT / "data" / "blockattack_tiles.h"
BG_MAP_OUT = ROOT / "data" / "blockattack_bg_maps.inc"
BG_PREVIEW_OUT = ROOT / "Assets" / "blockattack_amoebax_background_preview.png"
AMOEBAX_BG_SOURCE = ROOT / "Assets" / "amoebax_backgrounds.png"
AMOEBAX_BG_SOURCE_DIR = ROOT / "Assets" / "amoebax_bg_source"
TILE_W = 8
TILE_H = 8
BASE_TILE_COUNT = 128
OUTPUT_TILE_COUNT = 218
AMOEBAX_BG_THEME_COUNT = 8
AMOEBAX_BG_TILES_PER_THEME = 4
AMOEBAX_BG_MAP_ENTRIES = 204

# Compact release tile namespace; source sheet still contains 128 legacy slots.
NORMAL_BLOCK_FIRST = 10
NORMAL_BLOCK_LAST = 34
MATCHED_FIRST = 34
GLYPH_FIRST = 58
CURSOR_SPRITE_FIRST = 69
MENU_GLYPH_FIRST = 73
HUD_GLYPH_FIRST = 88
GARBAGE_COUNTER_FIRST = 93
CURSOR_BLOCK_FIRST = 97
CURSOR_EMPTY_FIRST = 121
CURSOR_GARBAGE_FIRST = 125
CURSOR_GREY_FIRST = 129
TRANSLUCENT_RGB = (192, 224, 192)  # BBGGGRRR == 0xFE, Mode 3 transparent color

GLYPHS = {
    "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "2": ["01110", "10001", "00001", "00010", "00100", "01000", "11111"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "G": ["01110", "10001", "10000", "10111", "10001", "10001", "01110"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "B": ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    "C": ["01111", "10000", "10000", "10000", "10000", "10000", "01111"],
    "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    "K": ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "N": ["10001", "11001", "11001", "10101", "10011", "10011", "10001"],
    "U": ["10001", "10001", "10001", "10001", "10001", "10001", "01110"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "Z": ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "10000", "11110", "00001", "00001", "11110"],
    ">": ["10000", "01000", "00100", "00010", "00100", "01000", "10000"],
    "F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    "W": ["10001", "10001", "10001", "10101", "10101", "10101", "01010"],
    "Y": ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    "Q": ["01110", "10001", "10001", "10001", "10101", "10010", "01101"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
}
GLYPH_ORDER = "PRESTA321GO"
MENU_GLYPH_ORDER = "BCIKLNUVZ45>FWQ"
HUD_GLYPH_ORDER = "06789"


def rgb332(r: int, g: int, b: int) -> int:
    # Uzebox VIDEO_PORT bit order is BBGGGRRR, not conventional RRRGGGBB.
    return (b & 0xC0) | ((g & 0xE0) >> 2) | ((r & 0xE0) >> 5)


def panel_metatile(color: int, blink: bool = False) -> list[Image.Image]:
    """Create a sharper TA-inspired 16x16 panel.

    Compared with the previous pass this keeps the TA-like icon identities, but
    restores the crispness of the older art: hard black border, simpler bevel,
    and thin white symbol strokes with a dark shadow.
    """
    palettes = [
        ((214, 62, 74),  (255, 170, 178), (112, 22, 34), (186, 40, 52)),   # red heart
        ((82, 184, 74),  (188, 248, 170), (30, 100, 26),  (58, 156, 50)),   # green star
        ((66, 116, 226), (170, 206, 255), (26, 52, 126),  (44, 92, 196)),   # blue diamond
        ((236, 198, 66), (255, 234, 160), (126, 94, 18),  (208, 170, 42)),   # yellow triangle
        ((170, 92, 212), (236, 180, 255), (86, 34, 116),  (144, 66, 184)),   # purple circle
        ((70, 194, 220), (176, 242, 255), (18, 96, 118),  (44, 164, 190)),   # cyan square
    ]
    face, light, dark, field = palettes[color % len(palettes)]
    panel = Image.new("RGB", (16, 16), face)
    pix = panel.load()
    black = (8, 8, 8)
    white = (252, 252, 252)

    def pset(x: int, y: int, rgb: tuple[int, int, int]) -> None:
        if 0 <= x < 16 and 0 <= y < 16:
            pix[x, y] = rgb

    def draw_points(points: list[tuple[int, int]], ox: int, oy: int,
                    rgb: tuple[int, int, int]) -> None:
        for px, py in points:
            pset(ox + px, oy + py, rgb)

    def points_from_mask(mask: list[str]) -> list[tuple[int, int]]:
        pts: list[tuple[int, int]] = []
        for y, row in enumerate(mask):
            for x, bit in enumerate(row):
                if bit == "1":
                    pts.append((x, y))
        return pts

    # Hard outer frame.
    for x in range(16):
        pset(x, 0, black)
        pset(x, 15, black)
    for y in range(16):
        pset(0, y, black)
        pset(15, y, black)

    # Simple crisp bevel.
    for y in range(1, 15):
        for x in range(1, 15):
            pix[x, y] = face
    for x in range(1, 15):
        pset(x, 1, light)
        pset(x, 14, dark)
    for y in range(1, 15):
        pset(1, y, light)
        pset(14, y, dark)
    for x in range(2, 14):
        pset(x, 2, tuple(min(255, (c * 3 + l) // 4) for c, l in zip(face, light)))
        pset(x, 13, tuple((c * 2 + d * 2) // 4 for c, d in zip(face, dark)))
    for y in range(2, 14):
        pset(2, y, tuple(min(255, (c * 3 + l) // 4) for c, l in zip(face, light)))
        pset(13, y, tuple((c * 2 + d * 2) // 4 for c, d in zip(face, dark)))

    # Slightly flatter center, which helps the icon read cleanly.
    for y in range(3, 13):
        for x in range(3, 13):
            pix[x, y] = field

    heart = [
        "01100110",
        "10011001",
        "10000001",
        "10000001",
        "01000010",
        "00100100",
        "00011000",
        "00000000",
    ]
    star = [
        "00011000",
        "01011010",
        "00111100",
        "11111111",
        "00111100",
        "01011010",
        "00011000",
        "00000000",
    ]
    diamond = [
        "00011000",
        "00100100",
        "01000010",
        "10000001",
        "01000010",
        "00100100",
        "00011000",
        "00000000",
    ]
    triangle = [
        "00011000",
        "00100100",
        "01000010",
        "10000001",
        "11111111",
        "00000000",
        "00000000",
        "00000000",
    ]
    circle = [
        "00111100",
        "01000010",
        "10000001",
        "10000001",
        "10000001",
        "10000001",
        "01000010",
        "00111100",
    ]
    square = [
        "11111111",
        "10000001",
        "10000001",
        "10000001",
        "10000001",
        "10000001",
        "10000001",
        "11111111",
    ]
    bolt = [
        "00111100",
        "00011000",
        "00110000",
        "01111100",
        "00001100",
        "00011000",
        "00110000",
        "00000000",
    ]
    masks = [heart, star, diamond, triangle, circle, square]
    points = points_from_mask(masks[color % len(masks)])

    ox = 4 + (1 if blink else 0)
    oy = 4
    draw_points(points, ox + 1, oy + 1, black)
    draw_points(points, ox, oy, white)

    # Very small sparkle accent, closer to TA's idle flicker than a full redraw.
    sparkle = [(4, 3), (5, 3), (4, 4)] if blink else [(4, 3), (5, 3)]
    draw_points(sparkle, 0, 0, white)

    return [
        panel.crop((0, 0, 8, 8)),
        panel.crop((8, 0, 16, 8)),
        panel.crop((0, 8, 8, 16)),
        panel.crop((8, 8, 16, 16)),
    ]


def matched_tile(tile: Image.Image) -> Image.Image:
    """Create a bright pre-pop copy while preserving black outlines/cursor edges."""
    out = tile.copy().convert("RGB")
    pix = out.load()
    for y in range(TILE_H):
        for x in range(TILE_W):
            r, g, b = pix[x, y]
            # Preserve dark outline pixels and already-white highlights/borders.
            if max(r, g, b) < 48 or min(r, g, b) > 220:
                continue
            # Strong pastel flash: still recognizable by color, visibly matched.
            pix[x, y] = (
                min(255, (r + 510) // 3),
                min(255, (g + 510) // 3),
                min(255, (b + 510) // 3),
            )
    return out


def glyph_tile(pattern: list[str]) -> Image.Image:
    tile = Image.new("RGB", (TILE_W, TILE_H), (0, 0, 0))
    pix = tile.load()
    # 5x7 glyph centered horizontally with one empty scanline at the bottom.
    for y, row in enumerate(pattern):
        for x, bit in enumerate(row):
            if bit == "1":
                pix[x + 1, y] = (255, 255, 255)
    return tile



def cursor_corner_tile(corner: str) -> Image.Image:
    """8x8 translucent bracket corner for the Mode 3 sprite compositor."""
    tile = Image.new("RGB", (TILE_W, TILE_H), TRANSLUCENT_RGB)
    pix = tile.load()
    white = (255, 255, 255)
    thickness = 2
    arm = 7
    top = corner in ("UL", "UR")
    left = corner in ("UL", "BL")
    if top:
        for y in range(thickness):
            for x in range(TILE_W):
                pix[x, y] = white
    else:
        for y in range(TILE_H - thickness, TILE_H):
            for x in range(TILE_W):
                pix[x, y] = white
    if left:
        for x in range(thickness):
            for y in range(TILE_H):
                pix[x, y] = white
    else:
        for x in range(TILE_W - thickness, TILE_W):
            for y in range(TILE_H):
                pix[x, y] = white
    return tile


def cursor_composite_tile(tile: Image.Image, corner: str) -> Image.Image:
    """Bake one opaque cursor bracket corner over an existing field quadrant."""
    out = tile.copy().convert("RGB")
    pix = out.load()
    white = (255, 255, 255)
    thickness = 2
    top = corner in ("UL", "UR")
    left = corner in ("UL", "BL")
    if top:
        for y in range(thickness):
            for x in range(TILE_W):
                pix[x, y] = white
    else:
        for y in range(TILE_H - thickness, TILE_H):
            for x in range(TILE_W):
                pix[x, y] = white
    if left:
        for x in range(thickness):
            for y in range(TILE_H):
                pix[x, y] = white
    else:
        for x in range(TILE_W - thickness, TILE_W):
            for y in range(TILE_H):
                pix[x, y] = white
    return out


def _garbage_slice_tile(role: str) -> Image.Image:
    """One 8x8 slice of a TA-like continuous normal-garbage slab.

    Large garbage is rendered as a 9-slice: four true object corners plus
    top/bottom/left/right edge tiles and a repeating patterned center.  The
    pattern deliberately tiles cleanly at 8-pixel boundaries.
    """
    face = (176, 136, 56)
    light = (240, 200, 96)
    dark = (72, 48, 16)
    pattern = (128, 88, 32)
    sparkle = (224, 176, 72)
    tile = Image.new("RGB", (8, 8), face)
    pix = tile.load()

    top = role in ("UL", "TOP", "UR")
    bottom = role in ("BL", "BOTTOM", "BR")
    left = role in ("UL", "LEFT", "BL")
    right = role in ("UR", "RIGHT", "BR")

    # Repeating central fill: small staggered lozenges rather than per-cell
    # boxes.  It remains continuous when CENTER/edge tiles repeat.
    for y in range(8):
        for x in range(8):
            if ((x + (y & 3) * 2) & 7) in (2, 3) and (y & 3) in (1, 2):
                pix[x, y] = pattern
            elif ((x + 4 + (y & 3) * 2) & 7) == 0 and (y & 3) == 0:
                pix[x, y] = sparkle

    # TA-like slab frame only at the *object's* exterior.  Inner tile/cell
    # boundaries remain patterned fill, eliminating the old grid of boxes.
    if top:
        for x in range(8): pix[x, 0] = dark
        for x in range(8): pix[x, 1] = light
    if bottom:
        for x in range(8): pix[x, 7] = dark
        for x in range(8): pix[x, 6] = light
    if left:
        for y in range(8): pix[0, y] = dark
        for y in range(8): pix[1, y] = light
    if right:
        for y in range(8): pix[7, y] = dark
        for y in range(8): pix[6, y] = light

    # Reinforce corners with a dark pixel / bright rivet so the four corners
    # remain visually obvious even on one-cell garbage.
    if top and left:
        pix[0, 0] = dark; pix[2, 2] = sparkle
    if top and right:
        pix[7, 0] = dark; pix[5, 2] = sparkle
    if bottom and left:
        pix[0, 7] = dark; pix[2, 5] = sparkle
    if bottom and right:
        pix[7, 7] = dark; pix[5, 5] = sparkle
    return tile


def garbage_extra_slices() -> list[Image.Image]:
    """TOP, BOTTOM, LEFT, RIGHT, CENTER slices appended after legacy IDs."""
    return [_garbage_slice_tile(r) for r in ("TOP", "BOTTOM", "LEFT", "RIGHT", "CENTER")]


def garbage_metatile(gray: bool) -> list[Image.Image]:
    """Normal garbage uses true 9-slice corners; gray keeps its compact 16x16 art."""
    if not gray:
        return [_garbage_slice_tile(r) for r in ("UL", "UR", "BL", "BR")]

    face = (112, 120, 128)
    light = (184, 192, 200)
    dark = (48, 56, 64)
    inset = (80, 88, 96)
    panel = Image.new("RGB", (16, 16), face)
    pix = panel.load()
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                pix[x, y] = dark
            elif x in (1, 14) or y in (1, 14):
                pix[x, y] = light
    for x in range(4, 12):
        pix[x, 5] = inset
        pix[x, 10] = inset
    for y in range(5, 11):
        pix[4, y] = inset
        pix[11, y] = inset
    for x, y in ((3, 3), (12, 3), (3, 12), (12, 12)):
        pix[x, y] = light
    return [
        panel.crop((0, 0, 8, 8)), panel.crop((8, 0, 16, 8)),
        panel.crop((0, 8, 8, 16)), panel.crop((8, 8, 16, 16)),
    ]


def garbage_counter_tile(gray: bool) -> Image.Image:
    """Compact 8x8 garbage HUD icon; unlike a 16x16 quadrant it is complete by itself."""
    if gray:
        face = (112, 120, 128)
        light = (184, 192, 200)
        dark = (48, 56, 64)
    else:
        face = (176, 136, 56)
        light = (240, 200, 96)
        dark = (72, 48, 16)
    tile = Image.new("RGB", (TILE_W, TILE_H), face)
    pix = tile.load()
    for y in range(TILE_H):
        for x in range(TILE_W):
            if x in (0, 7) or y in (0, 7):
                pix[x, y] = dark
            elif x in (1, 6) or y in (1, 6):
                pix[x, y] = light
    # Two dark slots and two light rivets make it read as the same garbage art.
    for x in (2, 5):
        pix[x, 3] = dark
        pix[x, 4] = dark
    pix[2, 2] = light
    pix[5, 5] = light
    return tile

def background_metatile(theme: int) -> list[Image.Image]:
    """Four deliberately simple 16x16 stage textures: ice, wood, lava, crystal."""
    panel = Image.new("RGB", (16, 16), (0,0,0))
    pix = panel.load()

    if theme == 0:  # ice / water stone
        base=(28,92,132); dark=(8,44,76); mid=(48,132,168); light=(156,224,236)
        for y in range(16):
            for x in range(16): pix[x,y]=base
        for x in range(16): pix[x,0]=dark; pix[x,15]=dark
        for y in range(16): pix[0,y]=dark; pix[15,y]=dark
        for x,y in ((2,3),(3,3),(10,2),(11,2),(6,8),(7,8),(12,11),(13,11),(4,13)):
            pix[x,y]=light
        for x,y in ((4,1),(5,2),(6,3),(7,4),(8,5),(9,6),(10,7),(11,8),
                    (2,10),(3,9),(4,8),(5,7),(12,4),(11,5)):
            pix[x,y]=mid
    elif theme == 1:  # wood planks
        base=(132,80,28); dark=(60,32,8); mid=(176,116,44); light=(220,164,76)
        for y in range(16):
            for x in range(16): pix[x,y]=base
        for y in (0,7,8,15):
            for x in range(16): pix[x,y]=dark
        for x in range(1,15):
            if x not in (5,11): pix[x,2]=mid
            if x not in (3,9,13): pix[x,11]=mid
        for x,y in ((3,4),(12,4),(6,13),(14,10)):
            pix[x,y]=dark
            if x+1<16: pix[x+1,y]=light
    elif theme == 2:  # lava rock
        rock=(20,20,24); rock2=(44,36,36); red=(176,40,16); orange=(248,116,20); yellow=(252,204,64)
        for y in range(16):
            for x in range(16): pix[x,y]=rock if ((x//4+y//4)&1)==0 else rock2
        cracks=((0,5),(1,5),(2,6),(3,6),(4,7),(5,8),(6,8),(7,9),(8,9),(9,8),(10,8),(11,7),(12,6),(13,6),(14,5),(15,5),
                (5,0),(5,1),(6,2),(6,3),(7,4),(7,5))
        for x,y in cracks: pix[x,y]=red
        for x,y in ((3,6),(7,9),(11,7),(6,2)): pix[x,y]=orange
        for x,y in ((8,9),(12,6)): pix[x,y]=yellow
    else:  # purple crystal facets
        base=(72,28,92); dark=(28,8,44); mid=(132,52,160); light=(228,140,236); hi=(252,216,252)
        for y in range(16):
            for x in range(16): pix[x,y]=base
        # Four broad facets, no random noise.
        for y in range(8):
            for x in range(8):
                if x>=y: pix[x,y]=mid
        for y in range(8):
            for x in range(8,16):
                if (15-x)>=y: pix[x,y]=light
        for y in range(8,16):
            for x in range(8):
                if x>=15-y: pix[x,y]=dark
        for x,y in ((1,1),(7,1),(9,2),(14,1),(4,10),(10,12),(13,9)):
            pix[x,y]=hi
        for i in range(16):
            pix[i,i]=dark if i%3 else light

    return [
        panel.crop((0, 0, 8, 8)),
        panel.crop((8, 0, 16, 8)),
        panel.crop((0, 8, 8, 16)),
        panel.crop((8, 8, 16, 16)),
    ]



def _bg_visible_source_tile(theme_img: Image.Image, tx: int, ty: int) -> bytes:
    """Return one target background tile as BBGGGRRR bytes.

    Block Attack has two top HUD rows before the wells begin. Amoebax has one
    top border row, so reuse that row for both HUD rows; gameplay rows 2..25
    retain the corresponding Amoebax gutter/center/bottom artwork.
    """
    sy = 0 if ty < 2 else ty
    vals = bytearray()
    for py in range(TILE_H):
        for px in range(TILE_W):
            vals.append(rgb332(*theme_img.getpixel((tx*TILE_W + px, sy*TILE_H + py))))
    return bytes(vals)


def _bg_map_positions():
    for ty in range(2):
        for tx in range(30):
            yield tx, ty
    for ty in range(2, 26):
        for tx in (0, 13, 14, 15, 16, 29):
            yield tx, ty


def _tile_distance(a: bytes, b: bytes) -> int:
    total = 0
    for av, bv in zip(a, b):
        ar, ag, ab = (av & 7), ((av >> 3) & 7), ((av >> 6) & 3)
        br, bg, bb = (bv & 7), ((bv >> 3) & 7), ((bv >> 6) & 3)
        dr, dg, db = ar-br, ag-bg, ab-bb
        total += dr*dr*3 + dg*dg*3 + db*db*7
    return total


def _weighted_medoids(samples: list[bytes], k: int) -> tuple[list[bytes], list[int]]:
    from collections import Counter
    counts = Counter(samples)
    unique = list(counts)
    weights = [counts[t] for t in unique]
    if len(unique) <= k:
        reps = list(unique)
        while len(reps) < k:
            reps.append(bytes(64))
        return reps, [reps.index(t) for t in samples]
    n = len(unique)
    dist = [[0] * n for _ in range(n)]
    for i in range(n):
        for j in range(i + 1, n):
            d = _tile_distance(unique[i], unique[j])
            dist[i][j] = dist[j][i] = d
    centers = [max(range(n), key=lambda i: weights[i])]
    min_d = [10**30] * n
    while len(centers) < k:
        c = centers[-1]
        for i in range(n):
            min_d[i] = min(min_d[i], dist[i][c])
        used = set(centers)
        centers.append(max((i for i in range(n) if i not in used),
                           key=lambda i: min_d[i] * (1 + weights[i].bit_length())))
    for _ in range(20):
        assign = [min(range(k), key=lambda ci: dist[i][centers[ci]]) for i in range(n)]
        new = []
        for ci in range(k):
            ids = [i for i, a in enumerate(assign) if a == ci]
            if not ids:
                new.append(centers[ci])
            else:
                new.append(min(ids, key=lambda cand: sum(dist[cand][j] * weights[j] for j in ids)))
        if new == centers:
            break
        centers = new
    reps = [unique[i] for i in centers]
    unique_to_rep = {unique[i]: min(range(k), key=lambda ci: dist[i][centers[ci]]) for i in range(n)}
    return reps, [unique_to_rep[t] for t in samples]


def _bytes_to_tile(data: bytes) -> Image.Image:
    out = Image.new("RGB", (8, 8))
    pix = out.load()
    for i, v in enumerate(data):
        r = (v & 7) * 255 // 7
        g = ((v >> 3) & 7) * 255 // 7
        b = ((v >> 6) & 3) * 255 // 3
        pix[i & 7, i >> 3] = (r, g, b)
    return out


def _tile_rgb332_bytes(tile: Image.Image) -> bytes:
    tile = tile.convert("RGB")
    return bytes(rgb332(*tile.getpixel((x, y))) for y in range(8) for x in range(8))


def amoebax_background_banks() -> tuple[list[list[Image.Image]], list[list[int]], list[list[int]]]:
    """Import the original Amoebax tile maps without rearranging their pattern.

    Amoebax uses fifteen 8x8 texture variants per background.  Block Attack's
    compact ROM budget allows four per theme, so preserve the original tile-ID
    sequence modulo four instead of reclustering every screen position by visual
    similarity.  One weighted medoid is chosen for each ID class (0/4/8/12,
    1/5/9/13, ...), keeping the original variation rhythm while staying at the
    existing 32-tile total budget.

    The old Amoebax top row contained large black HUD/preview gaps that Block
    Attack does not use.  Both of Block Attack's two HUD rows instead reuse the
    original fully-decorated bottom border row, producing a continuous themed
    top status frame.
    """
    all_tiles: list[list[Image.Image]] = []
    all_maps: list[list[int]] = []
    all_black: list[list[int]] = []
    preview = Image.new("RGB", (240, 208 * AMOEBAX_BG_THEME_COUNT), (0, 0, 0))
    positions = list(_bg_map_positions())
    if len(positions) != AMOEBAX_BG_MAP_ENTRIES:
        raise SystemExit("internal background map position count mismatch")

    for theme in range(AMOEBAX_BG_THEME_COUNT):
        map_path = AMOEBAX_BG_SOURCE_DIR / f"bg{theme}.map"
        tiles_path = AMOEBAX_BG_SOURCE_DIR / f"bg{theme}_tiles.png"
        raw_map = map_path.read_bytes()
        if len(raw_map) != 30 * 26:
            raise SystemExit(f"bad Amoebax bg{theme}.map size: {len(raw_map)}")
        strip = Image.open(tiles_path).convert("RGB")
        if strip.size != (15 * 8, 8):
            raise SystemExit(f"bad Amoebax bg{theme} tile strip: {strip.size}")
        source_tiles = [strip.crop((i * 8, 0, (i + 1) * 8, 8)) for i in range(15)]
        source_bytes = [_tile_rgb332_bytes(tile) for tile in source_tiles]

        # Build the exact source-ID stream used by Block Attack's visible
        # background positions. Top rows use Amoebax row 25 as a full-width cap.
        source_ids: list[int] = []
        counts = [0] * 15
        for tx, ty in positions:
            sy = 25 if ty < 2 else ty
            sid = raw_map[sy * 30 + tx]
            source_ids.append(sid)
            if sid != 0xff:
                counts[sid] += 1

        # Pick one representative from each source-ID residue class. This is a
        # compact structural reduction: positions retain their original class
        # instead of being remapped arbitrarily by screen-wide clustering.
        reps: list[int] = []
        for residue in range(4):
            ids = [i for i in range(15) if (i & 3) == residue]
            rep = min(ids, key=lambda candidate: sum(
                _tile_distance(source_bytes[candidate], source_bytes[other]) * counts[other]
                for other in ids
            ))
            reps.append(rep)
        rep_images = [source_tiles[i] for i in reps]
        all_tiles.append(rep_images)

        mapping: list[int] = []
        black_mask: list[int] = []
        for (tx, ty), sid in zip(positions, source_ids):
            if sid == 0xff:
                mapping.append(0)
                black_mask.append(1)
                continue
            local = sid & 3
            mapping.append(local)
            black_mask.append(0)
            preview.paste(rep_images[local], (tx * 8, theme * 208 + ty * 8))
        all_maps.append(mapping)
        all_black.append(black_mask)

    preview.save(BG_PREVIEW_OUT)
    return all_tiles, all_maps, all_black


def write_background_map_inc(all_maps: list[list[int]], all_black: list[list[int]]) -> None:
    bases = [133, 137, 141, 145, 197, 201, 205, 209]
    packed_maps = []
    packed_black = []
    for mapping, black_mask in zip(all_maps, all_black):
        if len(mapping) != AMOEBAX_BG_MAP_ENTRIES or len(black_mask) != AMOEBAX_BG_MAP_ENTRIES:
            raise SystemExit("background map length mismatch")
        packed = []
        for i in range(0, len(mapping), 4):
            group = mapping[i:i+4]
            while len(group) < 4:
                group.append(0)
            packed.append((group[0] & 3) | ((group[1] & 3) << 2) |
                          ((group[2] & 3) << 4) | ((group[3] & 3) << 6))
        packed_maps.append(packed)

        bits = []
        for i in range(0, len(black_mask), 8):
            value = 0
            for bit, flag in enumerate(black_mask[i:i+8]):
                if flag:
                    value |= 1 << bit
            bits.append(value)
        packed_black.append(bits)

    packed_len = (AMOEBAX_BG_MAP_ENTRIES + 3) // 4
    black_len = (AMOEBAX_BG_MAP_ENTRIES + 7) // 8
    lines = [
        "/* Generated by tools/generate_tiles.py from Assets/amoebax_backgrounds.png. */",
        "#ifndef BLOCKATTACK_BG_MAPS_INC",
        "#define BLOCKATTACK_BG_MAPS_INC",
        "#define BA_AMOEBAX_BG_MAP_ENTRIES 204u",
        f"#define BA_AMOEBAX_BG_MAP_PACKED_BYTES {packed_len}u",
        f"#define BA_AMOEBAX_BG_BLACK_PACKED_BYTES {black_len}u",
        "static const u8 ba_amoebax_bg_theme_base[8] PROGMEM = { " + ", ".join(f"{v}u" for v in bases) + " };",
        f"static const u8 ba_amoebax_bg_map[8][{packed_len}] PROGMEM = {{",
    ]
    for theme, mapping in enumerate(packed_maps):
        lines.append(f"  /* theme {theme} */ {{")
        for i in range(0, len(mapping), 17):
            lines.append("    " + ", ".join(f"0x{v:02X}u" for v in mapping[i:i+17]) + ",")
        lines.append("  },")
    lines += ["};", f"static const u8 ba_amoebax_bg_black[8][{black_len}] PROGMEM = {{"]
    for theme, mask in enumerate(packed_black):
        lines.append(f"  /* theme {theme} */ {{")
        for i in range(0, len(mask), 16):
            lines.append("    " + ", ".join(f"0x{v:02X}u" for v in mask[i:i+16]) + ",")
        lines.append("  },")
    lines += ["};", "#endif", ""]
    BG_MAP_OUT.write_text("\n".join(lines))


def source_tiles(image: Image.Image) -> list[Image.Image]:
    tiles_x = image.width // TILE_W
    tiles_y = image.height // TILE_H
    return [
        image.crop((tx * TILE_W, ty * TILE_H, (tx + 1) * TILE_W, (ty + 1) * TILE_H)).convert("RGB")
        for ty in range(tiles_y)
        for tx in range(tiles_x)
    ]


def darkened_panel_tile(tile: Image.Image) -> Image.Image:
    """Dark incoming-row copy; retain hue/symbol but make activation state obvious."""
    out = tile.copy().convert("RGB")
    pix = out.load()
    for y in range(TILE_H):
        for x in range(TILE_W):
            r, g, b = pix[x, y]
            # Preserve near-black outlines, dim everything else to roughly 55%.
            if max(r, g, b) < 24:
                continue
            pix[x, y] = (r * 9 // 16, g * 9 // 16, b * 9 // 16)
    return out


def main() -> None:
    amoebax_bg_tiles, amoebax_bg_maps, amoebax_bg_black = amoebax_background_banks()
    image = Image.open(SOURCE).convert("RGB")
    if image.width % TILE_W or image.height % TILE_H:
        raise SystemExit(f"tile sheet must be divisible by {TILE_W}x{TILE_H}: {image.size}")

    source = source_tiles(image)
    if len(source) != BASE_TILE_COUNT:
        raise SystemExit(f"expected {BASE_TILE_COUNT} checked-in source tiles, found {len(source)}")

    # Compact release namespace. Keep only assets the game actually references;
    # the previous 256-tile bank retained 43 dead legacy/spare tiles.
    tiles: list[Image.Image] = [source[0], source[1]]

    # IDs 2..9: normal/gray 16x16 garbage metatiles.
    tiles.extend(garbage_metatile(False))
    tiles.extend(garbage_metatile(True))

    # IDs 10..33: six production panel colors, four quadrants each.
    for color in range(6):
        tiles.extend(panel_metatile(color, False))

    # IDs 34..57: highlighted matched/pre-pop copies.
    for src_id in range(NORMAL_BLOCK_FIRST, NORMAL_BLOCK_LAST):
        tiles.append(matched_tile(tiles[src_id]))

    # IDs 58..68: PRESS START / 3 2 1 / GO glyphs.
    for ch in GLYPH_ORDER:
        tiles.append(glyph_tile(GLYPHS[ch]))

    # IDs 69..72: stock Mode 3 cursor corners.
    for corner in ("UL", "UR", "BL", "BR"):
        tiles.append(cursor_corner_tile(corner))

    # IDs 73..87: title/menu glyphs.
    for ch in MENU_GLYPH_ORDER:
        tiles.append(glyph_tile(GLYPHS[ch]))

    # IDs 88..92: remaining HUD digits.
    for ch in HUD_GLYPH_ORDER:
        tiles.append(glyph_tile(GLYPHS[ch]))

    # IDs 93..94: incoming-garbage HUD icons.
    tiles.append(garbage_counter_tile(False))
    tiles.append(garbage_counter_tile(True))

    # IDs 95..96: Y glyph plus legacy WAIT status marker.  The old HANG
    # marker at 95 was unused by the renderer, so this costs no extra tile.
    tiles.append(glyph_tile(GLYPHS["Y"]))
    tiles.append(source[125])

    # IDs 97..132: split-scroll opaque cursor composites.
    corners = ("UL", "UR", "BL", "BR")
    for color in range(6):
        for quad, corner in enumerate(corners):
            src = NORMAL_BLOCK_FIRST + color * 4 + quad
            tiles.append(cursor_composite_tile(tiles[src], corner))
    for quad, corner in enumerate(corners):
        tiles.append(cursor_composite_tile(tiles[0], corner))
    for quad, corner in enumerate(corners):
        tiles.append(cursor_composite_tile(tiles[2 + quad], corner))
    for quad, corner in enumerate(corners):
        tiles.append(cursor_composite_tile(tiles[6 + quad], corner))

    # IDs 133..148: Amoebax themes 0..3.
    for theme in range(4):
        tiles.extend(amoebax_bg_tiles[theme])

    # IDs 149..172: alternate animation frame for six production colors.
    for color in range(6):
        tiles.extend(panel_metatile(color, True))

    # IDs 173..196: dark copies for partially scrolling-in row 0.
    for src_id in range(NORMAL_BLOCK_FIRST, NORMAL_BLOCK_LAST):
        tiles.append(darkened_panel_tile(tiles[src_id]))

    # IDs 197..212: Amoebax themes 4..7.
    for theme in range(4, 8):
        tiles.extend(amoebax_bg_tiles[theme])

    # IDs 213..217: normal-garbage 9-slice edges/fill.  The four corner
    # slices remain at IDs 2..5 so no existing compact namespace shifts.
    tiles.extend(garbage_extra_slices())

    if len(tiles) != OUTPUT_TILE_COUNT:
        raise SystemExit(f"expected {OUTPUT_TILE_COUNT} compact tiles, got {len(tiles)}")

    write_background_map_inc(amoebax_bg_maps, amoebax_bg_black)


    values: list[int] = []
    for tile in tiles:
        for py in range(TILE_H):
            for px in range(TILE_W):
                values.append(rgb332(*tile.getpixel((px, py))))

    OUT_H.write_text(
        "#ifndef BLOCKATTACK_TILES_H\n"
        "#define BLOCKATTACK_TILES_H\n\n"
        "#include <avr/pgmspace.h>\n\n"
        f"#define BLOCKATTACK_TILE_COUNT {len(tiles)}u\n"
        "extern const unsigned char blockattack_tiles[] PROGMEM;\n\n"
        "#endif\n"
    )

    lines = [
        "/* Generated by tools/generate_tiles.py; do not hand edit. */",
        "#include <avr/pgmspace.h>",
        '#include "blockattack_tiles.h"',
        "",
        "const unsigned char blockattack_tiles[] PROGMEM = {",
    ]
    for offset in range(0, len(values), 16):
        chunk = values[offset:offset + 16]
        lines.append("\t" + ", ".join(f"0x{value:02X}" for value in chunk) + ",")
    lines.extend(["};", ""])
    OUT_C.write_text("\n".join(lines))
    print(f"generated {len(tiles)} tiles / {len(values)} bytes")


if __name__ == "__main__":
    main()
