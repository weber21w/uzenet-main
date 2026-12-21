#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text(); logic=(R/'logic.h').read_text(); defs=(R/'gamedefines.h').read_text()
ms=gui.index('void MapSelectMenu()')
start=gui.index('if(pressed&(BTN_LEFT|BTN_RIGHT))',ms)
blk=gui[start:gui.index('}else if(pressed&BTN_B)',start)]
assert 'FadeOut(1,true);' in blk and 'MapSelectLoad(next)' in blk and 'FadeIn(1,false);' in blk
assert blk.index('FadeOut(1,true);') < blk.index('MapSelectLoad(next)') < blk.index('FadeIn(1,false);')
assert '#define MAGNET_GRACE_MARK 3' in defs
m=logic[logic.index('static void Map15KickGroundBombs'):logic.index('static void Map15Init')]
assert 'mb_bm[b].throw_mid=MAGNET_GRACE_MARK;' in m
impact=logic[logic.index('static u8 MovingBombImpactPlayer'):logic.index('static void StopMovingBombAtPlayer')]
assert 'mb_bm[b].throw_mid==MAGNET_GRACE_MARK && p==mb_bm[b].owner' in impact
assert '(mb_bm[i].throw_mid==KICK_GRACE_MARK || mb_bm[i].throw_mid==MAGNET_GRACE_MARK)' in logic
print('PASS: preview swaps fade fully to black; MAGNETRON bombs slide clear of their planter before owner collision resumes')
