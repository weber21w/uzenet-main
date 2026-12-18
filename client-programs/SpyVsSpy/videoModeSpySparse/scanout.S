/* Sparse SRAM pixel-kernel qualification, not the final streaming mode.
 * Repeats one supplied packed line at 256x240 to measure all pixel paths.
 * Sync wrapper derives from the existing Spy/Uzebox Mode13 structure.
 * No framebuffer or renderer scratch overlaps the full 2 KiB source image.
 * SPI prefetch, per-line field inputs and game scheduling remain unbound.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
#ifndef SPY_SPARSE_CUSTOM_PORCH
.macro SPARSE_FRONT_WORK
    WAIT r16,109
.endm
.macro SPARSE_TAIL_WORK last
    WAIT r16,31+\last
.endm
#endif
.section .noinit,"aw",@nobits
.global spy_sparse_video_source,spy_sparse_video_lut,palette
spy_sparse_video_source: .skip 2048
spy_sparse_video_lut:
palette: .skip 1025
.section .bss
.global spy_sparse_video_line,spy_sparse_video_palrow,spy_sparse_video_palpacked,spy_sparse_video_enabled
spy_sparse_video_line: .skip 101 /* up to100 bytes and one read-ahead guard */
spy_sparse_video_palrow: .skip 17 /* sixteen page high bytes, then guard */
spy_sparse_video_palpacked: .skip 4
spy_sparse_video_enabled: .skip 1
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_sparse,spy_sparse_video_prime
InitializeVideoMode:
    sts render_lines_count,r1
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lsparse_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lsparse_vsync_done:
    ret
spy_sparse_video_prime:
    ldi r26,lo8(spy_sparse_video_palpacked)
    ldi r27,hi8(spy_sparse_video_palpacked)
    ldi r30,lo8(spy_sparse_video_palrow)
    ldi r31,hi8(spy_sparse_video_palrow)
    ldi r20,4
    ldi r22,hi8(spy_sparse_video_lut)
.Lsparse_prime_byte:
    ld r18,X+
    ldi r21,4
.Lsparse_prime_palette:
    mov r19,r18
    andi r19,3
    add r19,r22
    st Z+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Lsparse_prime_palette
    dec r20
    brne .Lsparse_prime_byte
    ldi r19,hi8(spy_sparse_video_lut)
    st Z,r19
    ret
spy_video_sparse:
    WAIT r16,51
    ldi r16,240
    mov r10,r16
    clr r2
.Lsparse_video_line:
    rcall hsync_pulse
    SPARSE_FRONT_WORK
    call spy_sparse_draw_line
    dec r10
    breq .Lsparse_video_end
    SPARSE_TAIL_WORK 0
    rjmp .Lsparse_video_line
.Lsparse_video_end:
    SPARSE_TAIL_WORK 1
    rcall hsync_pulse
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ret
#include "data/sparse/scanline.inc"
