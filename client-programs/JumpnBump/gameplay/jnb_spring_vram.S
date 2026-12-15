/* Default audio-map spring patch. Caller owns SPI under the loading guard.
 * No interrupt masking. SPI must already run at F_CPU/2, like spiram.s. */
#include <avr/io.h>
#include "jnb_spring_vram.h"
.macro SPRING_BYTE reg
    out _SFR_IO_ADDR(SPDR),\reg
    /* 1+5+4*2+1 = 15 cycles; successive OUTs are exactly 16 apart. */
    ldi r25,5
1:  dec r25
    brne 1b
.endm
.section .text.JnbWriteSpringRows,"ax",@progbits
.global JnbWriteSpringRows
.type JnbWriteSpringRows,@function
JnbWriteSpringRows:        /* flash rows=24, pixel base=22 */
 .irp reg,r12,r13,r14,r15,r16,r17,r28
    push \reg
 .endr
    movw r12,r24
    movw r14,r22
    ldi r16,lo8(JNB_SPRING_ROW_START)
    ldi r17,hi8(JNB_SPRING_ROW_START)
    ldi r28,16
.Lspring_row:
    clr r24
    movw r22,r16
    call SpiRamSeqWriteStart
    movw r30,r12
    lpm r18,Z+
    lpm r19,Z
    add r18,r14
    adc r19,r15
    adiw r30,15
    lpm r20,Z+
    lpm r21,Z
    add r20,r14
    adc r21,r15
    adiw r30,15
    lpm r22,Z+
    lpm r23,Z
    add r22,r14
    adc r23,r15
    /* Flash loads/arithmetic above provide >16 cycles after the last
     * address byte, even if CALL is relaxed. All six values are ready. */
    SPRING_BYTE r18
    SPRING_BYTE r19
    SPRING_BYTE r20
    SPRING_BYTE r21
    SPRING_BYTE r22
    SPRING_BYTE r23
    /* The final delay also completes the last byte before CS rises. */
    sbi _SFR_IO_ADDR(PORTA),PA4
    subi r16,lo8(-JNB_SPRING_ROW_STRIDE)
    sbci r17,hi8(-JNB_SPRING_ROW_STRIDE)
    ldi r24,2
    add r12,r24
    adc r13,r1
    dec r28
    cpi r28,8
    brne .Lspring_next
    ldi r24,32             /* After row 7, move from tile 1 to tile 3. */
    add r12,r24
    adc r13,r1
.Lspring_next:
    tst r28
    breq .Lspring_done
    rjmp .Lspring_row
.Lspring_done:
 .irp reg,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbWriteSpringRows,.-JnbWriteSpringRows
