/* Same 128x96 packed SPI raster as Contra. GPL-3.0-or-later. */
#include <avr/io.h>
.section .bss
.balign 256
.global nhl_palette
nhl_palette: .space 16
.section .text
.global NhlVideo,nhl_line,nhl_pixels,nhl_line_end
NhlVideo:
    lds r16,video_ready
    tst r16
    brne 1f
    ret
1:  lds r16,video_busy
    tst r16
    breq 2f
    lds r16,video_misses
    inc r16
    sts video_misses,r16
    ret
2:  lds r3,video_bank
    lds r7,video_high
    clr r6
    ldi r16,192
    mov r8,r16
    clr r9
    clr r2
    WAIT r19,1257
    ldi r16,3
nhl_line:
    cbi _SFR_IO_ADDR(PORTA),4
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r3
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r7
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r6
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r2
    rcall hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    /* Silent hook costs 72 clocks less than Contra's tone mixer. */
    WAIT r19,156
    ldi ZH,hi8(nhl_palette)
nhl_pixels:
#include "pixels.inc"
nhl_line_end:
    WAIT r19,5
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    ldi r16,1
    eor r9,r16
    sbrc r9,0
    rjmp .Lsame_pose_row
    ldi r16,64
    add r6,r16
    adc r7,r2
    rjmp .Lpose_row_ready
.Lsame_pose_row:
    nop
    nop
    nop
    nop
.Lpose_row_ready:
    dec r8
    breq nhl_video_end
    ldi r16,3
    rjmp nhl_line
nhl_video_end:
    WAIT r19,76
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

/* r25:r24 scratch, r23:r22 flash pixels, r20 byte count. */
.global NhlBlit
NhlBlit:
    movw XL,r24
    movw ZL,r22
1:  lpm r18,Z+
    ld r19,X
    mov r21,r18
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st X+,r19
    dec r20
    brne 1b
    ret

/* Same ABI as NhlBlit. Source rows include a final transparent byte. */
.global NhlBlitOdd
.type NhlBlitOdd,@function
NhlBlitOdd:
    movw XL,r24
    movw ZL,r22
    clr r22
1:  lpm r18,Z+
    mov r21,r18
    swap r21
    andi r21,0x0f
    or r21,r22
    swap r18
    andi r18,0xf0
    mov r22,r18
    ld r19,X
    mov r18,r21
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st X+,r19
    dec r20
    brne 1b
    ret
.size NhlBlitOdd,.-NhlBlitOdd

/* Cached large sprites use the same nibble/odd-X rules, from SRAM. */
.global NhlBlitRam
NhlBlitRam:
    movw XL,r24
    movw ZL,r22
1:  ld r18,Z+
    ld r19,X
    mov r21,r18
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st X+,r19
    dec r20
    brne 1b
    ret
.global NhlBlitRamOdd
NhlBlitRamOdd:
    movw XL,r24
    movw ZL,r22
    clr r22
1:  ld r18,Z+
    mov r21,r18
    swap r21
    andi r21,0x0f
    or r21,r22
    swap r18
    andi r18,0xf0
    mov r22,r18
    ld r19,X
    mov r18,r21
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st X+,r19
    dec r20
    brne 1b
    ret

/* Raw resident poses: map both pixels with one aligned flash lookup.
 * ABI: dst r25:r24, raw r23:r22, byte count r20, palette r18, flip r16.
 * Y is callee-saved; r16 is read only. All other scratch registers are call-used. */
.macro NHL_RAW_OVERLAY
    ld r19,X
    mov r21,r18
    andi r21,0xf0
    breq 1f
    andi r19,0x0f
    or r19,r21
1:  andi r18,0x0f
    breq 2f
    andi r19,0xf0
    or r19,r18
2:  st X+,r19
.endm
.macro NHL_RAW_ODD_SHIFT
    mov r21,r18
    swap r21
    mov r18,r21
    andi r18,0x0f
    or r18,r22
    andi r21,0xf0
    mov r22,r21
.endm
.global NhlBlitRaw
NhlBlitRaw:
    push r28
    push r29
    movw XL,r24
    movw YL,r22
    ldi ZH,hi8(nhl_pose_bytes)
    add ZH,r18
    sbrs r16,0
    rjmp .Lraw_forward
    add YL,r20
    adc YH,r1
.Lraw_reverse:
    ld ZL,-Y
    swap ZL
    lpm r18,Z
    NHL_RAW_OVERLAY
    dec r20
    brne .Lraw_reverse
    rjmp .Lraw_done
.Lraw_forward:
    ld ZL,Y+
    lpm r18,Z
    NHL_RAW_OVERLAY
    dec r20
    brne .Lraw_forward
.Lraw_done:
    pop r29
    pop r28
    ret
.global NhlBlitRawOdd
NhlBlitRawOdd:
    push r28
    push r29
    movw XL,r24
    movw YL,r22
    ldi ZH,hi8(nhl_pose_bytes)
    add ZH,r18
    clr r22
    sbrs r16,0
    rjmp .Lraw_odd_forward
    add YL,r20
    adc YH,r1
.Lraw_odd_reverse:
    ld ZL,-Y
    swap ZL
    lpm r18,Z
    NHL_RAW_ODD_SHIFT
    NHL_RAW_OVERLAY
    dec r20
    brne .Lraw_odd_reverse
    rjmp .Lraw_odd_tail
.Lraw_odd_forward:
    ld ZL,Y+
    lpm r18,Z
    NHL_RAW_ODD_SHIFT
    NHL_RAW_OVERLAY
    dec r20
    brne .Lraw_odd_forward
.Lraw_odd_tail:
    tst r22
    breq .Lraw_odd_done
    ld r19,X
    andi r19,0x0f
    or r19,r22
    st X,r19
.Lraw_odd_done:
    pop r29
    pop r28
    ret
