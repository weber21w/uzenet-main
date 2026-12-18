#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
m=(root/'default/Makefile').read_text()
c=(root/'RcProAm.c').read_text()
checks={
 'pass139 SPI tile diagnostic retained': 'RCPROAM_SPI_TILE_DIAG ?= 0' in m and 'spi-ids:' in m,
 'stock control remains default audio': 'RCPROAM_ADPCM4 ?= 0' in m,
 'aligned test camera': 'RcProAmVmSetCamera(0,0);' in c,
 'entry wait compensates ready trampoline': 'WAIT r16,1344' in g,
 '107-cycle SPI prearm documented': '107 cycles above + 39' in g,
 '39-cycle remaining prepad': 'WAIT r19,39' in g,
 '34-cycle compensated postwait': 'WAIT r19,34 - CENTER_ADJUSTMENT' in g,
 '28 pipelined tiles': '.rept 28\n        RCP_ID_TILE_PIPE' in g,
 'penultimate no-extra-launch tile': 'RCP_ID_TILE_PENULT' in g,
 'last tile no SPI': 'RCP_ID_TILE_LAST' in g,
 'six-clock plain pixel macro': 'out PIXOUT,r16\n    nop\n    nop\n    nop\n    nop\n    nop' in g,
 'SPI CS restored high': 'sbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT' in g,
 'control240 disables SPI rasters': 'RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=0 RCPROAM_DIAG_240=1' in m,
}
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'), k)
if not all(checks.values()): raise SystemExit(1)
print('PASS pass139 sequential SPI tile-ID timing/model checks')
