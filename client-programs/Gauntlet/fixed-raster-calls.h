#ifndef GAUNTLET_DIAGNOSTICS
#define GAUNTLET_DIAGNOSTICS GAUNTLET_TAS_COMPAT
#endif
/* Keep cycle-counted assembly instructions fixed-width under linker relaxation.
 * ATmega644 has 32K words: every absolute instruction's high address bits are
 * zero. R_AVR_16_PM patches the operand without advertising a relaxable CALL.
 */
.macro call target
    .word 0x940e
    .word pm(\target)
.endm
.macro jmp target
    .word 0x940c
    .word pm(\target)
.endm
