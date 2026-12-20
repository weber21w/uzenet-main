#!/usr/bin/env python3
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
text = (root / 'data' / 'blockattack_tiles.c').read_text()
vals = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', text)]
assert len(vals) == 218 * 64
for tile in range(69, 73):
    chunk = vals[tile*64:(tile+1)*64]
    assert 0xFE in chunk, (tile, 'missing transparent pixels')
    assert 0xFF in chunk, (tile, 'missing cursor pixels')
    assert set(chunk) <= {0xFE, 0xFF}, (tile, set(chunk))
print('mode3 cursor sprite tiles: ok')
