#!/usr/bin/env python3
"""Compare source status-sprite CPU/OAM/video effects, excluding full NMI timing."""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from check_transitions import SOURCES
from status_vectors import cases

FUNCTIONS=((0xc914,'spy_status_held_both_c914',None),(0xc91b,'spy_status_held_c91b',None),
           (0xc951,'spy_status_y_c951','a','a'),(0xef23,'spy_status_overlay_both_ef23',None),
           (0xef2a,'spy_status_overlay_ef2a',None),(0xfa76,'spy_status_exit_both_fa76',None),
           (0xfa7d,'spy_status_exit_fa7d',None))


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    args.extra_waits=(0xdd7e,)
    run(args,'status-sprites',('src/status_sprites.S',*SOURCES),FUNCTIONS,cases(Rom.read(source_rom())),
        ('tools/check_status_sprites.py','tools/status_vectors.py','tools/status_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
