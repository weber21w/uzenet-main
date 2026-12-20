#!/usr/bin/env python3
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
make = (root / 'default' / 'Makefile').read_text()
main = (root / 'main.c').read_text()
render = (root / 'ba_render.c').read_text()
header = (root / 'ba_render.h').read_text()
tile_h = (root / 'data' / 'blockattack_tiles.h').read_text()

assert 'P2_AI ?=' not in make and 'P2_FREEZE ?=' not in make, 'runtime title modes replace legacy compile-time P2 controls'
assert 'CURSOR_RAM_TILES := 8' in make, 'runtime VERSUS requires both cursor RAM-tile sets'
assert 'BA_TitleMenuInit(&ba_title_menu);' in main
assert 'BA_MENU_ACTION_SINGLE' in main and 'BA_MENU_ACTION_VERSUS' in main and 'BA_MENU_ACTION_UZENET' in main
assert 'BA_StartMatch(BA_FreshSeed(), 1u, ba_title_menu.ai_level' in main, 'SINGLE must enable CPU using menu difficulty'
assert 'BA_StartMatch(BA_FreshSeed(), 0u, BA_AI_LEVEL_DEFAULT' in main, 'VERSUS must disable CPU'
assert 'BA_GAME_MODE_VERSUS' in main and 'BA_InputDeviceButtons(1u)' in main
assert 'BA_ApplyCursorInput(&ba_vs.p1, &ba_input1, joy1);' in main, 'countdown must allow P1 cursor movement'
assert 'BA_BLOCK_MATCH_TILE' in render
assert 'BA_BLOCK_MATCH_CURSOR_TILE' not in render
assert 'BA_RenderUpdateCursorSprites(&ba_vs);' in main
assert 'SetSpritesTileBank(0u, (const char *)blockattack_tiles);' in main
assert '#define BA_TILE_MATCH_BLOCK_BASE 34u' in header
assert '#define BA_TILE_CURSOR_SPRITE_UL 69u' in header
assert '#define BLOCKATTACK_TILE_COUNT 218u' in tile_h
print('title/runtime-mode/mode3-cursor build contract: ok')
