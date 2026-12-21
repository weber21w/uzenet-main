"""Export room35 beetles and the original paired north key door to room2F."""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_bottle_east import repack
from export_bottle_south import sword_boxes
from export_hideout import object_tiles
from export_ladx import dac,pack4
from room_assets import rgb555
from pack_sprites import encode
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-spiked';ATLAS=13568;DOOR=16000

def main():
    OUT.mkdir(exist_ok=True);records=[bytearray((ROOT/f'default/bottle-button/{i:02X}.bin').read_bytes()) for i in range(32)];hashes=[hashlib.sha256(r).hexdigest() for r in records];reports=[]
    for index,cells,objects in ((21,(7,8),(0x2d,0x2e,0x43,0x44)),(15,(77,78),(0x2f,0x30,0x8c,0x08))):
        a,record=source(index+0x20);g=a['g'];colors=list(map(dac,rgb555(a['palettes'][:64])));art=[object_tiles(g,cells[i&1],obj,colors) for i,obj in enumerate(objects)]
        raw=records[index];groups=repack(raw,a,[],index+0x20,art)
        poses=[];frames=[];props=[]
        if index==21:
            poses=[pose(g,7,0x7784,v) for v in range(4)]+[pose(g,0x15,0,0,shadow=True)];mapping={0:5,104:6,175:7}
            for p in poses:
                frame=[0]*256
                for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
                frames.append(pack4(frame))
            atlas,_,_=encode(frames,ATLAS);assert ATLAS+len(atlas)<DOOR;raw[ATLAS:ATLAS+len(atlas)]=atlas
            assert ATLAS+len(atlas)<15368;raw[15368:15428]=bytes(v for b in sword_boxes() for v in b)
            raw[18552:18559]=bytes([2,80,32,44,128,96,44]);g.setpair(0,0);g.setpair(1,44);g.call(0x4871,3);props=[g.read(at) for at in (0xc340,0xc350,0xc360,0xc430)]
        ph=assembly_bytes(section('data/objects/physics.asm','Indoors1ObjectPhysicFlags'))
        reports.append(dict(index=index,room=index+0x20,source_rows=list(g.mem[0xc193:0xc197]),cells=list(cells),objects=list(objects),source_art=art,physics=[ph[o] for o in objects],groups=groups,poses=poses,entity_properties=props,atlas_bytes=len(atlas) if index==21 else 0))
    for i,r in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(r)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records));(OUT/'manifest.json').write_text(json.dumps(dict(status='source export; native validation separate',input_record_sha256=hashes,atlas=ATLAS,door_patch=DOOR,rooms=reports),indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define BOTTLE_SPIKED_ROOM 21\n#define BOTTLE_SPIKED_NORTH 15\n#define BOTTLE_SPIKED_ATLAS {ATLAS}U\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle'
        for index in (15,21):(live/f'{index:02X}.bin').write_bytes(records[index])
        (live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['spiked']=json.loads((OUT/'manifest.json').read_text());(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Exported source room35 beetles and room35/2F paired key-door art')
if __name__=='__main__':main()
