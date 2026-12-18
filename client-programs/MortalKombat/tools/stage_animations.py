"""ROM tile animations and camera-independent cloud strips for the compositor."""
from pathlib import Path
import json
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1]

def export_animations(stages,indices,packed,blob):
    metadata=[];sequences=[]
    for stage in range(3):
        images=[];sequence=[];unique={};verified=0
        if stage==0:
            paths=[ROOT/f'build/courtyard-animation/{f:06d}.vdp' for f in range(11700,11956,4)]
        elif stage==1:
            paths=[ROOT/f'build/stage-animation/{f:06d}.vdp' for f in range(5704,5960)]
        else:paths=[ROOT/'build/pit-animation/008100.vdp']*513
        ref=VDP(paths[0]);rb=(ref.r[13]&63)*512
        pit_planes=[ref.plane(i) for i in range(2)] if stage==2 else None
        for step,path in enumerate(paths):
            v=VDP(path)
            if stage!=2 or step==0:
                decoded=np.asarray(v.background());original=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'))
                visible=np.asarray(v.sprite_canvas(v.sprites()))[:,:,3]==0;visible[:32]=False
                assert np.array_equal(decoded[visible],original[visible]),('background source',stage,path)
                verified+=int(visible.sum())
            # Lock the view to the original stage snapshot, removing camera motion.
            b=(v.r[13]&63)*512;v.words=v.words.copy();v.words[b:b+448]=ref.words[rb:rb+448];v.vs=ref.vs
            if stage==2:
                v.plane=lambda which:pit_planes[which]
                # Native cloud bands use differential horizontal scrolling.
                # Approximate their observed 8:6:5:4 speeds with integral steps
                # every nine game updates, yielding an exactly closed tile loop.
                for top,bottom,speed in [(32,72,8),(72,112,6),(112,128,5),(128,136,4)]:
                    for y in range(top,bottom):v.words[b+y*2+1]=(int(ref.words[rb+y*2+1])+((step*speed)&~3))&65535
            im=v.background().resize((160,128),Image.Resampling.NEAREST)
            a=indices(im);key=a.tobytes()
            if stage==2 and step==512:
                assert np.array_equal(a,images[0]),'Cloud loop does not wrap cleanly'
                break
            if key not in unique:unique[key]=len(images);images.append(a)
            sequence.append(unique[key])
        base=indices(stages[stage]);changed=np.any(np.stack(images)!=base,axis=0)
        yy,xx=np.where(changed);left=int(xx.min())&~1;right=(int(xx.max())+2)&~1;top=int(yy.min());bottom=int(yy.max())+1
        offset=len(blob);frame_bytes=(right-left)//2*(bottom-top)
        extra={}
        if stage==2:
            # One circular row of cloud pixels, rather than 512 rendered views.
            # The moon/cloud overlap needs precomposition; its upper strip
            # repeats after 64 steps. Lower clouds are circular rows.
            assert (top,bottom,left,right)==(18,70,0,160)
            plane=ref.plane
            def cloud_plane(which):
                a,p=plane(which)
                return (np.zeros_like(a),np.ones_like(p)) if which==0 else (a,p)
            ref.plane=cloud_plane
            ring=indices(ref.background(width=1024).resize((512,128),Image.Resampling.NEAREST))[41:70]
            for step in range(512):
                assert np.array_equal(images[sequence[step]][18:41],images[sequence[step%64]][18:41]),('upper cloud period',step)
                for y in range(41,70):
                    speed=6 if y<64 else 5
                    shift=((step*speed)&~3)//2
                    assert np.array_equal(np.roll(ring[y-41],shift)[:160],images[sequence[step]][y]),('cloud circular row',step,y)
            blob.extend(packed(ring));upper_offset=len(blob)
            for step in range(64):blob.extend(packed(images[sequence[step]][18:41]))
            np.save(ROOT/'build/actors/pit-reference.npy',np.array([images[i] for i in sequence]))
            extra=dict(representation='circular-rows-and-moon-strip',row_bytes=256,upper_offset=upper_offset,upper_frames=64,stored_bytes=len(blob)-offset,reference='pit-reference.npy',phase_groups=7)
            frame_bytes=256
        else:
            for a in images:blob.extend(packed(a[top:bottom,left:right]))
        meta=dict(stage=stage,sequence=sequence,offset=offset,frame_bytes=frame_bytes,left=left,right=right,top=top,bottom=bottom,step_updates=[4,1,9][stage],source_pixels_verified=verified,unique_frames=len(images))
        meta.update(extra);metadata.append(meta);sequences.append(sequence)
    assert len(blob)<61*65536,'Animation archive overlaps framebuffers'
    header='typedef struct { unsigned long offset; unsigned short bytes, length; unsigned char left,right,top,bottom,step; } MkBackground;\n'
    header+='static const MkBackground mk_backgrounds[3] PROGMEM={\n'+',\n'.join('{'+','.join(str(m[k]) for k in ['offset','frame_bytes'])+','+str(len(m['sequence']))+','+','.join(str(m[k]) for k in ['left','right','top','bottom','step_updates'])+'}' for m in metadata)+'};\n'
    header+='static const unsigned short mk_stage_sequences[3][512] PROGMEM={\n'+',\n'.join('{'+','.join(map(str,s))+'}' for s in sequences)+'};\n'
    pit=metadata[2]
    header+=f'#define MK_CLOUD_TOP {pit["upper_offset"]}UL\n'
    print(json.dumps([{k:v for k,v in m.items() if k!='sequence'} for m in metadata]),flush=True)
    return metadata,header
