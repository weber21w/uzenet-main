#!/usr/bin/env python3
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()
maptxt=(ROOT/'data/graphics/map18/map.inc').read_text()

# The two spheres on a hub are now one rigid bar. A push chooses a rotation
# sense, prechecks both complete swept paths, and updates/draws both halves.
for token in (
    'static u8 swirl_moving,swirl_step,swirl_cw,swirl_timer;',
    'Map17RotationSense',
    'Map17TargetSide',
    'Map17RotationStepDir',
    'Map17CanRotatePair',
    'u8 j=(u8)(i^1);',
    '!Map17SpherePositionClear(i,ax,ay,aox,aoy) || !Map17SpherePositionClear(j,bx,by,box,boy)',
    'Map17StepCoord(&swirl_x[i],&swirl_y[i]',
    'Map17StepCoord(&swirl_x[j],&swirl_y[j]',
    'Map17DrawSphere(i); Map17DrawSphere(j);',
):
    assert token in logic, token
assert 'Map17CanRotate(i,dir,second)' not in logic
assert 'static u8 swirl_moving,swirl_step,swirl_dir1,swirl_dir2,swirl_target,swirl_timer;' not in logic

# Parse the authored 15x11 metatile map.
body=re.search(r'const char GameMaps\[\].*?= \{(.*?)\};',maptxt,re.S).group(1)
rows=[]
for line in body.splitlines():
    vals=[x.strip() for x in line.split(',') if x.strip()]
    if vals:
        rows.append(vals)
assert len(rows)==11 and all(len(r)==15 for r in rows)

hubs=((3,3),(9,3),(3,7),(9,7))
initial=(('L','R'),('U','D'),('U','D'),('U','D'))
# All eight metatile cells in each rotation annulus must eventually be usable:
# hard walls would permanently disable one quarter-turn. Soft blocks are legal
# and deliberately allowed to bury a mechanism until destroyed.
soft_in_annulus=0
for hx,hy in hubs:
    for dy in (-1,0,1):
        for dx in (-1,0,1):
            if dx==0 and dy==0:
                continue
            v=rows[hy+dy][hx+dx]
            assert v!='W', ((hx,hy),(hx+dx,hy+dy))
            soft_in_annulus += (v=='B')
assert soft_in_annulus>=2, soft_in_annulus

# Initial sphere cells themselves must be clear floor; buried cells belong in
# future portions of the rotation path, not underneath a sphere at spawn.
off={'U':(0,-1),'R':(1,0),'D':(0,1),'L':(-1,0)}
for (hx,hy),pair in zip(hubs,initial):
    for side in pair:
        dx,dy=off[side]
        assert rows[hy+dy][hx+dx]=='F', ((hx,hy),side,rows[hy+dy][hx+dx])

# A rigid pair stays opposite after either clockwise or counter-clockwise turn.
side_num={'U':0,'R':1,'D':2,'L':3}
for pair in initial:
    a,b=map(side_num.get,pair)
    assert ((a-b)&3)==2
    for delta in (1,3):
        na=(a+delta)&3; nb=(b+delta)&3
        assert ((na-nb)&3)==2

print('PASS: SWIRLY CANDY rotates each two-sphere hub as one rigid paired mechanism')
print(f'PASS: all hub annuli are recoverable and contain {soft_in_annulus} destructible path cells')
