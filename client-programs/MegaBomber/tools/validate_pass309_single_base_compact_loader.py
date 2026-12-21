#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
mi=(root/'default/Makefile.intro').read_text()
intro=(root/'intro_main.c').read_text()
bundle=(root/'bundle.h').read_text()
assert '-f Makefile.loader' not in mk, 'separate loader makefile build path returned'
assert 'MB4TITLE.UZE' not in mk, 'split title artifact returned'
assert '--title-uze' not in mk, 'bundle still expects a separate title record'
assert 'cp MB4INTRO.UZE mb4intro_patch.uze' in mk
assert 'rm -f MB4INTRO.UZE' in mk
assert 'rm -f MBINTRO.UZE' in mk
assert '-DSCREEN_TILES_V=22' in mi and '-DVRAM_TILES_V=22' in mi
assert '#define MB_BUNDLE_MAP_RECORD_BASE     1U' in bundle
assert 'FRONTEND_PHASE_LOADING' in intro and 'FrontendVsyncCallback' in intro and 'LOADER_VISIBLE_FIELDS' in intro and 'LOADER_CYCLE_FIELDS' in intro and 'loader_vsync_phase<LOADER_VISIBLE_FIELDS' in intro, 'loading visibility is not owned by the VSync callback'
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES)' in intro, 'BASE does not restore full title raster after loading'
assert '#define LOADER_Y 0U' in intro and '#define LOADER_RENDER_LINES' in intro, 'loader top origin/runtime-raster definition missing'
assert 'BootFsIntroLoadStep(void)' in (root/'bootfs.c').read_text()
assert (root/'data/graphics/loading.png').is_file()
print('PASS: one 30x22 Mode-1 BASE owns intro+loader+title; loading raster cadence is VSync-driven and title restores full raster')
