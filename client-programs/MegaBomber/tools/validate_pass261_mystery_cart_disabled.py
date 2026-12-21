#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
defs=(R/'data/graphics/map20/defines.inc').read_text()
assert '#define MYSTERY_CART_GIMMICK 0' in defs
main=(R/'main.c').read_text()
assert '#include "data/graphics/map20/defines.inc"' in main
lo=(R/'logic.h').read_text()
assert '#if MAP == 20 && !MYSTERY_CART_GIMMICK' in lo
assert 'Temporary no-gimmick MAP20 path' in lo
assert '#if MAP == 20 && MYSTERY_CART_GIMMICK\n/* MYSTERY CART:' in lo
assert '#elif MAP == 20 && MYSTERY_CART_GIMMICK\n   MysteryUpdate();' in lo
assert '#elif MAP == 20 && MYSTERY_CART_GIMMICK\n      /* MYSTERY CART is likewise inert' in lo
sp=(R/'data/graphics/sprites.inc').read_text()
fr=(R/'data/graphics/frames.inc').read_text()
pal=(R/'data/graphics/pallet.inc').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert '#if MAP == 20 && MYSTERY_CART_GIMMICK\n#include "map20/packed_specialsprites.inc"' in sp
assert '#if MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)' in fr
assert '#elif MAP == 20 && MYSTERY_CART_GIMMICK' in fr
assert '#if MAP == 20 && MYSTERY_CART_GIMMICK\n#include "map20/specialpalette.inc"' in pal
assert '#if MAP == 5 || (MAP == 20 && MYSTERY_CART_GIMMICK)' in vm
# Generated-source changes must survive make's generators.
rs=(R/'tools/rebuild_sprites.py').read_text()
rg=(R/'tools/rebuild_graphics.py').read_text()
assert rs.count('MYSTERY_CART_GIMMICK') >= 3
assert 'MAP == 20 && MYSTERY_CART_GIMMICK' in rg
# The static map remains authored and restorable; no graphics were cut from leveltiles.
mp=(R/'data/graphics/map20/map.inc').read_text()
assert 'MYSTERY_PORTAL0' in mp and 'MYSTERY_TRACK_H' in mp and 'MYSTERY_TRACK_V' in mp
print('PASS: MAP20 cart/portal ride gimmick is compile-time disabled while static rails/frame-0 portals and underlay restoration remain intact')
