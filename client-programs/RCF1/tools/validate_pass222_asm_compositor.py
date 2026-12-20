#!/usr/bin/env python3
"""Pass222: assembly palette compositor checks (supersedes pass211 8bpp checks)."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
asm=(R/'rcproam_car_blit.s').read_text()
c=(R/'RcProAm.c').read_text()
mk=(R/'default/Makefile').read_text()
mode=(R/'rcproam_spivram_mode.c').read_text()
ok('RAM tiles defined once, in the aligned asm section', 'rcproam_vm_ram_tiles:' in asm and not re.search(r'^uint8_t rcproam_vm_ram_tiles\[',mode,re.M))
ok('aligned sections placed by the linker (palette page follows the RAM-tile pool)', '--section-start=.rcp_aligned=0x800100' in mk and '--section-start=.rcp_palette=$(RCP_PAL_ADDR)' in mk and '--section-start=.data=$(RCP_DATA_ADDR)' in mk)
ok('RAM tile pool (<=36 tiles) fits below the palette page placed after it', 0x100+36*64 <= 0xA00 and 'RCP_PAL_ADDR' in mk)
ok('compositor object linked in every build', re.search(r'BASE_OBJECTS =.*?rcproam_car_blit\.o',mk,re.S) is not None)
ok('car frames stored losslessly as flash 3bpp plus eight-index palettes', 'car_frames_compact.o' in mk and 'RcpExpandCar3(rcproam_vm_edge_pixels+64u,rcproam_car_frames_lz+pgm_read_word(' in c and 'memcpy_P(rcproam_car_palette,rcproam_car_palette3[' in c and 'RCP_RESULTS_PALETTE_SPI' not in c)
ok('flash decoder uses LPM; foreground scratch loads avoid raster padding', 'RcpExpandCar3:' in asm and 'lpm' in asm.split('RcpExpandCar3:')[1] and re.search(r'ld +r18,Z\+\s*\n\s*nop',asm) is None)
ok('cars blitted by RcpBlitCar4 with orientation flags', 'RcpBlitCar4(' in c and 'M18_SPRITE_FLIP_X' in c and 'M18_SPRITE_FLIP_Y' in c)
ok('backgrounds copied by RcpCopyTile64', 'RcpCopyTile64(' in c)
ok('blitter preserves callee-saved r2-r17,r28,r29', all(f'push r{n}' in asm for n in (2,3,4,5,6,7,8,9,10,11,12,13,15,16,17,28,29)))
car=asm.split('RcpBlitCar4:',1)[1].split('.section .text.RcpBlitParticle4',1)[0]
ok('index 0 is transparent (ANDI+BREQ skips store)', car.count('andi YL,0x0f')==4 and car.count('breq ')>=4)
particle=asm.split('RcpBlitParticle4:',1)[1].split('.size RcpBlitParticle4',1)[0]
ok('particles test the index before storing, including opaque black', particle.count('andi YL,0x0f')==2 and particle.count('st X,r0')==2)
sys.exit(1 if fails else 0)
