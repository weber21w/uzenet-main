#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
l=(R/'logic.h').read_text()
o=(R/'data/graphics/map4/tileoffsets.inc').read_text()
assert 'static __attribute__((noinline,noclone)) u8 MinecartRouteXY' in l
assert 'static __attribute__((noinline,noclone)) u8 MinecartTravelDir' in l
assert "if((a&0xf0)!=(b&0xf0)) return (b>a)?RIGHT:LEFT;" in l
assert 'return ((b&15)>(a&15))?DOWN:UP;' in l
assert 'player_x[p]=m->x;\n      player_y[p]=m->y;' in l
assert 'RAM_TILES_COUNT+WALL_START+4' in l
assert 'vram[o]=(u8)(vram[o]+d);' in l and 'vram[o+1]=(u8)(vram[o+1]+d);' in l
# The two immutable wall frames are contiguous 2x2 metatiles whose raw fragment
# IDs differ by exactly four; compare after the RAM-tile offset, then add/sub 4.
assert '#define WALL_END WALL_START+7' in o
assert 'if(d>8) d=8;' not in l[l.index('static inline __attribute__((always_inline)) void MinecartDebrisRender'):l.index('#endif', l.index('static inline __attribute__((always_inline)) void MinecartDebrisRender'))]
print('PASS pass249: MAP4 route helpers outlined; two-frame walls toggle directly; dead debris clamp removed')
