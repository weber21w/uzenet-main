#!/usr/bin/env python3
"""Original options menu, mode/level controls and audio initialization versus AVR."""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from menu_vectors import cases
from check_setup import SOURCES as SETUP_SOURCES

FUNCTIONS=(
    (0xe56e,'spy_options_menu_e56e',None),(0xe5ab,'spy_options_loop_e5ab',None),
    (0xe5fb,'spy_options_labels_e5fb',None),(0xfd3f,'spy_options_help_fd3f',None),
    (0xe6a4,'spy_mode_up_e6a4',None),(0xe6b4,'spy_mode_down_e6b4',None),
    (0xe6c4,'spy_mode_cursor_e6c4',None),(0xe6e1,'spy_mode_cycle_e6e1',None),
    (0xe703,'spy_level_up_e703',None),(0xe713,'spy_level_down_e713',None),
    (0xe723,'spy_level_sprites_e723',None),(0x9a29,'spy_player_modes_9a29',None),
    (0xfae8,'spy_ai_objectives_fae8',None),(0xcd33,'spy_music_start_cd33',None,'a'),
    (0xcd3d,'spy_effect_start_cd3d',None,'a'))
SOURCES=('src/options_menu.S','src/audio_control.S',*SETUP_SOURCES[:-1],'tests/menu_call_fixture.S')


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    inputs=cases(Rom.read(source_rom()))
    if args.suite!='all':
        groups={'state':{4,5,8,9,11,12,13,14},'render':{2,3,6,7,10},'menu':{0,1}}
        inputs=[v for v in inputs if v[1] in groups[args.suite]]
    run(args,'menu'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,inputs,
        ('tools/check_menu.py','tools/menu_vectors.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--suite',choices=('all','state','render','menu'),default='all')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
