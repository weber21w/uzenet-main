#!/usr/bin/env python3
"""Verify the complete original intro timeout and held-Start suppression paths."""
import argparse
from pathlib import Path
import sys
from check_setup import FUNCTIONS,SOURCES
from rom import Rom,source_rom
from setup_oracle import run
from setup_vectors import cases


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    templates={kind:v for v in cases(Rom.read(source_rom()))[:28] for kind in (v[1],)}
    inputs=[]
    for kind in (25,21,19):
        _,_,actor,argument,before,video,_=templates[kind]
        for held in (False,True):
            state=bytearray(before)
            state[0x79b]=int(held)
            state[0xe2]=0
            inputs.append((f'full-timeout-{kind}-{int(held)}',kind,actor,argument,bytes(state),video,
                           bytes([0x10 if held else 0,0x53,0xa7])))
    run(args,'setup-timeout',SOURCES,FUNCTIONS,inputs,
        ('tools/check_setup.py','tools/setup_vectors.py','tools/check_setup_timeout.py'))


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
