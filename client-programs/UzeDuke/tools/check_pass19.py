#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text(); m=(root/'default'/'Makefile').read_text()
h=(root/'maps'/'doom_map_e1m1.h').read_text()
assert '#define DOOM_LIFT_COUNT 2u' in h
assert '#define DOOM_LIFT_TRIGGER_COUNT 2u' in h
assert 'uint8_t sector; int8_t top,bottom; uint8_t flags;' in h
# E1M1 sector 59 is special-36 tag 1: 96 WAD -> lowest neighbor -48.
# Type 36 lowers sector 59 from 96 WAD to 8 above its -48 neighbors = -40.
# Optimized prescale: 96 -> 14, -40 -> -6. cfg 0x03 = stay-bottom + fast.
assert re.search(r'\{59u,14,-6,0x03u\}',h), 'missing E1M1 type-36 lower-floor config'
# Trigger is original linedef 308, vertices 214 -> 216 in the optimized table.
# Avoid hard-coding vertex ids here; require one trigger mask for lift id 1 and one for id 2.
trig=h.split('static const DoomLiftTrigger doom_lift_triggers',1)[1].split('};',1)[0]
assert trig.count('0x01u')==1 and trig.count('0x02u')==1, trig
for needle in ['DOOM_LIFT_STAY_BOTTOM','DOOM_LIFT_CFG_STAY_BOTTOM','DOOM_LIFT_CFG_FAST','DOOM_LIFT_FAST_SPEED88','doom_lifts[i].flags',
               'doom_draw_surface_stipple();','VM23_POINTER_FLIP']:
    assert needle in s, needle
assert 'SURFACE_STIPPLE ?= 1' in m
assert '-DDOOM_SURFACE_STIPPLE=$(SURFACE_STIPPLE)' in m
# Stipple must remain sparse and direct-to-buffer: one selected point every 8 columns
# on one row out of four, not a per-pixel fill loop.
assert 'y=(uint8_t)(y+4u)' in s and 'x=(uint8_t)(x+8u)' in s
print('PASS: Pass19 E1M1 type-36 lowering floor and sparse surface stipple')
