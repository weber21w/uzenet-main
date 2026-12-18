"""Native boss poses in the temporary title/select music allocation.

This export is separate from the regular seven-fighter pack. The combat load
replaces frontend music with this bank and restores that music on menu entry.
"""
import json,struct,re,argparse
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
parser=argparse.ArgumentParser()
parser.add_argument('--reuse-reptile-masks',type=Path,help='Reuse a saved boss bank and header when only boss artwork changes.')
options=parser.parse_args()
m=json.loads((O/'assets.json').read_text());audio=json.loads((O/'audio.json').read_text())
regular=(O/'MK.DAT').read_bytes();pal=np.frombuffer(regular[:16],np.uint8).astype(int)
colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
base=audio['clips'][9]['offset'];limit=audio['clips'][11]['offset']
blob=bytearray();poses=[];known={};preview=[]
def add(a,x=0,y=0):
    ys,xs=np.where(a!=0)
    if not len(xs):raise ValueError('Empty boss pose')
    left=int(xs.min())&~1;right=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
    a=a[top:bottom,left:right];x+=left;y+=top
    key=(a.tobytes(),a.shape,x,y)
    if key in known:return known[key]
    width=a.shape[1];height=a.shape[0];off=base+len(blob)
    for v in (a,a[:,::-1]):blob.extend(((v[:,::2]<<4)|v[:,1::2]).tobytes())
    for v in (a,a[:,::-1]):
        for row in v:
            cols=np.flatnonzero(row);blob.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
    known[key]=len(poses);poses.append([off,width,x,height,y]);preview.append(a.copy())
    return len(poses)-1
def quantize(im):
    a=np.asarray(im);d=((a[:,:,:3].astype(int)[:,:,None]-colors[None,None,1:].astype(int))**2).sum(axis=3)
    out=d.argmin(axis=2).astype(np.uint8)+1;out[a[:,:,3]==0]=0;return out
def native(folder,frame,boss):
    path=R/f'build/{folder}/{frame:06d}.vdp';v=VDP(path)
    w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
    if int(w[0xcc80//2])!=7+boss:return None
    sprites=[s for s in v.sprites() if s['palette']==1 and s['y']>24]
    # Body tiles form the largest connected component; detached skulls/fireballs
    # must not be baked into the fighter's animation.
    groups=[]
    for s in sprites:
        matches=[g for g in groups if any(s['x']<=t['x']+t['w'] and t['x']<=s['x']+s['w'] and s['y']<=t['y']+t['h'] and t['y']<=s['y']+s['h'] for t in g)]
        group=[s]
        for g in matches:group+=g;groups.remove(g)
        groups.append(group)
    if not groups:return None
    sprites=max(groups,key=len);canvas=Image.new('RGBA',(512,320))
    native_y=int(w[0xcc4c//2]);native_y=native_y-65536 if native_y>32767 else native_y
    dy=(84 if boss==0 else 105)-native_y
    for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+96,s['y']+dy))
    a=np.asarray(canvas);ys,xs=np.where(a[:,:,3]!=0)
    if not len(xs):return None
    global native_key
    cut=canvas.crop((int(xs.min()),int(ys.min()),int(xs.max())+1,int(ys.max())+1))
    if sprites[0]['attr']&0x800:cut=cut.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    native_key=(cut.size,cut.tobytes())
    # Feet anchor the extracted drawing independently of camera and AI movement.
    feet=np.where(a[max(0,int(ys.max())-7):int(ys.max())+1,:,3]!=0)[1]
    center=(int(feet.min())+int(feet.max()))//2
    source=canvas.crop((center-80,46,center+80,210))
    if sprites[0]['attr']&0x800:source=source.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    return quantize(source.resize((80,94),Image.Resampling.NEAREST))
ranges=[
 [('idle','goro-native',2412,2442),('walk','goro-native',4110,4144),('punch','goro-native',4474,4510),('kick','goro-native',3090,3118),('jump','goro-native',2496,2556),('shot','goro-cast-timing',14,74),('hit','goro-hit',2514,2528),('fall','goro-hit',2520,2570),('victory','goro-native',4046,4096),('grab','goro-native',3968,4046)],
 [('idle','shang-native',2442,2478),('walk','shang-native',3470,3530),('punch','shang-native',2500,2540),('kick','shang-native',2500,2540),('jump','shang-native',3470,3530),('shot','shang-cast-timing',0,108),('hit','shang-hit',2514,2540),('fall','shang-hit',2680,2890),('victory','shang-native',2400,2490),('unused','shang-native',2400,2406)]
]
sequences=[]
for boss,actions in enumerate(ranges):
    seqs=[]
    for name,folder,start,end in actions:
        ids=[]
        for frame in range(start,end,1 if name=='shot' else 2 if name=='idle' else 12 if name=='grab' else 10):
            a=native(folder,frame,boss)
            if a is not None:
                pid=add(a,-16,-10);ids.extend([pid]*(2 if name=='idle' else 1))
        assert ids,(boss,name)
        if name=='idle':
            first=np.frombuffer((R/f'build/{folder}/{start:06d}.wram').read_bytes(),'<u2')
            last=np.frombuffer((R/f'build/{folder}/{end:06d}.wram').read_bytes(),'<u2')
            assert first[0xcbf6//2]==last[0xcbf6//2] and len(ids)==(30 if boss==0 else 36)
        seqs.append(ids)
        images=[]
        for pid in ids:
            p=poses[pid];im=Image.new('RGB',(80,100));im.paste(Image.fromarray(colors[preview[pid]]),(p[2]+16,p[4]+10));images.append(im.resize((240,300),Image.Resampling.NEAREST))
        images[0].save(O/f'boss-{boss}-{name}.gif',save_all=True,append_images=images[1:],duration=17 if name=='idle' else 100,loop=0)
    sequences.append(seqs)
# Goro's moves as the native game displays them, one entry per field
# (probe_goro_poses.py). Earlier drawings keep their IDs and bytes.
drawn={}
def displayed(window,start,count):
    out=[]
    for field in range(start,start+count):
        a=native('goro-timeline',window*1000+field,0);assert a is not None,(window,field)
        # One native drawing keeps one ID, whatever field or rounding it appears with.
        if native_key not in drawn:drawn[native_key]=a
        out.append(native_key)
    # Single-field states are half-updated sprite lists: hold the preceding drawing.
    for n in range(1,len(out)-1):
        if out[n]!=out[n-1] and out[n]!=out[n+1]:out[n]=out[n-1]
    if window==3:
        # The native screen top cuts his head off near the apex. All of these fields
        # show one airborne pose, so use its whole drawing throughout.
        assert out[19]==out[40] and out[19][0][1]==max(k[0][1] for k in out[18:49])
        out[18:49]=[out[19]]*31
    print('native window',window,'drawings',len(set(out)))
    return [add(drawn[k],-16,-10) for k in out]
lift=displayed(4,0,32)
for seq,ids in {1:displayed(0,0,45),2:displayed(1,0,38),3:displayed(2,0,29),4:displayed(3,0,63),
    # Lift 0-31; squeeze 32-61 (repeated); lift again 62-93; throw 94-179.
    9:lift+displayed(5,0,30)+displayed(6,0,118)}.items():sequences[0][seq]=ids
assert [len(sequences[0][n]) for n in (1,2,3,4,9)]==[45,38,29,63,180]
# Leave out the sparse samples these replace. Every drawing still shown keeps its bytes.
shown=sorted({p for group in sequences for seq in group for p in seq});packed=bytearray();kept=[]
for p in shown:
    offset,width,x,height,y=poses[p];start=offset-base;kept.append([base+len(packed),width,x,height,y]);packed+=blob[start:start+(width+4)*height]
print('superseded drawings left out',len(poses)-len(kept))
sequences=[[[shown.index(p) for p in seq] for seq in group] for group in sequences];blob=packed;poses=kept
directory=base+len(blob)
for p in poses:blob.extend(struct.pack('<IBbBb',*p))
from mk_font import text_image
shots=base+len(blob)
for boss,frame,box,size in [(0,3634,(224,104,256,128),(16,12)),(1,2600,(68,98,132,130),(32,16))]:
    v=VDP(R/f'build/{("goro","shang")[boss]}-native/{frame:06d}.vdp')
    sprite=v.sprite_canvas([s for s in v.sprites() if s['palette']==1]).crop(box).resize(size,Image.Resampling.NEAREST)
    if boss:sprite=sprite.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    canvas=Image.new('RGBA',(32,16));canvas.alpha_composite(sprite,((32-size[0])//2,(16-size[1])//2));a=quantize(canvas)
    for view in (a,a[:,::-1]):
        for phase in range(2):blob.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
banners=base+len(blob)
for name in ('GORO','SHANG TSUNG','REPTILE'):
    text=text_image(name+' WINS').convert('RGBA');im=Image.new('RGBA',(128,24));im.alpha_composite(text,((128-text.width)//2,(24-text.height)//2))
    a=(np.array(im)[:,:,3]!=0).astype(np.uint8);blob.extend(((a[:,::2]<<4)|a[:,1::2]).tobytes())
from reptile_masks import append as append_masks
if options.reuse_reptile_masks:
    saved=options.reuse_reptile_masks;header=(saved/'boss_assets.h').read_text()
    def constant(name):return int(re.search(name+r' (\d+)UL',header)[1])
    oldbase=constant('MK_BOSS_BASE');first=constant('MK_BOSS_BANNERS')+3*128*24//2
    old_directory=constant('MK_REPTILE_MASKS');end=constant('MK_BOSS_SEQUENCES')
    original=(saved/'BOSSES.DAT').read_bytes();delta=base+len(blob)-first
    blob.extend(original[first-oldbase:old_directory-oldbase]);reptile_directory=base+len(blob)
    for (pointer,) in struct.iter_unpack('<I',original[old_directory-oldbase:end-oldbase]):
        assert not pointer or first<=pointer<old_directory
        blob.extend(struct.pack('<I',pointer+delta if pointer else 0))
else:reptile_directory=append_masks(R,m,blob,base)
sequence_address=base+len(blob)
blob.extend(v for group in sequences for seq in group for v in seq)
assert base+len(blob)+16384<=limit,('Boss poses/caches overlap announcer',len(blob),limit-base)
(O/'BOSSES.DAT').write_bytes(blob)
(O/'bosses.json').write_text(json.dumps(dict(base=base,limit=limit,bytes=len(blob),directory=directory,poses=poses,sequences=sequences,ranges=ranges,idle_period_fields=[30,36]),indent=2))
h=f'#define MK_BOSS_BYTES {len(blob)}UL\n#define MK_BOSS_BASE {base}UL\n#define MK_BOSS_DIRECTORY {directory}UL\n'
h+=f'#define MK_BOSS_BANNERS {banners}UL\n'
h+=f'#define MK_BOSS_SHOTS {shots}UL\n'
h+=f'#define MK_REPTILE_MASKS {reptile_directory}UL\n'
h+='static const u8 mk_boss_lengths[2][10] PROGMEM={'+','.join('{'+','.join(str(len(s)) for s in seqs)+'}' for seqs in sequences)+'};\n'
flat=[];offsets=[]
for seqs in sequences:
    group=[]
    for seq in seqs:group.append(len(flat));flat.extend(seq)
    offsets.append(group)
h+='static const u16 mk_boss_offsets[2][10] PROGMEM={'+','.join('{'+','.join(map(str,g))+'}' for g in offsets)+'};\n'
h+=f'#define MK_BOSS_SEQUENCES {sequence_address}UL\n'
(O/'boss_assets.h').write_text(h)
print(dict(bytes=len(blob),available=limit-base,poses=len(poses)))

