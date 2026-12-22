#!/usr/bin/env python3
"""Turns marquee_host output into PNGs.

For each NAME.fb / NAME.ccc pair it writes NAME.png: the 8bpp framebuffer on
the left and, on the right, the CCC stream decoded the way the 644 kernel
shows it (4x4 blocks of two colours), both scaled up. Also writes
contact.png with every shot, and walk.gif if walk frames exist.

usage: frames_to_png.py DIR [SCALE]
"""
import glob
import os
import sys

from PIL import Image

W, H = 128, 80
HUD_H = 16

DIGITS = {                                   # 3x5 font
    '0': ['111', '101', '101', '101', '111'], '1': ['010', '110', '010', '010', '111'],
    '2': ['111', '001', '111', '100', '111'], '3': ['111', '001', '011', '001', '111'],
    '4': ['101', '101', '111', '001', '001'], '5': ['111', '100', '111', '001', '111'],
    '6': ['111', '100', '111', '101', '111'], '7': ['111', '001', '010', '010', '010'],
    '8': ['111', '101', '111', '101', '111'], '9': ['111', '101', '111', '001', '111'],
}
ICONS = {
    'armor': ['01110', '11111', '11111', '01110', '00100'],
    'life': ['00100', '00100', '11111', '00100', '00100'],
    'ammo': ['01010', '01010', '01010', '11111', '11111'],
}


def rgb332(c):
    r, g, b = (c >> 5) & 7, (c >> 2) & 7, c & 3
    return (r * 255 // 7, g * 255 // 7, b * 255 // 3)


PAL = [rgb332(c) for c in range(256)]


def fb_image(data):
    img = Image.new('RGB', (W, H))
    img.putdata([PAL[c] for c in data[:W * H]])
    return img


def ccc_image(data):
    bw = W // 4
    img = Image.new('RGB', (W, H))
    px = img.load()
    row_bytes = 4 * bw
    for br in range(H // 4):
        base = br * row_bytes
        for b in range(bw):
            fg = PAL[data[base + 2 * b]]
            bg = PAL[data[base + 2 * b + 1]]
            hi = data[base + 2 * bw + b]
            lo = data[base + 3 * bw + b]
            rows = [hi >> 4, hi & 15, lo >> 4, lo & 15]
            for y in range(4):
                for x in range(4):
                    px[b * 4 + x, br * 4 + y] = fg if rows[y] & (8 >> x) else bg
    return img


def hud_image(armor=100, life=100, ammo=24, team=(255, 40, 10)):
    """A mockup of the 16-line status bar the 644 draws under the view:
    riveted copper and brass, three counters and the player's visor."""
    img = Image.new('RGB', (W, HUD_H), (20, 14, 10))
    px = img.load()
    copper, brass, hi, dark = (140, 76, 34), (182, 130, 52), (255, 220, 160), (5, 5, 18)
    for x in range(W):
        px[x, 0] = hi
        px[x, 1] = brass
        px[x, HUD_H - 1] = dark
        px[x, HUD_H - 2] = (90, 50, 20)
        for y in range(2, HUD_H - 2):
            px[x, y] = copper if (y + x // 2) % 9 else (120, 64, 28)

    def panel(x0, x1):
        for y in range(3, HUD_H - 3):
            for x in range(x0, x1):
                px[x, y] = (12, 10, 16)
        for x in range(x0, x1):
            px[x, 3] = dark
            px[x, HUD_H - 4] = (160, 110, 60)
        px[x0 - 2, 4] = px[x1 + 1, 4] = hi           # rivets
        px[x0 - 2, HUD_H - 5] = px[x1 + 1, HUD_H - 5] = hi

    def draw(glyph, x0, y0, col):
        for y, row in enumerate(glyph):
            for x, bit in enumerate(row):
                if bit == '1':
                    px[x0 + x, y0 + y] = col

    def counter(x0, icon, value, col):
        panel(x0, x0 + 22)
        draw(ICONS[icon], x0 + 1, 5, col)
        for i, ch in enumerate('%3d' % value):
            if ch != ' ':
                draw(DIGITS[ch], x0 + 8 + i * 4, 5, (255, 200, 60))

    counter(4, 'armor', armor, (120, 160, 220))
    counter(32, 'life', life, (230, 40, 30))
    counter(102, 'ammo', ammo, (200, 170, 90))
    # the portrait: your helmet, visor in team colour
    panel(57, 72)
    for y in range(4, HUD_H - 4):
        for x in range(59, 70):
            if (x in (59, 69)) and y in (4, HUD_H - 5):
                continue
            px[x, y] = (73, 73, 85) if x < 66 else (36, 36, 60)
            if x == 59 or y == 4:
                px[x, y] = (146, 146, 150)
    for x in range(60, 69):
        px[x, 7] = team
        px[x, 8] = tuple(c // 2 for c in team)
    for y in range(8, 11):
        px[64, y] = dark
    # weapon slots
    for i in range(4):
        x0 = 82 + i * 5
        for y in range(5, 10):
            for x in range(x0, x0 + 4):
                px[x, y] = (255, 200, 60) if i == 1 else (60, 40, 20)
    return img


def with_hud(view, scale):
    out = Image.new('RGB', (W, H + HUD_H))
    out.paste(view, (0, 0))
    out.paste(hud_image(), (0, H))
    return out.resize((W * scale, (H + HUD_H) * scale), Image.NEAREST)


def pair(d, name, scale):
    fb = open(os.path.join(d, name + '.fb'), 'rb').read()
    cc = open(os.path.join(d, name + '.ccc'), 'rb').read()
    a = with_hud(fb_image(fb), scale)
    b = with_hud(ccc_image(cc), scale)
    out = Image.new('RGB', (W * scale * 2 + scale * 2, (H + HUD_H) * scale), (40, 40, 40))
    out.paste(a, (0, 0))
    out.paste(b, (W * scale + scale * 2, 0))
    return out


def main():
    d = sys.argv[1]
    scale = int(sys.argv[2]) if len(sys.argv) > 2 else 4
    names = sorted(os.path.basename(p)[:-3] for p in glob.glob(os.path.join(d, '*.fb')))
    shots = [n for n in names if not n.startswith(('walk', 'boom', 'arms'))]
    arms = [n for n in names if n.startswith('arms')]
    walk = [n for n in names if n.startswith('walk')]
    boom = [n for n in names if n.startswith('boom')]
    tiles = []
    for n in shots:
        img = pair(d, n, scale)
        img.save(os.path.join(d, n + '.png'))
        tiles.append(img)
    if tiles:
        tw, th = tiles[0].size
        cols = 2
        rows = (len(tiles) + cols - 1) // cols
        sheet = Image.new('RGB', (cols * tw + (cols - 1) * 8, rows * th + (rows - 1) * 8), (0, 0, 0))
        for i, t in enumerate(tiles):
            sheet.paste(t, ((i % cols) * (tw + 8), (i // cols) * (th + 8)))
        sheet.save(os.path.join(d, 'contact.png'))
    if walk:
        frames = [with_hud(ccc_image(open(os.path.join(d, n + '.ccc'), 'rb').read()), 3)
                  for n in walk]
        frames[0].save(os.path.join(d, 'walk.gif'), save_all=True, append_images=frames[1:],
                       duration=33, loop=0)
    if arms:
        frames = [with_hud(ccc_image(open(os.path.join(d, n + '.ccc'), 'rb').read()), 3)
                  for n in arms]
        frames[0].save(os.path.join(d, 'arms.gif'), save_all=True, append_images=frames[1:],
                       duration=33, loop=0)
    if boom:
        frames = [with_hud(ccc_image(open(os.path.join(d, n + '.ccc'), 'rb').read()), 3)
                  for n in boom]
        frames[0].save(os.path.join(d, 'boom.gif'), save_all=True, append_images=frames[1:],
                       duration=33, loop=0)
    print('%d shots, %d walk frames -> %s' % (len(shots), len(walk), d))


if __name__ == '__main__':
    main()
