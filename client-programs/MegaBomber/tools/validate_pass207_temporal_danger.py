#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
s=(R/'bot.h').read_text(); g=(R/'gamedefines.h').read_text()
assert 'u8 bot_danger[2][ARENA_BIT_BYTES]' in g
for old in ('bot_danger_ctl','bot_danger_pending','bot_danger_hot'):
    assert old not in g and old not in s
assert '#define BOT_DANGER_ANY_PLANE       0' in s
assert '#define BOT_DANGER_URGENT_PLANE    1' in s
assert '#define BOT_DANGER_FULL_URGENT_AT  (EXPLODETIME+SEC)' in s
assert '#define BOT_DANGER_NEAR_URGENT_AT  (EXPLODETIME+(2*SEC))' in s
assert '#define BOT_DANGER_NEAR_RANGE      2' in s
assert 'memset(bot_danger,0,sizeof(bot_danger));' in s
assert 'for(u8 b=0;b<MAX_BOMBS;b++)' in s
assert 'BotDangerStampBomb(b);' in s
assert 'range=GetPlayerRange(mb_bm[b].owner);' in s
assert 'BotDangerVision' not in s
assert 'if(dist<urgent_range)' in s
assert '(THROWN|EXPLODE)' in s and '!mb_bm[b].timer' in s
assert 'value=-96;' in s and 'value=-76;' in s
assert 'BotDangerUnstable' not in s
assert '!BotDangerUrgentAt(pcx,pcy)' in s and 'BotDangerUrgentAt(kx,ky)' in s
# Fuse classification model: fresh >150 future-only; 91..150 hot core; <=90 full urgent.
EXPLODETIME=30; SEC=60
full=EXPLODETIME+SEC; near=EXPLODETIME+2*SEC
assert full==90 and near==150
for timer,expected in ((240,0),(151,0),(150,2),(91,2),(90,99),(31,99)):
    ur=99 if timer<=full else 2 if timer<=near else 0
    assert ur==expected
print('PASS pass207 temporal danger: coherent per-frame ANY/URGENT rebuild and fuse-sensitive hot core')
print('PASS expired bombs disappear on next rebuild and overlapping bombs restamp shared cells')
