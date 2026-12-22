/* Countdown-driven pterry spawn, position selection and initialization.
 * Preserve callbacks, RNG carry, player checks and all byte wrap. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro SBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro SLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro SSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.section .text.DividePterryCountdownByTwo,"ax",@progbits
.global DividePterryCountdownByTwo
.type DividePterryCountdownByTwo,@function
DividePterryCountdownByTwo:
    lds r18,ram+JO_PterryCountdownHi
    lds r19,ram+JO_PterryCountdownLo
    lsr r18
    ror r19
    sts ram+JO_PterryCountdownLo,r19
    sts ram+JO_PterryCountdownHi,r18
    ret
.size DividePterryCountdownByTwo,.-DividePterryCountdownByTwo

.section .text.InitializeNewPterryObject,"ax",@progbits
.global InitializeNewPterryObject
.type InitializeNewPterryObject,@function
InitializeNewPterryObject:
    push r16
    mov r16,r24
    SBASE
    ldi r18,JO_PterryState_Normal
    SSTORE r18,JO_GameObjectState
    ldi r18,4
    SSTORE r18,JO_ObjectBirdLevelAndType
    SSTORE r1,JO_GameObjectYVelocityHi
    SSTORE r1,JO_GameObjectYVelocityLo
    ldi r18,3
    SSTORE r18,JO_GameObjectAnimationCounter
    ldi r18,2
    SSTORE r18,JO_GameObjectAnimationFrame
    ldi r18,250
    SSTORE r18,JO_GameObjectChargingTimer
    ldi r18,2
    SSTORE r18,JO_GameObjectAITimerLo
    call SetPterryInitialSpawnParameters
    cpi r16,10
    brne 1f
    lds r18,ram+JO_PterryAgressionFlag
    cpi r18,2
    brne 1f
    lds r18,ram+JO_PterryAgressionFlag+1
    cpi r18,2
    brne 1f
    sts ram+JO_PterryCountdownHi,r1
    ldi r18,20
    sts ram+JO_PterryCountdownLo,r18
    pop r16
    ret
1:  call UpdatePterryRespawnTimer
    pop r16
    jmp DividePterryCountdownByTwo
.size InitializeNewPterryObject,.-InitializeNewPterryObject

.section .text.SpawnPterryFromCountdown,"ax",@progbits
.global SpawnPterryFromCountdown
.type SpawnPterryFromCountdown,@function
SpawnPterryFromCountdown:
    ldi r24,9
1:  SBASE
    SLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Born2
    breq .Sblocked
    cpi r18,JO_State_Invincible
    breq .Sblocked
    cpi r18,JO_State_Born1
    breq .Sblocked
    dec r24
    cpi r24,2
    brsh 1b
    ldi r24,JO_SFX_PterryArrival
    call ScheduleSFX
    lds r18,ram+JO_PterryAliveCount
    inc r18
    sts ram+JO_PterryAliveCount,r18
    ldi r24,10
2:  SBASE
    SLOAD r18,JO_GameObjectState
    tst r18
    brne 3f
    jmp InitializeNewPterryObject
3:  inc r24
    cpi r24,13
    brlo 2b
    ret
.Sblocked:
    lds r18,ram+JO_PterryCountdownLo
    inc r18
    sts ram+JO_PterryCountdownLo,r18
    ret
.size SpawnPterryFromCountdown,.-SpawnPterryFromCountdown

.section .text.RunPterryCountdown,"ax",@progbits
.global RunPterryCountdown
.type RunPterryCountdown,@function
RunPterryCountdown:
    lds r18,ram+JO_Difficulty
    tst r18
    breq .Sdone
    lds r18,ram+JO_PterryAliveCount
    cpi r18,3
    breq .Sdone
    lds r18,ram+JO_PterryCountdownLo
    dec r18
    sts ram+JO_PterryCountdownLo,r18
    lds r19,ram+JO_PterryCountdownHi
    sbrc r19,7
    jmp SpawnPterryFromCountdown
    cpi r18,255
    brne .Sdone
    dec r19
    sts ram+JO_PterryCountdownHi,r19
    sbrc r19,7
    jmp SpawnPterryFromCountdown
.Sdone:
    ret
.size RunPterryCountdown,.-RunPterryCountdown

.macro SPAWN_TABLE table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm r18,Z
.endm
.macro SPAWN_PLAYER reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r22
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.SetPterryInitialSpawnParameters,"ax",@progbits
.global SetPterryInitialSpawnParameters
.type SetPterryInitialSpawnParameters,@function
SetPterryInitialSpawnParameters:
    push r16
    push r17
    push r28
    mov r16,r24
    ldi r17,255
.Sretry:
    call ReturnRandInA
    mov r28,r24
    andi r28,JO_PTERRY_SPAWN_Y_COORD_MASK
    call ReturnRandInA
    mov r20,r24
    andi r20,JO_PTERRY_SPAWN_XDIRVEL_MASK
    lds r22,ram+JO_PlayerCount
    mov r24,r16
    SBASE
    SPAWN_TABLE PterrySpawnYCoordLUT,r28
    SSTORE r18,JO_GameObjectYCoordHi
    SPAWN_TABLE PterrySpawnXCoordLUT,r20
    SSTORE r18,JO_GameObjectXCoordHi
    SPAWN_TABLE PterrySpawnDirectionLUT,r20
    SSTORE r18,JO_GameObjectDirection
    SPAWN_TABLE PterrySpawnXVelocityLUT,r20
    SSTORE r18,JO_GameObjectXVelocity
    SSTORE r1,JO_GameObjectXCoordLo
    SSTORE r1,JO_GameObjectYCoordLo
    SSTORE r1,JO_GameObjectAnimationDelay
    SSTORE r1,JO_PterryDefeatedFlag
    SLOAD r18,JO_GameObjectXCoordHi
    SLOAD r19,JO_GameObjectYCoordHi
.Splayer:
    SPAWN_PLAYER r23,JO_GameObjectXCoordHi
    mov r24,r18
    sub r24,r23
    sbrs r24,7
    neg r24
    cpi r24,JO_PTERRY_MIN_SPAWN_DIST_X
    brsh .Splayer_safe
    SPAWN_PLAYER r23,JO_GameObjectYCoordHi
    mov r24,r19
    sub r24,r23
    sbrs r24,7
    com r24
    cpi r24,JO_PTERRY_MIN_SPAWN_DIST_Y
    brlo .Stoo_close
.Splayer_safe:
    tst r22
    breq .Sposition_done
    dec r22
    rjmp .Splayer
.Stoo_close:
    dec r17
    breq .Sposition_done
    rjmp .Sretry
.Sposition_done:
    pop r28
    pop r17
    pop r16
    ret
.size SetPterryInitialSpawnParameters,.-SetPterryInitialSpawnParameters
