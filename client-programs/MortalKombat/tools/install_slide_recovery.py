"""Pack native slide reactions into proven-unused image storage.

Identical existing native payloads are shared without changing their pixels,
dimensions or root offsets. Normal and lethal slides have separate timelines.
"""
import hashlib,json,re,struct
from pathlib import Path
import numpy as np
from pack_native_sweeps import directory

def slide_motion(out):
    """Keep the measured motion row and its executable-test oracle in sync."""
    path=out/'dynamics-reference.json';r=json.loads(path.read_text())
    assert r['rows'][2] in ([82,27,4,48,0,37],[82,27,4,48,1,37])
    r['rows'][2]=[82,27,4,48,1,37]
    r['slide_motion']=dict(start=1,end=37,period=11,period_skip=7,extra_skips=[3],steps=32,travel_q4=1536,contact_start=11,reference='native-slide-timing-reference.json')
    r['remaining']=[entry for entry in r.get('remaining',[]) if 'commands not yet recovered' not in entry]
    path.write_text(json.dumps(r,indent=2))
    header=out/'dynamics_assets.h';text=header.read_text()
    row='static const u8 mk_special_motion[7][6] PROGMEM={'+','.join('{'+','.join(map(str,row))+'}' for row in r['rows'])+'};'
    text=re.sub(r'static const u8 mk_special_motion\[7\]\[6\] PROGMEM=\{[^;]+;',lambda _:row,text)
    header.write_text(text)

def generate(out):
    out=Path(out);slide_motion(out);m=json.loads((out/'assets.json').read_text())
    if m.get('native_slide_recovery_records'):directory(out);return
    art=json.loads((out/'native-slide-recovery-art.json').read_text())
    layout=json.loads((out/'sweep-recovery-layout.json').read_text());data=bytearray((out/'MK.DAT').read_bytes())
    poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']
    native={r['pose'] for k in ('native_sweep_records','native_recovery_records','native_jump_recovery_records') for r in m[k]}
    seen={};dedup=[]
    for pid,p in enumerate(poses):
        a=p['offset'];n=(p['width']+4)*p.get('height',84)
        if a+n>len(data):continue
        key=(p['fighter'],p['width'],p.get('height',84),bytes(data[a:a+n]))
        if pid in native and key in seen and seen[key][1]!=a:
            source,address=seen[key];p['offset']=address;dedup.append(dict(pose=pid,source_pose=source,old_offset=a,offset=address,bytes=n))
        else:seen.setdefault(key,(pid,a))
    for key in ('native_sweep_records','native_recovery_records','native_jump_recovery_records'):
        for record in m[key]:record['offset']=poses[record['pose']]['offset']
    start,limit=m['packed_base_region'];available=np.ones(limit-start,bool)
    for p in poses:
        a=p['offset'];z=a+(p['width']+4)*p.get('height',84)
        if start<=a<limit:available[a-start:z-start]=False
    for record in m.get('reptile_inline_records',[]):
        a=record['offset'];available[a-start:a-start+record['bytes']]=False
    free=[];begin=None
    for i,flag in enumerate(np.append(available,False)):
        if flag and begin is None:begin=i+start
        if not flag and begin is not None:free.append([begin,i+start]);begin=None
    def allocate(raw):
        span=min((s for s in free if s[1]-s[0]>=len(raw)),key=lambda s:s[1]-s[0],default=None)
        assert span is not None,('native slide storage',len(raw),sum(z-a for a,z in free))
        a=span[0];span[0]+=len(raw);data[a:a+len(raw)]=raw;return a
    pose_directory=allocate(bytes((base+len(art['poses']))*8))
    payloads={}
    for index,p in sorted(enumerate(art['poses']),key=lambda item:-len(item[1].get('payload',''))):
        if 'payload' in p:payloads[index]=allocate(bytes.fromhex(p['payload']))
    records=[]
    for index,p in enumerate(art['poses']):
        p=dict(p);raw=bytes.fromhex(p.pop('payload',''));alias=p.pop('image_alias',None)
        p['offset']=payloads[index] if alias is None else poses[alias]['offset']
        poses.append(p);m['combat_poses'].append(p)
        records.append(dict(pose=base+index,offset=p['offset'],bytes=len(raw),image_alias=alias))
    assert len(poses)<2048
    for f,name in enumerate(m['fighters']):
        group=[]
        for mode in range(4,8):
            case=next(c for c in art['cases'] if c['fighter']==name and c['mode']==mode)
            raw=b''.join(struct.pack('<Hb',pid|(height<<11),dx) for pid,height,dx in case['steps'])
            address=allocate(raw)
            layout['tables']['addresses'][f].append(address);layout['tables']['lengths'][f].append(len(case['steps']));layout['tables']['ko'][f].append(case['ko'])
            group.append(case['steps'])
        m.setdefault('slide_recovery_sequences',[]).append(group)
    # Correct the one camera-contaminated diagonal knockback sample.
    address=layout['tables']['addresses'][1][2]+4*3+2;old=struct.unpack_from('<b',data,address)[0]
    assert old==-48;struct.pack_into('<b',data,address,-24)
    m['native_jump_recovery_sequences'][1][4][2]=-24
    installed=json.loads((out/'jump-reaction-installed.json').read_text());installed['sequences'][1][4][2]=-24
    (out/'jump-reaction-installed.json').write_text(json.dumps(installed,indent=2))
    records_patch=[dict(fighter='kano',mode=2,field=4,address=address,before=-48,after=-24,camera_word=0xab9a)]
    # Bonus victims retain their previous 39/19-field slide recovery behavior.
    fallback=[0]*6;lengths=[0]*6;kos=[0]*6
    for ticks in (40,20):
        steps=[(m['slide_pose_ids'][0] if t>=ticks-4 else m['slide_pose_ids'][1],0,0) for t in range(ticks)]
        fallback.append(allocate(b''.join(struct.pack('<Hb',pid,dx) for pid,h,dx in steps)));lengths.append(ticks);kos.append(ticks-1)
    layout['tables']['addresses'].append(fallback);layout['tables']['lengths'].append(lengths);layout['tables']['ko'].append(kos)
    raw=b''.join(struct.pack('<IBB',layout['tables']['addresses'][f][mode],layout['tables']['lengths'][f][mode],layout['tables']['ko'][f][mode])+bytes(2) for f in range(8) for mode in range(8))
    recovery_directory=allocate(raw)
    windows=[m['strike_windows'][f]+m['close_windows'][f] for f in range(7)]
    contact=allocate(bytes(v for fighter in windows for row in fighter for v in row))
    m['contact_windows']=dict(address=contact,rows=windows)
    high=','.join(str(w[2][1]) for w in m['strike_windows'])
    (out/'contact_windows.h').write_text(f'#define MK_CONTACT_WINDOWS {contact}UL\nstatic const u8 mk_high_kick_end[7] PROGMEM={{{high}}};\n')
    free=[s for s in free if s[0]<s[1]]
    m.update(packed_pose_directory=pose_directory,native_slide_recovery_records=records,
             native_payload_sharing=dedup,world_motion_patches=records_patch,
             packed_free_spans=free,packed_free_start=max([start]+[a for a,z in free]),
             packed_unused_bytes=sum(z-a for a,z in free))
    # packed_free_start is only the contiguous tail; fragmented free spans are
    # authoritative for subsequent allocation/loading.
    m['packed_free_start']=next((a for a,z in free if z==limit),limit)
    layout.update(slide_exact_native_art=True,recovery_modes=8,descriptor_stride=8,descriptor_address=recovery_directory)
    header=(out/'recovery_assets.h').read_text()
    header=re.sub(r'MK_RECOVERY_DIRECTORY \d+UL',f'MK_RECOVERY_DIRECTORY {recovery_directory}UL',header)
    header+='\n#define MK_RECOVERY_MODES 8\n#define MK_RECOVERY_DESCRIPTOR_BYTES 8\n';(out/'recovery_assets.h').write_text(header)
    (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
    (out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
    print('Installed slide descriptors',len(records),'shared old payloads',len(dedup),'free bytes',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
