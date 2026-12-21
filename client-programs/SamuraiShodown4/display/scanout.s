/* Static RGB332 flash scanout. Kernel integration follows videoMode1's
 * frame-entry/exit convention (Uzebox kernel, GPL-3.0-or-later).
 * This probe has no SPI traffic, sprite compositor, or sound synthesis.
 */
.section .text
.global sfa_still_video, sfa_still_line, sfa_still_pixels, sfa_still_end
sfa_still_video:
    WAIT r19,1347
    ldi ZL,lo8(sfa_picture)
    ldi ZH,hi8(sfa_picture)
    movw r4,ZL
    ldi r18,192
    mov r8,r18
    clr r2
sfa_still_line:
    call hsync_pulse
    movw ZL,r4
    WAIT r19,134
    ldi r18,160
sfa_still_pixels:
    lpm r16,Z+
    out VIDEO_PORT,r16
    nop
    nop
    dec r18
    brne sfa_still_pixels
    nop
    WAIT r19,3
    out VIDEO_PORT,r2
    movw r4,ZL
    dec r8
    breq sfa_still_end
    WAIT r19,72
    rjmp sfa_still_line
sfa_still_end:
    WAIT r19,73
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
