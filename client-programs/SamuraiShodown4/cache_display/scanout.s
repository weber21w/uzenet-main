/* GPL-3.0-or-later. SPI background with packed SRAM strip run kernels. */
#include "assets.h"
.section .bss
.balign 256
.global walk_palette,cache_program
walk_palette: .space 16
cache_program: .space 3072
.section .text
.global walk_video,walk_line,cache_row_end
walk_video:
    lds r16,walk_ready
    and r16,r16
    brne 1f
    ret
1:  lds r16,walk_busy
    and r16,r16
    breq 2f
    lds r16,walk_missed
    inc r16
    sts walk_missed,r16
    ret
2:  WAIT r19,1249
    clr r2
    ldi r16,192
    mov r8,r16
    ldi XH,hi8(walk_palette)
    ldi YL,lo8(cache_program)
    ldi YH,hi8(cache_program)
    ldi ZL,lo8(cache_addresses)
    ldi ZH,hi8(cache_addresses)
    movw r14,ZL
    lds r21,cache_camera
    lds r4,cache_top
    ldi r16,193
    sub r16,r4
    mov r4,r16
    lds r5,cache_bottom
    ldi r16,192
    sub r16,r5
    mov r5,r16
    ldi r16,lo8(38416)
    mov r6,r16
    ldi r16,hi8(38416)
    mov r7,r16
walk_line:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r7
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r6
    movw ZL,r14
    lpm r6,Z+
    lpm r7,Z+
    lpm r16,Z+
    movw r14,ZL
    and r16,r21
    add r6,r16
    adc r7,r2
    nop
    out _SFR_IO_ADDR(SPDR),r2
    call hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    cp r8,r4
    brsh cache_plain_top
    cp r5,r8
    brsh cache_plain_bottom
    ld r24,Y+
    ld r25,Y+
    sbrs r25,7
    rjmp cache_no_first
    ld r11,Y+
    rjmp cache_first_done
cache_no_first:
    WAIT r16,3
cache_first_done:
    andi r25,127
    rjmp cache_selected
cache_plain_top:
    nop
    nop
cache_plain_bottom:
    ldi r24,lo8(pm(cache_tail_80))
    ldi r25,hi8(pm(cache_tail_80))
    WAIT r16,10
cache_selected:
    WAIT r19,112
    movw ZL,r24
    ijmp
#include "kernels.inc"
cache_row_end:
    WAIT r19,5
    out VIDEO_PORT,r2
    nop
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq cache_frame_end
    jmp walk_line
cache_frame_end:
    WAIT r19,71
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
/* void WalkBlitRow(u8 *dst, const u8 *src, u8 bytes).
 * Nibble zero is transparent; all other indices replace the destination. */
.global WalkBlitRow
WalkBlitRow:
    push r28
    push r29
    movw r28,r24
    movw r26,r22
1:  ld r18,X+
    ld r19,Y
    mov r21,r18
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st Y+,r19
    dec r20
    brne 1b
    pop r29
    pop r28
    ret

