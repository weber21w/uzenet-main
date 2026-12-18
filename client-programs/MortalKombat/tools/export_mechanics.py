from pose_storage import base_pixels
"""Append native attack/special poses and independently composited projectiles."""
import hashlib,json,re
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
m=json.loads((OUT/'assets.json').read_text());base=m.get('mechanics_base_bytes',m['asset_bytes'])
blob=bytearray((OUT/'MK.DAT').read_bytes()[:base]);base_count=len(m['poses'])
poses=m['combat_poses'][:m.get('mechanics_base_pose_count',len(m['combat_poses']))];original_count=len(poses)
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
names=['uppercut','sweep','crouch-kick','air-punch','air-kick','throw','projectile','rush','extra']
# Casting pose snapshots exclude independently moving shot sprites.
cast_frames=[3110,3120,3120,3096,3110,3110,3110]
cast_prefix=[3,6,6,0,9,3,0]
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
for f,(fighter,origin) in enumerate(zip(m['fighters'],m['walk_origins'])):
    actions=[]
    for n,action in enumerate(names):
        start=2120+n*160
        count=[44,54,32,24,24,48,32,64,56][n]
        source_frames=range(start,start+count,2)
        if n in (3,4):source_frames=range(start+14,start+14+count,2)
        if n==6:source_frames=[cast_frames[f]]*16
        if n==8 and f not in (0,3,4):source_frames=[2128]*16
        runs=[];images=[]
        for frame in source_frames:
            p=ROOT/f'build/mechanics-{fighter}/{frame:06d}.vdp';v=VDP(p);wram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
            root=int(wram[0xcb48//2])+int(wram[0xcb4a//2]>=32768)
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
            if n in (3,4):y-=104-int(wram[0xcb4c//2])
            sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20]
            if n==6:
                sprites=[s for s in sprites if s['id']>=cast_prefix[f]]
                if f==6:sprites=[s for s in sprites if (s['attr']&2047)<0x17d]
            sprites=[s for s in sprites if x-48<=s['x']<x+112]
            visible=np.asarray(v.sprite_canvas(sprites));original=np.asarray(Image.open(p.with_suffix('.png')).convert('RGB'))
            # Other native sprites can legitimately cover these tiles.
            other=np.asarray(v.sprite_canvas([sp for sp in v.sprites() if sp['id'] not in {t['id'] for t in sprites}]))
            mask=(visible[:,:,3]>0)&(other[:,:,3]==0)
            assert np.array_equal(visible[:,:,:3][mask],original[mask]),(fighter,action,frame,'native pixels')
            verified+=int(mask.sum())
            canvas=Image.new('RGBA',(768,256))
            for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
            source=canvas.crop((x+96,y,x+416,y+217))
            a=np.asarray(source.resize((160,124),Image.Resampling.NEAREST)).astype(int)
            q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
            pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
            ident=add_pose(pixels,fighter,action,frame)
            if runs and runs[-1][0]==ident:runs[-1][1]+=2
            else:runs.append([ident,2])
            images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
        # Keep a bounded authored action window; air strikes follow the independent jump arc.
        actions.append(runs);records.append(dict(fighter=fighter,action=action,ticks=sum(t for p,t in runs),steps=len(runs)))
        images[0].save(OUT/f'{fighter}-{action}-mechanics.gif',save_all=True,append_images=images[1:],duration=34,loop=0)
    sequences.append(actions);print(fighter,len(blob),flush=True)
# Native moving-shot tiles. Each is fitted into a 32x16 sprite, two frames/facings.
shot_specs=[(3110,3),(3120,6),(3120,6),(3096,0),(3110,9),(3110,3),(3110,0)]
shot_offsets=[]
for f,fighter in enumerate(m['fighters']):
    frame,count=shot_specs[f];v=VDP(ROOT/f'build/mechanics-{fighter}/{frame:06d}.vdp')
    sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>32]
    if f==6:sprites=[s for s in sprites if (s['attr']&2047)>=0x17d]
    elif count:sprites=sprites[:count]
    else:sprites=[]
    im=v.sprite_canvas(sprites)
    if im.getbbox():
        im=im.crop(im.getbbox())
        if f==6:im=im.crop((max(0,im.width-48),0,im.width,im.height))
        im.thumbnail((32,16),Image.Resampling.NEAREST)
        canvas=Image.new('RGBA',(32,16));canvas.alpha_composite(im,((32-im.width)//2,(16-im.height)//2))
    else:
        # Ring geometry is a temporary effect until the enhanced input is recovered.
        canvas=Image.new('RGBA',(32,16));ImageDraw.Draw(canvas).ellipse((8,2,23,13),outline=(255,255,0,255),width=2)
    a=np.asarray(canvas).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
    ix=lookup[q].astype(np.uint8);ix[a[:,:,3]==0]=0;shot_offsets.append(len(blob))
    for flip in (False,True):
        for phase in range(2):blob.extend(pack(ix[:,::-1] if flip else ix))
    Image.fromarray(colors[ix].astype(np.uint8)).resize((256,128),Image.Resampling.NEAREST).save(OUT/f'{fighter}-shot.png')
flat=[];offsets=[];lengths=[]
for actions in sequences:
    oo=[];ll=[]
    for runs in actions:oo.append(len(flat));ll.append(len(runs));flat.extend(runs)
    offsets.append(oo);lengths.append(ll)
h='static const MkEndingStep mk_mechanics_steps[] PROGMEM={'+','.join('{%d,%d}'%tuple(s) for s in flat)+'};\n'
h+='static const u16 mk_mechanics_offsets[7][9] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in offsets)+'};\n'
h+='static const u8 mk_mechanics_lengths[7][9] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in lengths)+'};\n'
h+='static const u32 mk_shot_offsets[7] PROGMEM={'+','.join(str(p)+'UL' for p in shot_offsets)+'};\n'
(OUT/'mechanics_assets.h').write_text(h)
p=OUT/'combat_assets.h';h=p.read_text();h=re.sub(r'static const MkCombatPose mk_combat_poses\[\] PROGMEM=\{.*?\};','static const MkCombatPose mk_combat_poses[] PROGMEM={'+','.join('{%dUL,%d,%d,%d,%d}'%(p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)+'};',h);p.write_text(h)
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
for key in list(m):
    if key.startswith(('strike_', 'strikes_', 'blood_','pose_directory')):del m[key]
m.update(mechanics_base_bytes=base,mechanics_base_pose_count=original_count,asset_bytes=len(blob),combat_poses=poses,mechanics_sequences=sequences,mechanics_captures=records,mechanics_source_pixels=verified,shot_offsets=shot_offsets)
(OUT/'assets.json').write_text(json.dumps(m,indent=2));print(json.dumps(dict(bytes=len(blob),added_bytes=len(blob)-base,added_poses=len(poses)-original_count,steps=len(flat))))
