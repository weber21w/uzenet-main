#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
g=(root/'tools/gen_iwad_map.py').read_text()
m=(root/'default'/'Makefile').read_text()
r=(root/'doom_runtime_map.h').read_text()
a=(root/'UzeDukeSounds.c').read_text()

# Pass 23 SFX must compile on AVR even when uzebox.h does not expose NULL.
assert '#include <stddef.h>' in a

# Spawn selection is deterministic farthest-of-original-DM-starts.
for needle in ['best_min_dist','farthest away','min_dist>best_min_dist']:
    assert needle in s,needle

# Bots understand existing mover trigger tables rather than random stuck-use.
for needle in ['doom_bot_find_door_trigger','doom_bot_find_lift_trigger','doom_bot_route_goal',
               'DOOM_BOT_MECH_USE','DOOM_BOT_MECH_WALK','DOOM_BOT_MECH_SHOOT',
               'doom_door_shoot_groups','doom_check_shoot_doors']:
    assert needle in s,needle

# New classic actions needed by E1M2/MAP32.
assert 'TAG_DOOR_STAY_SHOOT_SPECIALS = {46}' in g
assert 'TAG_DOOR_STAY_WALK_SPECIALS = {2, 86, 109}' in g
assert 'door_shoot_groups' in g

expected={
 'doom_map_e1m2.h': {'DOOM_SSECTOR_COUNT':448,'DOOM_DOOR_COUNT':13,'DOOM_DOOR_SHOOT_GROUP_COUNT':1,
                      'DOOM_LIFT_COUNT':5,'DOOM_PICKUP_COUNT':70,'DOOM_SECTOR_COUNT':200,'DOOM_DM_START_COUNT':10},
 'doom_map_map32.h':{'DOOM_SSECTOR_COUNT':91,'DOOM_DOOR_COUNT':9,'DOOM_DOOR_WALK_GROUP_COUNT':1,
                      'DOOM_LIFT_COUNT':0,'DOOM_PICKUP_COUNT':39,'DOOM_SECTOR_COUNT':20,'DOOM_DM_START_COUNT':5},
}
for name,vals in expected.items():
    t=(root/'maps'/name).read_text()
    for macro,want in vals.items():
        got=int(re.search(rf'^#define {macro}\s+(\d+)u',t,re.M).group(1))
        assert got==want,(name,macro,got,want)

# E1M2 special 46 is a shoot-open-stay group; MAP32 special 109 is walk-open-stay.
assert '{136u,84u,0x0800u}' in (root/'maps/doom_map_e1m2.h').read_text()
assert '{117u,122u,0x0100u}' in (root/'maps/doom_map_map32.h').read_text()

for needle in ['DOOM_MAP_E1M2','DOOM_MAP_E3M8','DOOM_MAP_MAP32','doom_map_e1m2.h','doom_map_e3m8.h','doom_map_map32.h']:
    assert needle in r,needle
for needle in ['E3M8_WAD ?= ../iwads/DOOM.WAD','MAP=E1M2','MAP=E3M8','MAP=MAP32','registered/Ultimate Doom IWAD']:
    assert needle in m,needle

print('PASS: Pass25 SFX build fix, mechanism-aware bots, farthest spawns, E1M2/MAP32 and external E3M8 target')
