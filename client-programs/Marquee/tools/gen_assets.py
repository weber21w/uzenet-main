#!/usr/bin/env python3
"""Placeholder art for Marquee, all generated here (no outside assets).

The look: a run-down city at night. Soot, rust, cracked tile, torn posters,
hard shadows, and fighters in scuffed armour plate with only their visor and
markings in team colour.

Everything is painted in floating-point RGB, then reduced to RGB332
(rrrgggbb) with a 4x4 ordered dither, which also adds grain.

Writes:
  OUT/assets.bin   arena slot images: repeated [slot u8, buf_type u8, len u32] + bytes
  GEN/assets.h     slot ids and layout constants for the VM program
  GEN/tables.c     quarter-wave sine table
  OUT/weapons.bin  (trimmed builds) each weapon's two frames, 80x40, in order

Set MARQUEE_TRIM=1 for the trimmed art; see TRIM below.

Index 0 is transparent in sprites.

usage: gen_assets.py OUT_DIR GEN_DIR
"""
import math
import os
import random
import struct
import sys

TEX = 32                     # wall and flat textures are TEX x TEX
LOG2_TEX = 5
SKY_W, SKY_H = 128, 32
SPR_W, SPR_H, SPR_ROT = 24, 40, 4
NLIGHT = 8                   # shade tables 0 (bright) .. 7 (dark)
NPLAYER = 4
NPSHADE = 4                  # each player gets 4 shaded recolour tables

# MARQUEE_TRIM=1 builds art that fits beside the VM in a 64 KB coprocessor
# arena: wall, flat and sky textures at half resolution (the renderer samples
# them at half the texel density, TEX_SHIFT), 2 shades per player instead of
# 4, and only the held weapon resident: the 644 loads its frames from
# weapons.bin when you switch.
TRIM = os.environ.get('MARQUEE_TRIM') == '1'
if TRIM:
    NPSHADE = 2

SLOT_WALLS, SLOT_SKY, SLOT_FLAT0, SLOT_SPRITES, SLOT_LIGHT, SLOT_WEAPON, SLOT_FX = 1, 2, 3, 11, 12, 13, 10
SLOT_BEAM = 9
BUF_RAW, BUF_TEX_LUT, BUF_SPRITE_SHEET = 0x00, 0x01, 0x06

WALLS = ['brick', 'stucco', 'tile', 'wood', 'curtain', 'poster', 'screen', 'door', 'mirror', 'lamp',
         'hedge', 'stone']
FLATS = ['asphalt', 'carpet', 'tilefloor', 'plaster', 'grass', 'water']

# Team colour keys in the sprite sheet (bright, mid, dark). Magenta with no
# green never occurs in the other sprite colours, so a table can swap them.
KEYS = [0xE3, 0xA2, 0x61]
PLAYER_COLS = [
    [(1.0, 0.15, 0.05), (0.7, 0.05, 0.02), (0.4, 0.02, 0.0)],    # red
    [(0.2, 0.55, 1.0), (0.1, 0.3, 0.7), (0.05, 0.15, 0.4)],      # blue
    [(0.55, 1.0, 0.1), (0.3, 0.65, 0.05), (0.15, 0.35, 0.0)],    # toxic green
    [(1.0, 0.7, 0.1), (0.75, 0.4, 0.05), (0.45, 0.2, 0.0)],      # hazard orange
]

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


# ---- colour ----------------------------------------------------------------

def q(c, x, y, dither=True):
    """float (r, g, b) -> RGB332 with ordered dither"""
    # a light dither on red and green only: blue has 4 levels and dithering
    # it scatters purple specks over everything
    d = 0.35 * ((BAYER[y & 3][x & 3] + 0.5) / 16 - 0.5) if dither else 0
    r = int(max(0, min(7, math.floor(c[0] * 7 + 0.5 + d))))
    g = int(max(0, min(7, math.floor(c[1] * 7 + 0.5 + d))))
    b = int(max(0, min(3, math.floor(c[2] * 3 + 0.5))))
    return (r << 5) | (g << 2) | b


def split(c):
    return ((c >> 5) & 7) / 7, ((c >> 2) & 7) / 7, (c & 3) / 3


def mul(c, k):
    if isinstance(c[0], str):
        return c                   # markers (fullbright, team keys) pass through
    return (c[0] * k, c[1] * k, c[2] * k)


def mix(a, b, t):
    if isinstance(a[0], str):
        return a
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


# ---- painting helpers (images are lists of rows of float colours) ----------

def canvas(w, h, c=(0, 0, 0)):
    return [[c] * w for _ in range(h)]


def vnoise(rnd, w, h, cell):
    """tileable value noise in 0..1"""
    gw, gh = max(1, w // cell), max(1, h // cell)
    g = [[rnd.random() for _ in range(gw)] for _ in range(gh)]
    out = [[0.0] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            fx, fy = x / cell, y / cell
            x0, y0 = int(fx) % gw, int(fy) % gh
            x1, y1 = (x0 + 1) % gw, (y0 + 1) % gh
            tx, ty = fx - int(fx), fy - int(fy)
            tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
            a = g[y0][x0] + (g[y0][x1] - g[y0][x0]) * tx
            b = g[y1][x0] + (g[y1][x1] - g[y1][x0]) * tx
            out[y][x] = a + (b - a) * ty
    return out


def grime(img, rnd, lo=0.55, cell=8):
    """darken in soft blotches; lo is the darkest multiplier"""
    h, w = len(img), len(img[0])
    n = vnoise(rnd, w, h, cell)
    m = vnoise(rnd, w, h, max(2, cell // 4))
    for y in range(h):
        for x in range(w):
            k = lo + (1 - lo) * (0.65 * n[y][x] + 0.35 * m[y][x])
            img[y][x] = mul(img[y][x], k)


def grain(img, rnd, amt=0.12):
    amt *= 0.4                     # per-pixel noise turns to mush at 128x80
    for row in img:
        for x, c in enumerate(row):
            row[x] = mul(c, 1 + rnd.uniform(-amt, amt))


def rect(img, x0, y0, x1, y1, c):
    for y in range(max(0, y0), min(len(img), y1)):
        for x in range(max(0, x0), min(len(img[0]), x1)):
            img[y][x] = c


def drip(img, rnd, x, y0, length, c, strength=0.6):
    """a streak of rust or soot running down from y0"""
    w = len(img[0])
    for i in range(length):
        y = (y0 + i) % len(img)
        t = strength * (1 - i / length)
        for dx in (0, 1) if rnd.random() < 0.5 else (0,):
            xx = (x + dx) % w
            img[y][xx] = mix(img[y][xx], c, t)
        if rnd.random() < 0.15:
            x += rnd.choice((-1, 1))


def crack(img, rnd, x, y, length, k=0.35):
    h, w = len(img), len(img[0])
    dx, dy = rnd.choice(((1, 0), (0, 1), (1, 1), (-1, 1)))
    for _ in range(length):
        img[y % h][x % w] = mul(img[y % h][x % w], k)
        if rnd.random() < 0.4:
            x += rnd.choice((-1, 0, 1))
            y += rnd.choice((0, 1))
        else:
            x += dx
            y += dy


def hole(img, x, y):
    """bullet hole: dark centre, pale broken rim"""
    h, w = len(img), len(img[0])
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        c = img[(y + dy) % h][(x + dx) % w]
        img[(y + dy) % h][(x + dx) % w] = mix(c, (0.7, 0.68, 0.6), 0.45)
    img[y % h][x % w] = (0.02, 0.02, 0.02)


def rivet(img, x, y, base):
    img[y][x] = mix(base, (1, 1, 1), 0.45)
    if y + 1 < len(img) and x + 1 < len(img[0]):
        img[y + 1][x + 1] = mul(base, 0.4)


def px(c, x, y, dither=True):
    """one pixel to RGB332; fullbright markers become their reserved codes and
    ordinary colours are kept off those codes"""
    if c[0] == 'fb':
        return FB_CODES[c[1]]
    v = q(c, x, y, dither)
    if v in FB_CODES:
        v -= 4                     # one step less green
    return v


def to_bytes(img, colmajor_order, dither=True):
    h, w = len(img), len(img[0])
    if colmajor_order:
        return bytes(px(img[y][x], x, y, dither) for x in range(w) for y in range(h))
    return bytes(px(img[y][x], x, y, dither) for y in range(h) for x in range(w))


# ---- the look ------------------------------------------------------------------
#
# Hand-pixelled blocks: every stone, plank and panel gets a dark navy outline
# on its lower right edge and a warm highlight on its upper left. Wear is low
# frequency (stains, chips, cracks), never per-pixel noise. Metal is copper
# and brass. Lamps and lit bulbs use fullbright colours that the shade tables
# leave alone, so they glow in the dark.

OUT = (0.02, 0.02, 0.07)                                      # outline / gap colour
HILITE = (1.0, 0.92, 0.75)
COPPER = (0.55, 0.3, 0.13)
BRASS = (0.68, 0.5, 0.2)

FB = [('fb', 0), ('fb', 1), ('fb', 2), ('fb', 3)]             # flame core .. ember
FB_RGB = [(1.0, 1.0, 2 / 3), (1.0, 6 / 7, 1 / 3), (1.0, 4 / 7, 0.0), (6 / 7, 2 / 7, 0.0)]
FB_CODES = [q(c, 0, 0, False) for c in FB_RGB]


def wrap_put(img, x, y, c):
    img[y % len(img)][x % len(img[0])] = c


def block(img, x0, y0, x1, y1, base, n=None, var=0.25):
    """one beveled block; coordinates wrap so blocks can straddle the edge"""
    for y in range(y0, y1):
        for x in range(x0, x1):
            k = 1.0 + (var * (n[y % len(n)][x % len(n[0])] - 0.5) if n else 0)
            c = mul(base, k)
            if y == y1 - 1 or x == x1 - 1:
                c = OUT
            elif y == y0 or x == x0:
                c = mix(c, HILITE, 0.28)
            elif y == y1 - 2 or x == x1 - 2:
                c = mul(c, 0.7)
            wrap_put(img, x, y, c)


def chip(img, rnd, n=4):
    for _ in range(n):
        x, y = rnd.randrange(TEX), rnd.randrange(TEX)
        wrap_put(img, x, y, OUT)
        wrap_put(img, x + 1, y, mul(img[y % TEX][(x + 1) % TEX], 0.6))


def stain(img, rnd, c, t=0.45, cell=8, thresh=0.62):
    h, w = len(img), len(img[0])
    nn = vnoise(rnd, w, h, cell)
    for y in range(h):
        for x in range(w):
            if nn[y][x] > thresh and img[y][x] != OUT:
                img[y][x] = mix(img[y][x], c, t)


def metal_band(img, y0, y1, base, rivets=8):
    w = len(img[0])
    for y in range(y0, y1):
        for x in range(w):
            c = base
            if y == y0:
                c = mix(base, HILITE, 0.45)
            elif y == y1 - 1:
                c = OUT
            elif y == y1 - 2:
                c = mul(base, 0.6)
            img[y][x] = c
    if rivets and y1 - y0 >= 4:
        for x in range(2, w, rivets):
            img[y0 + 1][x] = mix(base, HILITE, 0.7)
            img[y0 + 2][x] = mul(base, 0.45)


def tex_brick(rnd):
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    for row in range(4):
        off = 8 if row & 1 else 0
        for b in range(2):
            base = mix((0.38, 0.2, 0.16), (0.3, 0.28, 0.3), rnd.random() * 0.5)
            block(img, b * 16 + off, row * 8, b * 16 + off + 16, row * 8 + 8, mul(base, rnd.uniform(0.8, 1.05)), n)
    chip(img, rnd, 5)
    stain(img, rnd, (0.08, 0.09, 0.12), 0.5)
    drip(img, rnd, rnd.randrange(TEX), 0, 14, (0.42, 0.2, 0.06), 0.45)
    return img


def tex_stucco(rnd):
    """the cinema facade: stone courses round a copper sign band with bulbs"""
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    stone = (0.36, 0.35, 0.37)
    for x0 in range(0, TEX, 16):
        block(img, x0, 0, x0 + 16, 9, stone, n)
        block(img, x0 + 8, 23, x0 + 24, 32, stone, n)
    metal_band(img, 9, 12, BRASS, 6)
    for y in range(12, 20):
        for x in range(TEX):
            img[y][x] = mul(COPPER, 0.55 if y > 13 else 0.75)
    metal_band(img, 20, 23, BRASS, 6)
    for i, x in enumerate(range(2, TEX, 5)):                  # bulbs: most dead, some lit
        lit = i in (1, 4)
        if lit:
            img[15][x] = FB[0]
            img[15][x + 1] = FB[1]
            img[16][x] = FB[1]
            img[16][x + 1] = FB[2]
        else:
            img[15][x] = (0.15, 0.12, 0.1)
            img[16][x + 1] = OUT
    drip(img, rnd, 7, 23, 8, (0.4, 0.2, 0.06), 0.6)
    drip(img, rnd, 25, 23, 6, (0.4, 0.2, 0.06), 0.6)
    chip(img, rnd, 3)
    return img


def tex_tile(rnd):
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 4)
    for ty in range(4):
        for tx in range(4):
            base = mix((0.28, 0.4, 0.4), (0.22, 0.3, 0.32), rnd.random())
            if rnd.random() < 0.07:
                base = (0.08, 0.08, 0.1)                       # a missing tile
            block(img, tx * 8, ty * 8, tx * 8 + 8, ty * 8 + 8, base, n, 0.3)
    for y in range(TEX):
        for x in range(TEX):
            if img[y][x] != OUT:
                img[y][x] = mul(img[y][x], 1.0 - 0.35 * (y / TEX) ** 2)
    for _ in range(2):
        crack(img, rnd, rnd.randrange(TEX), rnd.randrange(TEX), rnd.randint(5, 9), 0.2)
    stain(img, rnd, (0.3, 0.06, 0.04), 0.55, 8, 0.75)          # old blood
    return img


def planks(img, rnd, base, width=8):
    n = vnoise(rnd, TEX, TEX, 4)
    for x0 in range(0, TEX, width):
        tone = rnd.uniform(0.8, 1.1)
        for y in range(TEX):
            for x in range(x0, x0 + width):
                g = 1 + 0.2 * math.sin(y * 0.7 + x0 + n[y][x] * 4)
                c = mul(base, tone * g)
                if x == x0 + width - 1:
                    c = OUT
                elif x == x0:
                    c = mix(c, HILITE, 0.2)
                img[y][x] = c


def tex_wood(rnd):
    img = canvas(TEX, TEX)
    planks(img, rnd, (0.3, 0.17, 0.08))
    metal_band(img, 3, 7, COPPER, 8)
    metal_band(img, 25, 29, COPPER, 8)
    for _ in range(2):
        hole(img, rnd.randrange(TEX), rnd.randrange(8, 24))
    return img


def tex_curtain(rnd):
    img = canvas(TEX, TEX)
    for y in range(TEX):
        for x in range(TEX):
            f = math.cos(x * 2 * math.pi / 8)
            k = 0.3 + 0.7 * max(0.0, f) ** 1.3
            c = mul((0.55, 0.06, 0.08), k + 0.1)
            if x % 8 == 4:
                c = mix(c, OUT, 0.7)                          # deep fold
            img[y][x] = c
    for y in range(0, 4):                                     # gold fringe
        for x in range(TEX):
            img[y][x] = mix(BRASS, HILITE, 0.3) if y == 0 else (BRASS if y < 3 else OUT)
    for x in range(1, TEX, 4):
        img[4][x] = BRASS
        img[5][x] = mul(BRASS, 0.6)
    for x in range(TEX):                                      # torn hem
        for y in range(TEX - rnd.randint(0, 4), TEX):
            img[y][x] = OUT
    return img


def tex_poster(rnd):
    img = canvas(TEX, TEX)
    planks(img, random.Random(3), (0.3, 0.17, 0.08))
    block(img, 4, 2, 28, 30, COPPER)                          # copper frame
    red, black, bone = (0.55, 0.06, 0.04), OUT, (0.8, 0.74, 0.6)
    rect(img, 6, 4, 26, 28, red)
    cx = 16
    for y in range(7, 24):
        for x in range(7, 25):
            dx, dy = (x - cx) / 6.5, (y - 14) / 7.0
            if (dx * dx + dy * dy < 1 and y < 20) or (19 <= y <= 22 and abs(x - cx) <= 4):
                img[y][x] = black
    for side in (-1, 1):
        for i in range(6):
            img[9 - i][cx + side * (5 + i // 2)] = black
            img[10 - i][cx + side * (5 + i // 2)] = black
        for y in (13, 14):
            img[y][cx + side * 3] = FB[2]                     # glowing eyes
            img[y][cx + side * 3 + side] = FB[3]
    for x in range(cx - 3, cx + 4, 2):
        img[20][x] = bone
        img[21][x] = mul(bone, 0.6)
    for y in range(4, 12):                                    # torn corner
        for x in range(26 - (12 - y), 26):
            img[y][x] = mul((0.3, 0.17, 0.08), 0.8)
    stain(img, rnd, (0.15, 0.1, 0.05), 0.4, 8, 0.7)
    return img


def tex_screen(rnd):
    img = canvas(TEX, TEX)
    for y in range(TEX):
        for x in range(TEX):
            img[y][x] = mul((0.5, 0.52, 0.5), 1.0 - 0.35 * y / TEX)
    stain(img, rnd, (0.3, 0.24, 0.12), 0.5, 8, 0.65)
    x = 6
    for y in range(3, 30):
        img[y][x] = OUT
        img[y][x + 1] = (0.15, 0.15, 0.17)
        if y % 3 == 0:
            x += 1
    metal_band(img, 28, 32, COPPER, 0)
    return img


def tex_door(rnd):
    img = canvas(TEX, TEX)
    planks(img, rnd, (0.27, 0.16, 0.08))
    metal_band(img, 4, 9, (0.25, 0.26, 0.3), 5)
    metal_band(img, 22, 27, (0.25, 0.26, 0.3), 5)
    for y in range(13, 19):                                   # iron ring handle
        for x in range(20, 26):
            dx, dy = x - 22.5, y - 15.5
            if 4 <= dx * dx + dy * dy <= 8:
                img[y][x] = (0.4, 0.4, 0.44) if dy < 0 else OUT
    for x in range(TEX):
        img[TEX - 1][x] = OUT
        img[0][x] = OUT
    return img


def tex_mirror(rnd):
    img = canvas(TEX, TEX, (0.16, 0.2, 0.24))
    for _ in range(5):
        ang = rnd.uniform(0, 2 * math.pi)
        for i in range(18):
            x, y = int(20 + math.cos(ang) * i), int(14 + math.sin(ang) * i)
            if 0 <= x < TEX and 0 <= y < TEX:
                img[y][x] = (0.5, 0.56, 0.6)
    metal_band(img, 0, 3, BRASS, 0)
    metal_band(img, 29, 32, BRASS, 0)
    return img


def tex_lamp(rnd):
    """a stone wall with a brass sconce; the flame and its glow on the stone"""
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    stone = (0.34, 0.33, 0.36)
    for row in range(4):
        off = 8 if row & 1 else 0
        for b in range(2):
            block(img, b * 16 + off, row * 8, b * 16 + off + 16, row * 8 + 8, stone, n)
    cx, cy = 16, 12
    for y in range(TEX):                                      # warm glow on the stone
        for x in range(TEX):
            d = math.hypot(x - cx, (y - cy) * 1.2)
            if img[y][x] != OUT and d < 13:
                img[y][x] = mix(img[y][x], (0.85, 0.5, 0.2), 0.55 * (1 - d / 13))
    for y in range(15, 19):
        for x in range(12, 21):
            img[y][x] = BRASS if y == 15 else (mul(BRASS, 0.7) if y < 18 else OUT)
    for y in range(19, 25):
        img[y][16] = mul(BRASS, 0.8)
        img[y][17] = OUT
    for y, xs in ((14, (15, 16, 17)), (13, (15, 16, 17)), (12, (16,)), (11, (16,)), (10, (16,))):
        for x in xs:
            img[y][x] = FB[0] if (x == 16 and y >= 12) else FB[1]
    img[13][14] = img[13][18] = FB[2]
    img[9][16] = FB[2]
    img[8][16] = FB[3]
    return img


# ---- flats -------------------------------------------------------------------

def flat_asphalt(rnd):
    """street cobbles"""
    img = canvas(TEX, TEX, OUT)
    n = vnoise(rnd, TEX, TEX, 4)
    for row in range(4):
        off = 4 if row & 1 else 0
        for b in range(4):
            base = mix((0.24, 0.24, 0.28), (0.3, 0.26, 0.22), rnd.random() * 0.6)
            block(img, b * 8 + off, row * 8, b * 8 + off + 8, row * 8 + 8, base, n, 0.35)
            wrap_put(img, b * 8 + off, row * 8, OUT)          # rounded corners
            wrap_put(img, b * 8 + off + 7, row * 8 + 7, OUT)
    stain(img, rnd, (0.07, 0.06, 0.09), 0.5, 16, 0.68)        # puddles of filth
    return img


def flat_carpet(rnd):
    img = canvas(TEX, TEX)
    for y in range(TEX):
        for x in range(TEX):
            d = abs((x % 16) - 8) + abs((y % 16) - 8)
            img[y][x] = BRASS if d == 6 else (mul(BRASS, 0.5) if d == 7 else ((0.3, 0.04, 0.06) if d < 6 else (0.38, 0.06, 0.07)))
    stain(img, rnd, (0.1, 0.05, 0.03), 0.6, 8, 0.7)
    return img


def flat_tilefloor(rnd):
    """big slate slabs"""
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    for ty in range(2):
        for tx in range(2):
            base = (0.26, 0.27, 0.3) if (tx + ty) % 2 else (0.2, 0.2, 0.23)
            block(img, tx * 16, ty * 16, tx * 16 + 16, ty * 16 + 16, base, n, 0.4)
    for _ in range(3):
        crack(img, rnd, rnd.randrange(TEX), rnd.randrange(TEX), rnd.randint(6, 10), 0.25)
    stain(img, rnd, (0.3, 0.05, 0.04), 0.5, 8, 0.78)
    return img


def flat_plaster(rnd):
    """ceilings: dark boards between heavy beams"""
    img = canvas(TEX, TEX)
    for y in range(TEX):
        for x in range(TEX):
            c = mul((0.2, 0.13, 0.08), 0.9 + 0.15 * math.sin(x * 0.9))
            if y % 8 == 7:
                c = OUT
            img[y][x] = c
    for y in range(TEX):
        for x in range(12, 18):
            img[y][x] = (0.3, 0.19, 0.1) if x == 12 else (OUT if x == 17 else (0.24, 0.15, 0.08))
    return img


def tex_hedge(rnd):
    """clumps of dark leaves, lit from above"""
    img = canvas(TEX, TEX, (0.03, 0.08, 0.04))
    for _ in range(40):
        cx, cy, r = rnd.randrange(TEX), rnd.randrange(TEX), rnd.uniform(2.5, 4.5)
        base = mix((0.12, 0.28, 0.1), (0.2, 0.3, 0.08), rnd.random())
        for y in range(int(cy - r) - 1, int(cy + r) + 2):
            for x in range(int(cx - r) - 1, int(cx + r) + 2):
                d = math.hypot(x - cx, y - cy)
                if d < r:
                    k = 1.25 - 0.6 * ((y - cy + r) / (2 * r))   # lighter on top
                    c = mul(base, k)
                    if d > r - 1 and y > cy:
                        c = OUT
                    wrap_put(img, x, y, c)
    for x in range(TEX):                                         # the hedge thins at its base
        for y in range(TEX - 3, TEX):
            if rnd.random() < 0.5:
                img[y][x] = (0.05, 0.04, 0.03)
    return img


def tex_stone(rnd):
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    for row in range(4):
        off = 8 if row & 1 else 0
        for b in range(2):
            base = mix((0.34, 0.33, 0.36), (0.3, 0.32, 0.26), rnd.random() * 0.6)
            block(img, b * 16 + off, row * 8, b * 16 + off + 16, row * 8 + 8, base, n)
    chip(img, rnd, 4)
    stain(img, rnd, (0.12, 0.2, 0.08), 0.5, 8, 0.66)           # moss
    return img


def flat_grass(rnd):
    img = canvas(TEX, TEX, (0.12, 0.26, 0.08))
    n = vnoise(rnd, TEX, TEX, 8)
    for y in range(TEX):
        for x in range(TEX):
            img[y][x] = mul(img[y][x], 0.75 + 0.5 * n[y][x])
    for _ in range(90):                                          # blades
        x, y = rnd.randrange(TEX), rnd.randrange(TEX)
        wrap_put(img, x, y, (0.28, 0.46, 0.14))
        wrap_put(img, x, y + 1, (0.18, 0.34, 0.1))
    for _ in range(30):
        wrap_put(img, rnd.randrange(TEX), rnd.randrange(TEX), (0.05, 0.1, 0.03))
    stain(img, rnd, (0.26, 0.18, 0.08), 0.7, 16, 0.74)          # trampled dirt
    return img


def flat_water(rnd):
    img = canvas(TEX, TEX)
    n = vnoise(rnd, TEX, TEX, 8)
    for y in range(TEX):
        for x in range(TEX):
            img[y][x] = mul((0.06, 0.18, 0.26), 0.7 + 0.6 * n[y][x])
    for _ in range(26):                                          # ripple glints
        x, y, w = rnd.randrange(TEX), rnd.randrange(TEX), rnd.randint(2, 5)
        for i in range(w):
            wrap_put(img, x + i, y, (0.32, 0.5, 0.58) if i else (0.5, 0.7, 0.75))
            wrap_put(img, x + i, y + 1, (0.03, 0.09, 0.14))
    return img


def skyline():
    """the near parallax layer: rooftops and chimneys; None is transparent"""
    rnd = random.Random(11)
    img = [[None] * SKY_W for _ in range(SKY_H)]
    x = 0
    while x < SKY_W:
        w = rnd.randint(6, 16)
        h = rnd.randint(5, 20)
        roof = rnd.random()
        for xx in range(x, min(SKY_W, x + w)):
            top = SKY_H - h
            if roof < 0.3:                                       # pitched roof
                top -= min(xx - x, x + w - 1 - xx) // 2
            for y in range(max(0, top), SKY_H):
                c = (0.2, 0.22, 0.3) if xx > x else (0.3, 0.32, 0.4)
                if (xx - x) % 3 == 1 and (y - top) % 3 == 2 and rnd.random() < 0.25:
                    c = (0.08, 0.08, 0.14)
                img[y][xx] = c
        if rnd.random() < 0.4:
            cx = x + rnd.randrange(w)
            for y in range(max(0, SKY_H - h - rnd.randint(2, 6)), SKY_H - h):
                if cx < SKY_W:
                    img[y][cx] = (0.2, 0.22, 0.3)
        x += w
    return img


def sky():
    """the far parallax layer: grey and white cloud with blue between"""
    rnd = random.Random(7)
    img = canvas(SKY_W, SKY_H)
    n = vnoise(rnd, SKY_W, SKY_H, 16)
    m = vnoise(rnd, SKY_W, SKY_H, 4)
    for y in range(SKY_H):
        for x in range(SKY_W):
            v = 0.7 * n[y][x] + 0.3 * m[y][x]
            c = mix((0.25, 0.38, 0.85), (0.45, 0.55, 0.85), y / SKY_H)
            if v > 0.4:
                c = (0.5, 0.55, 0.72)
            if v > 0.47:
                c = (0.72, 0.74, 0.82)
            if v > 0.55:
                c = (0.92, 0.92, 0.95)
            if v > 0.47 and m[y][x] < 0.35:
                c = mul(c, 0.75)                                 # shaded undersides
            img[y][x] = c
    return img


def skyline_bytes():
    img = skyline()
    return skyline_raw(half(img) if TRIM else img)


def skyline_raw(img):
    out = []
    for x in range(len(img[0])):
        for y in range(len(img)):
            c = img[y][x]
            v = 0 if c is None else px(c, x, y, False)
            if c is not None and v == 0:
                v = OUTLINE_CODE
            out.append(v)
    return bytes(out)


# ---- fighters ------------------------------------------------------------------

K0, K1, K2 = ('key', 0), ('key', 1), ('key', 2)              # team colour, bright..dark
# exact RGB332 greys, so plates stay flat metal instead of dithering to camo
STEEL = (3 / 7, 3 / 7, 1 / 3)
DARKSTEEL = (2 / 7, 2 / 7, 1 / 3)
SUIT = (1 / 7, 1 / 7, 1 / 3)
LEATHER = (0.3, 0.19, 0.09)


def plate(img, x0, y0, x1, y1, base, round_corners=False):
    """an armour plate: lit from the top left, shadowed bottom right"""
    for y in range(y0, y1):
        for x in range(x0, x1):
            if round_corners and (x in (x0, x1 - 1)) and (y in (y0, y1 - 1)):
                continue
            c = base
            if y == y0 or x == x0:
                c = mix(base, (1, 1, 1), 0.3)
            elif y == y1 - 1 or x == x1 - 1:
                c = mul(base, 0.5)
            img[y][x] = c


# Hand-drawn 24x40 templates. Legend:
#   H h hair         S s d skin, shadow, features    A B C team colour (bright..dark)
#   V v vest plates  P p shoulder/knee plates, highlight
#   T shirt          L l leather, dark                M brass buckle
#   K k trousers     O o boots, highlight             G g gun, highlight
LEGS = [
    "......LLMLLLLLLMLL......",
    "......lLLlLLLLlLLl......",
    "......KKKKKkkKKKKK......",
    "......KKKKk..kKKKK......",
    "......KKKKk..kKKKK......",
    "......KKKKk..kKKKK......",
    "......KKKKk..kKKKK......",
    "......pPPPv..pPPPv......",
    "......PPBPv..PPBPv......",
    "......vvvvv..vvvvv......",
    "......KKKKk..kKKKK......",
    "......KKKKk..kKKKK......",
    "......KKKKk..kKKKK......",
    "......kKKKk..kKKKk......",
    "......oOOOO..OOOOo......",
    "......OOOOO..OOOOO......",
    ".....oOOOOO..OOOOOo.....",
    ".....OOOOOO..OOOOOO.....",
    ".....llllll..llllll.....",
    "........................",
]

FRONT = [
    "........pPPPPPPP........",
    ".......pPAAAAAAPV.......",
    ".......PVVVVVVVVv.......",
    ".......VfFFFFFFFV.......",
    ".......VFfEFFEFFV.......",
    ".......VFFfFFFFFV.......",
    ".......VFFFfFFFFV.......",
    ".......vVVVVVVVVv.......",
    ".........sdddds.........",
    "..........sssS..........",
    ".....pPPVVVVVVVVPPp.....",
    "....SPPPVvBBBBvVPPPS....",
    "....SsBBVvAAAAvVBBsS....",
    "....SsS.VVVVVVVV.SsS....",
    "...SSs..VpVVVVpV..sSS...",
    "...SSs..VVVVVVVV..sSS...",
    "...Ss..GGGGGGGGGGgg.sS..",
    "...LlSGGGGGGGGGGGGSlL...",
    "...Ll.vVVVVVVVVVVv.lL...",
    "......vVVVVVVVVVv.......",
] + LEGS

BACK = [
    "........pPPPPPPP........",
    ".......pPAAAAAAPV.......",
    ".......PVVVVVVVVv.......",
    ".......VVVVVVVVVv.......",
    ".......VVPVVVVVVv.......",
    ".......VVVVVVVVVv.......",
    ".......VVVVVVVVVv.......",
    ".......vVVVVVVVVv.......",
    ".........sssSss.........",
    "..........sssS..........",
    ".....pPPVVVVVVVVPPp.....",
    "....SPPPVVVVVVVVPPPS....",
    "....SsBBVAAAAAAVBBsS....",
    "....SsS.VVVVVVVV.SsS....",
    "...SSs..VvVVVVvV..sSS...",
    "...SSs..VVVVVVVV..sSS...",
    "...Ss...VVVVVVVV...sS...",
    "...Ll...vVVVVVVv...lLG..",
    "...Ll..vVVVVVVVVv..lLG..",
    "......vVVVVVVVVVv....G..",
] + LEGS

SIDE = [
    ".......pPPPPPP..........",
    "......pPPAAAAAP.........",
    "......PVVVVVVVVv........",
    "......VVVVVfFFFW........",
    "......VVVVFFEFFFW.......",
    "......VVVVFfFFFFW.......",
    "......VVVVVFFfFW........",
    "......vVVVVVVVVv........",
    "........ssSSSs..........",
    "..........sSSs..........",
    ".........PPPVVV.........",
    "........pPPPVVVV........",
    "........PBBBVVVVv.......",
    ".........VVVVVVVv.......",
    ".........VVVSSSSSL......",
    ".........VVVVsSSLGGGGGGG",
    "........SSLGGGGGGGGGggGG",
    "........sLLVVVVvGG......",
    ".........vVVVVVv........",
    ".........vVVVVVv........",
    ".........LLMLLLL........",
    ".........lLLLLLl........",
    ".........KKKKKKk........",
    "........KKKk.KKKk.......",
    "........KKKk..KKKk......",
    ".......KKKk...KKKk......",
    ".......KKKk....KKKk.....",
    ".......PPPv....PPPv.....",
    ".......BPPv....PBPv.....",
    "......KKKk......KKKk....",
    "......KKKk......KKKk....",
    "......KKKk......KKKk....",
    "......kKKk......kKKk....",
    "......OOOO......OOOOo...",
    ".....OOOOOO.....OOOOOOo.",
    ".....llllll.....lllllll.",
    "........................",
    "........................",
    "........................",
    "........................",
]

PAL_HUMAN = {
    'H': (0.2, 0.12, 0.06), 'h': (0.36, 0.22, 0.1),
    'S': (0.8, 0.55, 0.38), 's': (0.56, 0.34, 0.22), 'd': (0.28, 0.14, 0.08),
    'V': (2 / 7, 2 / 7, 1 / 3), 'v': (1 / 7, 1 / 7, 1 / 3),
    'P': (3 / 7, 3 / 7, 1 / 3), 'p': (5 / 7, 5 / 7, 2 / 3),
    'T': (0.24, 0.27, 0.16), 'L': (0.36, 0.22, 0.1), 'l': (0.18, 0.1, 0.05),
    'M': (0.75, 0.58, 0.25), 'K': (0.26, 0.25, 0.2), 'k': (0.13, 0.12, 0.1),
    'O': (0.14, 0.1, 0.07), 'o': (0.32, 0.22, 0.14),
    'G': (0.15, 0.15, 0.18), 'g': (0.4, 0.4, 0.45),
    'F': (0.3, 0.3, 0.4), 'E': (0.08, 0.08, 0.15), 'f': (0.75, 0.82, 0.88),   # face shield
    'W': (0.1, 0.1, 0.2),
    'A': ('key', 0), 'B': ('key', 1), 'C': ('key', 2),
}


def fighter(rot, rnd):
    """0 front, 1 facing right, 2 back, 3 facing left (mirror of 1)"""
    if rot == 3:
        return [row[::-1] for row in fighter(1, rnd)]
    t = {0: FRONT, 1: SIDE, 2: BACK}[rot]
    assert len(t) == SPR_H and all(len(r) == SPR_W for r in t), rot
    last = max(y for y, r in enumerate(t) if r.strip('.'))
    shift = (SPR_H - 2) - last                                 # stand every frame on the same row
    img = [[None] * SPR_W for _ in range(SPR_H)]
    for y, row in enumerate(t):
        for x, ch in enumerate(row):
            if ch != '.' and 0 <= y + shift < SPR_H:
                img[y + shift][x] = PAL_HUMAN[ch]
    return img


def fighter_bytes(img):
    out = []
    for y in range(SPR_H):
        for x in range(SPR_W):
            c = img[y][x]
            if c is None:
                v = 0
            elif c[0] == 'key':
                v = KEYS[c[1]]
            else:
                v = q(c, x, y, False)
                if v == 0 or v in KEYS:
                    v |= 1 << 2                                # keep clear of keys and 0
            out.append(v)
    return outline(out, SPR_W, SPR_H)


def outline(pix, w, h):
    """a navy outline around the opaque shape, so it reads against any wall"""
    res = list(pix)
    for y in range(h):
        for x in range(w):
            if pix[y * w + x]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and pix[yy * w + xx] not in (0, OUTLINE_CODE):
                    res[y * w + x] = OUTLINE_CODE
                    break
    return res


OUTLINE_CODE = 0x01                                            # rgb(0, 0, 1): deep navy


WPN_W, WPN_H = 40, 40
WPN_HEAD = 8                                                    # rows above the muzzle for the flash
FLASH_LIFT = 6                                                  # the flash frame is drawn this much higher


WEAPONS = ['knife', 'shotgun', 'coachgun', 'smg', 'plasma', 'launcher', 'cannon']
PLASMA = [(1.0, 1.0, 1.0), (0.6, 0.95, 1.0), (0.25, 0.8, 1.0), (0.15, 0.45, 1.0), (0.1, 0.2, 0.7)]
GUNMETAL = (2 / 7, 2 / 7, 1 / 3)
BLUED = (0.3, 0.27, 0.28)
WALNUT = (0.42, 0.22, 0.1)
GLOVE = (0.3, 0.19, 0.09)


def cyl_row(img, y, x0, x1, base, hot=0.32, edge=True):
    """one row of a lit cylinder: bright stripe left of centre, dark edges"""
    w = x1 - x0
    for x in range(max(0, x0), min(WPN_W, x1)):
        t = (x - x0 + 0.5) / w
        k = 0.4 + 1.0 * math.exp(-((t - hot) / 0.14) ** 2) + 0.3 * (1 - abs(t - 0.5) * 2)
        img[y][x] = mul(base, k)
    if edge:
        for x in (x0, x1 - 1):
            if 0 <= x < WPN_W:
                img[y][x] = OUT


def bore(img, cx, cy, rx, ry, rim):
    """a muzzle seen end-on: a lit rim around a dark hole"""
    for y in range(int(cy - ry - 1), int(cy + ry + 2)):
        for x in range(int(cx - rx - 1), int(cx + rx + 2)):
            if not (0 <= x < WPN_W and 0 <= y < WPN_H):
                continue
            d = math.hypot((x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry)
            if d < 0.55:
                img[y][x] = (0.06, 0.03, 0.03)
            elif d < 1.0:
                img[y][x] = mix(rim, HILITE, 0.4) if y + 0.5 < cy else mul(rim, 0.6)


def gloved_hand(img, x0, y0, w, h, side):
    """fingers wrapped round a grip, knuckles toward the viewer's side"""
    for y in range(y0, min(WPN_H, y0 + h)):
        for x in range(x0, x0 + w):
            if not 0 <= x < WPN_W:
                continue
            k = (y - y0) % 3
            c = GLOVE if k else mix(GLOVE, HILITE, 0.25)             # knuckle ridges
            if (x == x0 and side < 0) or (x == x0 + w - 1 and side > 0):
                c = mul(GLOVE, 0.55)
            img[y][x] = c


def wpn_shotgun():
    """pump gun: one barrel, a grooved walnut pump, a dark receiver"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx, top = WPN_W // 2, WPN_HEAD + 2
    for y in range(top, WPN_H):
        h = 2 + (y - top) * 3 // (WPN_H - top)
        cyl_row(img, y, cx - h, cx + h + 1, GUNMETAL)
    for y in range(20, 31):                                    # the pump
        h = 5 + (y - 20) // 4
        cyl_row(img, y, cx - h, cx + h + 1, WALNUT, 0.35)
        if y % 2 == 0:
            for x in range(cx - h + 1, cx + h):
                img[y][x] = mul(img[y][x], 0.55)               # grooves
    for y in range(31, WPN_H):                                 # receiver
        h = 6 + (y - 31) // 3
        cyl_row(img, y, cx - h, cx + h + 1, BLUED, 0.3)
    for y in range(33, 37):                                    # ejection port
        for x in range(cx + 3, cx + 6):
            img[y][x] = (0.05, 0.04, 0.06)
    bore(img, cx + 0.5, top + 0.5, 2.6, 1.8, GUNMETAL)
    img[top - 1][cx] = mix(BRASS, HILITE, 0.6)                 # bead sight
    gloved_hand(img, cx - 9, 23, 4, 8, -1)
    return img


def wpn_coachgun():
    """side-by-side double: two long barrels, a walnut forend, outside hammers"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx, top = WPN_W / 2, WPN_HEAD + 2
    for y in range(top, WPN_H):
        t = (y - top) / (WPN_H - top)
        sep, h = 2.6 + 2.6 * t, 2.2 + 2.2 * t
        for sgn in (-1, 1):
            c = cx + sgn * sep
            cyl_row(img, y, int(c - h), int(c + h + 1), BLUED, 0.3)
        img[y][int(cx)] = mix(BRASS, HILITE, 0.3) if y % 3 else BRASS   # rib
    for y in range(24, 34):                                    # forend
        t = (y - top) / (WPN_H - top)
        h = int(2.6 + 2.6 * t + 2.2 + 2.2 * t + 2)
        cyl_row(img, y, int(cx) - h, int(cx) + h + 1, WALNUT, 0.35)
        if y in (27, 30):
            for x in range(int(cx) - h + 2, int(cx) + h - 1, 2):
                img[y][x] = mul(WALNUT, 0.5)                   # checkering
    for y in range(34, WPN_H):                                 # action
        h = 10 + (y - 34) // 3
        cyl_row(img, y, int(cx) - h, int(cx) + h + 1, GUNMETAL, 0.3)
    for sgn in (-1, 1):                                        # hammers
        hx = int(cx) + sgn * 8
        for y in range(29, 35):
            for x in (hx, hx + sgn):
                img[y][x] = STEEL if y < 31 else GUNMETAL
        img[29][hx] = HILITE
    for sgn in (-1, 1):
        bore(img, cx + sgn * 2.6, top + 0.5, 2.3, 1.6, BLUED)
    return img


def wpn_smg():
    """compact 9mm: hooded front sight, slotted barrel shroud, cocking tube,
    boxy receiver"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx, top = WPN_W // 2, WPN_HEAD + 4
    for y in range(top, 25):                                   # barrel shroud
        h = 3 + (y - top) // 7
        cyl_row(img, y, cx - h, cx + h + 1, GUNMETAL)
        if (y - top) % 4 in (1, 2):
            img[y][cx] = (0.05, 0.04, 0.06)                    # vent slots
            img[y][cx + 1] = (0.05, 0.04, 0.06)
    for y in range(top + 2, 25):                               # cocking tube on the left
        cyl_row(img, y, cx - 7, cx - 4, STEEL, 0.4)
    for y in range(25, WPN_H):                                 # receiver with a top rail
        h = 5 + (y - 25) // 5
        cyl_row(img, y, cx - h, cx + h + 1, GUNMETAL, 0.3)
        img[y][cx] = OUT if y % 2 else STEEL
        img[y][cx + 1] = OUT if y % 2 else DARKSTEEL
    for y in range(34, 38):                                    # rear sight drum
        for x in range(cx - 2, cx + 3):
            img[y][x] = STEEL if y == 34 else DARKSTEEL
    for y in range(top - 4, top + 1):                          # front sight hood
        for x in range(cx - 4, cx + 5):
            d = math.hypot((x - cx) / 4, (y - (top - 2)) / 2.5)
            if 0.7 < d < 1.15:
                img[y][x] = STEEL if y < top - 2 else GUNMETAL
    img[top - 2][cx] = STEEL                                   # sight post
    img[top - 1][cx] = GUNMETAL
    gloved_hand(img, cx + 5, 20, 5, 8, 1)
    return img


def wpn_cannon():
    """the particle cannon: a heavy gunmetal housing wrapped in copper coils,
    a white-hot core showing through a slot, an orb held between two prongs"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx, top = WPN_W // 2, WPN_HEAD + 6
    for y in range(top, WPN_H):
        h = 8 + (y - top) * 6 // (WPN_H - top)
        cyl_row(img, y, cx - h, cx + h + 1, GUNMETAL, 0.3)
    for y0 in range(top + 3, WPN_H - 2, 6):                    # coils
        for y in (y0, y0 + 1):
            h = 9 + (y - top) * 6 // (WPN_H - top)
            cyl_row(img, y, cx - h, cx + h + 1, COPPER if y == y0 else mul(COPPER, 0.7), 0.3)
    for y in range(top, WPN_H):                                # the core, through a slot
        if img[y][cx] is not None and (y - top - 3) % 6 > 1:
            img[y][cx - 1] = FB[1]
            img[y][cx] = FB[0]
            img[y][cx + 1] = FB[1]
    for y in range(WPN_H - 12, WPN_H):                         # side fins
        for sgn in (-1, 1):
            h = 8 + (y - top) * 6 // (WPN_H - top)
            for k in range(1, 4):
                x = cx + sgn * (h + k)
                if 0 <= x < WPN_W:
                    img[y][x] = mul(DARKSTEEL, 0.8) if k < 3 else OUT
    for sgn in (-1, 1):                                        # prongs
        for y in range(WPN_HEAD - 1, top + 2):
            x = cx + sgn * (5 + (top + 2 - y) // 4)
            img[y][x] = STEEL if sgn < 0 else DARKSTEEL
            img[y][x + sgn] = OUT
    for y in range(WPN_HEAD, top + 2):                         # the orb
        for x in range(cx - 4, cx + 5):
            d = math.hypot(x - cx, (y - (WPN_HEAD + 3)) * 1.1)
            if d < 1.6:
                img[y][x] = FB[0]
            elif d < 3.0:
                img[y][x] = FB[1]
    return img


def blade(img, base, tip, width, steel=STEEL):
    """a clip-point blade from base to tip: a bright edge on one side, a
    darker spine and a fuller groove on the other"""
    bx, by = base
    ax, ay = tip[0] - bx, tip[1] - by
    ln = math.hypot(ax, ay)
    ux, uy = ax / ln, ay / ln
    for y in range(WPN_H):
        for x in range(WPN_W):
            px_, py_ = x + 0.5 - bx, y + 0.5 - by
            t = (px_ * ux + py_ * uy) / ln                     # 0 base .. 1 tip
            p = px_ * -uy + py_ * ux                            # across the blade
            if not 0 <= t <= 1:
                continue
            spine = width * (1 - max(0, t - 0.7) / 0.3 * 0.9)   # the clip toward the tip
            edge = width * (1 - t ** 3)
            if -spine <= p <= edge:
                if p > edge - 1:
                    c = HILITE                                  # honed edge
                elif p < -spine + 1:
                    c = mul(steel, 0.55)                        # spine
                elif 0.12 < t < 0.6 and abs(p + spine * 0.35) < 0.6:
                    c = mul(steel, 0.45)                        # fuller
                else:
                    c = mix(steel, HILITE, 0.25 + 0.3 * (p / max(edge, 0.1)))
                img[y][x] = c


def fist(img, x0, y0, tilt=0):
    """a gloved right fist round a grip, seen from behind the hand: four
    knuckles along the top, finger joints below, the thumb over the
    index finger, an armoured cuff at the wrist. tilt shifts each row
    right by tilt/8 pixels, leaning the hand."""
    def put(x, y, c):
        x = int(x + (y - y0) * tilt / 8)
        if 0 <= x < WPN_W and 0 <= y < WPN_H:
            img[y][x] = c
    for y in range(y0, y0 + 10):                               # fingers
        for x in range(x0, x0 + 13):
            r = y - y0
            c = GLOVE
            if r % 3 == 2:
                c = mul(GLOVE, 0.5)                             # joint creases
            if x == x0 + 12:
                c = mul(GLOVE, 0.6)
            put(x, y, c)
    for k in range(4):                                         # knuckles
        for x in range(x0 + 1 + 3 * k, x0 + 3 + 3 * k):
            put(x, y0 - 1, mix(GLOVE, HILITE, 0.35))
    for y in range(y0 + 1, y0 + 6):                            # thumb across the front
        for x in range(x0 - 2, x0 + 5 - (y - y0) // 2):
            put(x, y, mix(GLOVE, HILITE, 0.15) if y < y0 + 3 else GLOVE)
        put(x0 - 2, y, mul(GLOVE, 0.55))
    for y in range(y0 + 10, WPN_H):                            # cuff
        for x in range(x0 - 1, x0 + 15):
            put(x, y, STEEL if y == y0 + 10 else DARKSTEEL)


def guard(img, cx, cy, ux, uy, half):
    """a crossguard across the blade axis (ux, uy)"""
    for k in range(-half, half + 1):
        for w in (0, 1):
            x = int(round(cx - uy * k + ux * w))
            y = int(round(cy + ux * k + uy * w))
            if 0 <= x < WPN_W and 0 <= y < WPN_H:
                img[y][x] = BRASS if w == 0 else mul(BRASS, 0.55)


def wpn_knife():
    """a heavy combat knife held point-up in the right fist"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    base, tip = (26, 25), (11, 1)
    blade(img, base, tip, 4.4)
    ln = math.hypot(tip[0] - base[0], tip[1] - base[1])
    guard(img, base[0], base[1], (tip[0] - base[0]) / ln, (tip[1] - base[1]) / ln, 6)
    fist(img, 23, 28, tilt=2)
    return img


def wpn_knife_swing():
    """mid-slash: the blade swept across to the left, nearly flat"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    base, tip = (24, 25), (1, 14)
    for k, y0 in enumerate((19, 23)):                          # motion streaks
        for x in range(3 + 5 * k, 22):
            if (x + k) % 3:
                img[y0 + k][x] = mul(STEEL, 0.5)
    blade(img, base, tip, 4.6)
    ln = math.hypot(tip[0] - base[0], tip[1] - base[1])
    guard(img, base[0], base[1], (tip[0] - base[0]) / ln, (tip[1] - base[1]) / ln, 6)
    fist(img, 22, 28, tilt=-3)
    return img


def wpn_plasma():
    """plasma gun: an angular housing, a ring emitter at the muzzle, a
    glowing cell down its back"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx, top = WPN_W // 2, WPN_HEAD + 3
    for y in range(top + 3, WPN_H):                            # housing: flat top, chamfered sides
        h = 4 + (y - top) * 6 // (WPN_H - top)
        for x in range(cx - h, cx + h + 1):
            side = abs(x - cx) >= h - 1
            img[y][x] = mul(GUNMETAL, 0.55) if side else mix(GUNMETAL, HILITE, 0.08)
        img[y][cx - h] = img[y][cx + h] = OUT
    for y in range(top + 6, WPN_H - 4):                        # the cell, in a slot along the top
        if (y - top) % 5 != 0:
            img[y][cx] = PLASMA[1]
            img[y][cx - 1] = PLASMA[2]
            img[y][cx + 1] = PLASMA[3]
    for y in range(top, top + 6):                              # ring emitter
        for x in range(cx - 7, cx + 8):
            d = math.hypot((x + 0.5 - cx - 0.5) / 6, (y + 0.5 - top - 2.5) / 2.8)
            if 0.55 < d < 1.0:
                img[y][x] = STEEL if y < top + 2.5 else DARKSTEEL
            elif d <= 0.55:
                img[y][x] = PLASMA[2] if d > 0.3 else PLASMA[0]
    for y in range(WPN_H - 12, WPN_H):                         # side vents
        for sgn in (-1, 1):
            x = cx + sgn * (5 + (y - top) * 6 // (WPN_H - top))
            if (y % 3) and 0 <= x < WPN_W:
                img[y][x] = PLASMA[3]
    return img


def wpn_launcher():
    """first-person view: a riveted copper rocket tube held low and pointing
    into the screen, widening toward the viewer"""
    img = [[None] * WPN_W for _ in range(WPN_H)]
    cx = WPN_W // 2
    top = 3 + WPN_HEAD

    def half(y):
        return 7 + (y - top) * (y - top) * 10 // ((WPN_H - top) ** 2)

    def cyl(y, x0, x1, base, hot=0.32):
        w = x1 - x0
        for x in range(x0, x1):
            t = (x - x0 + 0.5) / w
            k = 0.4 + 1.0 * math.exp(-((t - hot) / 0.14) ** 2) + 0.3 * (1 - abs(t - 0.5) * 2)
            img[y][x] = mul(base, k)
        img[y][x0] = OUT
        img[y][x1 - 1] = OUT

    for y in range(top, WPN_H):                                # copper body
        h = half(y)
        cyl(y, cx - h, cx + h, COPPER)
    for y0 in (8, 19):                                         # iron bands with rivets
        for y in range(y0, y0 + 3):
            h = half(y) + 1
            cyl(y, cx - h, cx + h, DARKSTEEL if y != y0 + 1 else STEEL, 0.3)
        for x in range(cx - half(y0) + 2, cx + half(y0) - 1, 4):
            img[y0 + 1][x] = mix(BRASS, HILITE, 0.6)
    for vy, r in ((14, 1.6), (26, 2.2)):                       # vent holes along the top line
        for y in range(vy - 3, vy + 4):
            for x in range(cx - 4, cx + 5):
                d = math.hypot((x - cx + 1) / 1.2, y - vy)
                if d < r:
                    img[y][x] = (0.08, 0.04, 0.04)
                elif d < r + 1 and y < vy:
                    img[y][x] = mul(COPPER, 0.35)              # the lip shades the hole
                elif d < r + 1:
                    img[y][x] = mix(COPPER, HILITE, 0.5)
    for y in range(WPN_HEAD, top + 4):                         # the muzzle, seen end-on
        for x in range(cx - 9, cx + 9):
            dx, dy = (x - cx + 0.5) / 8.5, (y - 3 - WPN_HEAD) / 3.2
            d = math.hypot(dx, dy)
            if d < 0.62:
                img[y][x] = OUT if dy > -0.3 else (0.08, 0.04, 0.04)   # bore
            elif d < 0.8:
                img[y][x] = mix(COPPER, HILITE, 0.45) if dy < 0 else mul(COPPER, 0.6)
            elif d < 1.0:
                img[y][x] = mul(DARKSTEEL, 1.2 if dy < 0 else 0.7)
    img[top + 1][cx + 6] = FB[2]                               # glowing sight
    img[top + 2][cx + 6] = FB[3]
    return img


# muzzles: (centre x, centre y, flash half-width, half-height, tongues, seed)
FLASHES = {
    'knife':    [],
    'plasma':   [(20.5, WPN_HEAD + 5.5, 9, 8, 9, 12)],
    'shotgun':  [(20.5, WPN_HEAD + 2.5, 11, 9, 9, 3)],
    'coachgun': [(17.9, WPN_HEAD + 2.5, 11, 10, 8, 5), (23.1, WPN_HEAD + 2.5, 11, 10, 8, 6)],
    'smg':      [(20.5, WPN_HEAD + 4.0, 9, 9, 7, 8)],
    'launcher': [(20.0, WPN_HEAD + 3.5, 14, 11, 11, 21)],
    'cannon':   [(20.5, WPN_HEAD + 3.0, 15, 9, 14, 9)],
}


def weapon():
    """every weapon as two frames, side by side: the weapon (shaded by the
    room) and its muzzle flash (drawn unshaded over it)"""
    frames = []
    for n in WEAPONS:
        img = globals()['wpn_' + n]()
        frames.append(outline(img_bytes(img, WPN_W, WPN_H), WPN_W, WPN_H))
        if n == 'knife':                                       # the knife's second frame is its slash
            frames.append(outline(img_bytes(wpn_knife_swing(), WPN_W, WPN_H), WPN_W, WPN_H))
            continue
        fl = [[None] * WPN_W for _ in range(WPN_H)]
        for f in FLASHES[n]:
            muzzle_flash(fl, *f, pal={'cannon': 'white', 'plasma': 'plasma'}.get(n, 'fire'))
        frames.append(img_bytes(fl, WPN_W, WPN_H))
    out = []
    for y in range(WPN_H):
        for f in frames:
            out += f[y * WPN_W:(y + 1) * WPN_W]
    return bytes(out)


def img_bytes(img, w, h):
    pix = []
    for y in range(h):
        for x in range(w):
            c = img[y][x]
            if c is None:
                v = 0
            else:
                v = px(c, x, y, False)
                if v == 0:
                    v = OUTLINE_CODE
            pix.append(v)
    return pix


FIRE = [(1.0, 1.0, 0.85), (1.0, 0.92, 0.4), (1.0, 0.7, 0.15), (0.92, 0.38, 0.06),
        (0.62, 0.14, 0.04), (0.3, 0.06, 0.04)]


def fire(t):
    """t 0 = white-hot .. 1 = dark ember"""
    t = min(max(t, 0.0), 0.999) * (len(FIRE) - 1)
    i = int(t)
    return mix(FIRE[i], FIRE[i + 1], t - i)


def muzzle_flash(img, cx, my, sx, sy, n, seed, pal='fire'):
    """a ring of flame tongues bursting from the muzzle at (cx, my) of the
    weapon frame, away from the viewer: the burst is centred a little beyond
    the muzzle and nothing is drawn below it. The flash frame is drawn
    FLASH_LIFT rows higher, so rows here are shifted down by that much.
    pal: 'fire', 'white' (an energy discharge, white-hot to the tips) or
    'plasma' (cyan)"""
    rnd = random.Random(seed)
    my += FLASH_LIFT
    cy = my - 2.5
    tongues = [(a, rnd.uniform(0.7, 1.0)) for a in
               [math.pi * (-0.05 + 1.1 * k / (n - 1)) for k in range(n)]]
    for y in range(0, min(WPN_H, int(my) + 1)):
        for x in range(WPN_W):
            dx, dy = (x + 0.5 - cx) / sx, (y + 0.5 - cy) / sy
            d = math.hypot(dx, dy)
            ang = math.atan2(-dy, dx)
            reach = 0.45
            for a, l in tongues:
                da = abs(ang - a)
                if da < 0.3:
                    reach = max(reach, l * (1 - 0.6 * da / 0.3))
            if dy > 0:
                reach = min(reach, 0.6)
            if d < reach:
                t = d / reach
                if pal == 'plasma':
                    img[y][x] = PLASMA[min(4, int(t * 4.2))]
                    continue
                img[y][x] = fire(t * (0.45 if pal == 'white' else 0.95))
                if pal == 'white' and t > 0.8:
                    img[y][x] = FB[1]


def puff(rnd, stage):
    """one clumpy fireball or smoke ball; stage 0 white-hot .. 5 thin smoke"""
    n = FXS
    img = [[None] * n for _ in range(n)]
    blobs = [(n / 2, n / 2 + 0.5, 3.6)]
    for k in range(8):
        a = 2 * math.pi * k / 8 + rnd.uniform(-0.3, 0.3)
        r = rnd.uniform(3.4, 4.6)
        blobs.append((n / 2 + math.cos(a) * r, n / 2 + 0.5 + math.sin(a) * r, rnd.uniform(2.0, 3.1)))
    for y in range(n):
        for x in range(n):
            best = None
            for bx, by, br in blobs:
                d = math.hypot(x + 0.5 - bx, y + 0.5 - by) / br
                if d < 1 and (best is None or d < best[0]):
                    best = (d, (x + 0.5 - bx) / br, (y + 0.5 - by) / br)
            if best is None:
                continue
            d, ux, uy = best
            light = 0.5 - 0.5 * (ux + uy) * 0.7                  # lit from the upper left
            core = math.hypot(x + 0.5 - n / 2, y + 0.5 - n / 2) / (n / 2)
            if stage <= 3:
                t = [-0.12, 0.12, 0.34, 0.56][stage] + core * 0.3 + (1 - light) * 0.22 + d * 0.12
                c = fire(t)
                if stage >= 2 and d > 0.82 and uy > 0:
                    c = fire(min(1, t + 0.3))                    # dark rims underneath
                if stage == 3 and rnd.random() < 0.25:
                    c = mix(c, (0.25, 0.24, 0.12), 0.7)          # smoke breaking through
            else:
                base = (0.36, 0.36, 0.2) if stage == 4 else (0.22, 0.22, 0.16)
                c = mul(base, 0.6 + 0.8 * light)
                if stage == 5 and (x + y) % 2 and d > 0.4:
                    continue                                     # thinning: dithered holes
                if stage == 4 and core < 0.3 and rnd.random() < 0.3:
                    c = FIRE[3]                                  # embers inside
            img[y][x] = c
    return img


def spark():
    n = FXS
    img = [[None] * n for _ in range(n)]
    for y in range(n):
        for x in range(n):
            dx, dy = abs(x + 0.5 - n / 2), abs(y + 0.5 - n / 2)
            d = dx + dy
            if d < 6 and (dx < 1.2 or dy < 1.2 or d < 3.5):
                img[y][x] = fire(d / 7)
    return img


def rocket():
    """seen from any side: a hot core in a flame halo"""
    n = FXS
    img = [[None] * n for _ in range(n)]
    for y in range(n):
        for x in range(n):
            d = math.hypot(x + 0.5 - n / 2, y + 0.5 - n / 2)
            if d < 7.5:
                img[y][x] = fire(d / 8 * (0.8 + 0.2 * ((x * 7 + y * 3) % 4) / 3))
    return img


def bead():
    """a particle-cannon bead: a white-hot core in a pale yellow ring"""
    n = FXS
    img = [[None] * n for _ in range(n)]
    for y in range(n):
        for x in range(n):
            d = math.hypot(x + 0.5 - n / 2, y + 0.5 - n / 2)
            if d < 3:
                img[y][x] = FIRE[0]
            elif d < 5.5:
                img[y][x] = FIRE[1]
            elif d < 7.5 and (x + y) % 2:
                img[y][x] = FIRE[2]
    return img


def plasma_orb():
    """a plasma bolt: white core, cyan body, a dithered blue fringe"""
    n = FXS
    img = [[None] * n for _ in range(n)]
    for y in range(n):
        for x in range(n):
            d = math.hypot(x + 0.5 - n / 2, y + 0.5 - n / 2)
            if d < 3.5:
                img[y][x] = PLASMA[0]
            elif d < 5:
                img[y][x] = PLASMA[1]
            elif d < 6:
                img[y][x] = PLASMA[2]
            elif d < 7.5 and (x + y) % 2:
                img[y][x] = PLASMA[3]
    return img


def plasma_spark():
    n = FXS
    img = [[None] * n for _ in range(n)]
    for y in range(n):
        for x in range(n):
            dx, dy = abs(x + 0.5 - n / 2), abs(y + 0.5 - n / 2)
            if dx + dy < 7 and (dx < 1.2 or dy < 1.2 or dx + dy < 3):
                img[y][x] = PLASMA[min(4, int((dx + dy) / 1.8))]
    return img


def beam_tex():
    """the particle cannon's beam: 4 columns of 16, hottest first, each a
    cross-section from edge to edge (0 = transparent)"""
    cols = []
    for k in range(4):
        col = []
        for v in range(16):
            p = abs(v + 0.5 - 8) / 8 + k * 0.12               # 0 centre .. 1 edge, cooler as it fades
            if p < 0.25:
                c = FIRE[0]
            elif p < 0.5:
                c = FIRE[1]
            elif p < 0.75:
                c = FIRE[2]
            elif p < 0.95:
                c = FIRE[3]
            else:
                col.append(0)
                continue
            col.append(px(c, 0, v, False) or OUTLINE_CODE)
        cols += col
    return bytes(cols)


FXS = 16
FX_FRAMES = 11


def fx_sheet():
    """FX_FRAMES frames of FXS x FXS, side by side: puffs 0..5, spark, rocket"""
    rnd = random.Random(31)
    frames = [puff(random.Random(40 + i), i) for i in range(6)] + [spark(), rocket(), bead(), plasma_orb(), plasma_spark()]
    out = [0] * (FXS * FX_FRAMES * FXS)
    for f, img in enumerate(frames):
        b = img_bytes(img, FXS, FXS)
        for y in range(FXS):
            for x in range(FXS):
                out[y * FXS * FX_FRAMES + f * FXS + x] = b[y * FXS + x]
    return bytes(out)





# ---- light tables --------------------------------------------------------------

def shade_level(c, i):
    """light level i: darker, and shadows turn toward navy while lit areas
    stay warm"""
    k = (1 - i / (NLIGHT + 2)) ** 1.3
    r, g, b = c
    lum = (r + g) / 2
    return (r * k, g * k * 0.96, min(1.0, b * k ** 0.8 + 0.16 * (1 - k) * min(1.0, lum * 2)))


def half(img):
    """average 2x2 blocks: the image at half resolution"""
    h, w = len(img) // 2, len(img[0]) // 2
    out = canvas(w, h)
    for y in range(h):
        for x in range(w):
            cs = [img[2 * y + j][2 * x + i] for j in (0, 1) for i in (0, 1)]
            cs = [c for c in cs if c is not None]
            special = [c for c in cs if isinstance(c[0], str)]   # fullbright and key colours
            if len(cs) < 2:
                out[y][x] = None
            elif special:
                out[y][x] = special[0]
            else:
                out[y][x] = tuple(sum(c[k] for c in cs) / len(cs) for k in range(3))
    return out


def tex_bytes(img, colmajor, dither=True):
    if not TRIM:
        return to_bytes(img, colmajor, dither)
    return to_bytes(half(img), colmajor, dither)


def light_tables():
    out = bytearray()
    for i in range(NLIGHT):
        for c in range(256):
            out.append(c if c in FB_CODES else q(shade_level(split(c), i), 0, 0, False))
    for p in range(NPLAYER):
        for s0 in range(NPSHADE):
            s = s0 * 4 // NPSHADE                               # the same 4 steps, fewer of them
            for c in range(256):
                if c in KEYS:
                    col = PLAYER_COLS[p][KEYS.index(c)]
                    # the visor and markings glow: they darken at half the rate
                    v = shade_level(col, s)
                elif c in FB_CODES:
                    out.append(c)
                    continue
                else:
                    v = shade_level(split(c), s * 2)
                out.append(q(v, 0, 0, False))
    return bytes(out)


def main():
    out_dir, vm_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    rnd = random.Random(1)
    walls = b''.join(tex_bytes(globals()['tex_' + n](rnd), True) for n in WALLS)
    flats = [tex_bytes(globals()['flat_' + n](rnd), False) for n in FLATS]
    sheet = [0] * (SPR_W * SPR_ROT * SPR_H)
    frnd = random.Random(5)
    for r in range(SPR_ROT):
        f = fighter_bytes(fighter(r, frnd))
        for y in range(SPR_H):
            for x in range(SPR_W):
                sheet[y * SPR_W * SPR_ROT + r * SPR_W + x] = f[y * SPR_W + x]
    wsheet = weapon()
    wsw = 2 * WPN_W * len(WEAPONS)
    wblocks = [bytes(wsheet[y * wsw + w * 2 * WPN_W + x] for y in range(WPN_H) for x in range(2 * WPN_W))
               for w in range(len(WEAPONS))]                 # each weapon's 2 frames, 80 wide
    if TRIM:
        with open(os.path.join(out_dir, 'weapons.bin'), 'wb') as f:
            f.write(b''.join(wblocks))
    slots = [(SLOT_WALLS, BUF_RAW, walls), (SLOT_SKY, BUF_RAW, tex_bytes(sky(), True) + skyline_bytes()),
             (SLOT_SPRITES, BUF_SPRITE_SHEET, bytes(sheet)),
             (SLOT_LIGHT, BUF_TEX_LUT, light_tables()),
             (SLOT_WEAPON, BUF_SPRITE_SHEET, wblocks[1] if TRIM else wsheet),
             (SLOT_FX, BUF_SPRITE_SHEET, fx_sheet()),
             (SLOT_BEAM, BUF_RAW, beam_tex())]
    slots += [(SLOT_FLAT0 + i, BUF_RAW, f) for i, f in enumerate(flats)]
    with open(os.path.join(out_dir, 'assets.bin'), 'wb') as f:
        for s, t, d in slots:
            f.write(struct.pack('<BBI', s, t, len(d)) + d)
    total = sum(len(d) for _, _, d in slots)

    h = ['/* Generated by tools/gen_assets.py. Do not edit. */',
         '#ifndef MARQUEE_ASSETS_H', '#define MARQUEE_ASSETS_H',
         '#define SLOT_WALLS   %d  /* %d textures, %dx%d, column-major */' % (SLOT_WALLS, len(WALLS), TEX >> TRIM, TEX >> TRIM),
         '#define SLOT_SKY     %d  /* clouds then skyline, %dx%d each, column-major */' % (SLOT_SKY, SKY_W >> TRIM, SKY_H >> TRIM),
         '#define SLOT_FLAT0   %d  /* %d flats, %dx%d, row-major, one per slot */' % (SLOT_FLAT0, len(FLATS), TEX >> TRIM, TEX >> TRIM),
         '#define SLOT_SPRITES %d' % SLOT_SPRITES,
         '#define SLOT_LIGHT   %d' % SLOT_LIGHT,
         '#define TEX_SIZE %d' % (TEX >> TRIM), '#define LOG2_TEX %d' % (LOG2_TEX - TRIM),
         '#define TEX_SHIFT %d   /* texels are 2^TEX_SHIFT world texels wide */' % TRIM,
         '#define SKY_W %d' % (SKY_W >> TRIM), '#define SKY_H %d' % (SKY_H >> TRIM), '#define LOG2_SKY_H %d' % (5 - TRIM),
         '#define SPR_W %d' % SPR_W, '#define SPR_H %d' % SPR_H, '#define SPR_STRIDE %d' % (SPR_W * SPR_ROT),
         '#define SLOT_WEAPON %d' % SLOT_WEAPON,
         '#define WPN_W %d' % WPN_W, '#define WPN_H %d' % WPN_H, '#define WPN_STRIDE %d' % (2 * WPN_W * (1 if TRIM else len(WEAPONS))),
         '#define WPN_RESIDENT %d  /* 1: only the held weapon is in SLOT_WEAPON */' % TRIM, '#define FLASH_LIFT %d' % FLASH_LIFT,
         '#define SLOT_FX %d' % SLOT_FX, '#define SLOT_BEAM %d  /* 4 columns of 16, column-major */' % SLOT_BEAM, '#define FXS %d' % FXS, '#define FX_STRIDE %d' % (FXS * FX_FRAMES),
         '#define PLAYER_H 64            /* world units */',
         '#define PLAYER_W %d' % round(64 * SPR_W / SPR_H),
         '#define NLIGHT %d' % NLIGHT,
         '#define LIGHT_PLAYER0 %d       /* + player * %d + shade (0..%d) */' % (NLIGHT, NPSHADE, NPSHADE - 1),
         '#define NPSHADE %d' % NPSHADE,
         '#define NLIGHT_TABLES %d' % (NLIGHT + NPLAYER * NPSHADE),
         '#endif', '']
    with open(os.path.join(vm_dir, 'assets.h'), 'w') as f:
        f.write('\n'.join(h))
    sin = [round(math.sin(i * math.pi / 512) * 65536) for i in range(257)]
    t = ['/* Generated by tools/gen_assets.py. Do not edit. */',
         '/* sin(i * 2pi / 1024) in Q16.16 for i = 0..256 (one quarter wave) */',
         'const int sintab[257] = {']
    for i in range(0, 257, 8):
        t.append('    ' + ', '.join(str(v) for v in sin[i:i + 8]) + ',')
    t += ['};', '']
    with open(os.path.join(vm_dir, 'tables.c'), 'w') as f:
        f.write('\n'.join(t))
    print('%d slots, %d bytes of art' % (len(slots), total))


if __name__ == '__main__':
    main()
