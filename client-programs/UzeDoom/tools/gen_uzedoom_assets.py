#!/usr/bin/env python3
"""Generate UzeDoom's 256-color RGB332 palette LUT, 16x16 4bpp wall textures (16),
16x16 4bpp 3D billboard sprites (13), 16x16 4bpp floor/ceiling flats (12),
64x32 4bpp cylindrical Freedoom skybox, and 32x24 4bpp first-person weapons (6).

Supports converting BSD-licensed Freedoom art PNGs (https://freedoom.github.io/)
into crisp, high-contrast 4bpp retro assets tailored for UzeDoom's 4x4 CCC display.

All packing matches custom-firmware/src/uzenet_coproc.c COPROC_CMD_PORTAL_RENDER:
  - Wall textures & billboard sprites (tex_slot): column-major (u * H + v), 4bpp MSB-first
  - Floor/ceiling flats (flat_slot): row-major (v * W + u), 4bpp MSB-first
  - Skybox (sky_slot): column-major (u * H + v), 4bpp MSB-first
  - Light LUT (pal_slot): 8 bands x 16 bytes (band 0 = brightest, band 7 = darkest)
  - Weapons (weapon_slot): row-major 32x24 4bpp packed (expanded to 8bpp RGB332 on upload)
"""

import argparse
import math
from pathlib import Path
from PIL import Image, ImageEnhance, ImageFilter


def rgb_to_rgb332(r: int, g: int, b: int) -> int:
    r3 = max(0, min(7, (r * 7 + 127) // 255))
    g3 = max(0, min(7, (g * 7 + 127) // 255))
    b2 = max(0, min(3, (b * 3 + 127) // 255))
    return r3 | (g3 << 3) | (b2 << 6)


def rgb332_to_rgb(c: int) -> tuple[int, int, int]:
    r = ((c & 7) * 255) // 7
    g = (((c >> 3) & 7) * 255) // 7
    b = (((c >> 6) & 3) * 255) // 3
    return (r, g, b)


# Freedoom-tuned 16-color master palette (R, G, B, emissive_floor)
# Carefully aligned to Uzebox RGB332 (3R, 3G, 2B) so greys stay crisp & neutral!
BASE_PAL = [
    (  0,   0,   0, 0.00),  #  0: transparent / void black
    ( 36,  36,   0, 0.14),  #  1: deep charcoal shadow (true dark grey, no blue cast!)
    (109, 109,  85, 0.18),  #  2: neutral industrial slate steel (r=3,g=3,b=1)
    (182, 182, 170, 0.24),  #  3: bright brushed steel / concrete (r=5,g=5,b=2)
    (182, 146,  85, 0.20),  #  4: Freedoom warm STARTAN tan/ochre
    (109,  73,   0, 0.18),  #  5: rust / brown industrial plate
    ( 73, 146,  85, 0.22),  #  6: Freedoom AGM marine olive green
    ( 36, 255,   0, 0.65),  #  7: glowing toxic nukage emerald (emissive!)
    ( 36,  73, 170, 0.30),  #  8: E1M1 cobalt blue carpet / water / CRT
    ( 36, 219, 255, 0.72),  #  9: electric cyan railgun / CRT / water glint (emissive!)
    (219,  36,   0, 0.38),  # 10: Freedoom crimson gore / warning red
    (255, 146,   0, 0.65),  # 11: Freedoom amber / fireball / sunset (emissive!)
    (255, 219,  85, 0.72),  # 12: gold / lamp / hazard yellow (emissive!)
    (219, 182,  85, 0.24),  # 13: skin / bone / warm sand
    ( 36,  36, 170, 0.26),  # 14: deep royal blue (carpet shadow / deep water — far from neutral grey!)
    (255, 255, 255, 0.60),  # 15: bright specular white (emissive!)
]

# Dedicated 16-color Freedoom first-person weapon palette (0 = transparent, RGB332-aligned)
WEAPON_PAL_RGB = [
    (  0,   0,   0),  #  0: transparent
    ( 36,  36,   0),  #  1: deep gunmetal shadow / outline
    ( 73,  73,  85),  #  2: dark neutral steel
    (146, 146, 170),  #  3: mid brushed steel
    (219, 219, 170),  #  4: bright steel highlight
    (255, 255, 255),  #  5: specular white
    ( 73, 146,   0),  #  6: Freedoom shotgun / AGM olive
    (182, 109,   0),  #  7: warm copper / bronze coil
    (109,  73,   0),  #  8: dark bronze / grip brown
    (219, 146,  85),  #  9: hand skin highlight
    (146, 109,  85),  # 10: hand skin shadow
    (255, 219,   0),  # 11: brass / gold accent
    (219,  36,   0),  # 12: crimson LED / gauge
    (255, 146,   0),  # 13: amber coil glow
    ( 36, 219, 255),  # 14: electric cyan railgun/plasma core
    ( 36,  73, 255),  # 15: cobalt blue coil / shroud glow
]


def color_dist2(c1: tuple[int, int, int], c2: tuple[int, int, int]) -> float:
    """Perceptual redmean squared color distance."""
    rmean = 0.5 * (c1[0] + c2[0])
    dr = c1[0] - c2[0]
    dg = c1[1] - c2[1]
    db = c1[2] - c2[2]
    return (2.0 + rmean / 256.0) * dr * dr + 4.0 * dg * dg + (2.0 + (255.0 - rmean) / 256.0) * db * db


def nearest_idx(rgb: tuple[int, int, int], pal_rgb: list[tuple[int, int, int]], start: int = 1) -> int:
    best_i = start
    best_d = 1e18
    for i in range(start, len(pal_rgb)):
        d = color_dist2(rgb, pal_rgb[i])
        if d < best_d:
            best_d = d
            best_i = i
    return best_i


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
                col = 1
            lut.append(col)
    return lut


def pack_4bpp_col_major(grid: list[list[int]]) -> list[int]:
    h, w = len(grid), len(grid[0])
    nibbles = []
    for u in range(w):
        for v in range(h):
            nibbles.append(grid[v][u] & 0x0F)
    return [((nibbles[i] & 0x0F) << 4) | (nibbles[i + 1] & 0x0F) for i in range(0, len(nibbles), 2)]


def pack_4bpp_row_major(grid: list[list[int]]) -> list[int]:
    h, w = len(grid), len(grid[0])
    nibbles = []
    for v in range(h):
        for u in range(w):
            nibbles.append(grid[v][u] & 0x0F)
    return [((nibbles[i] & 0x0F) << 4) | (nibbles[i + 1] & 0x0F) for i in range(0, len(nibbles), 2)]


def parse_ascii_sprite(rows: list[str]) -> list[list[int]]:
    ch_map = {
        '.': 0, '1': 1, '2': 2, '3': 3, '4': 4, '5': 5, '6': 6, '7': 7,
        '8': 8, '9': 9, 'A': 10, 'B': 11, 'C': 12, 'D': 13, 'E': 14, 'F': 15,
    }
    return [[ch_map[c] for c in r] for r in rows]


def quantize_tile(path: Path, w: int, h: int, pal_rgb: list[tuple[int, int, int]],
                  crop_mode: str = "center", contrast: float = 1.28, color: float = 1.28,
                  bright: float = 1.08) -> list[list[int]]:
    im = Image.open(path).convert("RGB")
    iw, ih = im.size
    if crop_mode == "square":
        s = min(iw, ih)
        x0 = (iw - s) // 2
        y0 = (ih - s) // 2
        im = im.crop((x0, y0, x0 + s, y0 + s))
    elif crop_mode == "top_square":
        s = min(iw, ih)
        x0 = (iw - s) // 2
        im = im.crop((x0, 0, x0 + s, s))
    # Enhance contrast & vibrancy before downsampling so 16x16 stays punchy
    im = ImageEnhance.Brightness(im).enhance(bright)
    im = ImageEnhance.Contrast(im).enhance(contrast)
    im = ImageEnhance.Color(im).enhance(color)
    im = im.filter(ImageFilter.UnsharpMask(radius=1.0, percent=90, threshold=2))
    im = im.resize((w, h), Image.Resampling.LANCZOS)
    px = im.load()
    grid = []
    for y in range(h):
        row = []
        for x in range(w):
            row.append(nearest_idx(px[x, y], pal_rgb, start=1))
        grid.append(row)
    return grid


def quantize_sprite(path: Path, w: int, h: int, pal_rgb: list[tuple[int, int, int]],
                    anchor: str = "bottom", contrast: float = 1.20, color: float = 1.25,
                    bright: float = 1.12, fill_ratio: float = 0.96,
                    tint_rgb: tuple[int, int, int] | None = None,
                    tint_alpha: float = 0.0) -> list[list[int]]:
    im = Image.open(path).convert("RGBA")
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    cw, ch = im.size
    scale = min((w * fill_ratio) / max(1, cw), (h * fill_ratio) / max(1, ch))
    nw = max(1, min(w, int(round(cw * scale))))
    nh = max(1, min(h, int(round(ch * scale))))
    # Enhance RGB channels while preserving alpha
    r, g, b, a = im.split()
    rgb = Image.merge("RGB", (r, g, b))
    rgb = ImageEnhance.Brightness(rgb).enhance(bright)
    rgb = ImageEnhance.Contrast(rgb).enhance(contrast)
    rgb = ImageEnhance.Color(rgb).enhance(color)
    im = Image.merge("RGBA", (*rgb.split(), a))
    im = im.resize((nw, nh), Image.Resampling.LANCZOS)

    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ox = (w - nw) // 2
    oy = (h - nh) if anchor == "bottom" else (h - nh) // 2
    canvas.paste(im, (ox, oy), im)
    px = canvas.load()
    grid = []
    for y in range(h):
        row = []
        for x in range(w):
            rr, gg, bb, aa = px[x, y]
            if aa < 96:
                row.append(0)
            else:
                if tint_rgb and tint_alpha > 0.0:
                    rr = int(rr * (1.0 - tint_alpha) + tint_rgb[0] * tint_alpha)
                    gg = int(gg * (1.0 - tint_alpha) + tint_rgb[1] * tint_alpha)
                    bb = int(bb * (1.0 - tint_alpha) + tint_rgb[2] * tint_alpha)
                row.append(nearest_idx((rr, gg, bb), pal_rgb, start=1))
        grid.append(row)
    return grid


def gen_freedoom_walls(art_dir: Path, pal_rgb: list[tuple[int, int, int]]) -> list[list[list[int]]]:
    specs = [
        ("w_startan.png",   "stretch", 1.25, 1.35, 1.08),  # 0: TEX_STARTAN (STARTAN3)
        ("w_stone.png",     "stretch", 1.35, 1.15, 1.15),  # 1: TEX_STONE   (STONE2)
        ("w_metal.png",     "stretch", 1.30, 1.10, 1.05),  # 2: TEX_METAL   (SHAWN2)
        ("w_red_tech.png",  "stretch", 1.30, 1.45, 1.12),  # 3: TEX_COMP    (COMPSTA1 glowing AGM monitors!)
        ("w_brown.png",     "stretch", 1.65, 1.35, 1.15),  # 4: TEX_BROWN   (BROWN1)
        ("w_door.png",      "stretch", 1.35, 1.25, 1.12),  # 5: TEX_DOOR    (BIGDOOR2)
        ("w_doortrak.png",  "stretch", 1.40, 1.10, 1.20),  # 6: TEX_DOORTRAK
        ("w_step.png",      "stretch", 1.35, 1.15, 1.15),  # 7: TEX_STEP    (STEP4)
        ("w_nukage_w.png",  "stretch", 1.35, 1.40, 1.15),  # 8: TEX_NUKAGE_W(SLADWALL)
        ("w_pipe.png",      "top_square", 1.35, 1.25, 1.15),  # 9: TEX_PIPE (PIPE2)
        ("w_lift.png",      "stretch", 1.35, 1.40, 1.12),  # 10: TEX_LIFT   (PLAT1)
        ("w_red_tech.png",  "top_square", 1.35, 1.45, 1.12),  # 11: TEX_RED_TECH
        ("w_crate.png",     "top_square", 1.30, 1.30, 1.15),  # 12: TEX_CRATE (CRATE1)
        ("w_support.png",   "stretch", 1.35, 1.10, 1.12),  # 13: TEX_SUPPORT(SUPPORT2)
        ("w_brick_gry.png", "stretch", 1.35, 1.35, 1.15),  # 14: TEX_BRICK_GRY (STONE3 mossy bricks)
        ("w_window.png",    "stretch", 1.30, 1.35, 1.10),  # 15: TEX_WINDOW (STARG3)
    ]
    walls = []
    for fname, mode, ct, co, br in specs:
        g = quantize_tile(art_dir / fname, 16, 16, pal_rgb, crop_mode=mode, contrast=ct, color=co, bright=br)
        walls.append(g)
    # Give TEX_RED_TECH (11) a bold crimson warning trim across top/bottom for exit/warning rooms
    for x in range(16):
        walls[11][0][x] = 10
        walls[11][1][x] = 11 if (x & 2) else 10
        walls[11][14][x] = 10
        walls[11][15][x] = 1
    return walls


def gen_freedoom_flats(art_dir: Path, pal_rgb: list[tuple[int, int, int]]) -> list[list[list[int]]]:
    specs = [
        ("fl_tile_gry.png", 1.35, 1.10, 1.15),  # 0: FLAT_TILE_GRY (FLOOR4_8 hex tiles)
        ("fl_carpet_b.png", 1.45, 1.30, 1.55),  # 1: FLAT_CARPET_B (FLAT14 rich cobalt carpet!)
        ("fl_ceil_tec.png", 1.40, 1.10, 1.18),  # 2: FLAT_CEIL_TEC (CEIL3_5)
        ("fl_nukage.png",   1.45, 1.60, 1.45),  # 3: FLAT_NUKAGE   (NUKAGE1 glowing acid!)
        ("fl_hex_mtl.png",  1.35, 1.10, 1.12),  # 4: FLAT_HEX_MTL  (FLOOR0_3)
        ("fl_brown.png",    1.35, 1.30, 1.25),  # 5: FLAT_BROWN_FL (FLOOR7_1)
        ("fl_ceil_lit.png", 1.35, 1.35, 1.15),  # 6: FLAT_CEIL_LIT (TLITE6_4 glowing diamond!)
        ("fl_door_cl.png",  1.35, 1.10, 1.10),  # 7: FLAT_DOOR_CL  (FLAT20)
        ("fl_lift_top.png", 1.40, 1.15, 1.18),  # 8: FLAT_LIFT_TOP (STEP2)
        ("fl_step_top.png", 1.40, 1.15, 1.18),  # 9: FLAT_STEP_TOP (STEP1)
        ("fl_water.png",    1.45, 1.45, 1.45),  # 10: FLAT_WATER   (FWATER1 rippling water!)
        ("fl_dark_cl.png",  1.45, 1.10, 1.25),  # 11: FLAT_DARK_CL (CEIL5_1)
    ]
    flats = []
    for idx, (fname, ct, co, br) in enumerate(specs):
        if idx == 3:  # NUKAGE1: quantize strictly to swirling toxic emerald/olive/gold palette
            im = Image.open(art_dir / fname).convert("RGB")
            im = ImageEnhance.Contrast(ImageEnhance.Brightness(im).enhance(1.35)).enhance(1.55)
            im = im.resize((16, 16), Image.Resampling.LANCZOS)
            px = im.load()
            g = []
            for y in range(16):
                row = []
                for x in range(16):
                    r, gr, b = px[x, y]
                    row.append(12 if gr > 165 else (7 if gr > 92 else (6 if gr > 48 else 1)))
                g.append(row)
            flats.append(g)
        elif idx == 1:  # FLAT14 blue carpet: crisp woven cobalt & deep navy depth texture
            im = Image.open(art_dir / fname).convert("RGB")
            im = ImageEnhance.Contrast(im).enhance(2.2).resize((16, 16), Image.Resampling.LANCZOS)
            px = im.load()
            vals = [px[x, y][2] for y in range(16) for x in range(16)]
            mid = sorted(vals)[len(vals) // 2]
            g = [[(8 if px[x, y][2] >= mid else 14) for x in range(16)] for y in range(16)]
            for i in range(16):
                g[0][i] = 14
                g[i][0] = 14
            flats.append(g)
        elif idx == 5:  # FLOOR7_1 brown dirt/rock: crisp rugged contrast
            flats.append(quantize_tile(art_dir / fname, 16, 16, pal_rgb, crop_mode="stretch", contrast=1.85, color=1.25, bright=1.25))
        else:
            flats.append(quantize_tile(art_dir / fname, 16, 16, pal_rgb, crop_mode="stretch", contrast=ct, color=co, bright=br))
    # Ensure FLAT_WATER (10) has crisp cyan/white wave highlights for instant readability
    for y in range(16):
        for x in range(16):
            if flats[10][y][x] == 14 and ((x + y) & 3) == 0:
                flats[10][y][x] = 8
            elif flats[10][y][x] == 8 and ((x * 3 + y * 5) % 13 == 0):
                flats[10][y][x] = 9
    return flats


def gen_freedoom_skybox(art_dir: Path, pal_rgb: list[tuple[int, int, int]]) -> list[list[int]]:
    """Convert Freedoom RSKY1 (256x128) to 64x32 4bpp cylindrical parallax skybox + silhouette ridge."""
    g = quantize_tile(art_dir / "sky1.png", 64, 32, pal_rgb, crop_mode="stretch",
                      contrast=1.35, color=1.45, bright=1.22)
    # Add iconic Freedoom craggy horizon mountain silhouettes along bottom ~9 rows
    for u in range(64):
        ang = (u / 64.0) * 2.0 * math.pi
        ridge = int(24.0 - 3.2 * math.sin(ang * 2.0 + 0.4) - 2.0 * math.cos(ang * 5.0) - 1.2 * math.sin(ang * 9.0))
        for v in range(max(18, ridge), 32):
            g[v][u] = 1 if (v > ridge + 1 or ((u + v) & 1)) else 5
    return g


def gen_freedoom_sprites(art_dir: Path, pal_rgb: list[tuple[int, int, int]]) -> list[list[list[int]]]:
    sprites = []

    # 16: SPR_MARINE_IDLE - Authentic Freedoom AGM marine!
    m_idle = quantize_sprite(art_dir / "sp_marine_idle.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18)
    sprites.append(m_idle)

    # 17: SPR_MARINE_FIRE - Freedoom AGM marine firing + blazing muzzle flash!
    m_fire = quantize_sprite(art_dir / "sp_marine_fire.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18)
    for (fy, fx, col) in [(6, 7, 12), (6, 8, 15), (6, 9, 12), (7, 6, 11), (7, 7, 15), (7, 8, 15), (7, 9, 11), (8, 7, 12), (8, 8, 12)]:
        m_fire[fy][fx] = col
    sprites.append(m_fire)

    # 18: SPR_MARINE_HURT - Freedoom AGM marine with dramatic crimson hit flash!
    m_hurt = quantize_sprite(art_dir / "sp_marine_hurt.png", 16, 16, pal_rgb, anchor="bottom",
                             contrast=1.25, color=1.40, bright=1.25, tint_rgb=(255, 20, 20), tint_alpha=0.64)
    sprites.append(m_hurt)

    # 19: SPR_MEDKIT - Freedoom white & green cross medkit
    sprites.append(quantize_sprite(art_dir / "sp_medkit.png", 16, 16, pal_rgb, anchor="bottom",
                                   contrast=1.25, color=1.35, bright=1.15, fill_ratio=0.88))

    # 20: SPR_ARMOR - Freedoom green AGM armor with silver pauldrons
    sprites.append(quantize_sprite(art_dir / "sp_armor.png", 16, 16, pal_rgb, anchor="bottom",
                                   contrast=1.25, color=1.35, bright=1.18, fill_ratio=0.92))

    # 21: SPR_AMMO - Freedoom olive AMMO crate
    sprites.append(quantize_sprite(art_dir / "sp_ammo.png", 16, 16, pal_rgb, anchor="bottom",
                                   contrast=1.25, color=1.30, bright=1.18, fill_ratio=0.82))

    # 22: SPR_WEAPON - Freedoom shotgun pickup
    sprites.append(quantize_sprite(art_dir / "sp_weapon.png", 16, 16, pal_rgb, anchor="bottom",
                                   contrast=1.30, color=1.20, bright=1.25, fill_ratio=0.95))

    # 23: SPR_PROJ - Freedoom glowing fireball/energy orb
    sprites.append(quantize_sprite(art_dir / "sp_proj.png", 16, 16, pal_rgb, anchor="center",
                                   contrast=1.30, color=1.40, bright=1.20, fill_ratio=0.84))

    # 24: SPR_SPARK - Crisp hitscan wall impact spark burst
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

    # 25: SPR_PUFF - Classic Doom/Freedoom bullet impact smoke puff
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

    # 26: SPR_BLOOD - Crimson hitscan blood splatter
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


def gen_freedoom_weapons_4bpp(art_dir: Path) -> tuple[list[int], list[list[int]], list[list[list[int]]]]:
    """Convert Freedoom's 6 first-person weapons to 32x24 4bpp packed sprites."""
    w_pal_rgb332 = [0x00] + [rgb_to_rgb332(r, g, b) for (r, g, b) in WEAPON_PAL_RGB[1:]]
    w_pal_quant = [(0, 0, 0)] + [rgb332_to_rgb(c) for c in w_pal_rgb332[1:]]

    specs = [
        ("wp_pistol.png",   1.22, 1.25, 1.15, 0.98),  # 0: Freedoom Pistol
        ("wp_shotgun.png",  1.25, 1.30, 1.18, 0.98),  # 1: Freedoom Shotgun
        ("wp_chaingun.png", 1.28, 1.20, 1.20, 0.98),  # 2: Freedoom Minigun
        ("wp_rocket.png",   1.28, 1.20, 1.18, 0.98),  # 3: Freedoom Missile Launcher
        ("wp_plasma.png",   1.25, 1.35, 1.18, 0.98),  # 4: Freedoom Polaric Plasma Rifle
        ("wp_bfg.png",      1.30, 1.40, 1.20, 1.00),  # 5: Freedoom SKAG Railgun / Particle Cannon
    ]
    grids = []
    packed_list = []
    for idx, (fname, ct, co, br, fr) in enumerate(specs):
        g = quantize_sprite(art_dir / fname, 32, 24, w_pal_quant, anchor="bottom",
                            contrast=ct, color=co, bright=br, fill_ratio=fr)
        # Enhance Weapon 5 (Freedoom SKAG Particle Cannon / Railgun):
        # make its central cobalt/blue plasma core glow blazing electric cyan-white!
        if idx == 5:
            for y in range(24):
                for x in range(32):
                    if g[y][x] == 15:  # cobalt blue core -> bright cyan
                        g[y][x] = 14 if (12 <= x <= 19 and y <= 14) else 15
            # Add bright white-cyan accelerator emitter tip at top center
            for y in range(2, 7):
                for x in range(14, 18):
                    if g[y][x] != 0:
                        g[y][x] = 5 if (15 <= x <= 16 and 3 <= y <= 5) else 14
        grids.append(g)
        packed_list.append(pack_4bpp_row_major(g))
    return w_pal_rgb332, packed_list, grids


def save_preview(out_path: Path, pal_lut: list[int], w_pal: list[int],
                 walls, sprites, flats, sky, weapon_grids) -> None:
    """Save a crisp 3x-zoomed visual preview of the quantized UzeDoom assets."""
    p_rgb = [(0, 0, 0)] + [rgb332_to_rgb(pal_lut[i]) for i in range(1, 16)]
    wp_rgb = [(0, 0, 0)] + [rgb332_to_rgb(w_pal[i]) for i in range(1, 16)]

    def draw_grid(dst: Image.Image, g, pal, ox: int, oy: int, scale: int = 3):
        px = dst.load()
        for y, row in enumerate(g):
            for x, idx in enumerate(row):
                col = pal[idx] if idx != 0 else (20, 20, 28)
                for dy in range(scale):
                    for dx in range(scale):
                        px[ox + x * scale + dx, oy + y * scale + dy] = col

    im = Image.new("RGB", (16 * 52 + 8, 420), (16, 16, 24))
    for i, g in enumerate(walls):
        draw_grid(im, g, p_rgb, 6 + i * 52, 6, 3)
    for i, g in enumerate(flats):
        draw_grid(im, g, p_rgb, 6 + i * 52, 60, 3)
    for i, g in enumerate(sprites):
        draw_grid(im, g, p_rgb, 6 + i * 52, 114, 3)
    draw_grid(im, sky, p_rgb, 6, 174, 3)
    for i, g in enumerate(weapon_grids):
        draw_grid(im, g, wp_rgb, 6 + i * 104, 284, 3)
    im.save(out_path)


def fmt_c_bytes(data: list[int], per_line: int = 16) -> str:
    rows = []
    for i in range(0, len(data), per_line):
        rows.append("    " + ", ".join(f"0x{b:02X}u" for b in data[i:i + per_line]) + ",")
    return "\n".join(rows)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--freedoom-dir", type=Path, required=True, help="Directory with Freedoom PNG assets")
    ap.add_argument("--preview", type=Path, default=None, help="Optional preview PNG output path")
    args = ap.parse_args()

    pal_lut = build_pal_lut()
    # Quantize against actual Band-0 RGB332 values so colors match Uzebox display identically!
    pal_rgb = [(0, 0, 0)] + [rgb332_to_rgb(pal_lut[i]) for i in range(1, 16)]

    walls = gen_freedoom_walls(args.freedoom_dir, pal_rgb)
    sprites = gen_freedoom_sprites(args.freedoom_dir, pal_rgb)
    flats = gen_freedoom_flats(args.freedoom_dir, pal_rgb)
    sky = gen_freedoom_skybox(args.freedoom_dir, pal_rgb)
    w_pal, weapons, weapon_grids = gen_freedoom_weapons_4bpp(args.freedoom_dir)

    if args.preview:
        save_preview(args.preview, pal_lut, w_pal, walls, sprites, flats, sky, weapon_grids)
        print(f"Saved preview to {args.preview}")

    tex_blob = []
    for g in walls + sprites:
        tex_blob.extend(pack_4bpp_col_major(g))

    flat_blob = []
    for g in flats:
        flat_blob.extend(pack_4bpp_row_major(g))

    sky_blob = pack_4bpp_col_major(sky)

    out_path = Path(__file__).resolve().parents[1] / "src/doom_assets_data.h"
    lines = [
        "/* AUTO-GENERATED by tools/gen_uzedoom_assets.py",
        " * Source art styling: Freedoom (https://freedoom.github.io/), BSD 3-Clause License.",
        " */",
        "#ifndef UZEDOOM_ASSETS_DATA_H",
        "#define UZEDOOM_ASSETS_DATA_H",
        "#include <stdint.h>",
        "#include <avr/pgmspace.h>",
        "",
        f"#define UZ_PAL_BYTES           {len(pal_lut)}u",
        f"#define UZ_TEX_BYTES           {len(tex_blob)}u   /* 16 walls + 13 billboard sprites, 16x16 4bpp */",
        f"#define UZ_FLAT_BYTES          {len(flat_blob)}u   /* 12 floor/ceiling flats, 16x16 4bpp */",
        f"#define UZ_SKY_BYTES           {len(sky_blob)}u   /* 64x32 4bpp Freedoom parallax skybox */",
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
        lines.append(f"  {{ /* Weapon {w_idx} (Freedoom 4bpp packed) */")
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
