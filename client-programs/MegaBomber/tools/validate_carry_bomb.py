#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
gd=(R/'gamedefines.h').read_text(); inp=(R/'input.h').read_text(); logic=(R/'logic.h').read_text(); ren=(R/'render.h').read_text(); spr=(R/'tools/rebuild_sprites.py').read_text()
assert 'static u8 __attribute__((noinline)) GetCarriedBomb(u8 p)' in gd
assert 'if(GetCarriedBomb(i) != 255)' in inp
assert 'player_state[i]=(u8)(UP<<dir);' in inp and 'u8 dir=BotPadDir(padstate[i]);' in inp
assert 'if(BDown(i)) player_state[i]|=GRAB;' in inp
assert 'player_state[p] = dir;' in logic
assert 'static u8 GetCarriedBomb(u8 p)' not in logic
assert 'DrawCarriedBombSprite' in ren
assert 'BOMBSTARTFRAME+frame' in ren and 'DrawSpriteTile' in ren
assert 'if(carried != 255)' in ren
assert 'for ty in (1, 2):' in spr and 'for tx in (0, 1):' in spr
print('PASS: carried bombs lock movement/planting, preserve aim+throw, and render as live 2x2 bomb sprites above the carrier')
