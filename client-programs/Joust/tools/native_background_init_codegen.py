"""Checked physical destinations for the native background initialization."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
# Native scenery is rendered from flash; these four legacy objects have no reader.
DISCARDED_ROWS=(0x1c30,0x1c82,0x1c86,0x1f5c)
NAMES=('GameDLStartLutLo','GameDLStartLutHi','BackgroundSpriteGfxLoLUT',
       'BackgroundSpritePaletteWidthLUT','BackgroundSpriteGfxHiLUT','BackgroundSpriteXCoordLUT')
def game_table(name, count):
 source=(ROOT/'tools/native_game_tables_avr.S').read_text()
 body=re.search(r'^'+re.escape(name)+r':\n((?:[ \t]+\.byte [^\n]+\n)+)',source,re.M)
 assert body,name
 values=[int(value,0) for line in body[1].splitlines()
         for value in line.strip().removeprefix('.byte ').split(',')]
 assert len(values)==count and all(0<=value<=255 for value in values),name
 return values

def rows():
 tables=[game_table(name,33) for name in NAMES]
 regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_native_ram_layout.h').read_text())]
 result=[]
 for i in range(33):
  address=tables[0][i]|tables[1][i]<<8
  if address in DISCARDED_ROWS:
   assert not any(base<=a<base+length for a in range(address,address+4) for base,length,_ in regions)
   continue
  matches=[offset+address-base for base,length,offset in regions if base<=address and address+4<=base+length]
  assert len(matches)==1,(i,address)
  result.append((address,matches[0],*[t[i] for t in tables[2:]]))
 return result
def generate(out):
 data=['/* Generated from original tables and the checked native RAM map. */',
       '.section .progmem.joust_background_init,"a",@progbits',
       '.global JoustBackgroundInitRows','.type JoustBackgroundInitRows,@object',
       f'.equ JOUST_BACKGROUND_INIT_COUNT,{len(rows())}',
       'JoustBackgroundInitRows:']
 for address,offset,*values in rows():
  data += [f'    .word {offset} /* logical {address:#06x} */','    .byte '+','.join(map(str,values))]
 data += ['.size JoustBackgroundInitRows,.-JoustBackgroundInitRows']
 (Path(out)/'joust_background_init.inc').write_text('\n'.join(data)+'\n')
