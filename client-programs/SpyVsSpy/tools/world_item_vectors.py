"""Inputs for source/native item semantics; expected bytes execute original code."""
import json
import random
from room_assets import extract_room_data
from world_assets import extract_world_data


def cases(rom):
    rng = random.Random(0x843addf3)
    metadata = json.loads(extract_world_data(rom)[0]['world/metadata.json'])
    rooms = json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])
    planes = metadata['item_plane_bases']
    result = []
    def add(name,kind,actor=0,patch=None):
        before = bytearray(rng.randbytes(2048))
        for a,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,0),(0x57e,0),(0x8d,0)):
            before[a]=v
        before[0xbc:0xbe] = rom.prg[0x4105:0x4107]
        for a in (0,32):
            for p,v in ((0x22,3),(0x23,2),(0x24,0),(0x25,4),(0x2b,0),(0x32,1),(0x33,0),(0x37,0)):
                before[a+p]=v
        if patch:
            for a,v in patch.items(): before[a]=v
        palette = bytearray(b&63 for b in rng.randbytes(32))
        for i in (0,4,8,12): palette[i+16]=palette[i]
        video = rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        pads = bytes([len(result)*37&255,len(result)*73&255,len(result)*19&255])
        result.append((name,kind,actor,bytes(before),video,pads))
    for kind in range(16):
        patch = {0x2b:4,0x25:0x20,0x1d:0x80} if kind >= 13 else None
        add('entry-'+str(kind),kind,patch=patch)
    for level in (*range(8),*range(128,136)):
        add('seed-'+str(level),0,patch={0x5d:level})
    # Every physical source plane byte, plus absolute-Y page crossings.
    for slot in range(6):
        for index in (*range(72),127,128,255):
            patch={0x8d:slot,0x57e:index,0x8e:(slot*37+index)&255}
            for kind in range(1,6):
                add(f'plane-{kind}-{slot}-{index}',kind,(index&1)*32,patch)
    # CMP N-bit skip is not an unsigned >=6 bound. High slots index source
    # instruction bytes as data; include only pointers covered by RAM/ROM ABI.
    for slot in range(6,256):
        pointer = int.from_bytes(rom.prg[0x5df3+(slot*2&255):0x5df5+(slot*2&255)],'little')
        if ((slot-6)&128) and not (pointer < 0x2000 or pointer >= 0x8000): continue
        for kind in range(1,6):
            add(f'slot-byte-{kind}-{slot}',kind,32,{0x8d:slot,0x57e:0,0x8e:0xa7})
    for value in range(256):
        actor=(value&1)*32
        for kind in (6,7):
            add(f'flags-{kind}-{value}',kind,actor,{0x8c:value,0x39+actor:value,0xe5:(value*73)&255})
        for kind in (8,9):
            add(f'read-mask-{kind}-{value}',kind,actor,
                {0x32+actor:value,0x33+actor:1 if value&1 else 0,0x22+actor:value,0x23+actor:value*37&255,
                 0x24+actor:value*73&255})
        add(f'react-{value}',10,actor,{0x39+actor:value,0x37+actor:value&3})
        add(f'react-both-{value}',11,actor,
            {0x39:value,0x59:value^128,0x37:value&1,0x57:value>>1&1})
    for slot in range(9):
        for index in range(70):
            actor=(index&1)*32
            floor,cell=divmod(index,35)
            y,x=divmod(cell,7)
            for kind in (8,9):
                add(f'read-room-{kind}-{slot}-{index}',kind,actor,
                    {0x32+actor:1<<slot if slot<8 else 0,0x33+actor:1 if slot==8 else 0,
                     0x22+actor:x,0x23+actor:y,0x24+actor:floor})
    # Guarantee a terminating drop while covering start order, all levels,
    # high trap-nibble preservation and priority. A nearly full world forces
    # the original 70-room wrap and skips inactive/layout-ineligible cells.
    for level in range(8):
        pointer=int.from_bytes(rom.prg[0x4105+2*level:0x4107+2*level],'little')
        for start in range(70):
            patch={0x0d:(start*73+1)&255,0x0e:start,0xbc:pointer&255,0xbd:pointer>>8}
            for plane in planes:
                for index in range(72): patch[plane+index]=0x90
            add(f'drop-free-{level}-{start}',12,patch=patch)
        # Choose each eligible slot at every active room as the only free one.
        for cell in rooms['levels'][level]['active_cells']:
            for slot in range(6):
                if not cell['layout_flags'] & 1<<slot: continue
                patch={0x0d:0xf5,0x0e:(cell['index']+1)%70,0xbc:pointer&255,0xbd:pointer>>8}
                for plane in planes:
                    for index in range(72): patch[plane+index]=0xa3
                patch[planes[slot]+cell['index']]=0xb0
                add(f'drop-only-{level}-{cell["index"]}-{slot}',12,patch=patch)
    for actor in (0,32):
        for command in range(1,34):
            add(f'erase-{actor}-{command}',13,actor,{0x2b+actor:command})
        for flags in range(256):
            patch={0x2b+actor:1+flags%33,0x25+actor:flags,0x1d+actor:flags*73&255,
                   0x26+actor:flags*37&255,0x32+actor:flags&1,0x33+actor:flags>>1&1}
            add(f'release-{actor}-{flags}',14,actor,patch)
            other=actor^32
            patch[0x2b+other]=1+(flags*7)%33
            add(f'release-both-{actor}-{flags}',15,actor,patch)
    return result
