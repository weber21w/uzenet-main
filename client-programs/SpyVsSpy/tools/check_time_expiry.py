#!/usr/bin/env python3
"""Compare native time-expiry flow and complete 9B39 stage with original ROM.

F11D is native instruction-accounted work. The test clock records each
instruction boundary; source NMI/audio progression is not implemented here.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom, source_rom
from time_expiry_oracle import run
from check_action_engine import SOURCES as ACTION_SOURCES
from time_expiry_vectors import cases

FUNCTIONS = ((0xefe6,'spy_expiry_both_efe6',None), (0xeffd,'spy_expiry_mark_effd',None),
 (0xf020,'spy_expiry_remove_f020',None), (0xf064,'spy_expiry_tick_f064',None),
 (0xf08f,'spy_expiry_mode_f08f',None), (0xf09a,'spy_expiry_end_f09a',None),
 (0xf0a6,'spy_expiry_finish_f0a6',None), (0xf0ab,'spy_expiry_caption_f0ab',None),
 (0xf0e3,'spy_expiry_other_done_f0e3',None), (0xf0f9,'spy_expiry_end_caption_f0f9',None),
 (0xf11d,'spy_expiry_delay_f11d',None), (0x9b39,'spy_gameplay_stage_9b39',None))
SOURCES = ('src/time_expiry.S','src/gameplay_stage.S','src/combat.S','src/action_inhibit.S',
 'src/sprite_producers.S','src/map_sprites.S',
 'src/timer_steps.S','src/respawn.S',
 *(s for s in ACTION_SOURCES if s != 'tests/action_call_fixture.S'),'tests/time_expiry_fixture.S')


def family(kind): return 'stage' if kind==11 else 'work' if kind in (3,4,5,8,10) else 'flow'


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows = cases(Rom.read(source_rom()))
    if args.suite != 'all': rows = [v for v in rows if family(v[1])==args.suite]
    args.extra_waits = (0xdd7e,)
    run(args,'time-expiry'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_time_expiry.py','tools/time_expiry_vectors.py','tools/time_expiry_assets.py',
         'tests/menu_call_fixture.S','tests/action_call_fixture.S','tests/action_io_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','flow','work','stage'),default='all')
    main(p.parse_args())
