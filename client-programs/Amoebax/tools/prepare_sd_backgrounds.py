#!/usr/bin/env python3
"""Prepare the eight supplied 240x208 stage backgrounds for gconvert.

Mode 3 cannot keep every unique 8x8 background tile in AVR SRAM at once.
Each stage is reduced to a small per-stage dictionary. Black is map value
0xff and uses the normal ROM blank tile. Only tiles which remain visible after
the gameplay wells are cleared participate in the dictionary; hidden well
artwork is discarded because AX_RenderBeginMatch overwrites it before display.

This stage only creates PNG tile atlases and binary tile maps. gconvert is the
next Makefile step and performs the final Uzebox BBGGGRRR pixel conversion.
Only Pillow is required, matching the existing Amoebax asset generator.
"""
from pathlib import Path
from collections import Counter
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "Assets" / "backgrounds.png"
OUT = ROOT / "data" / "sd"
THEMES = 7
W, H = 240, 208
TW = TH = 8
MAP_W, MAP_H = W // TW, H // TH
USER_TILES = 15


def survives_well_clear(tx, ty):
    # Rows 0/25 and the outer/center columns remain from the SD background.
    # Both 12-tile wells are overwritten by AX_RenderBeginMatch before VSync.
    return ty == 0 or ty == MAP_H - 1 or tx in (0, 13, 14, 15, 16, 29)


def enc332(rgb):
    r, g, b = rgb
    return (b & 0xC0) | ((g & 0xE0) >> 2) | ((r & 0xE0) >> 5)


def dec332(v):
    return ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7,
            ((v >> 6) & 3) * 255 // 3)


RGB = [dec332(v) for v in range(256)]
COLOR_DIST = [[0] * 256 for _ in range(256)]
for a in range(256):
    ar, ag, ab = RGB[a]
    for b in range(256):
        br, bg, bb = RGB[b]
        COLOR_DIST[a][b] = (ar-br)*(ar-br) + (ag-bg)*(ag-bg) + (ab-bb)*(ab-bb)


def tile_dist(a, b):
    return sum(COLOR_DIST[x][y] for x, y in zip(a, b))


def tile_to_image(tile):
    out = Image.new('RGB', (8, 8))
    out.putdata([RGB[v] for v in tile])
    return out


def save_gconvert_png8(path, tiles):
    """Write a true indexed PNG-8 accepted by Uzebox gconvert.

    Pixel indices are the corresponding BBGGGRRR values, and the PNG palette
    maps those indices back to their display RGB colors.  This avoids Pillow
    silently writing an RGB/RGBA PNG, which gconvert 1.7 rejects.
    """
    out = Image.new('P', (USER_TILES * TW, TH), 0)
    palette = []
    for r, g, b in RGB:
        palette.extend((r, g, b))
    out.putpalette(palette)
    pixels = bytearray(USER_TILES * TW * TH)
    for ti, tile in enumerate(tiles):
        for y in range(TH):
            dst = y * (USER_TILES * TW) + ti * TW
            src = y * TW
            pixels[dst:dst + TW] = tile[src:src + TW]
    out.putdata(pixels)
    out.save(path, format='PNG', optimize=False)


def weighted_medoids(unique, weights, k):
    n = len(unique)
    if n <= k:
        return list(range(n)), [[tile_dist(a, b) for b in unique] for a in unique]
    dist = [[0] * n for _ in range(n)]
    for i in range(n):
        for j in range(i + 1, n):
            d = tile_dist(unique[i], unique[j])
            dist[i][j] = dist[j][i] = d

    centers = [max(range(n), key=lambda i: weights[i])]
    min_d = [10**30] * n
    while len(centers) < k:
        c = centers[-1]
        for i in range(n):
            if dist[i][c] < min_d[i]:
                min_d[i] = dist[i][c]
        used = set(centers)
        # Frequency matters, but rare border endcaps still survive because the
        # farthest-tile term dominates when their shape is genuinely different.
        def score(i):
            if i in used:
                return -1
            freq_weight = 1 + (weights[i].bit_length() - 1)
            return min_d[i] * freq_weight
        centers.append(max(range(n), key=score))

    for _ in range(24):
        assign = [min(range(k), key=lambda ci: dist[i][centers[ci]]) for i in range(n)]
        new = []
        for ci in range(k):
            ids = [i for i, a in enumerate(assign) if a == ci]
            if not ids:
                new.append(centers[ci])
                continue
            new.append(min(ids, key=lambda cand: sum(dist[cand][j] * weights[j] for j in ids)))
        if new == centers:
            break
        centers = new
    return centers, dist


def prepare_theme(crop, theme):
    crop = crop.convert('RGB')
    px = crop.load()
    tiles = []
    for ty in range(MAP_H):
        for tx in range(MAP_W):
            vals = bytearray()
            for y in range(TH):
                for x in range(TW):
                    vals.append(enc332(px[tx*TW+x, ty*TH+y]))
            tiles.append(bytes(vals))

    black = bytes(64)
    counts = Counter(
        tile for idx, tile in enumerate(tiles)
        if tile != black and survives_well_clear(idx % MAP_W, idx // MAP_W)
    )
    unique = list(counts)
    weights = [counts[t] for t in unique]
    centers, dist = weighted_medoids(unique, weights, USER_TILES)
    reps = [unique[i] for i in centers]
    while len(reps) < USER_TILES:
        reps.append(black)

    lookup = {}
    for i, tile in enumerate(unique):
        lookup[tile] = min(range(len(centers)), key=lambda ci: dist[i][centers[ci]])

    map_bytes = bytearray()
    recon = Image.new('RGB', (W, H), (0, 0, 0))
    for idx, tile in enumerate(tiles):
        ty, tx = divmod(idx, MAP_W)
        if tile == black or not survives_well_clear(tx, ty):
            # Hidden well positions are immediately replaced by AX_ClearMetatile.
            map_bytes.append(0xff)
            rep = black
        else:
            ri = lookup[tile]
            map_bytes.append(ri)
            rep = reps[ri]
        recon.paste(tile_to_image(rep), (tx*TW, ty*TH))

    # gconvert 1.7 only accepts palette-indexed PNG-8 input.  Keep the
    # reconstruction preview RGB, but write the actual tile atlas as mode P.
    save_gconvert_png8(OUT / f'bg{theme}_tiles.png', reps)
    (OUT / f'bg{theme}.map').write_bytes(map_bytes)
    recon.save(OUT / f'bg{theme}_reconstructed.png')

    xml = f'''<?xml version="1.0" ?>\n<gfx-xform version="1">\n\t<input file="../data/sd/bg{theme}_tiles.png" type="png" tile-width="8" tile-height="8" />\n\t<output file="../data/sd/bg{theme}_tiles.inc">\n\t\t<tiles var-name="ax_bg{theme}_tiles"/>\n\t</output>\n</gfx-xform>\n'''
    (OUT / f'bg{theme}.gconvert.xml').write_text(xml)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    src = Image.open(SRC).convert('RGB')
    if src.size != (W, THEMES * H):
        raise SystemExit(f'expected exactly {W}x{THEMES*H} ({THEMES} stacked backgrounds), got {src.size}')

    images = [src.crop((0, theme * H, W, theme * H + H))
              for theme in range(THEMES)]

    for theme, im in enumerate(images):
        prepare_theme(im, theme)
    print(f'prepared {THEMES} backgrounds: {USER_TILES} visible-background user tiles + {MAP_W}x{MAP_H} map each')


if __name__ == '__main__':
    main()

