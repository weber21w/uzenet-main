#!/usr/bin/env python3
"""Compare native scripts, motion inhibition and player overlap with the ROM.

This verifies state effects, data aliases and ABI. It does not implement the
main gameplay loop, original work/NMI timing or APU waveform output.
"""
import argparse
from pathlib import Path
import sys
from rom import Rom,source_rom
from source_call_oracle import run
from player_update_vectors import cases

FUNCTIONS=((0x8e38,'spy_scripts_8e38',None),(0x8e3f,'spy_script_start_8e3f',None),
           (0x8e68,'spy_script_step_8e68',None),(0x8eac,'spy_script_pointer_8eac',None),
           (0xa5ea,'spy_motion_inhibit_a5ea',None),(0xa5f1,'spy_motion_inhibit_a5f1',None),
           (0xf13c,'spy_players_overlap_f13c',None),(0xf145,'spy_player_overlap_f145',None),
           (0xf17a,'spy_candidate_overlap_f17a',None),(0xf191,'spy_overlap_bounds_f191',None),
           (0xf1ac,'spy_overlap_test_f1ac',None),(0xf1f9,'spy_overlap_reject_f1f9',None),
           (0x9bfa,'spy_music_idle_9bfa',None))
SOURCES=('src/player_update.S','src/audio_control.S','src/source_data.S','src/ppu_tick.S',
         'src/state_cache.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S',
         'tests/source_call_fixture.S')


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    run(args,'player-update',SOURCES,FUNCTIONS,cases(Rom.read(source_rom())),
        ('tools/check_player_update.py','tools/player_update_vectors.py','tools/player_assets.py'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
