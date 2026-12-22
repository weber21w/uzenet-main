/* Ground animation and skid deceleration for bird slots 0..9.
 * Keep byte wrap, sound ordering and post-sound footstep reset intact.
 * Leaf paths use no stack; the two-sound path saves only the slot byte. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro GBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro GLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro GSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.section .text.ClearSkidStateAndSound,"ax",@progbits
.global ClearSkidStateAndSound
.type ClearSkidStateAndSound,@function
ClearSkidStateAndSound:
    GBASE
    GLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Gclear_done
    GLOAD r18,JO_GameObjectYCoordHi
    dec r18
    st Z,r18
    GSTORE r1,JO_GameObjectSkidDirection
    GSTORE r1,JO_GameObjectFootstepAnimIndex
    ldi r24,JO_SFX_Skid
    jmp SilenceSFXIfPlaying
.Gclear_done:
    ret
.size ClearSkidStateAndSound,.-ClearSkidStateAndSound

.section .text.ProcessSkidDeceleration,"ax",@progbits
.global ProcessSkidDeceleration
.type ProcessSkidDeceleration,@function
ProcessSkidDeceleration:
    GBASE
    GLOAD r18,JO_GameObjectChargingTimer
    tst r18
    breq .Gdecelerate
    dec r18
    st Z,r18
    ret
.Gdecelerate:
    GLOAD r18,JO_GameObjectXVelocity
    sbrc r18,7
    rjmp .Gnegative
    dec r18
    rjmp .Gvelocity
.Gnegative:
    inc r18
.Gvelocity:
    st Z,r18
    tst r18
    brne .Greload
    jmp ClearSkidStateAndSound
.Greload:
    ldi r18,4
    GSTORE r18,JO_GameObjectChargingTimer
    ret
.size ProcessSkidDeceleration,.-ProcessSkidDeceleration

.section .text.ProcessFootstepAnimation,"ax",@progbits
.global ProcessFootstepAnimation
.type ProcessFootstepAnimation,@function
ProcessFootstepAnimation:
    GBASE
    GLOAD r18,JO_GameObjectFootstepAnimTimer
    tst r18
    breq .Gstep
    dec r18
    st Z,r18
    ret
.Gstep:
    GLOAD r18,JO_GameObjectXVelocity
    sbrs r18,7
    neg r18
    subi r18,-2
    GLOAD r19,JO_GameObjectFootstepAnimIndex
    sbrc r18,7
    rjmp .Gfast
    GSTORE r18,JO_GameObjectFootstepAnimTimer
    inc r19
    rjmp .Gindex
.Gfast:
    GSTORE r1,JO_GameObjectFootstepAnimTimer
    cpi r18,255
    brne .Gtwo
    inc r19
    cpi r19,2
    brne .Gindex
    inc r19
    rjmp .Gindex
.Gtwo:
    subi r19,-2
.Gindex:
    GSTORE r19,JO_GameObjectFootstepAnimIndex
    cpi r19,4
    brlo .Gstep_done
    push r24
    ldi r24,JO_SFX_PlayerFootstep
    call SilenceSFXIfPlaying
    ldi r24,JO_SFX_PlayerFootstep
    call ScheduleSFX
    pop r24
    GBASE
    GSTORE r1,JO_GameObjectFootstepAnimIndex
.Gstep_done:
    ret
.size ProcessFootstepAnimation,.-ProcessFootstepAnimation
