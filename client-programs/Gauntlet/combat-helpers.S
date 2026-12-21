/* Untimed foreground combat. Retained C is used by TAS builds. */
#if !GAUNTLET_TAS_COMPAT
.section .text.Damage,"ax",@progbits
.global Damage
.type Damage,@function
/* slot r24, Monster* r23:r22, amount r20. Ordinary surviving enemies
 * tail-call Put with the incoming arguments. Only generator redraws need
 * saved registers. Death and push blocks remain immune; kind 26 always dies.
 * Kind 22 masks hp's visibility bit for comparison, not subtraction. */
Damage:
    movw r30,r22
    ldd r19,Z+2
    cpi r19,27
    brne .Ldamage_ordinary
    push r20
    push r22
    push r23
    push r24
    call DragonDamage
    tst r24
    pop r24
    pop r23
    pop r22
    pop r20
    breq .Ldamage_done
    movw r30,r22
    ldi r19,27
.Ldamage_ordinary:
    cpi r19,3
    breq .Ldamage_done
    cpi r19,24
    breq .Ldamage_done
    cpi r19,26
    breq .Ldamage_kill
    ldd r18,Z+4
    mov r25,r18
    cpi r19,22
    brne .Ldamage_compare
    andi r25,127
.Ldamage_compare:
    cp r20,r25
    brsh .Ldamage_kill
    sub r18,r20
    std Z+4,r18
    mov r25,r19
    subi r25,28
    cpi r25,9
    brlo .Ldamage_generator
    subi r25,12
    cpi r25,6
    brsh .Ldamage_put
.Ldamage_generator:
    push r17
    push r28
    push r29
    mov r17,r24
    movw r28,r22
    mov r24,r19
    call GeneratorFamily
    mov r18,r24
    lsl r18
    add r24,r18
    subi r24,-27
    ldd r20,Y+4
    add r20,r24
    std Y+2,r20
    ld r24,Y
    ldd r22,Y+1
    call LevelObject
    call QueueDraw
    mov r24,r17
    movw r22,r28
    pop r29
    pop r28
    pop r17
.Ldamage_put:
    jmp Put
.Ldamage_kill:
    call Remove
#if GAUNTLET_DIAGNOSTICS
    lds r24,player_kills
    lds r25,player_kills+1
    adiw r24,1
    sts player_kills+1,r25
    sts player_kills,r24
#endif
.Ldamage_done:
    ret
.size Damage,.-Damage
#endif
