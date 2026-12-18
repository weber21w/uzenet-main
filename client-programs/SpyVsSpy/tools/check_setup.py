#!/usr/bin/env python3
"""Compare full native setup, map views and HUD with original ROM execution."""
import argparse
from pathlib import Path
import sys
from rom import Rom, source_rom
from setup_oracle import run
from setup_vectors import cases

FUNCTIONS=(
    (0x826d,'spy_view_clear_upper_826d',None),(0x8274,'spy_view_clear_lower_8274',None),
    (0x829a,'spy_view_delay_829a',None),(0xdad1,'spy_map_view_dad1',None),
    (0xdb28,'spy_map_background_db28',None),(0xdb62,'spy_map_caption_db62',None),
    (0xdb92,'spy_map_cell_db92',None),(0x87d9,'spy_map_enter_87d9',None),
    (0x87ef,'spy_map_leave_87ef',None),
    (0x818a,'spy_ui_base_818a',None),(0x8229,'spy_ui_init_8229',None),
    (0x8241,'spy_ui_label_8241',None),(0x82a3,'spy_hud_clear_lower_82a3',None),
    (0x82aa,'spy_hud_clear_upper_82aa',None),(0x882b,'spy_health_bar_882b',None),
    (0x886b,'spy_health_text_886b',None),(0x8890,'spy_health_init_8890',None),
    (0x88b7,'spy_documents_upper_88b7',None),(0x88bc,'spy_documents_lower_88bc',None),
    (0x84f3,'spy_game_init_84f3',None),(0x8560,'spy_rooms_init_8560',None),
    (0xfb1b,'spy_level_intro_fb1b',None),(0xfb6f,'spy_level_text_fb6f',None),
    (0xfb8e,'spy_level_text_fb8e',None),(0xfbab,'spy_level_text_fbab',None),
    (0xfbc1,'spy_level_wait_fbc1',None),(0x82e7,'spy_clock_hud_init_82e7',None),
    (0xe663,'spy_pad_edge_e663','a'))
SOURCES=('src/map_view.S','src/game_ui.S','src/game_setup.S','src/gameplay.S','src/world_items.S',
         'src/interactions.S','src/room_data.S','src/room_draw.S','src/graphics.S','src/palettes.S',
         'src/source_data.S','src/ppu_tick.S','src/state_cache.S','src/storage_spi.S','src/storage_fat.S',
         'src/storage_load.S','src/direction.S','tests/setup_call_fixture.S')


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    inputs=cases(Rom.read(source_rom()))
    if args.suite!='all':
        groups={'maps':set(range(9)),'hud':set(range(9,19)),'setup':set(range(19,28))}
        inputs=[v for v in inputs if v[1] in groups[args.suite]]
    run(args,'setup'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,inputs,
        ('tools/check_setup.py','tools/setup_vectors.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--suite',choices=('all','maps','hud','setup'),default='all')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
