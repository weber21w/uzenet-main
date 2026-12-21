"""Audit initial lobber admission in every exported room and exit variant."""
from pathlib import Path
import json,struct
ROOT=Path(__file__).resolve().parents[1]
rooms=generators=0
for path in sorted((ROOT/'default').glob('LVL*.DAT')):
 b=path.read_bytes();packs=[b] if b[:4]==b'GAU1' else [b[512+i*108225:512+(i+1)*108225] for i in range(b[511])]
 for pack in packs:
  assert len(pack)==108225
  rooms+=1
  for slot in range(2,128):
   kind=pack[97088+0x400+slot]
   if kind==21:
    a=struct.unpack_from('<6BH',pack,96064+slot*8)
    assert a==(pack[97088+0x480+slot]//4,pack[97088+0x500+slot]//4,kind,0,max(1,pack[97088+0x580+slot]&127),1,pack[97088+0x600+slot]),(path,slot,a)
    generators+=1
r=dict(passed=True,room_packs=rooms,lobbers=generators,pack_bytes=108225,extra_spi_bytes=0)
(ROOT/'build/ghost16353/asset-audit.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
