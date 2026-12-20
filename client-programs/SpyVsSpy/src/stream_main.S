/* Resident native title -> options -> source game initialization.
 * The last phase is a rendered setup checkpoint, not completed gameplay.
 * Rendering/logic share SRAM. All source SPI work is performed with scanout
 * blanked; publication arms only a complete frame at a fresh field boundary.
 * This temporary adapter does not implement original work/NMI/audio timing.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "state_access.h"
#include "ppu_config.h"
.global spy_oam,spy_line_admission
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.section .bss
.global spy_storage_status,spy_title_status,spy_runtime_phase,spy_runtime_status
.global spy_runtime_pads,spy_runtime_previous,spy_runtime_cleanup
spy_storage_status: .skip 1
spy_title_status: .skip 1
spy_runtime_phase: .skip 1
spy_runtime_status: .skip 1
spy_runtime_pads: .skip 2
spy_runtime_previous: .skip 2
spy_runtime_cleanup: .skip 1
.section .progmem.spy_runtime_filename,"a",@progbits
spy_runtime_filename: .ascii "SPYVSSPYUZE"
.macro CHECK
    tst r24
    breq .Lcheck_ok\@
    rjmp .Lfailed
.Lcheck_ok\@:
.endm
.macro FJEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.section .text.main,"ax",@progbits
.global main,spy_runtime_ready,spy_runtime_setup_complete
main:
    cli
    sts render_lines_count,r1
    ldi r24,lo8(spy_runtime_filename)
    ldi r25,hi8(spy_runtime_filename)
    call spy_storage_start
    sts spy_storage_status,r24
    CHECK
    call spy_cold_title
    sts spy_title_status,r24
    CHECK
    sei
    ldi r20,1
    call spy_runtime_render
    CHECK
    rcall .Lshow
spy_runtime_ready:
.Lframe:
    ldi r24,1
    clr r25
    call WaitVsync
    lds r16,spy_runtime_phase
    cpi r16,5
    brsh .Lframe
    rcall .Lsample_pads
    tst r16
    brne .Lnot_title
    lds r18,spy_runtime_pads
    tst r18
    breq .Lframe
    ldi r18,1
    sts spy_runtime_phase,r18
    rjmp .Lframe
.Lnot_title:
    cpi r16,1
    brne .Lmenu_input
    lds r18,spy_runtime_pads
    tst r18
    brne .Lframe
    ldi r18,2
    sts spy_runtime_phase,r18
    sts render_lines_count,r1
    rcall .Lload_logic
    ZGET r18,0
    andi r18,0xe7
    ori r18,0x10
    ZSET 0,r18                   /* Original title return $DA1D..$DA23. */
    SCALL spy_options_prepare_e56e
    CHECK
    SCALL spy_options_step_e5b0
    CHECK
    SCALL spy_runtime_flush
    CHECK
    ldi r20,1
    call spy_runtime_render
    CHECK
    ldi r18,3
    sts spy_runtime_phase,r18
    rcall .Lshow
    rjmp .Lframe
.Lmenu_input:
    lds r18,spy_runtime_pads
    lds r19,spy_runtime_previous
    cp r18,r19
    brne .Lchanged
    lds r18,spy_runtime_pads+1
    lds r19,spy_runtime_previous+1
    cp r18,r19
    brne .Lchanged
    lds r18,spy_runtime_cleanup
    tst r18
    FJEQ .Lframe
    sts spy_runtime_cleanup,r1
    rjmp .Lmenu_step
.Lchanged:
    lds r18,spy_runtime_pads
    sts spy_runtime_previous,r18
    lds r18,spy_runtime_pads+1
    sts spy_runtime_previous+1,r18
    ldi r18,1
    sts spy_runtime_cleanup,r18
.Lmenu_step:
    sts render_lines_count,r1
    rcall .Lload_logic
    SCALL spy_options_step_e5b0
    CHECK
    DREAD 0x0795
    tst r24
    brne .Lbegin_game
    SCALL spy_runtime_flush
    CHECK
    clr r20
    call spy_runtime_render
    CHECK
    rcall .Lshow
    rjmp .Lframe
.Lbegin_game:
    ldi r18,4
    sts spy_runtime_phase,r18
    SCALL spy_runtime_begin_9a00
    CHECK
    SCALL spy_runtime_initial_sprites
    CHECK
    SCALL spy_runtime_flush
    CHECK
    ldi r20,1
    call spy_runtime_render
    CHECK
    ldi r18,5
    sts spy_runtime_phase,r18
spy_runtime_setup_complete:
    rcall .Lshow
    rjmp .Lframe
.Lfailed:
    sts spy_runtime_status,r24
    sts render_lines_count,r1
    ldi r18,255
    sts spy_runtime_phase,r18
    sei
.Lfailed_loop:
    rjmp .Lfailed_loop
.Lload_logic:
    call spy_state_load
    ldi r24,lo8(SPY_STATE_ZP)
    mov r14,r24
    ldi r24,hi8(SPY_STATE_ZP)
    mov r15,r24
    ret
.Lshow:
    /* Kernel callbacks still poll controllers and signal fields while blank. */
    ldi r18,1
    sts spy_stream_enabled,r18
    lds r18,sync_flags
    andi r18,0xfe
    sts sync_flags,r18
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r18,240
    sts render_lines_count,r18
    ret
.Lsample_pads:
    clr r24
    call ReadJoypad
    call spy_frontend_pad
    sts spy_runtime_pads,r24
    ldi r24,1
    call ReadJoypad
    call spy_frontend_pad
    sts spy_runtime_pads+1,r24
    ret
.section .text.spy_frontend_sample,"ax",@progbits
.global spy_frontend_sample
spy_frontend_sample:
    lds r24,spy_runtime_pads
    lds r22,spy_runtime_pads+1
    clr r20
    ret
