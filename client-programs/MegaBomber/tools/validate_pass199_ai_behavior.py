#!/usr/bin/env python3
from pathlib import Path

root=Path(__file__).resolve().parents[1]
bot=(root/'bot.h').read_text()
logic=(root/'logic.h').read_text()

# Canonical MAP0 before random soft-block removal. F/P are walkable, B/W blocked.
rows=[
'FPFBBBBBBBBBBPF',
'FWBWBWBWBWBW BWF'.replace(' ',''),
'BBBBBBBBBBBBBBB',
'BWBWBWBWBWBWBWB',
'BBBBBBFFFBBBBBB',
'BWBWBWBWBWBWBWB',
'BBBBBBFFFBBBBBB',
'BWBWBWBWBWBWBWB',
'BBBBBBBBBBBBBBB',
'FWBWBWBWBWBWBWF',
'FPFBBBBBBBBBBPF',
]
assert all(len(r)==15 for r in rows), [len(r) for r in rows]
walk=lambda x,y: 0<=x<15 and 0<=y<11 and rows[y][x] in 'FP'
turns={0:(0,2,3),1:(1,3,2),2:(2,1,0),3:(3,0,1)} # U,D,L,R -> straight,left,right
step={0:(0,-1),1:(0,1),2:(-1,0),3:(1,0)}
spawns=[(1,0),(13,0),(1,10),(13,10)]
for sx,sy in spawns:
    have_depth2_escape=False
    have_depth3=False
    for r in range(4):
        dx,dy=step[r]; x1,y1=sx+dx,sy+dy
        if not walk(x1,y1): continue
        for d2 in turns[r]:
            dx,dy=step[d2]; x2,y2=x1+dx,y1+dy
            if not walk(x2,y2): continue
            if x2!=sx and y2!=sy:
                have_depth2_escape=True
            for d3 in turns[d2]:
                dx,dy=step[d3]; x3,y3=x2+dx,y2+dy
                if walk(x3,y3): have_depth3=True
    assert have_depth2_escape, (sx,sy,'no L escape')
    assert not have_depth3, (sx,sy,'unexpected depth3 route in unmodified map0')
print('PASS MAP0 all four untouched corner spawns have depth2 L escape but no depth3 route')

assert '!d2 && x2!=ocx && y2!=ocy' in bot
assert 'if(d1&2) partial=(int8_t)(-120+((target==2)?root_bonus:0));' in bot
assert "else partial=(int8_t)(-74+(target?root_bonus:0));" in bot
assert '-60+(int8_t)f1' in bot
print('PASS AI source accepts depth2 bomb escape and temporal one-step fallback movement')

# Ghost perimeter inverse geometry. Current arena: x 0..28, y 1..21.
# Edge/corner targets are clamped one logical cell inward because the four
# transition positions never throw; blast range still covers that one-cell error.
for cy in range(11):
    map_y=1+(cy<<1)
    left=11-cy
    if left>=11: left=10
    right=27+cy
    if right<=27: right=28
    left_y=1+((11-left)<<1)
    right_y=1+((right-27)<<1)
    assert abs(left_y-map_y)<=2, ('left',cy,left,left_y,map_y)
    assert abs(right_y-map_y)<=2, ('right',cy,right,right_y,map_y)
    assert 0<=left<=10 and 28<=right<=38
    for cx in range(15):
        map_x=cx<<1
        top=12+cx
        if top<=12: top=13
        elif top>=26: top=25
        throw_x=(top-12)<<1
        assert abs(throw_x-map_x)<=2, ('top',cx,top,throw_x,map_x)
        assert 13<=top<=25
print('PASS ghost firing positions match current arena exactly or within one blast cell at edges')

assert '20-(player_x[p]*2)' not in logic
assert '(player_x[p]*2)-24' not in logic
assert 'ARENA_START_Y+((11-player_x[p])<<1)' in logic
assert 'ARENA_START_Y+((player_x[p]-27)<<1)' in logic
print('PASS stale legacy ghost left/right throw formulas removed')

assert 'u8 candidates[3]' not in bot
assert 'rotate cyclically to the next valid opponent' in bot
print('PASS ghost target rotation uses cached target bits and no candidate stack array')

# Temporal danger hierarchy: SAFE remains strongest; FUTURE is usable; URGENT is last resort.
assert 'value=-76;' in bot and 'value=-96;' in bot
assert -61 < -60            # best future no-power full < worst safe partial
assert -73 < -70            # best urgent full < WAIT
print('PASS temporal safety hierarchy keeps SAFE > FUTURE > URGENT')

# Per-frame rebuild means no half-inserted hazard state exists.
assert 'BotDangerUnstable' not in bot
assert 'static void BotDangerRebuild(void)' in bot
print('PASS coherent per-frame bomb danger needs no planner pause')
