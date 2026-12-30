#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
g1=(root/'tools/gen_iwad_map.py').read_text()
g2=(root/'tools/gen_runtime_map.py').read_text()

for needle in [
    'doom_bot_nav_next_sector', 'doom_bot_nav_portal', 'doom_bot_choose_pickup_goal',
    'bot_goal_ttl[bi]=90u', 'uint8_t *const parent=sBuffer',
    'DoomNavScratchFitsMode23', 'doom_ss_sector', 'doom_nav_offsets',
    'doom_check_walk_teleports', 'teleport_used_mask',
]:
    assert needle in s, needle
for g in (g1,g2):
    assert 'TELEPORT_SPECIALS' in g
    assert 'DoomTeleportTrigger' in g
    assert 'DoomNavEdge' in g
    assert 'nav_best' in g

expected={
    'doom_map_e1m1.h':(85,200,0),
    'doom_map_e1m3.h':(177,384,0),
    'doom_map_map01.h':(59,128,0),
    'doom_map_map07.h':(29,74,0),
}
for name,(secs,edges,teles) in expected.items():
    t=(root/'maps'/name).read_text()
    def macro(n):
        return int(re.search(rf'^#define {n}\s+(\d+)u',t,re.M).group(1))
    assert macro('DOOM_SECTOR_COUNT')==secs,(name,'sector')
    assert macro('DOOM_NAV_EDGE_COUNT')==edges,(name,'edge')
    assert macro('DOOM_TELEPORT_COUNT')==teles,(name,'teleport')
    assert 'doom_ss_sector' in t and 'doom_nav_offsets' in t and 'doom_nav_edges' in t

print('PASS: Pass21 teleport infrastructure and draw-buffer BFS bot portal navigation')
