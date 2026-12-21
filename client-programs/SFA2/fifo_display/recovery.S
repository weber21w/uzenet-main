/* Hand-written recovery input and buffered rolls.
 * GPL-3.0-or-later. Foreground recovery inputs and ordinary throw escapes. */
#include <avr/io.h>
#include "voice_event_ids.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro SLOT_Z base,slot
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,\slot
    adc r31,r1
.endm
FUNC RecoveryInput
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
    call CombatShared30
    sbrc r16,0
    adiw r28,10
    ldd r18,Y+5
    tst r18
    brne .Lthrow_far_36
    jmp .Lrecover_clear
.Lthrow_far_36:
    call RecoveryOtherPointer
    ldd r18,Z+5
    tst r18
    brne .Lthrow_far_40
    jmp .Lrecover_clear
.Lthrow_far_40:
    clr r14
    ldd r18,Y+6
    tst r18
    brne .Lrecover_fall
    ldd r18,Y+2
    cpi r18,6
    breq .Lrecover_guard
    cpi r18,13
    brne .Lrecover_fall
.Lrecover_guard:
    inc r14
    rjmp .Lrecover_eligible
.Lrecover_fall:
    call RecoveryReactionPointer
    ldd r19,Z+11
    ldd r18,Y+2
    cpi r18,14
    brne 1f
    cpi r19,2
    brlo .Lrecover_eligible
    rjmp .Lrecover_clear
1:  cpi r18,15
    breq .Lthrow_far_63
    jmp .Lrecover_clear
.Lthrow_far_63:
    tst r19
    breq .Lthrow_far_65
    jmp .Lrecover_clear
.Lthrow_far_65:
.Lrecover_eligible:
    lds r18,game+51
    tst r18
    brne .Lrecover_timer
    call CombatZ16_roll_buffer
    ld r18,Z
    mov r19,r18
    andi r19,63
    breq .Lrecover_timer
    dec r18
    st Z,r18
.Lrecover_timer:
    call RecoveryRollPointer
    ld r18,Z
    tst r18
    breq .Lrecover_direction
    ldd r19,Z+1
    dec r19
    std Z+1,r19
    brne .Lrecover_direction
    st Z,r1
.Lrecover_direction:
    movw r24,r10
    ldd r22,Y+4
    call DirectionBits
    call RecoveryRollPointer
    ld r18,Z
    cpi r18,3
    brsh .Lrecover_buttons
    ldi r19,1
    tst r18
    breq 1f
    ldi r19,5
    cpi r18,1
    breq 1f
    ldi r19,4
1:  cp r24,r19
    brne .Lrecover_buttons
    inc r18
    st Z,r18
    ldi r19,17
    std Z+1,r19
.Lrecover_buttons:
    clr r15
    sbrc r12,0
    rjmp .Lrecover_punch1
    sbrc r12,1
    rjmp .Lrecover_punch2
    sbrc r13,2
    rjmp .Lrecover_punch3
    rjmp .Lrecover_complete
.Lrecover_punch1:
    inc r15
    rjmp .Lrecover_complete
.Lrecover_punch2:
    ldi r24,2
    mov r15,r24
    rjmp .Lrecover_complete
.Lrecover_punch3:
    ldi r24,3
    mov r15,r24
.Lrecover_complete:
    ld r18,Z
    cpi r18,3
    breq .Lthrow_far_130
    jmp .Lrecover_return
.Lthrow_far_130:
    tst r15
    brne .Lrecover_enter
    tst r14
    brne .Lthrow_far_134
    jmp .Lrecover_return
.Lthrow_far_134:
    mov r18,r13
    andi r18,11
    brne .Lthrow_far_137
    jmp .Lrecover_return
.Lthrow_far_137:
.Lrecover_enter:
    tst r14
    brne .Lthrow_far_140
    jmp .Lrecover_buffer
.Lthrow_far_140:
    lds r18,game+51
    tst r18
    breq .Lthrow_far_143
    jmp .Lrecover_motion_clear
.Lthrow_far_143:
    call CombatZ16_game_135
    ld r18,Z
    cpi r18,48
    brlo .Lrecover_motion_clear

.Lthrow_far_147:
    movw r24,r28
    ldi r22,19
    call State
    ldi r24,96
    tst r15
    brne 1f
    inc r24
1:    call CombatZ16_sequence_move
    st Z,r24
    call CombatZ16_sequence_air_bias
    st Z,r1
    call CombatShared9
    st Z+,r1
    ldi r18,255
    st Z,r18
    call CombatZ16_game_135
    ld r18,Z
    subi r18,48
    st Z,r18
    SLOT_Z game+75,r16
    st Z,r1
    call CombatZ16_game_52
    st Z,r1
    call CombatZ16_game_59
    st Z,r1
    SLOT_Z game+71,r17
    st Z,r1
    rjmp .Lrecover_motion_clear
.Lrecover_buffer:
    mov r24,r15
    dec r24
    swap r24
    lsl r24
    lsl r24
    ori r24,12
    call CombatZ16_roll_buffer
    st Z,r24
.Lrecover_motion_clear:
    call RecoveryRollPointer
    st Z+,r1
    st Z,r1
    rjmp .Lrecover_return
.Lrecover_clear:
    call RecoveryRollPointer
    st Z+,r1
    st Z,r1
    call CombatZ16_roll_buffer
    st Z,r1
.Lrecover_return:
    jmp CombatRestore1
FUNC BeginRecoveryRoll
    push r16
    push r28
    push r29
    mov r16,r24
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
    call CombatZ16_roll_buffer
    ld r18,Z
    mov r24,r18
    andi r24,63
    breq .Lbegin_roll_return
    mov r24,r18
    swap r24
    lsr r24
    lsr r24
    andi r24,3
    subi r24,-7
    call RecoveryReactionPointer
    st Z,r1
    std Z+1,r1
    std Z+2,r1
    std Z+3,r1
    std Z+4,r1
    std Z+5,r1
    std Z+10,r24
    ldi r18,6
    std Z+11,r18
    ldi r18,20
    std Z+13,r18
    ldd r18,Y+4
    ldi r24,lo8(875)
    ldi r25,hi8(875)
    tst r18
    breq 1f
    ldi r24,lo8(-875)
    ldi r25,hi8(-875)
1:  std Z+6,r24
    std Z+7,r25
    std Z+8,r1
    ldi r18,16
    std Z+9,r18
    movw r24,r28
    ldi r22,14
    call State
    std Y+6,r1
    ldi r24,1
    std Y+3,r24
    call CombatZ16_roll_buffer
    st Z,r1
.Lbegin_roll_return:
    jmp CombatRestore4
FUNC RecoveryRolling
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrc r24,0
    adiw r30,10
    ldd r18,Z+2
    cpi r18,23
    breq .Lrolling_yes
    cpi r18,14
    brne .Lrolling_no
    ldi r18,14
    mul r24,r18
    call CombatShared2
    ldd r18,Z+11
    cpi r18,6
    brne .Lrolling_no
    ldd r18,Z+10
    cpi r18,7
    brlo .Lrolling_no
.Lrolling_yes:
    ldi r24,1
    ret
.Lrolling_no:
    clr r24
    ret
FUNC ThrowEscape
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r16,r24
    ldi r17,1
    eor r17,r24
    mov r12,r22
    movw r14,r20
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrc r16,0
    adiw r30,10
    ldd r18,Z+2
    cpi r18,21
    brne .Lescape_return
    call RecoveryOtherPointer
    ldd r13,Z+3
    ldi r18,8
    lds r19,game+144
    sbrc r19,6
    rjmp .Lescape_window
    mov r24,r17
    ldi r22,lo8(walk_cache+176)
    ldi r23,hi8(walk_cache+176)
    call InteractionLoad
    lds r18,walk_cache+190
.Lescape_window:
    cp r13,r18
    brsh .Lescape_return
    mov r18,r12
    andi r18,192
    breq .Lescape_return
    mov r18,r14
    andi r18,2
    mov r19,r15
    andi r19,14
    or r18,r19
    breq .Lescape_return
    lds r18,game+144
    ori r18,2
    sts game+144,r18
    mov r24,r16
    ldi r22,VOICE_THROW_ESCAPE
    call Voice
.Lescape_return:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
/* Private leaves preserve24 and all saved live bytes. */
.type RecoveryRollPointer,@function
RecoveryRollPointer:
    ldi r26,2
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(roll_motion))
    sbci r31,hi8(-(roll_motion))
    ret
.type RecoveryReactionPointer,@function
RecoveryReactionPointer:
    ldi r26,14
    mul r16,r26
    call CombatShared2
    ret
.type RecoveryOtherPointer,@function
RecoveryOtherPointer:
    call CombatShared14
    ret
