"""Install extracted uppercut/knee drawings without altering measured physics."""
import hashlib,json,struct
from pathlib import Path
from pack_native_sweeps import directory

def generate(out):
    out=Path(out);m=json.loads((out/'assets.json').read_text())
    if m.get('native_recovery_records'):directory(out);return
    assert m['sprite_storage']=='unified-packed'
    art=json.loads((out/'recovery-art.json').read_text())
    layout=json.loads((out/'sweep-recovery-layout.json').read_text())
    data=bytearray((out/'MK.DAT').read_bytes());before=bytes(data)
    base=len(m['poses'])+len(m['combat_poses']);cursor=m['packed_free_start'];records=[]
    assert base==1380 and len(art['poses'])==147
    for i,p in enumerate(art['poses']):
        p=dict(p);raw=bytes.fromhex(p.pop('payload'))
        assert len(raw)==(p['width']+4)*p['height']
        p['offset']=cursor;data[cursor:cursor+len(raw)]=raw
        m['combat_poses'].append(p)
        records.append(dict(pose=base+i,offset=cursor,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest()))
        cursor+=len(raw)
    fields=0
    for index,case in enumerate(art['cases']):
        f=index//2;mode=index%2
        assert case['fighter']==m['fighters'][f]
        # Historical capture folders call the second launch reaction 'sweep';
        # the measured knee reaction uses runtime table mode 1.
        assert case['move']==('uppercut','sweep')[mode]
        address=layout['tables']['addresses'][f][mode]
        assert len(case['steps'])==layout['tables']['lengths'][f][mode]
        seq=[]
        for t,(pose,height) in enumerate(case['steps']):
            assert base<=pose<base+len(records)<2048
            old_pose,old_height,dx=struct.unpack_from('<HBb',data,address+t*4)
            assert height==old_height,(f,mode,t,height,old_height)
            struct.pack_into('<H',data,address+t*4,pose)
            assert data[address+t*4+2:address+t*4+4]==before[address+t*4+2:address+t*4+4]
            seq.append([pose,1,height]);fields+=1
        m['recovery_sequences'][f][mode]=seq
    m['packed_pose_directory']=cursor
    cursor+=8*(base+len(records));limit=m['packed_base_region'][1]
    assert cursor<=limit
    m.update(native_recovery_records=records,packed_free_start=cursor,packed_unused_bytes=limit-cursor,
             recovery_art_note='Measured native uppercut/knee pixels, field timing and root motion')
    layout['uppercut_knee_exact_native_art']=True
    (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
    (out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
    report=dict(passed=True,native_recovery_drawings=len(records),native_recovery_fields=fields,
                payload_bytes=sum(r['bytes'] for r in records),remaining_reserved_bytes=limit-cursor,
                timing_height_root_and_sound_tables_preserved=True)
    (out/'native-recovery-storage-checks.json').write_text(json.dumps(report,indent=2));print(report)

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
