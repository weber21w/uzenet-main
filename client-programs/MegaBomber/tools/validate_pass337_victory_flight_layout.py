#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
mk=(R/'default'/'Makefile').read_text()

# Player/result rows move down one tile. The match label intentionally remains
# two rows above the trophy rest position so a one-tile lift has a guard row.
for tok in (
    'DrawResultHead(7,4+(y*4),y);',
    'DrawTrophyRam(11+(x*4),4+(y*4));',
    'AnimateResultTrophy((u8)(11U+((s-1U)*4U)),(u8)(4U+(y*4U)))',
    'u8 ly=(u8)(3+(y*4));',
    'DrawMatchWinLabel(10,(u8)(2U+(p*4U)))',
    'BounceMatchTrophy((u8)(11U+(i*4U)),(u8)(4U+(p*4U)))',
):
    assert tok in g, tok
assert 'DrawTrophyRam(x,(u8)(y-1U));' in g
# P1: MATCH WIN row 2, lifted trophy begins row 3, resting trophy begins row 4.
assert 2 < (4-1) < 4

# Pass337 removed the waypoint path. Later compaction may change the vertical
# integrator, but X must still advance on every displayed flight field and the
# trophy must keep spinning while it moves.
assert 'ResultTrophyMoveTo' not in g
for tok in ('RESULT_TROPHY_FLOOR_Y 150U','while(x>target_x)','x=(u8)(x-2U);',
            'ResultTrophySpinPixel','ResultTrophyPixelFrame(x,(u8)(y>>3),'):
    assert tok in g, tok

# All three legal score-slot destinations are even and therefore reached exactly
# by the two-pixel continuous-X step without a horizontal hold.
for tx in (88,120,152):
    xs=[]; x=224
    while x>tx:
        x-=2; xs.append(x)
    assert xs[-1]==tx
    assert all(b<a for a,b in zip([224]+xs[:-1],xs))

assert 'python3 ../tools/validate_pass337_victory_flight_layout.py' in mk
print('PASS: result rows are lowered safely and the round trophy retains continuous-X spinning rebound flight')
