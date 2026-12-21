"""Ensure every exported equipment pickup retains its collision owner."""
import hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'default'
variants={v['level']:v for v in json.loads((out/'exit-variants.json').read_text())['levels']}
packs=pickups=0
manifest={}
for level in range(101):
 blob=(out/f'LVL{level:03d}.DAT').read_bytes()
 manifest[f'LVL{level:03d}.DAT']=hashlib.sha256(blob).hexdigest()
 entries=[(ROOT/f'build/level-variants/{level:03d}-{v:02d}',blob[512+v*108225:512+(v+1)*108225]) for v in range(variants[level]['count'])] if level in variants else [(ROOT/f'build/levels/{level:03d}',blob)]
 for source,pack in entries:
  packs+=1;assert len(pack)==108225
  cpu=source.with_suffix('.cpu').read_bytes()
  for slot in range(2,128):
   kind=cpu[0x400+slot]
   if not 0x40<=kind<=0x46:continue
   pickups+=1;x=cpu[0x480+slot]//4;y=cpu[0x500+slot]//4
   for yy in (y,y+1):
    for xx in (x,x+1):
     assert pack[11840+yy*64+xx]==slot+1,(str(source),slot,kind,xx,yy)
   assert pack[15808+slot]==kind
report=dict(passed=True,packs=packs,pickups=pickups,sha256=manifest,scope='Every equipment pickup in every packaged room/exit variant has its original kind and a complete four-tile interaction footprint.')
(ROOT/'build/equipment-assets.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',pickups,'equipment pickups across',packs,'packs')
