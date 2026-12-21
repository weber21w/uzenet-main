/* Gauntlet's two-port, eight-bit controller reader.
 * Based on Uzebox ReadButtons, Copyright (C) 2008-2009 Alec Bourque.
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Physical NES A/B (SNES B/Y) map to the existing game A/B word format.
 * No connected-device probe: after eight clocks a SNES pad has not reached
 * its serial tail, and Gauntlet never uses the generic connection status.
 */
#include <avr/io.h>
#include "defines.h"
#if !GAUNTLET_TAS_COMPAT
#if JOYSTICK != TYPE_SNES || SNES_MOUSE != 0
#error This adapter requires the existing SNES-format game input ABI and no mouse
#endif
.global gauntlet_pad8
.set gauntlet_pad8,1
.section .text.ReadButtons,"ax",@progbits
.global ReadButtons,ReadControllers
.type ReadButtons,@function
.type ReadControllers,@function
ReadControllers:
ReadButtons:
    clr r24
    clr r22
    ldi r18,8
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
    /* Retain the upstream twelve-cycle latch/settling delays. */
    .rept 4
    lpm
    .endr
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
.Lpad_bit:
    lsr r24
    lsr r22
    .rept 4
    lpm
    .endr
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    sbis _SFR_IO_ADDR(JOYPAD_IN_PORT),JOYPAD_DATA1_PIN
    ori r24,128
    sbis _SFR_IO_ADDR(JOYPAD_IN_PORT),JOYPAD_DATA2_PIN
    ori r22,128
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    .rept 4
    lpm
    .endr
    dec r18
    brne .Lpad_bit
    /* Preserve the four-button soft-reset chord on either port. */
    cpi r24,15
    breq .Lpad_reset
    cpi r22,15
    breq .Lpad_reset
    /* Physical bit zero becomes logical A (bit eight); bit one becomes B.
     * Directions/Select/Start retain their positions. Clear unused bits. */
    mov r25,r24
    andi r25,1
    bst r24,1
    bld r24,0
    andi r24,252+1
    mov r23,r22
    andi r23,1
    bst r22,1
    bld r22,0
    andi r22,252+1
    sts joypad1_status_lo,r24
    sts joypad1_status_lo+1,r25
    sts joypad2_status_lo,r22
    sts joypad2_status_lo+1,r23
    ret
.Lpad_reset:
    jmp SoftReset
.size ReadButtons,.-ReadButtons
.size ReadControllers,.-ReadControllers
#endif
