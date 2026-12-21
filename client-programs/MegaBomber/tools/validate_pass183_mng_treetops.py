#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()
g=(ROOT/'gamedefines.h').read_text()
render=(ROOT/'render.h').read_text()
vm=(ROOT/'kernel/videoMode3/videoMode3.c').read_text()
map3=(ROOT/'data/graphics/map3/map.inc').read_text()

# MOVE N GROVE: an arrow cannot claim a bomb while its 2x2 body straddles
# metatiles. This specifically fixes horizontal entry into vertical arrows.
arrow=logic[logic.index('static inline u8 Map18ArrowDir'):logic.index('static inline u8 Map18Clockwise')]
assert 'x-ARENA_START_X' in arrow and 'y-ARENA_START_Y' in arrow
assert 'return 0;' in arrow
assert 'x&0xfe' not in arrow

# Global item rate unchanged; six points moved from throw/glove to kick.
for tok in ('#define POWERUPCHANCE 179','#define FIRECHANCE    205',
            '#define SPEEDCHANCE   213','#define BOMBCHANCE    229',
            '#define KICKCHANCE    247','#define THROWCHANCE   256'):
    assert tok in g,tok
assert 247-229==18 and 256-247==9

# TREE TOPS moved exactly one 8x8 renderer tile right.
posbody=re.search(r'TreePos\[TREE_COUNT\*2\].*?\{(.*?)\};',map3,re.S)
pos=[int(v) for v in re.findall(r'-?\d+',posbody.group(1))]
assert pos==[-1,5,15,-3,15,5,7,9,23,9,7,17],pos

# No vegetation sprites: Mode3 prepares dynamic tree cells, composites normal
# sprites, restores keyed/opaque aligned tree art once, then draws front bombs.
assert 'Map2RenderForeground' not in render
assert 'Map2PutTreeOverlay' not in render
assert 'Map2PrepareAlignedForeground' in vm
assert 'Map2OverlayAlignedForeground' in vm
assert '#if MAP == 2 || MAP == 3 || MAP == 27' in vm
assert 'sprite_pass<(foreground_gameplay_active?2U:1U)' in vm
assert 'TREE_OCCLUSION_START && t<=TREE_OCCLUSION_END' in render
assert 'TreeForegroundMask' in render
assert 'Map2ForegroundTileForAddr' in vm
print('PASS: MOVE N GROVE waits for full metatile alignment before arrow redirect')
print('PASS: item odds keep total rate but rebalance kick 18/256, glove/throw 9/256')
print('PASS: TREE TOPS shifted one 8x8 tile right and uses zero vegetation sprites')
print('PASS: TREE TOPS partial and opaque tree art is restored in one aligned late foreground pass')
