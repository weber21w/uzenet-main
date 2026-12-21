/* Foreground treasure-results awards. Password-enabled and TAS builds keep
 * the original C, including optional password generation. */
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_PASSWORDS
.section .text.PlayerResults,"ax",@progbits
.global PlayerResults
.type PlayerResults,@function
/* pending r24. r16 pending, r17 remaining, r28 player mask (who+1).
 * Preserve player-swap and HealthLimit call order. The mask's domain is the
 * game's zero/one/two-player count; both players use their own context/cap. */
PlayerResults:
    push r16
    push r17
    push r28
    mov r16,r24
    clr r17
    ldi r28,1
.Lresults_player:
    lds r24,player_count
    cp r24,r28
    brlo .Lresults_done
    cpi r28,1
    breq .Lresults_selected
    call PlayerSwap
.Lresults_selected:
    tst r16
    brne .Lresults_pending
    lds r24,player_exit
    tst r24
    breq .Lresults_restore
    call HealthLimit
    rjmp .Lresults_store
.Lresults_pending:
    mov r24,r16
    and r24,r28
    breq .Lresults_restore
    call HealthLimit
    movw r18,r24
    lds r24,player_health
    lds r25,player_health+1
    movw r20,r24
    sub r20,r18
    sbc r21,r19
    tst r21
    breq .Lresults_restore
    lds r18,player_exit
    tst r18
    breq .Lresults_remaining
    adiw r24,1
    /* The 65535 -> 0 award is stored but does not keep this bit pending. */
    breq .Lresults_store
    or r17,r28
.Lresults_store:
    sts player_health+1,r25
    sts player_health,r24
    rjmp .Lresults_restore
.Lresults_remaining:
    or r17,r28
.Lresults_restore:
    cpi r28,1
    breq .Lresults_next
    call PlayerSwap
.Lresults_next:
    inc r28
    rjmp .Lresults_player
.Lresults_done:
    mov r24,r17
    pop r28
    pop r17
    pop r16
    ret
.size PlayerResults,.-PlayerResults
#endif
