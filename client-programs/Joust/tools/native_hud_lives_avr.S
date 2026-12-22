/* Preserve each glyph callback boundary and its fresh unsigned life subtraction. */
#include "joust_asm_offsets.h"
.section .text.UpdatePlayerLivesDisplayed,"ax",@progbits
.global UpdatePlayerLivesDisplayed
.type UpdatePlayerLivesDisplayed,@function
UpdatePlayerLivesDisplayed:
    lds r24,ram+JO_DemoMode
    tst r24
    breq .Llives_active
    ret
.Llives_active:
    push r16
    push r17
    push r28
    push r29
    ldi r28,lo8(ram+JO_P0Lives)
    ldi r29,hi8(ram+JO_P0Lives)
    ldi r17,11
    ldi r24,7
.Llives_seat:
    sts ram+JO_Temp5E,r24
    ldi r16,3
.Llives_glyph:
    ld r24,Y
    mov r18,r16
    sub r18,r24
    clr r24
    sbrc r18,7
    mov r24,r17
    call JoustHudChar
    dec r16
    brpl .Llives_glyph
    cpi r17,11
    brne .Llives_done
    adiw r28,1
    ldi r17,22
    ldi r24,20
    rjmp .Llives_seat
.Llives_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size UpdatePlayerLivesDisplayed,.-UpdatePlayerLivesDisplayed
