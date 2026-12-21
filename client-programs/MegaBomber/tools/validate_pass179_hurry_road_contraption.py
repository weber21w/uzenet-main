#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()

# HURRY UP: falling 16x16 wall top must stop at the exact gameplay metatile
# top, including the one 8-pixel status-row offset.
assert 'if(block_z < ((ARENA_START_Y*8)+(block_y*16)))' in logic
assert 'if(block_z < ((block_y+1)*16))' not in logic

# ROAD CLOSED: no generated speed pickup. Its former 8/256 speed band is
# split equally over fire/bomb/kick/glove, while synthetic stage speed is not
# dispersed when a player dies.
destroy=logic[logic.index('void DestroyBlock'):logic.index('#if MAP == 4',logic.index('void DestroyBlock'))]
assert '#if MAP == 12' in destroy
assert 'switch(prand()&3)' in destroy
for off in (4,8,12,16):
    assert f'SetMapTile(x,y,POWERUP_START+{off})' in destroy
# The only speed spawn in DestroyBlock is the non-MAP12 branch.
assert destroy.count('SetMapTile(x,y,POWERUP_START+0)') == 1
disp=logic[logic.index('void DispersePowerups'):logic.index('static void StunPlayer')]
assert '#if MAP != 12' in disp
assert "ROAD CLOSED's speed-7 field is a stage rule" in disp

# CONTRAPTION: source animation ascends UP/LEFT, so logical DOWN/RIGHT is the
# reversed sequence. Actual conveyor directions themselves remain unchanged.
frame=logic[logic.index('static inline u8 Map13FrameForCell'):logic.index('static inline u8 Map13FloorSubTile')]
assert '(kind==2 && mx>=CONTRA_R_MX)' in frame
assert '(kind==1 && my<CONTRA_TOP_MY)' in frame
assert 'mx<=CONTRA_L_MX' not in frame
assert 'my>CONTRA_BOTTOM_MY' not in frame

defs=(ROOT/'gamedefines.h').read_text()
dirfn=defs[defs.index('static inline u8 Map13ConveyorDir'):defs.index('#endif',defs.index('static inline u8 Map13ConveyorDir'))]
for token in ('return LEFT;','return RIGHT;','return DOWN;','return UP;'):
    assert token in dirfn

# A landed throw is reset to an ordinary bomb before this branch. The branch
# must claim any resting belt bomb and continue to steer only marked belt
# motion at corners, leaving normal kicked MOVE bombs alone.
claim=logic[logic.index('#elif MAP == 14',logic.index('#if MAP == 1',logic.index('void UpdateBombs'))):logic.index('#endif',logic.index('#elif MAP == 14',logic.index('#if MAP == 1',logic.index('void UpdateBombs'))))]
assert 'u8 cdir=Map13ConveyorDir(bomb_x[i],bomb_y[i]);' in claim
assert 'cdir && (!(bomb_state[i] & MOVE) || bomb_throw_mid[i]==CONVEYOR_BOMB_MARK)' in claim
assert 'bomb_state[i]=MOVE|cdir;' in claim
assert 'bomb_throw_mid[i]=CONVEYOR_BOMB_MARK;' in claim

print('PASS: HURRY UP falling wall stops exactly at its placed hardblock row')
print('PASS: ROAD CLOSED generates no speed pickups and redistributes that drop band across all four other pickups')
print('PASS: CONTRAPTION animation matches movement and landed thrown bombs are claimed/re-steered by conveyors')
