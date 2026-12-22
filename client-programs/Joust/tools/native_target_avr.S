/* Nearest prey selection, preserving descending scan/ties and the original
 * signed-byte absolute distance (including wrap), scratch bytes and overflow.
 * Seekers are bird slots; targets include all 25 live object slots. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro JTLOAD reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.FindBestTargetForGameObject,"ax",@progbits
.global FindBestTargetForGameObject
.type FindBestTargetForGameObject,@function
FindBestTargetForGameObject:
    ldi r18,1
    ldi r19,2
    cpi r24,2
    brsh 1f
    ldi r18,24
    ldi r19,23
1:  ldi r20,255
    sts ram+JO_Temp61,r20
    ldi r26,lo8(ram+JO_GameObjectPreyIndex)
    ldi r27,hi8(ram+JO_GameObjectPreyIndex)
    add r26,r24
    adc r27,r1
    st X,r20
    JTLOAD r21,JO_GameObjectXCoordHi,r24
    JTLOAD r22,JO_GameObjectYCoordHi,r24
.Ltarget:
    JTLOAD r23,JO_GameObjectState,r18
    tst r23
    breq .Lnext
    cpi r23,JO_State_Normal+1
    brlo .Lvalid
    cpi r23,JO_PterryState_Normal
    brlo .Lnext
    cpi r23,JO_State_BirdSeekingRider
    brsh .Lnext
.Lvalid:
    sts ram+JO_Temp60,r1
    JTLOAD r23,JO_GameObjectXCoordHi,r18
    sub r23,r21
    sbrc r23,7
    neg r23
    lsr r23
    lsr r23
    sts ram+JO_Temp5F,r23
    mov r25,r23
    JTLOAD r23,JO_GameObjectYCoordHi,r18
    sub r23,r22
    sbrc r23,7
    neg r23
    add r23,r25
    sts ram+JO_Temp5E,r23
    cp r23,r20
    brsh .Lnext
    mov r20,r23
    sts ram+JO_Temp61,r20
    st X,r18
.Lnext:
    dec r18
    dec r19
    brne .Ltarget
.Lend:
    ret
.size FindBestTargetForGameObject,.-FindBestTargetForGameObject
