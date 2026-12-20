/* Original $9A9A..$9AF7 tail, native AVR work-stage control.
 * r25:r24=loaded ZP. r24=status; r22=0 resumes at source $9A52,
 * r22=1 returns from the original loop. This is not a frame boundary.
 * Original graphics/controller callbacks and unbounded pause polls retained.
 * Production source-work/NMI/audio scheduling remains unfinished.
 */
#include "source_abi.h"
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro GFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
    GUARD
.endm
SPUBLIC spy_gameplay_control_9a9a,.Lcontrol
SPUBLIC spy_gameplay_pause_9aa2,.Lpause
SPUBLIC spy_gameplay_ending_9ace,.Lending
SPUBLIC spy_gameplay_quit_9af3,.Lquit
.section .text.spy_gameplay_control,"ax",@progbits
.Lcontrol:
    ZGET r18,0x1d
    ZGET r19,0x3d
    or r18,r19
    sbrc r18,3
    rjmp .Lending
.Lpause:
    call .Ledge
    GUARD
    tst r22
    breq .Lcheck
    ZGET r18,0xd3
    andi r18,0xf0
    ZSET 0xd3,r18
    clr r20
    SCALL spy_effect_start_cd3d
    GUARD
.Lpoll:
    ZGET r18,0xe2
    tst r18
    SJNE .Lquit
    call .Ledge
    GUARD
    tst r22
    breq .Lpoll
    clr r20
    SCALL spy_effect_start_cd3d
    GUARD
    clr r20
    SCALL spy_music_start_cd33
    GUARD
.Lcheck:
    ZGET r18,0x9c
    tst r18
    brne .Lreturn
    clr r22
    clr r24
    ret
.Lending:
    GFX 7
    GFX 7
    SCALL spy_ending_e7f1
    GUARD
    ZGET r18,0xe2
    tst r18
    brne .Lreturn
    SCALL spy_ending_button_fdc0
    GUARD
    GFX 2
.Lending_poll:
    GFX 10
    ZGET r18,9
    ZGET r19,0x0a
    or r18,r19
    breq .Lending_poll
.Lreturn:
    ldi r22,1
    clr r24
    ret
.Lquit:
    ldi r18,0x80
    ZSET 0x9c,r18
    rjmp .Lreturn
.Ledge:
    ldi r20,4
    SCALL spy_pad_edge_e663
    ret
