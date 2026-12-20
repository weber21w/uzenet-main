#!/usr/bin/env python3
"""Compare full $9B0C movement/probe/flag/overlap stage with original code.

This is a source state-stage comparison, not a complete simulation-frame or NMI test.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from transition_vectors import cases
from check_transitions import SOURCES

FUNCTIONS=((0xa564,'spy_room_flag_upper_a564',None),(0xa5d4,'spy_room_flag_lower_a5d4',None),
           (0xa5fc,'spy_room_flags_a5fc',None),(0x9b0c,'spy_movement_stage_9b0c',None))


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rom=Rom.read(source_rom());base=cases(rom)[0];rows=[]
    def add(name,kind,patch):
        before=bytearray(base[4])
        for p,v in patch.items():before[p]=v
        rows.append((name,kind,0,0,bytes(before),base[5],base[6]))
    for kind in range(4):add(f'entry-{kind}',kind,{})
    for value in range(256):
        add(f'upper-{value}',0,{0x9d:value,0x1d:255,0x3d:255})
        add(f'lower-{value}',1,{0x9e:value,0x1d:255,0x3d:255})
        add(f'both-{value}',2,{0x9d:value,0x9e:value*73&255,0x1d:value,0x3d:value^255})
        for view in (0,1,2):
            add(f'stage-{value}-{view}',3,{0x1e:value,0x1f:value*73&255,0x3e:value^255,
                0x3f:96,0x8b:view,0x25:0x28,0x45:0x21,0x9d:value,0x9e:value*73&255})
    run(args,'movement-stage',('src/movement_stage.S',*SOURCES),FUNCTIONS,rows,
        ('tools/check_movement_stage.py','tools/transition_vectors.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
