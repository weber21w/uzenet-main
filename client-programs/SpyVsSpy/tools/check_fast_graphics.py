#!/usr/bin/env python3
"""Check buffered OAM routing across complete menus and native game setup."""
import argparse
from pathlib import Path
import sys
from check_menu import FUNCTIONS as MENU_FUNCTIONS,SOURCES
from check_setup import FUNCTIONS as SETUP_FUNCTIONS
from menu_vectors import cases as menu_cases
from setup_vectors import cases as setup_cases
from menu_oracle import run
from rom import Rom,source_rom


def inputs(rom):
    rows=[v for v in menu_cases(rom) if v[1] in (0,1)]
    setup=setup_cases(rom)
    for v in setup:
        label,kind,actor,argument,before,video,pads=v
        if label.startswith('entry-') or label.startswith('full-init-'):
            rows.append(('wrapped-'+label,kind+len(MENU_FUNCTIONS),actor,argument,before,video,pads))
    for kind in (25,21,19):
        label,_,actor,argument,before,video,pads=setup[kind]
        for held in (False,True):
            state=bytearray(before)
            state[0x79b],state[0xe2]=int(held),0
            rows.append((f'wrapped-timeout-{kind}-{held}',kind+len(MENU_FUNCTIONS),actor,argument,
                         bytes(state),video,bytes([16 if held else 0,0x53,0xa7])))
    return rows


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    run(args,'fast-graphics',('src/oam_publish.S',*SOURCES),MENU_FUNCTIONS+SETUP_FUNCTIONS,
        inputs(Rom.read(source_rom())),('tools/check_fast_graphics.py','tools/menu_vectors.py','tools/setup_vectors.py',
        'tools/check_menu.py','tools/check_setup.py','data/graphics-service-pointers.bin'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
