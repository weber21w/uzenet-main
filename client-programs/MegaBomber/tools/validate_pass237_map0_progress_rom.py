#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text()
assert 'BootFsProgress' not in b and 'LOADING' not in b
assert 'boot_progress_' not in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in b
assert 'BootFsWaitRenderBoundary();' in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in b
assert 'RamifyFont' not in b and 'CompPrint' not in b and 'FillScreen' not in b
print('PASS current: MAP0 cold preload remains black and keeps Mode 3 disabled for the bulk transfer')
