#!/usr/bin/env python3
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[1]


def s16(v: int) -> int:
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def mul_shift8(a: int, b: int) -> int:
    return s16((a * b) >> 8)


def transform(rot_cos: int, rot_sin: int, rel_x: int, rel_y: int) -> tuple[int, int]:
    view_z = s16(mul_shift8(rot_cos, rel_x) - mul_shift8(rot_sin, rel_y))
    view_x = s16(mul_shift8(rot_sin, rel_x) + mul_shift8(rot_cos, rel_y))
    return view_x, view_z


def main() -> None:
    source = (ROOT / "Draw.c").read_text()
    assert "Renderer_DrawWallView" in source
    assert "Renderer_DrawWall(" not in source
    assert "cellType < CELL_FIRST_SOLID" in source
    assert "top-left view coordinate is also affine over the cell grid" in source
    assert "Renderer_DrawCell((uint8_t)x, (uint8_t)y, viewX, viewZ)" in source
    assert "Renderer_TransformToViewSpace(x1, y1, &viewX, &viewZ)" not in source

    rng = random.Random(0x23C07D)
    for _ in range(50000):
        rot_cos = rng.randint(-256, 256)
        rot_sin = rng.randint(-256, 256)
        camera_x = rng.randint(0, 8191)
        camera_y = rng.randint(0, 6143)
        x0 = rng.randrange(32)
        y0 = rng.randrange(24)
        xd = rng.choice((-1, 1))
        yd = rng.choice((-1, 1))
        width = rng.randint(1, min(15, 32 if xd > 0 else x0 + 1))
        height = rng.randint(1, min(15, 24 if yd > 0 else y0 + 1))
        if xd > 0 and x0 + width > 32:
            x0 = 32 - width
        if yd > 0 and y0 + height > 24:
            y0 = 24 - height

        start = transform(rot_cos, rot_sin, x0 * 256 - camera_x, y0 * 256 - camera_y)
        x_step = (s16(rot_sin * xd), s16(rot_cos * xd))
        y_step = (s16(rot_cos * yd), s16(-rot_sin * yd))

        row = start
        for yi in range(height):
            current = row
            y = y0 + yi * yd
            for xi in range(width):
                x = x0 + xi * xd
                expected = transform(rot_cos, rot_sin,
                                     x * 256 - camera_x,
                                     y * 256 - camera_y)
                assert current == expected, (rot_cos, rot_sin, camera_x,
                                             camera_y, x, y, current, expected)
                current = (s16(current[0] + x_step[0]),
                           s16(current[1] + x_step[1]))
            row = (s16(row[0] + y_step[0]),
                   s16(row[1] + y_step[1]))

        # Deriving the other three corners from the top-left remains exact.
        rel_x = x0 * 256 - camera_x
        rel_y = y0 * 256 - camera_y
        tl_x, tl_z = transform(rot_cos, rot_sin, rel_x, rel_y)
        expected = (
            transform(rot_cos, rot_sin, rel_x, rel_y),
            transform(rot_cos, rot_sin, rel_x + 256, rel_y),
            transform(rot_cos, rot_sin, rel_x, rel_y + 256),
            transform(rot_cos, rot_sin, rel_x + 256, rel_y + 256),
        )
        derived = (
            (tl_x, tl_z),
            (s16(tl_x + rot_sin), s16(tl_z + rot_cos)),
            (s16(tl_x + rot_cos), s16(tl_z - rot_sin)),
            (s16(tl_x + rot_cos + rot_sin), s16(tl_z - rot_sin + rot_cos)),
        )
        assert derived == expected

    print("incremental cell-grid view transforms are bit-exact")


if __name__ == "__main__":
    main()
