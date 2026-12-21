"""Verify that packaged collision terrain is the original NES bitmap."""
from pathlib import Path
import json
from check_emulator import ROOT,OUT
cases=[]
for level in range(101):
 data=(OUT/f'LVL{level:03d}.DAT').read_bytes()
 count=data[511] if data[508:511]==b'GEX' else 0
 for variant in range(count or 1):
  pack=data[512+variant*108225:512+(variant+1)*108225] if count else data
  source=ROOT/(f'build/level-variants/{level:03d}-{variant:02d}.cpu' if count else f'build/levels/{level:03d}.cpu')
  cpu=source.read_bytes();original=bytearray(cpu[0x300:0x380])
  for slot in range(2,128):
   kind=cpu[0x400+slot];x=cpu[0x480+slot]//8;y=cpu[0x500+slot]//8
   if kind in (4,5):assert not original[y*4+x//8]&(1<<(x&7)),(level,variant,slot)
  for slot in range(2,128):
   if cpu[0x400+slot] in (4,5,6,7,8,9):
    x=cpu[0x480+slot]//8;y=cpu[0x500+slot]//8;original[y*4+x//8]|=1<<(x&7)
  assert pack[97088+0x300:97088+0x380]==original,(level,variant)
  assert len(pack)==108225
  cases.append(dict(level=level,variant=variant if count else None))
report=dict(passed=True,pack_count=len(cases),pack_bytes=108225,spi_capacity=131072,scope='Every packaged room preserves the native wall mask; destructible walls have no source terrain bit, validating their exclusion from anonymous projectile terrain.')
(ROOT/'build/scan15481/terrain-export.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
