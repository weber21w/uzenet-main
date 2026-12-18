"""Extract normal and lethal slide reactions; reuse identical resident images."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pack_native_sweeps import encode
from capture_reference import EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'special-timing-opt/baseline'
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes()
front=(O/'FRONT.DAT').read_bytes();extra=(O/'PUNCH_EXTRA.DAT').read_bytes()
reference=json.loads((O/'native-slide-recovery-reference.json').read_text());assert reference['source_sha256']==EXPECTED
poses=m['poses']+m['combat_poses'];known={};new=[];cases=[]
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
for pid,p in enumerate(poses):
    if p['fighter']=='scorpion' and not p.get('reptile_shades'):continue
    w=p['width'];h=p.get('height',84);a=p['offset'];data=blob;offset=a
    if a>=len(blob):
        if m['punch_extra']['slot']<=a<m['punch_extra']['slot']+len(extra):data=extra;offset=a-m['punch_extra']['slot']
        else:
            q=next(q for q in m['directional_jump_extra'] if q['slot']<=a<a+(w+4)*h<=q['slot']+q['bytes'])
            data=front;offset=q['disk']+a-q['slot']
    raw=data[offset:offset+w*h//2]
    shades=bytes.fromhex(p['reptile_shades']) if p.get('reptile_shades') and p['fighter']=='scorpion' else b''
    known.setdefault((p['fighter'],w,h,raw,shades),pid)
blocks=json.loads((O/'native-slide-block-reference.json').read_text());assert blocks['source_sha256']==EXPECTED
selected=[(f,name,c,5 if c['lethal'] else 4) for f,name in enumerate(m['fighters']) for c in reference['cases'] if c['fighter']==name and not c['facing'] and not c['phase']]
selected += [(f,name,c,6) for f,name in enumerate(m['fighters']) for c in reference['cases'] if c['fighter']==name and not c['facing'] and not c['phase'] and not c['lethal']]
selected += [(f,name,c,7) for f,name in enumerate(m['fighters']) for c in blocks['cases'] if c['fighter']==name and not c['facing'] and not c['phase']]
for f,name,case,mode in selected:
    attacker=mode>=6;body_name='sub-zero' if attacker else name
    origin=m['walk_origins'][2 if attacker else f];trace=case['trace'];seq=[];hashes=[]
    if attacker:
        trace=[]
        for t,row in enumerate(case['trace']):
            mapped=dict(row)
            if case['contact']-1<=t<(case.get('attacker_ready') or case['ready'] or 0):
                w=struct.unpack('<32768H',(R/'build'/case['folder']/f'{t:06}.wram').read_bytes())
                mapped.update(x=w[0xcc48//2],xf=w[0xcc4a//2],y=w[0xcc4c//2],yf=w[0xcc4e//2],floor_y=w[0xcbfe//2],pose=w[0xcbf6//2])
            trace.append(mapped)
    costume=VDP(R/f'build/recovery-native-{body_name}-uppercut/002100.vdp').colors[:16].copy()
    def world(row):
        camera=row['camera']-(65536 if row['camera']>=32768 else 0)
        return (row['x']+camera)*65536+row['xf']
    previous=world(trace[case['contact']-1])
    end=next(t for t in range(case['contact']+1,len(trace)) if case['trace'][t]['opponent_action']==0x303) if attacker else case['terminal']+1 if case['lethal'] else case['ready']
    for t in range(case['contact'],end):
        row=trace[t];yy=row['y']-(65536 if row['y']>=32768 else 0);floor=row['floor_y']
        height=max(0,((floor-yy)*65536-row['yf'])*4//(7*65536))
        delta=world(row)-previous;previous=world(row);assert delta%8192==0;dx=delta//8192
        if t==case['contact']:dx=0 # Contact/body separation precedes the recovery origin.
        elif attacker:dx=-dx
        if attacker:assert height==0
        assert -128<=dx<=127 and height<32
        sample=t
        while sample+1<(end if attacker else case['terminal']+8 if case['lethal'] else case['ready']) and trace[sample+1]['pose']==row['pose']:sample+=1
        path=R/'build'/case['folder']/f'{sample:06}.vdp'
        assert hashlib.sha256(path.read_bytes()).hexdigest()==next(r['vdp_sha256'] for r in case['frames'] if r['field']==sample)
        v=VDP(path);v.colors[16*int(attacker):16*(int(attacker)+1)]=costume
        row=trace[sample];yy=row['y']-(65536 if row['y']>=32768 else 0)
        hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs-=65536 if hs>=32768 else 0
        x=row['x']+hs-origin['x_calibration'];y=origin['crop_top']-63;image=Image.new('RGBA',(768,384))
        for s in reversed(v.sprites()):
            if s['palette']==int(attacker) and s['w']>=16:image.alpha_composite(s['image'],(s['x']+224,s['y']+floor-yy+64))
        rgba=np.asarray(image.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
        q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
        pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0;shades=np.zeros_like(pixels)
        for index,shade in ((2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)):
            shades[np.all(rgba[:,:,:3]==v.colors[index+16*int(attacker)],axis=2)&(rgba[:,:,3]!=0)]=shade
        if attacker:
            ys,xs=np.nonzero(pixels);l=int(xs.min())&~1;rr=(int(xs.max())+2)&~1;tt=int(ys.min());bb=int(ys.max())+1
            for array in (pixels,shades):
                old=array.copy();array[:]=0;array[tt:bb,176-rr:176-l]=old[tt:bb,l:rr][:,::-1]
        ys,xs=np.nonzero(pixels);left=int(xs.min())&~1;right=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
        trim=pixels[top:bottom,left:right];w=right-left;h=bottom-top;payload=encode(trim);mask=shades[top:bottom,left:right].tobytes()
        key=(body_name,w,h,payload[:w*h//2],mask if body_name=='scorpion' else b'')
        source=known.get(key);existing=poses[source] if source is not None and source<len(poses) else new[source-len(poses)] if source is not None else None
        if existing is not None and existing['x_offset']==left-64 and existing.get('y_offset',0)==top-36:pid=source
        else:
            p=dict(width=w,height=h,x_offset=left-64,y_offset=top-36,fighter=body_name,action='native-slide-recovery',frame=sample,reptile_shades=mask.hex())
            if existing is None:p['payload']=payload.hex()
            else:
                p['image_alias']=source
                if body_name=='scorpion':p['reptile_alias']=existing.get('reptile_alias',source)
            pid=len(poses)+len(new);new.append(p);known[key]=pid
        mirrored=np.zeros_like(pixels);mirrored[top:bottom,176-right:176-left]=trim[:,::-1]
        hashes.append([hashlib.sha256(a.tobytes()).hexdigest() for a in (pixels,mirrored)])
        seq.append([pid,height,dx])
    ground=0 if attacker else case['ground']-case['contact']
    ko=len(seq)-1 if attacker or case['lethal'] else next(t for t in range(ground,len(seq)) if trace[case['contact']+t]['action']==0x30a)-1
    cases.append(dict(fighter=name,mode=mode,lethal=case['lethal'],contact=case['contact'],ground=ground,ready=end,ko=ko,steps=seq,field_pixel_sha256=hashes))
report=dict(source_sha256=EXPECTED,base_pose_count=len(poses),poses=new,cases=cases)
(O/'native-slide-recovery-art.json').write_text(json.dumps(report,indent=2))
print('New descriptors',len(new),'image bytes',sum(len(bytes.fromhex(p.get('payload',''))) for p in new),'aliases',sum('image_alias' in p for p in new))
