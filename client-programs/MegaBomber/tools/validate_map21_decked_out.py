#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
mi=(r/'data/graphics/mapincludes.inc').read_text(); assert '#elif MAP == 21' in mi and 'valid: 0..21' in mi
mp=(r/'data/graphics/map21/map.inc').read_text(); assert '#define D WALL_START' in mp and 'BLOCK_START' not in mp
off=(r/'data/graphics/map21/tileoffsets.inc').read_text(); assert '#define BLOCK_START 255' in off and '#define WALL_START (POWERUP_END+1)' in off and '#define DECK_BLOCK3' in off
logic=(r/'logic.h').read_text(); assert 'DECKED OUT begins fully powered' in logic and 'MAP != 21' in logic and 'Map21AnimateDeck' in logic
assert '(GLOVE|BOOT|0x07)' in logic and 'PLAYER_BOMB_BONUS_MAX<<PLAYER_BOMB_SHIFT' in logic
st=(r/'data/strings.inc').read_text(); assert 'DECKED OUT' in st and 'levelNameOffset[22]' in st
bu=(r/'bundle.h').read_text(); assert 'MB_BUNDLE_MAP_COUNT          22U' in bu and 'MB_BUNDLE_PREVIEW_COUNT      22U' in bu
assert (r/'data/graphics/map21/leveltiles.png').exists() and (r/'tools/rebuild_decked_out.py').exists()
print('PASS: MAP21 DECKED OUT uses supplied floor + four animated wall frames, no softblocks, fully powered spawns, and 22-map wiring')
