/* Game-private eight-bit reader. Both ports are sampled together; only the
 * first eight serial bits are clocked. Device/mouse detection is unavailable
 * without the later identification bits. ReadJoypad's upper byte is zero.
 * Preserve the original 12-cycle latch/clock settling delays. */
#include <avr/io.h>
#include "defines.h"
#if LA_PAD8
.macro PAD_DELAY
 ldi r21,4
9:
 dec r21
 brne 9b
.endm
.section .text.ReadControllers,"ax",@progbits
.global ReadControllers,ReadButtons,ReadButtons8
ReadControllers:
ReadButtons:
ReadButtons8:
 clr r18
 clr r19
 ldi r20,8
 sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
 PAD_DELAY
 cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
 PAD_DELAY
1:
 lsr r18
 lsr r19
 cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
 in r21,_SFR_IO_ADDR(JOYPAD_IN_PORT)
 sbrs r21,JOYPAD_DATA1_PIN
 ori r18,128
 sbrs r21,JOYPAD_DATA2_PIN
 ori r19,128
 PAD_DELAY
 sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
 PAD_DELAY
 dec r20
 brne 1b
 sts joypad1_status_lo,r18
 sts joypad2_status_lo,r19
 /* Preserve Start+Select+B+Y soft reset on either port. */
 cpi r18,15
 breq 2f
 cpi r19,15
 breq 2f
 ret
2:
 jmp SoftReset
.size ReadButtons8,.-ReadButtons8
#endif
