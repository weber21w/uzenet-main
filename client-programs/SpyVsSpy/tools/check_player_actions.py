#!/usr/bin/env python3
"""Compare native action buttons, item/map selection and $9AF8 with original code.

The reference executes 6502 instructions with explicit video-only waits, fade
callbacks and pad samples. Gameplay work/NMI/audio scheduling is excluded.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from menu_oracle import run
from player_action_vectors import cases

FUNCTIONS=((0x9af8,'spy_player_inputs_9af8',None),
           (0x86da,'spy_primary_both_86da',None),(0x86e9,'spy_primary_86e9',None,'a'),
           (0x8718,'spy_primary_press_8718',None),(0x8722,'spy_drop_mark_8722',None),
           (0x8739,'spy_secondary_both_8739',None),(0x8744,'spy_secondary_8744',None,'a'),
           (0x877c,'spy_secondary_press_877c',None),(0x8792,'spy_item_select_8792',None),
           (0x87c1,'spy_item_cycle_87c1',None),(0x8594,'spy_items_cleanup_8594',None),
           (0x859b,'spy_item_cleanup_859b',None),(0x85ae,'spy_item_discard_85ae',None),
           (0x85c0,'spy_item_discard_kind_85c0',None,'a'),(0xdd71,'spy_item_hud_clear_dd71',None))
SOURCES=('src/player_actions.S','src/player_update.S','src/audio_control.S','src/gameplay.S',
         'src/map_view.S','src/game_ui.S','src/world_items.S','src/interactions.S','src/direction.S',
         'src/room_data.S','src/room_draw.S','src/graphics.S','src/palettes.S','src/source_data.S',
         'src/ppu_tick.S','src/state_cache.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S',
         'tests/menu_call_fixture.S')


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    args.extra_waits=(0xdd7e,)
    run(args,'player-actions',SOURCES,FUNCTIONS,cases(Rom.read(source_rom())),
        ('tools/check_player_actions.py','tools/player_action_vectors.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
