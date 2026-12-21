#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib
R=Path(__file__).resolve().parents[1]
p=R/'data/graphics/map15/base_layout.png'
assert p.exists() and Image.open(p).size==(240,176)
assert hashlib.sha256(p.read_bytes()).hexdigest()=='212a74eb224610a2ac4e9ff2e68162eef1371c5ec9199a38ca7e3d9b4159217e'
assert 'CLIFF PUNCH' in (R/'data/strings.inc').read_text()
assert 'CLIFF PUNCH' in (R/'tools/build_uze_bundle.py').read_text()
report=(R/'data/graphics/map15/base_layout_tile_audit.txt').read_text()
assert '8x8 placements not found in leveltiles.png: 36' in report
assert 'unique missing 8x8 pixel patterns: 17' in report
print('PASS: MAP15 keeps the exact supplied 240x176 CLIFF PUNCH base layout and active stage name is renamed')
print('PASS: baseline/source audit is preserved: 36 unmatched placements, 17 unique missing 8x8 cliff patterns')
