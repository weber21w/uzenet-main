#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
errors=[]

def need(cond,msg):
    if not cond: errors.append(msg)

png=root/'assets/test_sprite.png'
im=Image.open(png).convert('RGB')
need(im.size==(16,16),'test sprite must remain 16x16')
need((255,0,212) in set(im.getdata()),'pink RGB(255,0,212) transparency key missing')

c=(root/'RcProAm.c').read_text()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mode=(root/'rcproam_spivram_mode.c').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
mk=(root/'default/Makefile').read_text()

for token in ['build_test_sprite_overrides',
              'rcproam_test_sprite_mask','rcproam_test_sprite_pixels']:
    need(token in c,f'RcProAm.c missing {token}')
need(('RcProAmVmAllocRamTile' in c or 'rcproam_vm_ram_tile_cell[ri]' in c),
     'RcProAm.c missing RAM-tile allocation path')
need(('RcProAmVmCommitPreparedHeads();' in c or 'RcProAmVmCommitPreparedHeadsFast();' in c),
     'RcProAm.c missing prepared-head commit')
need('test_sprite.o' in mk,'Makefile does not link test_sprite.o')
need('call rcproam_vm_render_scanline_hot' in asm,'active raster does not call ROM/RAM hot renderer')
need('push r20' in asm and 'push r21' in asm and 'pop  r21' in asm and 'pop  r20' in asm,
     'outer frame registers are not preserved around ROM/RAM renderer')
need(('WAIT r19,27' in asm or 'WAIT r19,26' in asm),'edge-load timing compensation missing')
need(('WAIT r19,23 - CENTER_ADJUSTMENT' in asm or 'WAIT r19,25 - CENTER_ADJUSTMENT' in asm),'post-raster compensation missing')
need('RCPROAM_VM_RAM_TILES 36' in h and 'RCPROAM_VM_BUFFER_BANKS' not in h,
     'single-buffer 36-tile RAM geometry missing')
need('RcProAmVmBuildRamTileStream' in mode and 'RcProAmVmBuildHotRows' in mode,
     'RAM override stream/hot-row builders missing')

# A 16x16 screen-space sprite under 0..7 fine scroll can span at most 3x3
# source cells; the single scratch pool must provide at least nine tiles.
for fx in range(8):
    for fy in range(8):
        cells=set()
        for y in range(16):
            for x in range(16):
                sx=fx+112+x; sy=fy+104+y
                cells.add((sx>>3,sy>>3))
        need(len(cells)<=9,f'fine phase {fx},{fy} touches {len(cells)} tiles')
        need(len(cells)<=36,f'fine phase {fx},{fy} exceeds default RAM-tile pool')

opaque=sum(1 for p in im.getdata() if p!=(255,0,212))
need(opaque==220,f'expected 220 opaque test-sprite pixels, got {opaque}')

if errors:
    for e in errors: print('ERROR:',e)
    raise SystemExit(1)
print('pass152/155 sprite overlay validation: OK')
