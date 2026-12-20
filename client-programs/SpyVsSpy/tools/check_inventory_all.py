#!/usr/bin/env python3
"""Compare the unreferenced $856F inventory wrapper with original execution.

Checks both-player RAM/video effects, returned A and native ABI. Neither a
reachable caller nor source-work/NMI timing is inferred from a direct call.
"""
import argparse
from pathlib import Path
import sys
from check_transitions import SOURCES
from menu_oracle import run
from rom import Rom,source_rom
from transition_vectors import cases


def main(args):
    if args.py65_path:
        sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rom = Rom.read(source_rom())
    assert rom.prg[0x56f:0x57e] == bytes.fromhex('8a 48 a2 00 20 ae 85 a2 20 20 ae 85 68 aa 60')
    seed = next(row for row in cases(rom) if row[0] == 'entry-15')
    _,_,_,_,state,video,pads = seed
    inputs = []
    items = (0,1,2,3,4,5,6,7,8,11,12,13,14,255)
    for first in items:
        for second in items:
            before = bytearray(state)
            before[0x2a],before[0x4a] = first,second
            inputs.append((f'items-{first}-{second}',0,(first*73+second*17) & 255,0,bytes(before),video,pads))
    for actor in range(256):
        before = bytearray(state)
        before[0x2a] = before[0x4a] = 0
        inputs.append((f'returned-x-{actor}',0,actor,0,bytes(before),video,pads))
    run(args,'inventory-all',(*SOURCES,'src/inventory_all.S'),
        ((0x856f,'spy_inventory_discard_both_856f','a'),),inputs,
        ('tools/check_inventory_all.py','tools/transition_vectors.py','tools/transition_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
