/* Host supplies cache/canonical inputs and calls real cache APIs on SPI RAM. */
#include <avr/io.h>
.section .bss
.global cache_target,spy_m13_state_valid,spy_r13_preflight_ready
cache_target: .skip 2
spy_m13_state_valid: .skip 1
spy_r13_preflight_ready: .skip 1
.section .text.main,"ax",@progbits
.global main,cache_ready,cache_done
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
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
cache_ready:
    lds r30,cache_target
    lds r31,cache_target+1
    icall
cache_done:
    rjmp cache_ready
