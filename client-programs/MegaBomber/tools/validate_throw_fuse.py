#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
g=(ROOT/'gamedefines.h').read_text()
l=(ROOT/'logic.h').read_text()
r=(ROOT/'render.h').read_text()
assert 'u8 bomb_throw_mid[MAX_BOMBS];' in g
assert 'bomb_throw_mid[b] =' in l
assert 'u8 mid=bomb_throw_mid[i];' in r
assert 'bomb_timer[b] = (abs(bomb_x[b]-bomb_offset[b])' not in l
assert 'bomb_timer[i] = BOMBSTARTTIME;//bomb_timer was used to keep track of arc midpoint' not in l
assert 'if(!landed && bomb_timer[i] > EXPLODETIME)' in l
assert 'bomb_timer[i]--;' in l
print('PASS: thrown-bomb arc midpoint no longer aliases bomb_timer[]')
print('PASS: live fuse continues while thrown and is not reset on landing')
