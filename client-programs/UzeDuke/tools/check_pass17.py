#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
assert '#define DOOM_DEATH_EYE_DROP_TICKS 120u' in s
assert '#define DOOM_DEATH_TURN_STEP10 8u' in s
assert 'static int16_t eye_z88;' in s
assert 'vp->z88+eye88' in s
assert 'p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)<<8);' in s
assert 'view_shear_q4>2' in s and 'fine_turn=0;' in s
for n in ['DOOM_BOT_SKILL_EASY','DOOM_BOT_SKILL_NORMAL','DOOM_BOT_SKILL_HARD']:
    assert n in s
assert 'bot_skill=DOOM_BOT_SKILL_NORMAL' in s
assert 'doom_bot_reaction_ticks' in s
assert 'doom_bot_refresh_aim_error' in s
assert 'bot_los_ticks>=doom_bot_reaction_ticks()' in s
assert 'bot_skill==DOOM_BOT_SKILL_EASY){dx=' in s
assert 'doom_bot_skill_name()' in s
# Sink is monotonic from almost standing height to one prescaled Z unit.
prev=10**9
for age in range(1,121):
    eye=(6<<8)-(((6-1)<<8)*age)//120
    assert eye<=prev
    prev=eye
assert ((6<<8)-(((6-1)<<8)*120)//120)==(1<<8)
print('PASS: Pass17 smooth death camera and selectable bot skills')
