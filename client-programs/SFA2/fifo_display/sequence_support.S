/* GPL-3.0-or-later. Interruptible scalar helpers for sequence execution. */
#include <avr/io.h>
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
FUNC Ready
    movw r30,r24
    ldd r18,Z+2
    ldi r24,1
    cpi r18,2
    brlo .Lready_done
    cpi r18,10
    breq .Lready_done
    clr r24
.Lready_done:
    ret
/* Six explicit priority leaves avoid a running index on every missed bit. */
FUNC AttackButton
    sbrc r24,0
    rjmp .Lbutton_b
    sbrc r24,1
    rjmp .Lbutton_y
    sbrc r25,2
    rjmp .Lbutton_l
    sbrc r25,0
    rjmp .Lbutton_a
    sbrc r25,1
    rjmp .Lbutton_x
    sbrc r25,3
    rjmp .Lbutton_r
    ldi r24,255
    ret
.Lbutton_b:
    clr r24
    ret
.Lbutton_y:
    ldi r24,1
    ret
.Lbutton_l:
    ldi r24,2
    ret
.Lbutton_a:
    ldi r24,3
    ret
.Lbutton_x:
    ldi r24,4
    ret
.Lbutton_r:
    ldi r24,5
    ret
FUNC GainSuper
    ldi r30,lo8(custom_timer)
    ldi r31,hi8(custom_timer)
    add r30,r24
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Lmeter_ordinary
    ret
.Lmeter_ordinary:
    mov r26,r24
    ldi r18,1
    eor r24,r18
    ldi r18,10
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+5))
    sbci r31,hi8(-(game+5))
    ld r24,Z
    tst r24
    breq .Lmeter_done
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    add r30,r26
    adc r31,r1
    ld r24,Z
    mov r19,r24
    clr r20
1:  subi r19,48
    brlo 2f
    inc r20
    rjmp 1b
2:  clr r25
    add r24,r22
    adc r25,r1
    tst r25
    brne 1f
    cpi r24,145
    brlo 2f
1:  ldi r24,144
2:  st Z,r24
    clr r18
1:  subi r24,48
    brlo 2f
    inc r18
    rjmp 1b
2:  cp r20,r18
    brsh .Lmeter_done
    ldi r19,1
    tst r26
    breq 1f
    lsl r19
1:  lds r24,game_meter_event
    or r24,r19
    sts game_meter_event,r24
    ldi r30,lo8(game_meter_flash)
    ldi r31,hi8(game_meter_flash)
    add r30,r26
    adc r31,r1
    ldi r24,32
    st Z,r24
.Lmeter_done:
    ret
FUNC SourceX
    call CombatShared8
    adiw r24,12
    /* For |signed16|<=32768, floor(n*5243/2^17)==floor(n/25).
     * 5243*25=2^17+3 and 3*32768<2^17: no correction branch.
     * Keep the pre-division16-bit wrap used by the AVR game. */
    mov r27,r25
    sbrs r25,7
    rjmp .Lsource_magnitude
    neg r25
    neg r24
    sbci r25,0
.Lsource_magnitude:
    ldi r18,123
    ldi r19,20
    call CombatShared3
    lsr r25
    ror r24
    sbrs r27,7
    ret
    neg r25
    neg r24
    sbci r25,0
    ret
FUNC AirAdvance
    movw r30,r24
    ld r18,Z
    ldd r19,Z+1
    ldd r20,Z+2
    ldd r21,Z+3
    add r18,r20
    adc r19,r21
    st Z,r18
    std Z+1,r19
    subi r20,48
    sbci r21,0
    std Z+2,r20
    std Z+3,r21
    cp r1,r18
    cpc r1,r19
    brlt .Lair_horizontal
.Lair_landed:
    st Z,r1
    std Z+1,r1
    ldi r24,4
    std Z+8,r24
.Lair_horizontal:
    ldd r22,Z+4
    ldd r23,Z+5
    mov r26,r23
    sbrs r23,7
    rjmp 1f
    neg r23
    neg r22
    sbci r23,0
1:  ldi r24,25
    mul r22,r24
    movw r18,r0
    mul r23,r24
    add r19,r0
    clr r1
    ldd r20,Z+6
    ldd r21,Z+7
    call CombatShared26
    std Z+6,r18
    std Z+7,r19
    sbrc r26,7
    neg r24
    ret
