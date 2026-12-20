/* Load one eight-row foreground band from the native SDIR field.
 * r25:r24=48-byte unpublished metadata, r23:r22=512-byte unpublished FG bank,
 * r20=band0..29. Metadata rows: {absolute FG pointer LE, original mask LE32}.
 * Return r24=0, r23:r22=used FG bytes; status1=invalid band (no effects),
 * status2=invalid offsets/masks (unpublished destinations may change).
 * Preserve r2-r17/Y, r1=0. Caller owns SPI and supplies a published stable field.
 * Never modifies source field or the other cache bank. No static SRAM.
 * All foreground cell-rows survive, independent of distinct tile count. Eight
 * rows need <=8*16*4=512 bytes by the native compositor's admission geometry.
 * This is preparation, not an active raster refill or a deadline guarantee.
 */
#include "sparse_config.h"
#include "direct_frame.h"
.section .text.spy_direct_band,"ax",@progbits
.global spy_direct_band
spy_direct_band:
    cpi r20,30
    brlo .Lband_argument_ok
    ldi r24,1
    clr r22
    clr r23
    ret
.Lband_argument_ok:
    SPARSE_ENTER
    mov r3,r20
    movw r6,r22
    /* Offset staging lives inside the unpublished FG bank, not extra SRAM. */
    mov r22,r3
    clr r23
    .rept 4
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_OFFSETS))
    sbci r23,hi8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_OFFSETS))
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE)
    movw r20,r6
    ldi r18,18
    clr r19
    call SpiRamReadInto
    movw r30,r6
    ld r8,Z
    ldd r9,Z+1
    ldd r12,Z+16
    ldd r13,Z+17
    ldi r18,lo8(SPY_DIRECT_MAX_FG_BYTES)
    ldi r19,hi8(SPY_DIRECT_MAX_FG_BYTES)
    cp r18,r12
    cpc r19,r13
    SPARSE_FAR_HS .Lband_end_in_range
    rjmp .Lband_error
.Lband_end_in_range:
    movw r10,r12
    sub r10,r8
    sbc r11,r9
    SPARSE_FAR_HS .Lband_not_reversed
    rjmp .Lband_error
.Lband_not_reversed:
    ldi r18,lo8(512)
    ldi r19,hi8(512)
    cp r18,r10
    cpc r19,r11
    SPARSE_FAR_HS .Lband_span_ok
    rjmp .Lband_error
.Lband_span_ok:
    mov r22,r3
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_MASKS))
    sbci r23,hi8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_MASKS))
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE)
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamReadInto
    /* Expand metadata backwards. Read all four current mask bytes before
     * writing six bytes; writes never touch an earlier unread mask. */
    movw r26,r14
    adiw r26,32
    movw r28,r14
    adiw r28,48
    movw r30,r6
    adiw r30,16
    ldi r16,8
.Lband_row:
    sbiw r30,2
    ld r22,Z
    ldd r23,Z+1
    movw r24,r12
    sub r24,r22
    sbc r25,r23
    SPARSE_FAR_HS .Lband_row_ordered
    rjmp .Lband_error
.Lband_row_ordered:
    tst r25
    SPARSE_FAR_NE .Lband_error
    cpi r24,65
    SPARSE_FAR_HS .Lband_error
    movw r12,r22
    ld r21,-X
    ld r20,-X
    ld r19,-X
    ld r18,-X
    clr r17
    .irp n,18,19,20,21
    mov r25,r\n
    .rept 8
    lsr r25
    adc r17,r1
    .endr
    .endr
    cpi r17,17
    SPARSE_FAR_HS .Lband_error
    lsl r17
    lsl r17
    cp r17,r24
    SPARSE_FAR_NE .Lband_error
    movw r24,r22
    sub r24,r8
    sbc r25,r9
    add r24,r6
    adc r25,r7
    st -Y,r21
    st -Y,r20
    st -Y,r19
    st -Y,r18
    st -Y,r25
    st -Y,r24
    dec r16
    SPARSE_FAR_NE .Lband_row
    mov r18,r10
    or r18,r11
    breq .Lband_done
    ldi r22,lo8(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_FOREGROUND)
    ldi r23,hi8(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_FOREGROUND)
    add r22,r8
    adc r23,r9
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE)
    movw r20,r6
    movw r18,r10
    call SpiRamReadInto
.Lband_done:
    movw r22,r10
    clr r24
    SPARSE_LEAVE
.Lband_error:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
