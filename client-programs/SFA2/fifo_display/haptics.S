/* SFA2 haptics, GPL-3.0-or-later. Byte requests are published atomically;
 * vertical blank owns remaining duration and the controller extension wire.
 * haptics.c is the native behavioral oracle, not an AVR build input.
 */
#include <avr/io.h>
#include "network_layout.h"
.section .bss.sfa_haptics,"aw",@nobits
.global haptic_request
haptic_request: .space 2
.section .data.sfa_haptics,"aw",@progbits
.global haptic_remaining
haptic_remaining: .byte 1,1
.section .progmem.sfa_haptics,"a",@progbits
haptic_pulses: .byte 0,0x44,0x47,0xca,0xca,0x83,0x83,0x83,0,0,0,0x44

.section .text.HapticEvent,"ax",@progbits
.global HapticEvent
.type HapticEvent,@function
HapticEvent:
#if SFA2_NET
    lds r18,network
    tst r18
    breq 1f
    lds r18,network+NS_SEAT
    cp r24,r18
    brne 4f
    clr r24
    rjmp 2f
1:
#endif
    lds r18,game_mode
    tst r18
    brne 2f
    tst r24
    brne 4f
2:  cpi r22,12
    brsh 4f
    ldi r30,lo8(haptic_pulses)
    ldi r31,hi8(haptic_pulses)
    add r30,r22
    adc r31,r1
    lpm r18,Z
    tst r18
    breq 4f
    ldi r30,lo8(haptic_request)
    ldi r31,hi8(haptic_request)
    add r30,r24
    adc r31,r1
    st Z,r18
4:  ret
.size HapticEvent,.-HapticEvent

.section .text.HapticStop,"ax",@progbits
.global HapticStop
.type HapticStop,@function
HapticStop:
    ldi r24,1
    sts haptic_request,r24
    sts haptic_request+1,r24
    ret
.size HapticStop,.-HapticStop

.section .text.HapticTick,"ax",@progbits
.global HapticTick
.type HapticTick,@function
HapticTick:
    ldi r30,lo8(haptic_request)
    ldi r31,hi8(haptic_request)
    ldi r26,lo8(haptic_remaining)
    ldi r27,hi8(haptic_remaining)
    clr r18
.Ltick:
    ld r20,Z
    tst r20
    breq .Lage
    st Z,r1
    mov r21,r20
    andi r21,63
    st X,r21
    rjmp .Lsend
.Lage:
    ld r21,X
    tst r21
    breq .Lnext
    dec r21
    st X,r21
    brne .Lnext
.Lsend:
    andi r20,192
    swap r20
    lsr r20
    ori r20,64
    sbrc r18,0
    ori r20,8
    cbi _SFR_IO_ADDR(PORTA),3
    sbi _SFR_IO_ADDR(PORTA),2
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    cbi _SFR_IO_ADDR(PORTA),2
    sbi _SFR_IO_ADDR(PORTA),3
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    lpm r0,Z
    ldi r22,16
.Lbit:
    sbrs r20,7
    rjmp .Lzero
    sbi _SFR_IO_ADDR(PORTA),2
    rjmp .Lclock
.Lzero:
    cbi _SFR_IO_ADDR(PORTA),2
.Lclock:
    cbi _SFR_IO_ADDR(PORTA),3
    lpm r0,Z
    sbi _SFR_IO_ADDR(PORTA),3
    lsl r20
    dec r22
    cpi r22,8
    brne 1f
    ldi r20,1
1:  tst r22
    brne .Lbit
    cbi _SFR_IO_ADDR(PORTA),2
.Lnext:
    adiw r26,1
    adiw r30,1
    inc r18
    cpi r18,2
    brne .Ltick
    ret
.size HapticTick,.-HapticTick
