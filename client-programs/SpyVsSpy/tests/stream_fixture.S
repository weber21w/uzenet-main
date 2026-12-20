/* Test-only bootstrap. Host supplies ROM-derived/synthetic screen data via
 * the debugger before scanout. No host-provided screen is a game asset. */
#include <avr/io.h>
.section .bss
.global stream_build_enable,stream_build_control,stream_build_mask,stream_build_status
stream_build_enable: .skip 1
stream_build_control: .skip 1
stream_build_mask: .skip 1
stream_build_status: .skip 1
.section .spy_rom_tiles,"a",@progbits
.space 4096,0
.section .text.main,"ax",@progbits
.global main,stream_ready,stream_built
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    /* Put the serial RAM in sequential mode. */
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
stream_ready:
    lds r18,stream_build_enable
    tst r18
    breq stream_built
    lds r24,stream_build_control
    lds r22,stream_build_mask
    call spy_stream_background
    sts stream_build_status,r24
    lds r18,stream_build_enable
    cpi r18,3
    brlo stream_built
    lds r24,stream_build_control
    lds r22,stream_build_mask
    call spy_stream_sprites
    sts stream_build_status,r24
stream_built:
    lds r18,stream_build_enable
    cpi r18,2
    breq stream_ready
    cpi r18,4
    breq stream_ready
    call spy_stream_prime
    ldi r24,1
    sts spy_stream_enabled,r24
    sei
.Lloop:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lloop
