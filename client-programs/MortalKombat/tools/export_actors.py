"""Extract seven genuine idle cycles and three clean VDP stage views."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from megadrive_graphics import VDP

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';OUT.mkdir(parents=True,exist_ok=True)
HEIGHT=128;WIDTH=48;POSE_HEIGHT=80
roster=[('johnny-cage','roster',1360),('kano','roster',1560),('sub-zero','roster',1760),('sonya','roster',1960),('raiden','roster-lower',1360),('liu-kang','roster-lower',1560),('scorpion','roster-lower',1760)]
stages=[];sequences=[];poses=[];provenance=[];verified=0
for name,frame in [('courtyard',11700),('goros-lair',5700),('the-pit',8100)]:
    path=ROOT/f'build/attract-survey/{frame:06d}.vdp';v=VDP(path)
    im=v.background();im.save(OUT/f'{name}-source.png')
    stages.append(im.resize((160,HEIGHT),Image.Resampling.NEAREST))
for name,folder,start in roster:
    sequence=[];unique={};images=[]
    for frame in range(start,start+120,2):
        path=ROOT/f'build/{folder}/{frame:06d}.vdp';v=VDP(path)
        sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>=90]
        assert sprites, (name,frame)
        canvas=v.sprite_canvas(sprites)
        a=np.asarray(canvas);mask=a[:,:,3]>0
        original=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'))
        # Independent source check: decoded opaque sprite pixels must match
        # the original emulator framebuffer, not another copy of this decoder.
        assert np.array_equal(a[:,:,:3][mask],original[mask]),(name,frame,'sprite reconstruction')
        verified+=int(mask.sum())
        source=canvas.crop((0,68,96,208))
        assert source.getbbox() is not None
        # Ensure the chosen anchor canvas does not silently clip pixels.
        assert np.count_nonzero(np.asarray(source)[:,:,3])==np.count_nonzero(mask)
        key=hashlib.sha256(source.tobytes()).hexdigest()
        if key not in unique:
            unique[key]=len(poses)
            source.save(OUT/f'{name}-{len(images):02d}-source.png')
            im=source.resize((WIDTH,POSE_HEIGHT),Image.Resampling.NEAREST)
            poses.append(im);images.append(im)
            provenance.append(dict(fighter=name,frame=frame,capture=folder,sprite_ids=[s['id'] for s in sprites],sha256=key))
        sequence.append(unique[key])
    # Prefer an exact repeating sample period if observed twice or more.
    period=next((n for n in range(2,len(sequence)//2+1) if all(sequence[i]==sequence[i%n] for i in range(len(sequence)))),len(sequence))
    sequences.append(sequence[:period])
    sheet=Image.new('RGBA',(WIDTH*len(images),POSE_HEIGHT))
    for i,im in enumerate(images):sheet.paste(im,(i*WIDTH,0))
    sheet.save(OUT/f'{name}-poses.png')

walk_sequences=[];walk_origins=[]
for name,folder,select_start in roster:
    references=[]
    for file in sorted(OUT.glob(f'{name}-*-source.png')):
        im=Image.open(file).convert('RGBA');b=im.getbbox()
        references.append((im.crop(b).tobytes(),b,im.crop(b).size))
    calibration=None
    for frame in range(2110,2120):
        path=ROOT/f'build/walk-{name}/{frame:06d}.vdp';v=VDP(path)
        sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>40]
        canvas=v.sprite_canvas(sprites);box=canvas.getbbox()
        w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
        root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)
        hs=int(v.words[((v.r[13]&63)*1024+100*4)//2]);hs=hs-65536 if hs>=32768 else hs
        for pixels,b,size in references:
            if canvas.crop(box).size==size and canvas.crop(box).tobytes()==pixels:
                dx=b[0]-box[0];dy=b[1]+68-box[1]
                calibration=(root+hs+dx,68-dy);break
        if calibration:break
    assert calibration is not None,(name,'combat/select anchor calibration')
    walk_origins.append(dict(fighter=name,x_calibration=calibration[0],crop_top=calibration[1],x_ram='FFCB48',fraction_ram='FFCB4A',rounding='nearest integer',calibration_frame=frame))
    directions=[];unique={}
    for action,start in [('backward',2122),('forward',2202)]:
        sequence=[]
        for frame in range(start,start+62):
            path=ROOT/f'build/walk-{name}/{frame:06d}.vdp';v=VDP(path)
            sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>40]
            visible=np.asarray(v.sprite_canvas(sprites));mask=visible[:,:,3]>0
            original=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'))
            assert np.array_equal(visible[:,:,:3][mask],original[mask]),(name,action,frame,'walk sprite reconstruction')
            verified+=int(mask.sum())
            w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
            root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)
            hs=int(v.words[((v.r[13]&63)*1024+100*4)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-calibration[0];y=calibration[1]
            # Keep offscreen tiles too: crop around the actor, not the viewport.
            canvas=Image.new('RGBA',(512,256))
            for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+96,s['y']))
            source=canvas.crop((x+96,y,x+192,y+140))
            assert np.count_nonzero(np.asarray(source)[:,:,3])==np.count_nonzero(np.asarray(canvas)[:,:,3]),(name,frame,'walk pose clipped')
            key=hashlib.sha256(source.tobytes()).hexdigest()
            if key not in unique:
                unique[key]=len(poses);poses.append(source.resize((WIDTH,POSE_HEIGHT),Image.Resampling.NEAREST))
                provenance.append(dict(fighter=name,action=action,frame=frame,capture=f'walk-{name}',sha256=key,source_crop=[x,y,x+96,y+140]))
            sequence.append(unique[key])
        directions.append(sequence)
    walk_sequences.append(directions)
assert len(poses)<=256,('Pose IDs exceed the byte format',len(poses))

def dac(a):
    a=np.asarray(a,dtype=np.uint16)
    return ((a[...,0]*7+127)//255|((a[...,1]*7+127)//255)<<3|((a[...,2]*3+127)//255)<<6).astype(np.uint8)
def rgb(a):
    a=np.asarray(a,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)
samples=[np.asarray(s).reshape(-1,3) for s in stages]
for im in poses:
    a=np.asarray(im);samples.append(np.tile(a[:,:,:3][a[:,:,3]>0],(8,1)))
pixels=np.concatenate(samples)
q=Image.fromarray(rgb(dac(pixels)).reshape(1,-1,3)).quantize(colors=15,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
pal=dac(np.array(q.getpalette(),dtype=np.uint8).reshape(-1,3)[:15])
palette=np.r_[np.uint8(0),pal];colors=rgb(palette)
lookup=((rgb(np.arange(256,dtype=np.uint8)).astype(int)[:,None]-colors[1:].astype(int)[None])**2).sum(axis=2).argmin(axis=1).astype(np.uint8)+1
def indices(im):
    a=np.asarray(im);out=lookup[dac(a[:,:,:3])]
    if a.shape[2]==4:out[a[:,:,3]==0]=0
    return out
def packed(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
blob=bytearray(palette.tobytes()+bytes(240))
for s in stages:blob.extend(packed(indices(s)))
pose_offset=len(blob)
edges=bytearray()
for p in poses:
    a=indices(p)
    blob.extend(packed(a));blob.extend(packed(a[:,::-1]))
    for view in (a,a[:,::-1]):
        for row in view:
            occupied=np.flatnonzero(row)
            edges.extend((int(occupied[0])&~1,(int(occupied[-1])+2)&~1) if len(occupied) else (0,0))
bounds_offset=len(blob)
blob.extend(edges)
from stage_animations import export_animations
animation_meta,animation_header=export_animations(stages,indices,packed,blob)
(OUT/'MK.DAT').write_bytes(blob)
header=f'#define WALK_HEIGHT 128\n#define MK_ASSET_BYTES {len(blob)}UL\n#define MK_POSE_OFFSET {pose_offset}UL\n#define MK_POSE_BYTES {WIDTH*POSE_HEIGHT//2}UL\n#define MK_POSE_WIDTH {WIDTH}\n#define MK_POSE_HEIGHT {POSE_HEIGHT}\n#define MK_STAGE_BYTES 10240UL\n#define MK_FIGHTERS 7\n#define MK_STAGES 3\n'
header+='#ifndef __ASSEMBLER__\n'
header+=animation_header
header+='static const unsigned char mk_lengths[7] PROGMEM={'+','.join(str(len(s)) for s in sequences)+'};\n'
header+='static const unsigned char mk_sequences[7][60] PROGMEM={\n'+',\n'.join('{'+','.join(map(str,s))+'}' for s in sequences)+'};\n'
header+='static const unsigned char mk_walk_sequences[7][2][62] PROGMEM={\n'+',\n'.join('{'+','.join('{'+','.join(map(str,s))+'}' for s in fighter)+'}' for fighter in walk_sequences)+'};\n'
(OUT/'assets.h').write_text(header+'#endif\n'+f'#define MK_BOUNDS_OFFSET {bounds_offset}UL\n')
meta=dict(fighters=[x[0] for x in roster],stages=['courtyard','goros-lair','the-pit'],sequences=sequences,pose_offset=pose_offset,pose_width=WIDTH,pose_height=POSE_HEIGHT,pose_bytes=WIDTH*POSE_HEIGHT//2,poses=provenance,source_opaque_pixels_verified=verified,asset_bytes=len(blob),source_sample_step=2,scope='Seven select-screen idle animations; three static VDP stage views. No attacks or combat.')
meta.update(walk_sequences=walk_sequences,walk_origins=walk_origins,walk_sample_step=1,scope='Seven idle, forward and backward walk animations; three static VDP stage views. No attacks or combat.')
meta.update(stage_animations=animation_meta,scope='Seven independently animated fighters; animated crowd, blinking eyes, and scrolling cloud bands. No attacks or combat.')
(OUT/'assets.json').write_text(json.dumps(meta,indent=2))
print(json.dumps({k:meta[k] for k in ('fighters','stages','source_opaque_pixels_verified','asset_bytes')}))

