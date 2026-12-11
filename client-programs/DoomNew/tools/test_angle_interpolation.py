#!/usr/bin/env python3
"""Check the compact interpolation against the reference 1024-angle formula."""
from pathlib import Path
import gen_hot_map as tables
from build_flash_bundle import LEVELS

root = Path(__file__).resolve().parents[1]
sources = [tables.flat((root / 'DoomWireframe.c').read_text(), 'doom_fast_sin256_q1')]
sources[0] = [v * 2 for v in sources[0]]
for code in LEVELS:
    name = code.lower()
    text = (root / 'maps' / f'doom_map_{name}.h').read_text()
    quarter = tables.flat(text, 'doom_sin_q')
    compact = tables.macro(text, 'DOOM_COMPACT_SIN_Q', 0)
    source = []
    for angle in range(256):
        quadrant, index = divmod(angle, 64)
        if quadrant & 1:
            index = 64 - index
        value = 256 if compact and index >= 62 else quarter[index]
        source.append(-value if quadrant & 2 else value)
    sources.append(source)
for source in sources:
    for angle in range(1024):
        base, fraction = divmod(angle, 4)
        value = source[base]
        delta = source[(base + 1) & 255] - value
        assert abs(delta) <= 8
        old = value + ((delta * fraction + 2) // 4) if delta >= 0 else value - ((-delta * fraction + 2) // 4)
        step = (abs(delta) * fraction + 2) >> 2
        new = value - step if delta < 0 else value + step
        assert old == new, (angle, old, new)
print('PASS: all 1024 angles remain identical for every sine-table layout')
