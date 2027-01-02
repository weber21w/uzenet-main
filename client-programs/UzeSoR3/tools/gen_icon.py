#!/usr/bin/env python3
"""
gen_icon.py - Build crisp 16x16 Uzebox RGB332 ROM icon for STOFRAGE.UZE.

Draws the iconic Streets of Rage 3 chrome/gold/crimson flaming "3" emblem
over a burning midnight city skyline with a neon-cyan chrome horizon bar.

Outputs:
  - build/icon_16x16.raw (256 bytes raw RGB332 embedded at UZE header 0x4E..0x14D)
  - out/icon_preview.png (16x upscaled 256x256 preview for visual verification)
"""
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_RAW = os.path.join(ROOT, "build", "icon_16x16.raw")
OUT_PNG = os.path.join(ROOT, "out", "icon_preview.png")


def rgb332(r3, g3, b2):
    return ((b2 & 3) << 6) | ((g3 & 7) << 3) | (r3 & 7)


def rgb332_to_rgb888(c):
    return (
        ((c >> 0) & 7) * 255 // 7,
        ((c >> 3) & 7) * 255 // 7,
        ((c >> 6) & 3) * 255 // 3,
    )


def main():
    os.makedirs(os.path.dirname(OUT_RAW), exist_ok=True)
    os.makedirs(os.path.dirname(OUT_PNG), exist_ok=True)

    # Midnight skyline -> burning warehouse horizon gradient
    grid = [[0] * 16 for _ in range(16)]
    row_bg = [
        rgb332(0, 0, 1),  # 0
        rgb332(0, 0, 2),  # 1
        rgb332(0, 1, 2),  # 2
        rgb332(0, 1, 2),  # 3
        rgb332(1, 0, 2),  # 4
        rgb332(1, 0, 2),  # 5
        rgb332(2, 0, 1),  # 6
        rgb332(2, 0, 1),  # 7
        rgb332(3, 0, 1),  # 8
        rgb332(4, 1, 0),  # 9
        rgb332(5, 1, 0),  # 10
        rgb332(6, 2, 0),  # 11
        rgb332(5, 1, 0),  # 12
        rgb332(3, 0, 0),  # 13
        rgb332(2, 0, 0),  # 14
        rgb332(1, 0, 0),  # 15
    ]
    for y in range(16):
        for x in range(16):
            grid[y][x] = row_bg[y]

    # City building silhouettes + glowing windows behind the emblem
    bldg = rgb332(0, 0, 1)
    bldg_hi = rgb332(1, 1, 2)
    win_y = rgb332(7, 7, 0)
    win_o = rgb332(7, 4, 0)
    heights = [11, 10, 13, 13, 8, 9, 12, 12, 10, 9, 14, 14, 11, 12, 9, 10]
    for x, h in enumerate(heights):
        for y in range(16 - h, 15):
            grid[y][x] = bldg_hi if (x % 3 == 0 and y < 12) else bldg
    for (wx, wy, wc) in [
        (2, 4, win_y), (2, 7, win_o), (3, 5, win_y), (3, 9, win_o),
        (1, 11, win_y), (13, 5, win_y), (13, 8, win_o), (14, 10, win_y),
        (12, 12, win_o), (2, 12, win_o),
    ]:
        grid[wy][wx] = wc

    # Iconic SoR3 metallic cyan-white speed bar across top (rows 1..2)
    for x in range(1, 15):
        grid[1][x] = rgb332(7, 7, 3) if 2 <= x <= 13 else rgb332(3, 6, 3)
        grid[2][x] = rgb332(2, 5, 3) if 1 <= x <= 14 else rgb332(1, 2, 3)
    # Mini dark shadow under speed bar
    for x in range(1, 15):
        grid[3][x] = rgb332(0, 0, 0)

    # Bold 8x11 chrome-gold-crimson flaming "3" (rows 4..14, cols 4..11)
    glyph3 = [
        "11111110",  # y=4  white-hot chrome
        "11111111",  # y=5  bright gold
        "00000111",  # y=6  gold
        "00000111",  # y=7  warm gold
        "00111110",  # y=8  blazing orange
        "00111111",  # y=9  bright orange
        "00000111",  # y=10 flame orange-red
        "00000111",  # y=11 crimson
        "11000111",  # y=12 crimson
        "11111111",  # y=13 deep red
        "01111110",  # y=14 dark crimson base
    ]
    g_colors = [
        rgb332(7, 7, 3),  # white-hot top
        rgb332(7, 7, 1),  # bright gold
        rgb332(7, 7, 0),  # gold
        rgb332(7, 6, 0),  # rich yellow-gold
        rgb332(7, 5, 0),  # orange-gold
        rgb332(7, 4, 0),  # blazing orange
        rgb332(7, 3, 0),  # flame orange
        rgb332(7, 1, 0),  # crimson red
        rgb332(7, 0, 0),  # pure red
        rgb332(6, 0, 0),  # deep red
        rgb332(4, 0, 0),  # dark maroon base
    ]
    ox, oy = 4, 4

    # Crisp 1px black outline around "3"
    for gy in range(len(glyph3)):
        for gx in range(8):
            if glyph3[gy][gx] == "1":
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        px, py = ox + gx + dx, oy + gy + dy
                        if 0 <= px < 16 and 3 <= py < 16:
                            grid[py][px] = rgb332(0, 0, 0)

    # Fill flaming "3" with chrome top + specular shine on right bevel
    for gy in range(len(glyph3)):
        for gx in range(8):
            if glyph3[gy][gx] == "1":
                c = g_colors[gy]
                # Specular chrome glint on top-left corner of strokes
                if gy in (4, 8) and gx in (2, 3):
                    c = rgb332(7, 7, 2)
                grid[oy + gy][ox + gx] = c

    # Fiery street flame accent sparks along bottom left & right
    grid[14][1] = rgb332(7, 3, 0)
    grid[14][2] = rgb332(7, 6, 0)
    grid[13][2] = rgb332(7, 1, 0)
    grid[14][13] = rgb332(7, 6, 0)
    grid[14][14] = rgb332(7, 2, 0)
    grid[13][13] = rgb332(7, 3, 0)

    # Thin 1px outer metallic arcade border (preserving corners)
    for x in range(16):
        grid[0][x] = rgb332(1, 3, 3)
        grid[15][x] = rgb332(5, 1, 0)
    for y in range(1, 15):
        grid[y][0] = rgb332(1, 2, 3) if y < 8 else rgb332(4, 1, 0)
        grid[y][15] = rgb332(1, 2, 3) if y < 8 else rgb332(4, 1, 0)

    raw = bytearray()
    im = Image.new("RGB", (16, 16))
    px = im.load()
    for y in range(16):
        for x in range(16):
            c = grid[y][x]
            raw.append(c)
            px[x, y] = rgb332_to_rgb888(c)

    assert len(raw) == 256
    with open(OUT_RAW, "wb") as f:
        f.write(raw)
    im.resize((256, 256), Image.NEAREST).save(OUT_PNG)
    print(f"Wrote {OUT_RAW} (256 B) and {OUT_PNG}")


if __name__ == "__main__":
    main()
