"""Inputs for original/native mechanism comparisons; no expected-state model."""
import json
import random
from room_assets import extract_room_data
from world_assets import extract_world_data

STATE={0,1,2,3,4,5,6,7,12,13,14,19,22,23,25,27,29,31,32,33,34}


def cases(rom):
    rng=random.Random(0x8cffbf87)
    rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    planes=json.loads(extract_world_data(rom)[0]['world/metadata.json'])['item_plane_bases']
    rows=[]
    def add(name,kind,actor=0,argument=0,patch=None,pads=bytes([0x53,0xa7,0x80])):
        before=bytearray(rng.randbytes(2048))
        for p,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,0),(0x8b,0),
                    (0xea,0),(0xe2,0),(0xbb,0),(0x9d,0),(0x9e,0),(0x59f,1),(0x57e,17),
                    (0x17,10),(0x1b,0),(0x8c,0),(0x8d,16),(0x0d,17),(0x0e,2),(0x0f,0),(0x11,1)):
            before[p]=v
        before[0x57f:0x59f]=bytes(32);before[0x5a0:0x5a5]=bytes(5)
        for plane in planes:before[plane:plane+72]=bytes(72)
        before[0xbc:0xbe]=rom.prg[0x4105:0x4107]
        before[0x400:0x40c]=b'03:00\x8003:00\x80'
        for a in (0,32):
            for p,v in ((0x1d,0x80),(0x1e,104),(0x1f,90),(0x20,104),(0x21,90),
                        (0x22,3),(0x23,2),(0x24,0),(0x25,1),(0x26,0),
                        (0x2a,0),(0x2b,0),(0x33,2),(0x34,0),(0x37,0),(0x38,24),
                        (0x41a,0),(0x422,0),(0x426,0),(0x427,0),(0x428,0),(0x429,0)):
                before[a+p]=v
        if patch:
            for a,v in patch.items():before[a]=v
        palette=bytearray(v&63 for v in rng.randbytes(32))
        for i in (0,4,8,12):palette[16+i]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        rows.append((name,kind,actor,argument,bytes(before),video,pads))
    for kind in range(35):add(f'entry-{kind}',kind)
    for value in range(256):
        actor=(value&1)*32
        for old in (0,0x55,0xaa,255):
            patch={0x0d:value}
            for a in range(0x5a0,0x5b0):patch[a]=old
            add(f'stair-toggle-{value}-{old}',2,actor,patch=patch)
            add(f'stair-read-{value}-{old}',3,actor,value,patch)
            target=0x57f+(((value-1)&255)//4)
            add(f'lock-toggle-{value}-{old}',1,actor,patch={target:old,0x59f:value})
        for selector in (0,32):
            add(f'action-request-{selector}-{value}',4,actor,
                patch={0x8c:selector,0x8d:value})
        for kind in (5,6):
            add(f'action-fixed-{kind}-{value}',kind,actor,
                patch={0x8c:value,0x37:value&1,0x57:(value>>1)&1})
        add(f'opposite-{value}',27,patch={0x17:value,0x1b:(value*73)&255})
        add(f'adjacent-floor-{value}',7,patch={0x24:value,0x44:0})
        for actor in (0,32):
            add(f'view-{actor}-{value}',25,actor,value)
            add(f'door-gate-{actor}-{value}',21,actor,
                patch={actor+0x1d:value,actor+0x26:1})
            add(f'stair-gate-{actor}-{value}',9,actor,
                patch={actor+0x1d:value,actor+0x26:1,actor+0x33:32})
    for x in range(7):
        for y in range(5):
            for floor in (0,1):
                for direction in (1,8,2,4):
                    add(f'edge-flip-{x}-{y}-{floor}-{direction}',0,
                        patch={0x0d:x,0x0e:y,0x0f:floor,0x11:direction})
    for level,row in enumerate(rooms):
        for cell in row['active_cells']:
            actor=(cell['index']&1)*32
            for direction,mask in ((1,2),(8,8),(2,4),(4,16)):
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                       actor+0x22:cell['x'],actor+0x23:cell['y'],actor+0x24:cell['floor'],
                       actor+0x25:direction,actor+0x33:mask,actor+0x26:1,
                       (actor^32)+0x22:0,(actor^32)+0x23:0,(actor^32)+0x24:0}
                add(f'door-use-{level}-{cell["index"]}-{direction}',21,actor,patch=patch)
        for actor in (0,32):
            for floor in (0,1):
                cell=next((c for c in row['active_cells'] if c['floor']==floor),None)
                if cell is None:continue
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                       actor+0x22:cell['x'],actor+0x23:cell['y'],actor+0x24:floor,
                       actor+0x25:1,actor+0x33:32 if floor==0 else 64,actor+0x26:1,
                       (actor^32)+0x22:cell['x'],(actor^32)+0x23:cell['y'],(actor^32)+0x24:floor^1}
                for shared in (0,1,2):
                    for other_map in (0,13):
                        patch[0x8b]=shared;patch[(actor^32)+0x2a]=other_map
                        add(f'stair-use-{actor}-{level}-{floor}-{shared}-{other_map}',9,actor,patch=patch)
    for actor in (0,32):
        for flags in (0,1,0x7f,0x80,0xff):
            for value in (0,1,0x10,0x20,0x40,0x80,0xff):
                for kind in (12,13,22):
                    add(f'actor-flags-{kind}-{actor}-{flags}-{value}',kind,actor,
                        patch={actor+0x1d:flags,actor+0x26:value})
        for item in (0,1,5,6,8,11,13,14,255):
            for locked in (0,2):
                add(f'lock-react-{actor}-{item}-{locked}',30,actor,
                    patch={0x59f:1,0x57f:locked,actor+0x2a:item})
        for active in (0,1,2,3):
            add(f'lock-place-{actor}-{active}',29,actor,
                patch={actor+0x2a:11,actor+0x26:1,actor+0x22:0,actor+0x23:0,0x57f:active})
        for direction in (1,2,4,8):
            add(f'lock-args-{actor}-{direction}',32,actor,patch={actor+0x25:direction})
    for bits in (0,255):
        add(f'stair-both-{bits}',8,patch={0x26:1,0x46:1,0x33:32,0x53:64,0x44:1,0x5a2:bits})
        add(f'door-both-{bits}',20,patch={0x26:1,0x46:1,0x57f:bits})
    return rows
