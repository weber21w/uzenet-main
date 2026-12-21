/* Lookup a room-index four-pixel key in the SPI dictionary.
 * C ABI: key r25:r24, current generation tag r22 (0x10..0xf0);
 * uint32 result r25:r22 = [code,page,slot_hi,slot_lo].
 * An empty entry returns page 255 and its insertion slot. A full table
 * returns slot 65535. Odd probing visits all 2048 slots before reporting full.
 * The raw entry read consumes RX before starting the next transfer.
 * An HSYNC interrupt may land between any two foreground instructions;
 * starting TX first could let its result overwrite the unread RX byte.
 */
#include <avr/io.h>
#include "word-layout.h"
.section .text.FullColorWordFind,"ax",@progbits
.global FullColorWordFind
.type FullColorWordFind,@function
.macro word_find_wait cycles
    .rept (\cycles)/2
    rjmp .
    .endr
    .rept (\cycles)%2
    nop
    .endr
.endm
FullColorWordFind:
    .irp n,14,15,28,29
    push r\n
    .endr
    movw r26,r24
    mov r30,r22
    /* Hash arithmetic fills the command/bank transfer waits on the first
     * probe. No receive data is pending during these address transfers. */
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,3
    out _SFR_IO_ADDR(SPDR),r18
    /* ((key * 0x9e37) & 65535) >> 5. Only low product bits matter. */
    ldi r18,0x37
    mul r24,r18
    movw r14,r0
    mul r25,r18
    add r15,r0
    ldi r18,0x9e
    mul r24,r18
    add r15,r0
    clr r1
    ldi r18,3
    rjmp . /* 15 cycles after the command OUT, before the bank OUT. */
    out _SFR_IO_ADDR(SPDR),r18
    .rept 5
    lsr r15
    ror r14
    .endr
    ldi r28,0
    ldi r29,8
    movw r22,r14
    .rept 2
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    rjmp .Lword_find_address_high
.Lword_find_probe:
    movw r22,r14
    .rept 2
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r24,3
    out _SFR_IO_ADDR(SPDR),r24
    word_find_wait 15
    out _SFR_IO_ADDR(SPDR),r24
    word_find_wait 15
.Lword_find_address_high:
    out _SFR_IO_ADDR(SPDR),r23
    /* Keep the odd probe step in call-clobbered registers. These five
     * useful cycles replace address-transfer idle time on every probe. */
    mov r21,r26
    eor r21,r27
    ori r21,1
    mov r31,r27
    andi r31,7
    word_find_wait 10
    out _SFR_IO_ADDR(SPDR),r22
    word_find_wait 15
    out _SFR_IO_ADDR(SPDR),r1
    word_find_wait 16
    in r18,_SFR_IO_ADDR(SPDR)
.global fc_word_find_clock1,fc_word_find_clock2,fc_word_find_clock3
fc_word_find_clock1:
    out _SFR_IO_ADDR(SPDR),r1
    word_find_wait 16
    in r19,_SFR_IO_ADDR(SPDR)
fc_word_find_clock2:
    out _SFR_IO_ADDR(SPDR),r1
    word_find_wait 16
    in r20,_SFR_IO_ADDR(SPDR)
    /* A miss needs only key+page/tag. Fetch its code byte only on a hit. */
    cpi r20,255
    breq .Lword_find_empty
    mov r24,r20
    andi r24,240
    breq .Lword_find_live
    cp r24,r30
    brne .Lword_find_empty
.Lword_find_live:
    cp r18,r26
    cpc r19,r27
    breq .Lword_find_hit
    sbi _SFR_IO_ADDR(PORTA),4
    sbiw r28,1
    breq .Lword_find_full
    add r14,r21
    adc r15,r31
    ldi r18,7
    and r15,r18
    rjmp .Lword_find_probe
.Lword_find_hit:
fc_word_find_clock3:
    out _SFR_IO_ADDR(SPDR),r1
    /* Eleven useful cycles replace idle time. All lookup state is dead
     * after forming the slot/page result; interrupts can safely nest while
     * the callee-saved frame is unwound. RX still follows16 full cycles. */
    movw r22,r14
    mov r24,r20
    andi r24,15
    .global fc_word_find_restore_yh,fc_word_find_restore_yl
    .global fc_word_find_restore_hi,fc_word_find_restore_lo,fc_word_find_return_wait
fc_word_find_restore_yh:
    pop r29
fc_word_find_restore_yl:
    pop r28
fc_word_find_restore_hi:
    pop r15
fc_word_find_restore_lo:
    pop r14
fc_word_find_return_wait:
    word_find_wait 5
    in r25,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.Lword_find_empty:
    sbi _SFR_IO_ADDR(PORTA),4
    movw r22,r14
    rjmp .Lword_find_missing
.Lword_find_full:
    ldi r22,255
    ldi r23,255
.Lword_find_missing:
    ldi r24,255
    clr r25
.Lword_find_return:
    .irp n,29,28,15,14
    pop r\n
    .endr
    ret
.size FullColorWordFind,.-FullColorWordFind

