from pathlib import Path
r=Path(__file__).resolve().parents[1]
m=(r/'default/Makefile').read_text()
c=(r/'RcProAm.c').read_text()
checks={
    '18 tile default':'M18_RAM_TILES ?= 18' in m,
    'two cars':'#define TEST_CAR_COUNT 2u' in c,
    '18 tile requirement':'TEST_CAR_COUNT*9u' in c,
    'single camera retained':'M18_DISPLAY_LIST ?= 0' in m,
    'no loading raster retained':'M18_LOADING_RASTER ?= 0' in m,
    'palette path retained':'M18_SPRITE_PALETTES ?= 1' in m,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL')+': '+k)
if bad: raise SystemExit('FAIL Pass201: '+', '.join(bad))
