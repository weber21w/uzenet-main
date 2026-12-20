/* GPL-3.0-or-later. Packed SPI framebuffer, nine cycles per pixel. */
#include "assets.h"
.section .bss
.balign 256
.global walk_palette,walk_cache
walk_palette: .space 16
walk_cache: .space 256

.section .text
.global walk_video,walk_line,walk_end
walk_video:
    lds r16,walk_ready
    and r16,r16
    brne 1f
    ret
1:
    lds r16,walk_busy
    and r16,r16
    breq 2f
    .global walk_deadline_miss
walk_deadline_miss:
    lds r16,walk_missed
    inc r16
    sts walk_missed,r16
    ret
2:
    WAIT r19,1261
    clr r2
    ldi r16,WALK_HEIGHT
    mov r8,r16
    ldi XL,lo8(walk_scanrows)
    ldi XH,hi8(walk_scanrows)
    ld r3,X+
    ld r7,X+
    ld r6,X+
    nop
walk_line:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r3
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r7
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r6
    ld r3,X+
    ld r7,X+
    ld r6,X+
    ldi r24,lo8(pm(walk_kernel_0))
    ldi r25,hi8(pm(walk_kernel_0))
    nop
    nop
    nop
    WAIT r19,5
    out _SFR_IO_ADDR(SPDR),r2
    call hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r19,127
    movw ZL,r24
    ijmp

/* Unrolled packed-pixel palette lookup overlaps the next SPI byte transfer.
 * Its first DAC write follows six cycles of nibble lookup. */
#include "kernels.inc"

walk_end:
    WAIT r19,3
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq walk_frame_end
    jmp walk_line
walk_frame_end:
    WAIT r19,72
    call hsync_pulse
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    eor ZL,r20
    ori ZL,SYNC_FLAG_VSYNC
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret


