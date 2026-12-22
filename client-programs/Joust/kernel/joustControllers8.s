/* Joust-only two-port, eight-clock controller reader.
 * Serial bits are A/B/Select/Start/Up/Down/Left/Right on NES, or
 * B/Y/Select/Start/Up/Down/Left/Right on SNES. Upper SNES bits are ignored.
 * Preserve the stock minimum latch/clock delays, with no callee-saved regs.
 * Copyright (C) 2026; GPL-3.0-or-later, like the surrounding Uzebox kernel. */
#include <avr/io.h>
#include "defines.h"
#if SNES_MOUSE == 1
#error Joust's eight-bit reader does not support the SNES mouse
#endif
.macro JCONTROLLER_DELAY
 lpm r0,Z
 lpm r0,Z
 lpm r0,Z
 lpm r0,Z
.endm
.section .text.ReadControllers,"ax",@progbits
.global ReadControllers,ReadButtons,JoustControllerReadEnd
.type ReadControllers,@function
ReadControllers:
ReadButtons:
 sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
 sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
 JCONTROLLER_DELAY
 cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
 clr r24
 clr r25
 ldi r18,8
.Lcontroller_bit:
 lsr r24
 lsr r25
 JCONTROLLER_DELAY
 cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
 in r19,_SFR_IO_ADDR(JOYPAD_IN_PORT)
 sbrs r19,JOYPAD_DATA1_PIN
 ori r24,128
 sbrs r19,JOYPAD_DATA2_PIN
 ori r25,128
 sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
 JCONTROLLER_DELAY
 dec r18
 brne .Lcontroller_bit
 sts joypad1_status_lo,r24
 sts joypad2_status_lo,r25
 /* Eight clocks cannot perform the old post-16-bit presence probe. No game
  * path uses device detection; zero is safe for the borrowed prefetch byte. */
 sts joypadsConnectionStatus,r1
JoustControllerReadEnd:
 cpi r24,15
 breq .Lcontroller_reset
 cpi r25,15
 breq .Lcontroller_reset
 ret
.Lcontroller_reset:
 jmp SoftReset
.size ReadControllers,.-ReadControllers
.section .text.JoustMapController8,"ax",@progbits
.global JoustMapController8
.type JoustMapController8,@function
/* NES serial byte -> Joust up/down/left/right/A/B/Start/Select byte. */
JoustMapController8:
 swap r24
 mov r18,r24
 bst r18,7
 bld r24,6
 bst r18,6
 bld r24,7
 clr r25
 ret
.size JoustMapController8,.-JoustMapController8
