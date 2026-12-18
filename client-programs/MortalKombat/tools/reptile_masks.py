"""Recover costume-only color masks before the shared 4-bit palette loses them."""
import struct
import numpy as np
from PIL import Image
from megadrive_graphics import VDP

def append(root,meta,blob,base):
    regular=(root/'build/actors/MK.DAT').read_bytes()
    ids=set(meta['sequences'][6])
    for seq in meta['walk_sequences'][6]+meta['combat_sequences'][6]:ids.update(seq)
    for key in ['ending_sequences','movement_sequences','dizzy_sequences','mechanics_sequences','strike_sequences']:
        for seq in meta[key][6]:ids.update(s[0] for s in seq)
    for seq in meta.get('close_sequences',[[]]*7)[6]:ids.update(s[0] for s in seq)
    if 'throw_rows' in meta:ids.update(s[0] for s in meta['throw_rows'][6])
    count=len(meta['poses']);directory=[0]*(count+len(meta['combat_poses']))
    for pid in sorted(ids):
        if pid<count:
            p=meta['poses'][pid];folder=p['capture'];width=48;height=80
        else:
            i=pid-count;p=meta['combat_poses'][i];name=p['fighter'];width=p['width'];height=p.get('height',84)
            if i<meta['ending_base_pose_count']:folder='combat-'+name
            elif i<meta['movement_base_pose_count']:folder='ending-'+name+'-'+p['action']
            elif i<meta['sequence_base_pose_count']:folder='movement-'+name
            elif i<meta['mechanics_base_pose_count']:folder='finish-'+name
            elif i<meta['strikes_base_pose_count']:folder='mechanics-'+name
            else:folder='strikes-'+name
        path=root/f'build/{folder}/{p["frame"]:06d}.vdp'
        if pid>=count and p['action']=='native-throw':path=root/f'build/dynamics-{name}-throw/{p["frame"]+12:03}.vdp'
        elif pid>=count and p['action'] in ('close-punch','close-kick'):path=root/f'build/close-{name}/{10 if p["action"]=="close-punch" else 8}-{p["frame"]:03}.vdp'
        v=VDP(path);sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20]
        canvas=Image.new('RGBA',(768,256))
        for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+224,s['y']))
        if pid<count:
            box=p.get('source_crop',[0,68,96,208]);box=(box[0]+224,box[1],box[2]+224,box[3])
            im=canvas.crop(box).resize((48,80),Image.Resampling.NEAREST)
        else:
            w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)+hs-384
            if i<meta['ending_base_pose_count']:
                im=canvas.crop((x+192,62,x+352,209)).resize((80,84),Image.Resampling.NEAREST)
                im=im.crop((p['x_offset']+16,0,p['x_offset']+16+width,height))
            else:
                y=-1
                if p['action'] in ('air-punch','air-kick'):y-=104-int(w[0xcb4c//2])
                im=canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)
                left=p['x_offset']+64;top=p.get('y_offset',0)+36
                im=im.crop((left,top,left+width,top+height))
        rgba=np.asarray(im);mask=np.zeros((height,width),np.uint8)
        # These are exactly the native palette entries changed by the ROM's
        # Reptile mode; skin entries 1/3/4 retain their original colors.
        for index,shade in [(2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)]:
            mask[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
        offset=meta['pose_offset']+pid*3840 if pid<count else p['offset']
        raw=np.frombuffer(regular[offset:offset+width//2*height],np.uint8).reshape(height,width//2)
        pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(height,width)
        mask[pixels==0]=0
        if not np.any(mask):continue
        directory[pid]=base+len(blob)
        mask=np.pad(mask,((0,0),(0,(-width)%4)))
        packed=(mask[:,::4]<<6)|(mask[:,1::4]<<4)|(mask[:,2::4]<<2)|mask[:,3::4]
        blob.extend(packed.tobytes())
    address=base+len(blob);blob.extend(struct.pack('<'+'I'*len(directory),*directory))
    return address
