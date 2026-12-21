"""Stage raw34's explicit sprite sheets and eight Masked Mimic poses."""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_ladx import pack4,dac
from export_bottle_east import repack
from room_assets import rgb555
from compile_rooms import entities
from pack_sprites import encode
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-mimic';ROOM=20;RAW_ROOM=0x34;ATLAS=13568

def main():
    OUT.mkdir(exist_ok=True);a,record=source(RAW_ROOM);g=a['g'];rows=list(g.mem[0xc193:0xc197])
    assert rows==[144,145,88,155] # This room has explicit sheets; never inherit 31.
    placed=entities()[1,RAW_ROOM];assert [e['id'] for e in placed]==[143,143,46]
    event=assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[RAW_ROOM];assert event==0x81
    records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)]
    hashes=[hashlib.sha256(r).hexdigest() for r in records];raw=records[ROOM]
    # Free the item inks before installing them; the generic dungeon BG
    # also used8/9, so overwriting those colors alone recolors the floor.
    groups=repack(raw,a,[],RAW_ROOM)
    for p in range(8):raw[11960+p*16+8]=156;raw[11960+p*16+9]=74;raw[11960+p*16+12]=235;raw[11960+p*16+4]=192
    poses=[pose(g,25,0x4796,v) for v in range(8)];key=pose(g,3,0x5c78,0,True);rupee=pose(g,3,0x609c,0,True)
    # Keep the shared key drawing index230 (atlas frame6) in both key rooms.
    frames=[];mapping={0:5,7:13,175:7,104:6,156:8,74:9,192:4,235:12}
    for p in poses[:6]+[key]+poses[6:]+[rupee]:
        frame=[0]*256
        for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
        frames.append(pack4(frame))
    atlas,_,_=encode(frames,ATLAS);atlas=bytearray(atlas);directory=len(frames)*150;fallback=16000
    assert ATLAS+directory<15500 and fallback+len(atlas)-directory<18552
    for i in range(len(frames)):
        at=i*150+148;ptr=int.from_bytes(atlas[at:at+2],'little')
        if ptr>=ATLAS+directory:atlas[at:at+2]=(fallback+ptr-ATLAS-directory).to_bytes(2,'little')
    raw[ATLAS:ATLAS+directory]=atlas[:directory];raw[fallback:fallback+len(atlas)-directory]=atlas[directory:]
    location=bytes([len(placed)]+[v for e in placed for v in (e['x']*16,e['y']*16,e['id'])]);raw[18552:18552+len(location)]=location
    props=[]
    for e in placed:
        g.setpair(0,0);g.setpair(1,e['id']);g.call(0x4871,3)
        props.append([g.read(at) for at in (0xc340,0xc350,0xc360,0xc430)])
    for i,data in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(data)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    report=dict(status='staged source art; native integration pending',index=ROOM,room=RAW_ROOM,event=event,
        input_record_sha256=hashes,background_groups=groups,source_loader_sprite_rows=rows,entities=placed,entity_properties=props,
        source_poses=poses,key_pose=key,rupee_pose=rupee,atlas_directory_bytes=directory,atlas_fallback_base=fallback,atlas_fallback_bytes=len(atlas)-directory,pose_atlas_indices=[0,1,2,3,4,5,7,8],atlas_base=ATLAS,atlas_bytes=len(atlas),
        key_spawn=dict(x=32,y=44,z=112),record_bytes=len(raw))
    (OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define BOTTLE_MIMIC_ROOM {ROOM}\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle';(live/'14.bin').write_bytes(raw);(live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['mimic']=report;(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged explicit room34 sheets, eight Masked Mimic poses and shared Small Key sprite')
if __name__=='__main__':main()
