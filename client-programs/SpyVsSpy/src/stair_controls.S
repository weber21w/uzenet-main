/* Original stair interaction $BE1B..$BF86, native AVR. These routines
 * toggle the original packed stair state and redraw current/opposite floors
 * in source order. They do not yet integrate floor animation or main-loop time.
 * r25:r24=loaded ZP, r22=actor $00/$20. Return r24=status. Preserve r2-r17/Y.
 */
#include "source_abi.h"
.macro STPUBLIC name,target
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
SPUBLIC spy_stairs_use_be1b,.Lboth
STPUBLIC spy_stair_use_be22,.Luse
STPUBLIC spy_stair_upper_be41,.Lupper
STPUBLIC spy_stair_lower_bee7,.Llower
STPUBLIC spy_stair_dirty_clear_be5e,.Ldirty_clear
STPUBLIC spy_stair_mark_be65,.Lmark
STPUBLIC spy_stair_index_toggle_be6c,.Lindex_toggle
STPUBLIC spy_stair_draw_upper_be7f,.Ldraw_upper
STPUBLIC spy_stair_draw_lower_bf04,.Ldraw_lower
STPUBLIC spy_stair_other_lower_beb3,.Lother_lower
STPUBLIC spy_stair_other_upper_bf38,.Lother_upper
STPUBLIC spy_mechanism_args_edde,.Largs

.section .text.spy_stair_controls,"ax",@progbits
.Lboth:
    clr r16
    call .Luse
    GUARD
    ldi r16,32
.Luse:
    ACTOR
    ldd r18,Y+0x1d
    andi r18,0x86
    cpi r18,0x80
    SJNE .Lok
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    ldd r18,Y+0x24
    tst r18
    breq .Lupper
    rjmp .Llower
.Lupper:
    ACTOR
    ldd r18,Y+0x33
    sbrs r18,5
    rjmp .Lok
    call .Ldirty_clear
    call .Lmark
    call .Lindex_toggle
    GUARD
    call .Ldraw_upper
    GUARD
    SCALL spy_stair_adjacent_bf6c
    GUARD
    ZGET r18,0x0d
    tst r18
    JZERO .Lok
    rjmp .Lother_lower
.Llower:
    ACTOR
    ldd r18,Y+0x33
    sbrs r18,6
    rjmp .Lok
    call .Ldirty_clear
    call .Lmark
    call .Lindex_toggle
    GUARD
    call .Ldraw_lower
    GUARD
    SCALL spy_stair_adjacent_bf6c
    GUARD
    ZGET r18,0x0d
    tst r18
    JZERO .Lok
    rjmp .Lother_upper
.Ldirty_clear:
    ACTOR
    ldd r18,Y+0x26
    andi r18,0xfe
    std Y+0x26,r18
    rjmp .Lok
.Lmark:
    ACTOR
    ldd r18,Y+0x1d
    ori r18,0x10
    std Y+0x1d,r18
    rjmp .Lok
.Largs:
    ACTOR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    rjmp .Lok
.Lindex_toggle:
    call .Largs
    SCALL spy_room_index_c9ae
    GUARD
    DREAD 0x057e
    ZSET 0x0d,r24
    SCALL spy_stair_toggle_bf87
    ret
.Ldraw_upper:
    clr r17
    rjmp .Ldraw_current
.Ldraw_lower:
    ldi r17,1
.Ldraw_current:
    DREAD 0x057e
    mov r20,r24
    push r17
    SCALL spy_stair_read_bfd2
    pop r17
    GUARD
    /* $8C is the returned source boolean. Upper uses 14/30, lower 15/31. */
    ldi r20,14
    add r20,r17
    tst r22
    brne .Lcurrent_command
    subi r20,lo8(-16)
.Lcurrent_command:
    DWRITE 0x057b
    ldi r22,lo8(0xbe15)
    ldi r23,hi8(0xbe15)
    tst r16
    breq .Lview_table
    subi r22,lo8(-3)
    sbci r23,hi8(-3)
.Lview_table:
    ZGET r18,0x8b
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0xbb,r24
    SCALL spy_room_object_c6e4
    ret
.Lother_lower:
    ldi r17,1
    rjmp .Ldraw_other
.Lother_upper:
    clr r17
.Ldraw_other:
    ZGET r18,0x2a             /* source reads the other actor's $2A */
    tst r16
    brne .Lother_item
    ZGET r18,0x4a
.Lother_item:
    cpi r18,13
    breq .Lok
    ldi r20,14
    add r20,r17
    ZGET r18,0x8c
    tst r18
    brne .Lother_command
    subi r20,lo8(-16)
.Lother_command:
    DWRITE 0x057b
    ldi r18,1
    tst r16
    breq .Lother_view
    clr r18
.Lother_view:
    ZSET 0xbb,r18
    SCALL spy_room_object_c6e4
    ret
.Lok:
    clr r24
    ret
