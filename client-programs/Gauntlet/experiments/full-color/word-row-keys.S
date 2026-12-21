/* Expand one 16-pixel 4bpp source row into five four-pixel alpha keys.
 * C ABI: source r25:r24, fine X r22 (0..3); keys at 0x5a0 (10 bytes),
 * return r24 is the five-bit mask of nontransparent keys.
 * Index zero stays transparent; opaque black is still a nonzero index.
 * Keys are native little-endian 16-bit values, left pixel in the high nibble.
 * Entirely foreground work, no SPI, new SRAM or saved-register frame.
 */
#include "word-scratch.h"
.section .text.FullColorWordRowKeys,"ax",@progbits
.global FullColorWordRowKeys
.type FullColorWordRowKeys,@function
.macro word_key_opaque low,high,bit
    or \low,\high
    breq 1f
    ori r24,\bit
1:
.endm
FullColorWordRowKeys:
    movw r26,r24
    clr r24
    ldi r30,lo8(FC_WORD_KEYS)
    ldi r31,hi8(FC_WORD_KEYS)
    andi r22,3
    sbrc r22,0
    rjmp .Lkeys_odd
    sbrc r22,1
    rjmp .Lkeys_even2
    .irp bit,1,2,4,8
    ld r19,X+
    ld r18,X+
    st Z+,r18
    st Z+,r19
    word_key_opaque r18,r19,\bit
    .endr
    st Z+,r1
    st Z,r1
    ret
.Lkeys_even2:
    ld r18,X+
    st Z+,r18
    st Z+,r1
    word_key_opaque r18,r1,1
    .irp bit,2,4,8
    ld r19,X+
    ld r18,X+
    st Z+,r18
    st Z+,r19
    word_key_opaque r18,r19,\bit
    .endr
    ld r19,X
    st Z+,r1
    st Z,r19
    word_key_opaque r19,r1,16
    ret
.macro word_shift_pair
    ld r18,X+
    mov r19,r18
    swap r19
    andi r19,15
    or r19,r20
    swap r18
    andi r18,240
    ld r21,X+
    mov r22,r21
    swap r22
    andi r22,15
    or r22,r18
    st Z+,r22
    st Z+,r19
    or r22,r19
    breq 1f
    or r24,r23
1:
    mov r20,r21
    swap r20
    andi r20,240
.endm
.Lkeys_odd:
    /* Share shifted packing; r23 visits key bits up to16 and r25 keeps
     * the fine-X head. Neither source bytes nor the keys need rereading. */
    mov r25,r22
    ldi r23,1
    clr r20
    cpi r25,1
    breq .Lkeys_odd_loop
    ld r20,X+
    mov r18,r20
    swap r18
    andi r18,15
    st Z+,r18
    st Z+,r1
    word_key_opaque r18,r1,1
    swap r20
    andi r20,240
    ldi r23,2
.Lkeys_odd_loop:
    word_shift_pair
    lsl r23
    sbrs r23,4
    rjmp .Lkeys_odd_loop
    sbrs r25,1
    rjmp .Lkeys_odd1_tail
    ld r18,X
    mov r19,r18
    swap r19
    andi r19,15
    or r19,r20
    swap r18
    andi r18,240
    st Z+,r18
    st Z,r19
    word_key_opaque r18,r19,16
    ret
.Lkeys_odd1_tail:
    st Z+,r1
    st Z,r20
    word_key_opaque r20,r1,16
    ret
.size FullColorWordRowKeys,.-FullColorWordRowKeys
