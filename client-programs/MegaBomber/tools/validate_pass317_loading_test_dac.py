#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'loading_test.c').read_text()
mk=(root/'default/Makefile.loadingtest').read_text()
checks=[
    ('FadeIn(0,false);' in main,'standalone Mode-1 test never enables the DAC'),
    ('BootFs' not in main and 'spiram' not in main.lower(),'standalone Mode-1 test is no longer isolated'),
    ('SCREEN_TILES_V=3' in mk and 'VRAM_TILES_V=3' in mk,'standalone Mode-1 test is not fixed 30x3'),
]
for ok,msg in checks:
    if not ok: raise SystemExit('FAIL: '+msg)
print('PASS: standalone loading.png + bar test explicitly enables video DAC and remains isolated')
