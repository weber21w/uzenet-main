#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]
img=Image.open(R/'data/graphics/map1/leveltiles.png')
assert img.size==(16,624), img.size
g=(R/'gui.h').read_text()
assert '#define RESULT_TROPHY_INTRO_FRAMES 66U' in g
assert 'trophy_delay=(u8)(trophy_delay+RESULT_TROPHY_INTRO_FRAMES);' in g and 'while(intro_hold<trophy_delay || fadeActive)' in g  # pass364: per-slot landing sync
# The later result compositor remains pixel-positioned and presents one motion
# frame per VSync; pass337 replaces waypoint stepping with continuous flight.
assert 'ResultTrophyPixelFrame' in g
assert 'ResultTrophyBounceV' in g
assert 'WaitVsync(1);' in g
print('PASS: MAP1 timer-digit leveltiles source updated and result trophy keeps its delayed pixel-smooth entrance')
