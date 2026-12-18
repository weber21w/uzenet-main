/* Host installs native packets/palettes and a bounded SPI stream before scanout.
 * This fixture qualifies decoding/beam timing, not an active SPI producer. */
#include <avr/io.h>
.section .bss
.global field_video_cache,field_video_kind,field_video_frame,field_video_status
field_video_cache: .skip 96
.global field_video_rx_count,field_video_rx_bank,field_video_rx_address
field_video_rx_count: .skip 1
field_video_rx_bank: .skip 1
field_video_rx_address: .skip 2
field_video_kind: .skip 1
field_video_frame: .skip 1
field_video_status: .skip 1
.section .text.main,"ax",@progbits
.global main,field_video_ready,field_video_run,field_video_done,field_video_armed
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    ldi r24,0x40
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    sbi _SFR_IO_ADDR(PORTA),PA4
    sts render_lines_count,r1
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_reset
field_video_ready:
    nop
field_video_run:
    lds r18,field_video_kind
    cpi r18,1
    breq .Lrepeat_fixture_palette
    cpi r18,2
    breq .Lrepeat_fixture_reference
    cpi r18,3
    breq .Lrepeat_fixture_kernel
    lds r18,field_video_rx_count
    cpi r18,129
    brsh .Lrx_fixture_bad_count
    sts spy_repeat_rx_remaining,r18
    ldi r18,lo8(spy_repeat_rx_buffer)
    sts spy_repeat_rx_pointer,r18
    ldi r18,hi8(spy_repeat_rx_buffer)
    sts spy_repeat_rx_pointer+1,r18
    call spy_pair_video_prime
    lds r24,field_video_rx_bank
    lds r22,field_video_rx_address
    lds r23,field_video_rx_address+1
    call spy_sparse_prefetch_begin
field_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lrepeat_fixture_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lrepeat_fixture_wait
.Lrx_fixture_bad_count:
    ldi r24,2
    rjmp .Lrepeat_fixture_done
.Lrepeat_fixture_palette:
    ldi r24,lo8(spy_pair_lut)
    ldi r25,hi8(spy_pair_lut)
    ldi r22,lo8(field_video_cache)
    ldi r23,hi8(field_video_cache)
    call spy_sparse_view_palette
    rjmp .Lrepeat_fixture_done
.Lrepeat_fixture_reference:
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    rjmp .Lrepeat_fixture_done
.Lrepeat_fixture_kernel:
    lds r30,field_video_frame
    call update_sound
    clr r24
.Lrepeat_fixture_done:
    sts field_video_status,r24
field_video_done:
    rjmp field_video_run
