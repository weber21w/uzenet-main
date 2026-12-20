/* Bare loader qualification; source RAM and raw rows must remain unchanged. */
#include <avr/io.h>
#include "../src/sparse_view.h"
.section .bss
.global repeat_view_lut,repeat_view_cache,repeat_view_rows,repeat_view_guard
.global repeat_view_field,repeat_view_status,repeat_view_payload
repeat_view_lut: .skip 1025
repeat_view_cache: .skip SPY_VIEW_BYTES
repeat_view_rows: .skip 278
repeat_view_guard: .skip 16
repeat_view_field: .skip 1
repeat_view_status: .skip 1
repeat_view_payload: .skip 2
.section .text.main,"ax",@progbits
.global main,repeat_view_ready,repeat_view_run,repeat_view_done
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
repeat_view_ready:
    nop
repeat_view_run:
    /* The loader must also work after a receiver left one byte pending. */
    sbi _SFR_IO_ADDR(PORTA),PA4
    clr r24
    ldi r22,0xf0
    ldi r23,0x7f
    call SpiRamSeqReadStart
    ldi r24,lo8(repeat_view_cache)
    ldi r25,hi8(repeat_view_cache)
    lds r22,repeat_view_field
    call spy_repeat_view_load
    sts repeat_view_status,r24
    sts repeat_view_payload,r22
    sts repeat_view_payload+1,r23
repeat_view_done:
    rjmp repeat_view_run
