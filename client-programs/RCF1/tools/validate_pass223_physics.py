#!/usr/bin/env python3
"""Pass223: structural checks for the ported physics + surface layer.
(Bit-exactness vs the original ROM is tested by tools/nes_equiv.)"""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
p=(R/'car_physics.c').read_text(); h=(R/'car_physics.h').read_text()
g=(R/'RcProAm.c').read_text(); mk=(R/'default/Makefile').read_text()
surf=(R/'assets/track_surface.c').read_text()
ok('NES tables present (FC00 row 15, tire, accel, top speed)', '0x00,0x0D,0x1A,0x27,0x34,0x3F,0x4B,0x55,0x5F,0x67,0x6E,0x74,0x79,0x7D,0x7F,0x7F' in p and '{0xFF,0xC0,0x80,0x40,0x00}' in p and '{0x30,0x44,0x58,0x6C,0x7F}' in p and '0x0511,0x0533' in p)
ok('steering ramp pattern 1,2', 'uint8_t st=(uint8_t)(1u+(frame&1u));' in p and all(1+(f&1)==(1,2,1,2,1,2,1,2)[f&7] for f in range(256)))
ok('coast writes speed into fraction too (NES quirk)', 'c->speed_frac=(uint8_t)v;' in p)
ok('surface table: 2 bytes per tile, 196 entries (195 artwork plus mirrored finish collision)', len(re.findall(r'0x[0-9a-f]{2}',surf))==392)
ok('physics objects linked', 'car_physics.o' in mk and 'track_surface.o' in mk)
ok('B = gas, left/right steer', '((pad&BTN_B)?RCP_IN_THROTTLE:0)' in g and 'RCP_IN_LEFT' in g)
ok('camera follows local player', 'follow(phys[local_player].x' in g)
ok('host test hooks compile out on AVR', '#ifdef RCP_HOST_FLAT_ROAD' in p and '#ifdef RCP_HOST_TEST' in p)
sys.exit(1 if fails else 0)
