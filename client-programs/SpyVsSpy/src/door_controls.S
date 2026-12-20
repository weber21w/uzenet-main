/* Original door-use, lock reactions and lock placement, native AVR.
 * r25:r24=loaded ZP, r22=actor $00/$20, raw $8C90 takes source Y in r20.
 * Return r24=status; $8C90 returns source A in r22. Preserve r2-r17/Y/r1=0.
 * Draw calls, source state writes and pad-refresh order match the original.
 * Source-work/NMI scheduling and full gameplay integration remain separate.
 */
#include "source_abi.h"
.macro DPUBLIC name,target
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
SPUBLIC spy_doors_use_8be2,.Ldoors_both
DPUBLIC spy_door_use_8bed,.Ldoor_use
DPUBLIC spy_door_dirty_clear_8c2b,.Ldirty_clear
DPUBLIC spy_door_flip_actor_8c32,.Lflip_actor
DPUBLIC spy_door_draw_actor_8c46,.Ldraw_actor
DPUBLIC spy_door_view_8c90,.Lview_query
DPUBLIC spy_door_draw_other_8ca6,.Ldraw_other
SPUBLIC spy_door_opposite_8cc5,.Lopposite
SPUBLIC spy_locks_place_ef66,.Llocks_both
DPUBLIC spy_lock_place_ef6d,.Llock_place
DPUBLIC spy_lock_react_e0c8,.Lreact
DPUBLIC spy_lock_key_e0e2,.Lkey
DPUBLIC spy_lock_action_args_e0f5,.Lreaction_args
SPUBLIC spy_lock_trap_e110,.Llock_trap
SPUBLIC spy_lock_switch_e113,.Llock_switch

.section .text.spy_door_controls,"ax",@progbits
.Ldoors_both:
    clr r16
    call .Ldoor_use
    GUARD
    ldi r16,32
    call .Ldoor_use
    ret
.Ldoor_use:
    ACTOR
    ldd r18,Y+0x1d
    andi r18,0x86
    cpi r18,0x80
    SJNE .Lok
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    ldd r18,Y+0x33
    andi r18,0x1e
    JZERO .Lok
    call .Ldirty_clear
    ACTOR
    ldd r18,Y+0x1d
    sbrc r18,4
    rjmp .Lok
    ldd r18,Y+0x33
    ZSET 0x0d,r18
    ACALL spy_object_facing_98f5
    GUARD
    call .Lflip_actor
    GUARD
    call .Ldraw_actor
    GUARD
    ZSET 0x0d,r16
    SCALL spy_room_adjacent_8d6e
    GUARD
    ZGET r18,0x0d
    tst r18
    breq .Ldoor_react
    ZGET r18,0x8b
    tst r18
    brne .Ldoor_react
    call .Ldraw_other
    GUARD
.Ldoor_react:
    call .Lreact
    ret
.Ldirty_clear:
    ACTOR
    ldd r18,Y+0x26
    andi r18,0xfe
    std Y+0x26,r18
    rjmp .Lok
.Largs:
    ACTOR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    ldd r18,Y+0x25
    ZSET 0x11,r18
    ret
.Ldirection:
    ACTOR
    ldd r24,Y+0x25
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    ret
.Lflip_actor:
    call .Largs
    SCALL spy_door_toggle_8cff
    ret
.Ldraw_actor:
    call .Largs
    SCALL spy_room_edge_c9cb
    GUARD
    SCALL spy_room_door_8d3d
    GUARD
    ZSET 0x0d,r22
    call .Ldirection
    ldi r22,lo8(0x8bd8)
    ldi r23,hi8(0x8bd8)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x0e,r24
    ZGET r18,0x0d
    tst r18
    brne .Ldraw_command
    ZGET r18,0x0e
    subi r18,lo8(-16)
    ZSET 0x0e,r18
.Ldraw_command:
    ZGET r20,0x0e
    DWRITE 0x057b
    ZSET 0x17,r20
    ZGET r17,0x8b
    call .Lview_query
    GUARD
    ZSET 0xbb,r22
    SCALL spy_room_object_c6e4
    ret
.Lview_query:
    ldi r22,lo8(0x8bdc)
    ldi r23,hi8(0x8bdc)
    tst r16
    breq .Lview_address
    subi r22,lo8(-3)
    sbci r23,hi8(-3)
.Lview_address:
    add r22,r17
    adc r23,r1
    call spy_data_read
    mov r22,r24
    rjmp .Lok
.Ldraw_other:
    push r16
    tst r16
    brne .Lother_upper
    ldi r16,32
    rjmp .Lother_ready
.Lother_upper:
    clr r16
.Lother_ready:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,13
    brne .Lother_command
    ACALL spy_map_leave_87ef
    tst r24
    brne .Lother_return
.Lother_command:
    ZGET r18,0x17
    andi r18,0xf0
    ZSET 0x1b,r18
    call .Lopposite
    ZSET 0xbb,r16             /* Source stores raw actor X, including $20. */
    SCALL spy_room_object_c6e4
.Lother_return:
    pop r16
    ret
.Lopposite:
    ZGET r18,0x17
    andi r18,15
    cpi r18,10
    breq .Lopposite_11
    cpi r18,11
    breq .Lopposite_10
    cpi r18,12
    breq .Lopposite_13
    cpi r18,13
    SJNE .Lok
    ldi r18,12
    rjmp .Lopposite_store
.Lopposite_11:
    ldi r18,11
    rjmp .Lopposite_store
.Lopposite_10:
    ldi r18,10
    rjmp .Lopposite_store
.Lopposite_13:
    ldi r18,13
.Lopposite_store:
    ZSET 0x1c,r18
    ZGET r19,0x1b
    add r18,r19
    mov r20,r18
    DWRITE 0x057b
    rjmp .Lok

.Llocks_both:
    clr r16
    call .Llock_place
    GUARD
    ldi r16,32
.Llock_place:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,11
    SJNE .Lok
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    ldd r18,Y+0x33
    andi r18,0x1e
    JZERO .Lok
    call .Largs
    SCALL spy_room_edge_c9cb
    GUARD
    SCALL spy_room_door_8d3d
    GUARD
    tst r22
    SJNE .Lok
    SCALL spy_room_lock_8d44
    GUARD
    tst r22
    SJNE .Lok
    call .Ldirty_clear
    ACTOR
    std Y+0x2a,r1
    SCALL spy_lock_toggle_8d1d
    GUARD
    ZSET 0x0d,r16
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldi r18,2
    std Y+0x37,r18
    rjmp .Lok
.Lreact:
    SCALL spy_room_lock_8d44
    GUARD
    tst r22
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,8
    breq .Lkey
    call .Lreaction_args
    ACALL spy_item_discard_85ae
    GUARD
    ZSET 0x8c,r16
    call .Llock_trap
    ret
.Lkey:
    call .Llock_switch
    GUARD
    ldi r18,0
    tst r16
    breq .Lkey_view
    ldi r18,1
.Lkey_view:
    ZSET 0xbb,r18
    ZSET 0x8c,r16
    SCALL spy_action_two_e33b
    ret
.Lreaction_args:
    call .Ldirection
    ldi r22,lo8(0xe0c4)
    ldi r23,hi8(0xe0c4)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x8d,r24
    ldi r18,1
    tst r16
    breq .Lreaction_view
    clr r18
.Lreaction_view:
    ZSET 0xbb,r18
    rjmp .Lok
.Llock_trap:
    SCALL spy_action_request_fa47
    GUARD
.Llock_switch:
    SCALL spy_lock_toggle_8d1d
    ret
.Lok:
    clr r24
    ret
