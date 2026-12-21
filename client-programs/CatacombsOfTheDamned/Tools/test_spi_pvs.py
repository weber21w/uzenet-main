#!/usr/bin/env python3
"""Regression checks for the four-bin SPI-RAM potential-visibility cache."""
from pathlib import Path
import random, re

ROOT = Path(__file__).resolve().parents[1]
W, H = 32, 24
RUNTIME_MASK_BYTES = H
DIRECTION_BINS = 4
RECORD_BYTES = RUNTIME_MASK_BYTES * DIRECTION_BINS
SOURCE_COUNT = (W - 2) * (H - 2)
DATA_ADDR = 0x0000
DIRECTION_MARGIN = 4


def direction_allows(sx, sy, x, y, b):
    dx, dy = x - sx, y - sy
    score = (dx + dy, -dx + dy, -dx - dy, dx - dy)[b]
    return score >= -DIRECTION_MARGIN


def build_pvs(solid, sx, sy, direction_bin):
    visible = [[False] * W for _ in range(H)]
    visible[sy][sx] = True

    def open_reachable(x, y):
        return visible[y][x] and not solid[y][x]

    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        x, y = sx + dx, sy + dy
        px, py = sx, sy
        while 0 <= x < W and 0 <= y < H:
            if not open_reachable(px, py) or not direction_allows(sx, sy, x, y, direction_bin):
                break
            visible[y][x] = True
            px, py = x, y
            x += dx
            y += dy

    for dx, dy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        y = sy + dy
        while 0 <= y < H:
            x = sx + dx
            while 0 <= x < W:
                px, py = x - dx, y - dy
                if (direction_allows(sx, sy, x, y, direction_bin) and
                        (open_reachable(px, y) or open_reachable(x, py) or open_reachable(px, py))):
                    visible[y][x] = True
                x += dx
            y += dy
    return visible


def compress_visible(visible):
    out = [0] * H
    for y in range(H):
        for x in range(W):
            if visible[y][x]:
                out[y] |= 1 << (x >> 2)
    return out


def build_omni(solid, sx, sy):
    visible = [[False] * W for _ in range(H)]
    visible[sy][sx] = True

    def open_reachable(x, y):
        return visible[y][x] and not solid[y][x]

    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        x, y = sx + dx, sy + dy
        px, py = sx, sy
        while 0 <= x < W and 0 <= y < H:
            if not open_reachable(px, py):
                break
            visible[y][x] = True
            px, py = x, y
            x += dx
            y += dy

    for dx, dy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        y = sy + dy
        while 0 <= y < H:
            x = sx + dx
            while 0 <= x < W:
                px, py = x - dx, y - dy
                if open_reachable(px, y) or open_reachable(x, py) or open_reachable(px, py):
                    visible[y][x] = True
                x += dx
            y += dy
    return visible


def fast_directional_masks(solid, sx, sy):
    omni = compress_visible(build_omni(solid, sx, sy))
    out = [[0] * H for _ in range(4)]
    for y in range(H):
        dy = y - sy
        for bucket in range(8):
            left = bucket * 4
            right = left + 3
            allowed = (
                (right - sx) + dy >= -DIRECTION_MARGIN,
                -(left - sx) + dy >= -DIRECTION_MARGIN,
                -(left - sx) - dy >= -DIRECTION_MARGIN,
                (right - sx) - dy >= -DIRECTION_MARGIN,
            )
            if omni[y] & (1 << bucket):
                for b in range(4):
                    if allowed[b]:
                        out[b][y] |= 1 << bucket
    return out


def grid_cells_on_segment(x0, y0, x1, y1):
    """Amanatides/Woo traversal; corner ties include a diagonal transition."""
    import math
    cx, cy = int(math.floor(x0)), int(math.floor(y0))
    ex, ey = int(math.floor(x1)), int(math.floor(y1))
    yield cx, cy
    if (cx, cy) == (ex, ey):
        return
    dx, dy = x1 - x0, y1 - y0
    sx = 1 if dx > 0 else (-1 if dx < 0 else 0)
    sy = 1 if dy > 0 else (-1 if dy < 0 else 0)
    inf = float('inf')
    tdx = abs(1.0 / dx) if dx else inf
    tdy = abs(1.0 / dy) if dy else inf
    nx = (cx + 1 - x0) if sx > 0 else (x0 - cx)
    ny = (cy + 1 - y0) if sy > 0 else (y0 - cy)
    tmx = nx / abs(dx) if dx else inf
    tmy = ny / abs(dy) if dy else inf
    guard = 0
    while (cx, cy) != (ex, ey):
        guard += 1
        assert guard < 100
        if tmx < tmy:
            cx += sx; tmx += tdx
        elif tmy < tmx:
            cy += sy; tmy += tdy
        else:
            cx += sx; cy += sy; tmx += tdx; tmy += tdy
        yield cx, cy


def fixed_tables():
    text = (ROOT / 'LUT.h').read_text()
    body = re.search(r'const int16_t sinTable\[\] PROGMEM = \{([^}]*)\}', text, re.S).group(1)
    sint = [int(x) for x in re.findall(r'-?\d+', body)]
    assert len(sint) == 256
    sin = lambda a: sint[a & 255]
    cos = lambda a: sint[(64 - a) & 255]
    return sin, cos


SIN, COS = fixed_tables()

def renderer_cell_passes(angle, dx, dy):
    sin, cos = SIN, COS
    clip_angle = (-angle + 32) & 255
    cc, cs = cos(clip_angle), sin(clip_angle)
    a = cc * dx - cs * dy
    b = cs * dx + cc * dy
    return a >= -512 and b >= -512


def main():
    pvs_c = (ROOT / 'Pvs.c').read_text()
    pvs_h = (ROOT / 'Pvs.h').read_text()
    draw = (ROOT / 'Draw.c').read_text()
    game = (ROOT / 'Game.c').read_text()
    enemy = (ROOT / 'Enemy.c').read_text()
    makefile = (ROOT / 'default' / 'Makefile').read_text()

    assert '#define PVS_DIRECTION_BINS        4U' in pvs_c
    assert '#define PVS_DIRECTION_MARGIN      4' in pvs_c
    assert '#define PVS_RECORD_BYTES          (PVS_MASK_BYTES * PVS_DIRECTION_BINS)' in pvs_c
    assert DATA_ADDR + SOURCE_COUNT * RECORD_BYTES == 63360
    assert DATA_ADDR + SOURCE_COUNT * RECORD_BYTES < 0xFF00
    assert 'Pvs_Prepare(Renderer_camera.cellX, Renderer_camera.cellY, Renderer_camera.angle);' in draw
    assert 'directionBin = angle >> 6;' in pvs_c
    assert 'Pvs_BuildDirectionalRecords' in pvs_c
    assert 'Pvs_BucketsAtOrRightOf' in pvs_c
    assert 'Pvs_BucketsAtOrLeftOf' in pvs_c
    assert 'Pvs_GenerateFull(x, y);' in pvs_c
    assert 'Pvs_GenerateFull(x, y, directionBin)' not in pvs_c
    assert 'SpiStore_Write(PVS_SPI_PAGE, Pvs_RecordAddress(sourceIndex, 0)' in pvs_c
    assert 'PVS_FULL_MASK, PVS_RECORD_BYTES' in pvs_c
    assert 'SpiStore_Read(PVS_SPI_PAGE, Pvs_RecordAddress(sourceIndex, directionBin)' in pvs_c
    prepare = pvs_c[pvs_c.index('void Pvs_Prepare'):]
    assert 'Pvs_GenerateFull(' not in prepare
    assert 'SpiStore_Write(' not in prepare
    assert draw.count('!Pvs_TestCell((uint8_t)x, (uint8_t)y)') == 2
    assert 'Pvs_TestCell(CELL_FROM_WORLD(worldX), CELL_FROM_WORLD(worldY))' in draw
    assert '!Pvs_TestCell(' not in enemy  # directional renderer mask must not alter AI LOS
    assert 'WITH_SPI_PVS ?= 1' in makefile
    assert 'GAME_OBJECTS += Pvs.o' in makefile
    assert '#define PVS_MASK_BYTES MAP_HEIGHT' in pvs_h
    assert '#define PVS_FULL_MASK            Renderer_wBuffer' in pvs_c

    # Exhaustive geometry check: margin 4 contains every map-cell displacement
    # accepted by the renderer's real affine frustum for every one of 256 angles.
    for angle in range(256):
        b = angle >> 6
        for dy in range(-(H - 1), H):
            for dx in range(-(W - 1), W):
                if renderer_cell_passes(angle, dx, dy):
                    assert direction_allows(0, 0, dx, dy, b), (angle, dx, dy, b)

    # Randomized conservatism check with walls: any clear sampled ray whose
    # target is in the real renderer frustum must survive that direction bin.
    rng = random.Random(0xC07D)
    checked = 0
    for _ in range(24):
        solid = [[False] * W for _ in range(H)]
        for y in range(H):
            for x in range(W):
                solid[y][x] = (x == 0 or y == 0 or x == W - 1 or y == H - 1 or rng.random() < 0.23)
        opens = [(x, y) for y in range(1, H - 1) for x in range(1, W - 1) if not solid[y][x]]
        for sx, sy in rng.sample(opens, min(10, len(opens))):
            masks = [build_pvs(solid, sx, sy, b) for b in range(4)]
            fast_masks = fast_directional_masks(solid, sx, sy)
            # Fast precalc derives bins from one omnidirectional propagation.
            # It must be a superset of the previous per-bin generator.
            for b in range(4):
                old_packed = compress_visible(masks[b])
                for yy in range(H):
                    assert old_packed[yy] & ~fast_masks[b][yy] == 0, (sx, sy, b, yy)
            for _ in range(100):
                tx, ty = rng.randrange(W), rng.randrange(H)
                angle = rng.randrange(256)
                dx, dy = tx - sx, ty - sy
                if not renderer_cell_passes(angle, dx, dy):
                    continue
                x0, y0 = sx + rng.uniform(0.05, 0.95), sy + rng.uniform(0.05, 0.95)
                x1, y1 = tx + rng.uniform(0.05, 0.95), ty + rng.uniform(0.05, 0.95)
                cells = list(grid_cells_on_segment(x0, y0, x1, y1))
                if all(not solid[y][x] for x, y in cells[1:-1]):
                    assert fast_masks[angle >> 6][ty] & (1 << (tx >> 2)), (sx, sy, tx, ty, angle, cells)
                    checked += 1

    # Four-cell compression can only add visibility.
    for _ in range(100):
        rowbits = rng.getrandbits(32)
        packed = 0
        for bucket in range(8):
            if rowbits & (0xF << (bucket * 4)):
                packed |= 1 << bucket
        for x in range(32):
            if rowbits & (1 << x):
                assert packed & (1 << (x >> 2))

    print(f'fast directional SPI PVS passed: one omni propagation/source, 1x96-byte SPI write; {checked} clear rays retained')


if __name__ == '__main__':
    main()
