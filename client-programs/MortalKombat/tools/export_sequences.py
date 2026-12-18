from pose_storage import base_pixels
"""Append native dizzy loops and MK sequence artwork."""
import hashlib,json,re
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
m=json.loads((OUT/'assets.json').read_text());base=m.get('sequence_base_bytes',m['asset_bytes'])
blob=bytearray((OUT/'MK.DAT').read_bytes()[:base]);base_count=len(m['poses'])
poses=m['combat_poses'][:m.get('sequence_base_pose_count',len(m['combat_poses']))];original_count=len(poses)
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
old_keys=set(known);sequences=[];records=[];verified=0
for fighter,origin in zip(m['fighters'],m['walk_origins']):
    actions=[]
    for action in ['dizzy']:
        folder=ROOT/f'build/finish-{fighter}';seq=[];frames=[];images=[];heights=[]
        contact=None
        for p in sorted(folder.glob('*.vdp')):
            frame=int(p.stem);wram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
            if wram[0xcab6//2]:continue
            if contact is None:contact=frame
            if not contact+28<=frame<contact+148:continue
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
            if key not in known:
                cols=np.flatnonzero(np.any(pixels,axis=0));assert len(cols)
                lo=int(cols[0])&~1;hi=(int(cols[-1])+2)&~1
                rows=np.flatnonzero(np.any(pixels,axis=1));top=int(rows[0]);bottom=int(rows[-1])+1
                trim=pixels[top:bottom,lo:hi];width=hi-lo;height=bottom-top
                payload=(width,height,pack(trim))
                if payload in payloads:offset=payloads[payload]
                else:
                    offset=len(blob);payloads[payload]=offset
                    for view in (trim,trim[:,::-1]):blob.extend(pack(view))
                    for view in (trim,trim[:,::-1]):
                        for row in view:
                            xs=np.flatnonzero(row);blob.extend((int(xs[0])&~1,(int(xs[-1])+2)&~1) if len(xs) else (0,0))
                known[key]=base_count+len(poses)
                poses.append(dict(offset=offset,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter=fighter,action=action,frame=frame,source_sha256=hashlib.sha256(source.tobytes()).hexdigest()))
            heights.append(max(0,116-int(np.flatnonzero(np.any(pixels,axis=1))[-1])-1) if action=='jump' else 0)
            seq.append(known[key]);frames.append(frame);images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
        assert len(seq)==120,(fighter,len(seq),'missing dizzy window')
        # Discard the knockdown-to-dizzy transition. A complete sway starts
        # at the long held pose and ends on its next appearance.
        starts=[i for i in range(len(seq)) if i==0 or seq[i]!=seq[i-1]]
        anchor=next(i for i in starts if seq[i:i+30]==[seq[i]]*30)
        end=next(i for i in starts if i>anchor and seq[i]==seq[anchor])
        seq=seq[anchor:end];frames=frames[anchor:end];images=images[anchor:end];heights=heights[anchor:end]
        runs=[]
        for pose,height in zip(seq,heights):
            if runs and runs[-1][0]==pose and runs[-1][2]==height and runs[-1][1]<255:runs[-1][1]+=1
            else:runs.append([pose,1,height])
        assert len(runs)<256
        actions.append(runs);records.append(dict(fighter=fighter,action=action,start_frame=frames[0],end_frame=frames[-1],frames=len(seq),steps=len(runs),poses=len(set(seq))))
        images[0].save(OUT/f'{fighter}-{action}.gif',save_all=True,append_images=images[1:]+[images[-1]],duration=[17]*len(images)+[1200],loop=0)
        print(records[-1],flush=True)
    sequences.append(actions)
from mk_font import text_image
banners=[];banner_names=[]
def banner(label,im):
    canvas=Image.new('RGBA',(128,24));canvas.alpha_composite(im,((128-im.width)//2,(24-im.height)//2))
    a=np.asarray(canvas).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
    ix=lookup[q].astype(np.uint8);ix[a[:,:,3]==0]=0
    banners.append(len(blob));banner_names.append(label);blob.extend(pack(ix))
    Image.fromarray(colors[ix].astype(np.uint8)).resize((512,96),Image.Resampling.NEAREST).save(OUT/('banner-'+label.lower().replace(' ','-')+'.png'))
for n in range(1,4):banner('ROUND '+str(n),text_image('ROUND '+str(n),color=(255,255,255,255)))
def native_banner(folder,frame):
    path=ROOT/f'build/{folder}/{frame:06d}.vdp';v=VDP(path)
    sprites=[s for s in v.sprites() if s['palette']==2 and 32<=s['y']<80 and s['w']>=16]
    im=v.sprite_canvas(sprites);assert im.getbbox(),(folder,frame)
    raw=np.asarray(im);mask=raw[:,:,3]>0;original=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'))
    assert np.array_equal(raw[:,:,:3][mask],original[mask]),'Native banner pixels'
    im=im.crop(im.getbbox());w=min(128,round(im.width*20/im.height));return im.resize((w,20),Image.Resampling.NEAREST)
banner('FIGHT',native_banner('sequence-start',2000))
banner('FINISH HIM',native_banner('finish-kano',3680))
banner('FINISH HER',native_banner('finish-sonya',3680))
banner('FLAWLESS VICTORY',text_image('FLAWLESS VICTORY'))
banner('DRAW',text_image('DRAW'))
for label in ['JOHNNY CAGE','KANO','SUB-ZERO','SONYA','RAIDEN','LIU KANG','SCORPION']:banner(label+' WINS',text_image(label+' WINS'))
(OUT/'sequence_assets.h').write_text('#define MK_BANNER_BYTES 1536UL\nstatic const u32 mk_banner_offsets[] PROGMEM={'+','.join(str(p)+'UL' for p in banners)+'};\n')
m['banner_offsets']=banners;m['banner_names']=banner_names
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'combat_assets.h';h=p.read_text();h=re.sub(r'static const MkCombatPose mk_combat_poses\[\] PROGMEM=\{.*?\};',
    'static const MkCombatPose mk_combat_poses[] PROGMEM={'+','.join('{%dUL,%d,%d,%d,%d}'%(p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)+'};',h)
h=h.replace('u8 width;s8 x;} MkCombatPose;', 'u8 width;s8 x;u8 height;s8 y;} MkCombatPose;');p.write_text(h)
steps=max(len(s) for a in sequences for s in a)
(OUT/'dizzy_assets.h').write_text(f'static const MkEndingStep mk_dizzy_steps[7][{steps}] PROGMEM={{'+','.join('{'+','.join('{%d,%d}'%(p,t) for p,t,h in a[0])+'}' for a in sequences)+'};\n'+
    'static const u8 mk_dizzy_lengths[7] PROGMEM={'+','.join(str(len(a[0])) for a in sequences)+'};\n')
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
for key in list(m):
    if key.startswith(('mechanics_','shot_','strike_','strikes_','blood_','pose_directory')):del m[key]
m.update(sequence_base_bytes=base,sequence_base_pose_count=original_count,asset_bytes=len(blob),combat_poses=poses,dizzy_sequences=sequences,dizzy_captures=records,dizzy_pixels_verified=verified)
(OUT/'assets.json').write_text(json.dumps(m,indent=2))
print(json.dumps(dict(added_poses=len(poses)-original_count,added_bytes=len(blob)-base,asset_bytes=len(blob),native_pixels_verified=verified),indent=2))
