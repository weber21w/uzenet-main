"""Adversarial inputs; expected state effects execute the original 6502 code."""
import json
import random
from player_assets import extract_player_data


def cases(rom):
    rng=random.Random(0x8e38f13c)
    metadata=json.loads(extract_player_data(rom)[0]['players/metadata.json'])
    rows=[]
    def add(name,kind,actor=0,patch=None):
        before=bytearray(rng.randbytes(2048))
        before[0],before[1],before[7],before[0x81],before[0x8b],before[0xd3]=0x88,0x1e,0,0,1,0
        for a in (0,32):
            for p,v in ((0x1d,0x81),(0x1e,96+a),(0x1f,64),(0x20,96+a),(0x21,64),
                        (0x25,0x20),(0x26,3),(0x37,0),(0x41a,0),(0x426,0),
                        (0x427,0),(0x428,0),(0x429,0)):
                before[a+p]=v
        if patch:
            for a,v in patch.items():before[a]=v
        palette=bytearray(b&63 for b in rng.randbytes(32))
        for i in (0,4,8,12):palette[16+i]=palette[i]
        video=rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        pads=bytes((len(rows)*p)&255 for p in (37,73,19))
        rows.append((name,kind,actor,bytes(before),video,pads))
    for kind in range(13):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for flags in range(256):
            add(f'script-flags-{actor}-{flags}',1,actor,
                {actor+0x1d:flags,actor+0x41a:1})
            add(f'inhibit-{actor}-{flags}',5,actor,
                {actor+0x37:flags,actor+0x26:flags*73&255})
            add(f'inhibit-both-{actor}-{flags}',4,actor,
                {actor+0x37:flags,actor+0x26:flags^255, (actor^32)+0x37:flags^128})
            add(f'overlap-gates-{actor}-{flags}',7,actor,
                {actor+0x25:flags,actor+0x1e:100,(actor^32)+0x1e:100})
            add(f'overlap-action-{actor}-{flags}',7,actor,
                {actor+0x37:flags,actor+0x1e:100,(actor^32)+0x1e:100})
            add(f'script-command-{actor}-{flags}',2,actor,
                {actor+0x426:1,actor+0x428:flags,actor+0x429:2})
            add(f'script-pointer-byte-{actor}-{flags}',3,actor,{actor+0x426:flags})
        for script in metadata['scripts'][1:]:
            number=script['index']
            add(f'script-request-{actor}-{number}',0,actor,{actor+0x41a:number})
            for index,record in enumerate(script['records']):
                for remaining in (0,1,2,127,128,255):
                    patch={actor+0x426:number,actor+0x427:index,actor+0x428:record['command'],
                           actor+0x429:remaining}
                    for kind in (1,2):
                        add(f'script-record-{actor}-{number}-{index}-{remaining}-{kind}',kind,actor,patch)
        # Every eight-bit record index, including aliases beyond the typed
        # script, remains an indexed source-data read rather than a clamp.
        for index in range(256):
            add(f'script-record-byte-{actor}-{index}',2,actor,
                {actor+0x426:1,actor+0x427:index,actor+0x429:0})
        # All source positions across representative boundary bytes. These
        # deliberately exercise subtraction N vs signed/unsigned comparisons.
        for edge in (0,1,6,127,128,129,249,255):
            for position in range(256):
                add(f'inside-{actor}-{edge}-{position}',10,actor,
                    {actor+0x1e:position,actor+0x1f:(position*73)&255,
                     0x8c:edge,0x8d:edge^255,0x8e:(edge+127)&255,0x8f:(edge+128)&255})
    for value in range(256):
        add(f'music-idle-{value}',12,patch={0xd3:value})
        add(f'overlap-shared-{value}',6,patch={0x8b:value})
    for actor in (0,2,32,34):
        for value in range(256):
            add(f'bounds-{actor}-{value}',9,actor,{actor+0x1e:value,actor+0x1f:value*73&255})
    # Current positions and candidate positions are independent. Test original
    # first/second-player ordering and equal/just-outside/wrapped boundaries.
    deltas=(-129,-128,-127,-13,-7,-6,-5,-4,-3,-2,-1,0,1,2,3,4,5,6,7,13,127,128,129)
    for origin in (0,127,250):
        for dx in deltas:
            for dy in deltas:
                patch={0x1e:origin,0x1f:origin,0x3e:(origin+dx)&255,0x3f:(origin+dy)&255,
                       0x20:(origin+6)&255,0x21:(origin+3)&255,
                       0x40:(origin+dx-6)&255,0x41:(origin+dy-3)&255}
                add(f'overlap-both-{origin}-{dx}-{dy}',6,patch=patch)
                if origin==127:
                    for actor in (0,32):add(f'candidate-{actor}-{dx}-{dy}',8,actor,patch)
    for actor in (0,32):
        for value in range(256):
            add(f'reject-{actor}-{value}',11,actor,
                {actor+0x20:value,actor+0x21:value^255,actor+0x25:value})
    return rows
