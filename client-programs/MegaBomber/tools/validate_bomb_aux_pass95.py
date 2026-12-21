#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text()
l=(R/'logic.h').read_text()
r=(R/'render.h').read_text()
assert 'bomb_xtra' not in g+l+r
assert 'u8 bomb_throw_mid[MAX_BOMBS];' in g
assert 'bomb_offset[b] = (u8)(mag<<3);' in l
assert 'bomb_throw_mid[b] = bomb_offset[b]>>1;' in l
assert 'bomb_offset[i]-=step;' in l and 'if(!bomb_offset[i])' in l
assert 'u8 dist=bomb_offset[i];' in r
assert 'bomb_throw_mid[b]&UP' in l and 'bomb_throw_mid[b]|=UP' in l
assert 'bomb_throw_mid[i]==CONVEYOR_BOMB_MARK' in l
assert 'bomb_throw_mid[i] = 0; /* throw arc state is no longer live */' in l
print('PASS: bomb_xtra removed globally; bomb_throw_mid is phase-reused for conveyors/MAP14')
