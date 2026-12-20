/* Data reads only. Game instructions remain native resident AVR code.
 * Input Z = original PRG CPU address. Output r0 = original byte.
 * Preserve every other GPR and SREG, including r1 and the incoming I bit.
 * Post form advances Z by one without changing flags, as LPM Z+ does.
 * SPI must be owned by the caller throughout the transfer. */
#include <avr/io.h>
#include "storage_config.h"
#include "../data/storage.inc"
#if SPY_SPI_ASSETS != 0 || SPY_SOURCE_PRG_OFFSET + 32768 > 65536
#error Original PRG lookup requires the cached PRG in SPI bank zero
#endif
.section .text.spy_rom_lpm,"ax",@progbits
.global spy_rom_lpm
.type spy_rom_lpm,@function
spy_rom_lpm:
    push r24
    push r25
    push r22
    push r23
    in r0,_SFR_IO_ADDR(SREG)
    push r0
    movw r22,r30
    subi r22,lo8(0x8000-SPY_SOURCE_PRG_OFFSET)
    sbci r23,hi8(0x8000-SPY_SOURCE_PRG_OFFSET)
    ldi r24,0
    call SpiRamReadU8
    mov r0,r24
    pop r24
    out _SFR_IO_ADDR(SREG),r24
    pop r23
    pop r22
    pop r25
    pop r24
    ret
.size spy_rom_lpm,.-spy_rom_lpm
.section .text.spy_rom_lpm_post,"ax",@progbits
.global spy_rom_lpm_post
.type spy_rom_lpm_post,@function
spy_rom_lpm_post:
    push r24
    in r24,_SFR_IO_ADDR(SREG)
    push r24
    call spy_rom_lpm
    adiw r30,1
    pop r24
    out _SFR_IO_ADDR(SREG),r24
    pop r24
    ret
.size spy_rom_lpm_post,.-spy_rom_lpm_post
