"""Install trace-verified diagonal recovery art, retaining all physics bytes."""
import hashlib,json,struct
from pathlib import Path
from pack_native_sweeps import directory

def generate(out):
    out=Path(out);m=json.loads((out/'assets.json').read_text())
    if m.get('native_jump_recovery_records'):directory(out);return
    art=json.loads((out/'native-jump-recovery-art.json').read_text())
    layout=json.loads((out/'sweep-recovery-layout.json').read_text())
    data=bytearray((out/'MK.DAT').read_bytes());before=bytes(data)
    base=len(m['poses'])+len(m['combat_poses']);assert base==art['base_pose_count']
    cursor=m['packed_free_start'];records=[];sequences=[]
    for i,p in enumerate(art['poses']):
        p=dict(p);raw=bytes.fromhex(p.pop('payload'));assert len(raw)==(p['width']+4)*p['height']
        p['offset']=cursor;data[cursor:cursor+len(raw)]=raw;m['combat_poses'].append(p)
        records.append(dict(pose=base+i,offset=cursor,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest()));cursor+=len(raw)
    fields=0
    for f,case in enumerate(art['cases']):
        assert case['fighter']==m['fighters'][f]
        address=layout['tables']['addresses'][f][2];n=layout['tables']['lengths'][f][2]
        assert len(case['steps'])==n;seq=[]
        for t,(pose,height) in enumerate(case['steps']):
            code,dx=struct.unpack_from('<Hb',data,address+t*3)
            assert pose<base+len(records)<2048 and height==code>>11
            struct.pack_into('<H',data,address+t*3,(code&0xf800)|pose)
            assert data[address+t*3+2]==before[address+t*3+2]
            seq.append([pose,height,dx]);fields+=1
        sequences.append(seq)
    m['packed_pose_directory']=cursor;cursor+=8*(base+len(records));limit=m['packed_base_region'][1];assert cursor<=limit
    m.update(native_jump_recovery_records=records,native_jump_recovery_sequences=sequences,
             packed_free_start=cursor,packed_unused_bytes=limit-cursor,
             diagonal_recovery_art_note='Native diagonal-kick recovery pixels; measured timing and root motion retained')
    layout['diagonal_exact_native_art']=True
    (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
    (out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
    installed=json.loads((out/'jump-reaction-installed.json').read_text())
    installed.update(sequences=sequences,art=m['diagonal_recovery_art_note'])
    (out/'jump-reaction-installed.json').write_text(json.dumps(installed,indent=2))
    report=dict(passed=True,native_diagonal_drawings=len(records),native_diagonal_fields=fields,
                payload_bytes=sum(r['bytes'] for r in records),remaining_reserved_bytes=limit-cursor,
                timing_height_root_and_sound_tables_preserved=True)
    (out/'native-jump-recovery-storage-checks.json').write_text(json.dumps(report,indent=2));print(report)

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
