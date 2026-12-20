#include <avr/io.h>
.section .bss
.global spy_timed_nmi_context,spy_banked_dma_buffer
spy_timed_nmi_context: .skip 3
spy_banked_dma_buffer: .skip 16
.section .text.main,"ax",@progbits
.global main,native_ready,native_done
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,(1<<PB7)|(1<<PB5)|(1<<PB4)
    out _SFR_IO_ADDR(DDRB),r24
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
native_ready:
    call spy_native_oam_917a
native_done:
    rjmp native_ready
