/* GPL-3.0-or-later. Original motion recognizers and deterministic timeouts.
 * The32 source timeout bytes are resident, avoiding a SPI table-cache access
 * for every attempted direction parser. Values/PRNG advancement are unchanged.
 * All entry points preserve the normal AVR ABI, without interrupt masks. */
#include <avr/io.h>
.section .text.OriginalMotionStep,"ax",@progbits
.global OriginalMotionStep
.type OriginalMotionStep,@function
/* m=r24:r25, kind=r22, direction=r20, events=r18, timeout=r16. */
OriginalMotionStep:
    movw r30,r24
    mov r19,r16
    rjmp MotionStepRaw
.global MotionStepRaw
.type MotionStepRaw,@function
/* Private: Z=track, kind22/dir20/events18/timeout19. Preserve21/23/X. */
MotionStepRaw:
    ld r25,Z
    tst r25
    breq .Lmotion_directions
    ldd r0,Z+1
    dec r0
    std Z+1,r0
    breq .Lmotion_reset
.Lmotion_directions:
    cpi r25,3
    brsh .Lmotion_buttons
    ldi r24,4
    tst r25
    brne .Lmotion_later
    tst r22
    breq .Lmotion_wanted
    cpi r22,2
    breq .Lmotion_wanted
    ldi r24,2
    rjmp .Lmotion_wanted
.Lmotion_later:
    cpi r22,2
    brne 1f
    ldi r24,5
    cpi r25,1
    breq .Lmotion_wanted
    ldi r24,1
    rjmp .Lmotion_wanted
1:  tst r22
    breq 1f
    ldi r24,4
    cpi r25,1
    breq .Lmotion_wanted
    ldi r24,6
    rjmp .Lmotion_wanted
1:  ldi r24,6
    cpi r25,1
    breq .Lmotion_wanted
    ldi r24,2
.Lmotion_wanted:
    cp r20,r24
    brne .Lmotion_none
    inc r25
    st Z,r25
    std Z+1,r19
    cpi r25,3
    brlo .Lmotion_none
    mov r0,r19
    dec r0
    std Z+1,r0
    breq .Lmotion_reset
.Lmotion_buttons:
    mov r24,r18
    andi r24,7
    breq .Lmotion_none
    st Z,r1
    std Z+1,r1
    ldi r24,1
    ret
.Lmotion_reset:
    st Z,r1
.Lmotion_none:
    clr r24
    ret

.section .text.SuperMotionStep,"ax",@progbits
.global SuperMotionStep
.type SuperMotionStep,@function
/* m=r24:r25, back flags=r22, dir=r20, buttons=r18, timeout=r16. */
SuperMotionStep:
    movw r30,r24
    ld r25,Z
    tst r25
    breq 1f
    ldd r0,Z+1
    dec r0
    std Z+1,r0
    brne 1f
    clr r25
    st Z,r25
1:  cpi r25,6
    brsh .Lsuper_buttons
    mov r19,r25
    cpi r19,3
    brlo 1f
    subi r19,3
1:  ldi r24,4
    tst r19
    breq .Lsuper_wanted
    ldi r24,6
    sbrc r22,0
    ldi r24,5
    cpi r19,1
    breq .Lsuper_wanted
    ldi r24,2
    sbrc r22,0
    ldi r24,1
.Lsuper_wanted:
    cp r20,r24
    brne .Lsuper_none
    inc r25
    std Z+1,r16
    cpi r25,5
    brne 1f
    sbrc r22,1
    ldi r25,6
1:  st Z,r25
.Lsuper_buttons:
    cpi r25,6
    brne .Lsuper_none
    tst r18
    breq .Lsuper_none
    st Z,r1
    std Z+1,r1
    ldi r24,1
    ret
.Lsuper_none:
    clr r24
    ret

.section .text.MotionSample,"ax",@progbits
.global MotionSample
.type MotionSample,@function
/* m=r24:r25, track=r22:r23, kind=r20, dir=r18, events=r16. */
MotionSample:
    movw r30,r22
    ld r21,Z
    movw r26,r24
    adiw r26,4
    ld r24,X
    ldi r25,109
    mul r24,r25
    ldi r25,89
    add r0,r25
    mov r23,r0
    clr r1
    push r30
    push r31
    mov r24,r23
    call MotionTimeout
    mov r19,r24
    pop r31
    pop r30
    mov r22,r20
    mov r20,r18
    mov r18,r16
    call MotionStepRaw
    ld r25,Z
    cp r21,r25
    brlo 1f
    cpi r21,2
    brne 2f
    tst r24
    breq 2f
1:  st X,r23
2:  ret

.section .text.MotionTimeout,"ax",@progbits
.global MotionTimeout
.type MotionTimeout,@function
/* Internal leaf, seed24 -> timeout24. Preserve21/23/X and other arguments. */
MotionTimeout:
    lsr r24
    lsr r24
    lsr r24
    ldi r30,lo8(MotionTimeouts)
    ldi r31,hi8(MotionTimeouts)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    ret

.section .text.SuperLevel,"ax",@progbits
.global SuperLevel
.type SuperLevel,@function
/* slot24, normalized buttons22 -> min(popcount3, meter/48). */
SuperLevel:
    ldi r30,lo8(custom_timer)
    ldi r31,hi8(custom_timer)
    add r30,r24
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Lsuper_level_ordinary
    clr r24
    ret
.Lsuper_level_ordinary:
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    add r30,r24
    adc r31,r1
    ld r18,Z
    clr r24
    sbrc r22,0
    inc r24
    sbrc r22,1
    inc r24
    sbrc r22,2
    inc r24
    clr r19
1:  subi r18,48
    brlo 2f
    inc r19
    rjmp 1b
2:  cp r19,r24
    brsh 1f
    mov r24,r19
1:  ret

.section .text.ChargeHold,"ax",@progbits
.global ChargeHold
.type ChargeHold,@function
ChargeHold:
    movw r30,r24
    tst r22
    breq .Lcharge_release
    ld r18,Z
    tst r18
    brne .Lcharge_started
    ldi r26,lo8(custom_timer)
    ldi r27,hi8(custom_timer)
    cpi r24,lo8(game+44)
    brlo .Lcharge_custom_slot
    adiw r26,1
.Lcharge_custom_slot:
    ld r19,X
    tst r19
    breq .Lcharge_started
    ldi r18,55
.Lcharge_started:
    cpi r18,60
    brsh 1f
    inc r18
    st Z,r18
1:  ldi r18,12
    std Z+1,r18
    ret
.Lcharge_release:
    ld r18,Z
    cpi r18,60
    brlo .Lcharge_unqualified
    ldd r18,Z+1
    tst r18
    breq 1f
    dec r18
    std Z+1,r18
    ret
1:  st Z,r1
    ret
.Lcharge_unqualified:
    st Z,r1
    std Z+1,r1
    ret

.section .text.WarpCommand,"ax",@progbits
.global WarpCommand
.type WarpCommand,@function
/* track24, direction flags pointer22, dir20, p18, k16. */
WarpCommand:
    push r14
    push r15
    push r16
    push r17
    mov r14,r18
    mov r15,r16
    movw r30,r24
    ld r0,Z
    movw r26,r22
    ld r17,X
    tst r0
    brne 1f
    cpi r20,1
    brne 2f
    ori r17,128
    rjmp 3f
2:  cpi r20,2
    brne 1f
    andi r17,127
3:  st X,r17
1:  andi r17,128
    breq 1f
    mov r18,r20
    andi r20,12
    sbrc r18,0
    ori r20,2
    sbrc r18,1
    ori r20,1
1:  ldi r22,1
    mov r18,r14
    or r18,r15
    ldi r16,17
    call OriginalMotionStep
    tst r24
    breq .Lwarp_none
    mov r18,r14
    mov r19,r18
    dec r19
    and r18,r19
    brne .Lwarp_chord
    mov r18,r15
    mov r19,r18
    dec r19
    and r18,r19
    breq .Lwarp_none
.Lwarp_chord:
    ldi r24,78
    tst r15
    breq 1f
    ldi r24,80
1:  tst r17
    breq .Lwarp_return
    inc r24
    rjmp .Lwarp_return
.Lwarp_none:
    ldi r24,255
.Lwarp_return:
    pop r17
    jmp CombatRestore5

.section .text.CircleStep,"ax",@progbits
.global CircleStep
.type CircleStep,@function
CircleStep:
    movw r30,r24
    ld r18,Z
    ldd r19,Z+1
    tst r19
    breq 1f
    dec r19
    std Z+1,r19
    brne 1f
    clr r18
    st Z,r18
1:  cpi r22,16
    brsh .Lcircle_result
    movw r26,r30
    ldi r30,lo8(CircleDirections)
    ldi r31,hi8(CircleDirections)
    add r30,r22
    adc r31,r1
    lpm r20,Z
    movw r30,r26
    mov r21,r20
    andi r20,15
    breq .Lcircle_result
    andi r21,96
    tst r18
    breq .Lcircle_advance
    mov r19,r18
    andi r19,96
    cp r19,r21
    breq .Lcircle_result
.Lcircle_advance:
    mov r19,r18
    andi r19,15
    or r19,r20
    andi r18,144
    cpi r19,15
    brne 1f
    ldi r20,16
    tst r18
    breq 2f
    ldi r20,128
2:  mov r18,r20
    clr r19
1:  or r18,r19
    or r18,r21
    st Z,r18
    ldi r19,17
    std Z+1,r19
.Lcircle_result:
    ldi r24,2
    sbrc r18,7
    ret
    ldi r24,1
    sbrc r18,4
    ret
    clr r24
    ret

.section .progmem.command_timeouts,"a",@progbits
.global MotionTimeouts
.type MotionTimeouts,@object
.size MotionTimeouts,32
MotionTimeouts:
.byte 10,11,10,12,10,13,10,11,10,12,10,13,10,14,10,15,10,16,10,17,10,11,10,12,10,13,10,14,10,11,10,12

/* Original relative cardinal direction -> occupancy bit | encoded quadrant. */
CircleDirections:
.byte 0,68,1,0,34,0,0,0,104,0,0,0,0,0,0,0
