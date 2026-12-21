#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text()
inc=(R/'data/graphics/mapincludes.inc').read_text()
rg=(R/'tools/rebuild_graphics.py').read_text()
for tok in ('tree_source.png','tree_defs.inc','tree_tiles.inc','tree_map.inc','tree_mask.inc'):
    assert tok not in mk, tok
    assert tok not in inc, tok
assert 'tree_source.png' not in rg
assert '../data/graphics/map3/leveltiles.png \\' in mk
print('PASS: NINJA HOUSE no longer depends on TREE TOPS files; stale files from an overlaid old checkout are ignored')
