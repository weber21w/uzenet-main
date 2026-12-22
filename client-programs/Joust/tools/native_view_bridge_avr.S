/* sink r25:r24, context r23:r22, flash pattern table r21:r20.
 * Fixed eight-cell traversal, sampled once per side. No deferred work.
 */
#include "joust_asm_offsets.h"
.macro BRIDGE_CELL x,edge,advance
    mov r20,r16
    sbrc r16,7
    clr r20
.if \edge
    subi r20,-9
.else
    cpi r20,9
    brlo 1f
    ldi r20,8
1:
.endif
    movw r30,r28
    add r30,r20
    adc r31,r1
    lpm r18,Z
    ldi r22,\x
    ldi r20,20
    movw r24,r12
    movw r30,r14
    icall
.if \advance
    subi r16,\advance
.endif
.endm
.section .text.JoustView_BridgePatches,"ax",@progbits
.global JoustView_BridgePatches
.type JoustView_BridgePatches,@function
JoustView_BridgePatches:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r28
    push r29
    movw r14,r24
    movw r12,r22
    movw r28,r20
    lds r16,ram+JO_BridgeLeftGfxByte2
    subi r16,-3
    cpi r16,31
    brlo 2f
    clr r16
2:  subi r16,3
    BRIDGE_CELL 0,0,8
    BRIDGE_CELL 1,0,8
    BRIDGE_CELL 2,0,8
    BRIDGE_CELL 3,1,0
    adiw r28,14
    ldi r16,0x82
    lds r18,ram+JO_BridgeRightGfxByte2
    sub r16,r18
    cpi r16,31
    brlo 3f
    clr r16
3:  subi r16,26
    BRIDGE_CELL 16,1,-8
    BRIDGE_CELL 17,0,-8
    BRIDGE_CELL 18,0,-8
    BRIDGE_CELL 19,0,0
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size JoustView_BridgePatches,.-JoustView_BridgePatches