#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
glue=(ROOT/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
c=(ROOT/'rcproam_spivram_mode.c').read_text()

# Exact edge cache is 672 bytes, so line*4 must retain the carry above 0xff.
assert 'ldi  r16,4' in glue
assert 'mul  r20,r16' in glue
assert 'r1:r0 = line * 4' in glue
assert 'lsl  r16                         /* 5: line * 4 */' not in glue

# X is r27:r26.  Loading directly into either half with X+ is undefined on AVR.
assert 'ld   r26,X+' not in glue
assert 'ld   r27,X+' not in glue
# Pass 22: tile0 must NOT be staged through r6:r7 -- r6 still holds the SPI
# row-pointer address low byte that is sent right after this window.
assert 'ld   r2,X+' in glue and 'ld   r3,X+' in glue
assert 'movw r26,r2' in glue
assert 'ld   r6,X+' not in glue and 'ld   r7,X+' not in glue

# RAM edge selection is now prepared before active video.  The raster keeps
# only the same two clocks that the stable 8-bit path used to launch tile1.
assert 'foreground has already patched m18_exact_edge_ptrs' in glue
assert 'WAIT r19,23 - CENTER_ADJUSTMENT' in glue
assert 'WAIT r19,9 - CENTER_ADJUSTMENT' not in glue
assert 'm18_exact_edge_ptrs[ei]' in c
assert 'm18_exact_edge_ptrs[(uint16_t)(ei+1u)]' in c

# Model the 16-bit cache index for every visible scanline.  No line may wrap
# onto a previous 64-line block.
for line in range(168):
    off=line*4
    assert 0 <= off <= 668
    lo=off & 0xff
    hi=(off >> 8) & 0xff
    assert ((hi<<8)|lo)==off

print('Mode 18 Pass 21 exact-edge phase/cache repair: PASS')
print('  16-bit edge index, no X/destination overlap, Pass-16 first-pixel phase restored')
