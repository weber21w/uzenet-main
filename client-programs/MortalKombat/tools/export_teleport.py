"""Root-normalized Scorpion sprites, excluding the native stationary decoy.

Reuse seven retired rush descriptors; no other pose IDs/asset offsets change.
"""
import json,re,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());b=bytearray((O/'MK.DAT').read_bytes())
base=m.get('teleport_sprite_base',len(b));del b[base:]
region=m.get('teleport_reuse_region')
if region is None:
    retired=m['combat_poses'][1055-len(m['poses']):1076-len(m['poses'])]
    region=[min(p['offset'] for p in retired),max(p['offset']+p['width']*p['height']+4*p['height'] for p in retired)]
    assert not any(region[0]<=p['offset']<region[1] for i,p in enumerate(m['combat_poses']) if not 1055<=i+len(m['poses'])<=1075)
payload=bytearray()
palette=np.frombuffer(b[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(palette);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
frames=[('far',30),('',42),('far',45),('far',48),('far',51),('far',54),('far',57)]
for k,(variant,t) in enumerate(frames):
    folder=R/('build/dynamics-scorpion-rush'+('-far' if variant else ''))
    path=folder/f'{t:03}.vdp';v=VDP(path);w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
    root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)
    hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
    x=root+hs-384;y=-1-(104-int(w[0xcb4c//2]))
    # The active actor faces backward during teleport; the stationary decoy
    # retains the original facing. Export only the reversed native sprites.
    sprites=[s for s in v.sprites() if s['palette']==0 and s['attr']&0x800 and s['w']>=16 and s['y']>20]
    assert sprites,(path,'missing active teleport actor')
    canvas=Image.new('RGBA',(768,256))
    for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+224,s['y']))
    a=np.asarray(canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
    q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
    pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
    ys,xs=np.nonzero(pixels);assert len(xs)
    lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
    crop=pixels[top:bottom,lo:hi];width=hi-lo;height=bottom-top;offset=region[0]+len(payload)
    for view in (crop,crop[:,::-1]):payload.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
    for view in (crop,crop[:,::-1]):
        for row in view:
            cols=np.flatnonzero(row);payload.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
    p=dict(offset=offset,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter='scorpion',action='teleport',frame=t)
    index=1048+k-len(m['poses']);m['combat_poses'][index]=p
    struct.pack_into('<IBbBb',b,m['pose_directory_base']+index*8,offset,width,p['x_offset'],height,p['y_offset'])
    Image.fromarray(colors[pixels].astype(np.uint8)).save(O/f'teleport-pose-{k}.png')
trace=json.loads((O/'teleport-native.json').read_text())[-1]['trace'][18:43]
height=[max(0,round((104-r[2]-r[3]/65536)*4/7)) for r in trace]
(O/'teleport_reference.h').write_text('static const u8 mk_teleport_height[25] PROGMEM={'+','.join(map(str,height))+'};\n')
assert len(payload)<=region[1]-region[0]
b[region[0]:region[0]+len(payload)]=payload
for ident in range(1055,1076):
    index=ident-len(m['poses']);p=m['combat_poses'][1048-len(m['poses'])].copy();m['combat_poses'][index]=p
    struct.pack_into('<IBbBb',b,m['pose_directory_base']+index*8,p['offset'],p['width'],p['x_offset'],p['height'],p['y_offset'])
(O/'MK.DAT').write_bytes(b);m.update(teleport_reuse_region=region,teleport_sprite_base=base,asset_bytes=len(b));(O/'assets.json').write_text(json.dumps(m,indent=2))
p=O/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(b)}UL',p.read_text()))
print('teleport sprites',len(payload),'reused bytes; resident size',len(b))
