"""Cross-check decoded streams and extracted OBJ pixels against Snes9x."""
import hashlib,json
from pathlib import Path
import numpy as np
from graphics import screen,sprite_canvas

ROOT=Path(__file__).resolve().parents[1]
m=json.loads((ROOT/'build/streams/manifest.json').read_text())
ours=b''.join((ROOT/f'build/streams/{r["source"]:06x}.bin').read_bytes() for r in m)
reference=(ROOT/'build/reference-streams.bin').read_bytes()
assert ours==reference,'Independent S-DD1 decoders disagree'
result=dict(streams=len(m),bytes=len(ours),sha256=hashlib.sha256(ours).hexdigest(),pixel_checks=[])
for character in ('ryu','ken'):
    for frame in (2400,2450,3320,4250,6050,8150):
        base=ROOT/f'build/{character}/{frame:06}'
        rgb=np.asarray(screen(base)).astype(int)
        obj=np.asarray(sprite_canvas(base,{6})).astype(int)
        candidates=[]
        for dy in (-1,0,1):
            a=np.roll(obj,dy,axis=0)[:224];mask=a[:,:,3]>0
            diff=np.max(np.abs(a[:,:,:3]-rgb),axis=-1)
            candidates.append(dict(y_shift=dy,opaque=int(mask.sum()),matching=int(((diff<=5)&mask).sum())))
        best=max(candidates,key=lambda a:a['matching'])
        strict=frame in (2450,3320,4250,6050)
        if strict:
            assert best['y_shift']==0 and best['matching']==best['opaque'],(character,frame,best)
        result['pixel_checks'].append(dict(character=character,frame=frame,strict_unoccluded_check=strict,**best))
(ROOT/'build/extracted/verification.json').write_text(json.dumps(result,indent=2))
print(json.dumps(result,indent=2))
