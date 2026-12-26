/* Untimed pickup/melee dispatch. Retained C is used by TAS builds. */
#if !GAUNTLET_TAS_COMPAT
.section .text.BumpObject,"ax",@progbits
.global BumpObject
.type BumpObject,@function
/* Object r24. Byte SPI reads preserve r18/r19, retaining slot/object.
 * Only chest kind 47 uses the melee/key gate; other objects reach Touch
 * immediately. No saved registers or local frame, even on contents dispatch. */
BumpObject:
    mov r19,r24
    cpi r24,129
    brsh .Lbump_touch
    dec r24
    mov r18,r24
    ldi r25,0
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    call SpiReadByte0
    cpi r24,47
    breq .Lbump_chest
.Lbump_touch:
    mov r24,r19
    jmp Touch
.Lbump_chest:
    lds r24,interaction_work
    cpse r24,r1
    ret
    lds r24,player_attack
    cpse r24,r1
    ret
    lds r24,player_firing
    cpse r24,r1
    ret
    ldi r24,18
    sts player_attack,r24
#if GAUNTLET_DIAGNOSTICS
    lds r24,player_attacks
    lds r25,player_attacks+1
    adiw r24,1
    sts player_attacks+1,r25
    sts player_attacks,r24
#endif
    lds r24,player_keys
    cpse r24,r1
    rjmp .Lbump_unlock
    ret
.Lbump_unlock:
    lds r24,player_keys
    dec r24
    sts player_keys,r24
    mov r24,r18
    ldi r25,0
    subi r24,lo8(-15936)
    sbci r25,hi8(-15936)
    call SpiReadByte0
    mov r22,r24
    mov r24,r18
    ldi r20,0
    jmp InitContents
.size BumpObject,.-BumpObject

.section .text.CollectAt,"ax",@progbits
.global CollectAt
.type CollectAt,@function
/* Half-pixel x r24,y r22. ContactAt, MovingX and byte SPI reads preserve X;
 * retain both coordinates there. NesReadSlow preserves r19 for object ID.
 * Tail dispatch keeps this wrapper off the deeper pickup/ghost stack. */
CollectAt:
    push r24
    push r22
    ldi r20,0
    call ContactAt
    pop r27
    pop r26
    tst r24
    breq .Lcollect_sack
    mov r19,r24
    dec r24
    ldi r25,4
    call NesReadSlow
    cpi r24,18
    mov r24,r19
    brne .Lcollect_touch
    jmp CollectGhost
.Lcollect_sack:
    lsr r27
    lsr r27
    /* Base is 185 rows. Adding it before the multiply fits a byte;
     * the final x/4 adds at most 63 to a multiple of 64, without carry. */
    subi r27,-(11840/64)
    ldi r18,64
    mul r27,r18
    movw r24,r0
    clr r1
    lsr r26
    lsr r26
    add r24,r26
    call SpiReadByte0
    tst r24
    breq .Lcollect_done
    cpi r24,3
    brlo .Lcollect_touch
    cpi r24,129
    brlo .Lcollect_done
.Lcollect_touch:
    jmp Touch
.Lcollect_done:
    ret
.size CollectAt,.-CollectAt
#endif
