"""Prepare Bottle Grotto's original torch gate and Spark art for native play.

This staging export is intentionally separate from the deployed bundle until
its dungeon program and progression checks are integrated.
"""
import json
from pathlib import Path
from compile_rooms import load
from room_assets import rgb555,pixels
from export_ladx import dac,pack4
from export_hideout import object_tiles
from ladx_rooms import assembly_bytes,section
from pack_sprites import encode
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/bottle'
MAP=1;ROOM=17;RAW_ROOM=0x31;META=12128;PATCH=12408;ATLAS=13568;PALETTES=13900
LOCK=16000;LOCK_PATCHES=((30,0x31),(40,0x32),(30,0x09),(40,0x0a))
PATCHES=((34,0xab),(35,0xab),(34,0xac),(35,0xac),(39,0x3b),(49,0x3c),(39,0x0b),(49,0x0c))

def spark_pose(g,pose):
    for at,v in {0xffec:80,0xffee:80,0xffef:80,0xfff1:pose,0xffea:5,0xc340:2,0xc470:0,0xc310:0,0xc155:0,0xc3c0:0,0xc124:0,0xc125:0,0xc123:0,0xff70:1,0xc3c1:0,0xffed:0,0xfff5:0,0xfff9:0}.items():g.write(at,v)
    g.mem[0xc030:0xc0d0]=bytes(160);g.setpair(0,0)
    g.write(0xdbaf,6);g.write(0xffe8,6);g.setpair(1,0x6615);g.call(0x3bc0,6)
    oam=[list(g.mem[0xc030+i:0xc034+i]) for i in range(0,g.read(0xc3c0),4)]
    colors=list(map(dac,rgb555(bytes(g.mem[0xdc50:0xdc90]))));ink={}
    for sy,sx,tile,flags in reversed(oam):
        v=[*pixels(g.vram[(flags>>3)&1][tile*16:tile*16+16]),*pixels(g.vram[(flags>>3)&1][tile*16+16:tile*16+32])]
        for y in range(16):
            for x in range(8):
                c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                if c:ink[sx-80+x,sy-80+y]=colors[(flags&7)*4+c]
    assert oam and ink and all(0<=x<16 and 0<=y<16 for x,y in ink),(pose,oam)
    return oam,ink

def main():
    OUT.mkdir(exist_ok=True);world=json.loads((ROOT/'default/world/manifest.json').read_text())
    rec=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==RAW_ROOM)]
    assert [0x39,0xf3] in rec['commands'],'Original right shutter missing'
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),rec,1,RAW_ROOM,MAP,0,equipped=True);assert not a['missing']
    event=assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[RAW_ROOM];assert event==0x25
    assert [i for i,obj in enumerate(a['physical']) if obj==0xab]==[34,35]
    stages=[]
    for darkness in (8,4,0,2):
        a['g'].write(0xc3cc,darkness);a['g'].write(0xc3cd,darkness)
        a['g'].call(0x53cf if darkness else 0x5366,0x21)
        stages.append(list(map(dac,rgb555(a['g'].mem[0xdc10:0xdc50]))))
    signatures=[tuple(stage[i] for stage in stages) for i in range(32)]
    bg=[[signatures[(attr&7)*4+c] for c in tile] for attr,tile in zip(a['attrs'],a['tiles'])]
    def object_signatures(cell,obj):
        object_tiles(a['g'],cell,obj,stages[2]);g=a['g'];dest=cell//10*64+cell%10*2;result=[]
        from room_assets import orient
        for off in (0,1,32,33):
            t=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off];at=0x1000+(t if t<128 else t-256)*16
            result.append([signatures[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][at:at+16]),attr)])
        return result
    patches=[object_signatures(cell,obj) for cell,obj in PATCHES]
    locks=[object_signatures(cell,obj) for cell,obj in LOCK_PATCHES]
    groups=[]
    for tile in sorted(bg+[t for patch in patches+locks for t in patch],key=lambda t:-len(set(t))):
        ink=set(tile)
        if any(ink<=g for g in groups):continue
        fits=[g for g in groups if len(g|ink)<=8]
        if fits:min(fits,key=lambda g:len(g|ink)).update(ink)
        else:groups.append(ink)
    assert len(groups)<=7,groups
    records=[bytearray((ROOT/f'default/dungeons/D01-{i:02X}.bin').read_bytes()) for i in range(32)]
    raw=records[ROOM];slots=(0,1,2,3,8,9,10,11);palettes=[]
    for level in range(4):
        pal=bytearray(raw[11960:12088])
        for p,g in enumerate(groups):
            for ink,c in zip(slots,sorted(g)+[(0,0,0,0)]*8):pal[p*16+ink]=c[level]
        for p in range(8):
            for ink,c in ((5,0),(6,104),(7,175),(12,111),(13,6)):pal[p*16+ink]=c
        palettes.append(pal)
    maps=[{c:ink for ink,c in zip(slots,sorted(g))} for g in groups]
    def tile(v):
        group=next(i for i,g in enumerate(groups) if set(v)<=g)
        return bytes([group])+pack4([maps[group][c] for c in v])
    for i,v in enumerate(bg):
        t=tile(v);raw[i*32:(i+1)*32]=t[1:];raw[11520+i]=t[0]|(a['attrs'][i]&128)
    raw[11960:12088]=palettes[0]
    raw[META:META+8]=bytes([0x42,0x54,2,34,35,event,8,0])
    art=b''.join(tile(t) for patch in patches for t in patch);assert PATCH+len(art)<=ATLAS
    raw[PATCH:PATCH+len(art)]=art
    lock_art=b''.join(tile(t) for patch in locks for t in patch)
    raw[LOCK:LOCK+len(lock_art)]=lock_art
    frames=[];poses=[];mapping={0:5,104:6,175:7,111:12,6:13}
    for pose in range(2):
        oam,ink=spark_pose(a['g'],pose);frame=[0]*256
        for (x,y),c in ink.items():frame[y*16+x]=mapping[c]
        frames.append(pack4(frame));poses.append(dict(pose=pose,oam=oam,ink=[[x,y,c] for (x,y),c in sorted(ink.items())]))
    a['g'].write(0xc200,40);a['g'].write(0xc210,32);a['g'].setpair(0,0);a['g'].call(0x4ece,3)
    spark_initial=[a['g'].read(0xc200)-8,a['g'].read(0xc210)-16]
    assert spark_initial==[32,13]
    atlas,_,_=encode(frames,ATLAS);assert ATLAS+len(atlas)<=18552
    raw[ATLAS:ATLAS+len(atlas)]=atlas
    raw[PALETTES:PALETTES+512]=b''.join(palettes)
    for i,data in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(data)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    (OUT/'assets.h').write_text(f'#define BOTTLE_MAP {MAP}\n#define BOTTLE_ROOMS 32\n#define BOTTLE_ENTRY 22\n#define BOTTLE_TORCH_ROOM {ROOM}\n#define BOTTLE_TORCH_META {META}U\n#define BOTTLE_PATCH {PATCH}U\n#define BOTTLE_SPARK_ATLAS {ATLAS}U\n#define BOTTLE_PALETTES {PALETTES}U\n')
    manifest=dict(status='source data prepared; native dungeon integration pending',map=MAP,entry=22,torch_room=ROOM,source_room=RAW_ROOM,event=event,torch_cells=[34,35],shutter_direction=3,shutter_cells=[39,49],patch_base=PATCH,patches=[dict(cell=c,object=o) for c,o in PATCHES],lock_patch_base=LOCK,lock_patches=[dict(cell=c,object=o) for c,o in LOCK_PATCHES],lighting_palette_base=PALETTES,source_palette_stages=stages,lighting_darkness_levels=[8,4,0,2],torch_slow_timer=128,torch_timer_period=4,spark_initial_position=spark_initial,spark_atlas=ATLAS,spark_atlas_bytes=len(atlas),spark_source_poses=poses,record_bytes=len(raw),records=32)
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('Prepared 32 Bottle Grotto records, original two-torch shutter and two Spark OAM poses')
if __name__=='__main__':main()
