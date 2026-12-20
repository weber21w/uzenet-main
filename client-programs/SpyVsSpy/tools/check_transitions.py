#!/usr/bin/env python3
"""Compare native room effects and room/floor transitions with original code.

Explicit service waits/fades and controller samples are matched. This is not
the unfinished source-work/NMI/audio scheduler or a complete gameplay replay.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from transition_vectors import cases
from check_mechanisms import SOURCES as MECHANISM_SOURCES

FUNCTIONS=((0xed6d,'spy_poison_both_ed6d',None),(0xed84,'spy_poison_use_ed84',None),
           (0xedac,'spy_poison_mark_edac',None),(0xedbe,'spy_poison_index_edbe',None),
           (0xedeb,'spy_poison_enter_edeb',None),(0xee11,'spy_poison_consume_ee11',None),
           (0xee18,'spy_poison_inactive_ee18',None),(0xee1f,'spy_poison_test_ee1f',None),
           (0xee30,'spy_poison_start_ee30',None),(0xee43,'spy_poison_clear_room_ee43',None),
           (0xee58,'spy_poison_tick_ee58',None),(0xee80,'spy_poison_sound_ee80',None),
           (0xee8d,'spy_poison_expire_ee8d',None),(0xeec9,'spy_poison_motion_eec9',None),
           (0xeee2,'spy_poison_leave_eee2',None),
           (0x857e,'spy_inventory_transition_857e',None),(0x858d,'spy_inventory_keep_case_858d',None),
           (0xcc46,'spy_room_shared_enter_cc46',None),(0xcc4b,'spy_view_join_cc4b',None),
           (0xcc62,'spy_view_reconcile_cc62',None),(0xcc77,'spy_view_toggle_cc77',None),
           (0x9877,'spy_rooms_step_9877',None),(0x9882,'spy_room_step_9882',None),
           (0x98cf,'spy_room_separate_98cf',None),(0x98dd,'spy_room_shared_98dd',None),
           (0x9b19,'spy_transition_stage_9b19',None),
           (0xe377,'spy_floors_step_e377',None),(0xe38b,'spy_floor_detect_e38b',None),
           (0xe3d7,'spy_floor_room_e3d7',None),(0xe3e2,'spy_floor_up_gate_e3e2',None),
           (0xe408,'spy_floor_down_gate_e408',None),(0xe42d,'spy_floor_left_e42d',None),
           (0xe439,'spy_floor_right_e439',None),(0xe441,'spy_floor_top_e441',None),
           (0xe449,'spy_floor_bottom_e449',None),(0xe46d,'spy_floor_start_up_e46d',None),
           (0xe483,'spy_floor_start_down_e483',None),(0xe4bb,'spy_floor_finish_e4bb',None),
           (0xe4d2,'spy_floor_up_complete_e4d2',None),(0xe505,'spy_floor_publish_e505',None,'a'),
           (0xe542,'spy_floor_down_complete_e542',None),(0xe559,'spy_floor_redraw_upper_e559',None),
           (0xe55f,'spy_floor_redraw_lower_e55f',None))
SOURCES=('src/poison_effects.S','src/room_transitions.S','src/floor_transitions.S',*MECHANISM_SOURCES)


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    inputs=cases(Rom.read(source_rom()))
    if args.suite!='all':inputs=[v for v in inputs if (v[1]<15)==(args.suite=='poison')]
    args.extra_waits=(0xdd7e,)
    run(args,'transitions'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,inputs,
        ('tools/check_transitions.py','tools/transition_vectors.py','tools/transition_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','poison','world'),default='all')
    main(p.parse_args())
