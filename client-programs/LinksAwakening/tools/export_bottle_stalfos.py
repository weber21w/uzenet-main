"""Stage source Stalfos/key art without changing the live regression's assets."""
import json
from pathlib import Path
from compile_rooms import load,entities
from room_assets import pixels,rgb555
from export_ladx import dac,pack4
from export_hideout import object_tiles
from ladx_rooms import assembly_bytes,section
from pack_sprites import encode
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/bottle-stalfos'
ATLAS=13568;LOCK_PATCH=16000

def source(room,inherit=None):
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    record=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==room)]
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),record,1,room,1,0,equipped=True)
    if inherit is not None:
        a['g'].mem[0xc193:0xc197]=inherit
        a['g'].call(0x0d1e);a['g'].call(0x2e73)
    return a,record

def pose(g,bank,table,variant,single=False,shadow=False):
    values={0xffec:80,0xffee:80,0xffef:80,0xfff1:variant,0xffea:5,0xc340:18 if shadow else 1 if single else 2,
        0xc470:0,0xc310:8 if shadow else 0,0xc155:0,0xc3c0:0,0xc124:0,0xc125:0,0xc123:0,0xff70:1,
        0xc3c1:0,0xffed:0,0xfff5:0,0xfff9:0,0xffe7:0,0xdbaf:bank,0xffe8:bank}
    for at,v in values.items():g.write(at,v)
    g.mem[0xc030:0xc0d0]=bytes(160);g.setpair(0,0);g.setpair(1,table)
    g.call(0x7995 if shadow else 0x3c77 if single else 0x3bc0,bank)
    oam=[list(g.mem[0xc030+i:0xc034+i]) for i in range(0,g.read(0xc3c0),4)]
    origin=(84,90) if shadow else (80,80);colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])));ink={}
    for sy,sx,tile,flags in reversed(oam):
        raw=[*pixels(g.vram[(flags>>3)&1][tile*16:tile*16+16]),*pixels(g.vram[(flags>>3)&1][tile*16+16:tile*16+32])]
        for y in range(16):
            for x in range(8):
                c=raw[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                if c:ink[sx-origin[0]+x,sy-origin[1]+y]=colors[(flags&7)*4+c]
    assert oam and ink and all(0<=x<16 and 0<=y<16 for x,y in ink),(bank,table,variant,oam)
    return dict(bank=bank,table=table,variant=variant,oam=oam,ink=[[x,y,c] for (x,y),c in sorted(ink.items())],origin=list(origin))

def repack(raw,a,patches):
    colors=list(map(dac,rgb555(a['palettes'][:64])))
    bg=[[colors[(attr&7)*4+c] for c in t] for attr,t in zip(a['attrs'],a['tiles'])]
    art=[object_tiles(a['g'],cell,obj,colors) for cell,obj in patches];groups=[];slots=(0,1,2,3,10,11)
    for t in sorted(bg+[t for p in art for t in p],key=lambda t:-len(set(t))):
        ink=set(t)
        if any(ink<=g for g in groups):continue
        fits=[g for g in groups if len(g|ink)<=len(slots)]
        if fits:min(fits,key=lambda g:len(g|ink)).update(ink)
        else:groups.append(ink)
    assert len(groups)<=7,groups
    pal=bytearray(raw[11960:12088])
    for p,g in enumerate(groups):
        for ink,c in zip(slots,sorted(g)+[0]*8):pal[p*16+ink]=c
    # Spare common inks preserve hero, powder, ordinary effects and drops.
    for p in range(8):
        for ink,c in ((4,31),(5,0),(6,104),(7,175),(8,156),(9,74)):pal[p*16+ink]=c
    def tile(v):
        group=next(i for i,g in enumerate(groups) if set(v)<=g)
        return bytes([group])+pack4([next(ink for ink in slots if pal[group*16+ink]==c) for c in v])
    for i,v in enumerate(bg):
        t=tile(v);raw[i*32:(i+1)*32]=t[1:];raw[11520+i]=t[0]|(a['attrs'][i]&128)
    raw[11960:12088]=pal
    payload=b''.join(tile(t) for p in art for t in p);raw[LOCK_PATCH:LOCK_PATCH+len(payload)]=payload
    return len(groups)

def main():
    OUT.mkdir(exist_ok=True);torch,_=source(0x31);inherited=bytes(torch['g'].mem[0xc193:0xc197]);a,record=source(0x32,inherited)
    assert inherited==bytes([144,145,156,147]) and any(a['g'].vram[0][0x4a*16:0x50*16])
    event=assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x32];assert event==0x81
    records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)]
    raw=records[18];patches=((74,0x2f),(75,0x30),(74,0x8c),(75,0x08));groups=repack(raw,a,patches)
    placed=entities()[1,0x32];assert [e['id'] for e in placed]==[30,26]
    raw[18552:18559]=bytes([2,64,48,30,80,48,26])
    poses=[];frames=[];mapping={0:5,104:6,175:7,31:4,156:8,74:9}
    for bank,table in ((6,0x4aa8),(0x15,0x4e7d)):
        for variant in range(3):poses.append(pose(a['g'],bank,table,variant))
    poses.append(pose(a['g'],3,0x5c78,0,True))
    poses.append(pose(a['g'],0x15,0,0,shadow=True))
    for p in poses:
        frame=[0]*256
        for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
        frames.append(pack4(frame))
    atlas,_,_=encode(frames,ATLAS);assert ATLAS+len(atlas)<=LOCK_PATCH
    raw[ATLAS:ATLAS+len(atlas)]=atlas
    # Prepare both sides of the first Small Key door; retain existing torch art.
    door_reports=[]
    for index,room,objects in ((17,0x31,((30,0x31),(40,0x32),(30,0x09),(40,0x0a))),
                              (16,0x30,((39,0x33),(49,0x34),(39,0x0b),(49,0x0c)))):
        src,rec=source(room);data=records[index]
        # Torch room needs its established four-stage colors, so its additional
        # door art is staged separately pending integration with that palette.
        colors=list(map(dac,rgb555(src['palettes'][:64])))
        report=dict(index=index,room=room,objects=[list(q) for q in objects],rgb_patches=[object_tiles(src['g'],cell,obj,colors) for cell,obj in objects])
        door_reports.append(report)
    for i,data in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(data)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    manifest=dict(status='staged Stalfos and first-key source art; native integration pending',room=0x32,index=18,event=event,
        inherited_from=0x31,inherited_sprite_rows=list(inherited),entities=placed,atlas_base=ATLAS,atlas_bytes=len(atlas),background_groups=groups,
        source_poses=poses,door_pairs=door_reports,lock_patch=LOCK_PATCH,source_key_spawn=dict(x=32,y=44,z=112),record_bytes=len(raw))
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle'
        (live/'12.bin').write_bytes(records[18])
        (live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write('#define BOTTLE_STALFOS_ROOM 18\n#define BOTTLE_LOCK_PATCH 16000U\n')
        m=json.loads((live/'manifest.json').read_text());m['stalfos']=manifest
        (live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged six original Stalfos poses, Small Key, shadow, room event and two-way lock artwork')
if __name__=='__main__':main()
