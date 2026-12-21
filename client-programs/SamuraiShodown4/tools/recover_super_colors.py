"""Measure super-stage dimming from consecutive original CGRAM captures."""
import hashlib,json
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];cases=[];proof={}
def read(p):
 b=p.read_bytes();proof[str(p.relative_to(R))]=hashlib.sha256(b).hexdigest()
 a=np.frombuffer(b,dtype='<u2').astype(int)
 return np.stack((a&31,(a>>5)&31,(a>>10)&31),-1)
for name in ('ryu','ken'):
 folder=R/f'build/reference-timing/supers-{name}'
 for phase in range(6):
  start=2400+phase*360;previous=read(folder/f'{start+12:06}.cgram');found=None
  for t in range(start+13,start+40):
   current=read(folder/f'{t:06}.cgram')
   if np.array_equal(current[16:128],np.maximum(0,previous[16:128]-12)):
    found=t;break
   previous=current
  assert found is not None,(name,phase)
  frames=1
  while True:
   next_color=read(folder/f'{found+frames:06}.cgram')
   if not np.array_equal(next_color[16:128],current[16:128]):break
   frames+=1
  cases.append(dict(fighter=name,super_profile=phase,first_dark_field=found,dark_fields=frames,channel_subtract=12,stage_entries_verified=112,caster_palette_unchanged=np.array_equal(previous[224:240],current[224:240])))
report=dict(passed=True,cases=cases,source_sha256=proof,rule='For background palette entries 16..127, clamp each 5-bit RGB channel minus 12 to zero.',limitations=['The first background palette also contains HUD colors and animation; it is not uniformly transformed.','Stage colors remain dark rather than alternating during these captures.','Charging sprites have their own animated palette; they are not a flashing replacement background.','The port shared palette cannot preserve every dimmed SNES color exactly.'])
(R/'build/recovered-combat/super-colors.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(cases=cases,source_files=len(proof)),indent=2))
