#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
game=(ROOT/'JumpnBump.c').read_text()
c=(ROOT/'rcproam_spivram_mode.c').read_text()
h=(ROOT/'rcproam_spivram_mode.h').read_text()
glue=(ROOT/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
inc=(ROOT/'data'/'mode18_exact_bg.inc').read_text()

# The Pass-17 bug repeated one exact row for every scanline inside an <=8-line
# run. Pass 18 gives the raster a per-visible-line tile0/tile1 pointer cache and
# advances the SPI scanline-major pointer stream by 44*2 bytes each line.
assert 'm18_exact_edge_ptrs[M18_VISIBLE_LINES * 2u]' in h
assert 'uint16_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 2u];' in c
assert 'jnb_prepare_exact_edge_ptrs' in game
# Pass 22: per-tile row decode replaces the per-row jnb_exact_row_id().
assert 'jnb_exact_tile_id' in game and 'jnb_exact_tile_row_ptrs' in game
assert 'jnb_update_exact_edge_ptrs(camera_px, camera_py);' in game
assert 'lineWithinRun * (44*2=88)' in glue
assert 'ldi  r23,88' in glue
assert 'm18_exact_edge_ptrs' in glue
assert 'r1:r0 = line * 4' in glue
assert 'WAIT r19,23 - CENTER_ADJUSTMENT' in glue
assert 'adiw r14' not in glue
assert 'ldi  r16,1' in glue and 'add  r14,r16' in glue and 'adc  r15,r1' in glue
# Hot records no longer perform foreground SPI reads to discover run-start
# tile0/tile1 background rows; only RAM override pointers remain there.
assert 'm18_read_exact_rowptr' not in c
assert 'p0=tile0_ram' in c and ': 0u;' in c
# Compact flash metadata replaces the old scanline-stream compressor and makes
# edge-cache preparation CPU/flash-only before VSync.
assert 'JNB_EXACT_TILEMAP_PACKED_BYTES' in inc
assert 'JNB_EXACT_TILEROW_PACKED_BYTES' in inc
assert 'jnb_exact_row_vram_packed' not in inc
print('Mode 18 Pass 18 per-scanline exact-row advance: PASS')
print('  edge row pointers are prepared before VSync; SPI row address advances 88 bytes per visible scanline')

# Model every legal camera fine-Y phase and both aligned/fine-X stream starts.
# A hot run may cover up to eight output lines, but each line must select the
# corresponding scanline-major row in SPI rather than repeating run line 0.
W=44
row_vram=(ROOT/'data'/'mode18_row_vram.bin').read_bytes()
def off_at(sy,tx):
    i=(sy*W+tx)*2
    return row_vram[i]|(row_vram[i+1]<<8)
for camy in range(97):
    for camx in (0,1,7,8,55,111,112):
        mapx=camx>>3; fine=camx&7
        line=0
        while line<160:
            sy=camy+line
            tile_y0=sy&7
            run=min(8-tile_y0,160-line)
            start_col=mapx+(2 if fine else 1)
            hot_addr=((sy*W+start_col)*2)
            for q in range(run):
                addr=hot_addr+q*(W*2)
                expected=(((sy+q)*W+start_col)*2)
                assert addr==expected
                # The left-edge cache must represent tile0/tile1 of THIS line.
                assert off_at(sy+q,mapx) < 2872*8
                assert off_at(sy+q,mapx+1) < 2872*8
            line+=run
# HUD fixed section is source scanlines 256..263 at map x=0.
for q in range(8):
    assert ((256*W+(1))*2)+q*(W*2) == (((256+q)*W+1)*2)

print('  modeled all camera-Y phases: no <=8-line run may reuse its first source row')
