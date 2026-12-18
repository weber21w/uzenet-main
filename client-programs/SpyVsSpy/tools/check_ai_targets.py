#!/usr/bin/env python3
"""Verify byte-valued map-derived room targets, their consumption and AI choice.

Original DAF9 builds two 35-byte target planes from the six world-item planes.
This routine check supplies every possible cached target byte without NMI.
"""
import argparse
from pathlib import Path
import sys
from ai_oracle import run
from ai_vectors import cases
from check_ai import FUNCTIONS, SOURCES
from rom import Rom, source_rom


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    base=cases(Rom.read(source_rom()))[0];rows=[]
    for actor in (0,32):
        slot=0x513+base[4][actor+0x22]+7*base[4][actor+0x23]+(35 if actor else 0)
        for value in range(256):
            for kind in (13,14,20):
                before=bytearray(base[4]);before[slot]=value
                rows.append((f'target-{actor}-{value}-{kind}',kind,actor,0,bytes(before),base[5],base[6]))
    args.extra_waits=(0xdd7e,)
    run(args,'ai-targets',SOURCES,FUNCTIONS,rows,
        ('tools/check_ai.py','tools/check_ai_targets.py','tools/ai_vectors.py','tools/ai_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
