"""Inputs for source-code comparisons, including real object/exit paths."""
from transition_vectors import cases as transition_cases
from world_assets import extract_world_data
import json


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    planes=json.loads(extract_world_data(rom)[0]['world/metadata.json'])['item_plane_bases']
    def add(name,kind,actor=0,argument=0,patch=None,hidden=None):
        b=bytearray(base[4])
        for a in (0,32):
            b[a+0x26]=1;b[a+0x29]=0;b[a+0x32]=1;b[a+0x33]=0
        b[0x8c]=0;b[0x8d]=0;b[0x8e]=0;b[0xe5]=0;b[0x7af]=1
        if patch:
            for p,v in patch.items():b[p]=v
        index=(7*b[actor+0x23]+b[actor+0x22]+(35 if b[actor+0x24] else 0))&255
        if not patch or 0x57e not in patch:b[0x57e]=index
        if hidden is not None:b[planes[0]+index]=hidden
        rows.append((name,kind,actor,argument,bytes(b),base[5],base[6]))
    for kind in range(24):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for value in range(256):
            add(f'object-bit-{actor}-{value}',16,actor,value)
            add(f'held-byte-{actor}-{value}',3,actor,value)
            add(f'trap-action-{actor}-{value}',10,actor,value)
            add(f'object-flags-{actor}-{value}',15,actor,patch={actor+0x1d:value})
            add(f'object-mask-{actor}-{value}',15,actor,patch={actor+0x32:value})
            add(f'exit-x-{actor}-{value}',18,actor,patch={actor+0x1e:value,actor+0x1f:64})
            add(f'exit-y-{actor}-{value}',18,actor,patch={actor+0x1e:112,actor+0x1f:value})
            for held in (0,1,2,5,6,7,9,12):
                add(f'interact-{actor}-{held}-{value}',0,actor,patch={actor+0x2a:held},hidden=value)
            for mode in (0,1):
                add(f'exit-case-{actor}-{mode}-{value}',22,actor,patch={0x7af:mode,0xe5:value})
        for held in (0,1,2,5,6,7,9,10,12,13,14,127,128,129,255):
            for found in (0,1,2,5,6,13,14,15):
                add(f'exchange-{actor}-{held}-{found}',4,actor,
                    patch={0x8e:held,0x8c:found,actor+0x2a:held})
        for slot in range(134):
            for trap in (0x90,0xa0):
                add(f'trap-slot-{actor}-{slot}-{trap}',9,actor,patch={0x8d:slot,0x8c:trap})
        for busy in (0,1,15,27,28,128,255):
            for kind in (2,10,21):
                add(f'busy-{kind}-{actor}-{busy}',kind,actor,14,
                    patch={actor+0x37:busy,0x0d:actor,0x8c:0xa0})
        for view in (0,1,2,32,255):
            for kind in (14,17):add(f'objects-view-{kind}-{actor}-{view}',kind,actor,patch={0x8b:view},hidden=2)
        for level in range(8):
            index=rom.prg[0x4ba7+level];floor,cell=divmod(index,35);y,x=divmod(cell,7)
            for held in (0,1):
                for mode in (0,1):
                    for docs in (0,1,15,255):
                        patch={0x5d:level,actor+0x22:x,actor+0x23:y,actor+0x24:floor,
                               actor+0x1e:112,actor+0x1f:64,actor+0x2a:held,0x7af:mode,0xe5:docs}
                        for kind in (20,23):add(f'exit-use-{kind}-{actor}-{level}-{held}-{mode}-{docs}',kind,actor,patch=patch)
    return rows
