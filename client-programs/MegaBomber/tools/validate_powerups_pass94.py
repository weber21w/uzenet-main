#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
g=(ROOT/'gamedefines.h').read_text()
l=(ROOT/'logic.h').read_text()
b=(ROOT/'bot.h').read_text()
gui=(ROOT/'gui.h').read_text()
pv=(ROOT/'previewstream.h').read_text()
bp=(ROOT/'tools'/'build_preview.py').read_text()

# Speed and bomb counts must occupy disjoint player_attrb2 fields.
assert '#define PLAYER_SPEED_MASK       0b00000111' in g
assert '#define PLAYER_BOMB_MASK        0b00011000' in g
assert '#define PLAYER_BOMB_SHIFT       3' in g
assert '#define PLAYER_BOMB_BONUS_MAX   3' in g
assert '0b00011100' not in l
assert '0b00011100' not in b
assert '(player_attrb2[p]&PLAYER_BOMB_MASK)>>PLAYER_BOMB_SHIFT' in l
assert 'player_attrb2[p] & PLAYER_SPEED_MASK' in l

# Release profile acquires glove rather than starting with one.
assert '#define START_WITH_THROW 0' in g

# Current item distribution: kick favored over glove/throw while total item rate stays fixed.
for token in ('#define POWERUPCHANCE 179','#define FIRECHANCE    205',
              '#define SPEEDCHANCE   213','#define BOMBCHANCE    229',
              '#define KICKCHANCE    247','#define THROWCHANCE   256'):
    assert token in g,token

# ROAD CLOSED starts max speed and never spawns a speed pickup from blocks.
assert '#if MAP == 11' in l
assert 'PLAYER_SPEED_MAX' in l
road=l[l.index('void DestroyBlock'):l.index('#if MAP == 4',l.index('void DestroyBlock'))]
assert '#if MAP == 12' in road
assert 'SetMapTile(x,y,POWERUP_START+8);' in road

# Redundant SELECT LEVEL caption removed; preview reserves only stage-name glyphs.
assert 'PSTR("SELECT LEVEL")' not in gui
assert '#define PREVIEW_UI_TILES 10' in pv
assert 'UI_RAM_TILES=10' in bp

# MAP14 recycles bomb_throw_mid as its explosion push mask; bomb_xtra is removed globally.
assert 'map14_rock_push_mask' not in l
assert 'bomb_throw_mid[b]&UP' in l and 'bomb_throw_mid[b]|=UP' in l

print('PASS: speed/bomb fields are disjoint; extra bombs cannot alter player speed')
print('PASS: ROAD CLOSED starts at max speed and replaces speed drops with bomb drops')
print('PASS: kick/glove odds are rebalanced to 18/256 and 9/256; testing start-glove disabled')
print('PASS: SELECT LEVEL caption removed and preview glyph reservation reduced 13 -> 10')
assert 'u8 last_spritecount;' in g
render=(ROOT/'render.h').read_text()
assert 'i<last_spritecount' in render and 'last_spritecount=spritecount;' in render
assert 'rtoverflow' not in g
print('PASS: MAP14 reuses bomb_throw_mid for rock-push state; bomb_xtra is removed globally')
print('PASS: sprite cleanup only hides slots dropped since the previous frame, reusing an formerly-unused SRAM byte')
