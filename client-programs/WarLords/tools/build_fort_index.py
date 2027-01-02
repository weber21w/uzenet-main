#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'data/field-tiles.inc').read_text().split('const unsigned char field_tiles')[0]
tiles=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]{2})',s)]
assert len(tiles)==676
cells=[at for at,t in enumerate(tiles) if 69<=t<93]
assert len(cells)==152
index=[255]*676
for bit,at in enumerate(cells):index[at]=bit
text='/* Generated fort-cell index: one bit per destructible brick. */\n'
text+='const uint8_t wl_fort_index[676] WL_FLASH={'+','.join(map(str,index))+'};\n'
text+='const uint16_t wl_fort_cells[152] WL_FLASH={'+','.join(map(str,cells))+'};\n'
(root/'data/fort_index.inc').write_text(text)
# Classic: three brick courses on the two inward-facing sides of each corner.
# Bevel the outermost corner: 39 cells minus that cell = 38 bricks per fort.
classic=[0]*676
for y in range(26):
 for x in range(26):
  if x in (0,25) or y in (0,25):classic[y*26+x]=68
for p,color in enumerate((0,1,3,2)):
 for y in range(1,9):
  for x in range(1,9):
   if (x<6 and y<6) or (x==8 and y==8):continue
   xx=25-x if p&1 else x;yy=25-y if p&2 else y
   classic[yy*26+xx]=69+color*4+((min(x,y)-1)&3)
 for y in range(2):
  for x in range(2):classic[((22 if p&2 else 2)+y)*26+(22 if p&1 else 2)+x]=93+color*2+x+y*12
cells=[at for at,t in enumerate(classic) if 69<=t<93];assert len(cells)==152
index=[255]*676
for bit,at in enumerate(cells):index[at]=bit
text+='const uint8_t wl_classic_map[676] WL_FLASH={'+','.join(map(str,classic))+'};\n'
text+='const uint8_t wl_classic_index[676] WL_FLASH={'+','.join(map(str,index))+'};\n'
text+='const uint16_t wl_classic_cells[152] WL_FLASH={'+','.join(map(str,cells))+'};\n'
(root/'data/fort_index.inc').write_text(text)
