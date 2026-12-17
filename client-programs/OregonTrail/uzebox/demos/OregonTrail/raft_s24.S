/* AVR ABI: flash pointer r25:r24 -> signed32 r25:r22. Call-clobbered only. */
#include <avr/io.h>
.section .text.OregonRaftReadS24,"ax",@progbits
.global OregonRaftReadS24
.type OregonRaftReadS24,@function
OregonRaftReadS24:
    movw r30,r24
    lpm r22,Z+
    lpm r23,Z+
    lpm r24,Z
    clr r25
    sbrc r24,7
    com r25
    ret
.size OregonRaftReadS24,.-OregonRaftReadS24
