/* Retained pre-cache production perimeter scan. */
.section .text.MoveMaskReference,"ax",@progbits
.global MoveMaskReference
.type MoveMaskReference,@function
/* NES $a9ba's sixteen perimeter points in their original order.
 * x r24, y r22, excluded slot r20. Terrain wins; otherwise walk the
 * column list and compare anchors, not the drawn occupancy footprint. */
MoveMaskReference:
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
    mov r12,r24
    mov r13,r22
    mov r14,r20
    clr r15
    ldi r28,lo8(.Lmask_points)
    ldi r29,hi8(.Lmask_points)
.Lmask_point:
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    mov r16,r24
    swap r16
    andi r16,15
    add r16,r12
    subi r16,2
    andi r16,63
    andi r24,15
    add r24,r13
    subi r24,2
    andi r24,63
    mov r17,r24
    or r24,r16
    sbrc r24,0
    rjmp .Lmask_actors
    mov r24,r16
    mov r22,r17
    call TerrainAt
    tst r24
    brne .Lmask_hit
.Lmask_actors:
    lsl r17
    lsl r17
    mov r24,r16
    lsr r24
    ldi r30,lo8(s240_cache+768)
    ldi r31,hi8(s240_cache+768)
    add r30,r24
    adc r31,r1
    ld r10,Z
.Lmask_actor:
    mov r24,r10
    cpi r24,128
    brsh .Lmask_next_point
    cpi r24,2
    brlo .Lmask_next_actor
    cp r24,r14
    breq .Lmask_next_actor
    mov r18,r10
    rcall .Lunlink_address
    subi r31,-4
    ld r24,Z
    andi r24,252
    cp r24,r17
    brne .Lmask_next_actor
    mov r22,r10
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    call SpiRamReadU8
    mov r11,r24
    mov r22,r24
    mov r24,r10
    call MovingX
    lsr r24
    lsr r24
    cp r24,r16
    brne .Lmask_next_actor
    tst r11
    breq .Lmask_next_point
.Lmask_hit:
    movw r30,r28
    lpm r24,Z
    or r15,r24
    rjmp .Lmask_next_point
.Lmask_next_actor:
    mov r18,r10
    rcall .Lunlink_address
    ld r10,Z
    rjmp .Lmask_actor
.Lmask_next_point:
    adiw r28,1
    cpi r28,lo8(.Lmask_points_end)
    breq .Lmask_done
    rjmp .Lmask_point
.Lmask_done:
    mov r24,r15
    com r24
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
.size MoveMaskReference,.-MoveMaskReference
/* Interleave the existing offset/mask tables so one pointer serves both. */
.Lmask_points:
    .byte 0x00,32,0x10,48,0x20,56,0x30,24,0x40,8,0x01,96,0x41,12,0x02,224
    .byte 0x42,14,0x03,192,0x43,6,0x04,128,0x14,129,0x24,131,0x34,3,0x44,2
.Lmask_points_end:


.Lunlink_address:
    mov r30,r18
    andi r30,63
    ldi r31,0
    sbrc r18,6
    inc r31
    subi r30,lo8(-(s240_cache))
    sbci r31,hi8(-(s240_cache))
    ret
