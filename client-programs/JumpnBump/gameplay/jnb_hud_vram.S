#include <avr/io.h>
#include "jnb_hud_vram.h"
.macro HUD_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.endm
.section .text.JnbWriteHudRows,"ax",@progbits
.global JnbWriteHudRows
.type JnbWriteHudRows,@function
JnbWriteHudRows: /* tens=24, ones=22, pixel base=20, address=18 */
    push r28
    push r29
    movw r26,r24
    movw r28,r22
    ldi r22,8
.Lhud_row:
    movw r30,r26
    lpm r24,Z+
    lpm r25,Z+
    movw r26,r30
    add r24,r20
    adc r25,r21
    movw r30,r28
    lpm r0,Z+
    lpm r23,Z+
    movw r28,r30
    mov r30,r0
    mov r31,r23
    add r30,r20
    adc r31,r21
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r23,2
    HUD_SEND r23
    HUD_SEND r1
    HUD_SEND r19
    HUD_SEND r18
    HUD_SEND r24
    HUD_SEND r25
    HUD_SEND r30
    HUD_SEND r31
    sbi _SFR_IO_ADDR(PORTA),PA4
    subi r18,lo8(-JNB_HUD_ROW_STRIDE)
    sbci r19,hi8(-JNB_HUD_ROW_STRIDE)
    dec r22
    breq .Lhud_done
    rjmp .Lhud_row
.Lhud_done:
    pop r29
    pop r28
    ret
.size JnbWriteHudRows,.-JnbWriteHudRows
