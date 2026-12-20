/* Isolated native BG palette/tile/opacity fixture, not a raster or game. */
#include <avr/io.h>
.global spy_rgb_bg_pairs
.set spy_rgb_bg_pairs,0xd80
.section .progmem.rgb_bg_chr,"a",@progbits
.Lchr: .incbin "../data/ram13/chr-packed2.bin"
.section .bss
.global bg_records,bg_opacity,bg_palette_input,bg_sprite_colors,bg_operation,bg_count,bg_mask
bg_records: .skip 48*4 /* u16 CHR tile, palette index, pixel row */
bg_opacity: .skip 48*8
bg_palette_input: .skip 16
bg_sprite_colors: .skip 12
bg_operation: .skip 1 /* 0 palette; 1 fast tiles; 2 tiles+opacity; 3 rows */
bg_count: .skip 1
bg_mask: .skip 1
.section .text.main,"ax",@progbits
.global main,bg_ready,bg_done,bg_palette_done
.global bg_fast_done,bg_masked_done,bg_row_done
.global bg_fetch_done,bg_sprite_palette_done
main:
    cli
bg_ready:
    lds r18,bg_operation
    tst r18
    brne .Lbatch
    ldi r24,lo8(bg_palette_input)
    ldi r25,hi8(bg_palette_input)
    lds r22,bg_mask
    call spy_rgb_make_bg_palette
bg_palette_done:
    rjmp bg_done
.Lbatch:
    cpi r18,7
    brne .Lnot_sprite_palette
    ldi r24,lo8(bg_palette_input)
    ldi r25,hi8(bg_palette_input)
    ldi r22,lo8(bg_sprite_colors)
    ldi r23,hi8(bg_sprite_colors)
    lds r20,bg_mask
    call spy_rgb_make_sprite_palette
bg_sprite_palette_done:
    rjmp bg_done
.Lnot_sprite_palette:
    cpi r18,4
    breq .Lgo_palette_batch
    cpi r18,6
    brne .Ltile_batch
.Lgo_palette_batch:
    rjmp .Lpalette_batch
.Ltile_batch:
    ldi r28,lo8(bg_records)
    ldi r29,hi8(bg_records)
    lds r2,bg_count
    clr r14
    ldi r18,1
    mov r15,r18
    ldi r18,lo8(bg_opacity)
    ldi r19,hi8(bg_opacity)
    movw r16,r18
.Ltile:
    ld r22,Y+
    ld r23,Y+
    ld r20,Y+
    ld r21,Y+
    .rept 4
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(.Lchr))
    sbci r23,hi8(-(.Lchr))
    movw r24,r14
    lds r18,bg_operation
    cpi r18,1
    breq .Lfast
    cpi r18,2
    breq .Lmasked
    lsl r21
    add r22,r21
    adc r23,r1
    cpi r18,5
    brne .Lrow
    push r14
    push r16
    movw r24,r22
    mov r22,r20
    call spy_rgb_fetch_sprite_row
bg_fetch_done:
    mov r18,r16
    mov r19,r14
    pop r16
    pop r14
    movw r26,r14
    st X+,r18
    st X,r19
    rjmp .Lnext
.Lrow:
    call spy_rgb_expand_bg_row
bg_row_done:
    movw r30,r16
    st Z,r24
    rjmp .Lnext
.Lmasked:
    movw r18,r16
    call spy_rgb_expand_bg_tile_masked
bg_masked_done:
    rjmp .Lnext
.Lfast:
    call spy_rgb_expand_bg_tile
bg_fast_done:
.Lnext:
    ldi r18,64
    add r14,r18
    adc r15,r1
    ldi r18,8
    add r16,r18
    adc r17,r1
    dec r2
    breq bg_done
    rjmp .Ltile
bg_done:
    rjmp bg_ready
.Lpalette_batch:
    ldi r28,lo8(bg_records)
    ldi r29,hi8(bg_records)
    lds r2,bg_count
    clr r14
    ldi r18,1
    mov r15,r18
.Lpalette_case:
    movw r24,r28
    lds r18,bg_operation
    cpi r18,6
    brne .Lbg_palette_case
    movw r22,r14
    lds r20,bg_mask
    call spy_rgb_make_sprite_palette
    rjmp .Lpalette_case_done
.Lbg_palette_case:
    lds r22,bg_mask
    call spy_rgb_make_bg_palette
    movw r26,r14
    ldi r30,lo8(spy_rgb_bg_pairs)
    ldi r31,hi8(spy_rgb_bg_pairs)
    ldi r18,128
.Lcopy_palette:
    ld r0,Z+
    st X+,r0
    dec r18
    brne .Lcopy_palette
.Lpalette_case_done:
    movw r14,r26
    adiw r28,16
    dec r2
    brne .Lpalette_case
    rjmp bg_done
