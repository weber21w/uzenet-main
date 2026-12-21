"""Offline per-quadrant packing with compensating offsets on both axes."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'
BASE=0x6c00

def unpack(raw):return [c for b in raw for c in (b>>4,b&15)]
def pack(v):return bytes(v[i]*16+v[i+1] for i in range(0,len(v),2))

def partition(raw):
    v=unpack(raw);meta=bytearray();pieces=[]
    for q in range(4):
        qx=(q&1)*8;qy=(q>>1)*8
        ink=[(x,y) for y in range(8) for x in range(8) if v[(qy+y)*16+qx+x]]
        tile=[0]*64
        if not ink:meta.extend((0,0));pieces.extend(tile);continue
        x0=min(x for x,y in ink);y0=min(y for x,y in ink)
        w=max(x for x,y in ink)+1-x0;h=max(y for x,y in ink)+1-y0
        # Pack toward the outer corner. The renderer compensates each shift;
        # the retained bounds also exclude transparent inner-edge padding.
        px=8-w if q&1 else 0;py=8-h if q&2 else 0
        for y in range(h):
            for x in range(w):tile[(py+y)*8+px+x]=v[(qy+y0+y)*16+qx+x0+x]
        meta.extend((x0|(w<<4),y0|(h<<4)));pieces.extend(tile)
    return bytes(meta)+pack(pieces)

def restore(record):
    if record[7]==255:return record[8:]
    out=[0]*256;v=unpack(record[8:])
    for q in range(4):
        a,b=record[q*2:q*2+2];w=a>>4;h=b>>4
        px=8-w if q&1 else 0;py=8-h if q&2 else 0
        for y in range(h):
            for x in range(w):out[((q>>1)*8+(b&15)+y)*16+(q&1)*8+(a&15)+x]=v[q*64+(py+y)*8+px+x]
    return pack(out)

def cells(raw,x,y,parts=False):
    if parts:
        bounds=[];record=partition(raw)
        for q in range(4):
            a,b=record[q*2:q*2+2];w=a>>4;h=b>>4
            if w and h:bounds.append(((q&1)*8+(a&15),(q>>1)*8+(b&15),w,h))
    else:
        ink=[(i%16,i//16) for i,c in enumerate(unpack(raw)) if c]
        if not ink:return set()
        x0=min(a for a,b in ink);y0=min(b for a,b in ink)
        bounds=[(x0,y0,max(a for a,b in ink)+1-x0,max(b for a,b in ink)+1-y0)]
    return {(tx,ty) for a,b,w,h in bounds for ty in range((y+b)//8,(y+b+h-1)//8+1) for tx in range((x+a)//8,(x+a+w-1)//8+1)}

def main():
    bedroom=(OUT/'BEDROOM.DAT').read_bytes();action=(OUT/'ACTION.DAT').read_bytes();combat=(OUT/'COMBAT.DAT').read_bytes()
    header=(OUT/'assets.h').read_text();start=int(re.search(r'ASSET_SPRITES (\d+)',header)[1])
    frames=[bedroom[12408+i*128:12408+(i+1)*128] for i in range(48)]
    frames += [bedroom[18707+i*128:18707+(i+1)*128] for i in range(21)]
    frames += [action[i*128:(i+1)*128] for i in range(32)]
    frames += [bedroom[12136+i*128:12136+(i+1)*128] for i in range(2)]
    frames += [combat[start+i*128:start+(i+1)*128] for i in range(8,14)]
    rooms=json.loads((OUT/'dungeons.json').read_text())['rooms'];r=next(r for r in rooms if r['entities'])
    dungeon=(ROOT/f'default/dungeons/D{r["map"]:02X}-{r["index"]:02X}.bin').read_bytes()
    frames += [dungeon[18707+i*128:18707+(i+1)*128] for i in (19,20)]
    for i in (63,64,65):frames.append(pack([{12:5,4:6,15:7}.get(c,c) for c in unpack(frames[i])]))
    from room_pack import read_pack
    obj=read_pack((ROOT/'default/rooms/packs/0_F4_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for tile in (0x58,0x5a):
        v=unpack(obj[tile*32:(tile+2)*32]);assert any(v),'Missing crab sheet'
        frames.append(pack([(0,12,13,15)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_0A_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for tile in (0x58,0x5a):
        v=unpack(obj[tile*32:(tile+2)*32]);assert any(v),'Missing Tektite sheet'
        frames.append(pack([(0,12,13,15)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    # RPK room snapshots omit this always-resident common sheet. Load it as
    # the original room loader does, rather than reading an inherited blank.
    from compile_rooms import load
    from room_assets import pixels
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    room=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa0)
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][room],0,0xa0,0,0,equipped=False)
    v=[*pixels(a['g'].vram[0][0xa80:0xa90]),*pixels(a['g'].vram[0][0xa90:0xaa0])];assert any(v)
    frames.append(pack([(0,13,14,15)[v[y*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_03_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for tile in (0x56,0x54,0x52,0x50):
        v=unpack(obj[tile*32:(tile+2)*32]);assert any(v),'Missing Leever sheet'
        frames.append(pack([(0,12,13,15)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    # Mountain-edge snapshot slots 00/01/10 contain a different initial sheet;
    # the authored crow poses are present in the ordinary crow grove at 46.
    obj=read_pack((ROOT/'default/rooms/packs/0_46_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for left,right,flip in ((0x50,0x52,False),(0x54,0x56,False),(0x50,0x52,True),(0x54,0x56,True)):
        h=[unpack(obj[t*32:(t+2)*32]) for t in (left,right)]
        assert any(h[0]) and any(h[1]),'Missing crow sheet'
        v=[h[x//8][y*8+x%8] for y in range(16) for x in range(16)]
        frames.append(pack([(0,12,14,15)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_BB_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for left,right,flip in ((0x62,0x64,False),(0x60,0x60,False),(0x62,0x64,True),(0x66,0x68,False),(0x60,0x60,False),(0x66,0x68,True)):
        h=[unpack(obj[t*32:(t+2)*32]) for t in (left,right)];assert any(h[0]),'Missing Buzz Blob sheet'
        v=[h[x//8][y*8+(15-x if left==right and x>=8 else x%8)] for y in range(16) for x in range(16)]
        frames.append(pack([(0,5,6,7)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_66_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for flip in (False,True):
        for left,right in ((0x58,0x5a),(0x5c,0x5e)):
            h=[unpack(obj[t*32:(t+2)*32]) for t in (left,right)]
            assert any(h[0]) and any(h[1]),'Missing Ghini sheet'
            v=[h[x//8][y*8+x%8] for y in range(16) for x in range(16)]
            frames.append(pack([(0,12,13,15)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_23_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    v=unpack(obj[0x1e*32:0x20*32]);assert any(v),'Missing flower projectile sheet'
    for flip in (False,True):
        frames.append(pack([(0,12,13,15)[v[(15-y if (flip^(x>=8)) else y)*8+(15-x if x>=8 else x)]] for y in range(16) for x in range(16)]))
    # Initial 22/32 snapshots omit the inherited sheet. Room 34 contains
    # the same authored fish tiles without depending on a prior room load.
    obj=read_pack((ROOT/'default/rooms/packs/0_34_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    for left,right,flip in ((0x5c,None,True),(0x5c,None,False),(0x54,0x56,True),(0x58,0x5a,True),(0x54,0x56,False),(0x58,0x5a,False)):
        # dir bit 0 faces left; original pair variants 1/2 face left and
        # variants 3/4 face right. Swimmers are one centered OAM piece.
        halves=[unpack(obj[t*32:(t+2)*32]) for t in (left,right) if t is not None]
        assert any(halves[0]),'Missing fish sheet'
        v=[halves[x//8][y*8+x%8] if right is not None else (halves[0][y*8+x-4] if 4<=x<12 else 0) for y in range(16) for x in range(16)]
        frames.append(pack([(0,12,14,15)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)]))
    obj=read_pack((ROOT/'default/rooms/packs/0_50_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    v=unpack(obj[0x5e*32:0x60*32]);assert any(v),'Missing toadstool sheet'
    frames.append(pack([(0,12,13,15)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    assert len(frames)==146 and all(len(f)==128 for f in frames)
    data,shared,stats=encode(frames,BASE)
    assert BASE+len(data)<=0xf000
    (OUT/'SPRITES.DAT').write_bytes(data)
    # Keep the new effect in bank 1's unused post-dungeon-index gap. This
    # retains partitioned sprites and the full music cache in bank 0.
    from ladx_rooms import assembly_bytes
    from room_assets import pixels
    body=(ROOT/'disassembly/src/code/entities/18_magic_powder_sprinkle.asm').read_text()
    table=assembly_bytes(body.split('Data_018_7ABA::',1)[1].split('func_018_7B02::',1)[0]);assert len(table)==72
    particle=[*pixels(a['g'].vram[0][0x240:0x250]),*pixels(a['g'].vram[0][0x250:0x260])]
    powder=[]
    for pose in range(6):
        v=[0]*256
        for dy,dx,tile,flags in zip(*[iter(table[pose*12:pose*12+12])]*4):
            assert tile==0x24 and flags&7==3
            dx=dx-256 if dx&128 else dx;dy=dy-256 if dy&128 else dy
            for y in range(16):
                for x in range(8):
                    c=particle[y*8+x]
                    if c:
                        assert 0<=dx+x<16 and 0<=dy+y<16
                        at=(dy+y)*16+dx+x
                        if not v[at]:v[at]=(0,5,14,7)[c] # Earlier OAM wins overlaps.
        powder.append(pack(v))
    effect,_,effect_stats=encode(powder,0x1900)
    # Original damage type 9: retain only FE (burn) responses for now.
    # Keep the common table resident across outside and dungeon room loads.
    groups=assembly_bytes((ROOT/'disassembly/src/data/entities/health_groups.asm').read_text())
    damage=(ROOT/'disassembly/src/code/entities/bank3.asm').read_text()
    responses=assembly_bytes(damage.split('Data_003_43EC::',1)[1].split('Data_003_473C::',1)[0])
    effects=assembly_bytes(damage.split('Data_003_473C::',1)[1].split('include "data/entities/health.asm"',1)[0])
    burns=bytearray(32)
    for entity,group in enumerate(groups):
        if effects[9*8+responses[group*16+9]]==0xfe:burns[entity>>3]|=1<<(entity&7)
    burn_base=0x1900+len(effect);effect+=burns
    assert len(effect)<=0x700,'Powder atlas overlaps framebuffer'
    (OUT/'POWDER.DAT').write_bytes(effect)
    (OUT/'parts.h').write_text(f'#define PARTS_BASE 0x{BASE:x}U\n#define PARTS_BYTES {len(data)}U\n#define POWDER_FIRST {len(frames)}U\n#define POWDER_BASE 0x1900U\n#define POWDER_BYTES {len(effect)}U\n#define POWDER_ENEMIES 0x{burn_base:x}U\n')
    (OUT/'parts.json').write_text(json.dumps(dict(frames=len(frames),bytes=len(data),flat_bytes_saved=shared,frames_reconstructed=True,offsets_checked=len(frames)*64,stats=stats,powder_frames=len(powder),powder_bytes=len(effect),powder_stats=effect_stats),indent=2))
    print('Packed sprite partitions:',len(frames),'frames;',len(data),'SPI bytes; powder annex',len(effect),'bytes')

def encode(frames,base):
    records=[];stats=[]
    for i,f in enumerate(frames):
        before=[];after=[];masks=[0]*8
        for y in range(8):
            for x in range(8):
                old=cells(f,x,y);new=cells(f,x,y,True);assert new<=old,(i,x,y)
                before.append(len(old));after.append(len(new))
                if new!=old:masks[y]|=1<<x
        stats.append(dict(graphic=i,before=sum(before),after=sum(after),max_saved=max(a-b for a,b in zip(before,after))))
        part=partition(f);assert restore(part)==f
        ink=[(j%16,j//16) for j,c in enumerate(unpack(f)) if c]
        x=min(a for a,b in ink);y=min(b for a,b in ink)
        bounds=bytes((x,y,max(a for a,b in ink)+1-x,max(b for a,b in ink)+1-y))
        art=part[8:] if any(masks) else f
        records.append(bounds+bytes(masks)+part[:8]+art+bytes(2))
    # Flat fallbacks may share identical art, including a frame already stored
    # inline in another record. Resolve after all records exist; runtime still
    # performs exactly one absolute-pointer read and one 128-byte art read.
    data,shared=assemble(records,frames,base)
    for f,r in zip(frames,records):
        pointer=int.from_bytes(r[148:150],'little')-base;assert data[pointer:pointer+128]==f
    return data,shared,stats

def assemble(records,frames,base):
    assert len(records)==len(frames)
    locations={};plain=bytearray();result=[];unshared=0
    for i,r in enumerate(records):
        assert len(r)==150
        locations.setdefault(r[20:148],base+i*150+20)
    for r,f in zip(records,frames):
        assert len(f)==128
        if any(r[4:12]):unshared+=128
        if f not in locations:
            locations[f]=base+len(records)*150+len(plain);plain.extend(f)
        result.append(r[:148]+locations[f].to_bytes(2,'little'))
    records[:]=result
    return b''.join(result)+plain,unshared-len(plain)

if __name__=='__main__':main()
