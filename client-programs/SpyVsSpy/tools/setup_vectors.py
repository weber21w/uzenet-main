"""Inputs only: map/HUD and full game initialization expected results run 6502."""
import json
import random
from room_assets import extract_room_data


def cases(rom):
    rng=random.Random(0x84f3dad1)
    metadata=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])
    results=[]
    def add(name,kind,actor=0,argument=0,patch=None,pads=None):
        before=bytearray(rng.randbytes(2048))
        for a,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,0),(0xe2,0),(0xea,0),(0x79b,0)):
            before[a]=v
        before[0xbc:0xbe]=rom.prg[0x4105:0x4107]
        before[0x400:0x40c]=b'03:00\x8003:00\x80'
        for a in (0,32):
            for p,v in ((0x1d,0x80),(0x22,3),(0x23,2),(0x24,0),(0x25,4),(0x2a,0),(0x38,24)):
                before[a+p]=v
        if patch:
            for a,v in patch.items(): before[a]=v
        palette=bytearray(b&63 for b in rng.randbytes(32))
        for i in (0,4,8,12): palette[i+16]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        # Start causes a fresh $E663 edge to leave the optional level intro.
        if pads is None: pads=bytes([0x10,len(results)*73&255,len(results)*19&255])
        results.append((name,kind,actor,argument,bytes(before),video,pads))
    for kind in range(28):
        patch={0x2a:13,0x4a:13} if kind in (3,7,8) else None
        add('entry-'+str(kind),kind,argument=5 if kind==24 else 4 if kind==27 else 0,patch=patch)
    for flags in (0,1,2,4,8,16,32,64,128,255):
        for kind in (0,1): add(f'clear-flags-{kind}-{flags}',kind,patch={7:flags})
    for actor in (0,32):
        for y in range(256): add(f'caption-{actor}-{y}',5,actor,y)
    for level,row in enumerate(metadata['levels']):
        ptr=row['source']
        for actor in (0,32):
            for floor in (0,1):
                patch={0x5d:level,0xbc:ptr&255,0xbd:ptr>>8,0x24+actor:floor,0x2a+actor:13}
                for ea in (0,255):
                    patch[0xea]=ea
                    add(f'map-{level}-{actor}-{floor}-{ea}',3,actor,patch=patch)
                    add(f'background-{level}-{actor}-{floor}-{ea}',4,actor,35*floor,patch=patch)
                patch[0xea]=0
                add(f'enter-map-{level}-{actor}-{floor}',7,actor,patch=patch)
                # Room selection for leave must be active on the selected floor.
                active=next((c for c in row['active_cells'] if c['floor']==floor),None)
                if active:
                    patch.update({0x22+actor:active['x'],0x23+actor:active['y']})
                    add(f'leave-map-{level}-{actor}-{floor}',8,actor,patch=patch)
        for index in range(70):
            floor,cell=divmod(index,35)
            y,x=divmod(cell,7)
            for actor in (0,32):
                add(f'map-cell-{level}-{index}-{actor}',6,actor,index,
                    {0xbc:ptr&255,0xbd:ptr>>8,0x8c:x,0x8d:y})
        for intro in (0,1):
            for mode in (0,2):
                add(f'full-init-{level}-{intro}-{mode}',19,
                    patch={0x5d:level,0xe2:intro,0x7af:mode})
            add(f'intro-{level}-{intro}',21,patch={0x5d:level,0xe2:intro})
        for kind in (22,23,24,26):
            add(f'level-ui-{kind}-{level}',kind,argument=5 if kind==24 else 0,patch={0x5d:level})
    for selector in (0,1,32,255):
        for value in range(256):
            actor=0 if selector==0 else 32
            add(f'health-{selector}-{value}',14,patch={0xbb:selector,0x38+actor:value})
        for kind in (17,18):
            for mask in (*range(16),*range(240,256)):
                add(f'documents-{selector}-{kind}-{mask}',kind,patch={0xbb:selector,0x0d:mask})
    for index in (0,3,6,9): add(f'label-{index}',11,index)
    for bit in range(8):
        for held in (0,1,255):
            for pad in (0,255,1<<bit,(1<<bit)^255):
                add(f'edge-{bit}-{held}-{pad}',27,argument=bit,
                    patch={0x797+bit:held},pads=bytes([pad,0x53,0xa7]))
    for index in range(8,256):
        for pad in (0,255):
            add(f'edge-alias-{index}-{pad}',27,argument=index,pads=bytes([pad,0x53,0xa7]))
    return results
