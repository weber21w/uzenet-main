"""Menu inputs, including per-sample input streams. No expected state model."""
import random


def cases(rom):
    rng=random.Random(0xe56ecd33)
    inputs=[]
    def add(name,kind,argument=0,patch=None,pads=bytes([0x10,0x53,0xa7])):
        before=bytearray(rng.randbytes(2048))
        for a,v in ((0,0x88),(1,0x1e),(7,0),(0x81,0),(0x57a,0),(0x5d,0),(0x7af,0),(0x7b0,0),
                    (0x795,0),(0x7b,0)):
            before[a]=v
        before[0x797:0x79d]=bytes(6)
        before[0xbc:0xbe]=rom.prg[0x4105:0x4107]
        before[0x400:0x40c]=b'03:00\x8003:00\x80'
        if patch:
            for a,v in patch.items(): before[a]=v
        palette=bytearray(b&63 for b in rng.randbytes(32))
        for i in (0,4,8,12): palette[i+16]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        inputs.append((name,kind,0,argument,bytes(before),video,pads))
    for kind in range(15): add('entry-'+str(kind),kind)
    for value in range(256):
        for kind in (4,5,8,9,11,12):
            add(f'byte-{kind}-{value}',kind,patch={0x7af:value,0x7b0:value,0x5d:value})
        add(f'cursor-{value}',6,patch={0x7af:value})
        add(f'level-sprites-{value}',10,patch={0x7b0:value,0x7b:(value*37)&255})
        # Test both mode-cycle branches and subtraction N-bit wrapping.
        for held in (0,1):
            add(f'cycle-{value}-{held}',7,patch={0x7af:value,0x79c:held},pads=bytes([0x20,0x53,0xa7]))
    for kind,base,size in ((13,0xd248,19),(14,0xd24c,5)):
        for command in range(256):
            index=command*2&255
            pointer=rom.prg[base-0x8000+index]|rom.prg[base-0x8000+((index+1)&255)]<<8
            addresses=[(pointer+i)&65535 for i in range(size)]
            if any(0x2000<=a<0x8000 or (a&2047)>=0x160 and (a&2047)<0x200 and a<0x2000 for a in addresses): continue
            add(f'audio-{kind}-{command}',kind,command)
    for mode in range(3):
        for level in range(8):
            patch={0x7af:mode,0x7b0:level}
            add(f'full-menu-{mode}-{level}',0,patch=patch)
            for pad in (0x11,0x12,0x14,0x18,0x30,0x3f):
                add(f'loop-input-{mode}-{level}-{pad}',1,patch=patch,pads=bytes([pad,0x53,0xa7]))
    # Original services sample input several times per menu iteration. These
    # prerecorded sample sequences exercise holds, release, opposing directions
    # and eventual Start dismissal without equating samples to video frames.
    for mode in range(3):
        for level in (0,3,7):
            sequence=[]
            for pad,length in ((0,32),(1,48),(0,24),(2,48),(0,24),(4,48),
                               (0,24),(8,48),(0,24),(0x20,48),(0,24),(0x0f,48),(0,24),(0x10,1)):
                sequence.extend(bytes([pad,0x53,0xa7])*length)
            add(f'stream-loop-{mode}-{level}',1,patch={0x7af:mode,0x7b0:level},pads=bytes(sequence))
        # Delay Start long enough to traverse full screen construction/fade.
        sequence=bytes([0,0x53,0xa7])*1024+bytes([0x30,0x53,0xa7])*64+bytes([0,0x53,0xa7])*32+bytes([0x10,0x53,0xa7])
        add(f'stream-full-{mode}',0,patch={0x7af:mode,0x7b0:3,0x79b:1},pads=sequence)
    return inputs
