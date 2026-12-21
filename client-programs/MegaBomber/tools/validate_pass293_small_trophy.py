#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re

R=Path(__file__).resolve().parents[1]
ph=(R/'previewstream.h').read_text()
pc=(R/'previewstream.c').read_text()
g=(R/'gui.h').read_text()
mk=(R/'default'/'Makefile').read_text()

im=Image.open(R/'data'/'graphics'/'gui'/'trophy-small.png')
assert im.size==(16,24), im.size
assert 'RAM_TILES_COUNT := 36' in mk
assert '#define RESULT_TROPHY_RAM_TILES 6U' in ph
assert '#define RESULT_LABEL_RAM_FIRST (RESULT_TROPHY_RAM_FIRST+RESULT_TROPHY_RAM_TILES)' in ph
assert '#define RESULT_ANIM_RAM_FIRST RESULT_LABEL_RAM_FIRST' in ph
assert '#define RESULT_ANIM_RAM_TILES (RAM_TILES_COUNT-RESULT_ANIM_RAM_FIRST)' in ph
assert 'RESULT_TROPHY_RAM_TILES*64U' in pc
assert 'void ResultPrepareLabels(u8 draw)' in pc
assert "{'W','I','N','E','R'}" in pc
assert "{'D','R','A','W'}" in pc
assert 'u8 under[12];' in g
assert 'ResultTrophyPixelFrame' in g and 'ResultTrophyBounceV' in g
assert 'ResultTrophySpinPixel' in g
assert 'ResultPrepareLabels(round_draw);' in g
assert 'DrawWinnerLabel' in g and 'vram[o+5]=RESULT_LABEL_RAM_FIRST+4;' in g

# TROPHY.DAT keeps the historical 512-byte first slot: six authored tiles then
# 128 zero bytes, so portrait/title offsets and the five-sector bundle stay put.
dat=(R/'data'/'TROPHY.DAT').read_bytes()
assert len(dat)==2504
assert dat[384:512]==bytes(128)
assert dat[2496:2504]==b'MBASSET5'

print('PASS: pass293 uses the 16x24 six-tile trophy, 12-tile smooth compositor, deferred full WINNER/DRAW labels, and still keeps 36 RAM tiles')
