#!/usr/bin/env python3
"""Extract initial-room collision data and verify original collision/exit rules.

Door exit detection is qualified separately from room loading, which is pending.
Live collision coverage is the two captured initial rooms with their original
closed-door, absent-floor-object and separate-room conditions.
"""
import struct
from pathlib import Path
from gbc_port import ROOT,OUT,ROM,source,digest,record,write
from gbc_logic import listing
from gbc_logic_assets import Original,offset
D=OUT/'collision'


def main():
    D.mkdir(parents=True,exist_ok=True);rom=source();w=(OUT/'reference/demo-000.wram').read_bytes()
    t1,t2=struct.unpack_from('<HH',w,0xda);tiles=w[4096:5120];attrs=w[5120:6144]
    def code(t,a):
        if not a&8 and t&128:return 1,None
        ptr=t2+(t&127) if a&8 and t&128 else t1+(t|128 if a&8 else t)
        off=offset(62,ptr)
        return rom[off]&15,off
    cells=bytearray();origins=[]
    for i,(tile,at) in enumerate(zip(tiles,attrs)):
        c,off=code(tile,at);cells.append(c|(at&32));origins.append(off)
    doors=bytes(w[0x249:0x24d]+w[0x349:0x34d])
    write(D/'cells.bin',cells);write(D/'doors.bin',doors)
    write(D/'data.inc','.section .progmem.gbc_collision,"a",@progbits\n.global gbc_collision_cells,gbc_collision_doors\n'
        'gbc_collision_cells: .incbin "../data/gbc/collision/cells.bin"\n'
        'gbc_collision_doors: .incbin "../data/gbc/collision/doors.bin"\n')
    for bank,start,end in ((0,0x3924,0x395c),(1,0x455c,0x45a7),(1,0x4611,0x4701),(1,0x4da3,0x4ebe)):
        write(D/f'{bank:02x}-{start:04x}.asm.txt',listing(bank,start,end))
    o=Original();query=[];shapes=[];vectors=[];exits=[];states=set()
    try:
        assert bytes(o.p.memory[0xd000:0xd400])==tiles,'Source WRAM tile epoch/bank'
        for who in range(2):
            actor=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[who*64:(who+1)*64])
            for y in range(9):
                for x in range(16):
                    px=x*8+3;py=y*8+4;o.p.memory[0xff92]=px;o.p.memory[0xff93]=py
                    q=o.call(0x46eb,actor);r=o.call(0x3924,hl=q['hl'])
                    expected=(r['a']&15)|((q['hl']>>8)&32)
                    assert expected==cells[who*288+y*32+x]
                    query.append(bytes((px,py,who,expected)))
        # Exercise every subpixel position of all five source collision shapes,
        # including horizontal mirror handling. The original 4611 routine runs
        # on actor state 9 so only its block/rollback path changes actor bytes.
        for shape in range(5):
            tile=next(t for t in range(128) if code(t,0)[0]==shape)
            for mirror in (0,32):
                o.p.memory[0xd000+5*32+6]=tile;o.p.memory[0xd400+5*32+6]=mirror
                for sy in range(8):
                    for sx in range(8):
                        actor=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[:64]);actor[2]=9;actor[0xc]=0
                        o.p.memory[0xff92]=48+sx;o.p.memory[0xff93]=40+sy
                        r=o.call(0x4611,actor)
                        shapes.append(bytes((48+sx,40+sy,shape|mirror,int(bool(r['actor'][0xc]&8)))))
        # Restore immutable scene memory after the isolated shape contexts.
        o.p.memory[0xd000:0xd400]=tiles;o.p.memory[0xd400:0xd800]=attrs
        for who in range(2):
            for y in (28,32,44,60,68):
                for x in (4,12,28,36,60,96,112,124):
                    for direction in range(4):
                        before=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[who*64:(who+1)*64]);before[2]=1;before[5]=direction
                        before[0x12:0x14]=struct.pack('<H',x);before[0x16:0x18]=struct.pack('<H',y)
                        dx,dy=((0,3),(0,-3),(-4,0),(4,0))[direction]
                        before[0x14:0x16]=struct.pack('<H',(x-dx)&65535);before[0x18:0x1a]=struct.pack('<H',(y-dy)&65535)
                        o.p.memory[0xc240:0xc300]=w[0x240+who*256:0x300+who*256]
                        r=o.call(0x455c,before);states.add(r['actor'][2]);vectors.append(bytes(before)+r['actor'])
            for direction in range(4):
                for x,y in ((4,28),(124,28),(4,68),(124,68)):
                    before=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[who*64:(who+1)*64]);before[2]=9;before[5]=direction
                    before[0x12]=x;before[0x16]=y;before[0x14]=32;before[0x18]=44
                    r=o.call(0x455c,before);states.add(r['actor'][2]);vectors.append(bytes(before)+r['actor'])
            for flags,state in ((0,1),(16,1),(128,0),(128,3)):
                before=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[who*64:(who+1)*64]);before[0]=(before[0]&64)|flags;before[2]=state;before[0xc]=8
                r=o.call(0x455c,before);states.add(r['actor'][2]);vectors.append(bytes(before)+r['actor'])
        # Stop at the source room-loader calls, after source entrance coordinates
        # and room-grid deltas have been assigned. This qualifies the predicate
        # and entrance contract, never the unimplemented loader itself.
        for pc in (0x4deb,0x4e24,0x4e68,0x4eac):o.p.hook_register(1,pc,o._return,pc)
        for direction in range(4):
            for flags in (0,1,2,3,0x83):
                for x,y in ((64,27),(64,28),(64,67),(64,68),(15,45),(15,46),(15,55),(15,56),(16,50),(111,50),(112,50),(127,50)):
                    a=bytearray((OUT/'logic/actor-seeds.bin').read_bytes()[:64]);a[5]=direction;a[0x12]=x;a[0x16]=y
                    o.p.memory[0xc240:0xc254]=w[0x240:0x254];o.p.memory[0xc249+direction]=flags
                    r=o.call(0x4da3,a);event=0 if r['return_pc']==0x1a41 else direction+1
                    ex=r['actor'][0x12] if event else 0;ey=r['actor'][0x16] if event else 0
                    expected_room=bytearray(w[0x240:0x254])
                    if event:
                        axis=6 if direction<2 else 5;expected_room[axis]=(expected_room[axis]+(1 if direction in (0,3) else -1))&255
                        assert r['room'][5:7]==expected_room[5:7]
                    dx=(r['room'][5]-w[0x245])&255 if event else 0
                    dy=(r['room'][6]-w[0x246])&255 if event else 0
                    exits.append(bytes((direction,x,y,flags,event,ex,ey,dx,dy)))
    finally:o.close()
    write(D/'query-vectors.bin',b''.join(query));write(D/'shape-vectors.bin',b''.join(shapes));write(D/'actor-vectors.bin',b''.join(vectors));write(D/'exit-vectors.bin',b''.join(exits))
    write(D/'vectors.inc',f'#define GBC_COLLISION_QUERIES {len(query)}\n#define GBC_COLLISION_SHAPES {len(shapes)}\n#define GBC_COLLISION_ACTORS {len(vectors)}\n#define GBC_DOOR_EXITS {len(exits)}\n')
    record(D/'source-report.json',dict(passed=True,scope=__doc__,query_vectors=len(query),shape_vectors=len(shapes),actor_vectors=len(vectors),exit_vectors=len(exits),
        source_collision_actor_states=sorted(states),source_tile_collision_bank=62,collision_table_cpu=[t1,t2],collision_code_rom_offsets=origins,
        source_wram_tiles=[0xd000,0xd400],source_wram_attributes=[0xd400,0xd800],
        initial_door_flags=list(doors),sources={str(p):digest(p) for p in (ROM,Path(__file__),ROOT/'tools/gbc_logic_assets.py',OUT/'reference/demo-000.state',OUT/'reference/demo-000.wram',OUT/'logic/actor-seeds.bin')},
        outputs={n:digest(D/n) for n in ('cells.bin','doors.bin','data.inc','query-vectors.bin','shape-vectors.bin','actor-vectors.bin','exit-vectors.bin','vectors.inc')},room_loading_qualified=False,full_gameplay_qualified=False))
    print('PASS: source collision queries',len(query),'shapes',len(shapes),'actors',len(vectors),'door exits',len(exits),'states',sorted(states))


if __name__=='__main__':main()
