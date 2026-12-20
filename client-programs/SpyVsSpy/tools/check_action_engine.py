#!/usr/bin/env python3
"""Compare native action engine and ordered direct-device I/O with original code.

APU status values are explicit external inputs. Waveforms, hardware APU length
counters and full work/NMI timing are outside this routine-only contract.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from action_oracle import run
from check_transitions import SOURCES as BASE_SOURCES
from action_vectors import cases

FUNCTIONS=((0xa333,'spy_actions_both_a333',None),
 (0xa340,'spy_action_upper_a340',None),(0xa425,'spy_action_lower_a425',None),
 (0xa368,'spy_action_chain_upper_a368',None),(0xa44d,'spy_action_chain_lower_a44d',None),
 (0xa39d,'spy_action_finish_upper_a39d',None),(0xa482,'spy_action_finish_lower_a482',None),
 (0xa3aa,'spy_action_cache_upper_a3aa',None),(0xa48f,'spy_action_cache_lower_a48f',None),
 (0xa3c0,'spy_action_script_upper_a3c0',None),(0xa4a5,'spy_action_script_lower_a4a5',None),
 (0xa3d3,'spy_action_record_upper_a3d3',None),(0xa4b8,'spy_action_record_lower_a4b8',None),
 (0xa3e1,'spy_action_copy_upper_a3e1',None),(0xa4c6,'spy_action_copy_lower_a4c6',None),
 (0xa3f2,'spy_action_sound_upper_a3f2',None),(0xa4d7,'spy_action_sound_lower_a4d7',None),
 (0xa50a,'spy_action_advance_upper_a50a',None),(0xa57a,'spy_action_advance_lower_a57a',None),
 (0xa536,'spy_action_move_upper_a536',None),(0xa5a6,'spy_action_move_lower_a5a6',None),
 (0xa54b,'spy_action_save_upper_a54b',None),(0xa5bb,'spy_action_save_lower_a5bb',None),
 (0xa554,'spy_action_dx_upper_a554',None),(0xa5c4,'spy_action_dx_lower_a5c4',None),
 (0xa55c,'spy_action_dy_upper_a55c',None),(0xa5cc,'spy_action_dy_lower_a5cc',None),
 (0xda5c,'spy_boundary_actor_da5c',None),
 (0xd145,'spy_direct_audio_d145',None,'a'),(0xd196,'spy_direct_audio_dispatch_d196',None),
 (0xd1c1,'spy_direct_noise_d1c1',None),(0xd1e5,'spy_direct_pulse_d1e5',None),
 (0xd210,'spy_direct_guard_d210',None),(0xd21c,'spy_direct_byte_d21c','a'))
SOURCES=('src/action_engine.S','src/direct_audio.S',
         *(s for s in BASE_SOURCES if s!='tests/menu_call_fixture.S'),'tests/action_call_fixture.S')


def family(kind):return 'io' if kind>=28 or kind in (15,16) else 'motion' if kind in range(17,28) else 'engine'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[v for v in rows if family(v[1])==args.suite]
    run(args,'action-engine'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_action_engine.py','tools/action_vectors.py','tools/action_assets.py',
         'tests/menu_call_fixture.S','tests/action_io_fixture.S'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','engine','motion','io'),default='all')
    main(p.parse_args())
