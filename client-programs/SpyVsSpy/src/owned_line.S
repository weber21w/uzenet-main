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
#include "owned_config.h"
#undef SPY_SPARSE_PALETTE_ROW
#undef SPY_SPARSE_CHR_ROW
#define SPY_SPARSE_PALETTE_ROW SPY_OWNED_PALETTE_ROW
#define SPY_SPARSE_CHR_ROW SPY_OWNED_CHR_ROW
#define SPY_RESIDENT_STATE_BASE (spy_owned_oam-0x200)
#include "resident_state.h"
#include "ppu_config.h"
#include "../data/stream/config.inc"
.section .text.spy_owned_line_compose,"ax",@progbits
.global spy_owned_line_compose
spy_owned_line_compose:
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
    lds r18,spy_owned_bg_rebuild
    tst r18
    brne .Lowned_rebuild_background
    rjmp .Lowned_background_ready
.Lowned_rebuild_background:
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
    ldi r18,6
    mov r5,r18
.Lsparse_bg_cell:
    mov r18,r5
    cpi r18,6
    breq .Lsparse_read_first_attribute
    andi r18,3
    brne .Lsparse_bg_have_attribute
.Lsparse_read_first_attribute:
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
    subi r26,48
    sbci r27,0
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
    ldi r18,26
    cp r5,r18
    SPARSE_FAR_NE .Lsparse_bg_cell
    movw r24,r14
    call spy_owned_background_store
.Lowned_background_ready:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_owned_pair_compose
    SPARSE_LEAVE

/* r24=tile, r18=row0..7, r20=bank0..1. Read original decoded CHR row. */
.global spy_owned_chr_row
spy_owned_chr_row:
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
