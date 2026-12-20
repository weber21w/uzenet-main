"""Status-producer inputs. Expected results execute the original instructions."""
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0]
    rows=[]
    def add(name,kind,actor=0,argument=0,patch=None):
        b=bytearray(base[4]);b[0x2b]=2;b[0x4b]=6;b[0x7b]=0
        b[0x7b1:0x7b3]=b'\x01\x01'
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,argument,bytes(b),base[5],base[6]))
    for kind in range(7):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for value in range(256):
            add(f'held-item-{actor}-{value}',1,actor,patch={actor+0x2b:value})
            add(f'held-flags-{actor}-{value}',1,actor,patch={actor+0x1d:value})
            add(f'overlay-flags-{actor}-{value}',4,actor,patch={actor+0x1d:value})
            add(f'viewport-y-{actor}-{value}',2,actor,value)
            add(f'exit-view-{actor}-{value}',6,actor,patch={0x8b:value})
        for level in range(8):
            index=rom.prg[0x4ba7+level]
            floor,cell=divmod(index,35);y,x=divmod(cell,7)
            for flag in (0,1,255):
                add(f'exit-room-{actor}-{level}-{flag}',6,actor,
                    patch={0x5d:level,actor+0x22:x,actor+0x23:y,actor+0x24:floor,
                           0x7b1+(actor>>5):flag})
        # Source OAM appends until equality to 64, with byte wrapping. Start
        # each producer at valid near-full states, including preexisting data.
        for count in (0,1,60,61,62,63,64):
            for kind in (0,1,3,4,5,6):
                add(f'oam-limit-{kind}-{actor}-{count}',kind,actor,patch={0x7b:count})
    return rows
