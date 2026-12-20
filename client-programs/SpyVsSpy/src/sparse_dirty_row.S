/* Derive a conservative dirty-cell mask from old/new original presentation.
 * r25:r24=84-byte disposable workspace, r22=new PPUCTRL, r20=new PPUMASK,
 * r18=y0..239. Previous NT/OAM/controls: spy_sparse_previous[8], see header.
 * Current physical NTs live at SPY_PPU_NAMETABLES; current OAM is the native
 * caller-owned spy_sparse_oam[256]. All inputs must remain stable, SPI owned.
 * Success r24=0, output spy_sparse_dirty_mask[4] (little endian). Bad Y gives
 * r24=2 without writes. Preserves r2-r17/Y/r1=0. No SPI writes.
 *
 * Changed tiles mark their cells; changed attribute selectors mark both cells
 * sharing a selector, even with BG hidden. Sprite X/tile/attribute edits mark
 * old and new spans on eligible rows. Y edits mark the complete affected row:
 * moving an early OAM record can admit a previously ninth record anywhere on
 * that row. Control bank/height or visibility/clipping edits also mark all.
 * This intentionally allows redundant cells; no changed raw identity, opacity,
 * ownership or BG selector may be missed. CHR ROM is immutable. Palette DAC
 * changes, field allocation/publication, retained-row storage and source-time
 * scheduling are separate concerns. The scratch destroys any prior raw row;
 * load a retained row AFTER computing this mask and BEFORE patching it.
 */
#include "sparse_config.h"
#include "sparse_dirty.h"
#include "ppu_config.h"
.section .text.spy_sparse_dirty_row,"ax",@progbits
.global spy_sparse_dirty_row
spy_sparse_dirty_row:
    cpi r18,240
    brlo .Ldirty_argument
    ldi r24,2
    ret
.Ldirty_argument:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    clr r6
    clr r7
    clr r8
    clr r9
    /* Bits 3/4/5: sprite bank, BG bank, sprite height. Nametable bit0 is
     * compared by addressing each physical table, without a forced redraw.
     */
    lds r18,spy_sparse_previous+SPY_DIRTY_OLD_CTRL
    eor r18,r3
    andi r18,0x38
    SPARSE_FAR_NE .Ldirty_full
    lds r18,spy_sparse_previous+SPY_DIRTY_OLD_MASK
    eor r18,r4
    andi r18,0x1e
    SPARSE_FAR_NE .Ldirty_full
    /* Read corresponding 32-tile row and eight attribute bytes from each
     * physical table. Scratch old=[0,40), current=[40,80).
     */
    clr r5
.Ldirty_tables:
    tst r5
    brne .Ldirty_current_table
    lds r10,spy_sparse_previous+SPY_DIRTY_OLD_NT
    lds r11,spy_sparse_previous+SPY_DIRTY_OLD_NT+1
    lds r12,spy_sparse_previous+SPY_DIRTY_OLD_NT+2
    lds r13,spy_sparse_previous+SPY_DIRTY_OLD_CTRL
    rjmp .Ldirty_have_table
.Ldirty_current_table:
    ldi r18,lo8(SPY_PPU_NAMETABLES)
    mov r10,r18
    ldi r18,hi8(SPY_PPU_NAMETABLES)
    mov r11,r18
    ldi r18,hh8(SPY_PPU_NAMETABLES)
    mov r12,r18
    mov r13,r3
.Ldirty_have_table:
    sbrs r13,0
    rjmp .Ldirty_table_bank
    ldi r18,4
    add r11,r18
    adc r12,r1
.Ldirty_table_bank:
    mov r22,r2
    andi r22,248
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r10
    adc r23,r11
    mov r24,r12
    adc r24,r1
    movw r20,r14
    tst r5
    breq .Ldirty_tile_dest
    subi r20,lo8(-40)
    sbci r21,hi8(-40)
.Ldirty_tile_dest:
    ldi r18,32
    clr r19
    call SpiRamReadInto
    mov r22,r2
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    lsl r22
    lsl r22
    lsl r22
    ldi r23,hi8(960)
    subi r22,lo8(-960)
    add r22,r10
    adc r23,r11
    mov r24,r12
    adc r24,r1
    movw r20,r14
    subi r20,lo8(-32)
    sbci r21,hi8(-32)
    tst r5
    breq .Ldirty_attr_dest
    subi r20,lo8(-40)
    sbci r21,hi8(-40)
.Ldirty_attr_dest:
    ldi r18,8
    clr r19
    call SpiRamReadInto
    inc r5
    ldi r18,2
    cp r5,r18
    SPARSE_FAR_NE .Ldirty_tables
    clr r5
.Ldirty_compare_bg:
    movw r26,r14
    add r26,r5
    adc r27,r1
    ld r18,X
    adiw r26,40
    ld r19,X
    cp r18,r19
    brne .Ldirty_mark_bg
    mov r18,r5
    lsr r18
    lsr r18
    SPARSE_PTR r26,r27,32
    add r26,r18
    adc r27,r1
    ld r18,X
    adiw r26,40
    ld r19,X
    eor r18,r19
    sbrc r2,4
    swap r18
    sbrs r5,1
    rjmp .Ldirty_attr_pair
    lsr r18
    lsr r18
.Ldirty_attr_pair:
    andi r18,3
    breq .Ldirty_next_bg
.Ldirty_mark_bg:
    mov r18,r5
    rcall .Ldirty_mark_cell
.Ldirty_next_bg:
    inc r5
    ldi r18,32
    cp r5,r18
    brlo .Ldirty_compare_bg
    /* Stable admission follows when every record retains its Y; otherwise
     * conservatively rebuild the row, including remote ninth-sprite effects.
     */
    sbrs r4,4
    rjmp .Ldirty_done
    clr r5
    ldi r17,8
    sbrc r3,5
    ldi r17,16
.Ldirty_oam_record:
    lds r22,spy_sparse_previous+SPY_DIRTY_OLD_OAM
    lds r23,spy_sparse_previous+SPY_DIRTY_OLD_OAM+1
    lds r24,spy_sparse_previous+SPY_DIRTY_OLD_OAM+2
    add r22,r5
    adc r23,r1
    adc r24,r1
    SPARSE_PTR r20,r21,80
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(spy_sparse_oam)
    ldi r27,hi8(spy_sparse_oam)
    add r26,r5
    adc r27,r1
    movw r28,r14
    adiw r28,63
    adiw r28,17
    ld r10,Y+
    ld r11,Y+
    ld r12,Y+
    ld r13,Y
    ld r18,X+
    /* Determine Y eligibility before deciding whether an edit matters. */
    clr r16
    mov r19,r2
    cp r10,r19
    brsh .Ldirty_old_ineligible
    sub r19,r10
    dec r19
    cp r19,r17
    brsh .Ldirty_old_ineligible
    inc r16
.Ldirty_old_ineligible:
    mov r19,r2
    cp r18,r19
    brsh .Ldirty_new_ineligible
    sub r19,r18
    dec r19
    cp r19,r17
    brsh .Ldirty_new_ineligible
    ori r16,2
.Ldirty_new_ineligible:
    tst r16
    breq .Ldirty_next_oam
    cp r10,r18
    SPARSE_FAR_NE .Ldirty_full
    ld r18,X+
    cp r11,r18
    brne .Ldirty_changed_oam
    ld r18,X+
    cp r12,r18
    brne .Ldirty_changed_oam
    ld r18,X
    cp r13,r18
    breq .Ldirty_next_oam
.Ldirty_changed_oam:
    /* Recover current X directly; comparison can branch after tile or attr. */
    ldi r26,lo8(spy_sparse_oam+3)
    ldi r27,hi8(spy_sparse_oam+3)
    add r26,r5
    adc r27,r1
    ld r10,X
    mov r18,r13
    rcall .Ldirty_mark_span
    mov r18,r10
    rcall .Ldirty_mark_span
.Ldirty_next_oam:
    ldi r18,4
    add r5,r18
    SPARSE_FAR_NE .Ldirty_oam_record
    rjmp .Ldirty_done
.Ldirty_full:
    ldi r18,255
    mov r6,r18
    mov r7,r18
    mov r8,r18
    mov r9,r18
.Ldirty_done:
    sts spy_sparse_dirty_mask,r6
    sts spy_sparse_dirty_mask+1,r7
    sts spy_sparse_dirty_mask+2,r8
    sts spy_sparse_dirty_mask+3,r9
    clr r24
    SPARSE_LEAVE
/* X in r18, clipped at255, width8. At most two eight-pixel cells. */
.Ldirty_mark_span:
    mov r19,r18
    lsr r18
    lsr r18
    lsr r18
    mov r20,r18
    rcall .Ldirty_mark_cell
    andi r19,7
    breq .Ldirty_span_done
    mov r18,r20
    cpi r18,31
    breq .Ldirty_span_done
    inc r18
    rcall .Ldirty_mark_cell
.Ldirty_span_done:
    ret
/* Cell in r18, preserve r19/r20 and all low registers except mask r6..r9. */
.Ldirty_mark_cell:
    mov r21,r18
    andi r21,7
    ldi r22,1
.Ldirty_bit:
    tst r21
    breq .Ldirty_bit_ready
    lsl r22
    dec r21
    rjmp .Ldirty_bit
.Ldirty_bit_ready:
    lsr r18
    lsr r18
    lsr r18
    tst r18
    breq .Ldirty_byte0
    dec r18
    breq .Ldirty_byte1
    dec r18
    breq .Ldirty_byte2
    or r9,r22
    ret
.Ldirty_byte0:
    or r6,r22
    ret
.Ldirty_byte1:
    or r7,r22
    ret
.Ldirty_byte2:
    or r8,r22
    ret
