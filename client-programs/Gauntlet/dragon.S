/* Untimed foreground dragon state machine. See dragon.inc for the ROM
 * translation retained for C_REFERENCE checks; six native shot slots are unchanged. */
#if !GAUNTLET_C_REFERENCE
.section .text.DragonRead,"ax",@progbits
.global DragonRead,DragonWrite,DragonIndex,DragonDamage,DragonReset,Dragon
DragonRead:
    clr r25
    subi r24,lo8(-(97088+256))
    sbci r25,hi8(-(97088+256))
    jmp SpiReadByte1
DragonWrite:
    clr r25
    subi r24,lo8(-(97088+256))
    sbci r25,hi8(-(97088+256))
    jmp SpiWriteByte1
/* SPI byte reads preserve r18:r21 and Z. */
DragonIndex:
    mov r18,r24
    ldi r19,0x80
1:  mov r24,r19
    call DragonRead
    cp r24,r18
    breq 2f
    inc r19
    cpi r19,0x83
    brne 1b
2:  mov r24,r19
    subi r24,0x80
    ret
DragonDamage:
    call DragonIndex
    cpi r24,3
    brsh .Ldragon_no_damage
    subi r24,-0x87
    mov r19,r24
    call DragonRead
    mov r22,r24
    andi r24,248
    brne 1f
    ori r22,8
    mov r24,r19
    call DragonWrite
    rjmp .Ldragon_damage
1:  cpi r24,16
    brsh .Ldragon_no_damage
.Ldragon_damage:
    ldi r24,1
    ret
.Ldragon_no_damage:
    clr r24
    ret
DragonReset:
    call DragonIndex
    cpi r24,3
    brsh 1f
    subi r24,-0x87
    mov r19,r24
    call DragonRead
    mov r22,r24
    andi r22,7
    mov r24,r19
    jmp DragonWrite
1:  ret

.section .text.Dragon,"ax",@progbits
.type Dragon,@function
/* r13:r12 Monster pointer, r14 index, r15 state, r16 slot, r17 shot.
 * Six local Shot bytes; shared prologue preserves r12..17 and Y. */
Dragon:
    ldi r26,6
    clr r27
    ldi r30,lo8(pm(.Ldragon_start))
    ldi r31,hi8(pm(.Ldragon_start))
    jmp __prologue_saves__+20
.Ldragon_start:
    movw r12,r22
    mov r16,r24
    call DragonIndex
    cpi r24,3
    brlo 1f
    rjmp .Ldragon_done
1:  mov r14,r24
    subi r24,-0x87
    call DragonRead
    mov r15,r24
    andi r24,248
    brne 1f
    rjmp .Ldragon_store
1:  sbrc r24,7
    rjmp .Ldragon_aim
    cpi r24,8
    breq .Ldragon_aim
#if !GAUNTLET_TAS_COMPAT
    ldi r17,5
    call EnemyShotSlot
    brpl .Ldragon_fire
    rjmp .Ldragon_store
#else
    ldi r17,5
.Ldragon_slot:
    mov r24,r17
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call FireballGet
    ldd r24,Y+6
    tst r24
    breq .Ldragon_fire
    dec r17
    brpl .Ldragon_slot
    rjmp .Ldragon_store
#endif
.Ldragon_fire:
    mov r24,r15
    andi r24,248
    subi r24,-8
    cpi r24,80
    brlo 1f
    ldi r24,8
    rcall .Ldragon_phase
    ldi r24,48
    rcall .Ldragon_due
    rjmp .Ldragon_store
1:  rcall .Ldragon_phase
    ldi r24,6
    rcall .Ldragon_due
    movw r30,r12
    ld r24,Z
    rcall .Ldragon_coordinate
    std Y+1,r24
    std Y+2,r25
    ldd r24,Z+1
    rcall .Ldragon_coordinate
    std Y+3,r24
    std Y+4,r25
    mov r24,r14
    ori r24,128
    std Y+5,r24
    mov r24,r16
    inc r24
    std Y+6,r24
    mov r24,r17
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call FireballPut
    ldi r24,0x28
    call GameSound
    rjmp .Ldragon_store
.Ldragon_aim:
    movw r30,r12
    rcall .Ldragon_delta
    /* r18 signed X difference; r19 Y magnitude; r20 original Y carry. */
    tst r20
    breq .Ldragon_outside
    mov r24,r18
    subi r24,-32
    cpi r24,72
    brsh .Ldragon_outside
    lsr r24
    lsr r24
    ldi r30,lo8(.Ldragon_directions)
    ldi r31,hi8(.Ldragon_directions)
    add r30,r24
    adc r31,r1
    lpm r25,Z
    mov r24,r15
    andi r24,7
    cp r25,r24
    breq .Ldragon_velocity
    brlo 1f
    inc r24
    rjmp 2f
1:  dec r24
2:  cpi r24,7
    brlo 4f
    breq 3f
    clr r24
    rjmp 4f
3:  ldi r24,6
4:  mov r25,r15
    andi r25,120
    or r24,r25
    mov r15,r24
    rjmp .Ldragon_store
.Ldragon_outside:
    sbrc r15,7
    rjmp 1f
    ldi r24,136
    rcall .Ldragon_phase
    ldi r24,16
    rcall .Ldragon_due
    rjmp .Ldragon_store
1:  clr r24
    rcall .Ldragon_phase
    ldi r24,128
    rcall .Ldragon_due
    rjmp .Ldragon_store
.Ldragon_velocity:
    ldi r24,16
    rcall .Ldragon_phase
    /* Unsigned seven-step division, including the low integer bit. */
    mov r20,r18
    sbrc r20,7
    neg r20
    mov r23,r20
    mov r25,r19
    cp r20,r19
    brsh 1f
    mov r23,r19
    mov r25,r20
1:  clr r22
    clr r24
    clr r21
    ldi r26,1
    ldi r27,7
2:  cp r24,r22
    cpc r25,r23
    brlo 3f
    sub r24,r22
    sbc r25,r23
    or r21,r26
3:  lsr r23
    ror r22
    lsr r26
    brne 4f
    ldi r26,128
4:  dec r27
    brne 2b
    cp r20,r19
    brlo .Ldragon_y_major
    mov r19,r21
    ldi r22,1
    sbrc r18,7
    ldi r22,254
    rjmp .Ldragon_write_velocity
.Ldragon_y_major:
    ldi r19,1
    mov r22,r21
    sbrs r18,7
    rjmp .Ldragon_write_velocity
    ldi r24,252
    eor r24,r21
    subi r24,-4
    /* SUBI's borrow is the inverse of the original ADC carry. */
    ldi r25,3
    eor r25,r21
    brcs 1f
    inc r25
1:  andi r24,252
    andi r25,3
    or r24,r25
    mov r22,r24
.Ldragon_write_velocity:
    mov r24,r14
    subi r24,-0x57
    call LobWrite
    mov r22,r19
    mov r24,r14
    subi r24,-0x5b
    call LobWrite
.Ldragon_store:
    mov r24,r14
    subi r24,-0x87
    mov r22,r15
    call DragonWrite
    movw r30,r12
    std Z+3,r15
    mov r24,r16
    movw r22,r12
#if GAUNTLET_TAS_COMPAT
    call Put
#else
    call PutMotion
#endif
.Ldragon_done:
    adiw r28,6
    ldi r30,8
    jmp __epilogue_restores__+20
.Ldragon_phase:
    mov r25,r15
    andi r25,7
    or r24,r25
    mov r15,r24
    ret
.Ldragon_due:
    movw r30,r12
    std Z+6,r24
    std Z+7,r1
    ret
.Ldragon_coordinate:
    ldi r18,8
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,8
    ret
.Ldragon_delta:
    lds r18,player_px
    lds r24,player_px+1
    lsr r24
    ror r18
    ld r24,Z
    lsl r24
    lsl r24
    sub r18,r24
    lds r19,player_py
    lds r24,player_py+1
    lsr r24
    ror r19
    ldd r24,Z+1
    lsl r24
    lsl r24
    ldi r20,1
    sub r19,r24
    brsh 1f
    clr r20
1:  tst r19
    breq 2f
    tst r20
    brne 3f
2:  ldi r19,1
3:  ret
.Ldragon_directions:
    .byte 0,0,0,0,0,1,1,2,3,4,5,6,6,6,6,6,166,118
.size Dragon,.-Dragon
#endif
