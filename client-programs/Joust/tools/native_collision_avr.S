/* Shared object detector: all 25 slots. Wrapped signed-byte distances and
 * scratch write order match C. Leaf: only call-clobbered registers.
 * Bird dispatch: slots 0..9, descending candidates, first eligible hit only.
 * Joust outcomes and horizontal bounce live in native_joust_avr.S. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro CTABLE reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.macro COBJECT reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro CDELTA coordinate,offsets
    CTABLE r18,\offsets,r22
    COBJECT r20,\coordinate,r22
    add r18,r20
    CTABLE r19,\offsets,r24
    COBJECT r20,\coordinate,r24
    add r19,r20
    sub r18,r19
    sbrc r18,7
    neg r18
.endm
.section .text.GameObjCollisionDetection,"ax",@progbits
.global GameObjCollisionDetection
.type GameObjCollisionDetection,@function
GameObjCollisionDetection:
    CDELTA JO_GameObjectXCoordHi,ObjectOffsetXLUT
    sts ram+JO_Temp66,r18
    CTABLE r19,ObjectCollisionWidthLUT,r22
    cp r18,r19
    brsh .Cmiss
    CDELTA JO_GameObjectYCoordHi,ObjectOffsetYLUT
    sts ram+JO_TempCollisionOverlap,r18
    ldi r19,JO_PLAYER1_COLLISION_HEIGHT_SPECIAL
    cpi r22,JO_PLAYER1_OBJECT_INDEX
    breq .Cheight
    CTABLE r19,ObjectCollisionHeightLUT,r22
.Cheight:
    cp r18,r19
    brsh .Cmiss
    ldi r24,1
    ret
.Cmiss:
    clr r24
    ret
.size GameObjCollisionDetection,.-GameObjCollisionDetection

.section .text.ProcessBirdToBirdCollisionLoop,"ax",@progbits
.global ProcessBirdToBirdCollisionLoop
.type ProcessBirdToBirdCollisionLoop,@function
ProcessBirdToBirdCollisionLoop:
    tst r24
    brne .Cloop_start
    ret
.Cloop_start:
    push r16
    push r17
    mov r16,r24
    mov r17,r24
.Cnext:
    dec r17
    brmi .Cdone
    COBJECT r18,JO_GameObjectState,r17
    tst r18
    breq .Cnext
    cpi r18,JO_State_Born1
    breq .Cnext
    cpi r18,JO_State_Invincible
    breq .Cnext
    cpi r18,JO_State_Born2
    breq .Cnext
    COBJECT r18,JO_GameObjectAlive,r17
    tst r18
    breq .Cnext
    mov r24,r16
    mov r22,r17
    call GameObjCollisionDetection
    tst r24
    breq .Cnext
    mov r24,r16
    mov r22,r17
    cpi r16,2
    brlo .Cplayer
    cpi r17,2
    brlo .Cplayer
    pop r17
    pop r16
    jmp BirdsAtSameHeight
.Cplayer:
    pop r17
    pop r16
    jmp HandlePlayerAndBirdCollision
.Cdone:
    pop r17
    pop r16
    ret
.size ProcessBirdToBirdCollisionLoop,.-ProcessBirdToBirdCollisionLoop

/* Vertical response keeps the original carry chain in the unusual order
 * x-low, y-low, x-high, y-high; replacing this with two negates is incorrect.
 * X = ram+x, r20:r21 = ram+y. No saved registers or external calls. */
.macro VLOAD base,offset
    JP_OFFSET \offset
    movw r30,\base
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    ld r18,Z
.endm
.macro VNEG base,offset
    JP_OFFSET \offset
    VLOAD \base,\offset
    com r18
    lsr r23
    adc r18,r19
    clr r23
    adc r23,r1
    st Z,r18
.endm
.macro VHALVE base
    VLOAD \base,JO_GameObjectYVelocityHi
    asr r18
    clr r23
    adc r23,r1
    st Z,r18
    VLOAD \base,JO_GameObjectYVelocityLo
    lsr r23
    ror r18
    st Z,r18
.endm
.section .text.VerticalBirdBounce,"ax",@progbits
.global VerticalBirdBounce
.type VerticalBirdBounce,@function
VerticalBirdBounce:
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    movw r20,r26
    add r26,r24
    adc r27,r1
    add r20,r22
    adc r21,r1
    ldi r23,1
    ldi r19,1
    VNEG r26,JO_GameObjectYVelocityLo
    VNEG r20,JO_GameObjectYVelocityLo
    VNEG r26,JO_GameObjectYVelocityHi
    VNEG r20,JO_GameObjectYVelocityHi
    VHALVE r26
    VHALVE r20
    VLOAD r26,JO_GameObjectYCoordHi
    mov r19,r18
    VLOAD r20,JO_GameObjectYCoordHi
    cp r19,r18
    brlo .Vupper_x
    movw r26,r20
.Vupper_x:
    VLOAD r26,JO_GameObjectYVelocityHi
    sbrs r18,7
    rjmp .Vclamp
    cpi r18,255
    brne .Vdone
.Vclamp:
    ldi r18,255
    st Z,r18
.Vdone:
    ret
.size VerticalBirdBounce,.-VerticalBirdBounce
