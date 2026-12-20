/* Original $9A43..$9A99 orchestration and $9A9A..$9AF7 continuation.
 * Native AVR; r25:r24=loaded ZP, r24=status. Preserve r2-r17/Y/r1=0.
 * begin stops before source $9A52. iteration performs one work pass and
 * returns r22=0 for $9A52, 1 for the original loop return. Neither is a frame.
 * loop retains the original unbounded repeat until its control tail returns.
 * Requires production source-work/device I/O bindings, not supplied here.
 */
#include "source_abi.h"
.macro GUARD
    tst r24
    breq .Lgood\@
    ret
.Lgood\@:
.endm
.macro STAGE name
    SCALL \name
    GUARD
.endm
.macro GFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
    GUARD
.endm
SPUBLIC spy_gameplay_loop_9a43,.Lloop
SPUBLIC spy_gameplay_begin_9a43,.Lbegin
SPUBLIC spy_gameplay_iteration_9a52,.Literation

.section .text.spy_gameplay_loop,"ax",@progbits
.Lloop:
    call .Lbegin
    GUARD
.Lrepeat:
    call .Literation
    GUARD
    tst r22
    breq .Lrepeat
    ret
.Lbegin:
    ZGET r18,0xd3
    andi r18,0xf0
    ZSET 0xd3,r18
    STAGE spy_ai_objectives_fae8
    ZSET 0x0c,r1
    clr r22
    clr r24
    ret
.Literation:
    STAGE spy_ai_both_f212
    ZGET r18,0x26
    andi r18,0xfd
    ZSET 0x26,r18
    ZGET r18,0x46
    andi r18,0xfd
    ZSET 0x46,r18
    STAGE spy_player_inputs_9af8
    /* $9B08 is the original JSR $8950 / RTS wrapper. */
    STAGE spy_motion_8950
    STAGE spy_movement_stage_9b0c
    STAGE spy_transition_stage_9b19
    STAGE spy_mechanism_stage_9b25
    STAGE spy_object_stage_9b32
    STAGE spy_gameplay_stage_9b39
    STAGE spy_source_sprites_9b55
    STAGE spy_items_cleanup_8594
    STAGE spy_status_held_both_c914
    STAGE spy_status_exit_both_fa76
    STAGE spy_status_overlay_both_ef23
    GFX 2
    GFX 7
    /* $8341's native state helper returns a HUD request, not status. */
    SCALL spy_clock_8341
    tst r24
    breq .Lclock_done
    STAGE spy_gfx_hud_8407
.Lclock_done:
    STAGE spy_music_idle_9bfa
    GFX 10
    SCALL spy_gameplay_control_9a9a
    ret
