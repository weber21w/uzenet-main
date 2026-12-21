#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import json, re
R=Path(__file__).resolve().parents[1]

# The replacement keeps TREE TOPS' bundle slot (MAP3) but removes its heavy
# foreground implementation entirely.
# Extra authored source slots are retained but need not be compiled.  Match
# read_tiles()'s sheet contract rather than pinning an older source height.
cfg=json.loads((R/'data/graphics/graphics_manifest.json').read_text())['maps']['3']
with Image.open(R/'data/graphics/map3/leveltiles.png') as sheet:
    w,h=sheet.size
assert w == 16 and h % 8 == 0, f'MAP3 tile sheet must be 16 pixels wide and 8-pixel aligned; got {w}x{h}'
required=cfg['base_tiles'] + cfg['special_tiles']
assert (h // 8) * 2 >= required, f'MAP3 tile sheet needs {required} tiles; got {(h // 8) * 2}'
assert Image.open(R/'data/previews/preview3.png').size == (112,112)

inc=(R/'data/graphics/mapincludes.inc').read_text()
assert '#elif MAP == 3' in inc
assert '#include "map3/tree_defs.inc"' not in inc
assert '#include "map3/tree_map.inc"' not in inc

# A user may overlay a new pass onto an older working tree, which does not delete
# retired files.  What matters is that none of the TREE TOPS sources/generated
# banks are referenced by the active build or include graph.
make=(R/'default/Makefile').read_text()
for name in ('tree_source.png','tree_defs.inc','tree_tiles.inc','tree_map.inc','tree_mask.inc'):
    assert name not in inc, name
    assert name not in make, name

live='\n'.join((R/p).read_text() for p in [
    'logic.h','render.h','rendermisc.h','kernel/videoMode3/videoMode3.c',
    'data/graphics/map3/tileoffsets.inc','data/graphics/map3/map.inc'])
for tok in ('Map2Tree','TreePos','TREE_TILE_START','TREE_PARTIAL_START','TREE_OCCLUSION_START'):
    assert tok not in live, tok

# MAP3 retains its small gameplay gimmick bank, without tree foreground IDs.
off=(R/'data/graphics/map3/tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 12' in off and 'TRAMPOLINE_START' in off and 'TRAPDOOR_CLOSED_START' in off
assert '#define SPECIAL_FOREGROUND_START 255' in off
assert '#define SPECIAL_OCCLUSION_START 255' in off

# Maximum-softblock template is the conventional 15x11 arena and is randomized
# by the same shared pass as the normal maps.
m=(R/'data/graphics/map3/map.inc').read_text()
body=m.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
toks=[x.strip() for x in re.sub(r'/\*.*?\*/','',body,flags=re.S).replace('\n',' ').split(',') if x.strip()]
assert len(toks)==165
assert toks.count('B') >= 80
assert toks.count('P') == 4
assert toks.count('Q') == 4 and toks.count('T') == 1

strings=(R/'data/strings.inc').read_text()
bundle=(R/'tools/build_uze_bundle.py').read_text()
assert '"NINJA HOUSE\\0"' in strings
assert '"TREETOPS\\0"' not in strings
assert '"NINJA HOUSE"' in bundle and '"TREETOPS"' not in bundle

# The generator itself no longer depends on tree_source.png and must keep MAP3
# on the generic tile path.
rg=(R/'tools/rebuild_graphics.py').read_text()
assert 'tree_source.png' not in rg
assert 'MAP3 NINJA HOUSE is foreground-free' in rg

print(f'PASS: TREE TOPS removed; MAP3 is NINJA HOUSE using supplied {w}x{h} tiles, generic max-softblock randomization, and no tree foreground compositor')
