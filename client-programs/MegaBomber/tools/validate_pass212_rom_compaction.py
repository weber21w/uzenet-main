#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
bot=(R/'bot.h').read_text()
input_h=(R/'input.h').read_text()
gui=(R/'gui.h').read_text()
logic=(R/'logic.h').read_text()
map2=(R/'data/graphics/map2/map.inc').read_text()

# Direction encoding permits these exact compact transforms.
assert 'return (u16)(BTN_UP<<dir);' in bot
assert 'player_state[i]=(u8)(MOVE|(UP<<dir));' in input_h
assert 'player_state[i]=(u8)(UP<<dir);' in input_h
assert 'static inline bool IsBombFace(u8 t,u8 dir)' in logic
assert '(t&1)==(dir&1)' in logic and '(t>>1)==(dir&1)' in logic
assert all(x not in logic for x in ('IsBombTop(','IsBombBottom(','IsBombLeftSide(','IsBombRightSide('))

# Seven edge-test functions collapse to one real out-of-line body.  These
# helpers were already function calls in the AVR build, so call depth does not grow.
assert 'MbButtonDown(u8 i,u16 mask)' in input_h
assert '__attribute__((noinline,noclone))' in input_h
for name in ('StartDown','UpDown','DownDown','LeftDown','RightDown','ADown','BDown'):
    assert f'#define {name}' in input_h
    assert f'bool {name}(' not in gui
assert 'void FillPad(void)' in input_h
assert 'FillPad(0)' not in gui

# Current compact movement ladder. Speed 1 is unchanged normal speed; tier 0
# survives only as the intentional conveyor-against-motion slowdown. Tier 2
# alternates 8/6-frame 8px steps, so one speed pickup averages 7 frames.
def step_frames(speed, steps=600):
    blip=2; blink=0; off=0; frames=0; done=0; x=0; y=0
    while done<steps:
        skip=((speed==0 and blip!=2) or
              ((speed==1 or speed==2) and blink) or
              (speed==3 and blip==2))
        if not skip:
            if speed==2 and not off and ((x^y)&1): off+=2
            if speed!=4: off+=1
            if off&1: off+=1
            off+=1
            if off>7:
                off=0; done+=1; x+=1
        blink^=1
        blip=(blip-1)%3
        frames+=1
    return round(frames/steps)
assert [step_frames(s) for s in range(6)] == [12,8,7,6,5,4]
assert 'if(speed==2 && !player_offset[i] && ((x^y)&1))' in logic
assert 'if(speed!=4)' in logic and 'if(player_offset[i]&1)' in logic

# Packed Map-2 thin-ice table retains exact logical coordinates in five bytes.
body=re.search(r'const char IcePos\[\].*?\{(.*?)\};',map2,re.S).group(1)
vals=[]
for y,x in ((1,2),(2,10),(8,2),(9,10),(5,7)):
    assert f'({y}<<4)|{x}' in body
assert 'pgm_read_byte(&IcePos[j])' in logic
assert 'BotFieldX((u8)(pos&15))' in logic and 'BotFieldY((u8)(pos>>4))' in logic

# Planned-origin compaction must still distinguish aligned boundaries from the
# 8-pixel midpoint and must use the shared bounded BotStep for full metatile moves.
po=bot[bot.index('static u8 BotPlannedOrigin'):bot.index('static bool BotBombUsefulDir')]
assert 'if(!BotMapAligned(x,y))' in po
assert 'if(!BotStep(*cx,*cy,dir,cx,cy)) return 255;' in po
assert po.count('BotFacingDir(player_state[p])')==1

print('PASS pass212 ROM compaction: shared button edge helper, compact D-pad/direction math, bomb-face folding')
print('PASS movement speeds are 12/8/7/6/5/4 frames per 8px step for tiers 0..5; base remains tier 1')
print('PASS MAP2 thin-ice coordinates packed from 10 to 5 PROGMEM bytes')
