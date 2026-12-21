"""Native Bow-Wow hideout records from the original room and OAM writers."""
import json,re,textwrap
from pathlib import Path
from compile_rooms import load,entities
from room_assets import pixels,rgb555,orient
from export_ladx import dac,pack4
from ladx_rooms import physics_table,assembly_bytes,section
from pack_sprites import encode
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/hideout'
ROOMS=(0xf0,0xe0,0xe1,0xe2);ATLAS=14000;POSES=13472;PATCH=12408;ENTITY=12200
EXPAND=((0,5,7,12),(0,5,7,15))
# Closed/open object pairs, from the original indoor shutter tile writer.
DOORS=(((1,0x35,0x43),(2,0x36,0x44)),
       ((71,0x37,0x8c),(72,0x38,0x08),(39,0x3b,0x0b),(49,0x3c,0x0c)),
       ((30,0x39,0x09),(40,0x3a,0x0a),(39,0x3b,0x0b),(49,0x3c,0x0c)),())


def object_tiles(g,cell,obj,colors):
    pos=cell//10*16+cell%10;dest=cell//10*64+cell%10*2
    g.write(0xd711+pos,obj);g.wram[2][0x711+pos]=obj
    g.setpair(2,0xd711+pos);g.setpair(1,0x9800+dest);g.call(0x3018)
    result=[]
    for off in (0,1,32,33):
        tile=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off]
        at=0x1000+(tile if tile<128 else tile-256)*16
        result.append([colors[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][at:at+16]),attr)])
    return result


def oam_pose(g,room,pose):
    for at,v in {0xffec:80,0xffee:80,0xffef:80,0xfff1:pose,0xffea:5,0xc3c0:0,0xc124:0,
                 0xc125:0,0xc123:0,0xff70:1,0xc340:3 if room==0xe1 else 2,0xc470:0,0xc310:0,0xc155:0,0xc3c1:0,0xffed:0,0xfff5:0,0xfff9:0,0xd227:1,0xd228:255}.items():g.write(at,v)
    g.mem[0xc030:0xc0d0]=bytes(160);g.setpair(0,0)
    g.write(0xdbaf,7 if room in (0xf0,0xe0) else 0x15 if room==0xe1 else 5)
    g.write(0xffe8,g.read(0xdbaf))
    if room==0xe0:g.write(0xdbaf,3);g.write(0xffe8,3)
    if room==0xf0:g.call(0x7ab5,7)
    elif room==0xe0:
        # Archer body: the shared Moblin pair table, including OAM flips.
        g.setpair(1,0x5917);g.call(0x3bc0,3)
    elif room==0xe1:
        g.write(0xd227,0 if 6<=pose<12 else 1)
        g.write(0xd228,pose&1 if pose%6<4 and pose<12 else 255)
        g.call(0x4ac9,0x15)
    else:
        g.setpair(1,0x401c);g.call(0x3bc0,5)
    oam=[list(g.mem[0xc030+i:0xc034+i]) for i in range(0,g.read(0xc3c0),4)]
    assert oam,(room,pose,'Empty source OAM')
    colors=list(map(dac,rgb555(bytes(g.mem[0xdc50:0xdc90]))))
    # Preserve OAM priority when source parts overlap.
    ink={}
    for sy,sx,tile,flags in reversed(oam):
        if not (0<sx<168 and 0<sy<160):continue # Disabled hardware OAM entry.
        v=[*pixels(g.vram[(flags>>3)&1][tile*16:tile*16+16]),*pixels(g.vram[(flags>>3)&1][tile*16+16:tile*16+32])]
        for y in range(16):
            for x in range(8):
                c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                if c:ink[sx-80+x,sy-80+y]=colors[(flags&7)*4+c]
    assert ink,(room,pose)
    return oam,ink


def compact_atlas(frames,base):
    original,_,_=encode(frames,base);result=bytearray(len(frames)*28);payload=bytearray();shared={}
    for i,f in enumerate(frames):
        r=original[i*150:(i+1)*150];colors=[0]+sorted({c for b in f for c in (b>>4,b&15)}-{0})
        palette=next((k for k,p in enumerate(EXPAND) if set(colors)<=set(p)),None)
        packed=palette is not None;palette=palette if packed else 0;colors=EXPAND[palette]
        def art(raw):
            if packed:
                v=[colors.index(c) for b in raw for c in (b>>4,b&15)]
                data=bytes(v[j]<<6|v[j+1]<<4|v[j+2]<<2|v[j+3] for j in range(0,256,4))
            else:data=raw
            key=(packed,data)
            if key not in shared:shared[key]=base+len(result)+len(payload);payload.extend(data)
            pointer=shared[key];assert pointer<32768
            return (pointer|(0 if packed else 32768)).to_bytes(2,'little')
        result[i*28:(i+1)*28]=r[:20]+bytes([palette,*colors[1:]])+art(r[20:148])+art(f)
    return result+payload


def main():
    OUT.mkdir(exist_ok=True);world=json.loads((ROOT/'default/world/manifest.json').read_text())
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes();placed=entities()
    size=int(re.search(r'OPENING_BYTES (\d+)',(ROOT/'default/combat/opening.h').read_text())[1])
    template=(ROOT/'default/combat/BEDROOM.DAT').read_bytes();flags=assembly_bytes(section('data/objects/physics.asm','Indoors2ObjectPhysicFlags'))
    reports=[];records=[]
    for index,room in enumerate(ROOMS):
        record=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_b' and s['index']==room)]
        a=load(rom,record,2,room,21,0,equipped=False);assert not a['missing'],(room,a['missing'])
        bg=list(map(dac,rgb555(a['palettes'][:64])))
        cells=[[bg[(a['attrs'][i]&7)*4+c] for c in tile] for i,tile in enumerate(a['tiles'])]
        patches=[object_tiles(a['g'],cell,obj,bg) for state in (1,2) for cell,*objects in DOORS[index] for obj in [objects[state-1]]]
        groups=[]
        for v in sorted(cells+[v for p in patches for v in p],key=lambda v:-len(set(v))):
            c=set(v)
            if any(c<=g for g in groups):continue
            candidates=[g for g in groups if len(g|c)<=8]
            if candidates:min(candidates,key=lambda g:len(c-g)).update(c)
            else:groups.append(c)
        assert len(groups)<=7,(room,groups)
        raw=bytearray(template);usable=(0,1,2,3,8,9,10,11);pal=bytearray(template[11960:12088])
        for k,g in enumerate(groups):
            for ink,c in zip(usable,sorted(g)+[0]*8):pal[k*16+ink]=c
        def tile(v):
            group=next(k for k,g in enumerate(groups) if set(v)<=g)
            return bytes([group])+pack4([next(i for i in usable if pal[group*16+i]==c) for c in v])
        for i,v in enumerate(cells):
            t=tile(v);raw[i*32:(i+1)*32]=t[1:];raw[11520+i]=t[0]
        physical=bytearray(flags[o] for o in a['physical']);raw[11880:11960]=physical
        raw[12088:12408]=bytes(320);neighbors=((255,1,255,255),(0,255,255,2),(255,255,1,3),(255,255,2,255))[index]
        warps=bytes([72,112,2,255,0x35,96,64,0]) if index==0 else b''
        raw[12088:12096+len(warps)]=bytes([68,71,0,int(bool(warps)),*neighbors])+warps
        es=placed[2,room];raw[ENTITY:ENTITY+1+len(es)*3]=bytes([len(es),*(v for e in es for v in (e['x']*16,e['y']*16,e['id']))])
        raw[12407]=0x3e # Original Moblin hideout music, not swordless overworld fallback.
        patch=b''.join(tile(v) for p in patches for v in p);raw[PATCH:PATCH+len(patch)]=patch
        # Each room owns its actor atlas; no extra runtime file or transfer.
        frames=[];poses=[];inks=set();source=[]
        for pose in range(14 if room==0xe1 else 7 if room==0xe2 else 8):
            oam,ink=oam_pose(a['g'],room,pose);inks.update(ink.values());source.append(dict(oam=oam,ink=[[x,y,c] for (x,y),c in ink.items()]))
        assert len(inks)<=5,(room,inks)
        inkmap={c:({0:5,104:6,175:7}[c]) for c in inks if c in (0,104,175)}
        inkmap.update(zip(sorted(inks-set(inkmap)),(12,13,15,4)))
        for pose,s in enumerate(source):
            ink={(x,y):inkmap[c] for x,y,c in s['ink']};parts=[]
            for y in range(min(y for x,y in ink)//8*8,max(y for x,y in ink)+1,16):
                for x in range(min(x for x,y in ink)//8*8,max(x for x,y in ink)+1,16):
                    v=[ink.get((x+px,y+py),0) for py in range(16) for px in range(16)]
                    if not any(v):continue
                    parts.append([x,y,len(frames)]);frames.append(pack4(v))
            assert 0<len(parts)<=4,(room,pose,parts)
            poses.append(parts)
            at=POSES+pose*13;raw[at:at+13]=bytes([len(parts),*(v&255 for p in parts for v in p)]+[0]*(12-len(parts)*3))
        atlas=compact_atlas(frames,ATLAS);assert ATLAS+len(atlas)<=size,(room,len(frames),len(atlas),size)
        raw[ATLAS:ATLAS+len(atlas)]=atlas
        label=('190',None,'191','16C')[index]
        if label:
            path='dialog_3.asm' if label=='16C' else 'dialog_4.asm'
            block=(ROOT/f'disassembly/src/text/{path}').read_text().split(f'Dialog{label}::',1)[1]
            text=re.search(r'dialog_text "([^"]+)"',block)[1]
            mapping=assembly_bytes(re.sub(r'(?<![\w$])0(?!\w)', '$00',(ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text()))
            lines=textwrap.wrap(text,16)
            if len(lines)&1:lines.append('')
            message=bytes([len(lines)//2,*(mapping[ord(c)] for row in lines for c in row.ljust(16))])
            assert 21000+len(message)<=size and ATLAS+len(atlas)<=21000,(room,len(frames),len(atlas),len(message))
            raw[21000:21000+len(message)]=message
        for g in range(8):
            for c,i in inkmap.items():pal[g*16+i]=c
        for g in range(8):pal[g*16+14]=dac(rgb555(a['palettes'][64:128])[6])
        raw[11960:12088]=pal
        (OUT/f'{room:02X}.bin').write_bytes(raw);(OUT/f'{room:02X}-frames.bin').write_bytes(b''.join(frames))
        records.append(raw);reports.append(dict(room=room,index=index,source_record=record['label'],entities=es,neighbors=neighbors,
            poses=poses,source_poses=source,atlas_bytes=len(atlas),frames=len(frames),doors=DOORS[index],physical=list(a['physical'])))
        print('Hideout',hex(room),len(frames),'frames',len(atlas),'bytes',flush=True)
    # Backgrounds retain their raw copy for door patches and initial upload.
    # Cache misses use deduplicated 2bpp tiles, with flash-resident ink maps.
    bg_groups=[];bg_rooms=[]
    for raw in records:
        tiles=[bytes(raw[i*32:(i+1)*32]) for i in range(320)]
        bg_rooms.append(list(dict.fromkeys(tiles)))
        colors=[set(v for b in tile for v in (b>>4,b&15)) for tile in tiles]
        for colors in sorted(colors,key=lambda v:-len(v)):
            if any(colors<=g for g in bg_groups):continue
            candidates=[g for g in bg_groups if len(g|colors)<=4]
            if candidates:min(candidates,key=lambda g:len(g|colors)).update(colors)
            else:bg_groups.append(colors)
    bg_colors=[tuple(sorted(g))+tuple([0]*(4-len(g))) for g in bg_groups]
    bg_indices=[];bg_palettes=[];bg_offsets=[];bg_bases=[]
    for raw,r,tiles in zip(records,reports,bg_rooms):
        base=ATLAS+r['atlas_bytes'];bg_bases.append(base);bg_offsets.append(len(bg_palettes));encoded=bytearray()
        for tile in tiles:
            colors=[v for b in tile for v in (b>>4,b&15)]
            palette=next(i for i,g in enumerate(bg_groups) if set(colors)<=g)
            bg_palettes.append(palette);v=[bg_colors[palette].index(c) for c in colors]
            encoded.extend(sum(v[i+j]<<(6-j*2) for j in range(4)) for i in range(0,64,4))
        assert base+len(encoded)<=21000,(r['room'],base,len(encoded))
        raw[base:base+len(encoded)]=encoded
        bg_indices.extend(tiles.index(raw[i*32:(i+1)*32]) for i in range(320))
        r.update(bg_base=base,bg_tiles=len(tiles),bg_palette_offset=bg_offsets[-1])
        (OUT/f'{r["room"]:02X}.bin').write_bytes(raw)
    (ROOT/'default/combat/HIDEOUT.DAT').write_bytes(b''.join(records))
    (OUT/'manifest.json').write_text(json.dumps(dict(rooms=reports,record_bytes=size,atlas=ATLAS,pose_meta=POSES,entities=ENTITY,expansions=EXPAND,bg_expansions=bg_colors),indent=2)+'\n')
    header=f'#undef OPENING_ENTITIES\n#define OPENING_ENTITIES {ENTITY}U\n#define HIDEOUT_ATLAS {ATLAS}U\n#define HIDEOUT_POSES {POSES}U\n#define HIDEOUT_MAP 10\n#define HIDEOUT_ROOMS 4\n'
    header+='static const u8 hideout_expand[2][512] PROGMEM __attribute__((aligned(512)))={\n'
    for p in EXPAND:
        values=[v for b in range(256) for v in (p[b>>6]*16+p[(b>>4)&3],p[(b>>2)&3]*16+p[b&3])]
        header+='{'+','.join(map(str,values))+'},\n'
    header+='};\n'
    header+='static const u8 hideout_bg_expand[%d][512] PROGMEM __attribute__((aligned(512)))={\n'%len(bg_colors)
    for p in bg_colors:
        values=[v for b in range(256) for v in (p[b>>6]*16+p[(b>>4)&3],p[(b>>2)&3]*16+p[b&3])]
        header+='{'+','.join(map(str,values))+'},\n'
    header+='};\n'
    for name,ctype,values in (('tiles','u8',bg_indices),('palettes','u8',bg_palettes),('offsets','u16',bg_offsets),('bases','u16',bg_bases)):
        header+=f'static const {ctype} hideout_bg_{name}[{len(values)}] PROGMEM={{'+','.join(map(str,values))+'};\n'
    for name,chunks in (
        ('hideout_meta',[r[ATLAS:ATLAS+m['frames']*28] for r,m in zip(records,reports)]),
        ('hideout_poses',[r[POSES:POSES+len(m['poses'])*13] for r,m in zip(records,reports)])):
        offsets=[];data=bytearray()
        for chunk in chunks:offsets.append(len(data));data.extend(chunk)
        header+=f'static const u16 {name}_offsets[4] PROGMEM={{'+','.join(map(str,offsets))+'};\n'
        header+=f'static const u8 {name}[{len(data)}] PROGMEM={{'+','.join(map(str,data))+'};\n'
    (OUT/'assets.h').write_text(header)
if __name__=='__main__':main()
