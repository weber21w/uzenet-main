/* Player slots 0/1, eggs 13..24, pterries 10..12. Preserve probe order,
 * temporary coordinate changes and callback order. No persistent scratch. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro NLOAD reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro NSTORE reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_STORE \reg,\offset
.endm
.macro NTABLE reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.macro NPROBE
    mov r24,r16
    mov r22,r17
    call GameObjCollisionDetection
.endm
.macro NHIT
    tst r24
    breq 99f
    rjmp .Npicked
99:
.endm
.macro NRESTORE
    pop r15
    pop r14
    pop r17
    pop r16
.endm
.section .text.CheckPlayerEggCollision,"ax",@progbits
.global CheckPlayerEggCollision
.type CheckPlayerEggCollision,@function
CheckPlayerEggCollision:
    push r16
    push r17
    push r14
    push r15
    mov r16,r24
    ldi r17,12
.Nadvance:
    inc r17
    cpi r17,25
    brlo .Nnext
    rjmp .Ndone
.Nnext:
    NLOAD r18,JO_GameObjectState,r17
    tst r18
    breq .Nadvance
    NPROBE
    NHIT
    NLOAD r18,JO_GameObjectInAir,r16
    tst r18
    brne .Nair
    NLOAD r14,JO_GameObjectYCoordHi,r17
    mov r18,r14
    subi r18,5
    st Z,r18
    NPROBE
    NHIT
    NSTORE r14,JO_GameObjectYCoordHi,r17
    rjmp .Nadvance
.Nair:
    NLOAD r18,JO_GameObjectState,r17
    cpi r18,JO_EggState_StandingRider
    breq .Nrider
    rjmp .Nadvance
.Nrider:
    NLOAD r14,JO_GameObjectYCoordHi,r17
    mov r18,r14
    subi r18,3
    st Z,r18
    NPROBE
    NHIT
    NLOAD r15,JO_GameObjectXCoordHi,r17
    mov r18,r15
    subi r18,-4
    st Z,r18
    NPROBE
    NHIT
    NSTORE r14,JO_GameObjectYCoordHi,r17
    NPROBE
    NHIT
    NSTORE r15,JO_GameObjectXCoordHi,r17
    rjmp .Nadvance
.Npicked:
    ldi r24,JO_SFX_PickupEgg
    call ScheduleSFX
    NLOAD r18,JO_GameObjectState,r17
    cpi r18,JO_EggState_RiderOnShell
    breq .Nenemies
    cpi r18,JO_EggState_Hatching
    brne .Nhunter
.Nenemies:
    lds r19,ram+JO_EnemyBirdCount
    dec r19
    sts ram+JO_EnemyBirdCount,r19
.Nhunter:
    cpi r18,JO_EggState_StandingRider
    brne .Nremove
    NLOAD r20,JO_GameObjectHunterIndex,r17
    ldi r18,JO_State_Hit
    NSTORE r18,JO_GameObjectState,r20
    ldi r18,1
    NSTORE r18,JO_GameObjectTimerResetValue,r20
.Nremove:
    NSTORE r1,JO_GameObjectState,r17
    lds r18,ram+JO_EggsPresentCount
    dec r18
    sts ram+JO_EggsPresentCount,r18
    brne .Nbonus
    lds r18,ram+JO_EnemyBirdCount
    tst r18
    brne .Nbonus
    call SetupNextLevel
.Nbonus:
    NLOAD r18,JO_GameObjectDirection,r17
    tst r18
    breq .Nbase_score
    NLOAD r18,JO_GameObjectYCoordHi,r17
    subi r18,8
    sts ram+JO_Temp5E,r18
    NLOAD r18,JO_GameObjectXCoordHi,r17
    sts ram+JO_Temp5F,r18
    ldi r18,4
    sts ram+JO_Temp60,r18
    call CreateScorePopupAtObjectLocation
    sts ram+JO_Temp61,r1
    ldi r18,0x50
    sts ram+JO_Temp62,r18
    mov r24,r16
    call UpdatePlayerScoreAndBonus
.Nbase_score:
    NLOAD r14,JO_P0EggPointLevel,r16
    NLOAD r18,JO_GameObjectYCoordHi,r17
    sts ram+JO_Temp5E,r18
    NLOAD r18,JO_GameObjectXCoordHi,r17
    sts ram+JO_Temp5F,r18
    sts ram+JO_Temp60,r14
    call CreateScorePopupAtObjectLocation
    mov r20,r14
    cpi r20,4
    brlo 1f
    ldi r20,3
1:  NTABLE r18,NextEggPointLevelLUT,r20
    NSTORE r18,JO_P0EggPointLevel,r16
    NTABLE r18,EggPointLevelScoreHiLUT,r20
    sts ram+JO_Temp61,r18
    NTABLE r18,EggPointLevelScoreLoLUT,r20
    sts ram+JO_Temp62,r18
    mov r24,r16
    NRESTORE
    jmp UpdatePlayerScoreAndBonus
.Ndone:
    NRESTORE
    ret
.size CheckPlayerEggCollision,.-CheckPlayerEggCollision

.section .text.HandlePlayerVsPterry,"ax",@progbits
.global HandlePlayerVsPterry
.type HandlePlayerVsPterry,@function
HandlePlayerVsPterry:
    push r16
    push r17
    mov r16,r24
    ldi r17,12
.Npterry:
    NLOAD r18,JO_GameObjectState,r17
    tst r18
    brne 1f
    rjmp .Npterry_next
1:
    cpi r18,JO_PterryState_DefeatedVisual
    brne 1f
    rjmp .Npterry_next
1:
    NPROBE
    tst r24
    brne 1f
    rjmp .Npterry_next
1:
    NLOAD r18,JO_GameObjectYCoordHi,r16
    NLOAD r19,JO_GameObjectYCoordHi,r17
    subi r19,2
    sub r18,r19
    cpi r18,3
    brlo 1f
    rjmp .Nlose
1:
    NLOAD r18,JO_GameObjectDirection,r16
    NLOAD r19,JO_GameObjectDirection,r17
    cp r18,r19
    breq .Nlose
    neg r18
    NSTORE r18,JO_GameObjectDirection,r16
    NSTORE r1,JO_GameObjectXVelocity,r16
    NSTORE r1,JO_GameObjectXVelocity,r17
    ldi r24,JO_SFX_PterryDefeated
    call ScheduleSFX
    ldi r18,JO_PterryState_DefeatedVisual
    NSTORE r18,JO_GameObjectState,r17
    ldi r18,2
    NSTORE r18,JO_GameObjectYCoordLo,r17
    ldi r18,10
    NSTORE r18,JO_GameObjectXCoordLo,r17
    ldi r18,3
    NSTORE r18,JO_GameObjectAnimationFrame,r17
    ldi r18,1
    sts ram+JO_Temp61,r18
    sts ram+JO_Temp62,r1
    mov r24,r16
    pop r17
    pop r16
    jmp UpdatePlayerScoreAndBonus
.Nlose:
    mov r24,r16
    pop r17
    pop r16
    jmp StartPlayerDeath
.Npterry_next:
    dec r17
    cpi r17,10
    brlo .Npterry_done
    rjmp .Npterry
.Npterry_done:
    pop r17
    pop r16
    ret
.size HandlePlayerVsPterry,.-HandlePlayerVsPterry
