/* Isolated continuous receive, retaining disjoint source/LUT allocations. */
#include <avr/io.h>
.section .bss
.global receiver_lut,receiver_buffer,receiver_guard,receiver_kind,receiver_bank,receiver_address,receiver_count,receiver_status
receiver_lut: .skip 1025
receiver_buffer: .skip 128
receiver_guard: .skip 16
receiver_kind: .skip 1
receiver_bank: .skip 1
receiver_address: .skip 2
receiver_count: .skip 1
receiver_status: .skip 1
.global receiver_returned
receiver_returned: .skip 1
.global receiver_spi_status
receiver_spi_status: .skip 1
.section .text.main,"ax",@progbits
.global main,receiver_ready,receiver_run,receiver_done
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
receiver_ready:
    nop
receiver_run:
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)
    lds r18,receiver_kind
    tst r18
    sbrc r18,0
    rjmp .Lreceiver_continue
    lds r24,receiver_bank
    lds r22,receiver_address
    lds r23,receiver_address+1
    call spy_sparse_prefetch_begin
.Lreceiver_continue:
    ldi r24,lo8(receiver_buffer)
    ldi r25,hi8(receiver_buffer)
    lds r22,receiver_count
        lds r18,receiver_kind
    cpi r18,2
    brlo .Lpipeline_fixture_bulk
    call spy_spi_pipeline_packet
    rjmp .Lpipeline_fixture_done
.Lpipeline_fixture_bulk:
    call spy_spi_pipeline_read
.Lpipeline_fixture_done:
    sts receiver_status,r24
    sts receiver_returned,r22
    in r18,_SFR_IO_ADDR(SPSR)
    sts receiver_spi_status,r18
receiver_done:
    rjmp receiver_run
