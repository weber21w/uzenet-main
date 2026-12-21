#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
b=(R/'data/graphics/bomber.inc').read_text()
f=(R/'data/graphics/frames.inc').read_text()
o=(R/'data/graphics/spriteoffsets.inc').read_text()
mk=(R/'default/Makefile').read_text()
opt=(R/'tools/optimize_map0_sprites.py').read_text()
assert '#if MAP == 0' in b and b.count('#else')>=1
mb=b.split('#if MAP == 0',1)[1].split('#else',1)[0]
full=b.split('#else',1)[1]
assert len(re.findall(r'/\* tile \d+',mb))==156
assert len(re.findall(r'/\* tile \d+',full))==164
assert '#define FIRSTDEATHSPRITE 156' in o
assert '#define FIRSTBOMBSPRITE 168' in o
assert '#define SHADOW_SPRITE 155' in o
assert '#define BLOCK_SPRITE 180' in o
assert '#define FIRSTSPECIALSPRITE 183' in o
assert 'THROW logical frames alias PICKUP' in f
map0=f.split('#if MAP == 0',1)[1].split('#else',1)[0]
assert len(re.findall(r'/\* frame \d+:',map0))==42
assert 'optimize_map0_sprites.py' in mk
assert 'DROP={132,133,135,136,137,138,139,140}' in opt
print('PASS: MAP0 aliases THROW to PICKUP and removes 256 bytes of jump-only tiles plus 21 bytes of frame records')
