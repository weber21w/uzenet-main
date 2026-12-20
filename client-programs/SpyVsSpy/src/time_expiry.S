/* Original time-expiry flow $EFE6..$F13B, native AVR.
 * r25:r24=loaded ZP, actor r22=$00/$20; status r24.
 * Preserve r2-r17/Y/r1=0. Graphics use explicit video-only boundaries.
 *
 * Required spy_work_instruction callback (no production binding yet):
 * r15:r14=loaded ZP, r23:r22=original instruction PC, r20=source cycles,
 * r24=source A after that instruction. Return r24=status; preserve
 * r2-r17/Y/Z and r1=0. May advance source-time/NMI state between instructions.
 * $F11D executes native loops and every source scratch write, not ROM opcodes.
 */
#include "source_abi.h"
.macro TPUBLIC name,target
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
SPUBLIC spy_expiry_both_efe6,.Lboth
TPUBLIC spy_expiry_mark_effd,.Lmark
TPUBLIC spy_expiry_remove_f020,.Lremove
TPUBLIC spy_expiry_tick_f064,.Ltick
TPUBLIC spy_expiry_mode_f08f,.Lmode
TPUBLIC spy_expiry_end_f09a,.Lend
SPUBLIC spy_expiry_finish_f0a6,.Lfinish
TPUBLIC spy_expiry_caption_f0ab,.Lcaption
TPUBLIC spy_expiry_other_done_f0e3,.Lother_done
TPUBLIC spy_expiry_end_caption_f0f9,.Lend_caption
SPUBLIC spy_expiry_delay_f11d,.Ldelay

.section .text.spy_time_expiry,"ax",@progbits
.Lboth:
    clr r16
    call .Lactor
    GUARD
    ldi r16,32
.Lactor:
    call .Lmark
    GUARD
    call .Lremove
    GUARD
    rjmp .Ltick
.Lmark:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,2
    rjmp .Lok
    ldd r18,Y+0x39
    sbrc r18,3
    rjmp .Lok
    ori r18,8
    std Y+0x39,r18
    sbrc r18,6
    rjmp .Lok
    std Y+0x2b,r1
    ACALL spy_item_discard_85ae
    GUARD
    ACALL spy_poison_motion_eec9
    ret
.Lremove:
    ACTOR
    ldd r18,Y+0x39
    sbrc r18,4
    rjmp .Lok
    sbrs r18,3
    rjmp .Lok
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldd r18,Y+0x1d
    andi r18,0x7f
    std Y+0x1d,r18
    ldi r18,255
    std Y+0x22,r18
    std Y+0x23,r18
    std Y+0x24,r18
    ldd r18,Y+0x39
    ori r18,0x10
    std Y+0x39,r18
    ZSET 0xbb,r16
    SCALL spy_death_split_view_e304
    GUARD
    ZGET r18,0xbb
    tst r18
    brne .Lremove_lower
    SCALL spy_hud_clear_upper_82aa
    rjmp .Lremove_hud_done
.Lremove_lower:
    SCALL spy_hud_clear_lower_82a3
.Lremove_hud_done:
    GUARD
    call .Lcaption
    GUARD
    ACTOR
    ldi r18,255
    std Y+0x3a,r18
    rjmp .Lok
.Ltick:
    ACTOR
    ldd r18,Y+0x39
    sbrc r18,5
    rjmp .Lok
    sbrs r18,4
    rjmp .Lok
    ldd r18,Y+0x3a
    dec r18
    std Y+0x3a,r18
    tst r18
    SJNE .Lok
    ZGET r18,0xe2
    cpi r18,255
    breq .Ltick_other
    call .Lmode
    GUARD
.Ltick_other:
    call .Lother_done
    GUARD
    ZGET r18,0x9c
    cpi r18,255
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x39
    ori r18,0x20
    std Y+0x39,r18
    rjmp .Lok
.Lmode:
    DREAD 0x07af
    cpi r24,2
    JZERO .Lok
.Lend:
    ACTOR
    ldd r18,Y+0x1d
    sbrc r18,0
    rjmp .Lok
    call .Lend_caption
    GUARD
    SCALL spy_expiry_delay_f11d
    GUARD
.Lfinish:
    ldi r18,255
    ZSET 0x9c,r18
    rjmp .Lok
.Lcaption:
    tst r16
    brne .Lcaption_lower
    SCALL spy_view_clear_upper_826d
    GUARD
    ldi r18,3
    rjmp .Lcaption_position
.Lcaption_lower:
    SCALL spy_view_clear_lower_8274
    GUARD
    ldi r18,16
.Lcaption_position:
    ZSET 0x8c,r18
    ldi r18,0xef
    ZSET 0x70,r18
    ldi r18,0xd4
    ZSET 0x6f,r18
    ldi r18,2
    ZSET 0x6e,r18
    ZGET r18,0x8c
    ZSET 0x6d,r18
    ldi r18,9
    ZSET 0x6c,r18
    rjmp .Ltext
.Lother_done:
    ZGET r18,0x39
    ZGET r19,0x59
    or r18,r19
    sbrs r18,5
    rjmp .Lok
    call .Lend_caption
    GUARD
    ZGET r18,0x8c
    inc r18
    ZSET 0x8c,r18
    inc r18
    ZSET 0x8c,r18
    SCALL spy_expiry_delay_f11d
    GUARD
    rjmp .Lfinish
.Lend_caption:
    ldi r18,7
    tst r16
    breq .Lend_caption_position
    ldi r18,20
.Lend_caption_position:
    ZSET 0x8c,r18
    ldi r18,0xef
    ZSET 0x70,r18
    ldi r18,0xde
    ZSET 0x6f,r18
    ldi r18,2
    ZSET 0x6e,r18
    ZGET r18,0x8c
    ZSET 0x6d,r18
    ldi r18,10
    ZSET 0x6c,r18
.Ltext:
    movw r24,r14
    ldi r22,14
    call spy_gfx_service_8f37
    ret
.Lok:
    clr r24
    ret

/* Callback after each original instruction, including taken/not-taken
 * branch costs and RTS. Source A is retained in saved r17 across callbacks.
 * Other translated routines still need source-work accounting integration. */
.macro WORK pc,cycles
    ldi r22,lo8(\pc)
    ldi r23,hi8(\pc)
    ldi r20,\cycles
    mov r24,r17
    call spy_work_instruction
    GUARD
.endm
.section .text.spy_time_expiry_delay,"ax",@progbits
.Ldelay:
    ldi r17,7
    WORK 0xf11d,2
    ZSET 0x8e,r17
    WORK 0xf11f,3
.Ldelay_outer:
    ldi r17,255
    WORK 0xf121,2
    ZSET 0x8d,r17
    WORK 0xf123,3
.Ldelay_middle:
    ldi r17,255
    WORK 0xf125,2
    ZSET 0x8c,r17
    WORK 0xf127,3
.Ldelay_inner:
    ZGET r18,0x8c
    dec r18
    ZSET 0x8c,r18
    WORK 0xf129,5
    ZGET r17,0x8c
    WORK 0xf12b,3
    tst r17
    breq .Ldelay_inner_done
    WORK 0xf12d,3
    rjmp .Ldelay_inner
.Ldelay_inner_done:
    WORK 0xf12d,2
    ZGET r18,0x8d
    dec r18
    ZSET 0x8d,r18
    WORK 0xf12f,5
    ZGET r17,0x8d
    WORK 0xf131,3
    tst r17
    breq .Ldelay_middle_done
    WORK 0xf133,3
    rjmp .Ldelay_middle
.Ldelay_middle_done:
    WORK 0xf133,2
    ZGET r18,0x8e
    dec r18
    ZSET 0x8e,r18
    WORK 0xf135,5
    ZGET r17,0x8e
    WORK 0xf137,3
    tst r17
    breq .Ldelay_outer_done
    WORK 0xf139,3
    rjmp .Ldelay_outer
.Ldelay_outer_done:
    WORK 0xf139,2
    WORK 0xf13b,6
    clr r24
    ret
