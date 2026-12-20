#!/usr/bin/env python3
"""Compare original placement, hidden-item state and release rules with native AVR."""
import argparse
from pathlib import Path
import sys
from rom import Rom, source_rom
from source_call_oracle import run
from world_item_vectors import cases

FUNCTIONS = (
    (0x843a,'spy_world_seed_843a',None),
    (0xddd5,'spy_item_store_ddd5',None),(0xddd2,'spy_item_store_twice_ddd2',None),
    (0xddff,'spy_item_clear_ddff',None),(0xde14,'spy_item_untrap_de14',None),
    (0xddb2,'spy_item_trap_ddb2',None),(0xdeb7,'spy_item_dirty_deb7',None),
    (0xdeca,'spy_inventory_add_deca',None),(0xdef3,'spy_item_read_def3','a'),
    (0xdeed,'spy_item_read_deed','a'),(0xdf72,'spy_item_react_df72',None),
    (0xdf67,'spy_items_react_df67',None),(0x85ea,'spy_item_drop_85ea',None),
    (0xdfa0,'spy_item_erase_dfa0',None),(0xdfb9,'spy_item_release_dfb9',None),
    (0xdfb2,'spy_items_release_dfb2',None))


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    sources = ('src/world_items.S','src/room_data.S','src/room_draw.S','src/graphics.S','src/palettes.S',
               'src/source_data.S','src/ppu_tick.S','src/state_cache.S','src/storage_spi.S','src/storage_fat.S',
               'src/storage_load.S','src/direction.S','tests/source_call_fixture.S')
    inputs = cases(Rom.read(source_rom()))
    if args.suite != 'all': inputs = [v for v in inputs if (v[1] >= 13) == (args.suite == 'render')]
    run(args,'world-items'+('' if args.suite == 'all' else '-'+args.suite),sources,FUNCTIONS,inputs,
        ('tools/check_world_items.py','tools/world_item_vectors.py','tools/world_assets.py'))


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    p.add_argument('--suite',choices=('all','state','render'),default='all')
    main(p.parse_args())
