/* Test-only call entry and complete original-PRG readback. */
#include <avr/io.h>
#include "../src/rom_lookups.h"
.section .bss
.global spy_sd_buffer,spy_sd_context,lookup_target
spy_sd_buffer: .skip 512
spy_sd_context: .skip 96
lookup_target: .skip 2
.section .progmem.lookup_filename,"a",@progbits
lookup_filename: .ascii "FIXTURE UZE"
.section .text.main,"ax",@progbits
.global main,lookup_ready,lookup_run,lookup_done,lookup_failed
main:
    cli
    ldi r24,lo8(lookup_filename)
    ldi r25,hi8(lookup_filename)
    call spy_storage_start
    tst r24
    brne lookup_failed
lookup_ready:
lookup_run:
    lds r30,lookup_target
    lds r31,lookup_target+1
    icall
lookup_done:
    rjmp lookup_run
lookup_failed:
    rjmp lookup_failed
.irp n,18,19,20,21,22,23
.section .text.lookup_plain_\n,"ax",@progbits
.global lookup_plain_\n
lookup_plain_\n:
    SPY_ROM_LPM r\n,0
    ret
.section .text.lookup_post_\n,"ax",@progbits
.global lookup_post_\n
lookup_post_\n:
    SPY_ROM_LPM r\n,1
    ret
.endr
.section .text.lookup_sweep,"ax",@progbits
.global lookup_sweep
lookup_sweep:
    ldi r30,0
    ldi r31,0x80
.Lsweep:
    call spy_rom_lpm
    mov r20,r0
    movw r22,r30
    subi r23,0x80
    ldi r24,1
    call SpiRamWriteU8
    adiw r30,1
    brne .Lsweep
    ret
