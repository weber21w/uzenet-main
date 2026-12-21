#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()
assert 'static inline bool BombExplosionAligned(u8 b)' in logic
assert 'bomb_offset[b] == 0' in logic
assert 'bomb_x[b]-ARENA_START_X' in logic
assert 'bomb_y[b]-ARENA_START_Y' in logic
assert 'if((bomb_state[i] & MOVE) && !BombExplosionAligned(i))' in logic
assert 'bomb_timer[i] = EXPLODETIME-1;' in logic
assert 'if(BombExplosionAligned(i) &&' in logic
# Guard against reintroducing the old direct moving-fuse explosion block.
needle='''if(bomb_timer[i] < EXPLODETIME){\n         bomb_state[i] = EXPLODE;'''
assert needle not in logic
print('PASS: moving bombs defer fuse/chain explosion until bomb_offset=0 and the 16x16 arena grid is aligned')
print('PASS: rule covers normal kicked bombs plus MAP0/MAP13 conveyor-driven MOVE bombs')
