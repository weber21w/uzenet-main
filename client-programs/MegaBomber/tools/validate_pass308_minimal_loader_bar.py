#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text(); lm=(R/'default/Makefile.loader').read_text(); l=(R/'loader_main.c').read_text(); b=(R/'bundle.h').read_text(); builder=(R/'tools/build_uze_bundle.py').read_text()
assert '-DSCREEN_TILES_V=3 -DVRAM_TILES_V=3 -DFIRST_RENDER_LINE=131' in lm
assert 'LOAD_BAR_Y 2U' in l and 'LOAD_BAR_W 24U' in l and 'Print(11,0,"LOADING")' in l
assert 'BootFsIntroLoadStep()' in l and 'WaitVsync(1)' in l
assert 'BootFsBootBase()' in l
assert '#define MB_BUNDLE_TITLE_RECORD        1U' in b and '#define MB_BUNDLE_MAP_RECORD_BASE     2U' in b
assert "--title-uze" in builder and 'out += read_uze(a.title_uze)' in builder
assert 'MB4LOADER.UZE' in mk and 'MB4TITLE.UZE' in mk
print('PASS: cold boot uses a 30x3 Mode-1 LOADING/progress raster, then title record 1; gameplay maps begin at record 2')
