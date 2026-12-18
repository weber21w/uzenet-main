import numpy as np
from pathlib import Path
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1]
frames=list(range(2125,2157))
rows=[];centers=[]
for f in frames:
    p=ROOT/f'build/walk-johnny/{f:06d}'
    rows.append(np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2').astype(int))
    v=VDP(p.with_suffix('.vdp'));s=[s for s in v.sprites() if s['palette']==0 and s['y']>40]
    im=v.sprite_canvas(s);b=im.getbbox();centers.append((b[0]+b[2])/2)
a=np.array(rows);c=np.array(centers)
score=np.std(a-c[:,None],axis=0)
for i in np.argsort(score)[:30]:print(hex(i*2),round(score[i],2),a[:12,i].tolist())
print('sprite centers',c.tolist())
