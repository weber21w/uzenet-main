#!/usr/bin/env python3
"""Verify capped wall columns and quotient/remainder wall-height stepping."""
from __future__ import annotations

import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEIGHT = 64


def old_column(initial: int, y1: int, y2: int, pattern: int) -> int:
    if y2 < y1 or y2 < 0 or y1 >= HEIGHT:
        return initial
    lo = max(y1, 0)
    hi = min(y2, HEIGHT - 1)
    result = initial
    for y in range(lo, hi + 1):
        bit = 1 << y
        if pattern & (1 << (y & 7)):
            result |= bit
        else:
            result &= ~bit
    if 0 <= y1 < HEIGHT:
        result &= ~(1 << y1)
    if 0 <= y2 < HEIGHT:
        result &= ~(1 << y2)
    return result


def new_column(initial: int, y1: int, y2: int, pattern: int) -> int:
    # Logical model of Screen_DrawVLineCapped().
    if y2 < y1 or y2 < 0 or y1 >= HEIGHT:
        return initial
    lo = max(y1, 0)
    hi = min(y2, HEIGHT - 1)
    result = initial
    for y in range(lo, hi + 1):
        bit = 1 << y
        is_cap = (y == y1 and y1 >= 0) or (y == y2 and y2 < HEIGHT)
        if is_cap:
            result &= ~bit
        elif pattern & (1 << (y & 7)):
            result |= bit
        else:
            result &= ~bit
    return result


def old_heights(w1: int, w2: int, dx: int) -> tuple[list[int], list[list[int]]]:
    dw = abs(w2 - w1)
    step = 1 if w1 < w2 else -1
    err = dx // 2
    w = w1
    values: list[int] = []
    connectors: list[list[int]] = []
    for column in range(dx + 1):
        values.append(w)
        points: list[int] = []
        if column < dx:
            err -= dw
            while err < 0:
                w += step
                err += dx
                if err < 0 and 0 <= w <= HEIGHT // 2:
                    points.append(w)
        connectors.append(sorted(points))
    return values, connectors


def new_heights(w1: int, w2: int, dx: int) -> tuple[list[int], list[list[int]]]:
    dw = abs(w2 - w1)
    step = 1 if w1 < w2 else -1
    base = 0
    rem = dw
    while rem >= dx:
        rem -= dx
        base += 1
    if step < 0:
        base = -base

    err = dx // 2
    w = w1
    values: list[int] = []
    connectors: list[list[int]] = []
    for column in range(dx + 1):
        values.append(w)
        points: list[int] = []
        if column < dx:
            next_w = w + base
            err -= rem
            if err < 0:
                next_w += step
                err += dx
            lo = max(min(w, next_w) + 1, 0)
            hi = min(max(w, next_w) - 1, HEIGHT // 2)
            points = list(range(lo, hi + 1)) if lo <= hi else []
            w = next_w
        connectors.append(points)
    return values, connectors


def main() -> None:
    screen = (ROOT / "Screen.c").read_text()
    draw = (ROOT / "Draw.c").read_text()
    profiler = (ROOT / "SpeedProfiler.c").read_text()

    assert "void Screen_DrawVLineCapped" in screen
    assert "Screen_DrawVLineCapped(x" in draw
    assert "Renderer_DrawWallEdgeConnector" in draw
    assert "wBaseStep = 0;" in draw
    assert "while(wRemainder >= dx)" in draw
    assert "while(werror < 0)" not in draw[draw.index("Renderer_DrawWallSegment"):draw.index("Renderer_TransformToViewSpace")]
    assert "Font_PrintChar('T', 2, 24" in profiler
    assert "Font_PrintChar('C', 2, 104" in profiler
    assert "DISPLAY_WIDTH * 3U" in profiler

    rng = random.Random(0xC07D)
    patterns = (0x00, 0x55, 0xAA, 0xFF)
    for y1 in range(-64, 65):
        for y2 in range(y1, 128):
            for pattern in patterns:
                initial = rng.getrandbits(64)
                assert old_column(initial, y1, y2, pattern) == new_column(initial, y1, y2, pattern)

    for dx in range(1, 128):
        for w1, w2 in ((0, 0), (0, 128), (128, 0), (1, 127), (127, 1),
                       (31, 33), (33, 31), (64, 64)):
            assert old_heights(w1, w2, dx) == new_heights(w1, w2, dx)
    for _ in range(20000):
        dx = rng.randrange(1, 128)
        w1 = rng.randrange(0, 257)
        w2 = rng.randrange(0, 257)
        assert old_heights(w1, w2, dx) == new_heights(w1, w2, dx)

    print("wall column caps and constant-work height interpolation are bit-exact")


if __name__ == "__main__":
    main()
