"""Extract diagonal-kick recovery pixels from trace-verified VDP captures."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pack_native_sweeps import encode
from capture_reference import EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
# Keep IDs and deduplication stable when re-exporting after installation.
B=O/'native-recovery-milestone'
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes()
front=(O/'parity-baseline/FRONT.DAT').read_bytes();extra=(O/'parity-baseline/PUNCH_EXTRA.DAT').read_bytes()
reference=json.loads((O/'jump-reaction-reference.json').read_text())
captures=json.loads((O/'native-jump-recovery-captures.json').read_text())
assert reference['source_sha256']==captures['source_sha256']==EXPECTED
pal=np.frombuffer(blob[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
poses=m['poses']+m['combat_poses'];known={};new=[];cases=[]
for pid,p in enumerate(poses):
    if p['fighter']=='scorpion' and not p.get('reptile_shades'):continue
    w=p['width'];h=p.get('height',84);a=p['offset'];data=blob;offset=a
    if a>=len(blob):
        if m['punch_extra']['slot']<=a<m['punch_extra']['slot']+len(extra):data=extra;offset=a-m['punch_extra']['slot']
        else:
            region=next(r for r in m['directional_jump_extra'] if r['slot']<=a<a+(w+4)*h<=r['slot']+r['bytes'])
            data=front;offset=region['disk']+a-region['slot']
    raw=np.frombuffer(data[offset:offset+w*h//2],np.uint8).reshape(h,w//2)
    canvas=np.zeros((124,160),np.uint8);x=64+p['x_offset'];y=36+p.get('y_offset',0)
    canvas[y:y+h,x:x+w]=np.stack((raw>>4,raw&15),-1).reshape(h,w)
    shades=np.zeros_like(canvas)
    if p.get('reptile_shades'):shades[y:y+h,x:x+w]=np.frombuffer(bytes.fromhex(p['reptile_shades']),np.uint8).reshape(h,w)
    known[(p['fighter'],canvas.tobytes(),shades.tobytes() if p['fighter']=='scorpion' else b'')]=pid
for f,(case,capture) in enumerate(zip(reference['cases'],captures['cases'])):
    name=case['fighter'];assert capture['fighter']==name
    origin=m['walk_origins'][f];trace=case['trace'];seq=[];hashes=[]
    costume=VDP(R/f'build/recovery-native-{name}-uppercut/002100.vdp').colors[:16].copy()
    for t in range(case['contact'],case['ready']):
        row=trace[t];yy=row[5]-(65536 if row[5]>32767 else 0)
        height=max(0,((104-yy)*65536-row[6])*4//(7*65536))
        sample=t
        while sample+1<case['ready'] and trace[sample+1][1]==row[1]:sample+=1
        path=R/'build'/capture['folder']/f'{sample:06}.vdp'
        assert hashlib.sha256(path.read_bytes()).hexdigest()==next(r['vdp_sha256'] for r in capture['frames'] if r['field']==sample)
        v=VDP(path);v.colors[:16]=costume;row=trace[sample]
        yy=row[5]-(65536 if row[5]>32767 else 0)
        hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs-=65536 if hs>=32768 else 0
        x=row[3]+hs-origin['x_calibration'];y=origin['crop_top']-63
        image=Image.new('RGBA',(768,384))
        for s in reversed(v.sprites()):
            if s['palette']==0 and s['w']>=16:image.alpha_composite(s['image'],(s['x']+224,s['y']+104-yy+64))
        rgba=np.asarray(image.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
        q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
        pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0
        shades=np.zeros_like(pixels)
        for index,shade in ((2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)):
            shades[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
        key=(name,pixels.tobytes(),shades.tobytes() if name=='scorpion' else b'')
        ys,xs=np.nonzero(pixels);left=int(xs.min())&~1;right=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
        trim=pixels[top:bottom,left:right];flipped=np.zeros_like(pixels)
        flipped[top:bottom,176-right:176-left]=trim[:,::-1]
        hashes.append([hashlib.sha256(pixels.tobytes()).hexdigest(),hashlib.sha256(flipped.tobytes()).hexdigest()])
        if key not in known:
            known[key]=len(poses)+len(new)
            new.append(dict(width=right-left,height=bottom-top,x_offset=left-64,y_offset=top-36,
                            fighter=name,action='native-diagonal-recovery',frame=sample,
                            payload=encode(trim).hex(),reptile_shades=shades[top:bottom,left:right].tobytes().hex(),
                            source_vdp=str(path.relative_to(R)),source_vdp_sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
        seq.append([known[key],height])
    cases.append(dict(fighter=name,contact=case['contact'],ready=case['ready'],steps=seq,field_pixel_sha256=hashes))
report=dict(source_sha256=EXPECTED,base_pose_count=len(poses),poses=new,cases=cases)
(O/'native-jump-recovery-art.json').write_text(json.dumps(report,indent=2))
print('Native diagonal drawings:',len(new),'bytes:',sum(len(bytes.fromhex(p['payload'])) for p in new))
