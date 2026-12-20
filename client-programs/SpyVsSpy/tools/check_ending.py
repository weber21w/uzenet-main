#!/usr/bin/env python3
"""Verify original ending/score/noise state and presentation requests in AVR.

The work/presentation fixtures supply video-only poll/fade effects and direct
device samples. They do not implement production NMI/audio or elapsed timing.
"""
import argparse
from pathlib import Path
import sys
from ending_oracle import run
from ending_vectors import cases
from check_action_engine import SOURCES as BASE_SOURCES
from rom import Rom,source_rom

FUNCTIONS=((0xe7f1,'spy_ending_e7f1',None),(0xe849,'spy_ending_clear_e849',None),
 (0xe857,'spy_ending_sequence_e857',None),(0xe895,'spy_ending_swap_e895',None),
 (0xe89e,'spy_ending_phase_end_e89e',None),(0xe8ce,'spy_ending_position_e8ce',None),
 (0xe8f2,'spy_ending_takeoff_e8f2',None),(0xe91d,'spy_ending_phase_e91d',None),
 (0xe961,'spy_ending_animate_e961',None),(0xe9c9,'spy_ending_frame_wrap_e9c9',None),
 (0xe9d0,'spy_ending_frame_reset_e9d0',None),(0xe9da,'spy_ending_sound_e9da',None),
 (0xe9f5,'spy_ending_effect_e9f5',None),(0xea01,'spy_ending_motion_ea01','y'),
 (0xea27,'spy_ending_horizontal_ea27','y'),(0xea3d,'spy_ending_pair_ea3d','y'),
 (0xea64,'spy_ending_extra_ea64','y'),(0xeb4f,'spy_ending_background_eb4f',None),
 (0xebad,'spy_ending_row_pointer_ebad',None),(0xfbeb,'spy_ending_score_fbeb',None),
 (0xfbfa,'spy_ending_score_position_fbfa',None),(0xfc0e,'spy_ending_level_fc0e',None),
 (0xfc34,'spy_ending_time_fc34',None),(0xfc6e,'spy_ending_elapsed_fc6e',None),
 (0xfd1a,'spy_ending_text_fd1a',None),(0xfdc0,'spy_ending_button_fdc0',None),
 (0xfddb,'spy_ending_text_args_fddb',None,'a'),(0xfdf2,'spy_ending_header_fdf2',None),
 (0xff6f,'spy_ending_noise_start_ff6f',None),(0xff9e,'spy_ending_noise_tick_ff9e',None),
 (0xffb8,'spy_ending_noise_stop_ffb8',None),(0xffc1,'spy_ending_noise_shift_ffc1',None),
 (0xea82,'spy_ending_wait_ea82',None,'a'),
 (0x9a9a,'spy_gameplay_control_9a9a','continuation'),(0x9aa2,'spy_gameplay_pause_9aa2','continuation'),
 (0x9ace,'spy_gameplay_ending_9ace','continuation'),(0x9af3,'spy_gameplay_quit_9af3','continuation'))
SOURCES=('src/ending.S','src/gameplay_control.S','src/game_setup.S','src/sprite_producers.S','src/map_sprites.S',
 *(s for s in BASE_SOURCES if s!='tests/action_call_fixture.S'),'tests/ending_fixture.S')


def family(kind):return 'control' if kind>=33 else 'score' if 19<=kind<=27 else 'device' if kind>=28 or kind in (6,11,12) else 'animation'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[r for r in rows if family(r[1])==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'ending'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_ending.py','tools/ending_vectors.py','tools/ending_assets.py',
         'tests/menu_call_fixture.S','tests/ending_io_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','animation','score','device','control'),default='all')
    main(p.parse_args())
