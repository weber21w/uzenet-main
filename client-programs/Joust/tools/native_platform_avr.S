/* Shared platform/lava collision core, retaining every original scratch write.
 * Leaf AVR ABI: only call-clobbered registers, no stack or persistent scratch.
 * r18/r19 = object X/Y, r20/r21 = probe X/Y, r22 = mask, r23 = platform.
 * r25 = overlap, r26 = local threshold. All arithmetic wraps at eight bits. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro PTABLE reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r23
    adc r31,r1
    lpm \reg,Z
.endm
/* Branch past a long jump when the opposite condition holds. */
.macro PUNLESS opposite,target
    \opposite 99f
    rjmp \target
99:
.endm
.section .text.CheckPlatformCollisionWithPoint,"ax",@progbits
.global CheckPlatformCollisionWithPoint
.type CheckPlatformCollisionWithPoint,@function
CheckPlatformCollisionWithPoint:
    ldi r30,lo8(ram+JO_GameObjectXCoordHi)
    ldi r31,hi8(ram+JO_GameObjectXCoordHi)
    add r30,r24
    adc r31,r1
    ld r18,Z
    adiw r30,JO_GameObjectYCoordHi-JO_GameObjectXCoordHi
    ld r19,Z
    sts ram+JO_Temp5E,r18
    sts ram+JO_Temp5F,r19
    mov r23,r22
    PTABLE r20,PlatformCollisionCheckPointXLUT
    add r20,r18
    PTABLE r21,PlatformCollisionCheckPointYLUT
    add r21,r19
    sts ram+JO_Temp62,r20
    sts ram+JO_Temp61,r21
    lds r22,ram+JO_PlatformPresentBitmask
    ldi r23,6
.Lplatform_loop:
    lsr r22
    PUNLESS brcs,.Lnext_platform
    PTABLE r24,PlatformYTop
    cp r21,r24
    PUNLESS brsh,.Lno_hit
    PTABLE r24,PlatformYBottom
    cp r19,r24
    PUNLESS brlo,.Lnext_platform
    PTABLE r24,PlatformXLeftEdge
    cp r24,r20
    PUNLESS brlo,.Lnext_platform
    PTABLE r24,PlatformXRightEdge
    cp r18,r24
    PUNLESS brlo,.Lnext_platform
    mov r26,r21
    subi r26,-4
    lsr r26
    lsr r26
    lsr r26
    PTABLE r24,PlatformXLeftBounce
    mov r27,r20
    sub r27,r24
    ldi r25,100
    sbrc r27,7
    rjmp .Lright_overlap
    cp r27,r26
    PUNLESS brsh,.Lnext_platform
    sub r27,r26
    inc r27
    mov r25,r27
    sts ram+JO_TempCollisionOverlap,r25
    ldi r24,1
    sts ram+JO_Temp64,r24
    mov r24,r18
    sub r24,r25
    sts ram+JO_Temp65,r24
    sts ram+JO_Temp66,r19
.Lright_overlap:
    PTABLE r24,PlatformXRightBounce
    sub r24,r18
    sbrc r24,7
    rjmp .Lstore_overlap
    cp r24,r26
    PUNLESS brsh,.Lnext_platform
    sub r24,r26
    inc r24
    cp r24,r25
    brsh .Lstore_overlap
    mov r25,r24
    mov r24,r18
    add r24,r25
    sts ram+JO_Temp65,r24
    sts ram+JO_Temp66,r19
    ldi r24,8
    sts ram+JO_Temp64,r24
.Lstore_overlap:
    sts ram+JO_TempCollisionOverlap,r25
    PTABLE r24,PlatformYBottomForBounceCheckLUT
    mov r27,r19
    sub r27,r24
    sbrc r27,7
    rjmp .Lupper_slope
    mov r24,r20
    subi r24,-2
    lsr r24
    lsr r24
    cp r24,r27
    PUNLESS brsh,.Lnext_platform
    sub r24,r27
    inc r24
    cp r24,r25
    brsh .Lupper_slope
    mov r25,r24
    sts ram+JO_TempCollisionOverlap,r25
    add r24,r19
    sts ram+JO_Temp66,r24
    sts ram+JO_Temp65,r18
    ldi r24,2
    sts ram+JO_Temp64,r24
.Lupper_slope:
    mov r26,r18
    subi r26,-2
    lsr r26
    lsr r26
    PTABLE r24,PlatformYTopForBounceCheckLUT
    sub r24,r19
    sbrc r24,7
    rjmp .Llanding_overlap
    cp r24,r26
    PUNLESS brsh,.Lnext_platform
    sub r24,r26
    inc r24
    cp r24,r25
    brsh .Llanding_overlap
    mov r25,r24
    sts ram+JO_TempCollisionOverlap,r25
    add r24,r19
    sts ram+JO_Temp66,r24
    sts ram+JO_Temp65,r18
    ldi r24,4
    sts ram+JO_Temp64,r24
.Llanding_overlap:
    PTABLE r24,PlatformYTop
    mov r27,r21
    sub r27,r24
    subi r27,-2
    cp r25,r27
    brlo .Lreturn_hit
    mov r26,r20
    subi r26,3
    PTABLE r24,PlatformXLeftEdge
    cp r26,r24
    PUNLESS brsh,.Lnext_platform
    PTABLE r24,PlatformXRightEdge
    subi r24,3
    cp r24,r18
    PUNLESS brsh,.Lnext_platform
    ldi r24,255
    sts ram+JO_Temp64,r24
    sts ram+JO_Temp65,r18
    mov r24,r19
    sub r24,r27
    inc r24
    sts ram+JO_Temp66,r24
.Lreturn_hit:
    lds r24,ram+JO_Temp64
    ret
.Lnext_platform:
    dec r23
    PUNLESS brmi,.Lplatform_loop
    mov r26,r21
    subi r26,0xaf
    sbrc r26,7
    rjmp .Lno_hit
    lds r22,ram+JO_BridgeBurningWidth
    mov r25,r20
    sub r25,r22
    inc r25
    sts ram+JO_TempCollisionOverlap,r25
    ldi r24,1
    sts ram+JO_Temp64,r24
    mov r24,r18
    sub r24,r25
    sts ram+JO_Temp65,r24
    sts ram+JO_Temp66,r19
    ldi r24,0xe0
    sub r24,r22
    sub r24,r18
    cp r24,r25
    brsh .Lbridge_landing
    inc r24
    mov r25,r24
    sts ram+JO_TempCollisionOverlap,r25
    add r24,r18
    sts ram+JO_Temp65,r24
    sts ram+JO_Temp66,r19
    ldi r24,8
    sts ram+JO_Temp64,r24
.Lbridge_landing:
    cp r26,r25
    brsh .Lreturn_hit
    mov r24,r20
    subi r24,3
    cp r24,r22
    brlo .Lno_hit
    ldi r24,0xdd
    sub r24,r22
    cp r24,r18
    brlo .Lno_hit
    ldi r24,255
    sts ram+JO_Temp64,r24
    sts ram+JO_Temp65,r18
    mov r24,r19
    sub r24,r26
    sts ram+JO_Temp66,r24
    rjmp .Lreturn_hit
.Lno_hit:
    sts ram+JO_Temp64,r1
    clr r24
    ret
.size CheckPlatformCollisionWithPoint,.-CheckPlatformCollisionWithPoint

/* ABI leaf adapters: keep the slot in r24 and tail-call the common core. */
.macro POBJECT reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r24
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro PBIRD_POINT
    ldi r22,0
    POBJECT r18,JO_GameObjectSkidDirection
    cpse r18,r1
    ldi r22,10
.endm
.section .text.SelectEggCollisionPointAndCheck,"ax",@progbits
.global SelectEggCollisionPointAndCheck
SelectEggCollisionPointAndCheck:
    ldi r22,4
    jmp CheckPlatformCollisionWithPoint
.section .text.SelectCollisionPointsAndCheckPlatform,"ax",@progbits
.global SelectCollisionPointsAndCheckPlatform
SelectCollisionPointsAndCheckPlatform:
    PBIRD_POINT
    jmp CheckPlatformCollisionWithPoint
.section .text.CheckForShallowPlatformCollision,"ax",@progbits
.global CheckForShallowPlatformCollision
CheckForShallowPlatformCollision:
    ldi r22,2
    cpi r24,1
    brne 1f
    ldi r22,8
1:  ldi r20,0xab
    ldi r21,5
    ldi r23,4
    rjmp .Lshallow_probe
.section .text.CheckPterryPlatformCollision,"ax",@progbits
.global CheckPterryPlatformCollision
CheckPterryPlatformCollision:
    ldi r22,6
    ldi r20,0xaa
    ldi r21,3
    ldi r23,5
.Lshallow_probe:
    POBJECT r18,JO_GameObjectXCoordHi
    sub r18,r20
    cp r18,r21
    brsh .Lshallow_fallback
    adiw r30,JO_GameObjectYCoordHi-JO_GameObjectXCoordHi
    ld r19,Z
    subi r19,0x62
    cp r19,r23
    brsh .Lshallow_fallback
    subi r30,lo8(-(JO_GameObjectXVelocity-JO_GameObjectYCoordHi))
    sbci r31,hi8(-(JO_GameObjectXVelocity-JO_GameObjectYCoordHi))
    ld r25,Z
    sbrs r25,7
    rjmp .Lshallow_fallback
    ldi r18,0xaa
    sts ram+JO_Temp65,r18
    ldi r18,0x73
    sts ram+JO_Temp66,r18
    ldi r24,2
    ret
.Lshallow_fallback:
    jmp CheckPlatformCollisionWithPoint

.section .text.PerformPlatformEdgeCheck,"ax",@progbits
.global PerformPlatformEdgeCheck
.type PerformPlatformEdgeCheck,@function
/* Internal native contract: preserve the slot in r24 as well as the AVR ABI.
 * RunEggObjectProcessing uses it after this leaf's slipping check. */
PerformPlatformEdgeCheck:
    POBJECT r18,JO_GameObjectXCoordHi
    adiw r30,JO_GameObjectYCoordHi-JO_GameObjectXCoordHi
    ld r19,Z
    sts ram+JO_Temp5E,r18
    sts ram+JO_Temp5F,r19
    sts ram+JO_Temp60,r1
    mov r23,r22
    PTABLE r21,PlatformCollisionCheckPointYLUT
    add r21,r19
    inc r21
    sts ram+JO_Temp61,r21
    PTABLE r20,PlatformCollisionCheckPointXLUT
    add r20,r18
    sts ram+JO_Temp62,r20
    lds r22,ram+JO_PlatformPresentBitmask
    ldi r23,6
.Ledge_loop:
    lsr r22
    brcc .Ledge_next
    PTABLE r27,PlatformYTop
    cp r21,r27
    breq .Ledge_x
    brlo .Ledge_done
    rjmp .Ledge_next
.Ledge_x:
    mov r25,r20
    subi r25,3
    PTABLE r27,PlatformXLeftEdge
    cp r25,r27
    brlo .Ledge_next
    PTABLE r27,PlatformXRightEdge
    subi r27,3
    cp r27,r18
    brsh .Ledge_found
.Ledge_next:
    dec r23
    brpl .Ledge_loop
    cpi r21,0xb0
    brne .Ledge_done
    lds r25,ram+JO_BridgeBurningWidth
    ldi r27,0xe0
    sub r27,r25
    cp r18,r27
    brsh .Ledge_done
    cp r25,r20
    brsh .Ledge_done
.Ledge_found:
    ldi r27,1
    sts ram+JO_Temp60,r27
.Ledge_done:
    ret
.size PerformPlatformEdgeCheck,.-PerformPlatformEdgeCheck
.section .text.CheckIfEggSlippingOffPlatform,"ax",@progbits
.global CheckIfEggSlippingOffPlatform
CheckIfEggSlippingOffPlatform:
    ldi r22,4
    jmp PerformPlatformEdgeCheck
.section .text.CheckIfBirdNearPlatformEdge,"ax",@progbits
.global CheckIfBirdNearPlatformEdge
CheckIfBirdNearPlatformEdge:
    PBIRD_POINT
    jmp PerformPlatformEdgeCheck
