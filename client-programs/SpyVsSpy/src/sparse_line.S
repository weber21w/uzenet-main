/* Native source NT/CHR/live OAM -> lossless sparse identity line.
 * r25:r24=workspace, r22=PPUCTRL, r20=PPUMASK, r18=Y(0..239).
 * Return r24=status (0, 1 encoding capacity, 2 invalid Y), r22=length.
 * Preserve r2-r17/Y/r1=0. Caller owns SPI and a stable PPU/OAM snapshot.
 * No source state or external memory writes. Grayscale/emphasis remain
 * palette-LUT concerns; identity/opacity/priority are independent of RGB.
 * Uses the full resident source RAM at SPY_RESIDENT_STATE_BASE, never tiles
 * or OAM copied over that source image. Both 8x8 and 8x16 sprites supported.
 */
#include "sparse_config.h"
#include "resident_state.h"
#include "ppu_config.h"
#include "../data/stream/config.inc"
.section .text.spy_sparse_line,"ax",@progbits
.global spy_sparse_line
spy_sparse_line:
    cpi r18,240
    brlo .Lsparse_y_valid
    ldi r24,2
    clr r22
    ret
.Lsparse_y_valid:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    /* NT tile-row address and its eight corresponding attribute bytes. */
    mov r22,r2
    andi r22,248
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r22,lo8(-(SPY_PPU_NAMETABLES))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES))
    sbrc r3,0
    subi r23,lo8(-4)
    movw r8,r22
    mov r22,r2
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    lsl r22
    lsl r22
    lsl r22
    clr r23
    subi r22,lo8(-(SPY_PPU_NAMETABLES+960))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES+960))
    sbrc r3,0
    subi r23,lo8(-4)
    movw r10,r22
    clr r5
.Lsparse_bg_cell:
    mov r18,r5
    andi r18,3
    brne .Lsparse_bg_have_attribute
    mov r18,r5
    lsr r18
    lsr r18
    movw r22,r10
    add r22,r18
    adc r23,r1
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    mov r6,r24
.Lsparse_bg_have_attribute:
    mov r18,r6
    sbrc r2,4
    swap r18
    sbrs r5,1
    rjmp .Lsparse_bg_palette
    lsr r18
    lsr r18
.Lsparse_bg_palette:
    andi r18,3
    sbrc r5,0
    rjmp .Lsparse_bg_visibility
    mov r19,r5
    lsr r19
    SPARSE_PTR r30,r31,SPY_SPARSE_PALETTE_ROW
    add r30,r19
    adc r31,r1
    st Z,r18
.Lsparse_bg_visibility:
    sbrs r4,3
    rjmp .Lsparse_bg_blank
    tst r5
    brne .Lsparse_bg_read
    sbrs r4,1
    rjmp .Lsparse_bg_blank
.Lsparse_bg_read:
    movw r22,r8
    add r22,r5
    adc r23,r1
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    mov r18,r2
    andi r18,7
    clr r20
    sbrc r3,4
    inc r20
    rcall .Lsparse_chr_row
    rjmp .Lsparse_bg_expand
.Lsparse_bg_blank:
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    st Z+,r1
    st Z+,r1
    st Z+,r1
    st Z,r1
.Lsparse_bg_expand:
    mov r18,r5
    ldi r19,8
    mul r18,r19
    movw r26,r14
    add r26,r0
    adc r27,r1
    clr r1
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    ldi r18,4
    mov r12,r18
.Lsparse_bg_pair:
    ld r20,Z+
    mov r18,r20
    andi r18,3
    breq .Lsparse_bg_even
    ori r18,64
.Lsparse_bg_even:
    st X+,r18
    swap r20
    mov r18,r20
    andi r18,3
    breq .Lsparse_bg_odd
    ori r18,64
.Lsparse_bg_odd:
    st X+,r18
    dec r12
    brne .Lsparse_bg_pair
    inc r5
    ldi r18,32
    cp r5,r18
    SPARSE_FAR_NE .Lsparse_bg_cell
    clr r13
    sbrs r4,4
    rjmp .Lsparse_line_encode
    clr r5
.Lsparse_sprite:
    ldi r18,8
    cp r13,r18
    SPARSE_FAR_HS .Lsparse_line_encode
    mov r18,r5
    ldi r19,4
    mul r18,r19
    ldi r26,lo8(SPY_RESIDENT_STATE_BASE+0x200)
    ldi r27,hi8(SPY_RESIDENT_STATE_BASE+0x200)
    add r26,r0
    adc r27,r1
    clr r1
    ld r18,X+
    cp r18,r2
    SPARSE_FAR_HS .Lsparse_sprite_next
    mov r16,r2
    sub r16,r18
    dec r16
    ldi r19,8
    sbrc r3,5
    ldi r19,16
    cp r16,r19
    SPARSE_FAR_HS .Lsparse_sprite_next
    inc r13
    ld r24,X+
    ld r6,X+
    ld r7,X
    sbrs r6,7
    rjmp .Lsparse_sprite_row
    dec r19
    sub r19,r16
    mov r16,r19
.Lsparse_sprite_row:
    clr r20
    sbrc r3,5
    rjmp .Lsparse_sprite_tall
    sbrc r3,3
    inc r20
    rjmp .Lsparse_sprite_chr
.Lsparse_sprite_tall:
    mov r20,r24
    andi r20,1
    andi r24,254
    sbrc r16,3
    subi r24,255
.Lsparse_sprite_chr:
    mov r18,r16
    andi r18,7
    rcall .Lsparse_chr_row
    clr r12
.Lsparse_sprite_pixel:
    mov r18,r7
    add r18,r12
    brcc .Lsparse_sprite_in_bounds
    rjmp .Lsparse_sprite_pixel_next
.Lsparse_sprite_in_bounds:
    mov r10,r18
    cpi r18,8
    brsh .Lsparse_sprite_left_ok
    sbrs r4,2
    rjmp .Lsparse_sprite_pixel_next
.Lsparse_sprite_left_ok:
    mov r18,r12
    sbrs r6,6
    rjmp .Lsparse_sprite_source_x
    ldi r18,7
    sub r18,r12
.Lsparse_sprite_source_x:
    mov r19,r18
    lsr r19
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    add r30,r19
    adc r31,r1
    ld r19,Z
    sbrc r18,0
    swap r19
    andi r19,3
    breq .Lsparse_sprite_pixel_next
    mov r18,r19
    movw r30,r14
    add r30,r10
    adc r31,r1
    ld r19,Z
    sbrc r19,7
    rjmp .Lsparse_sprite_pixel_next
    ori r19,128
    st Z,r19
    sbrs r6,5
    rjmp .Lsparse_sprite_draw
    sbrc r19,6
    rjmp .Lsparse_sprite_pixel_next
.Lsparse_sprite_draw:
    mov r20,r6
    andi r20,3
    mov r21,r20
    lsl r20
    add r20,r21
    add r20,r18
    subi r20,253
    andi r19,192
    or r19,r20
    st Z,r19
.Lsparse_sprite_pixel_next:
    inc r12
    ldi r18,8
    cp r12,r18
    SPARSE_FAR_NE .Lsparse_sprite_pixel
.Lsparse_sprite_next:
    inc r5
    ldi r18,64
    cp r5,r18
    SPARSE_FAR_NE .Lsparse_sprite
.Lsparse_line_encode:
    SPARSE_PTR r30,r31,SPY_SPARSE_ADMITTED
    st Z,r13
.global spy_sparse_line_composed
spy_sparse_line_composed: /* all identity/opacity/ownership bytes, before packing */
    movw r24,r14
    call spy_sparse_encode
    SPARSE_LEAVE

/* r24=tile, r18=row0..7, r20=bank0..1. Read original decoded CHR row. */
.Lsparse_chr_row:
    ldi r19,32
    mul r24,r19
    movw r22,r0
    clr r1
    lsl r18
    lsl r18
    add r22,r18
    adc r23,r1
    tst r20
    breq .Lsparse_chr_bank
    subi r23,lo8(-32)
.Lsparse_chr_bank:
    subi r22,lo8(-(SPY_STREAM_CHR_OFFSET))
    sbci r23,hi8(-(SPY_STREAM_CHR_OFFSET))
    clr r24
    SPARSE_PTR r20,r21,SPY_SPARSE_CHR_ROW
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ret
