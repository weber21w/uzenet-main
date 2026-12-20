#!/usr/bin/env python3
"""Compare native item/trap/object/exit effects with original 6502 execution.

Explicit video/pad boundaries are checked, excluding full work/NMI/audio timing.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from check_transitions import SOURCES as TRANSITION_SOURCES
from item_interaction_vectors import cases

FUNCTIONS=((0xdcd3,'spy_item_interact_dcd3',None),(0xdd05,'spy_item_case_dd05',None),
           (0xdd1a,'spy_item_special_dd1a',None,'a'),(0xdd4d,'spy_item_held_dd4d',None,'a'),
           (0xdd83,'spy_item_exchange_dd83',None),(0xdd9c,'spy_item_case_merge_dd9c',None),
           (0xdda2,'spy_item_case_hud_dda2',None),(0xdda6,'spy_item_document_hud_dda6',None),
           (0xde2b,'spy_item_trigger_de2b',None),(0xde43,'spy_item_apply_trap_de43',None),
           (0xde73,'spy_item_trap_action_de73',None,'a'),(0xde96,'spy_item_disarm_seven_de96',None),
           (0xdea3,'spy_item_disarm_six_dea3',None),(0xdeb0,'spy_item_disarm_deb0',None),
           (0xdff4,'spy_objects_use_dff4',None),(0xdfff,'spy_object_use_dfff',None),
           (0xe041,'spy_object_bit_e041','a','a'),(0x9b32,'spy_object_stage_9b32',None),
           (0xe74b,'spy_exit_rectangle_e74b','a'),(0xe76b,'spy_exits_use_e76b',None),
           (0xe772,'spy_exit_use_e772',None),(0xe7aa,'spy_exit_denied_e7aa',None),
           (0xe7d6,'spy_exit_case_e7d6',None),(0x9b25,'spy_mechanism_stage_9b25',None))
SOURCES=('src/item_interactions.S','src/exit_controls.S',*TRANSITION_SOURCES)


def family(kind):return 'items' if kind<14 else 'objects' if kind<18 else 'exit'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[v for v in rows if family(v[1])==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'item-interactions'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_item_interactions.py','tools/item_interaction_vectors.py','tools/item_interaction_assets.py'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','items','objects','exit'),default='all')
    main(p.parse_args())
