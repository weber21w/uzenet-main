/* Host calls native menu routines with original X/Y and scripted pad samples.
 * Video-only callbacks deliberately exclude the unfinished work/NMI clock. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global call_target,call_actor,call_argument,call_status,call_value,call_pads
.global call_waits,call_samples,call_delays
call_target: .skip 2
call_actor: .skip 1
call_argument: .skip 1
call_status: .skip 1
call_value: .skip 1
call_pads: .skip 3
call_waits: .skip 2
call_samples: .skip 2
call_delays: .skip 7
.global call_stream_pos,call_stream_len
call_stream_pos: .skip 2
call_stream_len: .skip 2
.section .progmem.setup_call_fixture,"a",@progbits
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
    ldi r26,lo8(call_waits)
    ldi r27,hi8(call_waits)
    ldi r18,11
.Lclear_counters:
    st X+,r1
    dec r18
    brne .Lclear_counters
    sts call_stream_pos,r1
    sts call_stream_pos+1,r1
    call spy_state_load
#ifdef SPY_OAM_HOST_RESTORE
    /* The host replaces all canonical RAM between independent oracle cases. */
    sts spy_oam_extent_valid,r1
#endif
    lds r30,call_target
    lds r31,call_target+1
    lds r22,call_actor
    lds r20,call_argument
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
    lds r22,call_stream_pos
    lds r23,call_stream_pos+1
    lds r18,call_stream_len
    lds r19,call_stream_len+1
    cp r22,r18
    cpc r23,r19
    brsh .Lstream_ready
    movw r18,r22
    lsl r22
    rol r23
    add r22,r18
    adc r23,r19
    subi r22,lo8(-0x8000)
    sbci r23,hi8(-0x8000)
    ldi r24,1
    ldi r20,lo8(call_pads)
    ldi r21,hi8(call_pads)
    ldi r18,3
    clr r19
    call SpiRamReadInto
    lds r18,call_stream_pos
    lds r19,call_stream_pos+1
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts call_stream_pos,r18
    sts call_stream_pos+1,r19
.Lstream_ready:
    lds r24,call_pads
    lds r22,call_pads+1
    lds r20,call_pads+2
    or r22,r20
    ret
.section .text.spy_palette_delay,"ax",@progbits
.global spy_palette_delay
spy_palette_delay:
    cpi r20,1
    breq .Lshort
    cpi r20,2
    brne .Lbad
    cpi r24,lo8(115329)
    brne .Lbad
    cpi r25,hi8(115329)
    brne .Lbad
    cpi r22,hh8(115329)
    brne .Lbad
    ldi r26,lo8(call_delays+2)
    ldi r27,hi8(call_delays+2)
    rjmp .Lcount
.Lshort:
    cpi r24,lo8(1793)
    brne .Lbad
    cpi r25,hi8(1793)
    brne .Lbad
    tst r22
    brne .Lbad
    ldi r26,lo8(call_delays)
    ldi r27,hi8(call_delays)
.Lcount:
    ld r18,X+
    ld r19,X
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    st X,r19
    st -X,r18
    lds r18,call_delays+4
    lds r19,call_delays+5
    lds r20,call_delays+6
    add r18,r24
    adc r19,r25
    adc r20,r22
    sts call_delays+4,r18
    sts call_delays+5,r19
    sts call_delays+6,r20
    jmp spy_gfx_wait
.Lbad:
    ldi r24,4
    ret
