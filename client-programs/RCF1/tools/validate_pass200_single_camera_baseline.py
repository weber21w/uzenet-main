#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
mk=(r/'default/Makefile').read_text()
main=(r/'RcProAm.c').read_text()
checks={
 'normal build is true single-camera':'M18_DISPLAY_LIST ?= 0' in mk,
 'normal build omits view masks':'M18_SPRITE_VIEW_MASKS ?= 0' in mk,
 'split path retained as explicit target':'split-test:' in mk and 'M18_DISPLAY_LIST=1 M18_SPRITE_VIEW_MASKS=1 all' in mk,
 'two-car workload unchanged':'#define TEST_CAR_COUNT 2u' in main,
 'sprite pool retained':'M18_RAM_TILES ?= 36' in mk or 'M18_RAM_TILES ?= 18' in mk,
 'fast palette blitter retained':'M18_SPRITE_PALETTES ?= 1' in mk and 'M18_SPRITE_FLIPS ?= 1' in mk,
 'video guard remains off':'M18_LOADING_RASTER ?= 0' in mk,
}
for n,v in checks.items(): print(('PASS' if v else 'FAIL')+': '+n)
if not all(checks.values()): raise SystemExit(1)
