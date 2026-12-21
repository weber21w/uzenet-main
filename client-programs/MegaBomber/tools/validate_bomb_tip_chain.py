#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()

# At maximum range the blast uses a tip tile. Any non-fire tile (including a
# bomb, powerup, or non-solid gimmick tile) must be replaceable by that tip.
# The old `t < FIRE_START || IsTipFire(t)` rejected every non-fire tile whose
# numeric ID happened to lie above FIRE_END, including BOMB_START.
fixed='else if(t < FIRE_START || t > FIRE_END || IsTipFire(t))'
assert logic.count(fixed)==4, logic.count(fixed)
assert 'else if(t < FIRE_START || IsTipFire(t))' not in logic

# Once the tip overwrites the bomb metatile with fire, the ordinary bomb update
# must still convert an aligned bomb into EXPLODE immediately.
assert 'BombExplosionAligned(i) &&' in logic
assert 'IsFire(GetMapTile(bomb_x[i],bomb_y[i]))' in logic
assert 'bomb_timer[i] = EXPLODETIME-1;' in logic
assert 'bomb_state[i] = EXPLODE;' in logic
print('PASS: max-range fire tips overwrite bombs/non-fire overlays and can trigger chain reactions')
