"""Adversarial player work states, including source-index aliases and wraps."""
import random


def cases():
    rng=random.Random(0x8e38e050)
    def row(label,entry,actor=0,patch=None):
        state=bytearray(rng.randbytes(2048));state[0]=0x88;state[1]=0x1e;state[7]=0;state[0xe2]=1;state[0xd3]=0
        for a in (0,32):
            for p,v in ((0x1d,0x81),(0x1e,100),(0x1f,80),(0x20,102),(0x21,82),(0x25,0x20),
                (0x26,3),(0x37,0),(0x41a,1),(0x426,1),(0x427,0),(0x428,1),(0x429,2)):
                state[a+p]=v
        state[0x8b]=1
        for p,v in (patch or {}).items():state[p]=v
        return label,entry,actor,bytes(state)
    for entry in (0x8e38,0x8e3f,0x8e68,0x8eac,0xa5ea,0xa5f1,0xf13c,0xf145,0xf17a,0xf191,0xf1ac,0xf1f9,0xe050,0xe075):
        for actor in (0,32):yield row(f'entry-{entry:04x}-{actor}',entry,actor)
    for actor in (0,32):
        for v in range(256):
            yield row(f'flags-{actor}-{v}',0x8e3f,actor,{actor+0x1d:v,actor+0x426:0})
            yield row(f'pointer-{actor}-{v}',0x8eac,actor,{actor+0x426:v})
            yield row(f'record-{actor}-{v}',0x8e68,actor,{actor+0x427:v,actor+0x429:0})
            yield row(f'inhibit-{actor}-{v}',0xa5ea,actor,{actor+0x37:v,actor+0x26:v^255})
            yield row(f'input-{actor}-{v}',0xe050,actor,{9:v,10:v^255,0x6a:v^128,0x6b:v^64,
                0x1d:v&1,0x3d:(v>>1)&1,0x25:v,0x45:v^127,actor+0x2a:13 if v&4 else 0})
    for script in range(1,12):
        for remaining in (0,1,2,255):
            for index in range(12):
                yield row(f'script-{script}-{remaining}-{index}',0x8e38,patch={
                    0x426:script,0x446:script,0x427:index,0x447:index,0x429:remaining,0x449:remaining})
    for actor in (0,32):
        for edge in (0,1,6,127,128,129,249,255):
            for delta in (-129,-128,-13,-7,-6,-5,-4,-3,-2,-1,0,1,2,3,4,5,6,7,13,127,128,129):
                yield row(f'overlap-{actor}-{edge}-{delta}',0xf13c,actor,{
                    actor+0x1e:edge,actor+0x1f:edge, (actor^32)+0x1e:(edge+delta)&255,
                    (actor^32)+0x1f:(edge+delta*3)&255,actor+0x20:(edge+7)&255,actor+0x21:(edge+4)&255})
    for actor in (0,2,32,34,255):
        for v in (0,1,3,6,127,128,129,249,255):
            yield row(f'bounds-{actor}-{v}',0xf191,actor,{(actor+0x1e)&2047:v,(actor+0x1f)&2047:v^255})
    # Typed scripted records can reach the original terminator on a final tick.
    for actor in (0,32):
        for script in range(1,12):
            yield row(f'start-{actor}-{script}',0x8e3f,actor,{actor+0x426:0,actor+0x41a:script})
    for v in range(64):
        actor=32 if v&1 else 0
        yield row(f'overlap-gates-{v}',0xf145,actor,{0x8b:v&3,actor+0x37:v>>2,actor+0x25:v*17&255})
    for actor in (0,32):
        yield row(f'no-script-request-{actor}',0x8e3f,actor,{actor+0x426:0,actor+0x41a:0})
        yield row(f'direction-release-{actor}',0xe050,actor,{9:0,10:0,0x1d:0x80,0x3d:0x80,0x25:1,0x45:1})
        for command in (0,1,6,7,47,53,54,127,128,255):
            yield row(f'command-alias-{actor}-{command}',0x8e68,actor,{actor+0x428:command,actor+0x429:2})
