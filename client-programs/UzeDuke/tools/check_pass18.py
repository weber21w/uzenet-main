#!/usr/bin/env python3
from pathlib import Path
import re, struct

root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
m=(root/'default'/'Makefile').read_text()

# E1M1's nukage -> zig-zag walkway is a legitimate Doom 24-WAD step.
# The renderer stores verticals at 6/(8*5)=0.15 scale, so it must round to 4.
def round_div(v,d):
    return (v+d//2)//d if v>=0 else -((-v+d//2)//d)
assert round_div(24*6,8*5)==4
assert round_div(32*6,8*5)==5
assert '#define DOOM_MAX_STEP_PS 4' in s

# Armor runtime semantics and HUD.
for needle in [
    'uint8_t armor;', 'uint8_t armor_type;',
    'case DOOM_PICKUP_ARMOR:', 'case DOOM_PICKUP_MEGA_ARMOR:',
    'p->armor=100u;p->armor_type=1u',
    'p->armor=200u;p->armor_type=2u',
    '(damage>>1)', '(damage/3u)',
    "doom_draw_char(2,16,'A');doom_draw_uint(6,16,p->armor);",
]:
    assert needle in s, needle

# Verify classic integer absorption arithmetic for representative values.
def take(hp, armor, cls, damage):
    saved=(damage//2 if cls>=2 else damage//3) if armor and cls else 0
    saved=min(saved,armor)
    return hp-(damage-saved), armor-saved
assert take(100,100,1,30)==(80,90)
assert take(100,200,2,30)==(85,185)
assert take(100,5,1,30)==(75,0)

# Visibility helpers blink on presented-frame phase, not simulation cadence.
assert '#define DOOM_BLINK_CROSSHAIR 1' in s
assert '#define DOOM_ENEMY_FLICKER 1' in s
assert 'if(render_phase & 1u) return;' in s
assert 'doom_draw_crosshair_overlay();' in s
assert 'render_phase++;' in s
assert 'CROSSHAIR ?= 1' in m and 'ENEMY_FLICKER ?= 1' in m
assert '-DDOOM_BLINK_CROSSHAIR=$(CROSSHAIR)' in m
assert '-DDOOM_ENEMY_FLICKER=$(ENEMY_FLICKER)' in m

# Generated map pickup counts now include original WAD armor THINGS.
expected={
    'doom_map_e1m1.h': (20,2),
    'doom_map_e1m3.h': (61,4),
    'doom_map_map01.h': (17,1),
    'doom_map_map07.h': (43,0),
}
for name,(count,armor_count) in expected.items():
    text=(root/'maps'/name).read_text()
    got=int(re.search(r'^#define DOOM_PICKUP_COUNT\s+(\d+)u',text,re.M).group(1))
    assert got==count,(name,got,count)
    block=text.split('static const DoomPickup doom_pickups',1)[1].split('};',1)[0]
    found=sum(1 for line in block.splitlines() if re.search(r',(?:11|12)u\},',line))
    assert found==armor_count,(name,found,armor_count)

print('PASS: Pass18 armor, frame-blink visibility helpers, and 24-WAD step fix')
