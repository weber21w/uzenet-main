/* Pterry and egg/rider traversal. Public ABI: frame r25:r24.
 * Shared core saves eight registers and reuses a nine-byte descriptor.
 * r11:r10 frame, r14 iteration, r15 object, r16 slot count, r17 object base.
 * Rotation sums retain their ninth bit: (rotation+iteration) is promoted in C.
 */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro AVLOAD reg,offset,adjust=0
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset+\adjust)
    ldi r31,hi8(ram+.JPoffset+\adjust)
    add r30,r15
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.JoustView_Actors,"ax",@progbits
.global JoustView_Pterries
.type JoustView_Pterries,@function
JoustView_Pterries:
    ldi r18,3
    ldi r19,10
    rjmp .Lactors_begin
.size JoustView_Pterries,.-JoustView_Pterries
.global JoustView_EggRiders
.type JoustView_EggRiders,@function
JoustView_EggRiders:
    ldi r18,12
    ldi r19,13
.size JoustView_EggRiders,.-JoustView_EggRiders
.Lactors_begin:
    push r10
    push r11
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r10,r24
    mov r16,r18
    mov r17,r19
    clr r14
    .rept 9
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
.Lactors_loop:
    cp r14,r16
    brlo 1f
    rjmp .Lactors_done
1:  mov r24,r16
    dec r24
    sub r24,r14
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    or r18,r19
    breq .Lactors_selected
    mov r24,r14
    clr r25
    ldd r18,Z+10
    add r24,r18
    adc r25,r1
    ldi r18,171
    mul r24,r18
    mov r18,r1
    clr r1
    cpi r16,3
    brne .Lactors_mod12
    lsr r18
    mov r20,r18
    lsl r18
    add r18,r20
    sub r24,r18
    add r24,r25
    cpi r24,3
    brlo .Lactors_selected
    subi r24,3
    rjmp .Lactors_selected
.Lactors_mod12:
    lsr r18
    lsr r18
    lsr r18
    mov r20,r18
    lsl r18
    add r18,r20
    lsl r18
    lsl r18
    sub r24,r18
    lsl r25
    lsl r25
    add r24,r25
    cpi r24,12
    brlo .Lactors_selected
    subi r24,12
.Lactors_selected:
    add r24,r17
    mov r15,r24
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    mov r24,r18
    or r24,r19
    breq .Lactors_dispatch
    ldd r24,Z+4
    ldd r25,Z+5
    movw r30,r18
    icall
    tst r24
    brne .Lactors_dispatch
    rjmp .Lactors_done
.Lactors_dispatch:
    std Y+2,r15
    std Y+9,r1
    cpi r16,3
    breq 8f
    rjmp .Lactors_egg
8:
    AVLOAD r24,JO_GameObjectState
    tst r24
    brne 2f
    rjmp .Lactors_next
2:  ldi r24,3
    std Y+1,r24
    ldi r24,0x40
    std Y+3,r24
    AVLOAD r24,JO_GameObjectAnimationFrame
    /* Byte n%6: floor(n*171/1024) is the exact quotient. */
    ldi r18,171
    mul r24,r18
    mov r18,r1
    clr r1
    lsr r18
    lsr r18
    mov r20,r18
    lsl r18
    add r18,r20
    lsl r18
    sub r24,r18
    mov r19,r24
    AVLOAD r18,JO_GameObjectDirection
    cpi r18,255
    brne 3f
    subi r19,-6
3:  subi r19,-0x60
    std Y+4,r19
    AVLOAD r24,JO_GameObjectXCoordHi
    subi r24,32
    std Y+5,r24
    AVLOAD r24,JO_GameObjectYCoordHi
    subi r24,16
    brsh 4f
    clr r24
4:  std Y+6,r24
    ldi r24,16
    std Y+7,r24
    std Y+8,r24
    rjmp .Lactors_emit_next
.Lactors_egg:
    AVLOAD r24,JO_EggStateBase,-13
    tst r24
    brne 5f
    rjmp .Lactors_next
5:  cpi r24,JO_EggState_RiderOnShell
    breq .Lactors_shell
    cpi r24,JO_EggState_StandingRider
    breq .Lactors_rider
    ldi r19,0x30
    ldi r20,0x50
    cpi r24,JO_EggState_Hatching
    brne 6f
    inc r19
    subi r20,-2
6:  ldi r24,2
    std Y+1,r24
    std Y+3,r19
    AVLOAD r24,JO_ObjectWiggleAnimation
    andi r24,1
    add r24,r20
    std Y+4,r24
    AVLOAD r24,JO_EggX,-13
    subi r24,32
    std Y+5,r24
    AVLOAD r24,JO_EggY,-13
    subi r24,15
    brsh 7f
    clr r24
7:  std Y+6,r24
    rjmp .Lactors_small_emit
.Lactors_shell:
    ldi r24,2
    std Y+1,r24
    ldi r24,0x93
    std Y+3,r24
    ldi r24,0xd0
    std Y+4,r24
    AVLOAD r24,JO_EggX,-13
    subi r24,33
    std Y+5,r24
    AVLOAD r24,JO_EggY,-13
    subi r24,12
    andi r24,248
    std Y+6,r24
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lactors_rider:
    ldi r24,1
    std Y+1,r24
    ldi r24,0x32
    std Y+3,r24
    AVLOAD r24,JO_EggLevelAndType,-13
    andi r24,7
    subi r24,-0x48
    std Y+4,r24
    AVLOAD r24,JO_EggX,-13
    subi r24,32
    std Y+5,r24
    AVLOAD r24,JO_EggY,-13
    subi r24,12
    andi r24,248
    std Y+6,r24
.Lactors_small_emit:
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
.Lactors_emit_next:
    call JoustView_EmitDescriptor
.Lactors_next:
    inc r14
    rjmp .Lactors_loop
.Lactors_done:
    .rept 9
    pop r0
    .endr
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r11
    pop r10
    ret
