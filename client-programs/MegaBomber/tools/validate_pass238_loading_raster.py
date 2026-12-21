#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); h=(R/'kernel/uzebox.h').read_text()
assert 'BootFsProgress' not in b and 'LOADING' not in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,8U);' not in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in b
assert 'fixed FRAME_LINES geometry' in h
print('PASS current: cold load uses only Mode 3 render-off/full states and no slow loading heartbeat')
