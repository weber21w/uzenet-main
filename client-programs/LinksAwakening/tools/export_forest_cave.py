"""Prepare the original three-room Mysterious Forest passage for native travel.

Cave map 0A uses MapLayout10, not a numeric room-ID grid. The source layout
links AB east to AC and AC south to BD, with outdoor exits at 50 and 62.
"""
import json,re
from pathlib import Path
from compile_rooms import load,entities
from export_ladx import dac,pack4
from room_assets import rgb555
from export_hideout import object_tiles
from ladx_rooms import assembly_bytes,section
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/forest'
ROOMS=(0xab,0xac,0xbd);MAP=11;INDEX=0x5e00;PUSH=12288

def main():
    OUT.mkdir(exist_ok=True);world=json.loads((ROOT/'default/world/manifest.json').read_text());rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    flags=assembly_bytes(section('data/objects/physics.asm','Indoors2ObjectPhysicFlags'));placed=entities()
    layout=(ROOT/'disassembly/src/data/maps/layouts.asm').read_text().split('MapLayout10::',1)[1].split('\nMapLayout',1)[0]
    grid=[]
    for line in layout.splitlines():
        line=line.split(';')[0]
        if 'db ' in line:grid.extend(int(v.strip().replace('$','0x'),0) for v in line.split('db',1)[1].split(','))
    assert len(grid)==64
    records=[];reports=[]
    for index,room in enumerate(ROOMS):
        rec=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_b' and s['index']==room)]
        a=load(rom,rec,2,room,10,0,equipped=True);assert not a['missing'],a['missing']
        colors=list(map(dac,rgb555(a['palettes'][:64])))
        cells=[[colors[(attr&7)*4+c] for c in tile] for attr,tile in zip(a['attrs'],a['tiles'])]
        floor=object_tiles(a['g'],0,0x0d,colors);block=object_tiles(a['g'],0,0xa7,colors)
        groups=[]
        for tile in sorted(cells+floor+block,key=lambda v:-len(set(v))):
            ink=set(tile)
            if any(ink<=g for g in groups):continue
            candidates=[g for g in groups if len(g|ink)<=8]
            if candidates:min(candidates,key=lambda g:len(g|ink)).update(ink)
            else:groups.append(ink)
        assert len(groups)<=7,(room,groups)
        raw=bytearray((ROOT/'default/combat/I07.DAT').read_bytes());pal=bytearray(raw[11960:12088]);slots=(0,1,2,3,8,9,10,11)
        for p,g in enumerate(groups):
            for ink,c in zip(slots,sorted(g)+[0]*8):pal[p*16+ink]=c
        # Common hero and native dungeon enemies retain their reserved inks.
        obj=list(map(dac,rgb555(a['palettes'][64:128])))
        for p in range(8):
            for ink,c in ((4,191),(5,0),(6,104),(7,175),(12,obj[5]),(13,obj[6]),(14,obj[2]),(15,obj[7])):pal[p*16+ink]=c
        def tile(v):
            group=next(i for i,g in enumerate(groups) if set(v)<=g)
            return bytes([group])+pack4([next(ink for ink in slots if pal[group*16+ink]==c) for c in v])
        for i,v in enumerate(cells):
            t=tile(v);raw[i*32:(i+1)*32]=t[1:];raw[11520+i]=t[0]|(a['attrs'][i]&128)
        raw[11960:12088]=pal;raw[11880:11960]=bytes(flags[v] for v in a['physical'])
        pos=grid.index(room);neighbors=[]
        for d,step in enumerate((8,-8,-1,1)):
            q=pos+step;neighbor=grid[q] if 0<=q<64 and (d<2 or q//8==pos//8) else 0
            neighbors.append(ROOMS.index(neighbor) if neighbor in ROOMS else 255)
        warps=[]
        for category,mid,target,x,y in rec['warps']:
            assert category&3==0
            warps.extend((72,112,2,255,target,x-8,y-16,0))
        raw[12088:12408]=bytes(320)
        raw[12088:12096+len(warps)]=bytes([68,71,0,len(warps)//8,*neighbors,*warps])
        native=[e for e in placed[2,room] if e['id'] in (25,155)]
        raw[18552:18565]=bytes(13);raw[18552:18553+len(native)*3]=bytes([len(native),*(v for e in native for v in (e['x']*16,e['y']*16,e['id']))])
        cut=bytearray(10);push=bytearray(10)
        for i,objid in enumerate(a['physical']):
            if objid==0xdd:cut[i//8]|=1<<(i&7)
            if objid==0xa7:push[i//8]|=1<<(i&7)
        raw[18565:18575]=cut;raw[PUSH:PUSH+10]=push
        raw[18575:18707]=b''.join(tile(v) for v in floor)
        raw[21527:21659]=b''.join(tile(v) for v in block)
        raw[12407]=a['music']
        (OUT/f'{room:02X}.bin').write_bytes(raw);records.append(raw)
        reports.append(dict(index=index,room=room,source=rec['label'],neighbors=neighbors,warps=[warps[i:i+8] for i in range(0,len(warps),8)],
                            original_objects=list(a['physical']),native_entities=native,unsupported_entities=[e for e in placed[2,room] if e not in native]))
    (OUT/'FOREST.DAT').write_bytes(b''.join(records))
    (ROOT/'default/combat/FOREST.DAT').write_bytes(b''.join(records))
    (OUT/'manifest.json').write_text(json.dumps(dict(native_map=MAP,index_base=INDEX,push_mask=PUSH,record_bytes=len(records[0]),rooms=reports,
        status='source records prepared; native travel and puzzle integration pending'),indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define FOREST_MAP {MAP}\n#define FOREST_ROOMS {len(ROOMS)}\n#define FOREST_INDEX {INDEX}U\n#define FOREST_PUSH {PUSH}U\n')
    print('Prepared forest passage AB <-> AC <-> BD:',len(records),'original rooms')
if __name__=='__main__':main()
