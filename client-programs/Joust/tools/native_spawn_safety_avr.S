/* Spawn search preserves descending object priority and byte-wrapped distance.
 * Only the four original counters and Temp60 are written; no private SRAM. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro SSLOAD reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.GetSpawnSearchStartPlatform,"ax",@progbits
.global GetSpawnSearchStartPlatform
.type GetSpawnSearchStartPlatform,@function
GetSpawnSearchStartPlatform:
    cpi r24,2
    ldi r24,0
    brlo 1f
    ldi r24,3
1:  ret
.size GetSpawnSearchStartPlatform,.-GetSpawnSearchStartPlatform

.section .text.GetNextSpawnSearchPlatform,"ax",@progbits
.global GetNextSpawnSearchPlatform
.type GetNextSpawnSearchPlatform,@function
GetNextSpawnSearchPlatform:
    cpi r24,2
    brsh 2f
    inc r22
    cpi r22,4
    brlo 1f
    ldi r22,255
1:  mov r24,r22
    ret
2:  subi r22,1
    mov r24,r22
    ret
.size GetNextSpawnSearchPlatform,.-GetNextSpawnSearchPlatform

.section .text.SpawnObjectStateIsIgnored,"ax",@progbits
.global SpawnObjectStateIsIgnored
.type SpawnObjectStateIsIgnored,@function
SpawnObjectStateIsIgnored:
    tst r24
    breq 1f
    cpi r24,3
    breq 1f
    cpi r24,5
    breq 1f
    cpi r24,7
    breq 1f
    clr r24
    ret
1:  ldi r24,1
    ret
.size SpawnObjectStateIsIgnored,.-SpawnObjectStateIsIgnored

.section .text.IsSpawnPlatformAvailable,"ax",@progbits
.global IsSpawnPlatformAvailable
.type IsSpawnPlatformAvailable,@function
IsSpawnPlatformAvailable:
    cpi r24,4
    brsh 1f
    SSLOAD r24,JO_SpawnPlatformDissolved0,r24
    tst r24
    breq 1f
    ldi r24,1
    ret
1:  clr r24
    ret
.size IsSpawnPlatformAvailable,.-IsSpawnPlatformAvailable

.section .text.ObjectBlocksSpawnPlatform,"ax",@progbits
.global ObjectBlocksSpawnPlatform
.type ObjectBlocksSpawnPlatform,@function
ObjectBlocksSpawnPlatform:
    cpi r24,10
    brsh .SSno
    cpi r22,4
    brsh .SSno
    SSLOAD r18,JO_GameObjectState,r24
    tst r18
    breq .SSno
    cpi r18,3
    breq .SSno
    cpi r18,5
    breq .SSno
    cpi r18,7
    breq .SSno
    cpi r18,6
    brne 1f
    SSLOAD r19,JO_GameObjectSpawnPlatformIndex,r24
    cp r19,r22
    breq .SSyes
1:  SSLOAD r18,JO_GameObjectYCoordHi,r24
    ldi r30,lo8(PlayerRespawnY)
    ldi r31,hi8(PlayerRespawnY)
    add r30,r22
    adc r31,r1
    lpm r19,Z
    sub r18,r19
    sbrc r18,7
    neg r18
    cpi r18,30
    brsh .SSno
    SSLOAD r18,JO_GameObjectXCoordHi,r24
    ldi r30,lo8(PlayerRespawnX)
    ldi r31,hi8(PlayerRespawnX)
    add r30,r22
    adc r31,r1
    lpm r19,Z
    sub r18,r19
    sbrc r18,7
    neg r18
    cpi r18,40
    brsh .SSno
.SSyes:
    ldi r24,1
    ret
.SSno:
    clr r24
    ret
.size ObjectBlocksSpawnPlatform,.-ObjectBlocksSpawnPlatform

.section .text.SpawnPointSafetyCheck,"ax",@progbits
.global SpawnPointSafetyCheck
.type SpawnPointSafetyCheck,@function
SpawnPointSafetyCheck:
    push r16
    push r17
    push r28
    mov r16,r24
    call GetSpawnSearchStartPlatform
    mov r17,r24
.SSplatform:
    SSLOAD r18,JO_SpawnPlatformDissolved0,r17
    tst r18
    breq .SSunsafe
    SSLOAD r18,JO_TempSpawnUnsafeCounter,r17
    st Z,r1
    ldi r28,9
.SSobject:
    mov r24,r28
    mov r22,r17
    call ObjectBlocksSpawnPlatform
    tst r24
    breq .SSnextobject
    SSLOAD r18,JO_GameObjectState,r28
    cpi r18,6
    brne .SSnextplatform
    SSLOAD r18,JO_GameObjectSpawnPlatformIndex,r28
    cp r18,r17
    brne .SSnextplatform
.SSunsafe:
    SSLOAD r18,JO_TempSpawnUnsafeCounter,r17
    inc r18
    st Z,r18
.SSnextplatform:
    mov r24,r16
    mov r22,r17
    call GetNextSpawnSearchPlatform
    mov r17,r24
    cpi r24,255
    brne .SSplatform
    rjmp .SSdone
.SSnextobject:
    subi r28,1
    brcc .SSobject
    mov r24,r17
.SSdone:
    sts ram+JO_Temp60,r24
    pop r28
    pop r17
    pop r16
    ret
.size SpawnPointSafetyCheck,.-SpawnPointSafetyCheck
