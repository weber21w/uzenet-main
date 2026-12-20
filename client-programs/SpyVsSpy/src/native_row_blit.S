/* Native RAM row blits. Inputs are original decoded CHR and admitted OAM;
 * callers supply first-eight source admission, in reverse OAM order.
 * Decode each retained background row once, overlay to eight RAM identities,
 * then encode each final pair once. No SPI, source clock or raster state here.
 * Private compositor ABI: r7=row, r3=column, r13=OAM attributes, r14=sprite X;
 * r4/r5=source control/mask. Preserve r2..r16 except scratch r9 and Y.
 */
#include "mode13_config.h"
#define WORK SPY_M13_ZP
.macro NATIVE_ALIGNED_PIXEL
    tst r18
    breq .Laligned_next\@
    mov r19,r20
    cpi r18,1
    breq .Laligned_store\@
    mov r19,r21
    cpi r18,2
    breq .Laligned_store\@
    mov r19,r22
.Laligned_store\@:
    st Y,r19
.Laligned_next\@:
    adiw r28,1
.endm
.section .bss
.global spy_native_blit_background,spy_native_blit_pixels
spy_native_blit_background: .skip 8
spy_native_blit_pixels: .skip 8
/* Fill the spare low-flash region recovered by catalog-key compression. */
.section .spy_m13_low,"ax",@progbits
.global spy_native_row_begin,spy_native_row_blit,spy_native_row_end
spy_native_row_begin:
    mov r18,r7
    lsl r18
    lsl r18
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    add r26,r18
    adc r27,r1
    ldi r28,lo8(spy_native_blit_background)
    ldi r29,hi8(spy_native_blit_background)
    ldi r22,4
.Lbegin_pair:
    ld r18,X+
    ldi r30,lo8(spy_m13_vertices)
    ldi r31,hi8(spy_m13_vertices)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    std Y+8,r18
    st Y+,r18
    std Y+8,r19
    st Y+,r19
    dec r22
    brne .Lbegin_pair
    ret
spy_native_row_blit:
    /* The source left mask covers the entire first destination tile. */
    tst r3
    brne .Lblit_visible
    sbrs r5,2
    ret
.Lblit_visible:
    mov r18,r13
    andi r18,3
    lsl r18
    lsl r18
#if SPY_FRAME_HEIGHT == 192
    ldi r26,lo8(0xd8c+1)
    ldi r27,hi8(0xd8c+1)
#else
    ldi r26,lo8(WORK+305)
    ldi r27,hi8(WORK+305)
#endif
    add r26,r18
    adc r27,r1
    ld r20,X+
    ld r21,X+
    ld r22,X
    mov r9,r3
    lsl r9
    lsl r9
    lsl r9
    neg r9
    add r9,r14              /* Source pixel0's destination offset, -7..7. */
    ldi r28,lo8(spy_native_blit_background)
    ldi r29,hi8(spy_native_blit_background)
    add r28,r9
    adc r29,r1
    sbrc r9,7
    dec r29
    ldi r30,lo8(WORK+296)
    ldi r31,hi8(WORK+296)
    sbrc r13,6
    adiw r30,4
    ldi r23,4
    tst r9
    brne .Lpair
    sbrc r13,5
    rjmp .Lpair
    /* Aligned foreground sprites need neither clipping nor background
     * priority tests per pixel. Transparent pixels retain earlier output. */
    adiw r28,8
.Laligned_pair:
    sbrs r13,6
    ld r24,Z+
    sbrc r13,6
    ld r24,-Z
    sbrc r13,6
    swap r24
    mov r18,r24
    andi r18,15
    NATIVE_ALIGNED_PIXEL
    mov r18,r24
    swap r18
    andi r18,15
    NATIVE_ALIGNED_PIXEL
    dec r23
    brne .Laligned_pair
    ret
.Lpair:
    sbrs r13,6
    ld r24,Z+
    sbrc r13,6
    ld r24,-Z
    sbrc r13,6
    swap r24
    mov r18,r24
    andi r18,15
    rcall .Lput
    mov r18,r24
    swap r18
    andi r18,15
    rcall .Lput
    dec r23
    brne .Lpair
    ret
.Lput:
    tst r18
    breq .Lnext
    mov r19,r9
    cpi r19,8
    brsh .Lnext
    mov r19,r20
    cpi r18,1
    breq .Lcolor
    mov r19,r21
    cpi r18,2
    breq .Lcolor
    mov r19,r22
.Lcolor:
    sbrs r13,5
    rjmp .Lstore
    ld r18,Y
    tst r18
    breq .Lstore
    mov r19,r18              /* Opaque earlier sprite blocks later OAM. */
.Lstore:
    std Y+8,r19
.Lnext:
    inc r9
    adiw r28,1
    ret
spy_native_row_end:
    mov r18,r7
    lsl r18
    lsl r18
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    add r26,r18
    adc r27,r1
    ldi r28,lo8(spy_native_blit_pixels)
    ldi r29,hi8(spy_native_blit_pixels)
    ldi r22,4
.Lend_pair:
    ld r18,Y+
    ld r19,Y+
    swap r19
    or r18,r19
    ldi r30,lo8(spy_m13_encode)
    ldi r31,hi8(spy_m13_encode)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    st X+,r18
    dec r22
    brne .Lend_pair
    ret
