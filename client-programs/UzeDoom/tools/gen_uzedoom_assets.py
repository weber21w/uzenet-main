#!/usr/bin/env python3
"""Generate UzeDoom's SD-streamed binary asset blobs (assets_bin/*.bin) and tiny
Flash header (src/doom_assets_data.h — ONLY defines + 16-byte weapon palette!).

Source art: Freedoom (https://freedoom.github.io/), BSD 3-Clause License.
Outputs (packed into UZEDOOM.DAT -> zero ATmega644 Flash used for art!):
  - assets_bin/pal.bin     :    128 B  (8 light bands x 16 RGB332)
  - assets_bin/tex.bin     :  3,968 B  (16 walls + 15 billboards incl. 2 walk frames, 16x16 4bpp)
  - assets_bin/flats.bin   :  1,536 B  (12 floor/ceiling flats, 16x16 4bpp)
  - assets_bin/sky.bin     :  1,024 B  (64x32 4bpp Freedoom parallax skybox)
  - assets_bin/weapons.bin : 12,288 B  (8 weapons x 4 anim frames x 32x24 4bpp = 384 B/frame)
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


BASE_PAL = [
    (  0,   0,   0, 0.00),  #  0: transparent / void black
    ( 36,  36,   0, 0.14),  #  1: deep charcoal shadow
    (109, 109,  85, 0.18),  #  2: neutral industrial slate steel
    (182, 182, 170, 0.24),  #  3: bright brushed steel / concrete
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
    ( 36,  36, 170, 0.26),  # 14: deep royal blue
    (255, 255, 255, 0.60),  # 15: bright specular white (emissive!)
]

WEAPON_PAL_RGB = [
    (  0,   0,   0),  #  0: transparent
    ( 36,  36,   0),  #  1: deep gunmetal shadow / outline
    ( 73,  73,  85),  #  2: dark neutral steel
    (146, 146, 170),  #  3: mid brushed steel
    (219, 219, 170),  #  4: bright steel highlight
    (255, 255, 255),  #  5: specular white
    ( 73, 146,   0),  #  6: Freedoom shotgun / AGM olive
    (182, 109,   0),  #  7: warm copper / bronze wood stock
    (109,  73,   0),  #  8: dark wood / grip brown
    (219, 146,  85),  #  9: hand skin highlight
    (146, 109,  85),  # 10: hand skin shadow
    (255, 219,   0),  # 11: brass / gold accent / shell casing
    (219,  36,   0),  # 12: crimson LED / shotgun shell red
    (255, 146,   0),  # 13: amber muzzle / coil glow
    ( 36, 219, 255),  # 14: electric cyan railgun/plasma core
    ( 36,  73, 255),  # 15: cobalt blue coil / shroud glow
]


def color_dist2(c1, c2) -> float:
    rmean = 0.5 * (c1[0] + c2[0])
    dr = c1[0] - c2[0]
    dg = c1[1] - c2[1]
    db = c1[2] - c2[2]
    return (2.0 + rmean / 256.0) * dr * dr + 4.0 * dg * dg + (2.0 + (255.0 - rmean) / 256.0) * db * db


def nearest_idx(rgb, pal_rgb, start: int = 1) -> int:
    best_i = start
    best_d = 1e18
    for i in range(start, len(pal_rgb)):
        d = color_dist2(rgb, pal_rgb[i])
        if d < best_d:
            best_d = d
            best_i = i
    return best_i


def build_master_pal_rgb332() -> list[int]:
    return [0x00 if i == 0 else rgb_to_rgb332(r, g, b)
            for i, (r, g, b, _em) in enumerate(BASE_PAL)]


def build_pal_lut() -> list[int]:
    """8-band Doom COLORMAP: maps (band, texel 0..15) -> shaded 4bpp palette index 0..15!"""
    master_rgb = [rgb332_to_rgb(c) for c in build_master_pal_rgb332()]
    lut = []
    for band in range(8):
        t = 1.0 - (band / 7.0) * 0.78
        for idx, (r, g, b, em) in enumerate(BASE_PAL):
            if idx == 0:
                lut.append(0)
                continue
            if band == 0:
                lut.append(idx)
                continue
            s = max(t, em)
            sr, sg, sb = int(r * s), int(g * s), int(b * s)
            start_i = 0 if (band >= 6 and (sr + sg + sb) < 52) else 1
            lut.append(nearest_idx((sr, sg, sb), master_rgb, start=start_i))
    return lut


def build_weapon_pal_4bpp() -> list[int]:
    """Map WEAPON_PAL_RGB[0..15] -> nearest 4bpp master palette index 0..15 (0 = transparent)."""
    master_rgb = [rgb332_to_rgb(c) for c in build_master_pal_rgb332()]
    return [0] + [nearest_idx(rgb, master_rgb, start=1) for rgb in WEAPON_PAL_RGB[1:]]


def pack_4bpp_col_major(grid) -> list[int]:
    h, w = len(grid), len(grid[0])
    nibbles = [grid[v][u] & 0x0F for u in range(w) for v in range(h)]
    return [(nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)]


def pack_4bpp_row_major(grid) -> list[int]:
    h, w = len(grid), len(grid[0])
    nibbles = [grid[v][u] & 0x0F for v in range(h) for u in range(w)]
    return [(nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)]


def parse_ascii_sprite(rows: list[str]) -> list[list[int]]:
    ch_map = {
        '.': 0, '1': 1, '2': 2, '3': 3, '4': 4, '5': 5, '6': 6, '7': 7,
        '8': 8, '9': 9, 'A': 10, 'B': 11, 'C': 12, 'D': 13, 'E': 14, 'F': 15,
    }
    return [[ch_map[c] for c in r] for r in rows]


def quantize_tile(path: Path, w: int, h: int, pal_rgb,
                  crop_mode: str = "center", contrast: float = 1.28, color: float = 1.28,
                  bright: float = 1.08) -> list[list[int]]:
    im = Image.open(path).convert("RGB")
    iw, ih = im.size
    if crop_mode == "square":
        s = min(iw, ih)
        im = im.crop(((iw - s) // 2, (ih - s) // 2, (iw + s) // 2, (ih + s) // 2))
    elif crop_mode == "top_square":
        s = min(iw, ih)
        im = im.crop(((iw - s) // 2, 0, (iw + s) // 2, s))
    im = ImageEnhance.Brightness(im).enhance(bright)
    im = ImageEnhance.Contrast(im).enhance(contrast)
    im = ImageEnhance.Color(im).enhance(color)
    im = im.filter(ImageFilter.UnsharpMask(radius=1.0, percent=90, threshold=2))
    im = im.resize((w, h), Image.Resampling.LANCZOS)
    px = im.load()
    return [[nearest_idx(px[x, y], pal_rgb, start=1) for x in range(w)] for y in range(h)]


def quantize_sprite(path: Path, w: int, h: int, pal_rgb,
                    anchor: str = "bottom", contrast: float = 1.20, color: float = 1.25,
                    bright: float = 1.12, fill_ratio: float = 0.96,
                    tint_rgb=None, tint_alpha: float = 0.0,
                    dx_shift: int = 0, dy_shift: int = 0) -> list[list[int]]:
    im = Image.open(path).convert("RGBA")
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    cw, ch = im.size
    scale = min((w * fill_ratio) / max(1, cw), (h * fill_ratio) / max(1, ch))
    nw = max(1, min(w, int(round(cw * scale))))
    nh = max(1, min(h, int(round(ch * scale))))
    r, g, b, a = im.split()
    rgb = Image.merge("RGB", (r, g, b))
    rgb = ImageEnhance.Brightness(rgb).enhance(bright)
    rgb = ImageEnhance.Contrast(rgb).enhance(contrast)
    rgb = ImageEnhance.Color(rgb).enhance(color)
    im = Image.merge("RGBA", (*rgb.split(), a))
    im = im.resize((nw, nh), Image.Resampling.LANCZOS)

    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ox = (w - nw) // 2 + dx_shift
    oy = ((h - nh) if anchor == "bottom" else (h - nh) // 2) + dy_shift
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


def shift_grid(g, dx: int, dy: int, flash_top: int = 0):
    h, w = len(g), len(g[0])
    out = [[0] * w for _ in range(h)]
    for y in range(h):
        sy = y - dy
        if 0 <= sy < h:
            for x in range(w):
                sx = x - dx
                if 0 <= sx < w:
                    out[y][x] = g[sy][sx]
    if flash_top:
        # Bright glowing barrel/muzzle highlight on fire frame
        cx = w // 2 + dx
        for y in range(0, 7):
            for x in range(max(0, cx - 4), min(w, cx + 5)):
                if abs(x - cx) + y <= 5:
                    out[y][x] = 5 if (abs(x - cx) <= 1 and y <= 3) else flash_top
    return out


def gen_freedoom_walls(art_dir: Path, pal_rgb):
    specs = [
        ("w_startan.png",   "stretch", 1.25, 1.35, 1.08),
        ("w_stone.png",     "stretch", 1.35, 1.15, 1.15),
        ("w_metal.png",     "stretch", 1.30, 1.10, 1.05),
        ("w_red_tech.png",  "stretch", 1.30, 1.45, 1.12),
        ("w_brown.png",     "stretch", 1.65, 1.35, 1.15),
        ("w_door.png",      "stretch", 1.35, 1.25, 1.12),
        ("w_doortrak.png",  "stretch", 1.40, 1.10, 1.20),
        ("w_step.png",      "stretch", 1.35, 1.15, 1.15),
        ("w_nukage_w.png",  "stretch", 1.35, 1.40, 1.15),
        ("w_pipe.png",      "top_square", 1.35, 1.25, 1.15),
        ("w_lift.png",      "stretch", 1.35, 1.40, 1.12),
        ("w_red_tech.png",  "top_square", 1.35, 1.45, 1.12),
        ("w_crate.png",     "top_square", 1.30, 1.30, 1.15),
        ("w_support.png",   "stretch", 1.35, 1.10, 1.12),
        ("w_brick_gry.png", "stretch", 1.35, 1.35, 1.15),
        ("w_window.png",    "stretch", 1.30, 1.35, 1.10),
    ]
    walls = [quantize_tile(art_dir / f, 16, 16, pal_rgb, crop_mode=m, contrast=ct, color=co, bright=br)
             for f, m, ct, co, br in specs]
    for x in range(16):
        walls[11][0][x] = 10
        walls[11][1][x] = 11 if (x & 2) else 10
        walls[11][14][x] = 10
        walls[11][15][x] = 1
    return walls


def gen_freedoom_flats(art_dir: Path, pal_rgb):
    specs = [
        ("fl_tile_gry.png", 1.35, 1.10, 1.15),
        ("fl_carpet_b.png", 1.45, 1.30, 1.55),
        ("fl_ceil_tec.png", 1.40, 1.10, 1.18),
        ("fl_nukage.png",   1.45, 1.60, 1.45),
        ("fl_hex_mtl.png",  1.35, 1.10, 1.12),
        ("fl_brown.png",    1.35, 1.30, 1.25),
        ("fl_ceil_lit.png", 1.35, 1.35, 1.15),
        ("fl_door_cl.png",  1.35, 1.10, 1.10),
        ("fl_lift_top.png", 1.40, 1.15, 1.18),
        ("fl_step_top.png", 1.40, 1.15, 1.18),
        ("fl_water.png",    1.45, 1.45, 1.45),
        ("fl_dark_cl.png",  1.45, 1.10, 1.25),
    ]
    flats = []
    for idx, (fname, ct, co, br) in enumerate(specs):
        if idx == 3:
            im = Image.open(art_dir / fname).convert("RGB")
            im = ImageEnhance.Contrast(ImageEnhance.Brightness(im).enhance(1.35)).enhance(1.55)
            im = im.resize((16, 16), Image.Resampling.LANCZOS)
            px = im.load()
            flats.append([[12 if px[x, y][1] > 165 else (7 if px[x, y][1] > 92 else (6 if px[x, y][1] > 48 else 1))
                           for x in range(16)] for y in range(16)])
        elif idx == 1:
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
        elif idx == 5:
            flats.append(quantize_tile(art_dir / fname, 16, 16, pal_rgb, crop_mode="stretch", contrast=1.85, color=1.25, bright=1.25))
        else:
            flats.append(quantize_tile(art_dir / fname, 16, 16, pal_rgb, crop_mode="stretch", contrast=ct, color=co, bright=br))
    for y in range(16):
        for x in range(16):
            if flats[10][y][x] == 14 and ((x + y) & 3) == 0:
                flats[10][y][x] = 8
            elif flats[10][y][x] == 8 and ((x * 3 + y * 5) % 13 == 0):
                flats[10][y][x] = 9
    return flats


def gen_freedoom_skybox(art_dir: Path, pal_rgb):
    g = quantize_tile(art_dir / "sky1.png", 64, 32, pal_rgb, crop_mode="stretch",
                      contrast=1.35, color=1.45, bright=1.22)
    for u in range(64):
        ang = (u / 64.0) * 2.0 * math.pi
        ridge = int(24.0 - 3.2 * math.sin(ang * 2.0 + 0.4) - 2.0 * math.cos(ang * 5.0) - 1.2 * math.sin(ang * 9.0))
        for v in range(max(18, ridge), 32):
            g[v][u] = 1 if (v > ridge + 1 or ((u + v) & 1)) else 5
    return g


def gen_freedoom_sprites(art_dir: Path, pal_rgb):
    sprites = []
    # 16: SPR_MARINE_IDLE
    sprites.append(quantize_sprite(art_dir / "sp_marine_idle.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18))
    # 17: SPR_MARINE_FIRE
    m_fire = quantize_sprite(art_dir / "sp_marine_fire.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18)
    for (fy, fx, col) in [(6, 7, 12), (6, 8, 15), (6, 9, 12), (7, 6, 11), (7, 7, 15), (7, 8, 15), (7, 9, 11), (8, 7, 12), (8, 8, 12)]:
        m_fire[fy][fx] = col
    sprites.append(m_fire)
    # 18: SPR_MARINE_HURT
    sprites.append(quantize_sprite(art_dir / "sp_marine_hurt.png", 16, 16, pal_rgb, anchor="bottom",
                                   contrast=1.25, color=1.40, bright=1.25, tint_rgb=(255, 20, 20), tint_alpha=0.64))
    # 19..23: pickups & projectile
    sprites.append(quantize_sprite(art_dir / "sp_medkit.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.15, fill_ratio=0.88))
    sprites.append(quantize_sprite(art_dir / "sp_armor.png",  16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18, fill_ratio=0.92))
    sprites.append(quantize_sprite(art_dir / "sp_ammo.png",   16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.30, bright=1.18, fill_ratio=0.82))
    sprites.append(quantize_sprite(art_dir / "sp_weapon.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.30, color=1.20, bright=1.25, fill_ratio=0.95))
    sprites.append(quantize_sprite(art_dir / "sp_proj.png",   16, 16, pal_rgb, anchor="center", contrast=1.30, color=1.40, bright=1.20, fill_ratio=0.84))
    # 24: SPR_SPARK
    sprites.append(parse_ascii_sprite([
        "................", ".......C........", "..B....C....B...", "...B...F...B....",
        "....C.CFC.C.....", ".....CFFFC......", "....CFFFFFC.....", ".CCFFFFFFFFFCC..",
        "....CFFFFFC.....", ".....CFFFC......", "....C.CFC.C.....", "...B...F...B....",
        "..B....C....B...", ".......C........", "................", "................",
    ]))
    # 25: SPR_PUFF
    sprites.append(parse_ascii_sprite([
        "................", "................", "......232.......", "....233F332.....",
        "...23FFFFF32....", "..23FFFFFFF32...", "..33FF333FF33...", "..23FFFFFFF32...",
        "...233FFF332....", "....2233322.....", ".....22222......", "................",
        "................", "................", "................", "................",
    ]))
    # 26: SPR_BLOOD
    sprites.append(parse_ascii_sprite([
        "................", "................", "......A.........", "....AA.AA.......",
        "...AAAAAAA..A...", "..AAABAAAAA.....", "..AAAAAAAAA.....", "...AAAAAAA......",
        "....AAAAA.A.....", ".....AAA........", "...A..A.........", "................",
        "................", "................", "................", "................",
    ]))
    # 27: SPR_RAIL
    sprites.append(parse_ascii_sprite([
        "................", ".......9........", ".....89998......", "....899F998.....",
        "...89FFFFF98....", "..89FFFFFFF98...", "..99FFFFFFF99...", ".99FFFFFFFFF99..",
        "..99FFFFFFF99...", "..89FFFFFFF98...", "...89FFFFF98....", "....899F998.....",
        ".....89998......", ".......9........", "................", "................",
    ]))
    # 28: SPR_GIB
    sprites.append(parse_ascii_sprite([
        "................", "................", "................", ".....15551......",
        "....15AAA51.....", "...15AAFFA51....", "...5AAADAA51....", "..15AAAAA5A51...",
        "..15A5AAA5AA1...", "...155AAAA51....", "....155AA51.....", ".....11551..A...",
        "....A..11.......", "................", "................", "................",
    ]))
    # 29: SPR_MARINE_WALK1 (Freedoom playb1.png — left stride!)
    sprites.append(quantize_sprite(art_dir / "playb1.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18))
    # 30: SPR_MARINE_WALK2 (Freedoom playc1.png — right stride!)
    sprites.append(quantize_sprite(art_dir / "playc1.png", 16, 16, pal_rgb, anchor="bottom", contrast=1.25, color=1.35, bright=1.18))
    return sprites


def gen_knife_frames() -> list[list[list[int]]]:
    """4-frame tactical Combat Knife animation (32x24, WEAPON_PAL_RGB indices):
       0: Ready/Idle (angled steel blade at right)
       1: Windup (cocked back right)
       2: Slash Arc (sweeping silver steel blade + motion glint across center!)
       3: Follow-through (low-left thrust recovery)
    """
    def blank():
        return [[0] * 32 for _ in range(24)]

    def draw_blade(g, x0, y0, x1, y1, thick=2, edge_col=5, body_col=3, dark_col=2):
        steps = max(abs(x1 - x0), abs(y1 - y0), 1) * 2
        for i in range(steps + 1):
            t = i / float(steps)
            cx = int(round(x0 + (x1 - x0) * t))
            cy = int(round(y0 + (y1 - y0) * t))
            for dy in range(-thick, thick + 1):
                for dx in range(-thick, thick + 1):
                    px, py = cx + dx, cy + dy
                    if 0 <= px < 32 and 0 <= py < 24:
                        if abs(dx) + abs(dy) <= thick:
                            g[py][px] = edge_col if (dx < 0 or dy < 0) else (body_col if dx == 0 else dark_col)

    def draw_handle_and_hand(g, gx, gy):
        # Crossguard (brass/steel)
        for dx in range(-4, 5):
            px = gx + dx
            if 0 <= px < 32 and 0 <= gy < 24:
                g[gy][px] = 11 if abs(dx) <= 2 else 1
        # Dark grip + AGM olive/tan gloved hand
        for dy in range(1, 9):
            for dx in range(-3, 5):
                px, py = gx + dx, gy + dy
                if 0 <= px < 32 and 0 <= py < 24:
                    if dy <= 5 and -2 <= dx <= 3:
                        g[py][px] = 9 if (dx <= 1 and dy <= 3) else 10  # knuckles/fingers
                    elif dy <= 7:
                        g[py][px] = 6 if (dx & 1) else 8               # glove cuff
                    else:
                        g[py][px] = 1

    # Frame 0: Ready angled tactical knife on right-center
    f0 = blank()
    draw_blade(f0, 15, 5, 22, 16, thick=2, edge_col=5, body_col=4, dark_col=2)
    draw_handle_and_hand(f0, 23, 16)

    # Frame 1: Windup cocked higher & right
    f1 = blank()
    draw_blade(f1, 21, 3, 27, 14, thick=2, edge_col=5, body_col=4, dark_col=2)
    draw_handle_and_hand(f1, 27, 15)

    # Frame 2: Wide dramatic diagonal slash + blazing white steel trail!
    f2 = blank()
    # Metallic slash motion arc across upper-center
    for t in range(24):
        ax = 26 - t
        ay = int(round(4 + 0.045 * (t - 11) ** 2))
        if 0 <= ax < 32 and 0 <= ay < 24:
            f2[ay][ax] = 5
            if ay + 1 < 24: f2[ay + 1][ax] = 4 if (t < 18) else 14
            if ay + 2 < 24 and 4 <= t <= 18: f2[ay + 2][ax] = 3
    draw_blade(f2, 5, 11, 16, 17, thick=2, edge_col=5, body_col=4, dark_col=2)
    draw_handle_and_hand(f2, 16, 18)

    # Frame 3: Follow-through low left
    f3 = blank()
    draw_blade(f3, 4, 15, 11, 20, thick=2, edge_col=4, body_col=3, dark_col=2)
    draw_handle_and_hand(f3, 11, 20)
    return [f0, f1, f2, f3]


def gen_freedoom_weapons_4bpp(art_dir: Path):
    """Build 8 weapons x 4 animation frames (32x24 4bpp packed = 384 B/frame, 12,288 B total!)."""
    w_pal_rgb332 = [0x00] + [rgb_to_rgb332(r, g, b) for (r, g, b) in WEAPON_PAL_RGB[1:]]
    w_pal_quant = [(0, 0, 0)] + [rgb332_to_rgb(c) for c in w_pal_rgb332[1:]]

    def q(fname, ct=1.25, co=1.28, br=1.18, fr=0.98, dx=0, dy=0):
        return quantize_sprite(art_dir / fname, 32, 24, w_pal_quant, anchor="bottom",
                               contrast=ct, color=co, bright=br, fill_ratio=fr,
                               dx_shift=dx, dy_shift=dy)

    def enhance_rail(g, glow_boost=False):
        out = [row[:] for row in g]
        for y in range(24):
            for x in range(32):
                if out[y][x] == 15:
                    out[y][x] = 14 if (11 <= x <= 20 and y <= 15) else 15
                elif glow_boost and out[y][x] == 14 and (12 <= x <= 19 and y <= 12):
                    out[y][x] = 5
        for y in range(2, 7):
            for x in range(14, 18):
                if out[y][x] != 0:
                    out[y][x] = 5 if (15 <= x <= 16 and 3 <= y <= 5) else 14
        return out

    all_weapons = []  # 8 x 4 grids

    # 0: Combat Knife (4-frame slash!)
    all_weapons.append(gen_knife_frames())

    # 1: Pistol (idle, fire flash, slide back, settle)
    p0 = q("wp_pistol.png", 1.22, 1.25, 1.15)
    p1 = shift_grid(q("pisgb0.png", 1.25, 1.30, 1.22), 0, 1, flash_top=13)
    p2 = q("pisgc0.png", 1.25, 1.25, 1.15, dy=2)
    p3 = shift_grid(p0, 0, 1)
    all_weapons.append([p0, p1, p2, p3])

    # 2: Pump Shotgun (idle, blast recoil, pump-cock up, pump-cock down)
    s0 = q("wp_shotgun.png", 1.25, 1.30, 1.18)
    s1 = shift_grid(s0, 0, 2, flash_top=13)
    s2 = q("shtgb0.png", 1.28, 1.30, 1.20, fr=0.96)
    s3 = q("shtgc0.png", 1.28, 1.30, 1.20, fr=0.96)
    all_weapons.append([s0, s1, s2, s3])

    # 3: Double-Barreled Super Shotgun! (idle, twin blast, break-open barrels, load shells!)
    ssg0 = q("sht2a0.png", 1.28, 1.35, 1.20, fr=0.98)
    ssg1 = shift_grid(q("sht2b0.png", 1.30, 1.35, 1.25, fr=0.98), 0, 2, flash_top=13)
    ssg2 = q("sht2c0.png", 1.28, 1.35, 1.20, fr=0.98)
    ssg3 = q("sht2d0.png", 1.28, 1.35, 1.22, fr=0.98)
    all_weapons.append([ssg0, ssg1, ssg2, ssg3])

    # 4: Chaingun (idle, fire A, rotated barrel fire B, spin-down)
    c0 = q("wp_chaingun.png", 1.28, 1.20, 1.20)
    c1 = shift_grid(c0, 0, 1, flash_top=13)
    c2 = shift_grid(q("chggb0.png", 1.30, 1.25, 1.25), 0, 2, flash_top=11)
    c3 = q("chggb0.png", 1.28, 1.20, 1.18)
    all_weapons.append([c0, c1, c2, c3])

    # 5: Rocket Launcher (idle, launch recoil, bright orange flare, settle)
    r0 = q("wp_rocket.png", 1.28, 1.20, 1.18)
    r1 = shift_grid(q("misgb0.png", 1.30, 1.35, 1.25), 0, 2, flash_top=13)
    r2 = shift_grid(r0, 0, 3, flash_top=11)
    r3 = shift_grid(r0, 0, 1)
    all_weapons.append([r0, r1, r2, r3])

    # 6: Plasma Rifle (idle, cyan pulse, recoil glow, cool-down)
    pl0 = q("wp_plasma.png", 1.25, 1.35, 1.18)
    pl1 = shift_grid(q("plsgb0.png", 1.30, 1.45, 1.25), 0, 1, flash_top=14)
    pl2 = shift_grid(pl0, 0, 2, flash_top=14)
    pl3 = shift_grid(pl0, 0, 1)
    all_weapons.append([pl0, pl1, pl2, pl3])

    # 7: Railgun / Particle Cannon (idle, charge glow, blazing kick, vent cool-down)
    rg0 = enhance_rail(q("wp_bfg.png", 1.30, 1.40, 1.20, fr=1.00), False)
    rg1 = enhance_rail(q("bfggb0.png", 1.32, 1.45, 1.25, fr=1.00), True)
    rg2 = shift_grid(enhance_rail(q("bfggc0.png", 1.32, 1.45, 1.25, fr=1.00), True), 0, 2, flash_top=14)
    rg3 = shift_grid(rg0, 0, 2)
    all_weapons.append([rg0, rg1, rg2, rg3])

    packed = bytearray()
    for frames in all_weapons:
        assert len(frames) == 4
        for g in frames:
            b = pack_4bpp_row_major(g)
            assert len(b) == 384
            packed.extend(b)
    return w_pal_rgb332, bytes(packed), all_weapons


def save_weapon_preview(out_path: Path, w_pal: list[int], all_weapons) -> None:
    wp_rgb = [(0, 0, 0)] + [rgb332_to_rgb(c) for c in w_pal[1:]]
    scale = 3
    im = Image.new("RGB", (4 * (32 * scale + 8) + 8, 8 * (24 * scale + 8) + 8), (16, 16, 24))
    px = im.load()
    for wi, frames in enumerate(all_weapons):
        for fi, g in enumerate(frames):
            ox = 8 + fi * (32 * scale + 8)
            oy = 8 + wi * (24 * scale + 8)
            for y, row in enumerate(g):
                for x, idx in enumerate(row):
                    col = wp_rgb[idx] if idx else (26, 26, 36)
                    for dy in range(scale):
                        for dx in range(scale):
                            px[ox + x * scale + dx, oy + y * scale + dy] = col
    im.save(out_path)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--freedoom-dir", type=Path, default=None)
    ap.add_argument("--pal-only", action="store_true",
                    help="Regenerate 4bpp pal.bin + doom_assets_data.h without re-reading Freedoom PNGs")
    ap.add_argument("--out-bin-dir", type=Path,
                    default=Path(__file__).resolve().parents[1] / "assets_bin")
    ap.add_argument("--preview", type=Path, default=None)
    args = ap.parse_args()

    master_pal = build_master_pal_rgb332()
    pal_lut = build_pal_lut()
    w_pal_4bpp = build_weapon_pal_4bpp()
    pal_blob = bytes(pal_lut)
    args.out_bin_dir.mkdir(parents=True, exist_ok=True)
    (args.out_bin_dir / "pal.bin").write_bytes(pal_blob)

    if args.pal_only:
        tex_len = (args.out_bin_dir / "tex.bin").stat().st_size
        flat_len = (args.out_bin_dir / "flats.bin").stat().st_size
        sky_len = (args.out_bin_dir / "sky.bin").stat().st_size
        wpn_len = (args.out_bin_dir / "weapons.bin").stat().st_size
    else:
        assert args.freedoom_dir is not None, "--freedoom-dir is required unless --pal-only is set"
        pal_rgb = [(0, 0, 0)] + [rgb332_to_rgb(master_pal[i]) for i in range(1, 16)]

        walls = gen_freedoom_walls(args.freedoom_dir, pal_rgb)
        sprites = gen_freedoom_sprites(args.freedoom_dir, pal_rgb)
        flats = gen_freedoom_flats(args.freedoom_dir, pal_rgb)
        sky = gen_freedoom_skybox(args.freedoom_dir, pal_rgb)
        w_pal_rgb332, weapons_bin, all_weapons = gen_freedoom_weapons_4bpp(args.freedoom_dir)

        if args.preview:
            save_weapon_preview(args.preview, w_pal_rgb332, all_weapons)
            print(f"Saved weapon animation sheet preview to {args.preview}")

        tex_blob = bytes(b for g in (walls + sprites) for b in pack_4bpp_col_major(g))
        flat_blob = bytes(b for g in flats for b in pack_4bpp_row_major(g))
        sky_blob = bytes(pack_4bpp_col_major(sky))

        (args.out_bin_dir / "tex.bin").write_bytes(tex_blob)
        (args.out_bin_dir / "flats.bin").write_bytes(flat_blob)
        (args.out_bin_dir / "sky.bin").write_bytes(sky_blob)
        (args.out_bin_dir / "weapons.bin").write_bytes(weapons_bin)
        tex_len, flat_len, sky_len, wpn_len = len(tex_blob), len(flat_blob), len(sky_blob), len(weapons_bin)

    # Write ultra-tiny Flash header (constants + 16 B master RGB332 palette + 16 B weapon 4bpp LUT)
    out_h = Path(__file__).resolve().parents[1] / "src/doom_assets_data.h"
    mpal_str = ", ".join(f"0x{b:02X}u" for b in master_pal)
    wpal_str = ", ".join(f"0x{b:02X}u" for b in w_pal_4bpp)
    out_h.write_text(f"""/* AUTO-GENERATED by tools/gen_uzedoom_assets.py
 * All textures, flats, skybox, 4bpp COLORMAP, and 8x4-frame weapons live in UZEDOOM.DAT (SD)!
 * Only constants + 16-byte master RGB332 palette + 16-byte weapon 4bpp map remain in Flash.
 */
#ifndef UZEDOOM_ASSETS_DATA_H
#define UZEDOOM_ASSETS_DATA_H
#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#endif

#define UZ_PAL_BYTES           {len(pal_blob)}u
#define UZ_TEX_BYTES           {tex_len}u   /* 16 walls + 15 billboards (incl. walk anim), 16x16 4bpp */
#define UZ_FLAT_BYTES          {flat_len}u   /* 12 floor/ceiling flats, 16x16 4bpp */
#define UZ_SKY_BYTES           {sky_len}u   /* 64x32 4bpp Freedoom parallax skybox */

#define UZ_WEAPON_COUNT        8u
#define UZ_WEAPON_FRAMES       4u
#define UZ_WEAPON_W            32u
#define UZ_WEAPON_H            24u
#define UZ_WEAPON_FRAME_BYTES  768u    /* 32x24 4bpp index-per-byte in ESP8266 Slot 9 */
#define UZ_WEAPON_SHEET_BYTES  3072u   /* 4 frames x 768 B in ESP8266 Slot 9 */
#define UZ_WEAPON_PACKED_BYTES 1536u   /* 4 frames x 384 B 4bpp packed in SPI RAM */

/* Billboard sprite material IDs in UCP_SLOT_TEX */
#define SPR_MARINE_IDLE  16u
#define SPR_MARINE_FIRE  17u
#define SPR_MARINE_HURT  18u
#define SPR_MEDKIT       19u
#define SPR_ARMOR        20u
#define SPR_AMMO         21u
#define SPR_WEAPON       22u
#define SPR_PROJ         23u
#define SPR_SPARK        24u
#define SPR_PUFF         25u
#define SPR_BLOOD        26u
#define SPR_RAIL         27u
#define SPR_GIB          28u
#define SPR_MARINE_WALK1 29u
#define SPR_MARINE_WALK2 30u

/* Master 16-color RGB332 palette loaded into g_pal_hi/g_pal_lo on ATmega644 */
static const uint8_t uz_master_pal[16] PROGMEM = {{
    {mpal_str}
}};

/* Weapon 4bpp palette index map (0 = transparent, 1..15 -> master palette index) */
static const uint8_t uz_weapon_pal[16] PROGMEM = {{
    {wpal_str}
}};

#endif /* UZEDOOM_ASSETS_DATA_H */
""")
    print(f"Generated 4bpp SD assets in {args.out_bin_dir}: pal={len(pal_blob)}B, tex={tex_len}B, "
          f"flats={flat_len}B, sky={sky_len}B, weapons={wpn_len}B (8x4 frames)")


if __name__ == "__main__":
    main()
