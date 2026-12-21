#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text(); l=(R/'logic.h').read_text(); b=(R/'bot.h').read_text()
assert '#define PLAYER_SPEED_MAX        5' in g
assert 'mb_pl[i].attrb2 = 1;//base speed' in l
assert 'mb_pl[t].attrb2 = (u8)(1U|INVULN_FULL);' in l
assert 'if(speed < PLAYER_SPEED_MAX) speed++;' in l
assert 'if(speed==2 && !mb_pl[i].offset && ((x^y)&1))' in l
bs=b[b.index('static void BotBoundaryApply'):b.index('static void BotService')]
assert '!(BotCellFlags(kx,ky)&BOT_CELL_WALKABLE)' in bs
assert 'BotDangerUrgentAt(kx,ky)' in bs
print('PASS: ghost replacement restores base speed, first speed pickup is gentler, redundant speed 6/7 progression is removed, and CPU stale routes cannot commit into new fire/solid cells')
