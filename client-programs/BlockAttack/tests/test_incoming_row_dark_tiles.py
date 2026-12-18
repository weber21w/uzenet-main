#!/usr/bin/env python3
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
hdr = (root / 'ba_render.h').read_text()
tiles_h = (root / 'data/blockattack_tiles.h').read_text()
render = (root / 'ba_render.c').read_text()

assert '#define BA_TILE_INCOMING_BLOCK_BASE 173u' in hdr
assert 'BA_BLOCK_INCOMING_TILE' in hdr
assert 'y == 0u' in render and 'BA_BLOCK_INCOMING_TILE' in render
m = re.search(r'BLOCKATTACK_TILE_COUNT\s+(\d+)u', tiles_h)
assert m and int(m.group(1)) == 218
print('incoming row dark-art bank: 24 tiles at IDs 173..196')
