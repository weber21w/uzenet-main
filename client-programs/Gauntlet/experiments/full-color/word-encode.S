/* Find or allocate one exact four-pixel DAC word. Foreground C ABI:
 * context r25:r24, room-index key r23:r22. uint32 return r25:r22:
 * [zero,status,page,code]. Status 1=LUT full, 2=hash/list full.
 * Context layout is asserted by word-compose.h. Dynamic hash pages carry
 * the context's high-nibble generation; returned pages remain physical.
 * No per-insertion reclamation-list write or extra static RAM.
 */
#include "word-layout.h"
#include "word-scratch.h"
.section .text.FullColorWordEncode,"ax",@progbits
.global FullColorWordEncode
.type FullColorWordEncode,@function
FullColorWordEncode:
    .irp n,12,13,28,29
    push r\n
    .endr
    movw r28,r24
    movw r12,r22
    movw r24,r22
    ldd r22,Y+13
    call FullColorWordFind
    cpi r24,255
    breq .Lencode_miss
    mov r22,r25
    mov r23,r24
    clr r24
    rjmp .Lencode_found_return
.Lencode_miss:
    /* Hits never alter allocation registers. Save them only after lookup. */
    .irp n,10,11,14,15,16,17
    push r\n
    .endr
    movw r14,r22
    and r22,r23
    cpi r22,255
    breq .Lencode_hash_full
    ldd r18,Y+5
    cpi r18,2
    brlo .Lencode_space
.Lencode_hash_full:
    ldi r24,2
    rjmp .Lencode_return
.Lencode_space:
    clr r20
    ldd r18,Y+12
    andi r18,1
    breq .Lencode_overlap_done
    /* Compare suffixes of last_key with prefixes of the new key. */
    mov r18,r12
    swap r18
    andi r18,15
    mov r19,r13
    swap r19
    mov r20,r19
    andi r20,240
    or r18,r20
    andi r19,15
    clr r20
    ldd r22,Y+6
    ldd r23,Y+7
    andi r23,15
    cp r22,r18
    cpc r23,r19
    brne 1f
    ldi r20,3
    rjmp .Lencode_overlap_done
1:  cp r22,r13
    brne 2f
    ldi r20,2
    rjmp .Lencode_overlap_done
2:  andi r22,15
    cp r22,r19
    brne .Lencode_overlap_done
    ldi r20,1
.Lencode_overlap_done:
    ldd r10,Y+8
    ldd r11,Y+9
    ldd r21,Y+11
    movw r22,r10
    ldi r18,4
    add r22,r18
    adc r23,r1
    sub r22,r20
    sbc r23,r1
    /* End <=256: the four-pixel code itself must stay <=252. */
    cpi r22,1
    ldi r18,1
    cpc r23,r18
    brlo .Lencode_page_ready
    inc r21
    std Y+11,r21
    std Y+8,r1
    std Y+9,r1
    clr r10
    clr r11
    clr r20
    ldi r22,4
    clr r23
.Lencode_page_ready:
    cpi r21,12
    brlo 3f
    ldi r24,1
    rjmp .Lencode_return
3:  mov r17,r10
    sub r17,r20
    movw r10,r22
    mov r16,r21
    inc r16
    cpi r21,4
    brlo 4f
    inc r16
4:  movw r24,r12
    mov r22,r16
    mov r20,r17
    call FullColorWordColors
    /* Shadow only [136,200) in physical pages6..13: these are the
     * simulator's borrowed bands. All other dynamic DAC bytes remain live
     * in SRAM until reset. A full LUT reload requires reset/restoration. */
    cpi r16,6
    brlo .Lencode_shadow_done
    cpi r17,133
    brlo .Lencode_shadow_done
    cpi r17,200
    brsh .Lencode_shadow_done
    mov r24,r17
    cpi r24,136
    brsh 5f
    ldi r24,136
5:  mov r25,r24
    sub r25,r17
    ldi r18,4
    sub r18,r25
    cpi r17,197
    brlo 6f
    ldi r18,200
    sub r18,r24
6:  mov r22,r24
    mov r23,r16
    subi r23,2
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET))
    ldi r20,lo8(FC_WORD_COLORS)
    ldi r21,hi8(FC_WORD_COLORS)
    add r20,r25
    clr r19
    ldi r24,3
    call SpiRamWriteFrom
.Lencode_shadow_done:
    sts FC_WORD_ENTRY,r12
    sts FC_WORD_ENTRY+1,r13
    ldd r18,Y+13
    or r18,r16
    sts FC_WORD_ENTRY+2,r18
    sts FC_WORD_ENTRY+3,r17
    movw r22,r14
    .rept 2
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET))
    ldi r20,lo8(FC_WORD_ENTRY)
    ldi r21,hi8(FC_WORD_ENTRY)
    ldi r18,4
    clr r19
    ldi r24,3
    call SpiRamWriteFrom
    ldd r24,Y+4
    ldd r25,Y+5
    adiw r24,1
    std Y+4,r24
    std Y+5,r25
    std Y+6,r12
    std Y+7,r13
    std Y+8,r10
    std Y+9,r11
    ldd r24,Y+12
    ori r24,1
    std Y+12,r24
    mov r22,r17
    mov r23,r16
    clr r24
.Lencode_return:
    .irp n,17,16,15,14,11,10
    pop r\n
    .endr
.Lencode_found_return:
    clr r25
    .irp n,29,28,13,12
    pop r\n
    .endr
    ret
.size FullColorWordEncode,.-FullColorWordEncode
