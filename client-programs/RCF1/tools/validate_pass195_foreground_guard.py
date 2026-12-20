#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
app=(root/'RcProAm.c').read_text()
mk=(root/'default/Makefile').read_text()
gen=(root/'tools/build_car_assets.py').read_text()
assets=(root/'assets/car_sprites.c').read_text()
checks={
 'runtime guard enabled by default':'M18_LOADING_RASTER ?= 1' in mk and 'M18_LOADING_LINES ?= 192' in mk,
 'guard starts immediately after fresh vsync':app.rfind('WaitFreshVsync();') < app.rfind('m18_loading_raster=1u;') < app.rfind('ReadControllers();'),
 'guard covers sprite rebuild':app.rfind('M18ProcessSprites(sprites,TEST_CAR_COUNT);') < app.rfind('m18_loading_raster=0u;'),
 'BBGGGRRR car encoding':'return (b2 << 6) | (g3 << 3) | r3' in gen,
 'car assets regenerated':'0x05,0x05,0x05' in assets and '0xa4,0xa4' in assets,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if failed: raise SystemExit(1)
