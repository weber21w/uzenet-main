/* Same sack merge and floor ownership as the retained C implementation. */
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.PlayerDeath,"ax",@progbits
.global PlayerDeath
.type PlayerDeath,@function
PlayerDeath:
    ldi r26,10
    clr r27
    ldi r30,lo8(pm(.Lsack_start))
    ldi r31,hi8(pm(.Lsack_start))
    jmp __prologue_saves__+20
.Lsack_start:
    mov r16,r24
    rcall .Lsack_address
    rcall .Lsack_buffer
    call SpiReadSmall1
    /* Virtual sack tracking: SACK_ACTIVE (120224) bitmask covers all 4 players
     * without touching actor slots 2/3. P0/P1 still mirror LEVEL_OBJECT_KIND. */
    ldi r24,lo8(120224)
    ldi r25,hi8(120224)
    call SpiReadByte1
    mov r14,r24
    mov r24,r16
    call GameBit
    mov r15,r24
    and r24,r14
    breq 1f
    rjmp .Lsack_merge
1:  or r14,r15
    ldi r24,lo8(120224)
    ldi r25,hi8(120224)
    mov r22,r14
    call SpiWriteByte1
    lds r24,player_px
    lds r25,player_px+1
    ldi r22,62
    rcall .Lsack_round
    mov r14,r24
    std Y+1,r24
    lds r24,player_py
    lds r25,player_py+1
    ldi r22,58
    rcall .Lsack_round
    mov r15,r24
    std Y+2,r24
    /* Interaction ID: P0->1, P1->2, P2->129, P3->130. */
    mov r24,r16
    inc r24
    cpi r16,2
    brlo 2f
    subi r24,lo8(-126)
2:  std Y+7,r24
    std Y+8,r24
    ldi r24,1
    std Y+9,r24
    std Y+10,r24
    cpi r16,2
    brsh 3f
    mov r24,r16
    clr r25
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    ldi r22,74
    call SpiWriteByte0
3:  ldi r24,64
    mul r15,r24
    movw r12,r0
    clr r1
    add r12,r14
    adc r13,r1
    ldi r17,2
.Lsack_row:
    movw r24,r12
    subi r24,lo8(-11840)
    sbci r25,hi8(-11840)
    movw r22,r28
    subi r22,-7
    sbci r23,-1
    ldi r20,2
    call SpiWriteSmall0
    movw r24,r12
    subi r24,lo8(-88384)
    sbci r25,hi8(-88384)
    movw r22,r28
    subi r22,-9
    sbci r23,-1
    ldi r20,2
    call SpiWriteSmall1
    ldi r24,64
    add r12,r24
    adc r13,r1
    dec r17
    brne .Lsack_row
    mov r24,r14
    mov r22,r15
    ldi r20,74
    call LevelObject
.Lsack_merge:
    ldd r24,Y+3
    lds r18,player_keys
    rcall .Lsack_cap
    std Y+3,r24
    ldd r24,Y+4
    lds r18,player_bombs
    rcall .Lsack_cap
    std Y+4,r24
    ldd r24,Y+5
    ldd r25,Y+6
    lds r18,player_treasure
    lds r19,player_treasure+1
    add r24,r18
    adc r25,r19
    std Y+5,r24
    std Y+6,r25
    rcall .Lsack_address
    rcall .Lsack_buffer
    call SpiWriteSmall1
    mov r24,r16
    clr r25
    subi r24,lo8(-120220)
    sbci r25,hi8(-120220)
    lds r22,player_upgrades
    call SpiWriteByte1
    ldi r24,lo8(.Lsack_clear)
    ldi r25,hi8(.Lsack_clear)
    ldi r22,3
    call ClearFields
    mov r24,r16
    call GameBit
    lds r18,dead_players
    or r24,r18
    sts dead_players,r24
    ldi r24,1
    sts interaction_work,r24
    ldi r24,0x2f
    call GameSound
    adiw r28,10
    ldi r30,8
    jmp __epilogue_restores__+20
.Lsack_address:
    ldi r24,6
    mul r16,r24
    movw r24,r0
    clr r1
    subi r24,lo8(-120196)
    sbci r25,hi8(-120196)
    ret
.Lsack_buffer:
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,6
    ret
.Lsack_cap:
    add r24,r18
    cpi r24,11
    brlo 1f
    ldi r24,10
1:  ret
.Lsack_round:
    adiw r24,8
    /* The byte cast follows the shift, including wrap at 2048 pixels. */
    swap r24
    andi r24,15
    swap r25
    andi r25,240
    or r24,r25
    lsl r24
    cp r24,r22
    brlo 1f
    mov r24,r22
1:  ret
.size PlayerDeath,.-PlayerDeath
.section .progmem.data.sack_clear,"a",@progbits
.Lsack_clear:
.word player_treasure-256+12288,player_repellent-256+24576,player_upgrades-256
#endif
