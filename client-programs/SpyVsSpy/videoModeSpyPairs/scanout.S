/* Two expanded SRAM rows, alternating over 240 scanlines. Not yet a full
 * SPI field streamer. Sync framing derives from SpySparse/Uzebox Mode13.
 * Workspace aliases require exclusive raster/composition phase ownership.
 */
#include "src/sparse_config.h"
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.section .noinit,"aw",@nobits
.global spy_pair_source,spy_pair_lut,palette
spy_pair_source: .skip 2048
spy_pair_lut:
palette: .skip 1025
.section .bss
.global spy_pair_workspace,spy_pair_row0,spy_pair_row1,spy_pair_palrow,spy_pair_palpacked
spy_pair_workspace: .skip SPY_SPARSE_BYTES
.set spy_pair_row0,spy_pair_workspace
.set spy_pair_row1,spy_pair_workspace+128
.set spy_pair_palrow,spy_pair_workspace+SPY_SPARSE_PALETTE_ROW
.set spy_pair_palpacked,spy_pair_workspace+SPY_SPARSE_CHR_ROW
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_pairs,spy_pair_video_prime
InitializeVideoMode:
    sts render_lines_count,r1
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lpair_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lpair_vsync_done:
    ret
spy_pair_video_prime:
    ldi r26,lo8(spy_pair_palpacked)
    ldi r27,hi8(spy_pair_palpacked)
    ldi r30,lo8(spy_pair_palrow)
    ldi r31,hi8(spy_pair_palrow)
    ldi r20,4
    ldi r22,hi8(spy_pair_lut)
.Lpair_prime_byte:
    ld r18,X+
    ldi r21,4
.Lpair_prime_palette:
    mov r19,r18
    andi r19,3
    add r19,r22
    st Z+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Lpair_prime_palette
    dec r20
    brne .Lpair_prime_byte
    ret
spy_video_pairs:
    WAIT r16,50
    ldi r16,240
    mov r10,r16
    clr r2
    clr r3
.Lpair_video_line:
    rcall hsync_pulse
    WAIT r16,103
    sbrc r3,0
    rjmp .Lpair_row1
    ldi r24,lo8(spy_pair_row0)
    ldi r25,hi8(spy_pair_row0)
    rjmp .Lpair_row_ready
.Lpair_row1:
    ldi r24,lo8(spy_pair_row1)
    ldi r25,hi8(spy_pair_row1)
    nop
.Lpair_row_ready:
    call spy_pair_draw_line
    dec r10
    breq .Lpair_video_end
    WAIT r16,29
    ldi r24,1
    eor r3,r24
    rjmp .Lpair_video_line
.Lpair_video_end:
    WAIT r16,32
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
#include "data/sparse/pair-scanline.inc"
