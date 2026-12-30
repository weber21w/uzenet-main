#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
g=(root/'tools/gen_iwad_map.py').read_text()
h=(root/'maps/doom_map_map01.h').read_text()

# Runtime: permanent doors stop at the open ceiling and tagged groups can be
# activated by USE or line crossing without a new SRAM thinker array.
for needle in [
    '#ifndef DOOM_DOOR_STAY_MASK',
    'static void doom_open_doors_mask(uint16_t mask)',
    'DOOM_DOOR_STAY_MASK&((uint16_t)1u<<i)',
    'doom_door_use_groups[i].mask',
    'doom_door_walk_groups[i].mask',
    'doom_check_walk_doors(oldx,oldy,newx,newy);',
]:
    assert needle in s,needle

# Generator knows the exact MAP01 classic subset.
for needle in [
    'TAG_DOOR_STAY_WALK_SPECIALS = {2, 86',
    'TAG_DOOR_STAY_USE_SPECIALS = {61, 103}',
    'LOWER_STAY_USE_SPECIALS = {102}',
    'Vanilla type 102: S1 lower floor to highest surrounding floor.',
    'exact_tagged_doors=(len(exact_door_secs)<=15)',
]:
    assert needle in g,needle

# MAP01 WAD-derived compact result. Door IDs: 0=sec22, 1=29, 2=31,
# 3=37, 4=42, 5=55, 6=58. Stay-open bits are 0,2,4,5,6.
assert '#define DOOM_DOOR_COUNT 7u' in h
assert '#define DOOM_DOOR_TRIGGER_COUNT 6u' in h
assert '#define DOOM_DOOR_USE_GROUP_COUNT 2u' in h
assert '#define DOOM_DOOR_WALK_GROUP_COUNT 1u' in h
assert '#define DOOM_DOOR_STAY_MASK 0x0075u' in h
assert '#define DOOM_LIFT_COUNT 5u' in h
assert '#define DOOM_LIFT_TRIGGER_COUNT 2u' in h
# Type 103 tag 2 -> door sector 31 (bit 2), tag 4 -> sector 42 (bit 4).
assert '{5u,6u,0x0004u}' in h
assert '{73u,74u,0x0010u}' in h
# Type 2 tag 6 -> sector 58 (bit 6), walk-over and stay open.
assert '{210u,207u,0x0040u}' in h
# Type 102 tag 3 lowers four floor sectors (lift bits 1..4), USE-triggered.
assert '{81u,82u,0x9eu}' in h
for row in ['{46u,17,7,0x01u}', '{47u,17,7,0x01u}',
            '{50u,17,7,0x01u}', '{51u,17,7,0x01u}']:
    assert row in h,row
# Existing type-62 lift remains reusable (bit 0, USE-triggered, no stay flag).
assert '{21u,23,6,0x00u}' in h
assert '{114u,96u,0x81u}' in h

print('PASS: Pass24 MAP01 permanent doors, tagged switch/walk actions and permanent floor drops')
