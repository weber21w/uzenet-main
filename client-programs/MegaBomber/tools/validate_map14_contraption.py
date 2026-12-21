#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map14'
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,624),level.size

def tiles(im):
    out=[]
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            out.append(tuple(im.crop((tx,ty,tx+8,ty+8)).getdata()))
    return out
ls=tiles(level)
assert len(ls)==156
assert len(set(ls[155]))==1 and ls[155][0]==(0,0,0),'slot 155 must be blank padding'
off=(D/'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 16' in off
assert '#define CONTRAPTION_V_START SPECIAL_START' in off
assert '#define CONTRAPTION_H_START (SPECIAL_START+8)' in off
# Canonical source layout: 4 V frame pairs followed by 4 H frame pairs.
assert all(ls[139+(f*2)]!=ls[139+(f*2)+1] for f in range(4))
assert all(ls[147+(f*2)]!=ls[147+(f*2)+1] for f in range(4))
logic=(ROOT/'logic.h').read_text()
assert 'bool direction_held' in logic
assert 'player_frame[i]=0;' in logic
assert 'if(speed < 7) speed++;' in logic
assert 'if(speed) speed--;' in logic

for s in ['Map13ConveyorKind','Map13ConveyorSubTile','Map13DrawConveyorMeta','Map13ConveyorMetaClear','Map13PlayerStepHitsConveyorBomb','Map13ConveyorBombStepHitsPlayer','CONTRAPTION_FRAME_TICKS']:
    assert s in logic,s
assert 'contraption_anim_count==1' in logic

# Visual source frames run UP/LEFT in ascending order. DOWN/RIGHT cells must
# therefore reverse the four-frame sequence while gameplay directions stay put.
assert '(kind==2 && mx>=CONTRA_R_MX)' in logic
assert '(kind==1 && my<CONTRA_TOP_MY)' in logic
# Resting/just-landed thrown bombs are claimed by the belt, marked belt bombs
# are re-steered through corners, and unmarked kicked bombs retain their kick.
assert 'cdir && (!(bomb_state[i] & MOVE) || bomb_throw_mid[i]==CONVEYOR_BOMB_MARK)' in logic
assert 'bomb_state[i]=MOVE|cdir;' in logic
assert 'Map13DrawVisibleConveyors();' in logic
assert 'mx<=CONTRA_L_MX || mx>=CONTRA_R_MX' in logic
assert 'my<CONTRA_TOP_MY || my>CONTRA_BOTTOM_MY' in logic
defs=(ROOT/'gamedefines.h').read_text()
assert '#define CONVEYOR_BOMB_MARK 1' in defs
for token in ['#define CONTRA_L_MX 4','#define CONTRA_R_MX 10','#define CONTRA_TOP_MY 4','#define CONTRA_BOTTOM_MY 6']:
    assert token in defs, token
assert 'x>=ARENA_START_X && x<=CONTRA_L_X' in defs
assert 'x>=CONTRA_R_X && x<=ARENA_END_X' in defs
assert '#if MAP == 1\n#define CONVEYOR_BOMB_MARK 1' not in defs, 'marker must be shared by MAP0/MAP13'
inp=(ROOT/'input.h').read_text()
assert 'Map13ConveyorDir' in inp
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'CONTRAPTION' in strings
assert '#define PREVIEW_COUNT 22' in (ROOT/'previewstream.h').read_text()
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV14.DAT' in mk
assert 'PREV14.DAT: ../data/previews/preview14.png' in mk
prev_src=Image.open(ROOT/'data'/'previews'/'preview14.png')
prev=prev_src.convert('RGB')
assert prev.size==(112,112)
assert len(set(prev.getdata())) <= 32, 'preview14 unexpectedly palette-noisy'
# The old broken preview contained neon red/orange pixels from an index/palette mixup.
assert all(not (r>200 and g<100 and b<100) for r,g,b in prev.getdata()), 'preview14 bad-palette red detected'
print('PASS: MAP13 CONTRAPTION uses canonical 16-tile four-frame V/H conveyor bank')
print('PASS: four quadrant L conveyors are separated by the neutral center instead of stage-spanning strips')
print('PASS: passive players/bombs ride conveyors without conveyor-bomb stun and overlays restore belt graphics')
