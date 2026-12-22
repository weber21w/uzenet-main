/* Leading blanks and each live score read retain the C callback boundaries. */
#include "joust_asm_offsets.h"
.section .text.UpdateScoreDisplay,"ax",@progbits
.global UpdateScoreDisplay
.type UpdateScoreDisplay,@function
UpdateScoreDisplay:
    push r15
    push r16
    push r17
    push r28
    push r29
    ldi r28,lo8(ram+JO_P0Score)
    ldi r29,hi8(ram+JO_P0Score)
    ldi r17,1
    sts ram+JO_Temp5E,r1
.Lscore_seat:
    clr r15
    ldi r16,3
.Lscore_byte:
    ld r24,Y
    swap r24
    andi r24,15
    tst r15
    brne .Lscore_high
    tst r24
    brne .Lscore_start_high
    call JoustHudChar
    ld r24,Y
    andi r24,15
    breq .Lscore_blank_low
    inc r15
    rjmp .Lscore_low
.Lscore_start_high:
    inc r15
.Lscore_high:
    add r24,r17
    call JoustHudChar
    ld r24,Y
    andi r24,15
.Lscore_low:
    add r24,r17
.Lscore_blank_low:
    call JoustHudChar
    adiw r28,1
    dec r16
    brne .Lscore_byte
    mov r24,r17
    call JoustHudChar
    cpi r17,1
    brne .Lscore_done
    lds r24,ram+JO_PlayerCount
    tst r24
    breq .Lscore_done
    ldi r28,lo8(ram+JO_P1Score)
    ldi r29,hi8(ram+JO_P1Score)
    ldi r17,12
    ldi r24,13
    sts ram+JO_Temp5E,r24
    rjmp .Lscore_seat
.Lscore_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    ret
.size UpdateScoreDisplay,.-UpdateScoreDisplay
