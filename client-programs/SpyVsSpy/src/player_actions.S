/* Original action-button edges, held-item cleanup and full $9AF8 input stage.
 * r25:r24=loaded source ZP, r22=actor $00/$20; raw $86E9/$8744/$85C0 also
 * take original command A in r20. Return r24=status; preserve r2-r17/Y, r1=0.
 * Source data, drawing, fades and wait/input services use native routines.
 * This is a main-loop stage, not a complete gameplay or source-time scheduler.
 */
#include "source_abi.h"
#include "state_access.h"
.macro APUBLIC name,target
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
.macro JZERO target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro ACALL name
    movw r24,r14
    mov r22,r16
    call \name
.endm
SPUBLIC spy_player_inputs_9af8,.Linputs
SPUBLIC spy_primary_both_86da,.Lprimary_both
APUBLIC spy_primary_86e9,.Lprimary
APUBLIC spy_primary_press_8718,.Lprimary_press
APUBLIC spy_drop_mark_8722,.Ldrop_mark
SPUBLIC spy_secondary_both_8739,.Lsecondary_both
APUBLIC spy_secondary_8744,.Lsecondary
APUBLIC spy_secondary_press_877c,.Lsecondary_press
APUBLIC spy_item_select_8792,.Lselect
APUBLIC spy_item_cycle_87c1,.Lcycle
SPUBLIC spy_items_cleanup_8594,.Lcleanup_both
APUBLIC spy_item_cleanup_859b,.Lcleanup
APUBLIC spy_item_discard_85ae,.Ldiscard
APUBLIC spy_item_discard_kind_85c0,.Ldiscard_kind
APUBLIC spy_item_hud_clear_dd71,.Lhud_clear

.section .text.spy_player_actions,"ax",@progbits
.Linputs:                       /* Exact original $9AF8..$9B07 call order. */
    SCALL spy_scripts_8e38
    GUARD
    SCALL spy_input_e050
    GUARD
    call .Lprimary_both
    GUARD
    call .Lsecondary_both
    GUARD
    SCALL spy_motion_inhibit_a5ea
    ret
.Lprimary_both:
    clr r16
    ZGET r17,0xe6
    call .Lprimary
    GUARD
    ldi r16,32
    ZGET r17,0xe7
.Lprimary:                      /* $86E9: preserve scratch $0D even if gated. */
    ZSET 0x0d,r17
    ACTOR
    ldd r18,Y+0x25
    sbrs r18,7
    rjmp .Lok
    ldd r18,Y+0x1d
    andi r18,0x98
    cpi r18,0x80
    SJNE .Lok
    ldd r18,Y+0x1d
    sbrs r18,6
    rjmp .Lprimary_press
    ZGET r18,0x0d
    sbrc r18,7
    rjmp .Lok
    ldd r18,Y+0x1d
    andi r18,0xbf
    std Y+0x1d,r18
    ldd r18,Y+0x25
    andi r18,0x7f
    std Y+0x25,r18
    rjmp .Lok
.Lprimary_press:
    call .Ldrop_mark
    GUARD
    ACTOR
    ldd r18,Y+0x1d
    ori r18,0x40
    std Y+0x1d,r18
    rjmp .Lok
.Ldrop_mark:
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,13
    JZERO .Lleave_map
    ldd r18,Y+0x25
    andi r18,0xdf
    std Y+0x25,r18
    ldd r18,Y+0x26
    ori r18,1
    std Y+0x26,r18
    rjmp .Lok
.Lleave_map:
    ACALL spy_map_leave_87ef
    ret
.Lsecondary_both:
    clr r16
    ZGET r17,0xe6
    call .Lsecondary
    GUARD
    ldi r16,32
    ZGET r17,0xe7
.Lsecondary:
    ZSET 0x0d,r17
    ACTOR
    ldd r18,Y+0x25
    sbrs r18,6
    rjmp .Lsecondary_gate
    ldd r18,Y+0x1d
    andi r18,0x98
    cpi r18,0x80
    brne .Lsecondary_gate
    ldd r18,Y+0x1d
    sbrs r18,5
    rjmp .Lsecondary_press
    ZGET r18,0x0d
    sbrc r18,6
    rjmp .Lok
    ldd r18,Y+0x1d
    andi r18,0xdf
    std Y+0x1d,r18
    ldd r18,Y+0x25
    andi r18,0xbf
    std Y+0x25,r18
    rjmp .Lok
.Lsecondary_gate:
    SPY_STATE_PTR r26,r27,0x422
    add r26,r16
    adc r27,r1
    ld r18,X
    andi r18,0x80
    st X,r18
    rjmp .Lok
.Lsecondary_press:
    ACTOR
    ldd r18,Y+0x25
    andi r18,0xdf
    std Y+0x25,r18
    ldd r18,Y+0x26
    ori r18,2
    std Y+0x26,r18
    call .Lselect
    GUARD
    ACTOR
    ldd r18,Y+0x1d
    ori r18,0x20
    std Y+0x1d,r18
    rjmp .Lok
.Lselect:
    ZGET r18,0x8b
    tst r18
    brne .Lshared_select
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldd r17,Y+0x2a
    tst r17
    breq .Lselect_first
    cpi r17,9
    brsh .Lcycle
    call .Ldiscard_kind
    GUARD
.Lselect_first:
    ACTOR
    ldi r18,9
    std Y+0x2a,r18
    rjmp .Lok
.Lshared_select:
    SPY_STATE_PTR r26,r27,0x422
    add r26,r16
    adc r27,r1
    ld r18,X
    tst r18
    SJNE .Lok
    ACTOR
    ldd r18,Y+0x26
    sbrc r18,0
    rjmp .Lok
    ldi r18,1
    st X,r18
    rjmp .Lok
.Lcycle:
    ACTOR
    ldd r18,Y+0x34
    sbrc r18,5
    rjmp .Lok
    movw r24,r14
    ldi r20,1
    call spy_effect_start_cd3d
    GUARD
    ACTOR
    ldd r18,Y+0x2a
    inc r18
    std Y+0x2a,r18
    cpi r18,13
    breq .Lenter_map
    cpi r18,14
    JZERO .Lleave_map
    rjmp .Lok
.Lenter_map:
    ACALL spy_map_enter_87d9
    ret
.Lcleanup_both:
    clr r16
    call .Lcleanup
    GUARD
    ldi r16,32
.Lcleanup:
    ACTOR
    ldd r18,Y+0x26
    andi r18,1
    JZERO .Lok
    /* Source $85A1 ANDs the already-masked value: clear the entire byte. */
    std Y+0x26,r1
    ldd r18,Y+0x2a
    cpi r18,7
    brsh .Lcleanup_discard
    rjmp .Lok
.Lcleanup_discard:
.Ldiscard:
    ACTOR
    ldd r17,Y+0x2a
    tst r17
    JZERO .Lok
    cpi r17,13
    brne .Ldiscard_kind
    ZGET r17,0xbb
    ACALL spy_map_leave_87ef
    ZSET 0xbb,r17
    ret
.Ldiscard_kind:
    cpi r17,6
    brsh .Ldiscard_clear
    ACTOR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    SCALL spy_room_index_c9ae
    GUARD
    ACTOR
    ldd r18,Y+0x2a
    ZSET 0x0d,r18
    DREAD 0x057e
    ZSET 0x0e,r24
    SCALL spy_item_drop_85ea
    GUARD
    call .Lhud_clear
    GUARD
.Ldiscard_clear:
    ACTOR
    std Y+0x2a,r1
.Lok:
    clr r24
    ret
.Lhud_clear:
    tst r16
    brne .Lhud_lower
    SCALL spy_hud_clear_upper_82aa
    rjmp .Lhud_wait
.Lhud_lower:
    SCALL spy_hud_clear_lower_82a3
.Lhud_wait:
    GUARD
    ZGET r18,7
    tst r18
    JZERO .Lok
    call spy_gfx_wait
    rjmp .Lhud_wait
