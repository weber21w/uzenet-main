#!/usr/bin/env python3
"""Run native probes, initialization and room-entry code against original ROM."""
import argparse
from pathlib import Path
import sys
from interaction_vectors import cases
from rom import Rom, source_rom
from source_call_oracle import run

FUNCTIONS = (
    (0x975a,"spy_probe_xy_975a",None),(0x96f6,"spy_probe_record_96f6","a"),
    (0x96be,"spy_probe_player_96be","a"),(0x96b3,"spy_probe_players_96b3","a"),
    (0x98f5,"spy_object_facing_98f5",None),(0x9933,"spy_player_args_9933",None),
    (0x9990,"spy_players_clear_9990",None),(0x99a5,"spy_player_spawn_99a5",None),
    (0x9974,"spy_players_init_9974",None),(0x8d6e,"spy_room_adjacent_8d6e",0x0d),
    (0xcc84,"spy_room_cross_cc84",None),(0xccc9,"spy_room_respawn_ccc9",None),
    (0xcce4,"spy_room_stair_anim_cce4",None),(0xcc37,"spy_enter_room_cc37",None))


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    sources = ("src/interactions.S","src/room_data.S","src/room_draw.S","src/graphics.S","src/palettes.S",
               "src/source_data.S","src/ppu_tick.S","src/state_cache.S","src/storage_spi.S","src/storage_fat.S",
               "src/storage_load.S","src/direction.S","tests/source_call_fixture.S")
    inputs = cases(Rom.read(source_rom()))
    group = {"probes":{0,1,2,3},"state":set(range(4,13)),"render":{13}}
    if args.suite!="all": inputs=[row for row in inputs if row[1] in group[args.suite]]
    run(args,"interactions"+("" if args.suite=="all" else "-"+args.suite),sources,FUNCTIONS,inputs,
        ("tools/check_interactions.py","tools/interaction_vectors.py","tools/room_assets.py"))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator",required=True)
    p.add_argument("--packrom",required=True)
    p.add_argument("--kernel",required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix",default="avr-")
    p.add_argument("--limit",type=int)
    p.add_argument("--match")
    p.add_argument("--suite",choices=("all","probes","state","render"),default="all")
    main(p.parse_args())
