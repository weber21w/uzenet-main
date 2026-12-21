/* Timed menu line using the existing SPI-address/mixer HSYNC hook.
 * r6/r7/r12: 24-bit panorama address; r11=READ; r2=0.
 * r4:r5: next descriptor source; r8:r9: flash pointer for following row.
 * r20:r21: inactive buffer write pointer; r14: active buffer high byte.
 * Both descriptor buffers begin at xxE1 (0x0ce1 / 0x0de1).
 * r25: current tile row 0..7. No foreground/C ABI register contract.
 * A standalone CALL plus line is 1820 cycles. Frame loop reserves 3 more
 * cycles by setting FC_FRONT_PADDING three below its standalone value.
 */
#include <avr/io.h>
#ifndef FC_FRONT_PADDING
#define FC_FRONT_PADDING 27
#endif
.section .text.FullColorFrontLine,"ax",@progbits
.global FullColorFrontLine
.type FullColorFrontLine,@function
FullColorFrontLine:
    call fc_front_hsync_spi
    movw r30,r4
    movw r26,r20
    cpi r25,7
    breq 1f
    .rept 4
    ld r18,Z+
    st X+,r18
    .endr
    rjmp 2f
1:  .rept 3
    ld r18,Z+
    st X+,r18
    .endr
    .rept 5
    nop
    .endr
2:  movw r4,r30
    movw r20,r26
    ldi r24,62
    add r6,r24
    adc r7,r2
    adc r12,r2
    out _SFR_IO_ADDR(SPDR),r2
    ldi r24,5
3:  dec r24
    brne 3b
    nop
    in r26,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    ldi r28,0xe1
    mov r29,r14
    ld r30,Y+
    ldi r19,6
    add r19,r25
    mov r31,r19
    ldi r27,5
    clr r17
    cpi r30,64
    call FullColorFrontPixels
    sbi _SFR_IO_ADDR(PORTA),4
    inc r25
    cpi r25,8
    breq 5f
    .rept 12
    nop
    .endr
    rjmp 6f
5:  clr r25
    ldi r20,0xe1
    mov r21,r14
    ldi r24,1
    eor r14,r24
    movw r30,r8
    lpm r4,Z+
    lpm r5,Z+
    movw r8,r30
6:  ldi r24,FC_FRONT_PADDING/3
4:  dec r24
    brne 4b
    .rept FC_FRONT_PADDING%3
    nop
    .endr
    ret
.size FullColorFrontLine,.-FullColorFrontLine
