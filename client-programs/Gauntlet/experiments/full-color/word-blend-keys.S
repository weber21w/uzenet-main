/* Merge/encode visible groups into the staged 2..3 tile packets. Keys and
 * packets use page-five scratch; the source/room palette stay intact.
 * C ABI: context r25:r24, active group mask r22, head parity r20,
 * group count r18. Result r24 = encoder status. SPI remains interruptible.
 */
#include "word-scratch.h"
#if (FC_WORD_KEYS & 255)+10 > 256
#error Five keys must fit in one SRAM page for the low-byte cursor
#endif
.section .text.FullColorWordBlendKeys,"ax",@progbits
.global FullColorWordBlendKeys
.type FullColorWordBlendKeys,@function
FullColorWordBlendKeys:
    .irp n,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r12,r24
    mov r14,r22
    mov r15,r20
    mov r16,r18
    add r16,r15
    /* r15 is the absolute half index; r17 walks the five staged keys. */
    ldi r17,lo8(FC_WORD_KEYS)
    ldi r28,lo8(FC_WORD_PACKETS)
    ldi r29,hi8(FC_WORD_PACKETS)
.Lblend_group:
    lsr r14
    brcc .Lblend_next
    mov r30,r17
    ldi r31,hi8(FC_WORD_KEYS)
    ld r24,Z+
    ld r25,Z
    ld r22,Y
    sbrc r15,0
    rjmp .Lblend_right
    swap r22
    andi r22,15
    ldd r20,Y+1
    rjmp .Lblend_merge
.Lblend_right:
    andi r22,15
    ldd r20,Y+2
.Lblend_merge:
    call FullColorWordMerge
    movw r22,r24
    movw r24,r12
    call FullColorWordEncode
    tst r24
    brne .Lblend_return
    ld r18,Y
    sbrc r15,0
    rjmp .Lblend_store_right
    andi r18,15
    swap r23
    or r18,r23
    std Y+1,r22
    rjmp .Lblend_store_page
.Lblend_store_right:
    andi r18,240
    or r18,r23
    std Y+2,r22
.Lblend_store_page:
    st Y,r18
.Lblend_next:
    subi r17,-2
    inc r15
    cp r15,r16
    brsh .Lblend_done
    /* Advance a packet after its right half, including skipped groups. */
    sbrs r15,0
    adiw r28,3
    rjmp .Lblend_group
.Lblend_done:
    clr r24
.Lblend_return:
    .irp n,29,28,17,16,15,14,13,12
    pop r\n
    .endr
    ret
.size FullColorWordBlendKeys,.-FullColorWordBlendKeys
