#!/usr/bin/env python3
"""Generate only the five exact semantic cube frames used by game backgrounds."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from coproc_assets import source_rect,packed,array
raw=(ROOT/'reference/qbert08-gfx.bin').read_bytes();base=source_rect(raw,128,16,16)
frames=[]
for sprite in [128,160,162,164,166]:
 masks=source_rect(raw,sprite,16,16);out=[]
 for y in range(16):
  row=[]
  for x in range(16):
   c=base[y][x]
   if y<8 and c in (8,11):c=0
   if masks[y][x] in (8,11):c=masks[y][x]
   row.append(c)
  out.append(row)
 frames.extend(packed(out))
assert set(c for b in frames for c in (b>>4,b&15))<={0,5,6,8,11}
(ROOT/'mode74/BoardSprites.inc').write_text('/* Generated from supplied graphics; 0 is transparent, 8 is old top, 11 is new top. */\n'+array('board_sprites',frames))
