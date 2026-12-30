#!/usr/bin/env python3
from pathlib import Path
import re

root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
m=(root/'default'/'Makefile').read_text()
a=(root/'kernel_overrides/videoMode23/videoMode23.s').read_text()
prep=(root/'tools/prepare_mode23_shadow.py').read_text()
sl=(root/'SerialLink.c').read_text()

# Project-local Mode 23 pointer flip must be a complete ABI agreement: the C
# translation unit refuses the old array header, shadow prep changes the header,
# and assembly owns fixed buffers behind pointer variables.
assert '#ifndef VM23_POINTER_FLIP' in s
assert 'extern uint8_t *sBuffer;' not in s
assert 'SHADOW_KERNEL_DIR = obj/kernel_shadow' in m
assert 'ACTIVE_KERNEL_DIR = $(SHADOW_KERNEL_DIR)' in m
assert '$(GAMEOBJ): $(KERNEL_SHADOW_STAMP)' in m
assert 'extern u8 *sBuffer;' in prep
assert '#define VM23_POINTER_FLIP 1' in prep
for needle in ['vm23_buffer_a:', 'vm23_buffer_b:', 'sBuffer:', '.word vm23_buffer_a',
               'front_buffer:', '.word vm23_buffer_b', 'lds YL,front_buffer',
               'WAIT r16, 1343', 'sts sBuffer,r20', 'sts front_buffer,r18']:
    assert needle in a, needle
assert 'vm23_display_copy_loop' not in a
assert 'ldi XL,lo8(sBuffer)' not in a
assert 'ldi YL,lo8(front_buffer)' not in a

# Chaingun stays inside the existing two-bit weapon field / 8-byte link packet.
for needle in ['#define DOOM_WEAPON_CHAINGUN 3u', '#define DOOM_WEAPON_COUNT 4u',
               '#define DOOM_MAX_BULLETS 200u', 'doom_fire_chaingun',
               'case DOOM_PICKUP_CHAINGUN:', 'case DOOM_PICKUP_BULLETS:',
               'case DOOM_PICKUP_BULLET_BOX:']:
    assert needle in s, needle
assert '#define SERIAL_TX_PACKET_MAX 8' in sl
assert '#define DA_WEAPON_MASK 0x03u' in s

# Local bot mode supports 1..3 bots / four active players. Link simulation is
# intentionally still the two-player doom_sim_tick path.
for needle in ['#define DOOM_MAX_PLAYERS 4u', '#define DOOM_MAX_BOTS 3u',
               'static uint8_t bot_count=1u;', 'doom_sim_tick_bots',
               'for(uint8_t bi=0u;bi<bot_count && bi<DOOM_MAX_BOTS;++bi)',
               'if(pressed&BTN_X) bot_count=', 'if(pressed&BTN_Y) bot_count=']:
    assert needle in s, needle
# Only the optional link-chat label may still exploit the two-player XOR.
uses=[ln for ln in s.splitlines() if '^1u' in ln or '^ 1u' in ln]
assert len(uses)<=1 and (not uses or 'chat' not in uses[0].lower() or 'local_slot' in uses[0])

# Current WAD-derived pickup totals include chaingun/clips/boxes.
expected={
    'doom_map_e1m1.h':29,
    'doom_map_e1m3.h':77,
    'doom_map_map01.h':20,
    'doom_map_map07.h':51,
}
for name,count in expected.items():
    text=(root/'maps'/name).read_text()
    got=int(re.search(r'^#define DOOM_PICKUP_COUNT\s+(\d+)u',text,re.M).group(1))
    assert got==count,(name,got,count)
    for macro in ['DOOM_PICKUP_CHAINGUN','DOOM_PICKUP_BULLETS','DOOM_PICKUP_BULLET_BOX']:
        assert f'#define {macro} ' in text,(name,macro)

print('PASS: Pass20 pointer-flip Mode23, chaingun/bullets, and 1-3 bot FFA integration')
