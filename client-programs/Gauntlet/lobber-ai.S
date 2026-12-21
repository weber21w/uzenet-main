/* Untimed lobber pursuit and ordered four-slot allocation. */
#if !GAUNTLET_TAS_COMPAT
.section .text.Lobber,"ax",@progbits
.global Lobber
.type Lobber,@function
/* slot r24, Monster* r23:r22, desired r20, free r18.
 * Far targets need no saved-register frame. Signed wrapped range and
 * unsigned targeting distance deliberately remain separate calculations. */
Lobber:
    mov r0,r24
    movw r30,r22
    ld r26,Z
    lsl r26
    lsl r26
    ldd r27,Z+1
    lsl r27
    lsl r27
    lds r24,player_px
    lds r25,player_px+1
    lsr r25
    ror r24
    lds r22,player_py
    lds r23,player_py+1
    lsr r23
    ror r22
    mov r19,r24
    sub r19,r26
    sbrc r19,7
    neg r19
    mov r21,r22
    sub r21,r27
    sbrc r21,7
    neg r21
    cpi r19,42
    brsh .Llob_far
    cpi r21,42
    brlo .Llob_close
.Llob_far:
    mov r24,r18
    mov r22,r20
    rjmp .Llob_clear
.Llob_close:
    push r28
    push r29
    movw r28,r30
    clr r30
    mov r25,r24
    sub r25,r26
    brcc .Llob_right
    neg r25
    rjmp .Llob_y_distance
.Llob_right:
    ori r30,2
.Llob_y_distance:
    mov r23,r22
    sub r23,r27
    brcc .Llob_below
    neg r23
    rjmp .Llob_unsigned_range
.Llob_below:
    ori r30,1
.Llob_unsigned_range:
    mov r22,r30
    cpi r25,40
    brsh .Llob_ring_jump
    cpi r23,40
    brlo .Llob_lookup
.Llob_ring_jump:
    rjmp .Llob_ring
.Llob_lookup:
    lsr r25
    lsr r25
    lsr r23
    lsr r23
    /* Packed index = y*5 + (x>>1), nibble = x&1. Both axes are
     * 0..9 here, so the index fits in a byte. Keep owner r0 intact. */
    mov r30,r23
    lsl r30
    lsl r30
    add r30,r23
    mov r24,r25
    lsr r25
    add r30,r25
    clr r31
    subi r30,lo8(-(lobber_aim_packed))
    sbci r31,hi8(-(lobber_aim_packed))
    lpm r23,Z
    sbrc r24,0
    swap r23
    andi r23,15
    cpi r23,15
    breq .Llob_ring
    ldi r30,lo8(lobber_quadrant)
    ldi r31,hi8(lobber_quadrant)
    add r30,r22
    adc r31,r1
    lpm r24,Z
    sbrc r24,7
    rjmp .Llob_aim_sign
    sub r24,r23
    mov r23,r24
.Llob_aim_sign:
    adiw r30,4
    lpm r24,Z
    or r23,r24
    andi r23,31
    mov r19,r23
    /* LobRead clobbers r22:r25; LobWrite also clobbers r20. Both
     * preserve r0/r18/r19/X/Y: slot/index/aim/x/y/record pointer. */
    ldi r18,3
.Llob_slot:
    mov r24,r18
    subi r24,-0x39
    call LobRead
    sbrc r24,7
    rjmp .Llob_spawn
    dec r18
    brpl .Llob_slot
    rjmp .Llob_aim_done
.Llob_spawn:
    ldi r24,0x39
    ldi r22,67
    rcall .Llob_store
    ldi r24,0x57
    ldi r22,0
    rcall .Llob_store
    ldi r24,0x5b
    ldi r22,0
    rcall .Llob_store
    ldi r24,0x43
    mov r22,r26
    rcall .Llob_store
    ldi r24,0x4d
    mov r22,r27
    rcall .Llob_store
    ldi r24,0x2f
    mov r22,r0
    rcall .Llob_store
    ldi r24,0x25
    mov r22,r19
    rcall .Llob_store
    ldi r24,60
    std Y+6,r24
    std Y+7,r1
.Llob_aim_done:
    mov r20,r19
    lsr r20
    lsr r20
.Llob_stationary:
    std Y+3,r20
    call QueueDraw
    ldi r24,8
    rjmp .Llob_done
.Llob_ring:
    mov r24,r19
    lsr r24
    lsr r24
    cpi r24,9
    brsh .Llob_fallback
    ldi r30,lo8(lobber_range)
    ldi r31,hi8(lobber_range)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    mov r25,r21
    andi r25,252
    cp r25,r24
    breq .Llob_stationary
    brsh .Llob_fallback
    ldi r24,4
    eor r20,r24
.Llob_fallback:
    mov r24,r18
    mov r22,r20
    rcall .Llob_clear
.Llob_done:
    pop r29
    pop r28
    ret
.Llob_clear:
    call ClearDirection
    cpi r24,8
    brsh .Llob_return
    push r24
    call QueueDraw
    pop r24
.Llob_return:
    ret
.Llob_store:
    add r24,r18
    jmp LobWrite
.size Lobber,.-Lobber
#endif
