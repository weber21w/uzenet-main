/* Native patch traversal: sink r25:r24, context r23:r22,
 * flash pointer triplet (bridge patterns, spawn positions/cells) r21:r20.
 * Twelve saved registers, no local array or persistent scratch.
 */
#include "joust_asm_offsets.h"
.macro BG_EMIT
    movw r24,r12
    movw r30,r14
    icall
.endm
.macro BG_LAVA_ROW
    ldi r20,22
    sub r20,r16
.endm
.section .text.JoustView_BackgroundPatches,"ax",@progbits
.global JoustView_BackgroundPatches
.type JoustView_BackgroundPatches,@function
JoustView_BackgroundPatches:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    movw r12,r22
    movw r30,r20
    lpm r20,Z+
    lpm r21,Z+
    lpm r10,Z+
    lpm r11,Z+
    lpm r8,Z+
    lpm r9,Z
    call JoustView_BridgePatches
    clr r16
.Lbg_pad:
    ldi r30,lo8(.Lbg_sources)
    ldi r31,hi8(.Lbg_sources)
    mov r18,r16
    lsl r18
    add r18,r16
    add r30,r18
    adc r31,r1
    lpm r28,Z+
    lpm r29,Z+
    lpm r18,Z
    tst r16
    breq .Lbg_pad_present
    lds r19,ram+JO_PlatformPresentBitmask
    and r19,r18
    breq .Lbg_pad_next
.Lbg_pad_present:
    ldd r18,Y+1
    ldi r17,6
    cpi r18,0x9c
    breq .Lbg_pad_color
    cpi r18,0x7c
    brne .Lbg_pad_next
    clr r17
    ld r18,Y
    cpi r18,0xb6
    breq .Lbg_pad_color
    ldi r17,3
.Lbg_pad_color:
    ldi r18,9
    mul r16,r18
    movw r28,r8
    add r28,r0
    adc r29,r1
    clr r1
    add r28,r17
    adc r29,r1
    clr r17
.Lbg_pad_cell:
    movw r30,r28
    lpm r18,Z
    adiw r28,1
    movw r30,r10
    mov r19,r16
    lsl r19
    add r30,r19
    adc r31,r1
    lpm r22,Z+
    lpm r20,Z
    add r22,r17
    BG_EMIT
    inc r17
    cpi r17,3
    brne .Lbg_pad_cell
.Lbg_pad_next:
    inc r16
    cpi r16,4
    breq .Lbg_lava_begin
    rjmp .Lbg_pad
.Lbg_lava_begin:
    clr r16
.Lbg_lava:
    ldi r30,lo8(.Lbg_lava_sources)
    ldi r31,hi8(.Lbg_lava_sources)
    mov r18,r16
    lsl r18
    add r30,r18
    adc r31,r1
    lpm r28,Z+
    lpm r29,Z
    ld r18,Y
    cpi r18,0xa8
    brlo .Lbg_lava_next
    cpi r18,0xb0
    brsh .Lbg_lava_next
    ldd r19,Y+1
    cpi r19,160
    brlo .Lbg_lava_visible
    cpi r19,248
    brlo .Lbg_lava_next
.Lbg_lava_visible:
    ldi r17,0xaf+9
    sub r17,r18
    clr r28
.Lbg_lava_cell:
    mov r22,r28
    cpi r22,3
    brlo 1f
    subi r22,-14
1:  mov r18,r17
    BG_LAVA_ROW
    BG_EMIT
    inc r28
    cpi r28,6
    brne .Lbg_lava_cell
    subi r17,-(0xe0-9)
    mov r18,r17
    ldi r22,3
    BG_LAVA_ROW
    BG_EMIT
    mov r18,r17
    ldi r22,16
    BG_LAVA_ROW
    BG_EMIT
.Lbg_lava_next:
    inc r16
    cpi r16,2
    brne .Lbg_lava
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.size JoustView_BackgroundPatches,.-JoustView_BackgroundPatches
.section .progmem.joust_background_sources,"a",@progbits
.Lbg_sources:
    .word ram+JO_SpawnPatch0
    .byte 0
    .word ram+JO_SpawnPatch1
    .byte 0x10
    .word ram+JO_SpawnPatch2
    .byte 8
    .word ram+JO_SpawnPatch3
    .byte 4
.Lbg_lava_sources:
    .word ram+JO_LeftLavaLevelWave2,ram+JO_LeftLavaLevelWave3
