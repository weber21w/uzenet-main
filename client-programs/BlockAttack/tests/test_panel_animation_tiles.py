#!/usr/bin/env python3
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
vals = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', (root/'data/blockattack_tiles.c').read_text())]
assert len(vals) == 218 * 64

# Alternate bank 149..172 contains a complete visibly different frame per color.
changed = 0
for color in range(6):
    for quad in range(4):
        a = (10 + color*4 + quad) * 64
        b = (149 + color*4 + quad) * 64
        if vals[a:a+64] != vals[b:b+64]:
            changed += 1
assert changed >= 18, changed

# Corrected bank ordering: 97..132 remain opaque cursor composites.
for tile in range(97, 133):
    chunk = vals[tile*64:(tile+1)*64]
    assert 0xFF in chunk
    assert 0xFE not in chunk

print('panel art/idle animation tile banks: ok')
