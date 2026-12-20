"""Input-only action/drop cases, with free source item slots for terminating drops."""
import json
import random
from room_assets import extract_room_data
from world_assets import extract_world_data


def cases(rom):
    rng=random.Random(0x86da8594)
    rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    planes=json.loads(extract_world_data(rom)[0]['world/metadata.json'])['item_plane_bases']
    rows=[]
    def add(name,kind,actor=0,argument=0,patch=None,pads=bytes([0x53,0xa7,0x80])):
        before=bytearray(rng.randbytes(2048))
        for p,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,0),(0x8b,0),
                    (0xea,0),(0xe2,0),(0xbb,0),(0xe6,0),(0xe7,0),(0x9d,0),(0x9e,0)):
            before[p]=v
        before[0xbc:0xbe]=rom.prg[0x4105:0x4107]
        before[0x400:0x40c]=b'03:00\x8003:00\x80'
        for plane in planes:before[plane:plane+72]=bytes(72)
        for a in (0,32):
            for p,v in ((0x1d,0x80),(0x1e,96),(0x1f,64),(0x20,96),(0x21,64),
                        (0x22,3),(0x23,2),(0x24,0),(0x25,0xc4),(0x26,0),
                        (0x2a,0),(0x2b,0),(0x34,0),(0x37,0),(0x38,24),
                        (0x41a,0),(0x422,0),(0x426,0),(0x427,0),(0x428,0),(0x429,0)):
                before[a+p]=v
        if patch:
            for a,v in patch.items():before[a]=v
        palette=bytearray(v&63 for v in rng.randbytes(32))
        for i in (0,4,8,12):palette[16+i]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        rows.append((name,kind,actor,argument,bytes(before),video,pads))
    for kind in range(15):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for value in range(256):
            add(f'primary-flags-{actor}-{value}',2,actor,value,{actor+0x1d:value})
            add(f'secondary-flags-{actor}-{value}',6,actor,value,{actor+0x1d:value})
            if value%8==0 or value in (1,13,14,63,64,127,128,129,255):
                add(f'button-release-{actor}-{value}',2,actor,value,{actor+0x1d:0xe0,actor+0x25:0xc4})
                add(f'secondary-release-{actor}-{value}',6,actor,value,{actor+0x1d:0xa0,actor+0x25:0xc4})
                add(f'action-gate-{actor}-{value}',2,actor,patch={actor+0x25:value})
                add(f'select-action-{actor}-{value}',8,actor,patch={actor+0x37:value})
                add(f'select-shared-{actor}-{value}',8,actor,patch={0x8b:1,actor+0x422:value})
                add(f'cleanup-flags-{actor}-{value}',11,actor,patch={actor+0x26:value,actor+0x2a:7})
                add(f'cleanup-both-{actor}-{value}',10,actor,
                    patch={actor+0x26:value,actor+0x2a:7,(actor^32)+0x26:value^1,(actor^32)+0x2a:8})
        for item in (*range(16),127,128,254,255):
            for kind in (3,4,7,8,9,11,12):
                add(f'item-{kind}-{actor}-{item}',kind,actor,
                    patch={actor+0x2a:item,actor+0x26:1})
            for argument in (0,5,6,127,128,255):
                add(f'discard-argument-{actor}-{item}-{argument}',13,actor,argument,
                    {actor+0x2a:item})
        for held in (0,0x20,0x80,255):
            add(f'cycle-inhibit-{actor}-{held}',9,actor,patch={actor+0x34:held,actor+0x2a:12})
        for level,row in enumerate(rooms):
            for floor in (0,1):
                active=next((c for c in row['active_cells'] if c['floor']==floor),None)
                if active is None:continue
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                       actor+0x22:active['x'],actor+0x23:active['y'],actor+0x24:floor,
                       actor+0x2a:12,0xbb:actor^32}
                add(f'cycle-enter-{actor}-{level}-{floor}',9,actor,patch=patch)
                patch[actor+0x2a]=13
                for kind in (3,9,12):add(f'map-exit-{kind}-{actor}-{level}-{floor}',kind,actor,patch=patch)
    # Complete input stage with human/AI selection, scripted pad overrides and
    # source refreshes. Samples deliberately change within drawing services.
    for mode in range(3):
        for pad in (0,1,2,4,8,0x40,0x80,0xc0,0xff):
            patch={9:pad,10:pad^255,0x1d:0x80|(mode==1),0x3d:0x80|(mode!=2),
                   0x6a:pad^0x55,0x6b:pad^0xaa}
            add(f'input-stage-{mode}-{pad}',0,patch=patch,
                pads=bytes([pad,pad^255,0])+bytes([0,0,0])*32)
    for actor in (0,32):
        add(f'input-script-{actor}',0,patch={actor+0x1d:0x81,actor+0x41a:6})
    return rows
