/* Isolate active prefix arming with the full source/LUT reservations. */
#include <avr/io.h>
#include "../src/row_queue.h"
.section .bss
.global arm_lut,spy_packed_rows,spy_packed_palrow,spy_row_queue_state,spy_queue_stream_left,arm_guard
arm_lut: .skip 1025
spy_packed_rows: .skip 384
spy_packed_palrow: .skip 16
spy_row_queue_state: .skip 13
spy_queue_stream_left: .skip 1
arm_guard: .skip 16
.global arm_command,arm_bank,arm_address,arm_result,arm_spi_status
arm_command: .skip 1
arm_bank: .skip 1
arm_address: .skip 2
arm_result: .skip 3
arm_spi_status: .skip 1
.section .text.main,"ax",@progbits
.global main,arm_ready,arm_run,arm_done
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
arm_ready:
    nop
arm_run:
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)
    lds r18,arm_command
    tst r18
    brne .Larm_fixture_call
    lds r24,arm_bank
    lds r22,arm_address
    lds r23,arm_address+1
    call spy_sparse_prefetch_begin
    rjmp arm_done
.Larm_fixture_call:
    call spy_queue_arm
    sts arm_result,r21
    sts arm_result+1,r30
    sts arm_result+2,r31
    in r18,_SFR_IO_ADDR(SPSR)
    sts arm_spi_status,r18
arm_done:
    rjmp arm_run
#include "../src/row_queue_arm.inc"
