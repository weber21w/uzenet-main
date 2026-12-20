/* Original staged floor transitions $E377..$E56D, native AVR. Keep the
 * separate action request/completion phases and source write/drawing order.
 * r25:r24=loaded ZP, r22=actor $00/$20; raw $E505 takes original A in r20.
 * Return r24=status. Preserve r2-r17/Y; r1=0. Full work/NMI timing is separate.
 */
#include "source_abi.h"
#include "state_access.h"
.macro FPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    mov r17,r20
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
SPUBLIC spy_floors_step_e377,.Lboth
FPUBLIC spy_floor_detect_e38b,.Ldetect
FPUBLIC spy_floor_room_e3d7,.Lroom
FPUBLIC spy_floor_up_gate_e3e2,.Lup_gate
FPUBLIC spy_floor_down_gate_e408,.Ldown_gate
FPUBLIC spy_floor_left_e42d,.Lleft
FPUBLIC spy_floor_right_e439,.Lright
FPUBLIC spy_floor_top_e441,.Ltop
FPUBLIC spy_floor_bottom_e449,.Lbottom
FPUBLIC spy_floor_start_up_e46d,.Lstart_up
FPUBLIC spy_floor_start_down_e483,.Lstart_down
FPUBLIC spy_floor_finish_e4bb,.Lfinish
FPUBLIC spy_floor_up_complete_e4d2,.Lup_complete
FPUBLIC spy_floor_publish_e505,.Lpublish
FPUBLIC spy_floor_down_complete_e542,.Ldown_complete
SPUBLIC spy_floor_redraw_upper_e559,.Lredraw_upper
SPUBLIC spy_floor_redraw_lower_e55f,.Lredraw_lower

.section .text.spy_floor_transitions,"ax",@progbits
.Lboth:
    clr r20
    DWRITE 0x0559
    clr r16
    call .Lactor_step
    GUARD
    ldi r16,32
.Lactor_step:
    call .Ldetect
    GUARD
    rjmp .Lfinish
.Ldetect:
    ACTOR
    ldd r18,Y+0x1d
    andi r18,0x86
    cpi r18,0x80
    SJNE .Lok
    ldd r18,Y+0x33
    andi r18,0x60
    JZERO .Lok
    ldd r18,Y+0x34
    sbrc r18,5
    rjmp .Lok
    call .Lroom
    GUARD
    DREAD 0x057e
    mov r20,r24
    SCALL spy_stair_read_bfd2
    GUARD
    tst r22
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x24
    tst r18
    brne .Ldetect_down
    call .Lup_gate
    rjmp .Ldetect_gate
.Ldetect_down:
    call .Ldown_gate
.Ldetect_gate:
    ZGET r18,0x8c
    tst r18
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x34
    ori r18,0x20
    std Y+0x34,r18
    ldd r18,Y+0x24
    tst r18
    SJNE .Lstart_down
    rjmp .Lstart_up
.Lroom:
    ACALL spy_mechanism_args_edde
    GUARD
    SCALL spy_room_index_c9ae
    ret
.Lup_gate:
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lfalse
    ldd r18,Y+0x1d
    sbrs r18,4
    rjmp .Lfalse
    ldd r24,Y+0x25
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    cpi r24,1
    SJNE .Lfalse
    ldd r18,Y+0x25
    sbrs r18,5
    rjmp .Lfalse
    rjmp .Ltrue
.Ldown_gate:
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lfalse
    call .Lleft
    call .Lright
    call .Ltop
    call .Lbottom
    ZGET r18,0x8c
    andi r18,15
    cpi r18,15
    SJNE .Lfalse
.Ltrue:
    ldi r18,1
    ZSET 0x8c,r18
    rjmp .Lok
.Lfalse:
    ZSET 0x8c,r1
    rjmp .Lok
.Lleft:
    ZSET 0x8c,r1
    ACTOR
    ldd r18,Y+0x1e
    subi r18,120
    SJMI .Lok
    ldi r18,1
    rjmp .Lmask_or
.Lright:
    ACTOR
    ldd r18,Y+0x1e
    subi r18,132
    SJPL .Lok
    ldi r18,2
    rjmp .Lmask_or
.Ltop:
    ACTOR
    ldd r18,Y+0x1f
    subi r18,68
    SJMI .Lok
    ldi r18,4
    rjmp .Lmask_or
.Lbottom:
    ACTOR
    ldd r18,Y+0x1f
    subi r18,76
    SJPL .Lok
    ldi r18,8
.Lmask_or:
    ZGET r19,0x8c
    or r18,r19
    ZSET 0x8c,r18
    rjmp .Lok
.Lstart_up:
    ACTOR
    ldd r18,Y+0x34
    ori r18,8
    std Y+0x34,r18
    ldi r18,128
    std Y+0x1e,r18
    std Y+0x20,r18
    ZSET 0x8c,r16
    ldi r18,3
    ZSET 0x8d,r18
    SCALL spy_action_request_fa47
    ret
.Lstart_down:
    ACTOR
    ldd r18,Y+0x34
    ori r18,16
    std Y+0x34,r18
    SCALL spy_stair_adjacent_bf6c
    GUARD
    ZGET r17,0x0d
    ACALL spy_poison_leave_eee2
    GUARD
    ACTOR
    std Y+0x24,r1
    call .Lpublish
    GUARD
    ACALL spy_poison_enter_edeb
    GUARD
    ACTOR
    ldi r18,128
    std Y+0x1e,r18
    std Y+0x20,r18
    ldi r18,48
    std Y+0x1f,r18
    std Y+0x21,r18
    ZSET 0x8c,r16
    ldi r18,4
    ZSET 0x8d,r18
    SCALL spy_action_request_fa47
    GUARD
    rjmp .Ldirty
.Lfinish:
    ACTOR
    ldd r18,Y+0x34
    andi r18,24
    JZERO .Lok
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    call .Lup_complete
    GUARD
    call .Ldown_complete
    ACTOR
    ldd r18,Y+0x34
    andi r18,0xc7
    std Y+0x34,r18
    rjmp .Lok
.Lup_complete:
    ACTOR
    ldd r18,Y+0x34
    sbrs r18,3
    rjmp .Lok
    SCALL spy_stair_adjacent_bf6c
    GUARD
    ZGET r17,0x0d
    ACALL spy_poison_leave_eee2
    GUARD
    ACTOR
    ldi r18,1
    std Y+0x24,r18
    call .Lpublish
    GUARD
    ACALL spy_poison_enter_edeb
    GUARD
    ACTOR
    ldi r18,128
    std Y+0x1e,r18
    std Y+0x20,r18
    ldi r18,77
    std Y+0x1f,r18
    std Y+0x21,r18
    ldi r18,4
    std Y+0x25,r18
.Ldirty:
    SPY_STATE_PTR r26,r27,0x42a
    add r26,r16
    adc r27,r1
    ld r18,X
    ori r18,1
    st X,r18
    rjmp .Lok
.Lpublish:
    tst r17
    breq .Lpublish_separate
    ldi r18,1
    tst r16
    breq .Lpublish_shared_view
    ldi r18,2
.Lpublish_shared_view:
    ZSET 0x8b,r18
    mov r18,r16
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    ZSET 0xbb,r18
    ACALL spy_view_join_cc4b
    GUARD
    rjmp .Lpublish_finish
.Lpublish_separate:
    ZSET 0x8b,r1
    ZSET 0xbb,r16
    SCALL spy_room_draw_ca89
    GUARD
    SCALL spy_player_palettes_c5d3
    GUARD
.Lpublish_finish:
    ZSET 0xbb,r16
    SCALL spy_view_reconcile_cc62
    GUARD
    ldi r20,255
    DWRITE 0x0559
    rjmp .Lok
.Ldown_complete:
    ACTOR
    ldd r18,Y+0x34
    sbrs r18,4
    rjmp .Lok
    ldi r18,128
    std Y+0x1e,r18
    std Y+0x20,r18
    ldi r18,68
    std Y+0x1f,r18
    std Y+0x21,r18
    ldi r18,4
    std Y+0x25,r18
    rjmp .Lok
.Lredraw_upper:
    ZSET 0x8c,r1
    rjmp .Lredraw
.Lredraw_lower:
    ldi r18,1
    ZSET 0x8c,r18
.Lredraw:
    SCALL spy_player_palettes_c5d3
    GUARD
    ZGET r18,0x8c
    ZSET 0xbb,r18
    SCALL spy_room_draw_ca89
    ret
.Lok:
    clr r24
    ret
