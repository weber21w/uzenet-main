"""Inputs only. Expected effects execute original 6502 instructions."""
import json
import random
from room_assets import extract_room_data
from world_assets import extract_world_data


def cases(rom):
    rng=random.Random(0x9877e377)
    rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    planes=json.loads(extract_world_data(rom)[0]['world/metadata.json'])['item_plane_bases']
    rows=[]
    def add(name,kind,actor=0,argument=0,patch=None,pads=bytes([0x53,0xa7,0x80])):
        b=bytearray(rng.randbytes(2048))
        for p,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,2),(0x8b,0),(0xbe,0),
                    (0xea,0),(0xe2,0),(0xbb,0),(0x9d,0),(0x9e,0),(0x559,0),(0x59f,1),
                    (0x0d,3),(0x0e,2),(0x0f,0),(0x8c,0),(0x8d,0)):
            b[p]=v
        b[0x57f:0x59f]=bytes([255])*32;b[0x5a0:0x5a5]=bytes([255])*5
        for plane in planes:b[plane:plane+72]=bytes(72)
        b[0x7b9:0x7c3]=bytes(10)
        b[0xbc:0xbe]=rom.prg[0x4109:0x410b]
        b[0x400:0x40c]=b'03:00\x8003:00\x80'
        for a in (0,32):
            for p,v in ((0x1d,0x80),(0x1e,128),(0x1f,72),(0x20,128),(0x21,72),
                        (0x22,3 if a==0 else 2),(0x23,2 if a==0 else 1),(0x24,0),
                        (0x25,1),(0x26,0),(0x2a,0),(0x2b,0),(0x33,0),(0x34,0),(0x37,0),
                        (0x38,24),(0x39,0),(0x3a,5),(0x3b,16),(0x3c,55),(0x42a,0)):
                b[a+p]=v
        if patch:
            for p,v in patch.items():b[p]=v
        palette=bytearray(v&63 for v in rng.randbytes(32))
        for i in (0,4,8,12):palette[16+i]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        rows.append((name,kind,actor,argument,bytes(b),video,pads))
    for kind in range(43):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for value in range(256):
            for kind in (5,6,8):add(f'effect-flags-{kind}-{actor}-{value}',kind,actor,patch={actor+0x39:value})
            add(f'effect-tick-{actor}-{value}',10,actor,
                patch={actor+0x39:value,actor+0x3a:value,actor+0x3b:1,actor+0x3c:1})
            add(f'effect-sound-{actor}-{value}',11,actor,patch={actor+0x3a:value})
            add(f'effect-motion-{actor}-{value}',13,actor,patch={actor+0x25:value})
            for kind in (2,7):
                add(f'effect-bits-{kind}-{actor}-{value}',kind,actor,
                    patch={0x8c:value,0x8d:value*73&255})
            for kind in (3,9):
                add(f'effect-index-{kind}-{actor}-{value}',kind,actor,
                    patch={actor+0x22:value,actor+0x23:0,actor+0x24:0})
            add(f'floor-mask-{actor}-{value}',30,actor,
                patch={actor+0x1e:value,actor+0x1f:value*73&255})
            for kind in (31,32,33,34):
                add(f'floor-bound-{kind}-{actor}-{value}',kind,actor,
                    patch={actor+0x1e:value,actor+0x1f:value,0x8c:value^255})
            add(f'floor-up-gate-{actor}-{value}',29,actor,
                patch={actor+0x1d:value,actor+0x25:0x28})
            add(f'room-gate-{actor}-{value}',22,actor,
                patch={actor+0x1d:value,actor+0x33:2})
            add(f'view-toggle-{actor}-{value}',20,actor,patch={0xbb:value})
        for flags in (0,8,16,24,32,40,48,255):
            for busy in (0,1,3,4,255):
                for kind in (27,37):add(f'floor-phase-{kind}-{actor}-{flags}-{busy}',kind,actor,
                    patch={actor+0x34:flags,actor+0x37:busy,actor+0x33:32,
                           actor+0x1d:0x90,actor+0x25:0x28})
        for item in (0,1,2,5,6,8,11,12,13,14,255):
            for kind in (1,12,15,16,18):
                patch={actor+0x2a:item,actor+0x26:1,actor+0x39:4}
                if kind==1:patch[actor+0x39]=0
                add(f'effect-item-{kind}-{actor}-{item}',kind,actor,patch=patch)
        for ticks in (0,1,2,16,127,128,255):
            for count in (0,1,5,255):
                for kind in (0,10):add(f'effect-count-{kind}-{actor}-{ticks}-{count}',kind,actor,
                    patch={actor+0x39:2,actor+0x3b:ticks,actor+0x3c:ticks,actor+0x3a:count})
        for flags in (0,1,2,3,4,7,128,255):
            for kind in (4,14):add(f'effect-entry-{kind}-{actor}-{flags}',kind,actor,
                patch={actor+0x39:flags,0x7b9:255,0x7ba:255,0x7bb:255})
        for old in (0,1,2):
            for new in (0,1,2):
                for bb in (0,1,32,255):add(f'view-reconcile-{actor}-{old}-{new}-{bb}',19,actor,
                    patch={0x8b:new,0xbe:old,0xbb:bb})
    # Source edges around the floor-one trigger rectangle, including wrapped
    # subtraction-N behavior on both axes rather than signed comparisons.
    for x in (0,1,119,120,121,127,128,131,132,133,247,248,255):
        for y in (0,1,67,68,69,71,72,75,76,77,195,196,255):
            add(f'floor-rectangle-{x}-{y}',30,patch={0x1e:x,0x1f:y})
    # Every active neighboring pair for real room drawing/crossing paths.
    for level,row in enumerate(rooms):
        active={c['index']:c for c in row['active_cells']}
        for index,cell in active.items():
            for dx,dy,direction,mask in ((1,0,1,2),(0,-1,8,8),(-1,0,2,4),(0,1,4,16)):
                x,y=cell['x']+dx,cell['y']+dy
                target=cell['floor']*35+y*7+x
                if not 0<=x<7 or not 0<=y<5 or target not in active:continue
                actor=(index&1)*32;other=actor^32
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                       actor+0x22:cell['x'],actor+0x23:cell['y'],actor+0x24:cell['floor'],
                       actor+0x25:direction,actor+0x33:mask,actor+0x1d:0x90,
                       other+0x22:x,other+0x23:y,other+0x24:cell['floor']}
                add(f'room-cross-{level}-{index}-{direction}',22,actor,patch=patch)
        for cell in (c for c in row['active_cells'] if c['floor']==0 and c['index']+35 in active):
            actor=(cell['index']&1)*32;other=actor^32
            base={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                  actor+0x22:cell['x'],actor+0x23:cell['y'],other+0x22:cell['x'],other+0x23:cell['y']}
            for floor,other_floor,shared in ((0,0,0),(0,1,1),(1,1,0),(1,0,2)):
                patch={**base,actor+0x24:floor,other+0x24:other_floor,0x8b:shared,0xbe:shared,
                       actor+0x1d:0x90,actor+0x33:32 if floor==0 else 64,
                       actor+0x25:0x28,actor+0x1e:128,actor+0x1f:72}
                add(f'floor-detect-{level}-{cell["index"]}-{floor}-{shared}',27,actor,patch=patch)
                patch[actor+0x34]=0x28 if floor==0 else 0x30
                add(f'floor-finish-{level}-{cell["index"]}-{floor}-{shared}',37,actor,patch=patch)
            add(f'stage-{level}-{cell["index"]}',25,actor,patch={**base,0x1d:0x90,0x33:32,0x25:0x28})
    return rows
