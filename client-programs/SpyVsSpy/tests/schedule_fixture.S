#include <avr/io.h>
#include "../src/sparse_schedule.h"
.section .bss
.global schedule_lut,schedule_cache,schedule_lengths,schedule_guard,schedule_kind,schedule_frame,schedule_y,schedule_status,schedule_returned,schedule_lookup_status
schedule_lut: .skip 1025
schedule_cache: .skip SPY_SCHEDULE_BYTES
schedule_lengths: .skip 240
schedule_guard: .skip 16
schedule_kind: .skip 1
schedule_frame: .skip 1
schedule_y: .skip 1
schedule_status: .skip 1
schedule_returned: .skip 2
schedule_lookup_status: .skip 1
.section .text.main,"ax",@progbits
.global main,schedule_ready,schedule_run,schedule_loaded,schedule_done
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
schedule_ready:
    nop
schedule_run:
    ldi r24,lo8(schedule_cache)
    ldi r25,hi8(schedule_cache)
    lds r18,schedule_kind
    tst r18
    brne .Lschedule_direct
    lds r22,schedule_frame
    call spy_sparse_schedule_load
    sts schedule_status,r24
    sts schedule_returned,r22
    sts schedule_returned+1,r23
schedule_loaded:
    tst r24
    brne schedule_done
    clr r16
    clr r17
    ldi r28,lo8(schedule_lengths)
    ldi r29,hi8(schedule_lengths)
.Lschedule_lookup_loop:
    ldi r24,lo8(schedule_cache)
    ldi r25,hi8(schedule_cache)
    mov r22,r16
    call spy_sparse_schedule_length
    or r17,r24
    st Y+,r22
    inc r16
    cpi r16,240
    brne .Lschedule_lookup_loop
    sts schedule_lookup_status,r17
    rjmp schedule_done
.Lschedule_direct:
    lds r22,schedule_y
    call spy_sparse_schedule_length
    sts schedule_status,r24
    sts schedule_returned,r22
    sts schedule_returned+1,r1
schedule_done:
    rjmp schedule_run
