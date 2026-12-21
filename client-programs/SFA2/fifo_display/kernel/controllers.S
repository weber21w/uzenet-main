/* SFA2 SNES pad sampling, GPL-3.0-or-later.
 * Native C implementation remains the behavior oracle. GPIO uses SBI/CBI
 * so sampling cannot overwrite the video ISR's PA7 flow-control ownership.
 */
#include <avr/io.h>
#include "hardware.inc"
.section .bss.joypadsConnectionStatus,"aw",@nobits
.global joypadsConnectionStatus
joypadsConnectionStatus: .space 1

.section .text.ReadControllers,"ax",@progbits
.global ReadControllers
.type ReadControllers,@function
ReadControllers:
    clr r18
    sbis _SFR_IO_ADDR(PINA),0
    ori r18,1
    sbis _SFR_IO_ADDR(PINA),1
    ori r18,2
    sts joypadsConnectionStatus,r18
    sbi _SFR_IO_ADDR(PORTA),2
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    cbi _SFR_IO_ADDR(PORTA),2
    clr r20
    clr r21
    clr r22
    clr r23
    ldi r19,16
1:  lsr r21
    ror r20
    lsr r23
    ror r22
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    cbi _SFR_IO_ADDR(PORTA),3
    sbis _SFR_IO_ADDR(PINA),0
    ori r21,128
    sbis _SFR_IO_ADDR(PINA),1
    ori r23,128
    sbi _SFR_IO_ADDR(PORTA),3
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    dec r19
    brne 1b
    sts joypad1_status_lo,r20
    sts joypad1_status_lo+1,r21
    sts joypad2_status_lo,r22
    sts joypad2_status_lo+1,r23
    /* B+Y+Select+Start, exactly equal; held directions/buttons inhibit it. */
    cpi r20,15
    cpc r21,r1
    breq 2f
    cpi r22,15
    cpc r23,r1
    brne 3f
2:  jmp SoftReset
3:  ret
.size ReadControllers,.-ReadControllers
