/* Native whole-field invalidation from original old/new presentation.
 * ABI: r25:r24=112 disposable scratch bytes, r22=new PPUCTRL, r20=new PPUMASK.
 * spy_sparse_previous[8], spy_sparse_oam[256] and current SPI NTs match the row
 * detector. Output spy_sparse_dirty_target[3] points to 960 writable SPI bytes.
 * r24=0 success,2 invalid output range (no writes). Preserve r2-r17/Y/r1=0.
 * Own SPI and stable source inputs; scratch may alias only a blanked cache.
 *
 * Compare each BG tile row once, sharing its mask across eight scanlines.
 * Compare the 64 old/new OAM records once, stamping changes into affected rows.
 * As in sparse_dirty_row.S, a Y edit marks complete eligible old/new rows to
 * retain first-eight admission effects, including remote ninth records.
 * CHR is immutable; palette DAC changes remain separate. This is conservative
 * invalidation, not an incremental raster allocator or source-time scheduler.
 */
#include "sparse_config.h"
#include "sparse_dirty_field.h"
#include "ppu_config.h"
.section .text.spy_sparse_dirty_field,"ax",@progbits
.global spy_sparse_dirty_field
spy_sparse_dirty_field:
    lds r18,spy_sparse_dirty_target+2
    cpi r18,hh8(SPY_SPI_LIMIT-SPY_DIRTY_FIELD_BYTES+0x10000)
    brsh .Lfield_bad_pointer
    cpi r18,hh8(SPY_SPI_LIMIT-SPY_DIRTY_FIELD_BYTES)
    brlo .Lfield_pointer_ok
    lds r18,spy_sparse_dirty_target
    lds r19,spy_sparse_dirty_target+1
    subi r18,lo8(SPY_SPI_LIMIT-SPY_DIRTY_FIELD_BYTES)
    sbci r19,hi8(SPY_SPI_LIMIT-SPY_DIRTY_FIELD_BYTES)
    brlo .Lfield_pointer_ok
    breq .Lfield_pointer_ok
.Lfield_bad_pointer:
    ldi r24,2
    ret
.Lfield_pointer_ok:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    clr r2
    lds r18,spy_sparse_previous+SPY_DIRTY_OLD_CTRL
    eor r18,r3
    andi r18,0x38
    SPARSE_FAR_NE .Lfield_full
    lds r18,spy_sparse_previous+SPY_DIRTY_OLD_MASK
    eor r18,r4
    andi r18,0x1e
    SPARSE_FAR_NE .Lfield_full
.Lfield_bg_row:
    clr r5
.Lfield_tables:
    tst r5
    brne .Lfield_current_table
    lds r10,spy_sparse_previous+SPY_DIRTY_OLD_NT
    lds r11,spy_sparse_previous+SPY_DIRTY_OLD_NT+1
    lds r12,spy_sparse_previous+SPY_DIRTY_OLD_NT+2
    lds r13,spy_sparse_previous+SPY_DIRTY_OLD_CTRL
    rjmp .Lfield_have_table
.Lfield_current_table:
    ldi r18,lo8(SPY_PPU_NAMETABLES)
    mov r10,r18
    ldi r18,hi8(SPY_PPU_NAMETABLES)
    mov r11,r18
    ldi r18,hh8(SPY_PPU_NAMETABLES)
    mov r12,r18
    mov r13,r3
.Lfield_have_table:
    sbrs r13,0
    rjmp .Lfield_table_bank
    ldi r18,4
    add r11,r18
    adc r12,r1
.Lfield_table_bank:
    mov r22,r2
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
    breq .Lfield_tile_dest
    subi r20,lo8(-40)
    sbci r21,hi8(-40)
.Lfield_tile_dest:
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
    SPARSE_PTR r20,r21,32
    tst r5
    breq .Lfield_attr_dest
    subi r20,lo8(-40)
    sbci r21,hi8(-40)
.Lfield_attr_dest:
    ldi r18,8
    clr r19
    call SpiRamReadInto
    inc r5
    ldi r18,2
    cp r5,r18
    SPARSE_FAR_NE .Lfield_tables
    clr r6
    clr r7
    clr r8
    clr r9
    clr r5
.Lfield_compare_bg:
    movw r26,r14
    add r26,r5
    adc r27,r1
    ld r18,X
    adiw r26,40
    ld r19,X
    cp r18,r19
    brne .Lfield_mark_bg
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
    rjmp .Lfield_attr_pair
    lsr r18
    lsr r18
.Lfield_attr_pair:
    andi r18,3
    breq .Lfield_next_cell
.Lfield_mark_bg:
    mov r18,r5
    rcall .Lfield_mark_cell
.Lfield_next_cell:
    inc r5
    ldi r18,32
    cp r5,r18
    brlo .Lfield_compare_bg
    rcall .Lfield_write_eight
    ldi r18,8
    add r2,r18
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lfield_bg_row
    /* BG writes initialize every output byte, so no separate clear pass. */
    sbrs r4,4
    rjmp .Lfield_done
    clr r5
    ldi r17,8
    sbrc r3,5
    ldi r17,16
.Lfield_oam_record:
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
    SPARSE_PTR r28,r29,80
    ld r10,Y+
    ld r11,Y+
    ld r12,Y+
    ld r13,Y
    ld r16,X+
    cp r10,r16
    brne .Lfield_changed_y
    ld r18,X+
    cp r11,r18
    brne .Lfield_changed_sprite
    ld r18,X+
    cp r12,r18
    brne .Lfield_changed_sprite
    ld r18,X
    cp r13,r18
    breq .Lfield_next_oam
.Lfield_changed_sprite:
    clr r6
    clr r7
    clr r8
    clr r9
    mov r18,r13
    rcall .Lfield_mark_span
    ldi r26,lo8(spy_sparse_oam+3)
    ldi r27,hi8(spy_sparse_oam+3)
    add r26,r5
    adc r27,r1
    ld r18,X
    rcall .Lfield_mark_span
    mov r2,r10
    rcall .Lfield_stamp_sprite
    rjmp .Lfield_next_oam
.Lfield_changed_y:
    ldi r18,255
    mov r6,r18
    mov r7,r18
    mov r8,r18
    mov r9,r18
    mov r2,r10
    rcall .Lfield_stamp_sprite
    mov r2,r16
    rcall .Lfield_stamp_sprite
.Lfield_next_oam:
    ldi r18,4
    add r5,r18
    SPARSE_FAR_NE .Lfield_oam_record
    rjmp .Lfield_done
.Lfield_full:
    ldi r18,255
    mov r6,r18
    mov r7,r18
    mov r8,r18
    mov r9,r18
.Lfield_full_row:
    rcall .Lfield_write_eight
    ldi r18,8
    add r2,r18
    ldi r18,240
    cp r2,r18
    brlo .Lfield_full_row
.Lfield_done:
    clr r24
    SPARSE_LEAVE
/* Write the same four-byte mask to eight rows starting at Y=r2. */
.Lfield_write_eight:
    SPARSE_PTR r28,r29,80
    ldi r18,8
.Lfield_repeat_mask:
    st Y+,r6
    st Y+,r7
    st Y+,r8
    st Y+,r9
    dec r18
    brne .Lfield_repeat_mask
    rcall .Lfield_map_address
    SPARSE_PTR r20,r21,80
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    ret
/* Stamp an OAM record's Y=r2 into each visible eligible row. r11 is scratch;
 * r16 (current record Y), r10 (old Y), and r17 (height) survive. */
.Lfield_stamp_sprite:
    ldi r18,239
    cp r2,r18
    brsh .Lfield_stamp_done
    inc r2
    mov r11,r17
.Lfield_stamp_line:
    mov r18,r6
    and r18,r7
    and r18,r8
    and r18,r9
    inc r18
    breq .Lfield_store_mask
    rcall .Lfield_map_address
    SPARSE_PTR r20,r21,80
    ldi r18,4
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,80
    ld r18,Z
    or r18,r6
    st Z+,r18
    ld r18,Z
    or r18,r7
    st Z+,r18
    ld r18,Z
    or r18,r8
    st Z+,r18
    ld r18,Z
    or r18,r9
    st Z,r18
    rjmp .Lfield_write_mask
.Lfield_store_mask:
    SPARSE_PTR r30,r31,80
    st Z+,r6
    st Z+,r7
    st Z+,r8
    st Z,r9
.Lfield_write_mask:
    rcall .Lfield_map_address
    SPARSE_PTR r20,r21,80
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    inc r2
    ldi r18,240
    cp r2,r18
    brsh .Lfield_stamp_done
    dec r11
    brne .Lfield_stamp_line
.Lfield_stamp_done:
    ret
/* Return output address+r2*4, carrying across all three SPI address bytes. */
.Lfield_map_address:
    mov r22,r2
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    lds r18,spy_sparse_dirty_target
    lds r19,spy_sparse_dirty_target+1
    lds r24,spy_sparse_dirty_target+2
    add r22,r18
    adc r23,r19
    adc r24,r1
    ret
.Lfield_mark_span:
    mov r19,r18
    lsr r18
    lsr r18
    lsr r18
    mov r20,r18
    rcall .Lfield_mark_cell
    andi r19,7
    breq .Lfield_span_done
    mov r18,r20
    cpi r18,31
    breq .Lfield_span_done
    inc r18
    rcall .Lfield_mark_cell
.Lfield_span_done:
    ret
.Lfield_mark_cell:
    mov r21,r18
    andi r21,7
    ldi r22,1
.Lfield_bit:
    tst r21
    breq .Lfield_bit_ready
    lsl r22
    dec r21
    rjmp .Lfield_bit
.Lfield_bit_ready:
    lsr r18
    lsr r18
    lsr r18
    tst r18
    breq .Lfield_byte0
    dec r18
    breq .Lfield_byte1
    dec r18
    breq .Lfield_byte2
    or r9,r22
    ret
.Lfield_byte0:
    or r6,r22
    ret
.Lfield_byte1:
    or r7,r22
    ret
.Lfield_byte2:
    or r8,r22
    ret
