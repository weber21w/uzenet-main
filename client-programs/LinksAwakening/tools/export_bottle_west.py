"""Stage west Bottle room art/entities while the deployed ROM stays frozen."""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_hideout import object_tiles
from export_ladx import dac,pack4
from room_assets import orient,pixels,rgb555
from compile_rooms import entities
from ladx_rooms import assembly_bytes,section
from pack_sprites import encode
OUT=ROOT/'default/bottle-west';ROOM=16;RAW_ROOM=0x30
PATCH=12408;ATLAS=13568;PALETTES=14500;LOCK=16000
PATCHES=((53,0xab),(56,0xab),(53,0xac),(56,0xac),(4,0x35),(5,0x36),(4,0x43),(5,0x44))
LOCKS=((39,0x33),(49,0x34),(39,0x0b),(49,0x0c))
def main():
    OUT.mkdir(exist_ok=True);torch=source(0x31)[0];rows=bytes(torch['g'].mem[0xc193:0xc197]);a,record=source(RAW_ROOM,rows);g=a['g']
    assert rows==bytes([144,145,156,147]);assert [4,0xf0] in record['commands'] and [0x39,0xef] in record['commands']
    event=assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[RAW_ROOM];assert event==0x21
    placed=entities()[1,RAW_ROOM];assert [e['id'] for e in placed]==[39,39,39,39,25,25]
    levels=[]
    for darkness in (8,4,0,2):
        g.write(0xc3cc,darkness);g.write(0xc3cd,darkness);g.call(0x53cf if darkness else 0x5366,0x21)
        levels.append(list(map(dac,rgb555(g.mem[0xdc10:0xdc50]))))
    signatures=[tuple(p[i] for p in levels) for i in range(32)]
    background=[[signatures[(attr&7)*4+c] for c in tile] for attr,tile in zip(a['attrs'],a['tiles'])]
    def art(cell,obj):
        object_tiles(g,cell,obj,levels[2]);dest=cell//10*64+cell%10*2;result=[]
        for off in (0,1,32,33):
            tile=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off];at=0x1000+(tile if tile<128 else tile-256)*16
            result.append([signatures[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][at:at+16]),attr)])
        return result
    patches=[art(c,o) for c,o in PATCHES];locks=[art(c,o) for c,o in LOCKS];groups=[]
    for tile in sorted(background+[t for p in patches+locks for t in p],key=lambda t:-len(set(t))):
        colors=set(tile)
        if any(colors<=group for group in groups):continue
        fits=[group for group in groups if len(group|colors)<=8]
        if fits:min(fits,key=lambda group:len(group|colors)).update(colors)
        else:groups.append(colors)
    assert len(groups)<=7
    records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)]
    input_hashes=[hashlib.sha256(r).hexdigest() for r in records];raw=records[ROOM];slots=(0,1,2,3,8,9,10,11);palettes=[]
    for level in range(4):
        pal=bytearray(raw[11960:12088])
        for p,group in enumerate(groups):
            for ink,color in zip(slots,sorted(group)+[(0,0,0,0)]*8):pal[p*16+ink]=color[level]
        for p in range(8):
            for ink,color in ((5,0),(6,104),(7,175),(12,0),(13,7),(14,225),(15,175)):pal[p*16+ink]=color
        palettes.append(pal)
    maps=[{color:ink for ink,color in zip(slots,sorted(group))} for group in groups]
    def tile(data):
        p=next(i for i,group in enumerate(groups) if set(data)<=group)
        return bytes([p])+pack4([maps[p][color] for color in data])
    for i,data in enumerate(background):
        t=tile(data);raw[i*32:i*32+32]=t[1:];raw[11520+i]=t[0]|(a['attrs'][i]&128)
    raw[11960:12088]=palettes[0];raw[PALETTES:PALETTES+512]=b''.join(palettes)
    raw[12128:12136]=bytes([0x42,0x57,2,53,56,event,8,0])
    art_bytes=b''.join(tile(t) for patch in patches for t in patch);assert PATCH+len(art_bytes)<=ATLAS
    raw[PATCH:PATCH+len(art_bytes)]=art_bytes
    art_bytes=b''.join(tile(t) for patch in locks for t in patch);raw[LOCK:LOCK+len(art_bytes)]=art_bytes
    poses=[pose(g,6,0x74fa,0),pose(g,6,0x6708,0),pose(g,6,0x6708,1)];frames=[];mapping={0:12,7:13,175:15}
    for p in poses:
        frame=[0]*256
        for x,y,color in p['ink']:frame[y*16+x]=mapping[color]
        frames.append(pack4(frame))
    atlas,_,_=encode(frames,ATLAS);assert ATLAS+len(atlas)<=PALETTES
    raw[ATLAS:ATLAS+len(atlas)]=atlas
    placement=bytes([6]+[v for e in placed for v in (e['x']*16,e['y']*16,e['id'])]);raw[18552:18552+len(placement)]=placement
    for i,data in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(data)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    report=dict(status='staged west room; native integration pending',index=ROOM,room=RAW_ROOM,event=event,input_record_sha256=input_hashes,
        inherited_sprite_rows=list(rows),entities=placed,patch_base=PATCH,patches=[dict(cell=c,object=o) for c,o in PATCHES],
        lock_base=LOCK,locks=[dict(cell=c,object=o) for c,o in LOCKS],atlas_base=ATLAS,atlas_bytes=len(atlas),source_poses=poses,
        source_palette_stages=levels,palette_base=PALETTES,darkness_levels=[8,4,0,2],background_groups=len(groups),record_bytes=len(raw))
    (OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define BOTTLE_WEST_ROOM {ROOM}\n#define BOTTLE_WEST_PALETTES {PALETTES}U\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle';(live/'10.bin').write_bytes(records[ROOM]);(live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['west']=report;(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged four Spike Traps, two Keese, two torches, top shutter and paired right lock; live bundle unchanged')
if __name__=='__main__':main()
