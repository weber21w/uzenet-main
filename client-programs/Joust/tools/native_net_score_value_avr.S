#include "joust_asm_offsets.h"
#if WITH_UZENET
/* Convert six packed score digits and the displayed trailing zero to u32.
 * Even six digits of 15 yield only 16,666,650, so 24 accumulator bits suffice.
 * seat r24, return little-endian r22:r25. No local frame or saved registers. */
.section .text.JoustNet_ScoreValue,"ax",@progbits
.global JoustNet_ScoreValue
.type JoustNet_ScoreValue,@function
JoustNet_ScoreValue:
    ldi r18,JO_P1Score-JO_P0Score
    mul r24,r18
    ldi r30,lo8(ram+JO_P0Score)
    ldi r31,hi8(ram+JO_P0Score)
    add r30,r0
    adc r31,r1
    clr r1
    clr r22
    clr r23
    clr r24
    ldi r18,3
.Lscore_digit_pair:
    ld r19,Z+
    mov r27,r19
    swap r27
    andi r27,15
    rcall .Lscore_times10
    add r22,r27
    adc r23,r1
    adc r24,r1
    andi r19,15
    rcall .Lscore_times10
    add r22,r19
    adc r23,r1
    adc r24,r1
    dec r18
    brne .Lscore_digit_pair
    rcall .Lscore_times10
    clr r25
    ret
.Lscore_times10:
    lsl r22
    rol r23
    rol r24
    movw r20,r22
    mov r25,r24
    lsl r22
    rol r23
    rol r24
    lsl r22
    rol r23
    rol r24
    add r22,r20
    adc r23,r21
    adc r24,r25
    ret
.size JoustNet_ScoreValue,.-JoustNet_ScoreValue
#endif
