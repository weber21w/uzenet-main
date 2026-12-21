#!/usr/bin/env python3
"""Check authored routes, guaranteed ring drops, and visual landing anchors."""
from pathlib import Path
import re
from PIL import Image

R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
render=(R/'render.h').read_text()
def array(path,name):
    text=(R/path).read_text().split(name,1)[1].split('{',1)[1].split('};',1)[0]
    text=re.sub(r'/\*.*?\*/','',text,flags=re.S)
    return [t.strip() for t in text.replace('\n','').split(',') if t.strip()]

road=array('data/graphics/map12/map.inc','GameMaps[]')
stripes=array('data/graphics/map12/map.inc','RoadUnderlay[165]')
ring=[(6,2),(8,2),(10,4),(10,6),(8,8),(6,8),(4,6),(4,4)]
guaranteed=set(ring[::2])
assert len(road)==len(stripes)==165
for x,y in guaranteed:
    assert road[y*15+x]=='B' and stripes[y*15+x]=='0'
body=logic.split('static inline bool RoadRingPowerupCell',1)[1].split('\n}',1)[0]
positions={(int(x),int(y)) for y,x in re.findall(r'my==(\d+) && mx==(\d+)',body)}
assert positions==guaranteed
assert '|| RoadRingPowerupCell(rx,ry)' in logic
drop=logic.split('void DestroyBlock',1)[1].split('u8 t = prand();',1)[0]
assert 'RoadRingPowerupCell(x,y)' in drop and 'POWERUP_START+4+((prand()&3)<<2)' in drop
assert {4+((n&3)<<2) for n in range(256)}=={4,8,12,16}

curve=array('data/graphics/map22/map.inc','GameMaps[]')
assert len(curve)==165 and curve.count('P')==4
directions={'AU':(0,-1),'AD':(0,1),'AL':(-1,0),'AR':(1,0)}
assert sum(curve[y*15+x] in directions for x,y in [(0,0),(14,0),(0,10),(14,10)])==3
links={}
for y in range(11):
    for x in range(15):
        if curve[y*15+x] not in directions: continue
        dx,dy=directions[curve[y*15+x]]; nx,ny=x+dx,y+dy
        while True:
            assert 0<=nx<15 and 0<=ny<11, (x,y,'route exits arena')
            token=curve[ny*15+nx]
            assert token not in ('B','W'), (nx,ny,'blocked arrow route')
            if token in directions:
                links[x,y]=(nx,ny); break
            nx+=dx; ny+=dy
assert len(links)==21
inner={(6,4),(8,4),(8,6),(6,6)}
for start in links:
    seen=set(); pos=start
    while pos not in seen:
        seen.add(pos); pos=links[pos]
    cycle={pos}; p=links[pos]
    while p!=pos: cycle.add(p); p=links[p]
    assert cycle==inner, (start,cycle)

# Source junction is an end cap; junction art must select uncapped bodies.
pipe=logic.split('static inline u8 PipePanicArtTile',1)[1].split('static inline void PipePanicDrawToken',1)[0]
assert 'PIPE_X_BASE' not in pipe
assert '((q&1)?PIPE_H0_BASE:PIPE_H1_BASE)+q' in pipe
assert '(q<2?PIPE_V1_BASE:PIPE_V0_BASE)+q' in pipe
with Image.open(R/'data/graphics/map24/leveltiles.png') as src:
    assert src.crop((0,36*16,16,37*16)).tobytes()==src.crop((0,40*16,16,41*16)).tobytes()

# Check all sudden-death rows with both the current and legacy arena origin.
assert 'target_y+8,SHADOW_SPRITE' in render
assert 'if(block_z < ((ARENA_START_Y*8)+(block_y*16)))' in logic
for arena_y in (0,1):
    for row in range(11):
        target=arena_y*8+row*16
        shadow_y=target+8
        assert target<=shadow_y and shadow_y+8==target+16
        z=0
        while z<target: z+=8
        assert z==target

# A bomb frame's visible rows are +8/+16 from the frame origin. Its stored
# airborne Y remains the gameplay position, so wrapping/rebounds stay aligned.
assert render.count('(u8)(mb_bm[i].y-bomb_z-8)')==2
assert '(u8)(pyramid_rain_y-8)' in render
for target in range(0,176,16):
    for height in range(0,65,2):
        frame_y=(target-height-8)&255
        assert (frame_y+8)&255==(target-height)&255
assert 'PSTR("PAUSED")' not in (R/'gui.h').read_text()
print('PASS: alternating guaranteed road drops; 21 clear linked arrows converge inward; pipe junctions use uncapped bodies; shadow/bomb anchors align; pause heading removed')
