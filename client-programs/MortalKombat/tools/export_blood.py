"""Native blood spray masks; palette zero is opaque red only in this overlay."""
import json,re,sys
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
m=json.loads((OUT/'assets.json').read_text());base=m.get('blood_base_bytes',m['asset_bytes']);blob=bytearray((OUT/'MK.DAT').read_bytes()[:base]);blob[0]=7
source=ROOT/'build/strikes-kano';start=None
for frame in range(3320,3360,2):
    v=VDP(source/f'{frame:06d}.vdp');sp=[s for s in v.sprites() if s['palette']==2 and s['y']>35]
    if sp:start=frame;break
assert start is not None,'Native blood not found'
offsets=[];records=[];previews=[]
for heavy in (False,True):
    offsets.append(len(blob));images=[]
    for step in range(12):
        frame=start+step*4;v=VDP(source/f'{frame:06d}.vdp');sp=[s for s in v.sprites() if s['palette']==2 and s['y']>35]
        if not heavy:sp=sp[:2]
        # P2 root is 500; head center is 44 source pixels right of the root.
        hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
        cx=500+hs-384+44
        im=v.sprite_canvas(sp).crop((cx-48,60,cx+48,172)).resize((48,64),Image.Resampling.NEAREST)
        mask=np.asarray(im)[:,:,3]>0
        yy,xx=np.nonzero(mask)
        assert not len(xx) or (xx.min()>=(0 if heavy else 24) and xx.max()<42 and yy.max()<(62 if heavy else 43)), 'Update runtime blood bounds for new source masks'
        blob.extend(np.packbits(mask,axis=1).tobytes())
        rgb=np.zeros((64,48,3),np.uint8);rgb[mask]=[255,0,0];images.append(Image.fromarray(rgb).resize((192,256),Image.Resampling.NEAREST))
        records.append(dict(heavy=heavy,frame=frame,pixels=int(mask.sum())))
    images[0].save(OUT/('blood-heavy.gif' if heavy else 'blood-light.gif'),save_all=True,append_images=images[1:],duration=67,loop=0)
(OUT/'MK.DAT').write_bytes(blob)
(OUT/'blood_assets.h').write_text('#define MK_BLOOD_FRAMES 12\nstatic const u32 mk_blood_offsets[2] PROGMEM={'+','.join(str(p)+'UL' for p in offsets)+'};\n')
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
m.pop('pose_directory_base',None)
m.update(blood_base_bytes=base,asset_bytes=len(blob),blood_offsets=offsets,blood_frames=records,blood_color_index=0)
(OUT/'assets.json').write_text(json.dumps(m,indent=2));print(json.dumps(dict(bytes=len(blob),blood_bytes=len(blob)-base,source_start=start)))
