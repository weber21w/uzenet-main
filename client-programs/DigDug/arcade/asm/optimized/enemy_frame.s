/* CPU0 alternates banks0..3 and4..7, incrementing phase before updates.
 * A low-two-bit wrap ends each four-slot bank. Only r16 needs saving. */
.section .text.ArcadeEnemiesFrame,"ax",@progbits
.global ArcadeEnemiesFrame
.type ArcadeEnemiesFrame,@function
ArcadeEnemiesFrame:
    push r16
    lds r24,arcade_game_state+27
    mov r16,r24
    inc r24
    sts arcade_game_state+27,r24
    andi r16,1
    lsl r16
    lsl r16
.L_enemy_bank_next:
    mov r24,r16
    rcall ArcadeEnemyUpdate
    inc r16
    mov r24,r16
    andi r24,3
    brne .L_enemy_bank_next
    pop r16
    ret
.size ArcadeEnemiesFrame,.-ArcadeEnemiesFrame
