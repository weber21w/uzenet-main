#!/usr/bin/env python3
"""Compare buffered OAM publication and graphics wrapper with original ROM."""
import argparse
from pathlib import Path
import random
import sys
from check_graphics import cases as graphics_cases
from check_setup import SOURCES as SETUP_SOURCES
from menu_oracle import run
from rom import Rom,source_rom

FUNCTIONS=((0x9085,'spy_oam_publish_9085',None),
           (0x8f37,'spy_gfx_fast_8f37',None,'a'))
SOURCES=('src/oam_publish.S',*SETUP_SOURCES[:-1],'tests/menu_call_fixture.S')


def cases(rom):
    rows=[]
    base=graphics_cases(rom)[:17]
    for name,_,selector,before,video,pads in base:
        rows.append((name,1,selector,selector,before,video,pads))
    rng=random.Random(0x9085)
    for value in range(256):
        _,_,_,before,video,_=base[7]
        before=bytearray(before)
        before[0x200:0x400]=rng.randbytes(512)
        before[0x7b],before[7],before[0x81]=value,value,value
        # Publication never services pending PPU work, irrespective of flags.
        for kind in (0,1):
            rows.append((f'publish-{kind}-{value}',kind,7,7,bytes(before),video,bytes([value,value^0xa5,value^0x5a])))
    for pattern in (0,0xf0,0xff):
        _,_,_,before,video,pads=base[7]
        before=bytearray(before)
        before[0x200:0x400]=bytes([pattern])*512
        rows.append((f'solid-{pattern}',1,7,7,bytes(before),video,pads))
    return rows


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    run(args,'oam-publish-bulk' if args.frame_bulk else 'oam-publish',SOURCES,FUNCTIONS,cases(Rom.read(source_rom())),
        ('tools/check_oam_publish.py','data/graphics-service-pointers.bin'),extra_flags=('-DSPY_RAM13=1','-DSPY_OAM_HOST_RESTORE=1') if args.frame_bulk else ())


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--frame-bulk',action='store_true')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
