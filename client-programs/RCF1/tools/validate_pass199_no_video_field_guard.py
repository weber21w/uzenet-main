#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
main=(root/'RcProAm.c').read_text()
checks={
    'normal build compiles loading raster out':'M18_LOADING_RASTER ?= 0' in mk,
    'storage test explicitly restores loading raster':'M18_STORAGE_PRELOAD=1 M18_LOADING_RASTER=1 M18_ADPCM4=0 all' in mk,
    'adpcm build explicitly restores loading raster':'M18_STORAGE_PRELOAD=1 M18_LOADING_RASTER=1 M18_ADPCM4=1 all' in mk,
    'fresh-vsync recovery retained':'static void WaitFreshVsync(void)' in main and 'ClearVsyncFlag();' in main,
    'controlled two-car workload retained':'#define TEST_CAR_COUNT 2u' in main,
    'guard remains conditional for storage builds':'#if M18_LOADING_RASTER' in main and 'm18_loading_raster=1u;' in main,
}
for name,ok in checks.items():
    print(('PASS' if ok else 'FAIL')+': '+name)
if not all(checks.values()):
    raise SystemExit(1)
