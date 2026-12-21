"""Stage the southern Moblin/chest room without mutating a running bundle."""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_bottle_east import switch_art
from export_hideout import object_tiles,oam_pose
from export_ladx import dac,pack4
from room_assets import rgb555
from pack_sprites import encode
from compile_rooms import entities
from ladx_rooms import section,assembly_bytes
OUT=ROOT/'default/bottle-south';ROOM=24;RAW_ROOM=0x38
POSES=12408;ATLAS=12512;FIRST=19;EXTRA=17800;FALLBACK=18707
META=15500;BLOCKS=17000;CLOSED=18575;OPENED=21527

def repack(raw,a,templates,extra):
    colors=list(map(dac,rgb555(a['palettes'][:64])))
    bg=[[colors[(attr&7)*4+c] for c in t] for attr,t in zip(a['attrs'],a['tiles'])]
    groups=[];slots=(0,1,2,3)
    for tile in sorted(bg+[t for patch in templates+extra for t in patch],key=lambda t:-len(set(t))):
        ink=set(tile)
        if any(ink<=g for g in groups):continue
        fits=[g for g in groups if len(g|ink)<=4]
        if fits:min(fits,key=lambda g:len(g|ink)).update(ink)
        else:groups.append(ink)
    assert len(groups)<=7,groups
    pal=bytearray(raw[11960:12088])
    for p,g in enumerate(groups):
        for ink,c in zip(slots,sorted(g)+[0]*4):pal[p*16+ink]=c
    fixed={4:31,5:0,6:104,7:175,8:156,9:74,10:11,11:30,12:0,13:7,14:225,15:175}
    for p in range(8):
        for ink,c in fixed.items():pal[p*16+ink]=c
    maps=[{c:i for i,c in zip(slots,sorted(g))} for g in groups]
    def tile(data):
        p=next(i for i,g in enumerate(groups) if set(data)<=g)
        return bytes([p])+pack4([maps[p][c] for c in data])
    for i,data in enumerate(bg):
        t=tile(data);raw[i*32:(i+1)*32]=t[1:];raw[11520+i]=t[0]|(a['attrs'][i]&128)
    raw[11960:12088]=pal
    block=b''.join(tile(t) for p in templates for t in p);assert len(block)==792;raw[BLOCKS:BLOCKS+len(block)]=block
    for base,patch in zip((CLOSED,OPENED),extra):raw[base:base+132]=b''.join(tile(t) for t in patch)
    return len(groups)

def store_atlas(raw,frames):
    data,_,_=encode(frames,ATLAS);data=bytearray(data);directory=len(frames)*150
    assert len(frames)<=24 and ATLAS+min(FIRST,len(frames))*150<META
    assert EXTRA+max(0,len(frames)-FIRST)*150<18552
    assert FALLBACK+len(data)-directory<=OPENED
    def relocate(ptr):
        if ptr>=ATLAS+directory:return FALLBACK+ptr-ATLAS-directory
        if ptr>=ATLAS+FIRST*150:return EXTRA+ptr-ATLAS-FIRST*150
        return ptr
    locations=[]
    for i in range(len(frames)):
        at=i*150;ptr=int.from_bytes(data[at+148:at+150],'little');data[at+148:at+150]=relocate(ptr).to_bytes(2,'little')
        dest=ATLAS+i*150 if i<FIRST else EXTRA+(i-FIRST)*150;raw[dest:dest+150]=data[at:at+150];locations.append(dest)
    raw[FALLBACK:FALLBACK+len(data)-directory]=data[directory:]
    return dict(frame_count=len(frames),directory_locations=locations,fallback_base=FALLBACK,fallback_bytes=len(data)-directory)

def sword_boxes():
    def data(label):return assembly_bytes(section('code/bank2.asm',label))
    dx,dy,needed,rx,ry,extra=(data(k) for k in ('LinkDirectionTo_wC13A','LinkDirectionTo_wC139','LinkDirectionToStaticSwordCollitionCheckNeeded','LinkDirectionTo_wC141','LinkDirectionTo_wC143','LinkDirectionToOffset'))
    return [[int(needed[d*6+p]!=0),(dx[d*6+p]+needed[d*6+p])&255,rx[d*6+p],(dy[d*6+p]+extra[d*6+p])&255,ry[d*6+p]] for d in range(4) for p in (1,2,3)]

def main():
    OUT.mkdir(exist_ok=True);records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)]
    hashes=[hashlib.sha256(r).hexdigest() for r in records];raw=records[ROOM]
    a,record,cells,templates,transitions=switch_art(RAW_ROOM);g=a['g'];rows=list(g.mem[0xc193:0xc197])
    assert rows==[144,145,156,147] and [i for i,v in enumerate(a['physical']) if v==0xa0]==[43]
    colors=list(map(dac,rgb555(a['palettes'][:64])));chest=[object_tiles(g,43,obj,colors) for obj in (0xa0,0xa1)]
    groups=repack(raw,a,templates,chest)
    boxes=sword_boxes();raw[15368:15428]=bytes(v for b in boxes for v in b)
    wx=assembly_bytes(section('code/entities/07_moblin_sword.asm','Data_007_7A85'))[:8];wy=assembly_bytes(section('code/entities/07_moblin_sword.asm','Data_007_7A8D'))[:8]
    weapon=[[x,2,y,2] for x,y in zip(wx,wy)];raw[15432:15464]=bytes(v for b in weapon for v in b)
    frames=[];poses=[];source_poses=[];mapping={0:5,11:10,30:11,175:7,225:14,156:8,74:9}
    def add(frame):
        if frame not in frames:frames.append(frame)
        return frames.index(frame)
    for variant in range(8):
        oam,ink=oam_pose(g,0xf0,variant);source_poses.append(dict(variant=variant,oam=oam,ink=[[x,y,c] for (x,y),c in sorted(ink.items())]))
        packed={p:mapping[c] for p,c in ink.items()};parts=[]
        for y in range(min(y for x,y in packed)//8*8,max(y for x,y in packed)+1,16):
            for x in range(min(x for x,y in packed)//8*8,max(x for x,y in packed)+1,16):
                frame=pack4([packed.get((x+px,y+py),0) for py in range(16) for px in range(16)])
                if any(frame):parts.append([x,y,add(frame)])
        assert 0<len(parts)<=4;poses.append(parts)
        raw[POSES+variant*13:POSES+(variant+1)*13]=bytes([len(parts),*[v&255 for p in parts for v in p]]).ljust(13,b'\0')
    extras=[pose(g,0x15,0x4320,0),pose(g,3,0x5c78,0,True)];extra_indices=[]
    for p in extras:
        frame=[0]*256
        for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
        extra_indices.append(add(pack4(frame)))
    layout=store_atlas(raw,frames);placed=entities()[1,RAW_ROOM];assert [e['id'] for e in placed]==[20,102]
    raw[18552:18559]=bytes([2,32,96,20,80,64,102]);raw[12128:12136]=bytes([66,83,43,*extra_indices,0,0,0])
    for i,data in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(data)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    report=dict(status='southern room staged; native integration pending',index=ROOM,room=RAW_ROOM,input_record_sha256=hashes,
        source_loader_sprite_rows=rows,entities=placed,chest=dict(cell=43,reward='CHEST_SMALL_KEY',closed_patch=CLOSED,opened_patch=OPENED),
        switch_cells=[list(v) for v in cells],switch_templates=templates,switch_transitions=transitions,background_groups=groups,
        sword_boxes=boxes,weapon_boxes=weapon,sword_box_base=15368,weapon_box_base=15432,source_poses=source_poses,poses=poses,pose_base=POSES,atlas_base=ATLAS,atlas_first_count=FIRST,atlas_extra_base=EXTRA,
        switch_pose=extras[0],key_pose=extras[1],switch_frame=extra_indices[0],key_frame=extra_indices[1],record_bytes=len(raw),**layout)
    (OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define BOTTLE_SOUTH_ROOM {ROOM}\n#define BOTTLE_SOUTH_SWORD_BOXES 15368U\n#define BOTTLE_SOUTH_WEAPON_BOXES 15432U\n#define BOTTLE_SOUTH_POSES {POSES}U\n#define BOTTLE_SOUTH_ATLAS {ATLAS}U\n#define BOTTLE_SOUTH_EXTRA {EXTRA}U\n#define BOTTLE_SOUTH_FIRST {FIRST}\n#define BOTTLE_SOUTH_SWITCH_FRAME {extra_indices[0]}\n#define BOTTLE_SOUTH_KEY_FRAME {extra_indices[1]}\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle';(live/'18.bin').write_bytes(raw);(live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['south']=report;(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged south Moblin/chest room:',len(frames),'frames,',groups,'BG palettes; switch metadata/geometry preserved')
if __name__=='__main__':main()
