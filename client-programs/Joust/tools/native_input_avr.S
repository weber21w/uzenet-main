/* Player slots 0 and 1: fire edge/debounce, ground delay and air/ground
 * steering. Y survives callbacks; no permanent scratch or stack locals. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro PLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro PSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro PSLOT
    mov r24,r28
    subi r24,lo8(ram)
.endm
.section .text.ProcessPlayerInput,"ax",@progbits
.global ProcessPlayerInput
.type ProcessPlayerInput,@function
ProcessPlayerInput:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    sts ram+JO_Temp5E,r1
    PLOAD r18,JO_P0CurrentFire
    sts ram+JO_Temp5F,r18
    PLOAD r19,JO_P0FireDebounce
    cp r18,r19
    breq .Pdelay
    st Z,r18
    sbrc r18,7
    rjmp .Prelease
    ldi r18,1
    sts ram+JO_Temp5E,r18
    call ApplyBirdFlapPhysics
    PLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Pdelay
    PSLOT
    call ClearSkidStateAndSound
    rjmp .Pdelay
.Prelease:
    PSTORE r1,JO_GameObjectAnimationFrame
.Pdelay:
    PLOAD r18,JO_GameObjectInAir
    tst r18
    brne .Pjoy
    PLOAD r18,JO_P0JoyDelay
    tst r18
    breq .Preload
    dec r18
    st Z,r18
    rjmp .Pdone
.Preload:
    ldi r18,4
    st Z,r18
.Pjoy:
    lds r18,ram+JO_SWCHA
    PSLOT
    tst r24
    breq .Pnormalized
    swap r18
.Pnormalized:
    sbrs r18,7
    rjmp .Pright
    sbrs r18,6
    rjmp .Pleft
    rjmp .Pdone
.Pright:
    PLOAD r18,JO_GameObjectInAir
    tst r18
    breq .Pright_ground
    ldi r18,JO_Direction_Right
    PSTORE r18,JO_GameObjectDirection
    lds r18,ram+JO_Temp5E
    tst r18
    brne 1f
    rjmp .Pdone
1:
    rjmp .Pinc
.Pright_ground:
    PLOAD r18,JO_GameObjectXVelocity
    sbrs r18,7
    rjmp .Pright_nonnegative
    cpi r18,JO_SKID_VELOCITY_THRESHOLD_LEFT
    brsh .Pright_accel
    ldi r20,JO_Direction_Left
    rjmp .Pstart_skid
.Pright_nonnegative:
    tst r18
    brne .Pright_accel
    PLOAD r19,JO_GameObjectDirection
    sbrs r19,7
    rjmp .Pright_accel
    ldi r18,JO_Direction_Right
    PSTORE r18,JO_GameObjectDirection
    rjmp .Pdone
.Pright_accel:
    PLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Pinc
    sbrc r18,7
    rjmp .Pdone
    PSLOT
    call ClearSkidStateAndSound
.Pinc:
    PLOAD r18,JO_GameObjectXVelocity
    inc r18
    st Z,r18
    rjmp .Pdone
.Pleft:
    PLOAD r18,JO_GameObjectInAir
    tst r18
    breq .Pleft_ground
    ldi r18,JO_Direction_Left
    PSTORE r18,JO_GameObjectDirection
    lds r18,ram+JO_Temp5E
    tst r18
    breq .Pdone
    rjmp .Pdec
.Pleft_ground:
    PLOAD r18,JO_GameObjectXVelocity
    sbrc r18,7
    rjmp .Pleft_accel
    tst r18
    breq .Pleft_zero
    cpi r18,JO_SKID_VELOCITY_THRESHOLD_RIGHT
    brlo .Pleft_accel
    ldi r20,JO_Direction_Right
    rjmp .Pstart_skid
.Pleft_zero:
    PLOAD r19,JO_GameObjectDirection
    sbrc r19,7
    rjmp .Pleft_accel
    ldi r18,JO_Direction_Left
    PSTORE r18,JO_GameObjectDirection
    rjmp .Pdone
.Pleft_accel:
    PLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Pdec
    sbrs r18,7
    rjmp .Pdone
    PSLOT
    call ClearSkidStateAndSound
.Pdec:
    PLOAD r18,JO_GameObjectXVelocity
    dec r18
    st Z,r18
.Pdone:
    pop r29
    pop r28
    ret
.Pstart_skid:
    PLOAD r18,JO_GameObjectSkidDirection
    tst r18
    brne .Pdone
    PLOAD r18,JO_GameObjectYCoordHi
    inc r18
    st Z,r18
    PSTORE r20,JO_GameObjectSkidDirection
    ldi r18,JO_SKID_ANIMATION_FRAME
    PSTORE r18,JO_GameObjectFootstepAnimIndex
    ldi r24,JO_SFX_Skid
    pop r29
    pop r28
    jmp ScheduleSFX
.size ProcessPlayerInput,.-ProcessPlayerInput
