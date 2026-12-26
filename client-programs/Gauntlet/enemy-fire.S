/* NES demon alignment/range test and ordered four-slot shot allocation. */
#if !GAUNTLET_TAS_COMPAT
.section .text.DemonFire,"ax",@progbits
.global DemonFire
.type DemonFire,@function
/* owner r24, Monster* r23:r22, direction r20. The common rejected paths
 * are stack-free. Only an aligned demon allocates the six-byte Shot.
 * Preserve byte-wrapped distances, range sum and signed -128 absolute value. */
DemonFire:
    movw r30,r22
    ldd r18,Z+2
    cpi r18,20
    breq .Ldemon_distances
    clr r24
    ret
.Ldemon_distances:
    mov r21,r24
    ld r18,Z
    lsl r18
    lsl r18
    lds r24,player_px
    lds r25,player_px+1
    lsr r25
    ror r24
    sub r18,r24
    ldd r19,Z+1
    lsl r19
    lsl r19
    lds r24,player_py
    lds r25,player_py+1
    lsr r25
    ror r24
    sub r19,r24
    mov r24,r18
    sbrc r24,7
    neg r24
    mov r25,r19
    sbrc r25,7
    neg r25
    mov r26,r24
    add r26,r25
    cpi r26,32
    brlo .Ldemon_reject
    sbrc r20,0
    rjmp .Ldemon_diagonal
    subi r18,-4
    cpi r18,8
    brlo .Ldemon_aligned
    subi r19,-4
    cpi r19,8
    brlo .Ldemon_aligned
    rjmp .Ldemon_reject
.Ldemon_diagonal:
    sub r25,r24
    subi r25,-4
    cpi r25,8
    brlo .Ldemon_aligned
.Ldemon_reject:
    clr r24
    ret
.Ldemon_aligned:
    mov r24,r21
    call EnemyShot
    ldi r24,1
    ret
.size DemonFire,.-DemonFire

/* Shared four-slot allocator: wizard shots use the identical origin/order. */
.section .text.EnemyShot,"ax",@progbits
.global EnemyShot
.type EnemyShot,@function
EnemyShot:
    /* Only slot r17 and Y survive calls; the six-byte record is built in
     * place. The slot scanner preserves Z (Monster*) and returns the SPI
     * life-byte address, avoiding another multiply before the write. */
    ldi r26,6
    clr r27
    ldi r30,lo8(pm(.Ldemon_allocate))
    ldi r31,hi8(pm(.Ldemon_allocate))
    jmp __prologue_saves__+30
.Ldemon_allocate:
    inc r24
    std Y+6,r24
    std Y+5,r20
    movw r30,r22
    ldi r17,3
    call EnemyShotSlot
    brmi .Ldemon_full
    ld r24,Z
    ldi r18,8
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,8
    std Y+1,r24
    std Y+2,r25
    ldd r24,Z+1
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,8
    std Y+3,r24
    std Y+4,r25
    movw r24,r22
    sbiw r24,5
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,6
    call SpiWriteSmall1
    ldi r18,1
    mov r19,r17
    rjmp 2f
1:  lsl r18
2:  dec r19
    brpl 1b
    lds r19,fireball_active_mask
    or r19,r18
    sts fireball_active_mask,r19
    ldi r24,1
    rjmp .Ldemon_done
.Ldemon_full:
    clr r24
.Ldemon_done:
    adiw r28,6
    ldi r30,3
    jmp __epilogue_restores__+30
.size EnemyShot,.-EnemyShot

.section .text.EnemyShotSlot,"ax",@progbits
.global EnemyShotSlot
.type EnemyShotSlot,@function
/* Internal assembly ABI: r17 is the highest permitted slot on entry and
 * the free slot (or 255) on return. N reports failure. On success r23:r22
 * is the selected life-byte SPI address. Z is preserved. Scratch r18:r19,
 * r22:r25,r0; all other registers preserved, r1 restored. Read only life:
 * both callers initialize every byte before writing an allocated shot. */
EnemyShotSlot:
    ldi r18,6
    mul r17,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(120160+5))
    sbci r23,hi8(-(120160+5))
.Lshot_slot_read:
    ldi r18,1
    mov r19,r17
    rjmp 2f
1:  lsl r18
2:  dec r19
    brpl 1b
    lds r19,fireball_active_mask
    and r19,r18
    breq .Lshot_slot_return
    ldi r24,1
    call SpiRamReadU8
    tst r24
    breq .Lshot_slot_return
    subi r22,6
    sbci r23,0
    dec r17
    brpl .Lshot_slot_read
.Lshot_slot_return:
    tst r17
    ret
.size EnemyShotSlot,.-EnemyShotSlot
#endif
