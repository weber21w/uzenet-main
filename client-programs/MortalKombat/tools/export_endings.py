from pose_storage import base_pixels
"""Append genuine round-ending poses, with frame-exact run-length timing."""
import hashlib,json,re
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
m=json.loads((OUT/'assets.json').read_text());base=m.get('ending_base_bytes',m['asset_bytes'])
blob=bytearray((OUT/'MK.DAT').read_bytes()[:base]);base_count=len(m['poses'])
poses=m['combat_poses'][:m.get('ending_base_pose_count',len(m['combat_poses']))];original_count=len(poses)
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
old_keys=set(known);sequences=[];records=[];verified=0
for fighter,origin in zip(m['fighters'],m['walk_origins']):
    actions=[]
    for action in ['knockdown','victory']:
        folder=ROOT/f'build/ending-{fighter}-{action}';seq=[];frames=[];images=[]
        hp=0xcab6 if action=='knockdown' else 0xcbb6
        contact=None;started=False
        for p in sorted(folder.glob('*.vdp')):
            frame=int(p.stem);wram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
            if wram[hp//2]:continue
            if contact is None:contact=frame
            # Later score/FLAWLESS VICTORY lettering shares P1's palette.
            # The ending itself is settled well before this results overlay.
            if frame>=contact+220:break
            v=VDP(p);all_sprites=v.sprites()
            # Fighters use 16-pixel-wide chunks; the blinking winner caption
            # uses 8-pixel glyphs in the same palette and must not become poses.
            sprites=[s for s in all_sprites if s['palette']==0 and s['image'].width>=16]
            visible=np.asarray(v.sprite_canvas(sprites));other=np.asarray(v.sprite_canvas([s for s in all_sprites if s not in sprites]))
            mask=(visible[:,:,3]>0)&(other[:,:,3]==0)
            original=np.asarray(Image.open(p.with_suffix('.png')).convert('RGB'))
            assert np.array_equal(visible[:,:,:3][mask],original[mask]),(fighter,action,frame,'source pixels')
            verified+=int(mask.sum())
            root=int(wram[0xcb48//2])+int(wram[0xcb4a//2]>=32768)
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
            canvas=Image.new('RGBA',(768,256))
            for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+224,s['y']))
            source=canvas.crop((x+96,y,x+416,y+217))
            assert np.count_nonzero(np.asarray(source)[:,:,3])==np.count_nonzero(np.asarray(canvas)[:,:,3]),(fighter,action,frame,'clipped')
            a=np.asarray(source.resize((160,124),Image.Resampling.NEAREST)).astype(int)
            q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
            pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0;key=pixels.tobytes()
            if action=='victory' and not started:
                # Ignore the finishing punch and its recovery. A victory starts
                # at the first distinct native pose after the normal punch ends.
                if frame<2350+len(m['combat_sequences'][m['fighters'].index(fighter)][0]) or key in old_keys:continue
                started=True
            if key not in known:
                cols=np.flatnonzero(np.any(pixels,axis=0));assert len(cols)
                lo=int(cols[0])&~1;hi=(int(cols[-1])+2)&~1
                rows=np.flatnonzero(np.any(pixels,axis=1));top=int(rows[0]);bottom=int(rows[-1])+1
                trim=pixels[top:bottom,lo:hi];offset=len(blob);width=hi-lo;height=bottom-top
                for view in (trim,trim[:,::-1]):blob.extend(pack(view))
                for view in (trim,trim[:,::-1]):
                    for row in view:
                        xs=np.flatnonzero(row);blob.extend((int(xs[0])&~1,(int(xs[-1])+2)&~1) if len(xs) else (0,0))
                known[key]=base_count+len(poses)
                poses.append(dict(offset=offset,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter=fighter,action=action,frame=frame,source_sha256=hashlib.sha256(source.tobytes()).hexdigest()))
            seq.append(known[key]);frames.append(frame);images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
        assert len(seq)>30,(fighter,action,'missing ending')
        # Grounded/victory poses hold indefinitely in the runtime. Store the
        # native transition once, retaining every intermediate frame duration.
        while len(seq)>1 and seq[-1]==seq[-2]:seq.pop();frames.pop();images.pop()
        runs=[]
        for pose in seq:
            if runs and runs[-1][0]==pose and runs[-1][1]<255:runs[-1][1]+=1
            else:runs.append([pose,1])
        assert len(runs)<256
        actions.append(runs);records.append(dict(fighter=fighter,action=action,contact_frame=contact,start_frame=frames[0],end_frame=frames[-1],frames=len(seq),steps=len(runs),poses=len(set(seq))))
        images[0].save(OUT/f'{fighter}-{action}.gif',save_all=True,append_images=images[1:]+[images[-1]],duration=[17]*len(images)+[1200],loop=0)
        print(records[-1],flush=True)
    sequences.append(actions)
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'combat_assets.h';h=p.read_text();h=re.sub(r'static const MkCombatPose mk_combat_poses\[\] PROGMEM=\{.*?\};',
    'static const MkCombatPose mk_combat_poses[] PROGMEM={'+','.join('{%dUL,%d,%d,%d,%d}'%(p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)+'};',h)
h=h.replace('u8 width;s8 x;} MkCombatPose;', 'u8 width;s8 x;u8 height;s8 y;} MkCombatPose;');p.write_text(h)
steps=max(len(s) for a in sequences for s in a)
(OUT/'ending_assets.h').write_text('typedef struct {u16 pose;u8 ticks;} MkEndingStep;\n'+
    f'static const MkEndingStep mk_ending_steps[7][2][{steps}] PROGMEM={{'+','.join('{'+','.join('{'+','.join('{%d,%d}'%tuple(r) for r in s)+'}' for s in a)+'}' for a in sequences)+'};\n'+
    'static const u8 mk_ending_lengths[7][2] PROGMEM={'+','.join('{'+','.join(str(len(s)) for s in a)+'}' for a in sequences)+'};\n')
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
for key in list(m):
    if key.startswith(('movement_','sequence_','dizzy_','banner_','mechanics_','shot_','strike_','strikes_','blood_','pose_directory')):del m[key]
m.update(ending_base_bytes=base,ending_base_pose_count=original_count,asset_bytes=len(blob),combat_poses=poses,ending_sequences=sequences,ending_captures=records,ending_pixels_verified=verified)
(OUT/'assets.json').write_text(json.dumps(m,indent=2))
print(json.dumps(dict(added_poses=len(poses)-original_count,added_bytes=len(blob)-base,asset_bytes=len(blob),native_pixels_verified=verified),indent=2))
