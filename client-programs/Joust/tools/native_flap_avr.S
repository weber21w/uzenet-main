/* Native flap impulse. The gameplay callers pass a bird slot (0..9).
 * Offsets are generated from the same packed RAM layout used by C.
 * Only call-clobbered registers; preserve the ROM's wrap and sound behavior. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro JLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro JSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro JLIFT reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r22
    adc r31,r1
    lpm \reg,Z
.endm
.section .text.ApplyBirdFlapPhysics,"ax",@progbits
.global ApplyBirdFlapPhysics
.type ApplyBirdFlapPhysics,@function
ApplyBirdFlapPhysics:
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
    JLOAD r18,JO_GameObjectState
    cpi r18,JO_State_TrollHasBird
    brne 1f
    clr r24
    ret
1:  JLOAD r22,JO_ObjectBirdLevelAndType
    JLOAD r18,JO_GameObjectYVelocityLo
    JLOAD r19,JO_GameObjectYVelocityHi
    JLIFT r20,BirdFlapLiftFactorLoLUT
    JLIFT r21,BirdFlapLiftFactorHiLUT
    sub r18,r20
    sbc r19,r21
    JSTORE r18,JO_GameObjectYVelocityLo
    JSTORE r19,JO_GameObjectYVelocityHi
    JLOAD r18,JO_GameObjectInAir
    tst r18
    brne 2f
    JLOAD r18,JO_GameObjectYCoordHi
    dec r18
    st Z,r18
2:  ldi r18,1
    JSTORE r18,JO_GameObjectAnimationFrame
    JSTORE r18,JO_GameObjectInAir
    JSTORE r1,JO_GameObjectPlatformSkipState
    cpi r24,2
    brsh 3f
    ldi r24,JO_SFX_PlayerBirdFlap
    call ScheduleSFX
3:  ldi r24,1
    ret
.size ApplyBirdFlapPhysics,.-ApplyBirdFlapPhysics
