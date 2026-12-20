#!/usr/bin/env python3
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
vals = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', (root/'data/blockattack_tiles.c').read_text())]
assert len(vals) == 218 * 64

# Cursor composites 97..132 are opaque underlying art plus a white bracket.
for tile in range(97, 133):
    chunk = vals[tile*64:(tile+1)*64]
    assert 0xFF in chunk, tile
    assert 0xFE not in chunk, (tile, 'split cursor tile must not rely on Mode 3 transparency')

# Normal-color cursor tiles preserve non-white art, i.e. they are not blank bracket sprites.
for tile in range(97, 121):
    chunk = vals[tile*64:(tile+1)*64]
    assert any(v not in (0x00, 0xFF) for v in chunk), tile

print('split-scroll cursor composite tiles: ok')
