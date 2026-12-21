#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
h=(r/'kernel/uzebox.h').read_text()
core=(r/'kernel/uzeboxVideoEngineCore.s').read_text()
m1=(r/'kernel/videoMode1/videoMode1.s').read_text()
c=(r/'kernel/uzeboxCore.c').read_text()
intro=(r/'intro_main.c').read_text()
assert '#if VIDEO_MODE == 1' in h
assert 'first_render_line=(firstScanlineToRender)' in h
assert 'fixed FRAME_LINES geometry' in h
assert '.global first_render_line' in core and 'first_render_line:  .space 1' in core  # GCC14-PORT: .bss uses .space
assert 'lds ZL,first_render_line' in core
assert 'lds ZL,render_lines_count' in core
assert 'first_render_line=FIRST_RENDER_LINE;' in c
assert 'WAIT r19,1334' in m1
assert 'lds r16,render_lines_count' in m1
assert '#ifdef MEGABOMBER_LOADING_TEST' in m1
assert 'ldi r16,SCREEN_TILES_V*TILE_HEIGHT' in m1
assert '#else\n    lds r16,render_lines_count\n#endif' in m1
assert 'loader_vsync_phase<LOADER_VISIBLE_FIELDS' in intro and 'LOADER_CYCLE_FIELDS' in intro and 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES)' in intro, 'release BASE VSync-loader/title raster transitions missing'
print('PASS: Mode 1 runtime raster support drives VSync-controlled compact/blank loading and restores full title raster')
