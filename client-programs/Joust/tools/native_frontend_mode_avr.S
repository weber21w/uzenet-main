/* Pure game-mode predicate, ordinary AVR bool ABI. Modes 2/3/5 are game,
 * pause and attract play. Canonical result in r24; r25 also cleared.
 */
.section .text.FrontendIsGameMode,"ax",@progbits
.global FrontendIsGameMode
.type FrontendIsGameMode,@function
FrontendIsGameMode:
    lds r24,joust_frontend_mode
    clr r25
    cpi r24,5
    breq .Lmode_true
    andi r24,254
    cpi r24,2
    breq .Lmode_true
    clr r24
    ret
.Lmode_true:
    ldi r24,1
    ret
.size FrontendIsGameMode,.-FrontendIsGameMode
