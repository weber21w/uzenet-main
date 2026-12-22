/* Native sprite visitor: preview r25:r24, semantic sprite r23:r22.
 * Construct bird+feet+rider candidates, then tail-call atomic admission.
 * Thirteen saved registers and a nine-byte rider on the ordinary stack.
 * No persistent SRAM; canonical state is read-only throughout preparation.
 */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro PSLOAD reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r14
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.JoustPutSprite,"ax",@progbits
.global JoustPutSprite
.type JoustPutSprite,@function
JoustPutSprite:
    movw r30,r22
    ld r18,Z
    ldd r19,Z+1
    tst r18
    brne .Lput_no_preview
    movw r26,r24
    or r24,r25
    breq .Lput_no_preview
    ld r20,X
    cp r20,r19
    brne .Lput_no_preview
    movw r24,r26
    rjmp .Lput_pause
.Lput_no_preview:
    clr r24
    clr r25
.Lput_pause:
    lds r20,joust_frontend_mode
    cpi r20,3
    brne 1f
    cpi r18,2
    brlo .Lput_return
    cpi r18,3
    breq .Lput_return
1:  cpi r18,1
    brne .Lput_enter
    cpi r19,10
    brsh .Lput_enter
.Lput_return:
    ret
.Lput_enter:
    push r7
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
    movw r10,r24
    movw r12,r22
    mov r14,r19
    lds r8,planned_work
    lds r9,planned_work+1
    .rept 9
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
    movw r24,r12
    lds r22,joust_native_cell_count
    movw r20,r10
    call JoustAppendCells
    mov r16,r24
    movw r30,r12
    ld r18,Z
    tst r18
    breq 2f
    rjmp .Lput_finish
2:  cpi r16,255
    brne 3f
    rjmp .Lput_finish
3:  PSLOAD r18,JO_GameObjectAlive
    tst r18
    brne 4f
    rjmp .Lput_finish
4:  mov r18,r10
    or r18,r11
    breq .Lput_canonical
    movw r30,r10
    ldd r15,Z+3
    ldd r17,Z+1
    ldd r7,Z+2
    rjmp .Lput_position
.Lput_canonical:
    PSLOAD r18,JO_GameObjectDirection
    mov r15,r18
    PSLOAD r17,JO_GameObjectXCoordHi
    PSLOAD r18,JO_GameObjectYCoordHi
    mov r7,r18
.Lput_position:
    add r17,r15
    PSLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Invincible
    breq .Lput_feet
    rjmp .Lput_rider
.Lput_feet:
    ldi r18,9
    std Y+1,r18
    std Y+2,r14
    ldi r18,145
    std Y+3,r18
    mov r18,r14
    cpi r18,2
    brlo 5f
    ldi r18,2
5:  subi r18,-192
    std Y+4,r18
    PSLOAD r18,JO_GameObjectDirection
    ldi r19,0
    cpi r18,1
    brne 6f
    inc r19
6:  movw r30,r12
    ldd r18,Z+4
    add r18,r19
    std Y+5,r18
    mov r18,r7
    subi r18,5
    brsh 7f
    clr r18
7:  std Y+6,r18
    ldi r18,8
    std Y+7,r18
    std Y+8,r18
    ldd r18,Z+8
    std Y+9,r18
    movw r24,r28
    adiw r24,1
    mov r22,r16
    clr r20
    clr r21
    call JoustAppendCells
    mov r16,r24
    cpi r16,255
    brne .Lput_rider
    rjmp .Lput_finish
.Lput_rider:
    ldi r18,1
    std Y+1,r18
    std Y+2,r14
    ldi r18,18
    tst r14
    breq 8f
    ldi r18,19
    ldi r19,1
    cp r14,r19
    breq 8f
    ldi r18,35
8:  std Y+3,r18
    PSLOAD r18,JO_ObjectBirdLevelAndType
    andi r18,7
    ori r18,64
    std Y+4,r18
    mov r18,r17
    subi r18,32
    std Y+5,r18
    mov r18,r7
    subi r18,15
    brsh 9f
    clr r18
9:  std Y+6,r18
    ldi r18,8
    std Y+7,r18
    std Y+8,r18
    movw r30,r12
    ldd r20,Z+8
    mov r18,r10
    or r18,r11
    breq .Lput_palette
    andi r20,254
    ldi r18,255
    cp r15,r18
    brne .Lput_palette
    ori r20,1
.Lput_palette:
    PSLOAD r18,JO_RiderObjectPaletteAndWidth
    PSLOAD r19,JO_BirdObjectPaletteAndWidth
    cp r18,r19
    breq 10f
    andi r20,63
10: std Y+9,r20
    movw r24,r28
    adiw r24,1
    mov r22,r16
    clr r20
    clr r21
    call JoustAppendCells
    mov r16,r24
.Lput_finish:
    movw r30,r12
    ld r24,Z
    mov r22,r14
    mov r20,r16
    movw r18,r8
    .rept 9
    pop r0
    .endr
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
    pop r7
    jmp JoustAdmitSprite
.size JoustPutSprite,.-JoustPutSprite
