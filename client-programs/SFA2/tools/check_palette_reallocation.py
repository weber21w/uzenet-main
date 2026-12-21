"""Compare stage quantization against the palette before the yellow HUD removal."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
from export_stages import generate
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text())
before=json.loads((R/'build/before-compact-hud/assets.json').read_text())
sources=[];resize=Image.Image.resize
def capture(self,size,*args,**kwargs):
 result=resize(self,size,*args,**kwargs)
 if size==(400,128):sources.append(np.array(result).astype(np.int32))
 return result
Image.Image.resize=capture
try:stages=generate(R,O,m)
finally:Image.Image.resize=resize
archive=(O/'WALK.DAT').read_bytes();cases=[]
def rgb(p):
 p=np.array(p[1:15],np.int32)
 return np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1)
old,new=rgb(before['palettes']),rgb(m['palettes'])
for f,a,stage,offset in zip(json.loads((R/'assets/fighters.json').read_text()),sources,stages,m['archive_stages']):
 assert archive[offset:offset+51200]==stage
 errors=[float(np.min(((a[:,:,:,None]-p.T[None,None,:,:])**2).sum(axis=2),axis=2).mean()) for p in (old,new)]
 cases.append(dict(fighter=f['name'],old_rgb_squared_error=round(errors[0],2),new_rgb_squared_error=round(errors[1],2)))
assert len(cases)==12
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),old_palette=before['palettes'],new_palette=m['palettes'],cases=cases)
(O/'palette-reallocation-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
