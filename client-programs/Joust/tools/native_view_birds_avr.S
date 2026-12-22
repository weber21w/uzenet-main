/* Native bird traversal: frame r25:r24, begin r22, end r20 (0..10).
 * Preserve exact room/order/filter/callback behavior, including the generic
 * null-room feet path. One nine-byte descriptor is reused on the stack.
 * Saved state: frame r11:r10, begin class r12, end r13, iteration r14,
 * object r15, canonical state r16, flags r17, descriptor frame Y.
 */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro BVLOAD reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r15
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.JoustView_BirdRange,"ax",@progbits
.global JoustView_BirdRange
.type JoustView_BirdRange,@function
JoustView_BirdRange:
    cp r22,r20
    brlo 1f
    ret
1:  push r10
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
    mov r13,r20
    mov r14,r22
    clr r12
    cpi r22,2
    brlo 2f
    inc r12
2:  .rept 9
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
.Lbirds_loop:
    cp r14,r13
    brlo .Lbirds_room
    rjmp .Lbirds_done
.Lbirds_room:
    tst r12
    breq .Lbirds_select
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    mov r24,r18
    or r24,r19
    breq .Lbirds_select
    ldd r24,Z+4
    ldd r25,Z+5
    movw r30,r18
    icall
    tst r24
    brne .Lbirds_select
    rjmp .Lbirds_done
.Lbirds_select:
    ldi r24,9
    sub r24,r14
    mov r15,r24
    movw r30,r10
    ldd r18,Z+11
    tst r18
    breq .Lbirds_selected
    mov r24,r14
    cpi r24,2
    brlo 3f
    ldd r19,Z+10
    subi r24,2
    add r24,r19
    andi r24,7
    subi r24,-2
3:  mov r15,r24
.Lbirds_selected:
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    or r18,r19
    breq .Lbirds_state
    mov r24,r15
    cpi r24,2
    brlo .Lbirds_state
    ldd r19,Z+11
    BVLOAD r18,JO_GameObjectAlive
    tst r18
    breq .Lbirds_riderless_filter
    cpi r19,2
    brne .Lbirds_state
    rjmp .Lbirds_next
.Lbirds_riderless_filter:
    cpi r19,2
    breq .Lbirds_state
    rjmp .Lbirds_next
.Lbirds_state:
    BVLOAD r16,JO_GameObjectState
    tst r16
    breq 4f
    cpi r16,JO_State_Born1
    breq 4f
    cpi r16,JO_State_Born2
    brne .Lbirds_flags
4:  rjmp .Lbirds_next
.Lbirds_flags:
    clr r17
    cpi r16,JO_State_Invincible
    brne .Lbirds_facing
    mov r24,r15
    cpi r24,2
    brsh .Lbirds_flash
    mov r30,r24
    clr r31
    subi r30,lo8(-(ram+JO_P5C2_Ram))
    sbci r31,hi8(-(ram+JO_P5C2_Ram))
    ld r24,Z
    cpi r24,0x0d
    breq .Lbirds_flash
    cpi r24,0x1e
    breq .Lbirds_yellow
    cpi r24,0xbc
    brne .Lbirds_facing
    ldi r17,192
    rjmp .Lbirds_facing
.Lbirds_yellow:
    ldi r17,128
    rjmp .Lbirds_facing
.Lbirds_flash:
    ldi r17,64
.Lbirds_facing:
    BVLOAD r24,JO_GameObjectDirection
    cpi r24,255
    brne .Lbirds_body
    ori r17,1
.Lbirds_body:
    std Y+1,r1
    std Y+2,r15
    std Y+9,r17
    mov r24,r15
    cpi r24,2
    brsh .Lbirds_enemy_id
    subi r24,-0x10
    rjmp .Lbirds_body_id
.Lbirds_enemy_id:
    BVLOAD r24,JO_ObjectBirdLevelAndType
    andi r24,3
    cpi r24,2
    brlo 5f
    ldi r24,2
5:  subi r24,-0x20
.Lbirds_body_id:
    std Y+3,r24
    mov r24,r15
    cpi r24,2
    brsh .Lbirds_enemy_base
    lsl r24
    lsl r24
    lsl r24
    subi r24,-0x20
    rjmp .Lbirds_tile_base
.Lbirds_enemy_base:
    BVLOAD r24,JO_ObjectBirdLevelAndType
    andi r24,3
    lsl r24
    lsl r24
    lsl r24
    subi r24,-0x30
.Lbirds_tile_base:
    mov r19,r24
    ldi r24,2
    cpi r16,JO_State_Invincible
    breq .Lbirds_tile
    BVLOAD r18,JO_GameObjectInAir
    tst r18
    breq .Lbirds_ground_frame
    BVLOAD r24,JO_GameObjectAnimationFrame
    /* n % 3: q = floor(n * 171 / 512), exact for all byte values. */
    ldi r18,171
    mul r24,r18
    mov r18,r1
    clr r1
    lsr r18
    mov r20,r18
    lsl r18
    add r18,r20
    sub r24,r18
    rjmp .Lbirds_tile
.Lbirds_ground_frame:
    BVLOAD r24,JO_GameObjectFootstepAnimIndex
    /* n % 5: q = floor(n * 205 / 1024), exact for all byte values. */
    ldi r18,205
    mul r24,r18
    mov r18,r1
    clr r1
    lsr r18
    lsr r18
    mov r20,r18
    lsl r18
    lsl r18
    add r18,r20
    sub r24,r18
    subi r24,-3
.Lbirds_tile:
    add r24,r19
    std Y+4,r24
    BVLOAD r24,JO_GameObjectXCoordHi
    subi r24,32
    std Y+5,r24
    BVLOAD r24,JO_GameObjectYCoordHi
    subi r24,16
    brsh 6f
    clr r24
6:  std Y+6,r24
    ldi r24,16
    std Y+7,r24
    std Y+8,r24
    rcall .Lbirds_emit
    cpi r16,JO_State_Invincible
    brne .Lbirds_rider
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    or r18,r19
    brne .Lbirds_rider
    ldi r24,9
    std Y+1,r24
    ldi r24,0x91
    std Y+3,r24
    mov r24,r15
    cpi r24,2
    brlo 7f
    ldi r24,2
7:  subi r24,-0xc0
    std Y+4,r24
    BVLOAD r18,JO_GameObjectDirection
    BVLOAD r24,JO_GameObjectXCoordHi
    cpi r18,1
    brne 8f
    inc r24
8:  subi r24,32
    std Y+5,r24
    BVLOAD r24,JO_GameObjectYCoordHi
    subi r24,5
    brsh 9f
    clr r24
9:  std Y+6,r24
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
    rcall .Lbirds_emit
.Lbirds_rider:
    BVLOAD r18,JO_GameObjectAlive
    tst r18
    brne 10f
    rjmp .Lbirds_next
10: ldi r24,1
    std Y+1,r24
    mov r24,r15
    cpi r24,2
    brsh 11f
    subi r24,-0x12
    rjmp 12f
11: ldi r24,0x23
12: std Y+3,r24
    BVLOAD r24,JO_ObjectBirdLevelAndType
    andi r24,7
    subi r24,-0x40
    std Y+4,r24
    BVLOAD r18,JO_GameObjectDirection
    BVLOAD r24,JO_GameObjectXCoordHi
    add r24,r18
    subi r24,32
    std Y+5,r24
    BVLOAD r24,JO_GameObjectYCoordHi
    subi r24,15
    brsh 13f
    clr r24
13: std Y+6,r24
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
    rcall .Lbirds_emit
.Lbirds_next:
    inc r14
    rjmp .Lbirds_loop
.Lbirds_done:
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
    ret
/* Shared local ABI: r11:r10 is the frame; Y+1 is the nine-byte descriptor.
 * Preserves r10..r17 and Y, clobbering only ordinary caller registers. */
.global JoustView_EmitDescriptor
.type JoustView_EmitDescriptor,@function
JoustView_EmitDescriptor:
.Lbirds_emit:
    movw r30,r10
    ldd r18,Z+12
    cpi r18,64
    brsh .Lbirds_emit_done
    inc r18
    std Z+12,r18
    ldd r18,Z+2
    ldd r19,Z+3
    mov r24,r18
    or r24,r19
    breq .Lbirds_emit_done
    ldd r24,Z+4
    ldd r25,Z+5
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    movw r30,r18
    icall
.Lbirds_emit_done:
    ret
.size JoustView_EmitDescriptor,.-JoustView_EmitDescriptor
.size JoustView_BirdRange,.-JoustView_BirdRange
