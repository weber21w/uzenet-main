#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text()
logic=(R/'logic.h').read_text()
render=(R/'render.h').read_text()

# Stage-name VRAM must stop referencing ram_tiles before preview scratch overwrites them.
blank=gui.index('for(u8 x=0;x<VRAM_TILES_H;x++)\n      SetTile(x,19,BLANKT);', gui.index('static u8 MapSelectLoad'))
load=gui.index('count=PreviewLoad(choice,8,3);', blank)
assert blank < load
assert '#ifndef MEGABOMBER_ADPCM' in gui[blank:load]

# A seesaw throw travels eight 16x16 gameplay spaces = sixteen 8x8 renderer tiles.
assert 'ThrowBomb(opposite_x,sy,launch_dir,16,j);' in logic

# General thrown bombs use remaining distance, not a clamped absolute target.
assert 'bomb_offset[b] = (u8)(mag<<3);' in logic
assert 'bomb_throw_mid[b] = bomb_offset[b]>>1;' in logic
assert 'u8 dist=bomb_offset[i];' in render
assert 'bomb_offset[i]-=step;' in logic
assert 'arena_width_px' in logic and 'arena_height_px' in logic
assert 'tx = 0' not in logic[logic.index('void ThrowBomb'):logic.index('void ExplodeBomb')]

# Mirror the 8-bit runtime step logic to prove distance and wrapping remain exact.
SPEED=4
W=240
TOP=8
H=176
BOTTOM=TOP+H

def fly(pos, dist, direction):
    left=dist
    while left:
        step=min(left,SPEED)
        if direction=='R':
            pos = pos-(W-step) if pos >= W-step else pos+step
        elif direction=='L':
            pos = W-(step-pos) if pos < step else pos-step
        elif direction=='D':
            pos = TOP+(pos-(BOTTOM-step)) if pos >= BOTTOM-step else pos+step
        else:
            pos = BOTTOM-(step-(pos-TOP)) if pos < TOP+step else pos-step
        left-=step
    return pos

# Inward seesaw launch: renderer x=8 -> x=24, exactly the opposite seesaw far end.
assert fly(8*8,16*8,'R') == 24*8
# Opposite inward direction also lands on the corresponding far end.
assert fly(20*8,16*8,'L') == 4*8
# Outward throws wrap rather than reflect or disappear.
assert fly(4*8,16*8,'L') == 18*8
assert fly(24*8,16*8,'R') == 10*8
# Ordinary top/bottom player throws wrap within the arena, never into UI rows.
assert TOP <= fly(TOP,6*8,'U') < BOTTOM
assert TOP <= fly(21*8,6*8,'D') < BOTTOM

print('PASS: preview title blanking, 8-space seesaw throws, and distance-preserving throw wrap')
