#include <avr/io.h>
.section .bss
.global pair_fixture_lut,pair_fixture_buffer,pair_fixture_guard,pair_fixture_kind,pair_fixture_bank,pair_fixture_address,pair_fixture_status,pair_fixture_length
pair_fixture_lut: .skip 1025
pair_fixture_buffer: .skip 128
pair_fixture_guard: .skip 16
pair_fixture_kind: .skip 1
pair_fixture_bank: .skip 1
pair_fixture_address: .skip 2
pair_fixture_status: .skip 1
pair_fixture_length: .skip 1
.section .text.main,"ax",@progbits
.global main,pair_receiver_ready,pair_receiver_run,pair_receiver_done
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
pair_receiver_ready:
    nop
pair_receiver_run:
    lds r24,pair_fixture_kind
    tst r24
    brne .Lpair_fixture_continue
    lds r24,pair_fixture_bank
    lds r22,pair_fixture_address
    lds r23,pair_fixture_address+1
    call spy_sparse_prefetch_begin
.Lpair_fixture_continue:
    ldi r24,lo8(pair_fixture_buffer)
    ldi r25,hi8(pair_fixture_buffer)
    call spy_sparse_pairs_read
    sts pair_fixture_status,r24
    sts pair_fixture_length,r22
pair_receiver_done:
    rjmp pair_receiver_run
