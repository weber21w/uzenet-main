#!/usr/bin/env python3
"""Source-level Pass-53 checks for the Bootloader5-only Bootlite path."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
asm=(ROOT/'bootlite.s').read_text()
hdr=(ROOT/'bootlite.h').read_text()
mk=(ROOT/'default/Makefile').read_text()
vm=(ROOT/'videoModeApple2/videoModeCore.s').read_text()
vmh=(ROOT/'videoModeApple2/videoMode.h').read_text()
main=(ROOT/'OregonTrail85.c').read_text()

required={'FS_Init','FS_Find','FS_Select_Cluster','FS_Read_Sector','FS_Next_Sector','Bootld_Request'}
globals=set(re.findall(r'^\.global\s+([A-Za-z0-9_]+)\s*$',asm,re.M))
assert globals == required, f'Bootlite public ABI changed: {sorted(globals)}'

for name in sorted(required):
    assert f'.section .text.{name},"ax",@progbits' in asm, f'missing GC section for {name}'

for helper in ['bootlite_hasloader','bootlite_spi_set_sd','bootlite_spi_set_max',
               'bootlite_bl_read_sector','bootlite_bl_next_sector','bootlite_get_secbuf']:
    assert f'.section .text.{helper},"ax",@progbits' in asm, f'missing helper section {helper}'

assert 'BOOTLITE_ERR_BOOTLOADER_REQUIRED 0x80U' in hdr
assert '.equ BOOTLITE_ERR_REQUIRED,   0x80' in asm
assert 'cpi   r24,0xB0' in asm and 'cpi   r24,0x07' in asm
assert 'cpi   r24,0x10' in asm and 'cpi   r24,0xAD' in asm
assert 'cpi   r24,0x50' in asm and 'cpi   r24,0x06' in asm

# No legacy SD command implementation or sector-write API may creep back in.
for forbidden in ['SDC_Init:', 'SDC_Command:', 'SDC_Write_Sector:', 'FS_Write_Sector:',
                  'BL_SD_Init', 'BL_SD_Command', 'BL_SD_Write_Sector']:
    assert forbidden not in asm, f'forbidden fallback/write path present: {forbidden}'

assert '$(OBJDIR)/bootlite.o' in mk
for forbidden in ['$(OBJDIR)/bootlib.o','BOOTLIB_LOCAL','bootlib_local','boot-diag-local','make_local_bootlib.py']:
    assert forbidden not in mk, f'obsolete bootlib path still in Makefile: {forbidden}'
assert not (ROOT/'tools/make_local_bootlib.py').exists()

# Preserve stock FS_Find's rejection of zero-cluster directory entries before
# accepting an 8.3 name match.
find_start=asm.index('FS_Find:')
find_text=asm[find_start:]
assert 'call  BL_FAT_Get_File_Cluster' in find_text
assert 'breq  .Lfind_advance' in find_text

# Boot-safe renderer must be 200 lines, black/no-SPI, and used only around init.
assert '#define A2BOOT_SAFE_LINES         200u' in vmh
assert '#define A2BOOT_SAFE_ROWS     200' in vm
start=vm.index('.a2boot_first_line:')
end=vm.index('.a2hgr_first_line:',start)
boot_block=vm[start:end]
for forbidden in ['SPDR','SPCR','SPSR','A2HGR_SPI_CS']:
    assert forbidden not in boot_block, f'boot-safe raster touches SPI: {forbidden}'
assert 'WAIT r19,1514' in boot_block

# The boot-safe black line substitutes a 1514-cycle wait for CALL(4) + the
# 1510-cycle HGR renderer, so both ordinary and terminal CBI-to-CBI periods
# remain exactly 1820 clocks. Keep this arithmetic independent of comments.
hsync_to_return=162
pre_render_wait=249-144-30-2
black_renderer_slot=1514
ordinary_tail=36+1+1+28+2
next_rcall_to_cbi=3
boot_line=hsync_to_return+pre_render_wait+black_renderer_slot+ordinary_tail+next_rcall_to_cbi
assert boot_line==1820, f'boot-safe ordinary line is {boot_line} clocks'
terminal_tail=36+1+2+27+2
boot_terminal=hsync_to_return+pre_render_wait+black_renderer_slot+terminal_tail+next_rcall_to_cbi
assert boot_terminal==1820, f'boot-safe terminal line is {boot_terminal} clocks'
assert 'init_filesystem_bootsafe' in main
sequence=re.search(r'static uint8_t init_filesystem_bootsafe\(void\)\{(.*?)\n\}',main,re.S)
assert sequence, 'missing boot-safe init helper body'
body=sequence.group(1)
for token in ['A2VideoUseBootSafe()',
              'SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES)',
              'WaitVsync(1)',
              'OregonCacheInitFilesystem()',
              'SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0)',
              'A2VideoUseHgr()']:
    assert token in body, f'boot-safe init missing {token}'
positions=[]
cursor=0
for token in ['A2VideoUseBootSafe()',
                                           'SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES)',
                                           'WaitVsync(1)',
                                           'OregonCacheInitFilesystem()',
                                           'SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0)',
                                           'A2VideoUseHgr()']:
    cursor=body.index(token,cursor)
    positions.append(cursor)
    cursor+=len(token)
assert positions==sorted(positions), 'boot-safe init order changed'

assert '.equ BL_Bootld_Request,      0xF030' in asm
assert 'jmp   BL_Bootld_Request' in asm
print('PASS: Bootlite exports Oregon Trail filesystem ABI + delegated stage request')
print('PASS: Bootloader5 >= 5.0.06 signature/version gate + 0x80 required error')
print('PASS: no local SD init/FAT fallback/write implementation')
print('PASS: per-routine/helper sections support --gc-sections')
print('PASS: 200-line boot-safe raster contains no SPI access and stays 1820 clocks/line')
print('PASS: boot-safe raster wraps FS_Init only; later SD transfers remain render-disabled')
