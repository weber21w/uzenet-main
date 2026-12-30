#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
m=(root/'default'/'Makefile').read_text()
a=(root/'UzeDukeSounds.c').read_text()
h=(root/'UzeDukeSounds.h').read_text()

assert 'SFX ?= 1' in m
assert '-DDOOM_ENABLE_SFX=1' in m and '-DDOOM_ENABLE_SFX=0' in m
assert 'SFX_OBJECT = UzeDukeSounds.o' in m
assert 'UzeDukeSounds.o:' in m
assert '#include "UzeDukeSounds.h"' in s
assert 'DoomSound_Init();' in s
for name in ['DOOM_SFX_SSG','DOOM_SFX_CHAINGUN','DOOM_SFX_ROCKET','DOOM_SFX_EXPLODE',
             'DOOM_SFX_PLASMA','DOOM_SFX_PLASMA_HIT','DOOM_SFX_PICKUP','DOOM_SFX_MOVER',
             'DOOM_SFX_HURT','DOOM_SFX_DEATH']:
    assert name in h and name in s,name
assert 'InitMusicPlayer(DoomSfxPatches);' in a
assert 'TriggerFx(id,volume,true);' in a
assert a.count('PC_ENV_VOL,0xa0')==10

for kind in ['DOOM_FX_PUFF','DOOM_FX_ROCKET','DOOM_FX_PLASMA','DOOM_FX_PLAYER_HIT']:
    assert kind in s,kind
assert 'static uint8_t hitmarker_ticks;' in s
assert 'if(hitmarker_ticks)' in s
assert 'if(slot==local_slot && !players[target].spawn_protect) hitmarker_ticks=3u;' in s
assert 'const int16_t mx=(sim_frame&1u)?61:67;' in s
assert 'Expanding diamond' in s and 'Plasma impact alternates' in s

print('PASS: Pass23 distinct impact/muzzle feedback, hit marker and compact synthesized SFX')
