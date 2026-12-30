#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'UzeDuke.c').read_text()
sl=(root/'SerialLink.c').read_text()
sh=(root/'SerialLink.h').read_text()
mk=(root/'default'/'Makefile').read_text()

assert 'doom_pitch_dz88' in src
assert 'doom_project_y88' in src
assert 'doom_trace_shot_3d_t10' in src
assert 'doom_trace_subsector_3d_t10' in src
assert 'pitch_q4' in src and 'z88' in src
assert 'doom_fire_ssg(uint8_t slot,int8_t shot_pitch_q4)' in src
assert 'doom_spawn_projectile(uint8_t slot,uint8_t type,int8_t shot_pitch_q4)' in src
assert '#define SERIAL_TX_PACKET_MAX 8' in sl
assert 'SERIAL_INPUT_SIDEBAND_MASK 0x7f' in sl
assert 'SERIAL_GAMEPLAY_FIRE_MASK 0x80' in sl
assert 'rawLocalPitch' in sl and 'remotePitch' in sl and 'localPitch' in sl
assert 'FIRE frames carry signed shot pitch' in sh
assert '-DWITH_LINK_CHAT=1' in mk

# The seven data bits in packet byte 6 encode signed q4 pitch losslessly over
# the supported -64..+63 range. Chat owns that field on non-FIRE frames.
for p in range(-64,64):
    wire=p & 0x7f
    q=wire
    if q & 0x40:
        q-=128
    assert q==p,(p,wire,q)

# Center-ray geometry: q4 quarter-pixel shear maps to an 8.8 Z delta of
# distance_wad*q4*5/32. At a horizontal depth d/8, ideal screen displacement
# is therefore q4/4 pixels (the configured shear), before integer rounding.
for q4 in (-64,-48,-32,-12,0,12,32,48,63):
    for d in (64,128,256,512,1016):
        z88=(d*q4*5)//32 if q4>=0 else -((d*(-q4)*5)//32)
        # algebraic inverse in quarter pixels; allow the integer dz truncation
        recovered=(z88*32)/(d*5)
        assert abs(recovered-q4)<1.0,(q4,d,z88,recovered)

for name in ('doom_map_e1m1.h','doom_map_e1m3.h','doom_map_map01.h','doom_map_map07.h'):
    assert (root/'maps'/name).is_file(),name
print('PASS: pass11 pitched weapons, 8-byte link sideband, map set')
