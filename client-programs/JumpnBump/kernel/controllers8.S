/* SPDX-License-Identifier: GPL-3.0-or-later
 * Derived from the Uzebox controller reader, Copyright (C) 2008-2009
 * Alec Bourque. Private Jump'n Bump reader. The game consumes SNES bits 0..7:
 * B, Y, Select, Start, Up, Down, Left, Right. Sample both ports in parallel
 * with eight clock pulses; retain the stock twelve-cycle settling delays.
 * Relatching starts each next read, so no extended-button drain is needed.
 * Device probing, mice, multitaps and bits 8..15 are not part of this preset.
 * Same void APIs and 16-bit cache layout; high bytes are explicitly cleared.
 * No saved registers, frame, interrupt masking, SPI or whole-port writes.
 * The low-byte reset chord remains B+Y+Select+Start (0x0f) on either port.
 */
#include "defines.h"
#if JNB_CONTROLLERS_8BIT
#if JOYPAD_CLOCK_PIN != PA3 || JOYPAD_LATCH_PIN != PA2 || JOYPAD_DATA1_PIN != PA0 || JOYPAD_DATA2_PIN != PA1
#error Review private controller pin mapping
#endif
.macro PAD_SETTLE
 .rept 4
    lpm r0,Z
 .endr
.endm
.section .text.ReadControllers,"ax",@progbits
.global ReadControllers,ReadButtons,JnbControllers8Bit
.set JnbControllers8Bit,1
.type ReadControllers,@function
.type ReadButtons,@function
ReadControllers:
ReadButtons:
    clr r24
    clr r22
    ldi r20,8
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
    PAD_SETTLE
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
.Lpad_bit:
    lsr r24
    lsr r22
    PAD_SETTLE
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    in r18,_SFR_IO_ADDR(JOYPAD_IN_PORT)
    sbrs r18,JOYPAD_DATA1_PIN
    ori r24,128
    sbrs r18,JOYPAD_DATA2_PIN
    ori r22,128
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    PAD_SETTLE
    dec r20
    brne .Lpad_bit
    sts joypad1_status_lo,r24
    sts joypad1_status_lo+1,r1
    sts joypad2_status_lo,r22
    sts joypad2_status_lo+1,r1
    cpi r24,15
    breq .Lpad_reset
    cpi r22,15
    breq .Lpad_reset
    ret
.Lpad_reset:
    jmp SoftReset
.size ReadButtons,.-ReadButtons
.size ReadControllers,.-ReadControllers
#endif
