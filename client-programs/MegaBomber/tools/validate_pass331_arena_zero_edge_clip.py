#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
rh=(R/'render.h').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
lo=(R/'logic.h').read_text()
bot=(R/'bot.h').read_text()
eng=(R/'engine.h').read_text()

assert '#define ARENA_START_Y 0' in (R/'arena_layout.h').read_text()
assert 'x >= (SCREEN_TILES_H*TILE_WIDTH)' in rh and 'y <= 248U' in rh
assert 'sprites[i].y>248U' in vm
assert 'if(ssx>248U)' not in vm
assert 'if(ssy>248U)' in vm and 'by=255U;' in vm and 'ty=2;' in vm
# For wrapped -7..-1, the second overlap starts at source row -signed_y.
for raw in range(249,256):
    signed_y=raw-256
    dy=raw&7
    assert 8-dy == -signed_y
assert 'Draw2bppMap' not in rh and '16*23' not in rh and 'HurryMap' not in rh
parts=re.findall(r'(?:static inline void|static void) Map20RestoreSubTile\(u8 x,u8 y\)\{(.*?)\n\}',lo,re.S)
assert len(parts)==2
for body in parts:
    assert 'rx=(u8)(x-ARENA_START_X)' in body and 'ry=(u8)(y-ARENA_START_Y)' in body
    assert 'rx>=ARENA_W*2U || ry>=ARENA_H*2U' in body
    assert 'y<ARENA_START_Y' not in body
assert 'tx=(u8)((mb_pl[target].x-ARENA_START_X)>>1);' in bot
assert 'ty=(u8)((mb_pl[target].y-ARENA_START_Y)>>1);' in bot
assert 'nonzero Y origin' not in bot and 'nonzero Y origin' not in eng
print('PASS: Y=0 arena top partial sprite clipping, safe MAP20 restore bounds, and timer-era 23-row helper removal')
