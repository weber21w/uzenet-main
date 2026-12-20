#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
main=(r/'RcProAm.c').read_text()
mk=(r/'default/Makefile').read_text()
checks={
    'diagnostic publishes exactly two cars': '#define TEST_CAR_COUNT 2u' in main,
    'red car retained': 'RCPROAM_CAR_PALETTE_RED' in main,
    'green car retained': 'RCPROAM_CAR_PALETTE_GREEN' in main,
    'blue/white sprite descriptors removed': main.count('M18Sprite sprites[TEST_CAR_COUNT]') == 1 and 'RCPROAM_CAR_PALETTE_BLUE][0] TEST_SPRITE_FLAGS_INIT' not in main and 'RCPROAM_CAR_PALETTE_WHITE][0] TEST_SPRITE_FLAGS_INIT' not in main,
    'two motion records': 'TestCarMotion motion[TEST_CAR_COUNT]={ {1,1},{1,1} };' in main,
    'two angle8 phases': 'uint8_t car_angle8[TEST_CAR_COUNT]={0u,64u};' in main,
    'same compositor path': main.count('M18ProcessSprites(sprites,TEST_CAR_COUNT);') >= 2,
    'same overrun guard retained': 'm18_loading_raster=1u;' in main and 'm18_loading_raster=0u;' in main,
    'two-car pool is sufficient': ('M18_RAM_TILES ?= 36' in mk or 'M18_RAM_TILES ?= 18' in mk),
}
bad=False
for name,ok in checks.items():
    print(('PASS' if ok else 'FAIL'),name)
    bad |= not ok
raise SystemExit(1 if bad else 0)
