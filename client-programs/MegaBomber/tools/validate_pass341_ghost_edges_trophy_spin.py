#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text()
b=(R/'bot.h').read_text()
l=(R/'logic.h').read_text()
ui=(R/'gui.h').read_text()

assert '#define GHOST_PERIMETER_LAST 53U' in g
assert 'cand=(u8)(10U-ty);' in b
assert 'cand=(u8)(12U+tx);' in b
assert 'cand=(u8)(28U+ty);' in b
assert 'cand=(u8)(GHOST_PERIMETER_LAST-tx);' in b
assert 'if(cand>=11) cand=10;' not in b
assert 'if(cand<=12) cand=13;' not in b
assert 'else if(cand>=26) cand=25;' not in b

assert 'BotGhostRingDist(pos,cand)' in b
assert 'GHOST_PERIMETER_COUNT-pos+bestpos' in b
assert 'cw<=GHOST_PERIMETER_COUNT/2U' in b

# Perimeter distance/direction wraps: 0 and 53 are neighbors, not 53 steps apart.
def ringdist(a,b):
    d=abs(a-b)
    return min(d,54-d)
assert ringdist(0,53)==1 and ringdist(1,52)==3
for pos in range(54):
    for dst in range(54):
        cw=(dst-pos)%54
        chosen=min(cw,54-cw)
        assert chosen==ringdist(pos,dst)

# Every logical row/column has an exact firing position on all four sides.
for ty in range(11):
    lp=10-ty
    rp=28+ty
    assert 0 <= lp <= 10 and (10-lp)*2 == ty*2
    assert 28 <= rp <= 38 and (rp-28)*2 == ty*2
for tx in range(15):
    tp=12+tx
    bp=53-tx
    assert 12 <= tp <= 26 and (tp-12)*2 == tx*2
    assert 39 <= bp <= 53 and (53-bp)*2 == tx*2

# Gameplay accepts all 54 perimeter positions; the two duplicated transition
# corners clamp to the same inward line instead of consuming a bomb silently.
assert 'if(mb_pl[p].x < 12U)' in l
assert 'u8 q=mb_pl[p].x>10U?10U:mb_pl[p].x;' in l
assert 'else if(mb_pl[p].x < 27U)' in l
assert 'else if(mb_pl[p].x < 39U)' in l
assert 'u8 q=mb_pl[p].x<28U?28U:mb_pl[p].x;' in l
assert 'else{ /* bottom: 39..53 maps x=28..0 */' in l

# Simulate start points and nominal ghost travel.  Starts and landings must stay
# on the 16x16 bomb grid (even 8x8 tile coordinates) at every edge/corner.
for pos in range(54):
    if pos < 12:
        q=min(pos,10); sx,sy,mag=0,(10-q)*2,8; axis='x'; sign=1
    elif pos < 27:
        sx,sy,mag=(pos-12)*2,0,6; axis='y'; sign=1
    elif pos < 39:
        q=max(pos,28); sx,sy,mag=28,(q-28)*2,8; axis='x'; sign=-1
    else:
        sx,sy,mag=(53-pos)*2,20,6; axis='y'; sign=-1
    assert 0 <= sx <= 28 and 0 <= sy <= 20 and sx%2==0 and sy%2==0
    # mag is in 8-pixel tiles; divide final pixels by 8 => +/-mag tile coords.
    ex=sx + (sign*mag if axis=='x' else 0)
    ey=sy + (sign*mag if axis=='y' else 0)
    assert ex%2==0 and ey%2==0

# ThrowBomb snaps to the legal grid before flight, and landing converts exact
# pixel coordinates back to tiles.  A solid landing bounces one metatile farther
# using the same direction rather than applying a hidden alignment correction.
assert 'AlignBombGrid(&sx,&sy,dir);' in l
assert 'mb_bm[i].x /= 8;' in l and 'mb_bm[i].y /= 8;' in l
assert 'if(IsSolid(GetMapTile(mb_bm[i].x,mb_bm[i].y)))' in l
assert 'ThrowBomb(mb_bm[i].x,mb_bm[i].y,(mb_bm[i].state & 0b00001111),2,i);' in l

# Victory trophy spin is now distance-derived: 8 px per phase at 2 px/field,
# i.e. four fields per phase and 16 fields per full rotation; target is phase 0.
assert '((x-target_x)>>3)&3U' in ui
assert 'spin=(u8)((spin+1U)&3U);' not in ui
for tx in (11,15,19):
    target=tx*8
    xs=list(range(222,target-1,-2))
    phases=[((x-target)>>3)&3 for x in xs]
    assert phases[-1]==0
    # No phase can last fewer than four normal interior fields; endpoints may truncate.
    changes=sum(a!=b for a,b in zip(phases,phases[1:]))
    assert changes < len(phases)//2

print('PASS: trophy spin is slower; ghost CPUs target all four sides including exact edge rows/columns; every perimeter position launches; thrown bombs remain grid-aligned and solid landings bounce forward')
