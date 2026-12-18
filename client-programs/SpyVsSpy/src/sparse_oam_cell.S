/* Native original NT/CHR/OAM composition for one eight-pixel destination cell.
 * r25:r24=278-byte workspace, r22=PPUCTRL, r20=PPUMASK, r18=y, r21=cell0..31.
 * Caller owns SPI, supplies spy_sparse_oam[256], and holds source inputs stable.
 * Output: the selected eight identity/opacity/ownership bytes at cell*8,
 * its BG palette selector at256+cell/2, CHR scratch272..275, left276 and total
 * line-admitted sprites277. Other pixels/selectors remain unchanged.
 * r24=status0/2 invalid argument; r22=palette, r23=admitted count on success.
 * Preserve r2-r17/Y/r1=0. No source state or SPI writes. This is renderer glue,
 * not source opcode dispatch. Original first-eight line admission is retained
 * even for transparent, clipped and horizontally unrelated sprite records.
 * Sprite ownership is claimed before behind-BG priority, as in sparse_line.S.
 */
#include "sparse_config.h"
#include "sparse_admit.h"
#include "ppu_config.h"
#include "../data/stream/config.inc"
.section .text.spy_sparse_oam_cell,"ax",@progbits
.global spy_sparse_oam_cell,spy_sparse_oam_cell_cached
spy_sparse_oam_cell:
    clr r19
    rjmp .Lcell_entry
/* Same ABI/results, using caller-owned spy_sparse_admit[12] produced once
 * for this row. It must describe the same stable OAM. Header/index validation
 * happens before any workspace write. Bad cache returns status2/zero results.
 */
spy_sparse_oam_cell_cached:
    ldi r19,1
.Lcell_entry:
    cpi r18,240
    brsh .Lcell_bad_argument
    cpi r21,32
    brlo .Lcell_argument_ok
.Lcell_bad_argument:
    ldi r24,2
    clr r22
    clr r23
    ret
.Lcell_argument_ok:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    mov r5,r21
    mov r11,r19
    tst r11
    breq .Lcell_cache_valid
    lds r18,spy_sparse_admit+SPY_ADMIT_Y
    cp r18,r2
    SPARSE_FAR_NE .Lcell_bad_cache
    lds r18,spy_sparse_admit+SPY_ADMIT_HEIGHT
    mov r19,r3
    andi r19,32
    cp r18,r19
    SPARSE_FAR_NE .Lcell_bad_cache
    lds r18,spy_sparse_admit+SPY_ADMIT_ENABLED
    mov r19,r4
    andi r19,16
    cp r18,r19
    SPARSE_FAR_NE .Lcell_bad_cache
    lds r18,spy_sparse_admit+SPY_ADMIT_COUNT
    cpi r18,9
    SPARSE_FAR_HS .Lcell_bad_cache
    tst r18
    breq .Lcell_cache_valid
    tst r19
    SPARSE_FAR_EQ .Lcell_bad_cache
    ldi r30,lo8(spy_sparse_admit+SPY_ADMIT_INDICES)
    ldi r31,hi8(spy_sparse_admit+SPY_ADMIT_INDICES)
    ldi r21,1
    clr r19
.Lcell_validate_index:
    ld r20,Z+
    cpi r20,64
    SPARSE_FAR_HS .Lcell_bad_cache
    tst r21
    brne .Lcell_first_index
    cp r19,r20
    SPARSE_FAR_HS .Lcell_bad_cache
.Lcell_first_index:
    clr r21
    mov r19,r20
    dec r18
    brne .Lcell_validate_index
.Lcell_cache_valid:
    mov r18,r5
    lsl r18
    lsl r18
    lsl r18
    SPARSE_PTR r30,r31,276
    st Z,r18
    /* Source tile and attribute addressing is the original vertical mirror
     * layout. Read the selected attribute even for an odd/group-middle cell.
     */
    mov r22,r2
    andi r22,248
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r5
    adc r23,r1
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
    mov r18,r5
    lsr r18
    lsr r18
    add r22,r18
    clr r23
    subi r22,lo8(-(SPY_PPU_NAMETABLES+960))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES+960))
    sbrc r3,0
    subi r23,lo8(-4)
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    mov r18,r24
    sbrc r2,4
    swap r18
    sbrs r5,1
    rjmp .Lcell_bg_palette
    lsr r18
    lsr r18
.Lcell_bg_palette:
    andi r18,3
    mov r19,r5
    lsr r19
    SPARSE_PTR r30,r31,SPY_SPARSE_PALETTE_ROW
    add r30,r19
    adc r31,r1
    st Z,r18
    sbrs r4,3
    rjmp .Lcell_bg_blank
    tst r5
    brne .Lcell_bg_read
    sbrs r4,1
    rjmp .Lcell_bg_blank
.Lcell_bg_read:
    movw r22,r8
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    mov r18,r2
    andi r18,7
    clr r20
    sbrc r3,4
    inc r20
    rcall .Lcell_chr_row
    rjmp .Lcell_bg_expand
.Lcell_bg_blank:
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    st Z+,r1
    st Z+,r1
    st Z+,r1
    st Z,r1
.Lcell_bg_expand:
    SPARSE_PTR r30,r31,276
    ld r18,Z
    movw r26,r14
    add r26,r18
    adc r27,r1
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    ldi r18,4
    mov r12,r18
.Lcell_bg_pair:
    ld r20,Z+
    mov r18,r20
    andi r18,3
    breq .Lcell_bg_even
    ori r18,64
.Lcell_bg_even:
    st X+,r18
    swap r20
    mov r18,r20
    andi r18,3
    breq .Lcell_bg_odd
    ori r18,64
.Lcell_bg_odd:
    st X+,r18
    dec r12
    brne .Lcell_bg_pair
    clr r13
    sbrs r4,4
    rjmp .Lcell_done
    tst r11
    breq .Lcell_sprite_uncached_start
    lds r13,spy_sparse_admit+SPY_ADMIT_COUNT
.Lcell_sprite_uncached_start:
    clr r5
.Lcell_sprite:
    tst r11
    breq .Lcell_sprite_scan
    cp r5,r13
    SPARSE_FAR_HS .Lcell_done
    ldi r30,lo8(spy_sparse_admit+SPY_ADMIT_INDICES)
    ldi r31,hi8(spy_sparse_admit+SPY_ADMIT_INDICES)
    add r30,r5
    adc r31,r1
    ld r18,Z
    rjmp .Lcell_sprite_index
.Lcell_sprite_scan:
    ldi r18,8
    cp r13,r18
    SPARSE_FAR_HS .Lcell_done
    mov r18,r5
.Lcell_sprite_index:
    ldi r19,4
    mul r18,r19
    ldi r26,lo8(spy_sparse_oam)
    ldi r27,hi8(spy_sparse_oam)
    add r26,r0
    adc r27,r1
    clr r1
    ld r18,X+
    cp r18,r2
    SPARSE_FAR_HS .Lcell_sprite_next
    mov r16,r2
    sub r16,r18
    dec r16
    ldi r19,8
    sbrc r3,5
    ldi r19,16
    cp r16,r19
    SPARSE_FAR_HS .Lcell_sprite_next
    tst r11
    brne .Lcell_sprite_admitted
    inc r13
.Lcell_sprite_admitted:
    ld r24,X+
    ld r6,X+
    ld r7,X
    /* Cull unrelated X intervals only after source line admission. Both
     * starts are in0..255; a distance >=8 means no shared destination pixel.
     */
    SPARSE_PTR r30,r31,276
    ld r18,Z
    cp r7,r18
    brlo .Lcell_sprite_starts_before
    mov r20,r7
    sub r20,r18
    rjmp .Lcell_sprite_distance
.Lcell_sprite_starts_before:
    mov r20,r18
    sub r20,r7
.Lcell_sprite_distance:
    cpi r20,8
    SPARSE_FAR_HS .Lcell_sprite_next
    sbrs r6,7
    rjmp .Lcell_sprite_row
    dec r19
    sub r19,r16
    mov r16,r19
.Lcell_sprite_row:
    clr r20
    sbrc r3,5
    rjmp .Lcell_sprite_tall
    sbrc r3,3
    inc r20
    rjmp .Lcell_sprite_chr
.Lcell_sprite_tall:
    mov r20,r24
    andi r20,1
    andi r24,254
    sbrc r16,3
    subi r24,255
.Lcell_sprite_chr:
    mov r18,r16
    andi r18,7
    rcall .Lcell_chr_row
    clr r12
.Lcell_sprite_pixel:
    mov r18,r7
    add r18,r12
    brcc .Lcell_sprite_in_bounds
    rjmp .Lcell_sprite_pixel_next
.Lcell_sprite_in_bounds:
    mov r10,r18
    SPARSE_PTR r30,r31,276
    ld r19,Z
    sub r18,r19
    cpi r18,8
    SPARSE_FAR_HS .Lcell_sprite_pixel_next
    mov r18,r10
    cpi r18,8
    brsh .Lcell_sprite_left_ok
    sbrs r4,2
    rjmp .Lcell_sprite_pixel_next
.Lcell_sprite_left_ok:
    mov r18,r12
    sbrs r6,6
    rjmp .Lcell_sprite_source_x
    ldi r18,7
    sub r18,r12
.Lcell_sprite_source_x:
    mov r19,r18
    lsr r19
    SPARSE_PTR r30,r31,SPY_SPARSE_CHR_ROW
    add r30,r19
    adc r31,r1
    ld r19,Z
    sbrc r18,0
    swap r19
    andi r19,3
    breq .Lcell_sprite_pixel_next
    mov r18,r19
    movw r30,r14
    add r30,r10
    adc r31,r1
    ld r19,Z
    sbrc r19,7
    rjmp .Lcell_sprite_pixel_next
    ori r19,128
    st Z,r19
    sbrs r6,5
    rjmp .Lcell_sprite_draw
    sbrc r19,6
    rjmp .Lcell_sprite_pixel_next
.Lcell_sprite_draw:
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
.Lcell_sprite_pixel_next:
    inc r12
    ldi r18,8
    cp r12,r18
    SPARSE_FAR_NE .Lcell_sprite_pixel
.Lcell_sprite_next:
    inc r5
    tst r11
    SPARSE_FAR_NE .Lcell_sprite
    ldi r18,64
    cp r5,r18
    SPARSE_FAR_NE .Lcell_sprite
.Lcell_done:
    SPARSE_PTR r30,r31,SPY_SPARSE_ADMITTED
    st Z,r13
    mov r23,r13
    SPARSE_PTR r30,r31,276
    ld r18,Z
    swap r18
    andi r18,15
    SPARSE_PTR r30,r31,SPY_SPARSE_PALETTE_ROW
    add r30,r18
    adc r31,r1
    ld r22,Z
    clr r24
    SPARSE_LEAVE
.Lcell_bad_cache:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lcell_chr_row:
    ldi r19,32
    mul r24,r19
    movw r22,r0
    clr r1
    lsl r18
    lsl r18
    add r22,r18
    adc r23,r1
    tst r20
    breq .Lcell_chr_bank
    subi r23,lo8(-32)
.Lcell_chr_bank:
    subi r22,lo8(-(SPY_STREAM_CHR_OFFSET))
    sbci r23,hi8(-(SPY_STREAM_CHR_OFFSET))
    clr r24
    SPARSE_PTR r20,r21,SPY_SPARSE_CHR_ROW
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ret
