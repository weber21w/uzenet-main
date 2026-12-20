#!/usr/bin/env python3
"""Extract and verify native room reconstruction data for source level 1.

The checked initial scenario contains six room records. Source layout/door
state, rectangle primitives and room reconstruction are tested independently
of destination publication, audio, actors/items and full gameplay services.
"""
from pathlib import Path
import struct
import zlib
from gbc_port import ROOT,OUT,ROM,source,digest,record,write
from gbc_logic_assets import Original,offset
from gbc_logic import listing
D=OUT/'rooms'


def read_doors(world,i):return bytes((world[i+12]>>4,world[i]>>4,world[i]&15,world[i+1]&15))


def save_doors(world,i,flags):
    d,u,l,r=flags;world[i]=(u<<4)|l;world[i+1]=(world[i+1]&240)|r;world[i+12]=(world[i+12]&15)|(d<<4)


def main():
    D.mkdir(parents=True,exist_ok=True);b=source();w=(OUT/'reference/demo-000.wram').read_bytes()
    level=w[0xbd];assert level==1
    ptr=int.from_bytes(b[offset(62,0x4000+level*2):offset(62,0x4000+level*2)+2],'little')
    table,bank=struct.unpack_from('<HB',b,0x355b+level*3);count=(int.from_bytes(b[offset(bank,table):offset(bank,table)+2],'little')-table)//4
    assert count==123
    primitives=[];blob=bytearray();dictionary={};origins=[]
    for id in range(count):
        dest=int.from_bytes(b[offset(62,ptr+id*2):offset(62,ptr+id*2)+2],'little')&1023
        for alt in range(2):
            at=offset(bank,table+(id*2+alt)*2);cpu=int.from_bytes(b[at:at+2],'little');p=offset(bank,cpu)
            width,height=b[p+1:p+3];data=b[p+1:p+3+width*height*2]
            assert width and height and dest+(height-1)*32+width<=288
            if data not in dictionary:dictionary[data]=len(blob);blob.extend(data)
            primitives.append((dest,dictionary[data]))
            origins.append(dict(property=id,alternate=alt,destination_table_rom_offset=offset(62,ptr+id*2),pointer_rom_offset=at,
                rectangle_bank=bank,rectangle_cpu=cpu,rectangle_rom_offset=p,width=width,height=height,payload_offset=dictionary[data]))
    layoutbank=w[0xc5];layoutcpu=int.from_bytes(w[0xc3:0xc5],'little');layoutoff=offset(layoutbank,layoutcpu);layout=b[layoutoff:layoutoff+336]
    n=w[0xd0];records=w[4096+0xa00:4096+0xa00+n*16];world=w[4096+0x800:4096+0x950];assert n==6
    for k in range(n):
        f,x,y=records[k*16+8:k*16+11];assert layout[f*84+y*12+x]==k
    write(D/'rectangles.bin',blob);write(D/'layout.bin',layout);write(D/'record-seeds.bin',records);write(D/'door-seeds.bin',world)
    lines=['/* Immutable-ROM rectangles and checked source world context. */','.section .progmem.gbc_rooms,"a",@progbits',
        '.global gbc_room_rectangles,gbc_room_primitives,gbc_room_layout,gbc_room_record_seeds,gbc_room_door_seeds,gbc_room_special_cycle',
        'gbc_room_primitives:']
    for dest,at in primitives:lines.append(f'.word {dest},{at}')
    lines += ['gbc_room_rectangles: .incbin "../data/gbc/rooms/rectangles.bin"',
        'gbc_room_layout: .incbin "../data/gbc/rooms/layout.bin"',
        'gbc_room_record_seeds: .incbin "../data/gbc/rooms/record-seeds.bin"',
        'gbc_room_door_seeds: .incbin "../data/gbc/rooms/door-seeds.bin"',
        'gbc_room_special_cycle: .byte '+','.join(map(str,b[0x3660:0x3668]))]
    write(D/'data.inc','\n'.join(lines)+'\n');write(D/'config.inc',f'#define GBC_ROOM_RECORD_COUNT {n}\n#define GBC_ROOM_PRIMITIVE_COUNT {count}\n')
    def paint(kind,flags,view,special):
        tiles=bytearray([255])*288;attrs=bytearray(288);r=records[kind*16:(kind+1)*16];coords=r[8:11]
        def rect(id,alt=0):
            if id==255:return
            if 10<=id<14:
                id=b[0x3660+(special[4]&7)] if special[0] and special[1:4]==coords else 10
            dest,at=primitives[id*2+alt];width,height=blob[at:at+2];data=blob[at+2:at+2+width*height*2]
            for y in range(height):
                tiles[dest+y*32:dest+y*32+width]=data[y*width:(y+1)*width]
                attrs[dest+y*32:dest+y*32+width]=bytes(a|(4 if view else 0) for a in data[width*height+y*width:width*height+(y+1)*width])
        rect(0)
        for id in r[1:5]:rect(id)
        for direction,id in enumerate((5,2,3,4)):
            if flags[direction]&1:rect(id,int(bool(flags[direction]&2)))
        return bytes(tiles+attrs)
    o=Original();vectors=[];door_vectors=[];lookup=[];primitive_vectors=[]
    try:
        for kind in range(n):
            coords=records[kind*16+8:kind*16+11];f,x,y=coords;i=f*84+y*12+x;flags=read_doors(world,i);existing=[d for d,v in enumerate(flags) if v&1]
            for opens in range(1<<len(existing)):
                ds=bytearray(flags)
                for j,d in enumerate(existing):ds[d]=(ds[d]&~2)|(2 if opens&(1<<j) else 0)
                states=[bytes(5)]
                if kind==5 and opens==0:states += [bytes((1,*coords,phase)) for phase in range(8)]
                for special in states:
                    for view in range(2):
                        ctxworld=bytearray(world);save_doors(ctxworld,i,ds)
                        o.p.memory[0xd800:0xd950]=ctxworld;o.p.memory[0xda00:0xda00+len(records)]=records
                        o.p.memory[0xd000:0xd400]=[255]*1024;o.p.memory[0xd400:0xd800]=[0]*1024
                        o.p.memory[0xc0eb:0xc0f0]=special
                        base=0xc200+view*256;seed=(OUT/'logic/actor-seeds.bin').read_bytes()[view*64:(view+1)*64]
                        o.p.memory[base:base+64]=seed;o.p.memory[base+0x44:base+0x47]=coords
                        o.call(0x42bd if view==0 else 0x4342,de=base)
                        actual=bytes(o.p.memory[0xd000+view*288:0xd000+(view+1)*288])+bytes(o.p.memory[0xd400+view*288:0xd400+(view+1)*288])
                        expected=paint(kind,ds,view,special)
                        if actual!=expected:record(D/'failure.json',dict(kind=kind,doors=list(ds),view=view,special=list(special),difference=[(q,a,e) for q,(a,e) in enumerate(zip(actual,expected)) if a!=e][:64]))
                        assert actual==expected,('Source rectangle reconstruction',kind,list(ds),view,special)
                        vectors.append(bytes((kind,view,*ds,*special))+actual)
            # Compare actual 38AF/38E1 nibble behavior and preservation of shared
            # neighbor state for all four door nibbles, including traps/flags.
            for mask in (0,1,2,3,5,7,15):
                ds=bytes((mask,(mask+1)&15,(mask+3)&15,(mask+7)&15))
                o.p.memory[0xd800:0xd950]=world;o.p.memory[0xc247:0xc249]=struct.pack('<H',i);o.p.memory[0xc249:0xc24d]=ds
                o.call(0x38e1);expectedworld=bytearray(world);save_doors(expectedworld,i,ds)
                assert bytes(o.p.memory[0xd800:0xd950])==expectedworld
                o.p.memory[0xc249:0xc24d]=bytes(4);r=o.call(0x38af)
                assert r['room'][9:13]==ds
                door_vectors.append(struct.pack('<H',i)+ds+bytes((expectedworld[i],expectedworld[i+1],expectedworld[i+12])))
        primitive_cases=[(id,alt,view,bytes(5)) for id in range(count) for alt in range(2) for view in range(2)]
        coords=records[5*16+8:5*16+11]
        primitive_cases += [(id,alt,view,bytes((1,*coords,phase))) for id in range(10,14) for phase in range(8) for alt in range(2) for view in range(2)]
        for id,alt,view,special in primitive_cases:
            o.p.memory[0xd000:0xd400]=[255]*1024;o.p.memory[0xd400:0xd800]=[0]*1024
            o.p.memory[0xc0d3:0xc0d6]=coords;o.p.memory[0xc0eb:0xc0f0]=special;o.p.register_file.A=id
            o.call(0x34a8 if view==0 else 0x34f4,de=alt)
            actual=bytes(o.p.memory[0xd000+view*288:0xd000+(view+1)*288])+bytes(o.p.memory[0xd400+view*288:0xd400+(view+1)*288])
            primitive_vectors.append(bytes((id,alt,view,*special))+struct.pack('<I',zlib.crc32(actual)))
        for f in range(4):
            for y in range(7):
                for x in range(12):
                    o.p.memory[0xc0d3:0xc0d6]=bytes((f,x,y));r=o.call(0x385c);i=f*84+y*12+x
                    assert r['hl']==i
                    r=o.call(0x3880,hl=i);assert r['a']==layout[i]
                    lookup.append(bytes((f,x,y))+struct.pack('<H',i)+bytes((layout[i],)))
    finally:o.close()
    write(D/'room-vectors.bin',b''.join(vectors));write(D/'door-vectors.bin',b''.join(door_vectors));write(D/'lookup-vectors.bin',b''.join(lookup));write(D/'primitive-vectors.bin',b''.join(primitive_vectors))
    write(D/'vectors.inc',f'#define GBC_ROOM_VECTORS {len(vectors)}\n#define GBC_ROOM_DOOR_VECTORS {len(door_vectors)}\n#define GBC_ROOM_LOOKUP_VECTORS {len(lookup)}\n#define GBC_ROOM_PRIMITIVE_VECTORS {len(primitive_vectors)}\n')
    for bank,start,end in ((0,0x3407,0x3473),(0,0x34a8,0x355b),(0,0x3802,0x3924),(1,0x42bd,0x43e1)):
        write(D/f'{bank:02x}-{start:04x}.asm.txt',listing(bank,start,end))
    record(D/'source-report.json',dict(passed=True,scope=__doc__,room_vectors=len(vectors),door_vectors=len(door_vectors),lookup_vectors=len(lookup),primitive_crc_vectors=len(primitive_vectors),
        room_record_count=n,primitive_count=count,unique_rectangles=len(dictionary),rectangle_data_bytes=len(blob),primitives=origins,
        level_layout=dict(bank=layoutbank,cpu=layoutcpu,rom_offset=layoutoff,bytes=336),
        sources={str(p):digest(p) for p in (ROM,Path(__file__),ROOT/'tools/gbc_logic_assets.py',OUT/'reference/demo-000.state',OUT/'reference/demo-000.wram',OUT/'logic/actor-seeds.bin')},
        outputs={name:digest(D/name) for name in ('rectangles.bin','layout.bin','record-seeds.bin','door-seeds.bin','data.inc','config.inc','room-vectors.bin','door-vectors.bin','lookup-vectors.bin','primitive-vectors.bin','vectors.inc')},
        source_world_initialization_qualified=False,native_runtime_qualified=False,live_room_transitions_qualified=False))
    print('PASS:',len(vectors),'source room reconstructions;',len(door_vectors),'shared-door contexts;',len(lookup),'layout lookups;',len(blob),'rectangle bytes')


if __name__=='__main__':main()
