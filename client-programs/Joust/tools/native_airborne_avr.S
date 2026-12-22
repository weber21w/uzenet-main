/* Bird/pterry/rider airborne integration. Preserve byte-wise ceiling rebound,
 * wrap removal, troll capture and callback ordering from src/physics.c.
 * Y = ram+slot; two saved registers, no persistent or stack-local scratch. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro BLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro BSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro BTABLE reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r20
    adc r31,r1
    lpm \reg,Z
.endm
.macro BSLOT
    mov r24,r28
    subi r24,lo8(ram)
.endm
.macro BTAIL target
    pop r29
    pop r28
    jmp \target
.endm
.section .text.UpdateAirborneObjectPhysics,"ax",@progbits
.global UpdateAirborneObjectPhysics
.type UpdateAirborneObjectPhysics,@function
UpdateAirborneObjectPhysics:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    BLOAD r18,JO_GameObjectState
    cpi r18,JO_State_TrollHasBird
    brne .Bnormal
    BLOAD r18,JO_GameObjectYCoordHi
    cpi r18,0xbb
    brsh .Bheld_dead
    inc r18
    st Z,r18
    rjmp .Bdone
.Bheld_dead:
    cpi r24,2
    brlo 1f
    rjmp .Bkill
1:  BSTORE r1,JO_GameObjectState
    BTAIL StartPlayerDeath
.Bnormal:
    BLOAD r20,JO_ObjectBirdLevelAndType
    ldi r30,lo8(ram+JO_BirdPhysicsIndexMinByType)
    ldi r31,hi8(ram+JO_BirdPhysicsIndexMinByType)
    add r30,r20
    adc r31,r1
    ld r18,Z
    sts ram+JO_Temp60,r18
    adiw r30,JO_BirdPhysicsIndexMaxByType-JO_BirdPhysicsIndexMinByType
    ld r18,Z
    sts ram+JO_Temp61,r18
    BTABLE r18,BirdWeightByTypeLUT
    sts ram+JO_Temp64,r18
    BTABLE r18,BirdMaxDownVelocityByTypeLUT
    sts ram+JO_Temp62,r18
    BTABLE r18,BirdMaxUpVelocityByTypeLUT
    sts ram+JO_Temp63,r18
    BLOAD r20,JO_GameObjectXVelocity
    subi r20,-5
    lds r18,ram+JO_Temp61
    sbrc r20,7
    rjmp .Bclamp_max
    cp r20,r18
    brsh .Bclamp_min
.Bclamp_max:
    mov r20,r18
.Bclamp_min:
    lds r18,ram+JO_Temp60
    cp r18,r20
    brsh .Bx_velocity
    mov r20,r18
.Bx_velocity:
    mov r18,r20
    subi r18,5
    BSTORE r18,JO_GameObjectXVelocity
    BLOAD r18,JO_GameObjectXCoordLo
    BLOAD r19,JO_GameObjectXCoordHi
    BTABLE r22,XPositionIncrementTableLoLUT
    BTABLE r23,XPositionIncrementTableHiLUT
    add r18,r22
    adc r19,r23
    BSTORE r18,JO_GameObjectXCoordLo
    BSTORE r19,JO_GameObjectXCoordHi
    BSLOT
    mov r20,r24
    BTABLE r22,ObjectScreenWrapXRightEdgeLUT
    cp r22,r19
    brsh .Bleft_wrap
    BTABLE r19,ObjectScreenWrapXLeftEdgeLUT
    rjmp .Bwrapped
.Bleft_wrap:
    BTABLE r23,ObjectScreenWrapXLeftEdgeLUT
    cp r19,r23
    brsh .Bgravity_check
    mov r19,r22
.Bwrapped:
    BSTORE r19,JO_GameObjectXCoordHi
    cpi r24,13
    brsh .Bgravity_check
    BLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Hit
    brne 2f
    rjmp .Bkill
2:  cpi r18,JO_PterryState_Leaving
    brne .Bgravity_check
    rjmp .Bremove_pterry
.Bgravity_check:
    BLOAD r18,JO_ObjectBirdLevelAndType
    cpi r18,4
    breq .Bgravity
    BLOAD r18,JO_GameObjectInAir
    tst r18
    breq .By_position
.Bgravity:
    BLOAD r18,JO_GameObjectYVelocityLo
    BLOAD r19,JO_GameObjectYVelocityHi
    lds r20,ram+JO_Temp64
    add r18,r20
    adc r19,r1
    sbrc r19,7
    rjmp .Brise_limit
    lds r20,ram+JO_Temp62
    cp r20,r19
    brsh .Bstore_gravity
    rjmp .Blimit
.Brise_limit:
    lds r20,ram+JO_Temp63
    cp r19,r20
    brsh .Bstore_gravity
.Blimit:
    clr r18
    mov r19,r20
.Bstore_gravity:
    BSTORE r19,JO_GameObjectYVelocityHi
    BSTORE r18,JO_GameObjectYVelocityLo
.By_position:
    BLOAD r18,JO_GameObjectYVelocityLo
    BLOAD r19,JO_GameObjectYVelocityHi
    BLOAD r22,JO_GameObjectYCoordLo
    BLOAD r23,JO_GameObjectYCoordHi
    add r22,r18
    adc r23,r19
    BSTORE r22,JO_GameObjectYCoordLo
    BSTORE r23,JO_GameObjectYCoordHi
    cpi r23,16
    brsh .Btroll_height
    sbrs r19,7
    rjmp .Bstore_ceiling
    /* The 6502 negates each byte independently, not as a 16-bit pair. */
    neg r18
    neg r19
    lsr r19
    ror r18
    lsr r19
    ror r18
    BSTORE r19,JO_GameObjectYVelocityHi
    BSTORE r18,JO_GameObjectYVelocityLo
.Bstore_ceiling:
    ldi r18,16
    BSTORE r18,JO_GameObjectYCoordHi
    rjmp .Bdone
.Btroll_height:
    BSLOT
    mov r20,r24
    BTABLE r18,TrollGrabHeight
    cp r23,r18
    brsh 5f
    rjmp .Bdone
5:
    cpi r24,13
    brsh .Bremove_egg
    ldi r18,JO_State_TrollHasBird
    BSTORE r18,JO_GameObjectState
    rjmp .Bdone
.Bremove_egg:
    BSTORE r1,JO_GameObjectState
    lds r18,ram+JO_EggsPresentCount
    dec r18
    sts ram+JO_EggsPresentCount,r18
    brne .Bdone
    lds r18,ram+JO_EnemyBirdCount
    tst r18
    brne .Bdone
    BTAIL SetupNextLevel
.Bkill:
    BSLOT
    BSTORE r1,JO_GameObjectState
    /* Preserve the compact-RAM translator's rejection of unmapped alive
     * slots, rather than indexing across its removed SRAM gap. */
    cpi r24,11
    brlo 4f
    jmp abort
4:
    BSTORE r1,JO_GameObjectAlive
    cpi r24,2
    brsh .Benemy_dead
    ldi r30,lo8(ram+JO_P0Lives)
    ldi r31,hi8(ram+JO_P0Lives)
    add r30,r24
    adc r31,r1
    ld r18,Z
    sbrc r18,7
    rjmp .Bdone
    BTAIL SpawnNewBird
.Benemy_dead:
    lds r18,ram+JO_EnemyBirdCount
    dec r18
    sts ram+JO_EnemyBirdCount,r18
    brne .Bdone
    lds r18,ram+JO_EggsPresentCount
    tst r18
    brne .Bdone
    BTAIL SetupNextLevel
.Bdone:
    pop r29
    pop r28
    ret
.Bremove_pterry:
    BSTORE r1,JO_GameObjectState
    lds r18,ram+JO_PterryAliveCount
    tst r18
    breq 3f
    dec r18
    sts ram+JO_PterryAliveCount,r18
3:  pop r29
    pop r28
    call UpdatePterryRespawnTimer
    lds r18,ram+JO_PterryCountdownLo
    lds r19,ram+JO_PterryCountdownHi
    lsr r19
    ror r18
    sts ram+JO_PterryCountdownLo,r18
    sts ram+JO_PterryCountdownHi,r19
    ret
.size UpdateAirborneObjectPhysics,.-UpdateAirborneObjectPhysics
