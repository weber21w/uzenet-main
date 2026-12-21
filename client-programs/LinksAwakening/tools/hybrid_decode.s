/* void HybridDecodeFast(const u8 *source, const u8 *attrs, u8 *line)
 * source is the requested two-byte row in tile zero of a row cache.
 * Fixed palette flash LUT experiment. Flips are already resolved by SPI.
 */
#include <avr/io.h>
.section .text.HybridDecodeFast,"ax",@progbits
.global HybridDecodeFast
HybridDecodeFast:
    push r28
    push r29
    movw r26,r24
    movw r28,r20
    .set col,0
    .rept 20
        movw r30,r22
        ld r24,Z+
        movw r22,r30
        ld r18,X+
        ld r19,X+
        adiw r26,14
        ldi r25,0
        sbrs r24,7
        rjmp 1f
        mov r30,r18
        ldi r31,hi8(hybrid_priority_lookup)
        lpm r25,Z
        mov r30,r19
        lpm r0,Z
        swap r0
        or r25,r0
1:
        sts hybrid_priority+col,r25
        mov r20,r24
        andi r20,7
        lsl r20
        lsl r20
        ldi r21,hi8(hybrid_lookup)
        add r20,r21
        .irp packed,r18,r19
            mov r31,r20
            mov r30,\packed
            lpm r0,Z
            st Y+,r0
            .rept 3
                inc r31
                lpm r0,Z
                st Y+,r0
            .endr
        .endr
        .set col,col+1
    .endr
    pop r29
    pop r28
    ret
