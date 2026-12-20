#!/usr/bin/env python3
"""Check the native input/action stage through the production OAM publisher."""
import argparse
from pathlib import Path
import sys
from check_player_actions import FUNCTIONS,SOURCES
from player_action_vectors import cases
from menu_oracle import run
from rom import Rom,source_rom


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    args.extra_waits=(0xdd7e,)
    run(args,'player-actions-fast',(*SOURCES,'src/oam_publish.S'),FUNCTIONS,cases(Rom.read(source_rom())),
        ('tools/check_player_actions.py','tools/check_player_actions_fast.py','tools/player_action_vectors.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
