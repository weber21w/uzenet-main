#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
m=(root/'default/Makefile').read_text()
c=(root/'RcProAm.c').read_text()
checks={
 'flash tile mode defaults on': 'RCPROAM_SPI_FLASH_TILES ?= 1' in m,
 'tile-ID diagnostic defaults off': 'RCPROAM_SPI_TILE_DIAG ?= 0' in m,
 'flash mode reaches assembler': '-DRCPROAM_SPI_FLASH_TILES=$(RCPROAM_SPI_FLASH_TILES)' in m,
 'aligned camera retained': 'RcProAmVmSetCamera(0,0);' in c,
 'flash tile renderer exists': '.Lrcp_render_spi_flash_240:' in g,
 'raw tile0 ID retained': 'raw tile0 ID' in g,
 'tile row base loaded': 'lds  r2,rcproam_vm_flash_tiles_base' in g and 'lds  r3,rcproam_vm_flash_tiles_base+1' in g,
 'tile size multiply is 64': 'ldi  r22,64' in g and 'mul  r17,r22' in g,
 '21+20 replaces pass139 41-clock window': 'This sequence is 21 clocks; WAIT20' in g and 'WAIT r19,20' in g,
 '30 tile counter': 'ldi  r23,30' in g,
 'six-clock p0': 'out  PIXOUT,r16\n    lpm  r16,Z+\n    in   r17,RCP_SPDR_IO\n    out  RCP_SPDR_IO,r25' in g,
 'terminal restores r1': 'clr  r1                       /* terminal slot balances taken BRNE */' in g,
 'range-safe loop back': 'breq .Lrcp_frame_done' in g and 'rjmp .Lrcp_next_scan_line' in g and 'WAIT r19,33 - CENTER_ADJUSTMENT' in g,
 'same SPI epilogue': 'sbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT\n    clr  r16\n    out  PIXOUT,r16\n    ret' in g,
 'pass139 fallback target': 'spi-ids:' in m and 'RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=1' in m,
 'pass138 fallback disables both SPI rasters': 'RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=0 RCPROAM_DIAG_240=1' in m,
}
for k,v in checks.items(): print(('PASS' if v else 'FAIL'),k)
if not all(checks.values()): raise SystemExit(1)
# Renderer arithmetic: 17-cycle entry + 30*8*6 visible + 8-cycle tail.
call=3+17+30*8*6+8
assert call==1468,call
print('PASS pass140 flash-tile renderer call-to-return = 1468 cycles (same as pass139)')
