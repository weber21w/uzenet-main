#!/usr/bin/env python3
"""Compare native combat/damage CPU/video effects with original 6502 code.

Explicit video/pad callbacks are checked; full source-work/NMI/audio timing is excluded.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from check_transitions import SOURCES as TRANSITION_SOURCES
from combat_vectors import cases

FUNCTIONS=((0xa606,'spy_combat_both_a606',None),(0xa60d,'spy_combat_actor_a60d',None),
           (0xa621,'spy_combat_start_a621',None),(0xa649,'spy_combat_side_a649',None),
           (0xa66f,'spy_combat_bare_a66f',None),(0xa685,'spy_combat_weapon15_a685',None),
           (0xa69b,'spy_combat_weapon14_a69b',None),(0xa6b1,'spy_combat_request_a6b1',None),
           (0xa6b7,'spy_combat_hit_a6b7',None),(0xa6eb,'spy_combat_vertical_a6eb',None),
           (0xa709,'spy_combat_reach_a709',None),(0xa730,'spy_combat_horizontal_a730',None),
           (0xa749,'spy_combat_hurt_a749',None),(0xa785,'spy_combat_recoil_a785',None),
           (0xa793,'spy_combat_reset_a793',None),(0xa7a2,'spy_combat_damage_a7a2',None),
           (0xa7e0,'spy_combat_amount_a7e0',None),(0xa803,'spy_combat_phase_a803',None),
           (0xa80d,'spy_combat_arm_a80d',None),(0xa828,'spy_combat_strike_a828',None),
           (0xa841,'spy_combat_release_a841',None),(0xa858,'spy_combat_knockout_a858',None))
SOURCES=('src/combat.S',*TRANSITION_SOURCES)


def family(kind):
    return 'geometry' if kind in (3,8,9,10,11) else 'damage' if kind in (12,13,14,15,16,21) else 'control'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[v for v in rows if family(v[1])==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'combat'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_combat.py','tools/combat_vectors.py','tools/combat_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','geometry','control','damage'),default='all')
    main(p.parse_args())
