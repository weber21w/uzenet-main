#!/usr/bin/env python3
"""Compare native door/lock/stair interactions with original ROM execution.

This checks source CPU/video effects and explicit wait/pad boundaries, not
the unfinished source-work clock or a complete native gameplay loop.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from mechanism_vectors import cases,STATE
from check_player_actions import SOURCES as PLAYER_SOURCES

FUNCTIONS=((0x8cff,'spy_door_toggle_8cff',None),(0x8d1d,'spy_lock_toggle_8d1d',None),
           (0xbf87,'spy_stair_toggle_bf87',None),(0xbfd2,'spy_stair_read_bfd2','a','a'),
           (0xfa47,'spy_action_request_fa47',None),(0xe33b,'spy_action_two_e33b',None),
           (0xe359,'spy_action_one_e359',None),(0xbf6c,'spy_stair_adjacent_bf6c',None),
           (0xbe1b,'spy_stairs_use_be1b',None),(0xbe22,'spy_stair_use_be22',None),
           (0xbe41,'spy_stair_upper_be41',None),(0xbee7,'spy_stair_lower_bee7',None),
           (0xbe5e,'spy_stair_dirty_clear_be5e',None),(0xbe65,'spy_stair_mark_be65',None),
           (0xbe6c,'spy_stair_index_toggle_be6c',None),(0xbe7f,'spy_stair_draw_upper_be7f',None),
           (0xbf04,'spy_stair_draw_lower_bf04',None),(0xbeb3,'spy_stair_other_lower_beb3',None),
           (0xbf38,'spy_stair_other_upper_bf38',None),(0xedde,'spy_mechanism_args_edde',None),
           (0x8be2,'spy_doors_use_8be2',None),(0x8bed,'spy_door_use_8bed',None),
           (0x8c2b,'spy_door_dirty_clear_8c2b',None),(0x8c32,'spy_door_flip_actor_8c32',None),
           (0x8c46,'spy_door_draw_actor_8c46',None),(0x8c90,'spy_door_view_8c90','a'),
           (0x8ca6,'spy_door_draw_other_8ca6',None),(0x8cc5,'spy_door_opposite_8cc5',None),
           (0xef66,'spy_locks_place_ef66',None),(0xef6d,'spy_lock_place_ef6d',None),
           (0xe0c8,'spy_lock_react_e0c8',None),(0xe0e2,'spy_lock_key_e0e2',None),
           (0xe0f5,'spy_lock_action_args_e0f5',None),(0xe110,'spy_lock_trap_e110',None),
           (0xe113,'spy_lock_switch_e113',None))
SOURCES=('src/mechanisms.S','src/stair_controls.S','src/door_controls.S',*PLAYER_SOURCES,'src/oam_publish.S')


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    inputs=cases(Rom.read(source_rom()))
    if args.suite!='all':inputs=[v for v in inputs if (v[1] in STATE)==(args.suite=='state')]
    args.extra_waits=(0xdd7e,)
    name='mechanisms'+('' if args.suite=='all' else '-'+args.suite)+('-baseline' if args.baseline else '')
    flags=() if args.baseline else ('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37')
    run(args,name,SOURCES,FUNCTIONS,inputs,
        ('tools/check_mechanisms.py','tools/mechanism_vectors.py','tools/mechanism_assets.py'),extra_flags=flags)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match');p.add_argument('--baseline',action='store_true')
    p.add_argument('--suite',choices=('all','state','render'),default='all')
    main(p.parse_args())
