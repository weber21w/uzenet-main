#!/usr/bin/env python3
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
video = (root / 'ba_video.h').read_text()
render = (root / 'ba_render.h').read_text()
asm = (root / 'kernel_patch/blockattackMode20/videoMode20.s').read_text()

def macro(text, name):
    m = re.search(rf'#define\s+{name}\s+(\d+)u', text)
    assert m, name
    return int(m.group(1))

assert macro(render, 'BA_SCREEN_TILES_W') == 30
assert macro(render, 'BA_P1_FIELD_TILE_X') == 1
assert macro(render, 'BA_P2_FIELD_TILE_X') == 17
assert macro(video, 'BA_FIELD_P1_TILE_X') == 1
assert macro(video, 'BA_FIELD_P2_TILE_X') == 17
assert macro(video, 'BA_FIELD_CENTER_GAP_X') == 13
assert macro(video, 'BA_FIELD_CENTER_GAP_W') == 4

# 1 bg + 12 P1 + 4 center + 12 P2 + 1 bg = 30 output tiles.
assert 'tile       0: background gutter' in asm
assert 'tiles  1..12: P1 field' in asm
assert 'tiles 13..16: center vram[] gap' in asm
assert 'tiles 17..28: P2 field' in asm
assert 'tile      29: background gutter' in asm
assert 'ldd r11,Y+29' in asm
assert 'ldi r19,13' in asm

video_c = (root / 'ba_video.c').read_text()
assert 'BA_VideoScreenTileToField' in video_c
assert 'tx >= BA_FIELD_P1_TILE_X' in video_c
assert 'tx - BA_FIELD_P1_TILE_X' in video_c
# Old origin-zero field tests would misclassify the left gutter as gameplay.
assert 'if (tx < BA_FIELD_TILE_COLS)' not in video_c

# Static line is exactly 30 emitted tile macros: 1 gutter + 12 + 4 + 12 + 1.
line = asm.split('render_gameplay_field_line:', 1)[1].split('\n\t; Restore top-level field-rendered flag.', 1)[0]
emits = [ln.strip() for ln in line.splitlines() if ln.strip().startswith('BA_TILE_')]
assert len(emits) == 30, len(emits)
assert emits[-1].startswith('BA_TILE_LAST')

print('NTSC-safe layout: one background gutter per side, wells remain 12 tiles wide')
