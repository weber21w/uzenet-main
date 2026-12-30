#!/usr/bin/env python3
from pathlib import Path
import re

root=Path(__file__).resolve().parents[1]
expected={
    'doom_map_e1m1.h': (2,20,5),
    'doom_map_e1m3.h': (6,61,9),
    'doom_map_map01.h': (1,17,4),
    'doom_map_map07.h': (0,43,6),
}

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+([^\s/]+)', text, re.M)
    if not m: raise AssertionError(f'missing {name}')
    return int(m.group(1).rstrip('uU'),0)

for name,(lifts,pickups,dm) in expected.items():
    text=(root/'maps'/name).read_text()
    assert macro(text,'DOOM_LIFT_COUNT')==lifts,(name,'lifts')
    assert macro(text,'DOOM_PICKUP_COUNT')==pickups,(name,'pickups')
    assert macro(text,'DOOM_DM_START_COUNT')==dm,(name,'dm')
    assert 'doom_ss_mover_hurt' in text
    # High nibble can encode at most seven lift IDs plus side bit.
    assert lifts <= 7
    if lifts:
        assert 'doom_lifts[' in text
        assert 'doom_lift_triggers' in text
    assert 'doom_pickups[' in text

src=(root/'UzeDuke.c').read_text()
for needle in [
    'doom_update_lifts()', 'doom_check_walk_lifts', 'doom_use_world_player',
    'doom_check_pickups(slot)', 'doom_update_pickups()', 'doom_render_pickup_outline',
    'DOOM_PICKUP_RESPAWN_SECONDS 15u', 'DOOM_PICKUP_RENDER_MAX 6u',
    'DOOM_START_SHELLS 12u', 'doom_next_owned_weapon',
]:
    assert needle in src, needle
assert 'DOOM_MAX_SHELLS 50u' in src
assert 'DOOM_MAX_ROCKETS 20u' in src
assert 'DOOM_MAX_CELLS 100u' in src
print('PASS: Pass16 lift/pickup map metadata and runtime integration')

sl=(root/'SerialLink.c').read_text()
ws=(root/'NetworkWorkspace.h').read_text()
assert '__attribute__((packed, may_alias)) SerialLinkState' in sl
assert '#define NETWORK_WORKSPACE_SIZE 134U' in ws
assert '#define NETWORK_WORKSPACE_SIZE 118U' not in ws
print('PASS: Pass16a SerialLink workspace/alias fix')
