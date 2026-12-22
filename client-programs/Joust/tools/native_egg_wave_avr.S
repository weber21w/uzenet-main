/* Original twelve-egg placement. RNG and validation communicate through the
 * emulated carry byte; AVR pointer arithmetic must not alter that state. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro EWLOOK reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.macro EWSTORE reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,\index
    adc r31,r1
    JP_STORE \reg,\offset
.endm
.macro EWZERO offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE r1,\offset
.endm
.section .text.EggWaveCandidateLocationIsValid,"ax",@progbits
.global EggWaveCandidateLocationIsValid
.type EggWaveCandidateLocationIsValid,@function
EggWaveCandidateLocationIsValid:
    /* Valid egg slots are 0..11. Only higher, already-placed slots count. */
    mov r25,r24
    ldi r30,lo8(ram+JO_EggY)
    ldi r31,hi8(ram+JO_EggY)
    add r30,r24
    adc r31,r1
    ld r18,Z
    ldi r26,lo8(ram+JO_EggY+11)
    ldi r27,hi8(ram+JO_EggY+11)
    ldi r21,11
    ldi r20,5
.EWrow:
    cp r21,r25
    breq .EWspacing
    ld r22,X
    cp r18,r22
    brne 1f
    dec r20
    breq .EWfull
1:  sbiw r26,1
    dec r21
    rjmp .EWrow
.EWspacing:
    ldi r30,lo8(ram+JO_EggX)
    ldi r31,hi8(ram+JO_EggX)
    add r30,r25
    adc r31,r1
    ld r19,Z
    ldi r26,lo8(ram+JO_EggY+11)
    ldi r27,hi8(ram+JO_EggY+11)
    ldi r30,lo8(ram+JO_EggX+11)
    ldi r31,hi8(ram+JO_EggX+11)
    ldi r21,11
.EWdistance:
    cp r21,r25
    breq .EWvalid
    ld r22,X
    ld r23,Z
    cp r18,r22
    brne 1f
    mov r24,r19
    sub r24,r23
    sbrc r24,7
    neg r24
    cpi r24,5
    brlo .EWclose
1:  sbiw r26,1
    sbiw r30,1
    dec r21
    rjmp .EWdistance
.EWvalid:
    ldi r24,1
    sts CpuCarryFlag,r24
    ret
.EWfull:
    ldi r18,1
    sts CpuCarryFlag,r18
    clr r24
    ret
.EWclose:
    sts CpuCarryFlag,r1
    clr r24
    ret
.size EggWaveCandidateLocationIsValid,.-EggWaveCandidateLocationIsValid

.section .text.SetupEggWave,"ax",@progbits
.global SetupEggWave
.type SetupEggWave,@function
SetupEggWave:
    push r16
    push r17
    ldi r16,11
    ldi r17,7
    sts ram+JO_EnemyBirdCount,r1
    ldi r18,12
    sts ram+JO_EggsPresentCount,r18
    call ReturnRandInA
.EWcandidate:
    EWLOOK r18,NewEggXMaximum,r17
    cp r24,r18
    brlo .EWfits
    ldi r18,1
    sts CpuCarryFlag,r18
    rjmp .EWretry
.EWfits:
    EWLOOK r18,NewEggXOffset,r17
    add r18,r24
    EWSTORE r18,JO_EggX,r16
    EWLOOK r18,NewEggYCoordinate,r17
    EWSTORE r18,JO_EggY,r16
    cpi r16,11
    breq .EWplaced
    mov r24,r16
    call EggWaveCandidateLocationIsValid
    tst r24
    brne .EWplaced
    rjmp .EWretry
.EWplaced:
    lds r18,ram+JO_EggWaveEnemyType
    EWSTORE r18,JO_EggLevelAndType,r16
    ldi r18,JO_EggState_Egg
    EWSTORE r18,JO_EggStateBase,r16
    call CalculateLevelDifficultyRandomTimer
    mov r24,r16
    subi r24,243
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
    lds r18,ram+JO_Temp5E
    movw r30,r26
    subi r30,lo8(-(JO_GameObjectCountdownLo))
    sbci r31,hi8(-(JO_GameObjectCountdownLo))
    st Z,r18
    lds r18,ram+JO_Temp5F
    movw r30,r26
    subi r30,lo8(-(JO_GameObjectCountdownHi))
    sbci r31,hi8(-(JO_GameObjectCountdownHi))
    st Z,r18
    EWZERO JO_GameObjectDirection
    EWZERO JO_ObjectWiggleAnimation
    EWZERO JO_GameObjectInAir
    EWZERO JO_GameObjectXVelocity
    EWZERO JO_GameObjectYVelocityLo
    EWZERO JO_GameObjectYVelocityHi
    tst r16
    breq .EWdone
    dec r16
.EWretry:
    /* Every retry, and every egg after the first, rolls platform AFTER RNG. */
    call ReturnRandInA
    subi r17,1
    brcc 1f
    ldi r17,7
1:  rjmp .EWcandidate
.EWdone:
    pop r17
    pop r16
    ret
.size SetupEggWave,.-SetupEggWave
