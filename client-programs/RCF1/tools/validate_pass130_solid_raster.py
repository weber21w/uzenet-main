#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mk=(ROOT/'default/Makefile').read_text()
checks={
 'stable RCProAm default build root': (ROOT/'default/Makefile').is_file() and 'PROJECT = RcProAm' in mk,
 'solid diagnostic defaults enabled': 'RCPROAM_RASTER_DIAG ?= 1' in mk,
 'compile define is wired': '-DRCPROAM_VM_SOLID_RASTER_DIAG=$(RCPROAM_RASTER_DIAG)' in mk,
 'solid renderer exists': 'rcproam_vm_render_solid_hot:' in glue,
 'solid loop contains 240 pixels': 'ldi  r19,240' in glue,
 'solid pixel cadence is OUT/NOP/NOP/DEC/BRNE': 'out  PIXOUT,r16\n    nop\n    nop\n    dec  r19\n    brne .Lrcp_solid_pixel' in glue,
 'final branch is cycle balanced': 'brne .Lrcp_solid_pixel\n    nop' in glue,
 'SPI CS is closed after diagnostic line': 'sbi  RCPROAM_CS_IO,RCPROAM_CS_BIT' in glue,
 'normal tile renderer remains selectable': '#else\n    rcall rcproam_vm_render_scanline_hot\n#endif' in glue,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if bad: raise SystemExit(1)
print(f'PASS {len(checks)} pass130 solid-raster checks')
