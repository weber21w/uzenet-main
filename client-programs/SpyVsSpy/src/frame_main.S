/* Frame-scheduled native game runtime. Original game routines and NMI effects;
 * no instruction clock, virtual CPU, source IRQ phase or cycle-level I/O model.
 * RAM13 targets one logical service per physical field, presenting every second
 * logical frame. Blocking source video advances whole gameplay frames. Renderer
 * overruns remain observable as late/catch-up ticks; TAS alignment is pending.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "state_access.h"
#include "ppu_config.h"
#include "mode13_config.h"
#define FRAME_DEVICE 0xf3c
.global spy_oam,spy_line_admission,spy_device_context
.set spy_oam,SPY_STATE_ZP
.set spy_line_admission,SPY_STATE_PAGE4
.set spy_device_context,FRAME_DEVICE
.section .bss
.global spy_frame_status,spy_frame_enabled,spy_frame_number,spy_frame_pads,spy_frame_clock,spy_banked_dma_buffer
spy_frame_status: .skip 1
spy_frame_enabled: .skip 1
spy_frame_number: .skip 4
spy_frame_pads: .skip 2
spy_frame_clock: .skip 4
spy_banked_dma_buffer: .skip 16
#ifdef SPY_RAM13
.Llast_field: .skip 1
#endif
.section .progmem.spy_frame_filename,"a",@progbits
.Lfilename: .ascii "SPYVSSPYUZE"
.macro FRAME_GUARD
    tst r24
    breq .Lframe_good\@
    jmp spy_frame_failed
.Lframe_good\@:
.endm
.section .text.main,"ax",@progbits
.global main,spy_frame_initialized,spy_frame_work,spy_frame_failed
main:
    cli
    sts render_lines_count,r1
    ldi r26,lo8(FRAME_DEVICE)
    ldi r27,hi8(FRAME_DEVICE)
    ldi r18,60
.Ldevice_zero:
    st X+,r1
    dec r18
    brne .Ldevice_zero
    ldi r24,lo8(.Lfilename)
    ldi r25,hi8(.Lfilename)
    call spy_storage_start
    FRAME_GUARD
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    clr r24
    ldi r25,2
.Lzero:
    st X+,r1
    sbiw r24,1
    brne .Lzero
    clr r16
.Lclear_state:
    ldi r24,1
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,8
    brne .Lclear_state
    ldi r16,0x50
.Lclear_ppu:
    ldi r24,1
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,0x5a
    brne .Lclear_ppu
    call spy_state_load
    ldi r18,lo8(SPY_STATE_ZP)
    mov r14,r18
    ldi r18,hi8(SPY_STATE_ZP)
    mov r15,r18
    ldi r18,0x90
    ZSET 0,r18
    sts spy_device_context,r18
    ldi r18,0x1e
    ZSET 1,r18
    ldi r18,1
    ZSET 0xe2,r18
    ldi r20,2
    DWRITE 0x07af
    ldi r24,lo8(spy_device_context+8)
    ldi r25,hi8(spy_device_context+8)
    call spy_apu_bus_reset
    FRAME_GUARD
    sei
    ZSET 0x5d,r1
    SCALL spy_game_init_84f3
    FRAME_GUARD
    ZSET 0xe5,r1
    SCALL spy_player_modes_9a29
    FRAME_GUARD
    ZSET 0x9c,r1
    ZSET 0xe2,r1
    SCALL spy_gameplay_begin_9a43
    FRAME_GUARD
    ldi r18,1
    sts spy_frame_enabled,r18
spy_frame_initialized:
spy_frame_work:
.global spy_frame_game_begin,spy_frame_game_done
spy_frame_game_begin:
    SCALL spy_gameplay_iteration_9a52
    FRAME_GUARD
spy_frame_game_done:
    push r22
    call spy_frame_tick
    FRAME_GUARD
    pop r22
    tst r22
    breq spy_frame_work
.Lreturned:
    call spy_frame_tick
    rjmp .Lreturned
spy_frame_failed:
    sts spy_frame_status,r24
    sts render_lines_count,r1
    rjmp spy_frame_failed

.section .text.spy_frame_tick,"ax",@progbits
.global spy_frame_tick,spy_frame_present,spy_frame_published
spy_frame_tick:
    ldi r24,lo8(SPY_STATE_ZP)
    ldi r25,hi8(SPY_STATE_ZP)
    SENTER
#ifdef SPY_RAM13
    /* One logical frame service per physical field. The raster repeats the
     * previous picture on simulation-only fields without borrowing game RAM. */
    lds r18,render_lines_count
    tst r18
    breq .Lstartup
.Lwait_logic_field:
    lds r24,spy_r13_field_number
    lds r19,.Llast_field
    cp r24,r19
    breq .Lwait_logic_field
    inc r19
    sts .Llast_field,r19
#ifdef SPY_R13_JOBS
    /* Publish immediately after the raster, before NMI work consumes blank.
     * The source cache stays resident; the picture's inputs are immutable. */
    cp r24,r19
    brne .Lstartup
    lds r18,spy_r13_job_phase
    cpi r18,2
    brne .Lstartup
    lds r18,spy_frame_number
    sbrc r18,0
    rjmp .Lstartup
    /* With first_render_line=32 and 196 physical lines, raster return is
     * pulse27. Full map/palette jobs keep the two-pulse window. A warm job
     * may start through pulse24 only if NMI has no transfer to perform, or
     * selects an already-verified attribute publication. Lower-priority
     * requests remain pending for later NMIs. Leave other late pictures
     * queued; pre-visible pulses after VSYNC must never pass either window. */
    lds r18,sync_phase
    cpi r18,1
    brne .Lstartup
    lds r18,sync_pulse
    ldi r20,26
    ldi r21,2
    lds r19,spy_r13_bg_update
    lds r22,spy_r13_palette_update
    or r19,r22
    brne .Lpublish_window
    lds r19,SPY_STATE_ZP+7
    sbrc r19,3
    andi r19,0xce              /* actual source priority: C0,02,04 before08 */
    andi r19,0xf7
    brne .Lpublish_window
    lds r19,spy_frame_attributes_valid
    tst r19
    breq .Lpublish_window
    lds r19,SPY_STATE_ZP
    sbrc r19,2                 /* increment32 uses the general scalar path */
    rjmp .Lpublish_window
    ldi r20,24
    ldi r21,4
.Lpublish_window:
    sub r18,r20
    cp r18,r21
    brsh .Lstartup
    call spy_r13_publish_job
    FRAME_GUARD
    ldi r18,4
    sts spy_r13_job_phase,r18
#endif
#endif
#ifndef SPY_RAM13
    lds r18,spy_frame_enabled
    tst r18
    breq .Lstartup
    ldi r24,1
    clr r25
    call WaitVsync
#endif
.Lstartup:
    rcall .Lsample
    lds r18,spy_frame_clock
    lds r19,spy_frame_clock+1
    lds r20,spy_frame_clock+2
    lds r21,spy_frame_clock+3
    subi r18,lo8(-29780)
    sbci r19,hi8(-29780)
    sbci r20,0xff
    sbci r21,0xff
    sts spy_frame_clock,r18
    sts spy_frame_clock+1,r19
    sts spy_frame_clock+2,r20
    sts spy_frame_clock+3,r21
    SCALL spy_nmi_apply_8066
    FRAME_GUARD
#ifdef SPY_RAM13
    lds r18,spy_frame_enabled
    tst r18
    breq .Lcommit_state
    rcall .Lcount_frame
.global spy_frame_logic_done
spy_frame_logic_done:
    /* Catch up simulation without drawing obsolete states. Source frame/NMI
     * effects above still execute for every tick, including skipped pictures. */
    lds r18,spy_r13_field_number
    lds r19,.Llast_field
    cp r18,r19
    breq .Llatest_logic
    rjmp .Ltick_done
.Llatest_logic:
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_phase
    cpi r18,4
    brne .Lnot_published
    sts spy_r13_job_phase,r1
    rjmp spy_frame_published
.Lnot_published:
    cpi r18,1
    breq .Lprepare_job
    tst r18
    breq .Lstart_job
    /* Prepare on even ticks and publish on odd ticks, aligned to the initial
     * startup picture. Retained pictures use exactly the same cadence. */
    lds r19,spy_frame_number
    sbrs r19,0
    rjmp .Ltick_done
    cpi r18,3
    breq .Lretained_job
    rjmp .Ltick_done
.Lretained_job:
    sts spy_r13_job_phase,r1
    rjmp spy_frame_published
.Lstart_job:
    lds r18,render_lines_count
    tst r18
    breq .Lprepare_job
#endif
    /* Odd logical frames publish; even frames only advance original state. */
    lds r18,spy_frame_number
#ifdef SPY_R13_JOBS
    sbrc r18,0
#else
    sbrs r18,0
#endif
    rjmp .Ltick_done
#ifdef SPY_R13_JOBS
.Lprepare_job:
#endif
spy_frame_present:
    ldi r24,1
    ldi r22,lo8(SPY_PPU_REGISTERS)
    ldi r23,hi8(SPY_PPU_REGISTERS)
    call SpiRamReadU8
    mov r22,r24
    ZGET r24,0
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_phase
    tst r18
    brne .Lcommit_state
#endif
    call spy_r13_retain
    tst r24
    breq .Lcommit_state
#ifdef SPY_R13_JOBS
    ldi r18,3
    sts spy_r13_job_phase,r18
    rjmp .Ltick_done
#else
    rjmp spy_frame_published
#endif
.Lcommit_state:
    lds r18,spy_frame_enabled
    tst r18
    brne .Lsave_renderer_cache
    call spy_state_commit
    rjmp .Ltick_done
.Lsave_renderer_cache:
    call spy_r13_state_save
#else
    call spy_state_commit
    lds r18,spy_frame_enabled
    tst r18
    breq .Ltick_done
#endif
#ifndef SPY_RAM13
spy_frame_present:
#endif
    ldi r24,1
    ldi r22,lo8(SPY_PPU_REGISTERS)
    ldi r23,hi8(SPY_PPU_REGISTERS)
    call SpiRamReadU8
    mov r22,r24
    ZGET r24,0
#ifdef SPY_RAM13
    call spy_r13_render_preflight
#else
    call spy_m13_render
#endif
    FRAME_GUARD
#ifdef SPY_RAM13
    call spy_r13_state_resume
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_phase
    tst r18
    brne .Ltick_done
#endif
#else
    call spy_state_load
#endif
    lds r18,render_lines_count
    tst r18
#ifdef SPY_RAM13
    brne spy_frame_published
#else
    brne .Ltick_number
#endif
    lds r18,sync_flags
    andi r18,0xfe
    sts sync_flags,r18
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r18,SPY_ACTIVE_LINES
    sts render_lines_count,r18
#ifdef SPY_RAM13
    lds r24,spy_r13_field_number
    sts .Llast_field,r24
    rjmp spy_frame_published
#endif
.Ltick_number:
#ifdef SPY_RAM13
.Lcount_frame:
#endif
    ldi r26,lo8(spy_frame_number)
    ldi r27,hi8(spy_frame_number)
    ld r18,X
    subi r18,0xff
    st X+,r18
    .rept 3
    ld r18,X
    sbci r18,0xff
    st X+,r18
    .endr
#ifdef SPY_RAM13
    ret
#endif
spy_frame_published:
#ifdef SPY_RAM13
    nop                         /* distinct from simulation-only return */
#endif
.Ltick_done:
    clr r24
    SLEAVE
.Lsample:
#ifdef SPY_RAM13
    call ReadControllers
#endif
    lds r24,joypad1_status_lo
    /* *_lo is a 16-bit word; *_hi is the separate extension word used by
     * 32-bit peripherals. SNES A is bit 8 of *_lo, not bit 0 of *_hi. */
    lds r25,joypad1_status_lo+1
    call spy_frontend_pad
    sts spy_frame_pads,r24
    lds r24,joypad2_status_lo
    lds r25,joypad2_status_lo+1
    call spy_frontend_pad
    sts spy_frame_pads+1,r24
    ret

.section .text.spy_frame_callbacks,"ax",@progbits
.global spy_gfx_wait,spy_gfx_sample,spy_palette_delay,spy_work_instruction,spy_source_io_time
spy_gfx_wait:
    jmp spy_frame_tick
spy_gfx_sample:
    lds r24,spy_frame_pads
    lds r22,spy_frame_pads+1
    clr r20
    ret
spy_palette_delay:
    push r16
    ldi r16,1
    cpi r20,2
    brne .Lfade_tick
    ldi r16,4
.Lfade_tick:
    call spy_frame_tick
    tst r24
    brne .Lfade_done
    dec r16
    brne .Lfade_tick
.Lfade_done:
    pop r16
    ret
spy_work_instruction:
    cpi r23,0xea
    brne .Lwork_no_wait
    cpi r22,0x84
    brne .Lwork_no_wait
    tst r24
    breq .Lwork_no_wait
    jmp spy_frame_tick
.Lwork_no_wait:
    clr r24
    ret
spy_source_io_time:
    lds r18,spy_frame_clock
    lds r19,spy_frame_clock+1
    lds r20,spy_frame_clock+2
    lds r21,spy_frame_clock+3
    clr r26
    clr r24
    ret
