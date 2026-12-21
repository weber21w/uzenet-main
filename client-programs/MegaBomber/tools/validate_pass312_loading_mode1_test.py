#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile.loadingtest').read_text()
mode=(root/'kernel/videoMode1/videoMode1.s').read_text()
main=(root/'loading_test.c').read_text()
inc=(root/'data/loading_mode1.inc').read_text()
im=Image.open(root/'data/graphics/loading.png')
bar=Image.open(root/'data/graphics/loadingbar.png')
checks=[
    (im.size==(128,24),'loading.png is not 128x24'),
    (bar.size==(8,72),'loadingbar.png is not 8x72'),
    ('SCREEN_TILES_V=3' in mk and 'VRAM_TILES_V=3' in mk,'loading test is not fixed 30x3 Mode 1'),
    ('FIRST_RENDER_LINE=131' in mk,'loading test is not centered for 24 lines'),
    ('AUDIO_OUT_HSYNC_CYCLES=144' in mk,'Mode-1 inline mixer timing is not charged as 144 cycles'),
    ('MEGABOMBER_LOADING_TEST=1' in mk,'diagnostic fixed-raster define missing'),
    ('ldi r16,SCREEN_TILES_V*TILE_HEIGHT' in mode,'fixed-height Mode-1 diagnostic path missing'),
    ('BootFs' not in main and 'spiram' not in main.lower() and 'SetRenderingParameters' not in main,'loading test accidentally includes loader/runtime-raster work'),
    ('FadeIn(0,false)' in main,'loading test never enables the video DAC'),
    ('LoadingTestBar' in main and '(char)0' in main,'loading test does not overlay the bar on image row zero'),
    ('LoadingMode1Tiles' in inc and 'LOADING_MODE1_W' in inc and 'LOADING_MODE1_H' in inc and 'LOADING_MODE1_BAR_BASE' in inc,'generated loading Mode-1/bar assets missing'),
]
for ok,msg in checks:
    if not ok:
        raise SystemExit('FAIL: '+msg)
print('PASS: isolated 30x3 Mode-1 loading.png diagnostic with overlaid top-left progress bar')
