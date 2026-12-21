#!/usr/bin/env python3
"""Validate pass332 roll-forward of historical loader validators."""
from pathlib import Path
from PIL import Image

R = Path(__file__).resolve().parents[1]


def need(ok, msg):
    if not ok:
        raise SystemExit('FAIL: ' + msg)

v307 = (R/'tools/validate_pass307_incremental_base_loader.py').read_text()
v309 = (R/'tools/validate_pass309_single_base_compact_loader.py').read_text()
v317 = (R/'tools/validate_pass317_loading_test_dac.py').read_text()
v324 = (R/'tools/validate_pass324_fast_loader_title_audio.py').read_text()
mk = (R/'default/Makefile').read_text()
loadmk = (R/'default/Makefile.loadingtest').read_text()
intro = (R/'intro_main.c').read_text()
img = Image.open(R/'data/graphics/loading.png')

need(img.size == (128,24), 'current loading.png is not the pass330 128x24 asset')
need("img.size==(96,40)" not in v307, 'pass307 validator still freezes obsolete 96x40 loading art')
need("INTRO_BAR_Y 5U" not in v309 and "LOADER_RENDER_LINES 48U" not in v309,
     'pass309 validator still freezes obsolete 48-line/bar-row-5 raster')
need("SCREEN_TILES_V=3" in v317 and "VRAM_TILES_V=3" in v317 and "30x6" not in v317,
     'pass317 validator still expects obsolete 30x6 diagnostic raster')
need("LOADER_RENDER_LINES 48U" not in v324 and "loader_vsync_phase<LOADER_VISIBLE_FIELDS" in v324 and "LOADER_CYCLE_FIELDS" in v324,
     'pass324 validator does not test VSync cadence independently of obsolete line count')
need("SCREEN_TILES_V=3" in loadmk and "VRAM_TILES_V=3" in loadmk and "30x3 / 24 lines" in loadmk,
     'loading-test Makefile comments/settings disagree with current 30x3 raster')
need("#define LOADER_RENDER_LINES 24U" in intro and "#define INTRO_BAR_Y 0U" in intro,
     'current intro loader is not the intended 24-line row-0 overlay')
for name in (
    'validate_pass330_prng_sprite_loader.py',
    'validate_pass331_arena_zero_edge_clip.py',
    'validate_pass332_validator_rollforward.py',
):
    need(('python3 ../tools/' + name) in mk, name + ' is not included in validate-adpcm4')

print('PASS: historical loader validators roll forward to current 128x24/30x3/24-line design')
print('PASS: release validation chain includes pass330, pass331, and pass332 checks')
