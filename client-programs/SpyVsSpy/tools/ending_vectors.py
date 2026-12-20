"""Inputs only; expected ending effects execute original instructions."""
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    def add(name,kind,x=0,argument=0,patch=None,seed=0,pads=None):
        b=bytearray(base[4]);b[0x7b]=0;b[0xe2]=0;b[0x57a]=0;b[0xbb]=0
        b[0x7af]=0;b[0x1c]=0;b[0x1d]=0x80;b[0x3d]=0x80
        b[0x8c:0x9c]=bytes(16);b[0x69]=1;b[0x67]=90;b[0x68]=74
        b[0x8e]=1;b[0x94]=1;b[0x95]=255;b[0x98]=255;b[0x92]=1
        b[0x7b7:0x7b9]=bytes([1,2]);b[0xeb]=10;b[0xec]=20
        b[0x0d:0x19]=b'TIME\xff\xff00:00\x80'
        b[0x8c:0x8e]=bytes([0xc6,0xeb])
        b[0x791:0x79d]=bytes(12);b[0x9c]=0
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,x,argument,bytes(b),base[5],pads or base[6],seed))
    for kind in range(37):
        if kind not in (0,2,33,34,35):add(f'entry-{kind}',kind)
    for kind in (0,2,33,34,35):add(f'entry-{kind}',kind,patch={0x1d:0x88,0xe2:1} if kind in (0,33,35) else None,pads=bytes([16,0,0,0,0,0,16,0,0]))
    for value in range(256):
        for field in (0x13,0x14,0x16,0x17):
            for mode in (0,2):add(f'elapsed-{field}-{mode}-{value}',23,patch={field:value,0x7af:mode})
        add(f'elapsed-level-{value}',23,patch={0x5d:value})
        add(f'horizontal-carry-{value}',14,argument=7,patch={0x9a:value,0x9b:255-value,0x93:value})
        add(f'motion-step-{value}',13,argument=7,patch={0x97:value,0x99:0,0x94:2})
        add(f'motion-finish-{value}',13,argument=7,patch={0x97:value,0x99:255,0x94:1})
        add(f'row-carry-{value}',18,patch={0x8c:value,0x8d:255})
        add(f'frame-wrap-{value}',9,x=0,patch={0x8e:value,0x90:value*73&255})
        add(f'noise-flags-{value}',29,patch={0x7e2:value,0xdd:0,0x7e3:value})
        add(f'noise-busy-{value}',29,patch={0x7e2:1,0xdd:value,0x7e3:63})
        add(f'wait-{value}',32,argument=value)
        add(f'sound-phase-{value}',11,x=value)
        for kind in (3,4,5,16):add(f'phase-gate-{kind}-{value}',kind,x=value)
        add(f'control-idle-{value}',33,patch={0xd3:value,0x9c:value},pads=bytes(3))
        add(f'pause-quit-{value}',34,patch={0xe2:value},pads=bytes([16,0,0,0,0,0,16,0,0]))
        add(f'text-position-{value}',26,argument=value)
    for owner in (0,1):
        for phase in range(22):add(f'phase-{owner}-{phase}',7,x=phase,patch={0xbb:owner})
        for level in range(8):
            for mode in (0,1,2,3):
                add(f'score-{owner}-{level}-{mode}',19,patch={0xbb:owner,0x5d:level,0x7af:mode})
        add(f'complete-{owner}',0,patch={0x1d:0x88 if owner==0 else 0x80,
            0x3d:0x88 if owner else 0x80,0xe2:0})
    return rows
