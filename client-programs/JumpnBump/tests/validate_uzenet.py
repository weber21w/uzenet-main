#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
u=(root/'JnbUzeNet.c').read_text()
c=(root/'JumpnBump.c').read_text()
m=(root/'default'/'Makefile').read_text()
p=(root/'server'/'uzenet-room_jumpnbump_profile.patch').read_text()
assert "'J','U','M','P','N','B','M','P'" in u
assert '#define UN_PROBE_JUMPNBUMP       0xbbu' in u
assert '#define JNB_UN_MAX_LEAD          32u' in u
assert 'UartReadChar()' in u and 'UartSendChar(' in u and 'UDR0' not in u
assert 'UN_CMD_PAD_DATA' in u and 'UN_EVT_FRAME_DATA' in u
assert 'JNB_UZENET ?= 0' in m and 'OBJECTS += JnbUzeNet.o' in m
assert 'JNB_RAM_TILES_COUNT = 39' in m and 'JNB_MAX_SPRITES = 23' in m
assert "{'J','U','M','P','N','B','M','P'}" in p
assert 'allow_late_join' in p
assert "MEGABOMBER_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 1" in p
assert "MEGABOMBER_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 0" in p
assert 'JnbUzeNet_Leave();' in c and 'bot_enabled = 0x0eu;' in c
print('UzeNet integration shape: PASS')
print('  ROM JUMPNBMP; min two humans; fixed four slots; 1 byte/slot')
print('  Room: MegaBomber late join retained; Jump n Bump late join disabled for now')
