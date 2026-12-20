/* Original room/view transition orchestration, native AVR. r25:r24=loaded
 * source ZP, actor entries r22=$00/$20. Return r24=status; preserve r2-r17/Y.
 * Source work/NMI scheduling and the complete main loop remain separate work.
 */
#include "source_abi.h"
#include "state_access.h"
.macro RPUBLIC name,target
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
.macro PAGE4_SET offset,reg
    SPY_STATE_PTR r26,r27,0x400+(\offset)
    add r26,r16
    adc r27,r1
    st X,\reg
.endm
RPUBLIC spy_inventory_transition_857e,.Linventory_both
RPUBLIC spy_inventory_keep_case_858d,.Linventory_actor
RPUBLIC spy_room_shared_enter_cc46,.Lshared_enter
RPUBLIC spy_view_join_cc4b,.Ljoin
SPUBLIC spy_view_reconcile_cc62,.Lreconcile
SPUBLIC spy_view_toggle_cc77,.Ltoggle
SPUBLIC spy_rooms_step_9877,.Lrooms
RPUBLIC spy_room_step_9882,.Lstep
RPUBLIC spy_room_separate_98cf,.Lseparate
RPUBLIC spy_room_shared_98dd,.Lshared
SPUBLIC spy_transition_stage_9b19,.Lstage

.section .text.spy_room_transitions,"ax",@progbits
.Linventory_both:
    push r16
    clr r16
    call .Linventory_actor
    tst r24
    brne .Linventory_return
    ldi r16,32
    call .Linventory_actor
.Linventory_return:
    pop r16
    ret
.Linventory_actor:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,1
    JZERO .Lok
    ACALL spy_item_discard_85ae
    ret
.Lshared_enter:
    ACALL spy_room_cross_cc84
    GUARD
    ZSET 0xbb,r16
.Ljoin:
    call .Linventory_both
    GUARD
    push r16
    tst r16
    brne .Ljoin_upper
    ldi r16,32
    rjmp .Ljoin_other
.Ljoin_upper:
    clr r16
.Ljoin_other:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,13
    brne .Ljoin_restore
    ACALL spy_map_leave_87ef
    tst r24
    brne .Ljoin_failed
.Ljoin_restore:
    pop r16
    ACALL spy_room_stair_anim_cce4
    ret
.Ljoin_failed:
    pop r16
    ret
.Lreconcile:
    ZGET r18,0xbe
    ZGET r19,0x8b
    cp r18,r19
    JZERO .Lok
    tst r19
    brne .Lremember_view
    call .Ltoggle
    SCALL spy_room_draw_ca89
    GUARD
.Lremember_view:
    ZGET r18,0x8b
    ZSET 0xbe,r18
    rjmp .Lok
.Ltoggle:
    ZGET r18,0xbb
    tst r18
    ldi r18,0
    brne .Ltoggle_store
    ldi r18,1
.Ltoggle_store:
    ZSET 0xbb,r18
    rjmp .Lok
.Lrooms:
    clr r16
    call .Lstep
    GUARD
    ldi r16,32
    call .Lstep
    ret
.Lstep:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,4
    rjmp .Lreconcile
    ldd r18,Y+0x33
    andi r18,0x1e
    JZERO .Lreconcile
    ZSET 0x0d,r18
    ACALL spy_object_facing_98f5
    GUARD
    ACALL spy_player_args_9933
    GUARD
    SCALL spy_room_edge_c9cb
    GUARD
    SCALL spy_room_door_8d3d
    GUARD
    tst r22
    JZERO .Lreconcile
    ACTOR
    SPY_STATE_PTR r26,r27,0x42a
    add r26,r16
    adc r27,r1
    ld r18,X
    ori r18,1
    st X,r18
    ldd r18,Y+0x22
    PAGE4_SET 0x18,r18
    ldd r18,Y+0x23
    PAGE4_SET 0x19,r18
    ZSET 0x0d,r16
    SCALL spy_room_adjacent_8d6e
    GUARD
    ZGET r18,0x0d
    tst r18
    brne .Lstep_shared
    call .Lseparate
    GUARD
    ZSET 0x8b,r1
    rjmp .Lreconcile
.Lstep_shared:
    call .Lshared
    GUARD
    rjmp .Lreconcile
.Lseparate:
    ACALL spy_poison_leave_eee2
    GUARD
    ACALL spy_enter_room_cc37
    GUARD
    ACALL spy_poison_enter_edeb
    ret
.Lshared:
    ldi r18,1
    tst r16
    breq .Lshared_view
    ldi r18,2
.Lshared_view:
    ZSET 0x8b,r18
    ACALL spy_poison_leave_eee2
    GUARD
    call .Lshared_enter
    GUARD
    ACALL spy_poison_enter_edeb
    ret
.Lstage:
    SCALL spy_floors_step_e377
    GUARD
    DREAD 0x0559
    tst r24
    SJNE .Lok
    call .Lrooms
    ret
.Lok:
    clr r24
    ret
