#!/usr/bin/env python3
"""Check that the shipped GUI retains UzeMOD's original visible pixels."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
def bytes_in(s):return [int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+',re.sub(r'//[^\n]*','',s))]
original=(r/'data/uzemod_gui_tiles.inc').read_text()
raw=bytes_in(original.split('tile_data[] PROGMEM={',1)[1].split('};',1)[0])
generated=(r/'data/radio_mode3_tiles.h').read_text()
tiles=bytes_in(generated.split('radio_mode3_tiles[] PROGMEM = {',1)[1].split('};',1)[0])
assert tiles[:128*64]==raw[:128*64], 'Font/background pixels were changed'
assert tiles[128*64:129*64]==[0xfe if c==0xc7 else c for c in raw[129*64:130*64]],'Cursor outline changed'
assert tiles[129*64:137*64]==raw[130*64:138*64],'Original window frame changed'
maps=generated.split('radio_transport_tiles[10][2][4] PROGMEM = {',1)[1].split('};',1)[0]
ids=list(map(int,re.findall(r'\d+',maps)))
for action,source_action in enumerate((0,2,3,None,5,6,8,9,10,11)):
 if source_action is None:continue # Radio-specific Stop symbol.
 for pressed,name in enumerate(('buttons_map','pressed_map')):
  source=original.split(name+'[] PROGMEM ={',1)[1].split('};',1)[0]
  m=bytes_in(source)
  indices=[m[source_action*2],m[source_action*2+1],m[26+source_action*2],m[27+source_action*2]]
  for cell,expected in enumerate(indices):
   tile=ids[action*8+pressed*4+cell]
   assert tiles[tile*64:(tile+1)*64]==raw[expected*64:(expected+1)*64],(action,pressed,cell)
# Every composite level preserves its background frame except for lit bars.
eq=generated.split('radio_eq_border_tiles[3][9] PROGMEM = {',1)[1].split('};',1)[0]
eq=list(map(int,re.findall(r'\d+',eq)))
for kind,frame in enumerate((131,129,130)):
 for height in range(9):
  tile=eq[kind*9+height]
  for y in range(8):
   for x in range(8):
    expected=tiles[(137+height)*64+y*8+x] if x<7 and y>=8-height else tiles[frame*64+y*8+x]
    assert tiles[tile*64+y*8+x]==expected,(tile,height,x,y)
print('PASS: original UzeMOD font, whitespace, cursor outline, frames and normal/dark button pixels')
