/* Bounded flash tile restoration. GPL-3.0-or-later.
 * r24=y, r22=physical byte x, r21:r20=count (1..256); work[] destination.
 * All scratch registers; the byte counter also represents the full 256-byte
 * startup row when zero. Renderer calls restore at most 64 bytes.
 */
#include <avr/io.h>
#include "background_constants.inc"
#include "avr/sprite_layout.inc"
.section .text.background_restore
.global background_restore
background_restore:
    mov r25,r24
    andi r25,15
    lsl r25
    lsl r25
    lsl r25
    lds r21,jungle_stream_row
    cp r24,r21
    brlo .Lbackground_pending_row
    ldi r21,255
    rjmp .Lbackground_row_ready
.Lbackground_pending_row:
    lds r21,jungle_stream_slot
.Lbackground_row_ready:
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
    add ZL,r23
    adc ZH,r1
    ld r18,Z
    /* Temporary opaque tiles also override a partially streamed column. */
    cpi r18,OPAQUE_SPRITE_FIRST
    brsh .Lbackground_tile
    cp r23,r21
    brne .Lbackground_tile
    lds r18,jungle_stream_column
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
    /* Opaque sprites are contiguous 128-byte tiles. */
    cpi r18,OPAQUE_SPRITE_FIRST
    brlo .Lbackground_plain_atlas
    subi ZL,lo8(-(sprite_pixels+OPAQUE_SPRITE_OFFSET-OPAQUE_SPRITE_FIRST*128))
    sbci ZH,hi8(-(sprite_pixels+OPAQUE_SPRITE_OFFSET-OPAQUE_SPRITE_FIRST*128))
    rjmp .Lbackground_atlas_ready
.Lbackground_plain_atlas:
    subi ZL,lo8(-(background_pixels))
    sbci ZH,hi8(-(background_pixels))
.Lbackground_atlas_ready:
    ldi r19,8
    sub r19,r23
    tst r20
    breq .Lbackground_size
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
    breq .Lbackground_done
    rjmp .Lbackground_next
.Lbackground_done:
    ret
