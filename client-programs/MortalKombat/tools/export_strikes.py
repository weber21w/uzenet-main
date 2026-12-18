from pose_storage import base_pixels
"""Append distinct six-button native strikes, timing and measured health damage."""
import json,re
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
m=json.loads((OUT/'assets.json').read_text());base=m.get('strikes_base_bytes',m['asset_bytes'])
blob=bytearray((OUT/'MK.DAT').read_bytes()[:base]);base_count=len(m['poses'])
poses=m['combat_poses'][:m.get('strikes_base_pose_count',len(m['combat_poses']))];original_count=len(poses)
pal=np.frombuffer(blob[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
def unpack(b,w,h):
    a=np.frombuffer(b,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
def pack(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
known={}
for i in range(base_count+len(poses)):
    wide=np.zeros((124,160),np.uint8)
    if i<base_count:
        wide[36:116,64:112]=base_pixels(m,blob,i)
    else:
        p=poses[i-base_count];off=p['offset'];w=p['width'];x=64+p['x_offset']
        height=p.get('height',84);top=36+p.get('y_offset',0)
        wide[top:top+height,x:x+w]=unpack(blob[off:off+w*height//2],w,height)
    known[wide.tobytes()]=i
payloads={}
for p in poses:
    width=p['width'];height=p.get('height',84)
    payloads[(width,height,bytes(blob[p['offset']:p['offset']+width*height//2]))]=p['offset']

records=[];sequences=[];verified=0
names=['high-punch','low-punch','high-kick','low-kick','uppercut','roundhouse','crouch-high-kick','crouch-low-kick']
def add_pose(pixels,fighter,action,frame):
    key=pixels.tobytes()
    if key in known:return known[key]
    cols=np.flatnonzero(np.any(pixels,axis=0));rows=np.flatnonzero(np.any(pixels,axis=1))
    if len(cols):lo=int(cols[0])&~1;hi=(int(cols[-1])+2)&~1;top=int(rows[0]);bottom=int(rows[-1])+1
    else:lo=64;hi=66;top=36;bottom=37
    trim=pixels[top:bottom,lo:hi];width=hi-lo;height=bottom-top;payload=(width,height,pack(trim))
    if payload in payloads:offset=payloads[payload]
    else:
        offset=len(blob);payloads[payload]=offset
        for view in (trim,trim[:,::-1]):blob.extend(pack(view))
        for view in (trim,trim[:,::-1]):
            for row in view:
                xs=np.flatnonzero(row);blob.extend((int(xs[0])&~1,(int(xs[-1])+2)&~1) if len(xs) else (0,0))
    ident=base_count+len(poses);known[key]=ident
    poses.append(dict(offset=offset,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter=fighter,action=action,frame=frame))
    return ident

damages=[];windows=[]
for f,(fighter,origin) in enumerate(zip(m['fighters'],m['walk_origins'])):
    actions=[];fighter_damage=[];fighter_windows=[]
    for n,action in enumerate(names):
        start=2120+n*100;runs=[];images=[];extent=[]
        for frame in range(start,start+64,2):
            p=ROOT/f'build/strikes-{fighter}/{frame:06d}.vdp';v=VDP(p);wram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
            root=int(wram[0xcb48//2])+int(wram[0xcb4a//2]>=32768)
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
            sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20 and x-48<=s['x']<x+112]
            visible=np.asarray(v.sprite_canvas(sprites));original=np.asarray(Image.open(p.with_suffix('.png')).convert('RGB'))
            other=np.asarray(v.sprite_canvas([sp for sp in v.sprites() if sp['id'] not in {t['id'] for t in sprites}]))
            mask=(visible[:,:,3]>0)&(other[:,:,3]==0)
            assert np.array_equal(visible[:,:,:3][mask],original[mask]),(fighter,action,frame,'native pixels')
            verified+=int(mask.sum());canvas=Image.new('RGBA',(768,256))
            for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
            source=canvas.crop((x+96,y,x+416,y+217))
            a=np.asarray(source.resize((160,124),Image.Resampling.NEAREST)).astype(int)
            q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
            pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
            ident=add_pose(pixels,fighter,action,frame)
            if runs and runs[-1][0]==ident:runs[-1][1]+=2
            else:runs.append([ident,2])
            images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
            xs=np.flatnonzero(np.any(pixels,axis=0));extent.extend([int(xs[-1])-64 if len(xs) else 0]*2)
        while len(runs)>1 and runs[-1][0]<base_count:runs.pop()
        actions.append(runs)
        # Read the full native health drain after a controlled, unblocked hit.
        health=[int(np.frombuffer((ROOT/f'build/strikes-{fighter}/{frame:06d}.wram').read_bytes(),'<u2')[0xcbb6//2]) for frame in range(2900+n*100,3000+n*100,2)]
        damage=120-min(health)
        if not damage:
            close=ROOT/f'build/strikes-close-{fighter}'
            if not close.exists():close=ROOT/f'build/strikes-{fighter}'
            health=[int(np.frombuffer((close/f'{frame:06d}.wram').read_bytes(),'<u2')[0xcbb6//2]) for frame in range(3700+n*100,3800+n*100,2)]
            damage=120-min(health)
        if not damage and n==5:
            health=[int(np.frombuffer(p.read_bytes(),'<u2')[0xcbb6//2]) for p in (ROOT/f'build/round-damage-{fighter}').glob('*.wram')]
            damage=120-min(health)
        assert damage,(fighter,action,'no native damage')
        fighter_damage.append(damage)
        changed=next((i*2 for i,v in enumerate(health) if v<120),None)
        peak=max(extent[:sum(t for _,t in runs)]);active=[i for i,v in enumerate(extent[:sum(t for _,t in runs)]) if v>=peak-1]
        fighter_windows.append([active[0],active[-1],max(26,min(44,peak-16))])
        records.append(dict(fighter=fighter,action=action,native_damage=damage,first_health_drain=changed,ticks=sum(t for _,t in runs)))
        images[0].save(OUT/f'{fighter}-{action}-strikes.gif',save_all=True,append_images=images[1:],duration=34,loop=0)
    sequences.append(actions);damages.append(fighter_damage);windows.append(fighter_windows);print(fighter,len(blob),fighter_damage,flush=True)
flat=[];offsets=[];lengths=[]
for actions in sequences:
    oo=[];ll=[]
    for runs in actions:oo.append(len(flat));ll.append(len(runs));flat.extend(runs)
    offsets.append(oo);lengths.append(ll)
h='static const MkEndingStep mk_strike_steps[] PROGMEM={'+','.join('{%d,%d}'%tuple(s) for s in flat)+'};\n'
for name,values in [('offsets',offsets),('lengths',lengths),('damage',damages)]:
    kind='u16' if name=='offsets' else 'u8'
    h+='static const '+kind+' mk_strike_'+name+'[7][8] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in values)+'};\n'
h+='static const u8 mk_strike_windows[7][8][3] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,w))+'}' for w in fighter)+'}' for fighter in windows)+'};\n'
(OUT/'strike_assets.h').write_text(h)
p=OUT/'combat_assets.h';h=p.read_text();h=re.sub(r'static const MkCombatPose mk_combat_poses\[\] PROGMEM=\{.*?\};','static const MkCombatPose mk_combat_poses[] PROGMEM={'+','.join('{%dUL,%d,%d,%d,%d}'%(p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)+'};',h);p.write_text(h)
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
for key in list(m):
    if key.startswith(('blood_','pose_directory','close_','throws_','throw_','reclaimed_')):del m[key]
m.update(strikes_base_bytes=base,strikes_base_pose_count=original_count,asset_bytes=len(blob),combat_poses=poses,strike_sequences=sequences,strike_damage=damages,strike_windows=windows,strike_captures=records,strike_source_pixels=verified,strike_isolated_roundhouse_captures=['round-damage-kano','round-damage-sub-zero'])
(OUT/'assets.json').write_text(json.dumps(m,indent=2));print(json.dumps(dict(bytes=len(blob),added_bytes=len(blob)-base,added_poses=len(poses)-original_count,steps=len(flat))))
