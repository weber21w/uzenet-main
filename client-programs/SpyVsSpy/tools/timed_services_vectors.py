"""Source services, boundary arithmetic, serial inputs and real wait paths."""
import random
import struct


def cases(rom):
    rng=random.Random(0x80a68f37)
    def row(name,entry=0x8f37,a=11,y=0,patch=None,pads=None,events=()):
        before=bytearray(rng.randbytes(2048))
        for p,v in ((0,0x88),(1,0x1e),(7,0),(0x62,2),(0x81,0),(0xe2,1),(0xd3,0),
                    (0x57a,0),(0x6c,12),(0x6d,7),(0x6e,0x41),(0x6f,2),(0x70,0),(0x7b,0)):
            before[p]=v
        for p in range(0,48,3):struct.pack_into('<HB',before,0x453+p,0x2000+p*32,p*7&255)
        for p,v in (patch or {}).items():before[p]=v
        index=rng.randrange(256)
        return dict(name=name,entry=entry,a=a,x=index,y=y,carry=index&1,before=bytes(before),
            pads=bytes(pads or (index,index^0x35,index*19&255,index*73&255)),events=list(events))
    for pads in ((0,0,0,0),(255,255,0,0),(0,0,255,255),(0x55,0xaa,0x81,0x18)):
        yield row('pads-smoke-'+bytes(pads).hex(),entry=0x80a6,pads=pads)
    for selector in (11,12,13,8,9,2,3,4,5,6,7,10,1,14,15,16,0):
        patch={}
        if selector==1:patch={7:0x1e,0x81:48}
        if selector in (5,6):patch={0x6c:0x45,0x6d:0xc3}
        if selector==14:patch={0x6f:0x3a,0x70:0xe6}
        if selector==15:patch={0x6e:0x3f,0x6f:0xd7}
        if selector==16:patch={0x6e:0xef,0x6f:0xd7,0x70:2}
        yield row(f'service-{selector}',a=selector,patch=patch)
    for v in range(256):
        yield row(f'primary-pads-{v}',entry=0x80a6,pads=(v,v*73&255,0,0))
        yield row(f'second-data-line-{v}',entry=0x80a6,pads=(0,0,v,v*19&255))
    for time in (0,15,19,20,21,25,26,28,29,30,31,90,200,300,1000,29780):
        for high in (0,255):
            yield row(f'input-change-{time}-{high}',entry=0x80a6,pads=(high,high,0,0),
                events=((time,bytes([high^255,high^255,0x55,0xaa])),))
    for y in range(8):
        for held in (0,1,255):
            for pads in (0,255,1<<y):
                yield row(f'pad-edge-{y}-{held}-{pads}',entry=0xe663,y=y,
                    patch={0x797+y:held},pads=(pads,0,0,0))
    for v in (0,1,2,3,31,32,63,64,127,128,191,192,254,255):
        for selector in (3,4):
            yield row(f'attribute-{selector}-{v}',a=selector,patch={0x6c:v,0x6d:v*73&255,0x6e:v*11&255})
        yield row(f'sprite-count-{v}',a=8,patch={0x7b:v})
        yield row(f'queue-count-{v}',a=9,patch={0x81:v})
    for n in (0,1,16,48,255):
        text=bytes((i*17+11)&127 for i in range(n))+b'\x80'
        yield row(f'text-{n}',a=14,patch={**dict(enumerate(text,0x600)),0x6f:0,0x70:6,0x6e:2})
    for record in (0,1,15,31,63,95,123):
        ptr=int.from_bytes(rom.prg[0x2865+record*2:0x2867+record*2],'little')
        for count in (0,63,64,255):
            yield row(f'metasprite-{record}-{count}',a=15,patch={0x7b:count,0x6e:ptr&255,0x6f:ptr>>8})
    for command in range(29):
        block=bytes([command])+bytes((i*37+11)&255 for i in range(25))
        for x,y in ((0,0),(31,29),(255,128)):
            yield row(f'block-{command}-{x}-{y}',a=16,patch={**dict(enumerate(block,0x600)),
                0x6c:x,0x6d:y,0x6e:0,0x6f:6,0x70:(x+y)&3})
    yield row('clear-without-palette-submission',a=0,patch={0x57a:1,0x6c:255})
    yield row('clear-high-palette-bytes',a=0,patch={p:(p*19)&255 for p in range(0x55a,0x57a)})
