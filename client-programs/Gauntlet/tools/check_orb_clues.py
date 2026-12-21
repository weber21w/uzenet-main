"""Validate exported clue glyphs and selection against NES $8e45.

This is an asset/ROM oracle, not an AVR UI or input-timing test.
"""
import json,re,struct
from pathlib import Path
from orb_hint_reference import capture,ROOT
from level_compression import decode
from presentation_assets import glyph

header=(ROOT/'ending_data.h').read_text()
def constant(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
asset=(ROOT/'default/ENDING.DAT').read_bytes()
codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
cases=0
for variant,(count,mask) in enumerate(((1,0),(1,1),(2,0),(2,1),(2,2),(2,3))):
 at=struct.unpack_from('<I',asset,constant('HINT_DIRECTORY')+variant*4)[0]
 length=struct.unpack_from('<H',asset,at)[0]
 data=bytes(16)+decode(bytes(constant('HINT_SCREEN_SIZE')),asset[at+4:at+4+length])
 pals=(ROOT/f'build/frontend/palette-{210+variant}.bin').read_bytes()[:16]
 pal=data[1297+15*31+1]-1
 colors=pals[pal*4:pal*4+4]
 for clue in range(8):
  for key in range(32):
   keys=(key,31-key)
   _,reference=capture(count,mask,clue,keys,render=False)
   for who in range(count):
    tile=reference.ppu[0x2202+who*20+clue]
    if mask&(1<<who):
     code=(data[constant('HINT_SYMBOLS')+clue]^keys[who])&31
     address=constant('HINT_FONT')+16*code
     assert data[address:address+16]==glyph(tile,reference.ppu,4096,colors,codec),(variant,clue,key,who)
    else:assert tile==0xca,(variant,clue,key,who,tile)
   cases+=1
report=dict(passed=True,cases=cases,variants=6,keys_per_hero=32,clue_positions=8,
            scope='Original 6502 panel routine and exported glyphs; AVR presentation pending')
(ROOT/'build/presentation2/clues.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
