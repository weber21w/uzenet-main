#!/usr/bin/env python3
"""Compare $F9DE directional action inhibition and timeout with original code.

This checks source state effects, not full work/NMI timing or gameplay integration.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from transition_vectors import cases
from check_transitions import SOURCES

FUNCTIONS=((0xf9de,'spy_inhibit_both_f9de',None),(0xf9ef,'spy_inhibit_step_f9ef',None),
           (0xfa08,'spy_inhibit_tick_fa08',None),(0xfa18,'spy_inhibit_trigger_fa18',None),
           (0xfa24,'spy_inhibit_mark_fa24',None),(0xfa2a,'spy_inhibit_direction_fa2a',None),
           (0xfa65,'spy_inhibit_clear_fa65',None))


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rom=Rom.read(source_rom());base=cases(rom)[0];rows=[]
    def add(name,kind,actor=0,patch=None):
        b=bytearray(base[4]);b[0x422]=1;b[0x442]=1
        for a in (0,32):b[a+0x26]=0;b[a+0x37]=0
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,0,bytes(b),base[5],base[6]))
    for kind in range(7):add(f'entry-{kind}',kind)
    for value in range(256):
        add(f'both-{value}',0,patch={0x422:value,0x442:value*73&255,0x26:value,0x46:value^255,
                                   0x25:value,0x45:value*73&255})
        for actor in (0,32):
            add(f'step-{actor}-{value}',1,actor,patch={actor+0x422:value,actor+0x26:value&1,actor+0x25:value})
            add(f'tick-{actor}-{value}',2,actor,patch={actor+0x422:value})
            add(f'direction-{actor}-{value}',5,actor,patch={actor+0x25:value})
            for busy in (0,1):add(f'clear-{actor}-{value}-{busy}',6,actor,
                                  patch={actor+0x422:value,actor+0x37:busy})
            add(f'active-{actor}-{value}',1,actor,patch={actor+0x1d:value,actor+0x26:1})
            add(f'busy-{actor}-{value}',1,actor,patch={actor+0x37:value,actor+0x26:1})
    for actor in (0,32):
        for busy in (0,1,26,27,28,128,255):add(f'trigger-{actor}-{busy}',3,actor,
                                              patch={actor+0x37:busy,actor+0x25:8})
    run(args,'action-inhibit',('src/action_inhibit.S',*SOURCES),FUNCTIONS,rows,
        ('tools/check_action_inhibit.py','tools/transition_vectors.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
