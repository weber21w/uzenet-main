/* Bounded flash tile restoration. GPL-3.0-or-later.
 * r24=y, r22=physical byte x, r21:r20=count; destination is work[]. */
#include <avr/io.h>
#include "background_constants.inc"
.section .text.background_restore
.global background_restore
background_restore:
    push r14
    push r15
    push r16
    push r17
    mov r18,r24
    swap r18
    andi r18,15
    ldi r19,24
    mul r18,r19
    ldi ZL,lo8(background_cache)
    ldi ZH,hi8(background_cache)
    add ZL,r0
    adc ZH,r1
    clr r1
    movw r14,ZL
    mov r25,r24
    andi r25,15
    lsl r25
    lsl r25
    lsl r25
    lds r16,jungle_stream_column
    lds r17,jungle_stream_row
    ldi XL,lo8(work)
    ldi XH,hi8(work)
.Lbackground_next:
    mov r23,r22
    cpi r23,192
    brlo .Lbackground_slot
    subi r23,192
.Lbackground_slot:
    lsr r23
    lsr r23
    lsr r23
    lds r19,jungle_stream_slot
    cp r23,r19
    brne .Lbackground_cached
    cp r24,r17
    brsh .Lbackground_cached
    mov r18,r16
    cpi r18,104
    brsh .Lbackground_blank
    mov r19,r24
    swap r19
    andi r19,15
    ldi ZL,104
    mul r19,ZL
    ldi ZL,lo8(background_map)
    ldi ZH,hi8(background_map)
    add ZL,r0
    adc ZH,r1
    clr r1
    add ZL,r18
    adc ZH,r1
    lpm r18,Z
    rjmp .Lbackground_tile
.Lbackground_cached:
    movw ZL,r14
    add ZL,r23
    adc ZH,r1
    ld r18,Z
    rjmp .Lbackground_tile
.Lbackground_blank:
    ldi r18,BACKGROUND_BLANK_TILE
.Lbackground_tile:
    ldi r19,128
    mul r18,r19
    movw ZL,r0
    clr r1
    add ZL,r25
    adc ZH,r1
    mov r23,r22
    andi r23,7
    add ZL,r23
    adc ZH,r1
    subi ZL,lo8(-(background_pixels))
    sbci ZH,hi8(-(background_pixels))
    ldi r19,8
    sub r19,r23
    tst r21
    brne .Lbackground_size
    cp r20,r19
    brsh .Lbackground_size
    mov r19,r20
.Lbackground_size:
    mov r23,r19
    cpi r19,8
    breq .Lbackground_eight
.Lbackground_copy:
    lpm r18,Z+
    st X+,r18
    dec r19
    brne .Lbackground_copy
    rjmp .Lbackground_advance
.Lbackground_eight:
.rept 8
    lpm r18,Z+
    st X+,r18
.endr
.Lbackground_advance:
    add r22,r23
    sub r20,r23
    sbc r21,r1
    mov r18,r20
    or r18,r21
    breq .Lbackground_done
    rjmp .Lbackground_next
.Lbackground_done:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
