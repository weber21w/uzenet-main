/* u16 JnbForegroundVisible(u16 x,u16 y,u8 flip)
 * r25:24=x, r23:22=y, r20=flip. Return a 16-pixel visible mask.
 * Foreground preparation under the SPI loading guard; interrupts stay on.
 * SPI is F_CPU/2. Only call-clobbered registers change; r1 survives.
 */
#include <avr/io.h>
.macro FG_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.endm
.section .text.JnbForegroundVisible,"ax",@progbits
#ifdef JNB_FOREGROUND_BENCHMARK
/* Test-only entry reproduces the previous routine, sharing its exact SPI
 * body but bypassing the new presence check. No extra production code. */
.global JnbForegroundVisiblePrevious
.type JnbForegroundVisiblePrevious,@function
JnbForegroundVisiblePrevious:
    ldi r18,hi8(352)
    cpi r24,lo8(352)
    cpc r25,r18
    brsh .Lfg_previous_outside
    tst r23
    breq .Lfg_read
.Lfg_previous_outside:
    ldi r24,255
    ldi r25,255
    ret
.size JnbForegroundVisiblePrevious,.-JnbForegroundVisiblePrevious
#endif
.global JnbForegroundVisible
.type JnbForegroundVisible,@function
JnbForegroundVisible:
    ldi r18,hi8(352)
    cpi r24,lo8(352)
    cpc r25,r18
    brsh .Lfg_outside
    tst r23
    breq .Lfg_inside
.Lfg_outside:
    ldi r24,255
    ldi r25,255
    ret
.Lfg_inside:
    /* A conservative flash map covers this 32x8 cell and its right neighbor.
     * Empty cells need no SPI transaction, regardless of bit shift or flip. */
    movw r18,r24
    .rept 5
        lsr r19
        ror r18
    .endr
    mov r21,r22
    lsr r21
    lsr r21
    lsr r21
    ldi r19,11
    mul r21,r19
    movw r30,r0
    clr r1
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(jnb_foreground_presence))
    sbci r31,hi8(-(jnb_foreground_presence))
    lpm r18,Z
    tst r18
    brne .Lfg_read
    ldi r24,255
    ldi r25,255
    ret
.Lfg_read:
    mov r21,r24
    andi r21,7
    .rept 3
        lsr r25
        ror r24
    .endr
    mov r18,r24
    ldi r19,44
    mul r22,r19
    add r0,r24
    adc r1,r25
    movw r24,r0
    clr r1
    subi r25,lo8(-0xd0)
    lds r22,jnb_ram_banks
    dec r22
    ldi r19,3
    cbi _SFR_IO_ADDR(PORTA),PA4
    FG_SEND r19
    FG_SEND r22
    FG_SEND r25
    FG_SEND r24
    FG_SEND r1
    in r19,_SFR_IO_ADDR(SPDR)
    FG_SEND r1
    in r24,_SFR_IO_ADDR(SPDR)
    FG_SEND r1
    in r22,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),PA4
    mov r25,r19
    cpi r18,43
    brlo 2f
    clr r24
2:  cpi r18,42
    brlo 3f
    clr r22
3:  tst r21
    breq 5f
4:  lsl r22
    rol r24
    rol r25
    dec r21
    brne 4b
5:  com r24
    com r25
    tst r20
    breq 6f
    /* Fixed 32-clock reversal replaces a 16-iteration C loop. */
    .irp bit,0,1,2,3,4,5,6,7
        bst r24,\bit
        bld r19,7-\bit
        bst r25,\bit
        bld r18,7-\bit
    .endr
    mov r24,r18
    mov r25,r19
6:  ret
.size JnbForegroundVisible,.-JnbForegroundVisible

/* The caller has conservatively checked the entire strip's flash map.
 * Retain row bounds checks for general strips and 16-bit coordinate wrap. */
.global JnbForegroundVisibleKnown
.type JnbForegroundVisibleKnown,@function
JnbForegroundVisibleKnown:
    ldi r18,hi8(352)
    cpi r24,lo8(352)
    cpc r25,r18
    brlo .Lfg_known_x
    rjmp .Lfg_outside
.Lfg_known_x:
    tst r23
    brne .Lfg_known_outside
    rjmp .Lfg_read
.Lfg_known_outside:
    rjmp .Lfg_outside
.size JnbForegroundVisibleKnown,.-JnbForegroundVisibleKnown
