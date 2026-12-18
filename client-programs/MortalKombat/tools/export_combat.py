"""Append tightly cropped native combat poses without changing the base palette."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pose_storage import base_pixels
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
meta=json.loads((OUT/'assets.json').read_text());base_size=meta.get('combat_base_bytes',meta['asset_bytes'])
blob=bytearray((OUT/'MK.DAT').read_bytes()[:base_size]);base_count=len(meta['poses']);pal=np.frombuffer(blob[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
def indices(im):
    a=np.asarray(im).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
    out=lookup[q].astype(np.uint8);out[a[:,:,3]==0]=0;return out
def pack(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
known={}
for i in range(base_count):
    wide=np.zeros((84,80),np.uint8);wide[:80,16:64]=base_pixels(meta,blob,i)
    known[wide.tobytes()]=i
poses=[];sequences=[];active=[];verified=0
durations=[(30,30),(28,54),(28,22),(31,34),(32,30),(28,27),(27,24)]
hit_starts=[2365,2365,2367,2368,2369,2368,2369]
for fighter_index,(fighter,origin) in enumerate(zip(meta['fighters'],meta['walk_origins'])):
    actions=[];windows=[]
    for action,start,count in [('punch',2150,durations[fighter_index][0]),('kick',2230,durations[fighter_index][1]),('hit',2350,50)]:
        sequence=[];extent=[];preview=[]
        for frame in range(start,start+count):
            p=ROOT/f'build/combat-{fighter}/{frame:06d}.vdp';v=VDP(p);all_sprites=v.sprites()
            if action=='hit':
                # First struck pose, checked against the controlled captures.
                if frame<hit_starts[fighter_index]:continue
            sprites=[s for s in all_sprites if s['palette']==0 and s['y']>40]
            visible=np.asarray(v.sprite_canvas(sprites));other=np.asarray(v.sprite_canvas([s for s in all_sprites if s not in sprites]))
            mask=(visible[:,:,3]>0)&(other[:,:,3]==0);original=np.asarray(Image.open(p.with_suffix('.png')).convert('RGB'))
            assert np.array_equal(visible[:,:,:3][mask],original[mask]),(fighter,action,frame,'native pixels')
            verified+=int(mask.sum())
            w=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2');root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-origin['x_calibration'];y=origin['crop_top']
            canvas=Image.new('RGBA',(512,256))
            for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+96,s['y']))
            source=canvas.crop((x+64,y,x+224,y+147))
            assert np.count_nonzero(np.asarray(source)[:,:,3])==np.count_nonzero(np.asarray(canvas)[:,:,3]),(fighter,action,frame,'clipped')
            a=indices(source.resize((80,84),Image.Resampling.NEAREST));key=a.tobytes()
            if key not in known:
                columns=np.flatnonzero(np.any(a,axis=0));lo=int(columns[0])&~1;hi=(int(columns[-1])+2)&~1
                trimmed=a[:,lo:hi];offset=len(blob);width=hi-lo
                for view in (trimmed,trimmed[:,::-1]):blob.extend(pack(view))
                for view in (trimmed,trimmed[:,::-1]):
                    for row in view:
                        pixels=np.flatnonzero(row);blob.extend((int(pixels[0])&~1,(int(pixels[-1])+2)&~1) if len(pixels) else (0,0))
                known[key]=base_count+len(poses)
                poses.append(dict(offset=offset,width=width,x_offset=lo-16,fighter=fighter,action=action,frame=frame,source_sha256=hashlib.sha256(source.tobytes()).hexdigest()))
            sequence.append(known[key]);extent.append(int(np.flatnonzero(np.any(a,axis=0))[-1])-16)
            preview.append(Image.fromarray(colors[a].astype(np.uint8)))
        # Keep native startup/recovery, discard the idle tail; reactions begin
        # on the first changed pose, rather than delaying an already-scored hit.
        while len(sequence)>1 and sequence[-1]<base_count:sequence.pop();extent.pop();preview.pop()
        if action=='hit':
            while len(sequence)>1 and sequence[0]<base_count:sequence.pop(0);extent.pop(0);preview.pop(0)
        assert any(p>=base_count for p in sequence),(fighter,action,'no native action')
        peak=max(extent);hits=[i for i,e in enumerate(extent) if e>=peak-1]
        windows.append([hits[0],hits[-1],max(26,min(44,peak-16))]);actions.append(sequence)
        preview[0].save(OUT/f'{fighter}-{action}.gif',save_all=True,append_images=preview[1:],duration=17,loop=0)
    sequences.append(actions);active.append(windows)
assert len(blob)<27*65536,('Combat overlaps audio',len(blob))
(OUT/'MK.DAT').write_bytes(blob)
h=['#define MK_COMBAT_BASE %d'%base_count,'typedef struct {u32 offset;u8 width;s8 x;} MkCombatPose;',
   'static const MkCombatPose mk_combat_poses[] PROGMEM={'+','.join('{%dUL,%d,%d}'%(p['offset'],p['width'],p['x_offset']) for p in poses)+'};',
   'static const u16 mk_hit_offsets[7] PROGMEM={'+','.join(str(sum(len(a[2]) for a in sequences[:f])) for f in range(7))+'};',
   'static const u16 mk_hit_sequence[] PROGMEM={'+','.join(str(p) for a in sequences for p in a[2])+'};',
   'static const u8 mk_combat_lengths[7][3] PROGMEM={'+','.join('{'+','.join(str(len(s)) for s in a)+'}' for a in sequences)+'};',
   'static const u8 mk_attack_windows[7][2][3] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,s))+'}' for s in a[:2])+'}' for a in active)+'};']
(OUT/'combat_assets.h').write_text('\n'.join(h)+'\n')
p=OUT/'assets.h';s=p.read_text();import re
s=re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',s);p.write_text(s)
for key in list(meta):
    if key.startswith(('ending_','movement_','sequence_','dizzy_','banner_','mechanics_','shot_','strike_','strikes_','blood_','pose_directory')):del meta[key]
meta.update(combat_base_bytes=base_size,asset_bytes=len(blob),combat_poses=poses,combat_sequences=sequences,attack_windows=active,combat_pixels_verified=verified,scope='Seven fighters: native punches, kicks, hit reactions, idle and walking; three animated stages.')
(OUT/'assets.json').write_text(json.dumps(meta,indent=2));print(json.dumps(dict(new_poses=len(poses),bytes=len(blob)-base_size,total=len(blob),native_pixels_verified=verified,lengths=[[len(s) for s in a] for a in sequences]),indent=2))
