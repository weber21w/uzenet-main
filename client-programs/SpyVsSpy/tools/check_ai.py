#!/usr/bin/env python3
"""Compare native computer-player engine with the original 6502 routines.

This is routine/state verification without full source-work/NMI/audio timing.
"""
import argparse
from pathlib import Path
import sys
from ai_oracle import run
from ai_vectors import cases
from check_item_interactions import SOURCES as BASE_SOURCES
from rom import Rom, source_rom

FUNCTIONS = (
 (0xf212,'spy_ai_both_f212',None),(0xf21d,'spy_ai_actor_f21d',None),
 (0xf277,'spy_ai_dispatch_f277',None),(0xf2c2,'spy_ai_shared_dispatch_f2c2',None),
 (0xf2da,'spy_ai_route_f2da',None),(0xf313,'spy_ai_phase_f313','a'),
 (0xf31d,'spy_ai_floor_route_f31d',None),(0xf339,'spy_ai_rotate_f339',None),
 (0xf35a,'spy_ai_reverse_f35a',None),(0xf368,'spy_ai_exit_route_f368',None),
 (0xf3d1,'spy_ai_object_query_f3d1','a'),(0xf3e1,'spy_ai_stairs_route_f3e1',None),
 (0xf3fe,'spy_ai_stairs_query_f3fe','a'),(0xf412,'spy_ai_visit_f412','a'),
 (0xf416,'spy_ai_visit_clear_f416','a'),(0xf41f,'spy_ai_visit_slot_f41f','a'),
 (0xf442,'spy_ai_room_index_f442','a'),(0xf452,'spy_ai_select_object_f452',None),
 (0xf48f,'spy_ai_next_object_f48f',None),(0xf493,'spy_ai_first_object_f493','a'),
 (0xf4ce,'spy_ai_choose_f4ce',None),(0xf54c,'spy_ai_wait_f54c',None),
 (0xf557,'spy_ai_item_f557',None),(0xf574,'spy_ai_object_f574',None),
 (0xf594,'spy_ai_move_f594',None),(0xf5ab,'spy_ai_axis_f5ab',None),
 (0xf5dd,'spy_ai_arrive_f5dd',None),(0xf6b3,'spy_ai_door_f6b3',None),
 (0xf6f1,'spy_ai_edge_f6f1',None),(0xf701,'spy_ai_center_f701',None),
 (0xf716,'spy_ai_stairs_f716',None),(0xf724,'spy_ai_other_expired_f724',None),
 (0xf751,'spy_ai_use_f751',None),(0xf75c,'spy_ai_stair_use_f75c',None),
 (0xf77e,'spy_ai_scan_f77e',None),(0xf7b1,'spy_ai_documents_f7b1',None),
 (0xf7c4,'spy_ai_patience_f7c4',None),(0xf7ea,'spy_ai_chase_f7ea',None),
 (0xf804,'spy_ai_other_f804','y'),(0xf811,'spy_ai_avoid_f811',None),
 (0xf86c,'spy_ai_avoid_direction_f86c','a','ay'),(0xf8a4,'spy_ai_copy_route_f8a4',None),
 (0xf8b6,'spy_ai_shared_move_f8b6',None),(0xf8c0,'spy_ai_shared_arrive_f8c0',None),
 (0xf9ab,'spy_ai_toggle_axis_f9ab',None),(0xf9b5,'spy_ai_idle_f9b5',None),
 (0xf9b6,'spy_ai_attack_wait_f9b6',None))
SOURCES = ('src/ai_player.S','src/combat.S',*BASE_SOURCES)


def family(kind):
    return 'navigation' if 4<=kind<=19 or kind==28 else 'control' if kind<24 or 29<=kind<=38 else 'movement'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[v for v in rows if family(v[1])==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'ai'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_ai.py','tools/ai_vectors.py','tools/ai_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','navigation','control','movement'),default='all')
    main(p.parse_args())
