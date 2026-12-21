"""Inventory every overworld placement and export source-authored readables."""
import collections,json,re,textwrap
from pathlib import Path
from export_ladx import ROOT,SRC
from room_pack import read_pack
OUT=ROOT/'default/combat';READABLE=12392;EXTRA_ENTITIES=12128;FLOWER=12408;GIANT=14800
SHELL_ROOMS=(0xa3,0xa6,0x8b,0xe9,0xf8)
SHELL_ID=12402;POWDER=16912

def giant_patches(raw,pack,loaded):
    if not any(t==124 for x,y,t in loaded):return
    from ladx_rooms import assembly_bytes
    body=(SRC/'code/entities/06_giant_goponga_flower.asm').read_text().split('Data_006_6316::',1)[1].split('func_006_6376::',1)[0]
    table=assembly_bytes(body);assert len(table)==96
    obj=pack['parts']['sprites_4bpp']
    assert GIANT+4*528<18552
    for x,y,t in loaded:
        if t!=124:continue
        assert sum(e[2]==124 for e in loaded)==1 and x>=8 and y>=8
        for pose in range(4):
            ink=[0]*1024
            if pose<3:
                for j in range(8):
                    dy,dx,tile,flags=table[pose*32+j*4:pose*32+j*4+4]
                    dx=dx-256 if dx&128 else dx;dy=dy-256 if dy&128 else dy
                    v=[c for b in obj[tile*32:(tile+2)*32] for c in (b>>4,b&15)];assert any(v)
                    for py in range(16):
                        for px in range(8):
                            at=(dy+8+py)*32+dx+8+px
                            c=v[(15-py if flags&64 else py)*8+(7-px if flags&32 else px)]
                            if c and not ink[at]:ink[at]=c # Earlier OAM entries win overlaps.
            patch=bytearray()
            for q in range(16):
                cell=(y//8-1+q//4)*20+x//8-1+q%4;attr=raw[11520+cell]
                pixels=[c for b in raw[cell*32:(cell+1)*32] for c in (b>>4,b&15)]
                for py in range(8):
                    for px in range(8):
                        k=py*8+px;c=ink[(q//4*8+py)*32+q%4*8+px]
                        if c and not(attr&128 and (pixels[k]&12)==8):pixels[k]=(0,12,13,15)[c]
                patch.append(attr);patch.extend(pixels[k]*16+pixels[k+1] for k in range(0,64,2))
            assert len(patch)==528;raw[GIANT+pose*528:GIANT+(pose+1)*528]=patch

def flower_patches(raw,pack,loaded,room):
    """Two immutable composed poses plus clean ground, in idle scene art slots."""
    parts=pack['parts'];obj=parts['sprites_4bpp']
    if room==0x22:
        # This initial snapshot retains its flower art from a neighboring
        # swamp sheet. Preserve this room's BG/palette, using authored art.
        obj=read_pack((ROOT/'default/rooms/packs/0_24_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    assert FLOWER+6*396<18552
    for i,(x,y,t) in enumerate(loaded):
        if t!=126:continue
        assert not (x&15 or y&15)
        assert parts['physical'][y//16*10+x//16] not in (0x0a,0x5c)
        for pose,tile in enumerate((0x50,0x52,None)):
            ink=None if tile is None else [c for b in obj[tile*32:(tile+2)*32] for c in (b>>4,b&15)]
            assert ink is None or any(ink),'Missing flower sheet'
            patch=bytearray()
            for q in range(4):
                cell=(y//8+(q>>1))*20+x//8+(q&1);attr=raw[11520+cell]
                pixels=[c for b in raw[cell*32:(cell+1)*32] for c in (b>>4,b&15)]
                if ink is not None:
                    for py in range(8):
                        for px in range(8):
                            sx=(q&1)*8+px;sy=(q>>1)*8+py;k=py*8+px
                            c=ink[sy*8+(sx if sx<8 else 15-sx)]
                            if c and not(attr&128 and (pixels[k]&12)==8):pixels[k]=(0,12,13,15)[c]
                patch.append(attr);patch.extend(pixels[k]*16+pixels[k+1] for k in range(0,64,2))
            assert len(patch)==132
            at=FLOWER+i*396+pose*132;raw[at:at+132]=patch

def main():
    source=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
    rooms=sorted([r for r in source if not r['group']],key=lambda r:r['room'])
    table=re.findall(r'db_dialog_low Dialog([0-9A-F]{3})',(SRC/'data/objects/signpost_dialogs.asm').read_text());assert len(table)==256
    text=''.join((SRC/f'text/dialog_{i}.asm').read_text() for i in (1,2,3,4))
    mapping=[]
    for line in (SRC/'data/codepoint_to_tile.asm').read_text().splitlines():
        if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
    archive=bytearray();readables=[];entities=collections.defaultdict(list);terrain=collections.Counter();hazards=[]
    hurt=bytearray([255]*512)
    for r in rooms:
        room=r['room'];p=read_pack((ROOT/f'default/rooms/packs/{r["name"]}.RPK').read_bytes())
        terrain.update(p['parts']['physical'])
        cells=[i for i,o in enumerate(p['parts']['physical']) if o==0x69]
        if cells:
            hurt[room*2:room*2+2]=len(hurt).to_bytes(2,'little');hurt.extend(cells+[255])
            hazards.extend(dict(room=room,cell=i) for i in cells)
        raw=bytearray((OUT/f'R{room:02X}.DAT').read_bytes());bits=bytearray(10)
        for cell in cells:raw[11880+cell]=0x52 # Native spike marker: solid on ground, clear in flight.
        raw[SHELL_ID]=SHELL_ROOMS.index(room) if room in SHELL_ROOMS else 255
        powder=bytearray(10)
        for i,o in enumerate(p['parts']['physical']):
            if o==0x5c:powder[i//8]|=1<<(i&7)
        raw[POWDER:POWDER+10]=powder
        label='18E' if 0x5e in p['parts']['physical'] else table[room]
        # Maze signs report direction through a separate entity script. Do not
        # pretend that generic text implements the Frog-song puzzle sequence.
        for i,o in enumerate(p['parts']['physical']):
            if o in (0x6f,0xd4,0x5e) and label!='1AF':
                bits[i//8]|=1<<(i&7);readables.append(dict(room=room,cell=i,object=o,dialogue=label))
        record=bytearray(128)
        if any(bits):
            block=text.split('Dialog'+label+'::',1)[1].split('\nDialog',1)[0]
            ts=re.findall(r'dialog_text (.*)',block);assert ts,(room,label)
            message=''.join(re.findall(r'"([^"]*)"',ts[0]));lines=textwrap.wrap(message,16)
            pages=[lines[i].ljust(16)+(lines[i+1] if i+1<len(lines) else '').ljust(16) for i in range(0,len(lines),2)]
            data=bytes([len(pages)])+bytes(mapping[ord(c)] for page in pages for c in page)
            assert len(data)<=128,(label,len(data));record[:len(data)]=data
        archive.extend(record);raw[READABLE:READABLE+10]=bits
        n=raw[18552];loaded=[tuple(raw[(18553+i*3 if i<4 else EXTRA_ENTITIES+(i-4)*3):][:3]) for i in range(n)]
        supported={t for x,y,t in loaded}|{13,14,18,45,58,122,124,126,185,204}
        if room in SHELL_ROOMS:supported.add(61)
        loaded=[(e['x']*16,e['y']*16,e['id']) for e in r['placed_entities'] if e['id'] in supported and e['x']<10 and e['y']<8 and not (room==0x58 and e['id']==122)]
        assert len(loaded)<=6,(room,loaded)
        if room in SHELL_ROOMS[1:]:
            assert all(t==61 for x,y,t in loaded),'Shared shell palette needs review with new enemies'
            shell=next(e for e in r['placed_entities'] if e['id']==61)
            assert p['parts']['physical'][shell['y']*10+shell['x']]==0x5c
            pal=p['parts']['palettes_dac'][48:52]
            for bg in range(8):
                assert raw[11960+bg*16+5]==pal[3]
                raw[11960+bg*16+13]=pal[1];raw[11960+bg*16+14]=pal[2]
        if any(t in (18,58,124,126) for x,y,t in loaded):
            # These rooms have no other enabled enemy palette users. Preserve
            # their authored OBJ palette 2 in the compositor's enemy slots.
            pal=p['parts']['palettes_dac'][40:44]
            for bg in range(8):
                for dst,src in ((12,1),(13,2),(15,3)):raw[11960+bg*16+dst]=pal[src]
        if any(t==204 for x,y,t in loaded):
            # Fish palette 0 shares black/white with flower palette 2; its
            # third ink occupies the flowers' unused native slot 14.
            pal=p['parts']['palettes_dac'][32:36]
            if any(t in (124,126) for x,y,t in loaded):
                assert pal[1]==raw[11960+12] and pal[3]==raw[11960+15]
            for bg in range(8):
                for dst,src in ((12,1),(14,2),(15,3)):raw[11960+bg*16+dst]=pal[src]
        if any(t==9 for x,y,t in loaded):
            # Slot 4 is transparent in Link art and unused by these rooms'
            # other actors. Keep the rock's red ink separate from Link green.
            assert not any(t in (27,28) for x,y,t in loaded)
            pal=p['parts']['palettes_dac'][36:40]
            for bg in range(8):
                assert raw[11960+bg*16+5]==pal[1] and raw[11960+bg*16+7]==pal[3]
                raw[11960+bg*16+4]=pal[2]
        flower_patches(raw,p,loaded,room)
        giant_patches(raw,p,loaded)
        # Four original slots stay in place. Two spill slots use the six bytes
        # after the largest outdoor warp table and before the death artwork.
        assert raw[12088:12090]!=b'DG' or raw[12091]<=4
        raw[18552:18565]=bytes([len(loaded)])+bytes(v for e in loaded[:4] for v in e)+bytes(max(0,4-len(loaded))*3)
        raw[EXTRA_ENTITIES:EXTRA_ENTITIES+6]=bytes(v for e in loaded[4:] for v in e)+bytes(6-len(loaded[4:])*3)
        (OUT/f'R{room:02X}.DAT').write_bytes(raw)
        for e in r['placed_entities']:
            native=(e['x']*16,e['y']*16,e['id']) in loaded
            scripted=(e['id']==0x31 and room==0xf2) or (e['id']==0x41 and room==0x80)
            entities[(e['id'],e['type'])].append(dict(room=room,x=e['x'],y=e['y'],status='native' if native else 'scripted' if scripted else 'missing'))
    types=[dict(id=i,name=name,count=len(es),native=sum(e['status']=='native' for e in es),scripted=sum(e['status']=='scripted' for e in es),missing=sum(e['status']=='missing' for e in es),placements=es) for (i,name),es in sorted(entities.items())]
    names={int(v,16):n for n,v in re.findall(r'DEF\s+(OBJECT_\w+)\s+EQU\s+\$([0-9A-F]+)',(SRC/'constants/gfx.asm').read_text().split('; Overworld macros')[0])}
    terrain_report=[dict(id=i,name=names.get(i,f'OBJECT_{i:02X}'),count=n,rendered=True,interaction='cut' if i in (0x0a,0x5c) else 'hurt' if i==0x69 else 'read_or_maze_script' if i in (0x5e,0x6f,0xd4) else 'collision_or_authored_script') for i,n in sorted(terrain.items())]
    report=dict(complete=False,rooms=256,entity_types=len(types),entity_placements=sum(t['count'] for t in types),native_placements=sum(t['native'] for t in types),scripted_placements=sum(t['scripted'] for t in types),missing_placements=sum(t['missing'] for t in types),types=types,terrain=terrain_report,readables=readables,hazards=hazards,limitations=['Native actors use native approximations of the original behavior.','NPC quests, unlisted enemy handlers and item progression remain incomplete.','Maze signs retain their original art but require their puzzle script.','Collision/rendering alone does not implement item-gated terrain interactions.'])
    (OUT/'SIGNS.DAT').write_bytes(archive)
    assert len(hurt)<=768,'Hazard index overlaps dialogue storage'
    (OUT/'TERRAIN.DAT').write_bytes(hurt)
    (OUT/'objects.h').write_text(f'#define ROOM_READABLE {READABLE}U\n#define ROOM_SHELL {SHELL_ID}U\n#define ROOM_ENTITIES_EXTRA {EXTRA_ENTITIES}U\n#define ROOM_FLOWER {FLOWER}U\n#define ROOM_GIANT {GIANT}U\n#define ROOM_POWDER {POWDER}U\n#define ROOM_TEXT 0x9100U\n#define TERRAIN_BYTES {len(hurt)}U\n')
    (OUT/'objects.json').write_text(json.dumps(report,indent=2))
    print('Overworld:',report['entity_types'],'types;',report['native_placements'],'native,',report['scripted_placements'],'scripted,',report['missing_placements'],'missing placements;',len(readables),'readables')

if __name__=='__main__':main()
