/* Resident native source RAM and independent immutable SPI presentation.
 * Source phase is explicitly seeded; power-on alignment remains unqualified.
 * Physical fields repeat continuously while source work and composition use
 * bounded SPI windows. Original source clocks advance only through the game.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "state_access.h"
#include "timed_world.h"
#include "ppu_config.h"
#include "mode13_config.h"
/* Dedicated logic context; the raster has no access to this allocation. */
.global spy_device_context,spy_source_clock_context,spy_timed_nmi_context,spy_timed_ppu_high
.global spy_source_phase_context,spy_phase_operation,spy_phase_value,spy_timed_services_context,spy_banked_dma_buffer
.set spy_device_context,spy_m13_context
.set spy_source_clock_context,spy_m13_context+60
.set spy_timed_nmi_context,spy_m13_context+72
.set spy_timed_ppu_high,spy_m13_context+77
.set spy_source_phase_context,spy_m13_context+78
.set spy_phase_operation,spy_m13_context+105
.set spy_phase_value,spy_m13_context+106
.set spy_timed_services_context,spy_m13_context+107
.set spy_banked_dma_buffer,spy_m13_context+110
.set spy_live_pad_shift,spy_m13_context+126
.set spy_live_pad_strobe,spy_m13_context+128
.section .bss
.global spy_m13_context
.set spy_m13_context,SPY_M13_CONTEXT
.global spy_live_status,spy_live_enabled,spy_live_frames
spy_live_status: .skip 1
spy_live_enabled: .skip 1
spy_live_frames: .skip 2
.section .progmem.spy_live_filename,"a",@progbits
spy_live_filename: .ascii "SPYVSSPYUZE"
.macro LIVE_GUARD
    tst r24
    breq .Llive_good\@
    jmp spy_live_failed
.Llive_good\@:
.endm
.macro LIVE_TRANSFER function,address,buffer,length
    ldi r24,hh8(\address)
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r20,lo8(\buffer)
    ldi r21,hi8(\buffer)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call \function
.endm
.section .text.main,"ax",@progbits
.global main,spy_live_initialized,spy_live_gameplay,spy_live_failed
main:
    cli
    sts render_lines_count,r1
    ldi r26,lo8(spy_m13_context)
    ldi r27,hi8(spy_m13_context)
    ldi r18,144
.Lm13_zero_context:
    st X+,r1
    dec r18
    brne .Lm13_zero_context
    ldi r24,lo8(spy_live_filename)
    ldi r25,hi8(spy_live_filename)
    call spy_storage_start
    LIVE_GUARD
    /* Clear canonical RAM and both PPU canvases from an internal zero block. */
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    ldi r24,0
    ldi r25,2
.Llive_zero:
    st X+,r1
    sbiw r24,1
    brne .Llive_zero
    clr r16
.Llive_clear:
    ldi r24,hh8(SPY_SPI_STATE)
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,8
    brne .Llive_clear
    ldi r16,hi8(SPY_PPU_NAMETABLES)
.Llive_clear_ppu:
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,hi8(SPY_PPU_NAMETABLES+0xa00)
    brne .Llive_clear_ppu
    call spy_state_load
    ldi r24,lo8(SPY_STATE_ZP)
    mov r14,r24
    ldi r24,hi8(SPY_STATE_ZP)
    mov r15,r24
    /* Original $DA1D..$DA23 selects BG bank1 and sprite bank0 before
     * options/game initialization. Keep that frontend control state. */
    ldi r18,0x90
    ZSET 0,r18
    sts spy_device_context,r18
    sts spy_source_phase_context+SPY_PHASE_CONTROL,r18
    ldi r18,0x1e
    ZSET 1,r18
    sts spy_source_phase_context+SPY_PHASE_MASK,r18
    ldi r18,240
    sts spy_source_phase_context+SPY_PHASE_SCANLINE,r18
    ldi r18,2
    sts spy_source_phase_context+SPY_PHASE_FRAME,r18
    ldi r18,3
    sts spy_source_phase_context+SPY_PHASE_ALIGNMENT,r18
    ldi r18,1
    sts spy_source_phase_context+SPY_PHASE_PREV_RENDER,r18
    sts spy_source_phase_context+SPY_PHASE_RENDER,r18
    sts spy_source_phase_context+SPY_PHASE_ALLOW,r18
    ZSET 0xe2,r18             /* Skip intro by the original demo flag. */
    ldi r20,2                 /* Two local humans, source option $7AF. */
    DWRITE 0x07af
    ldi r24,lo8(spy_device_context+SPY_DEVICE_APU)
    ldi r25,hi8(spy_device_context+SPY_DEVICE_APU)
    call spy_apu_bus_reset
    LIVE_GUARD
    sei
    /* Source $9A00..$9A13: level0, init, E5=0, player modes,9C=0. */
    movw r24,r14
    clr r20
    clr r22
    clr r18
    clr r19
    call spy_timed_game_init_84f3
    LIVE_GUARD
    ZSET 0xe5,r1
    movw r24,r14
    clr r20
    clr r22
    clr r18
    clr r19
    call spy_timed_player_modes_9a29
    LIVE_GUARD
    ZSET 0x9c,r1
    ZSET 0xe2,r1
    ldi r18,1
    sts spy_live_enabled,r18
spy_live_initialized:
spy_live_gameplay:
    movw r24,r14
    clr r20
    clr r22
    clr r18
    clr r19
    call spy_timed_gameplay_loop_9a43
    LIVE_GUARD
    /* A natural source quit returns here. No forced source loop exits. */
.Llive_returned:
    rjmp .Llive_returned
spy_live_failed:
    sts spy_live_status,r24
    sts render_lines_count,r1
    rjmp spy_live_failed

.section .text.__wrap_spy_timed_nmi_apply_8066,"ax",@progbits
.global __wrap_spy_timed_nmi_apply_8066
__wrap_spy_timed_nmi_apply_8066:
    call __real_spy_timed_nmi_apply_8066
    tst r24
    brne .Llive_nmi_return
    lds r18,spy_live_enabled
    tst r18
    breq .Llive_nmi_return
    call spy_live_present
.Llive_nmi_return:
    ret
.section .text.spy_live_present,"ax",@progbits
.global spy_live_present,spy_live_published,spy_live_resume
spy_live_present:
    call spy_state_commit
    ldi r24,1
    ldi r22,0x20
    ldi r23,0x58
    call SpiRamReadU8
    mov r22,r24
    lds r24,spy_device_context
    call spy_m13_render
    tst r24
    breq .Lowned_present_good
    jmp spy_live_failed
.Lowned_present_good:
    call spy_state_load
    lds r18,render_lines_count
    tst r18
    brne .Lowned_already_visible
    /* The kernel accepts any line in its display interval. Enabling in the
     * middle of that interval would start224 lines late and wrap its pulse
     * counter. Arm the first field only after a fresh physical VSync. */
    lds r18,sync_flags
    andi r18,0xfe
    sts sync_flags,r18
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r18,224
    sts render_lines_count,r18
.Lowned_already_visible:
    lds r18,spy_live_frames
    lds r19,spy_live_frames+1
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts spy_live_frames,r18
    sts spy_live_frames+1,r19
spy_live_published:
spy_live_resume:
    clr r24
    ret

/* Bind original serial $4016/$4017 accesses to the Uzebox pad snapshot.
 * Physical latch latency is unqualified. Source bus timing is retained.
 * Extra NES data lines stay zero; controller2 has its own primary line. */
.section .text.spy_source_pad_bus,"ax",@progbits
.global spy_source_pad_bus
spy_source_pad_bus:
    push r20
    push r22
    push r23
    push r30
    push r31
    tst r18
    breq .Llive_pad_read
    andi r20,1
    lds r18,spy_live_pad_strobe
    sts spy_live_pad_strobe,r20
    tst r18
    breq .Llive_pad_ok
    tst r20
    brne .Llive_pad_ok
    rcall .Llive_pad_latch
    rjmp .Llive_pad_ok
.Llive_pad_read:
    lds r18,spy_live_pad_strobe
    tst r18
    breq .Llive_pad_shift
    rcall .Llive_pad_latch
.Llive_pad_shift:
    andi r22,1
    ldi r30,lo8(spy_live_pad_shift)
    ldi r31,hi8(spy_live_pad_shift)
    add r30,r22
    adc r31,r1
    ld r18,Z
    clr r24
    sbrc r18,7
    ori r24,1
    ori r24,0x40
    lsl r18
    ori r18,1
    st Z,r18
    rjmp .Llive_pad_return
.Llive_pad_ok:
    clr r24
.Llive_pad_return:
    clr r25
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    ret
.Llive_pad_latch:
    clr r24
    call ReadJoypad
    call spy_frontend_pad
    sts spy_live_pad_shift,r24
    ldi r24,1
    call ReadJoypad
    call spy_frontend_pad
    sts spy_live_pad_shift+1,r24
    ret
