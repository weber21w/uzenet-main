/* Original room-effect placement, expiry and room entry/exit: $ED6D..$EF00.
 * Native AVR effects with cached original tables. r25:r24=loaded source ZP,
 * actor entries take source X ($00/$20) in r22. r24=status, saved registers
 * r2-r17/Y preserved, r1=0. Music/effect calls initialize state only; source
 * work/NMI/audio timing remains the scheduler's responsibility.
 */
#include "source_abi.h"
.macro PPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm
.macro ACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro ACALL name
    movw r24,r14
    mov r22,r16
    call \name
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro JZERO target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
SPUBLIC spy_poison_both_ed6d,.Lboth
PPUBLIC spy_poison_use_ed84,.Luse
SPUBLIC spy_poison_mark_edac,.Lmark
PPUBLIC spy_poison_index_edbe,.Lindex
PPUBLIC spy_poison_enter_edeb,.Lenter
PPUBLIC spy_poison_consume_ee11,.Lconsume
PPUBLIC spy_poison_inactive_ee18,.Linactive
SPUBLIC spy_poison_test_ee1f,.Ltest
PPUBLIC spy_poison_start_ee30,.Lstart
PPUBLIC spy_poison_clear_room_ee43,.Lclear_room
PPUBLIC spy_poison_tick_ee58,.Ltick
PPUBLIC spy_poison_sound_ee80,.Lsound
PPUBLIC spy_poison_expire_ee8d,.Lexpire
PPUBLIC spy_poison_motion_eec9,.Lmotion
PPUBLIC spy_poison_leave_eee2,.Lleave

.section .text.spy_poison_effects,"ax",@progbits
.Lboth:
    clr r16
    call .Lactor_step
    GUARD
    ldi r16,32
.Lactor_step:
    call .Ltick
    GUARD
    call .Lexpire
    GUARD
.Luse:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,12
    SJNE .Lok
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    andi r18,0xfe
    std Y+0x26,r18
    std Y+0x2a,r1
    ldd r18,Y+0x39
    ori r18,1
    std Y+0x39,r18
    ZSET 0x8c,r16
    SCALL spy_action_two_e33b
    GUARD
    call .Lindex
    GUARD
    rjmp .Lmark
.Lindex:
    ACALL spy_mechanism_args_edde
    GUARD
    SCALL spy_room_index_c9ae
    GUARD
    DREAD 0x057e
    ldi r17,255
.Ldivide:
    inc r17
    subi r24,8
    brpl .Ldivide
    subi r24,lo8(-8)
    ZSET 0x8c,r24
    ZSET 0x8d,r17
    rjmp .Lok
.Lmark:
    call .Lmask
    call .Laddress
    call spy_data_read
    ZGET r18,0x8c
    or r18,r24
    mov r20,r18
    call spy_data_write
    rjmp .Lok
.Lmask:
    ZGET r18,0x8c
    ldi r22,lo8(0xed48)
    ldi r23,hi8(0xed48)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x8c,r24
    ret
.Laddress:
    ZGET r18,0x8d
    ldi r22,lo8(0x07b9)
    ldi r23,hi8(0x07b9)
    add r22,r18
    adc r23,r1
    ret
.Ltest:
    call .Lmask
    call .Laddress
    call spy_data_read
    ZGET r18,0x8c
    and r18,r24
    ZSET 0x8e,r18
    rjmp .Lok
.Lenter:
    ACTOR
    ldd r18,Y+0x39
    sbrc r18,0
    rjmp .Lok
    call .Lindex
    GUARD
    call .Ltest
    GUARD
    ZGET r18,0x8e
    tst r18
    JZERO .Linactive
    call .Lstart
    ldi r20,0x12
    rcall .Lcap_actor
    SCALL spy_palette_submit_c58e
    ret
.Lconsume:
    ACTOR
    ldd r18,Y+0x39
    andi r18,0xfe
    std Y+0x39,r18
    rjmp .Lok
.Linactive:
    ACTOR
    ldd r18,Y+0x39
    andi r18,0xfd
    std Y+0x39,r18
    rjmp .Lok
.Lstart:
    ACTOR
    ldd r18,Y+0x39
    ori r18,2
    std Y+0x39,r18
    ldi r18,5
    std Y+0x3a,r18
    ldi r18,16
    std Y+0x3b,r18
    ldi r18,0x37
    std Y+0x3c,r18
    rjmp .Lok
.Lclear_room:
    call .Lindex
    GUARD
    ZGET r18,0x8c
    ldi r22,lo8(0xed50)
    ldi r23,hi8(0xed50)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x8c,r24
    call .Laddress
    call spy_data_read
    ZGET r18,0x8c
    and r18,r24
    mov r20,r18
    call spy_data_write
    rjmp .Lok
.Ltick:
    ACTOR
    ldd r18,Y+0x39
    sbrs r18,1
    rjmp .Lok
    ldd r18,Y+0x3b
    dec r18
    std Y+0x3b,r18
    ldd r18,Y+0x3c
    dec r18
    std Y+0x3c,r18
    tst r18
    brne .Ltick_clock
    call .Lsound
    GUARD
    ACTOR
.Ltick_clock:
    ldd r18,Y+0x3b
    tst r18
    SJNE .Lok
    ldi r18,16
    std Y+0x3b,r18
    ldd r18,Y+0x3a
    dec r18
    std Y+0x3a,r18
    cpi r18,255
    SJNE .Lok
    ldd r18,Y+0x39
    ori r18,4
    std Y+0x39,r18
    rjmp .Lok
.Lsound:
    movw r24,r14
    ldi r20,1
    call spy_effect_start_cd3d
    GUARD
    ACTOR
    ldd r18,Y+0x3a
    ldi r22,lo8(0xed58)
    ldi r23,hi8(0xed58)
    add r22,r18
    adc r23,r1
    call spy_data_read
    std Y+0x3c,r24
    rjmp .Lok
.Lexpire:
    ACTOR
    ldd r18,Y+0x39
    sbrs r18,2
    rjmp .Lok
    ACALL spy_item_discard_85ae
    GUARD
    call .Lmotion
    GUARD
    call .Lclear_room
    GUARD
    ACTOR
    ldd r18,Y+0x39
    andi r18,0xf9
    std Y+0x39,r18
    ACALL spy_item_erase_dfa0
    GUARD
    ACTOR
    std Y+0x2a,r1
    clr r18                /* Source A is zero after STA $2A,X. */
    tst r16
    brne .Lexpire_view
    ldi r18,1
.Lexpire_view:
    ZSET 0xbb,r18
    ZGET r18,0x8b
    tst r18
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x39
    andi r18,0xfd
    std Y+0x39,r18
    ldi r20,0x27
    tst r16
    brne .Lexpire_cap_upper
    DWRITE 0x0561
    rjmp .Lok
.Lexpire_cap_upper:
    DWRITE 0x055d
    rjmp .Lok
.Lmotion:
    ACTOR
    ldd r24,Y+0x25
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    ldi r22,lo8(0xed69)
    ldi r23,hi8(0xed69)
    add r22,r24
    adc r23,r1
    call spy_data_read
    std Y+0x37,r24
    std Y+0x2e,r1
    std Y+0x2f,r1
    std Y+0x30,r1
    rjmp .Lok
.Lleave:
    ACTOR
    ldd r18,Y+0x39
    sbrc r18,0
    rjmp .Lconsume
    ldi r20,0x27
    rcall .Lcap_actor
    SCALL spy_palette_submit_c58e
    GUARD
    call .Lclear_room
    GUARD
    rjmp .Lconsume
.Lcap_actor:
    tst r16
    brne .Lcap_lower
    DWRITE 0x055d
    ret
.Lcap_lower:
    DWRITE 0x0561
    ret
.Lok:
    clr r24
    ret
