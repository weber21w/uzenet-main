/* Resumable options boundaries, directly translated from $E56E..$E5F9.
 * Prepare stops at $E5AB; step executes $E5B0 through the jump back to $E5AB.
 * Caller owns the source $0795 exit check and source-time scheduling.
 * r25:r24=loaded source ZP, r24=status, preserve r2-r17/Y, r1=0.
 */
#include "source_abi.h"
.macro OGFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
.endm
.macro OGUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro OPOLL index
    movw r24,r14
    ldi r20,\index
    call spy_pad_edge_e663
.endm
SPUBLIC spy_options_prepare_e56e,.Lmenu
SPUBLIC spy_options_step_e5b0,.Literation
.section .text.spy_options_boundaries,"ax",@progbits
.Lmenu:
    OGFX 7
    OGUARD
    OGFX 7
    OGUARD
    SCALL spy_ui_base_818a
    OGUARD
    ldi r20,255
    DWRITE 0x057a
    movw r24,r14
    ldi r22,1
    call spy_palette_select_c539
    OGUARD
    ZSET 0xbb,r1
    SCALL spy_options_help_fd3f
    OGUARD
    SCALL spy_options_labels_e5fb
    OGUARD
    OGFX 7
    OGUARD
    OGFX 10
    OGUARD
    OGFX 2
    OGUARD
    clr r20
    DWRITE 0x057a
    SCALL spy_palette_fade_in_febe
    OGUARD
    clr r20
    DWRITE 0x0795
    clr r24
    ret
.Literation:
    OPOLL 2
    OGUARD
    DREAD 0x0793
    tst r24
    breq .Lafter_mode_up
    SCALL spy_mode_up_e6a4
    OGUARD
.Lafter_mode_up:
    OPOLL 3
    OGUARD
    DREAD 0x0794
    tst r24
    breq .Lafter_mode_down
    SCALL spy_mode_down_e6b4
    OGUARD
.Lafter_mode_down:
    SCALL spy_mode_cursor_e6c4
    OGUARD
    SCALL spy_mode_cycle_e6e1
    OGUARD
    OPOLL 0
    OGUARD
    DREAD 0x0791
    tst r24
    breq .Lafter_level_up
    SCALL spy_level_up_e703
    OGUARD
.Lafter_level_up:
    OPOLL 1
    OGUARD
    DREAD 0x0792
    tst r24
    breq .Lafter_level_down
    SCALL spy_level_down_e713
    OGUARD
.Lafter_level_down:
    SCALL spy_level_sprites_e723
    OGUARD
    OGFX 7
    OGUARD
    OPOLL 4
    OGUARD
    clr r24
    ret
