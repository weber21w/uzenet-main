#!/usr/bin/env python3
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[1]


def direct(cosv, sinv, cell_x, cell_y, x, y):
    a = cosv * (x - cell_x) - sinv * (y - cell_y)
    b = sinv * (x - cell_x) + cosv * (y - cell_y)
    return a, b


def main():
    source = (ROOT / "Draw.c").read_text()
    map_source = (ROOT / "Map.c").read_text()
    assert "Frustum planes are affine over the map grid" in source
    assert "clipA += xStepA" in source
    assert "clipA += yStepA" in source
    assert "Renderer_IsFrustrumClipped" not in source
    assert "Map_GetSolidNeighborMask" in source
    assert "Map_GetSolidNeighborMask" in map_source

    rng = random.Random(0xF23)
    for _ in range(50000):
        cosv = rng.randint(-256, 256)
        sinv = rng.randint(-256, 256)
        cell_x = rng.randrange(32)
        cell_y = rng.randrange(24)
        x1 = rng.randrange(32)
        y1 = rng.randrange(24)
        xd = rng.choice((-1, 1))
        yd = rng.choice((-1, 1))
        w = rng.randint(1, min(15, 32 if xd > 0 else x1 + 1))
        h = rng.randint(1, min(15, 24 if yd > 0 else y1 + 1))
        if xd > 0 and x1 + w > 32:
            x1 = 32 - w
        if yd > 0 and y1 + h > 24:
            y1 = 24 - h

        x_step = (cosv * xd, sinv * xd)
        y_step = (-sinv * yd, cosv * yd)
        start = direct(cosv, sinv, cell_x, cell_y, x1, y1)
        row = start
        for yi in range(h):
            cur = row
            y = y1 + yi * yd
            for xi in range(w):
                x = x1 + xi * xd
                assert cur == direct(cosv, sinv, cell_x, cell_y, x, y)
                cur = (cur[0] + x_step[0], cur[1] + x_step[1])
            row = (row[0] + y_step[0], row[1] + y_step[1])

    print("incremental frustum planes exactly match per-cell multiplication")


if __name__ == "__main__":
    main()
