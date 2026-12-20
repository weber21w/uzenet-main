/* Generic host-driven native routine fixture. The host selects a linked AVR
 * function address, never a 6502 opcode/address. This driver is test-only;
 * production uses the compiled native entry points directly. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global call_target,call_actor,call_status,call_value,call_pads,call_waits,call_samples
call_target: .skip 2
call_actor: .skip 1
call_status: .skip 1
call_value: .skip 1
call_pads: .skip 3
call_waits: .skip 2
call_samples: .skip 2
.section .progmem.source_call_fixture,"a",@progbits
call_filename: .ascii "FIXTURE UZE"
.section .text.main,"ax",@progbits
.global main,call_ready,call_run,call_returned,call_done,call_failed
main:
    cli
    ldi r24,lo8(call_filename)
    ldi r25,hi8(call_filename)
    call spy_storage_start
    tst r24
    breq call_ready
    rjmp call_failed
call_ready:
call_run:
    sts call_waits,r1
    sts call_waits+1,r1
    sts call_samples,r1
    sts call_samples+1,r1
    call spy_state_load
    lds r30,call_target
    lds r31,call_target+1
    lds r22,call_actor
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    icall
call_returned:
    sts call_status,r24
    sts call_value,r22
    call spy_state_commit
call_done:
    rjmp call_run
call_failed:
    ldi r24,255
    sts call_status,r24
    rjmp call_failed
.section .text.spy_gfx_wait,"ax",@progbits
.global spy_gfx_wait
spy_gfx_wait:
    lds r24,call_waits
    lds r25,call_waits+1
    adiw r24,1
    sts call_waits,r24
    sts call_waits+1,r25
    call spy_state_commit
    movw r24,r14
    call spy_ppu_tick_930c
    clr r24
    ret
.section .text.spy_gfx_sample,"ax",@progbits
.global spy_gfx_sample
spy_gfx_sample:
    lds r24,call_samples
    lds r25,call_samples+1
    adiw r24,1
    sts call_samples,r24
    sts call_samples+1,r25
    lds r24,call_pads
    lds r22,call_pads+1
    lds r20,call_pads+2
    or r22,r20
    ret
.section .text.spy_palette_delay,"ax",@progbits
.global spy_palette_delay
spy_palette_delay:
    ldi r24,4                   /* selected source entries must not fade */
    ret
