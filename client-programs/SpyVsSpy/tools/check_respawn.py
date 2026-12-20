#!/usr/bin/env python3
"""Compare native individual clocks and death/respawn with original 6502 code.

Explicit video/pad boundaries are checked; full work/NMI/audio timing is excluded.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from check_transitions import SOURCES as TRANSITION_SOURCES
from respawn_vectors import cases

FUNCTIONS=((0x835f,'spy_clock_step_lower_835f',None),(0x83b3,'spy_clock_step_upper_83b3',None),
           (0xe119,'spy_death_both_e119',None),(0xe120,'spy_death_actor_e120',None),
           (0xe156,'spy_death_phase_e156',None),(0xe183,'spy_death_wait_e183',None),
           (0xe19b,'spy_death_penalty_e19b',None),(0xe1de,'spy_death_deadline_e1de',None),
           (0xe24b,'spy_death_clock_match_e24b',None),(0xe271,'spy_death_respawn_e271',None),
           (0xe2ee,'spy_death_same_room_e2ee',None),(0xe304,'spy_death_split_view_e304',None))
SOURCES=('src/timer_steps.S','src/respawn.S',*TRANSITION_SOURCES)


def family(kind):return 'clocks' if kind in (0,1,7,8,10) else 'flow'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[v for v in rows if family(v[1])==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'respawn'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_respawn.py','tools/respawn_vectors.py','tools/respawn_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','clocks','flow'),default='all')
    main(p.parse_args())
