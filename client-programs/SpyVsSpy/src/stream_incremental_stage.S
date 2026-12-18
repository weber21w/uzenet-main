/* Included by the generated retained compositor, sharing its local helpers.
 * INC_FREE/INC_DIRTY occupy the16 bytes released by224 visible admission rows.
 */
.section .text.spy_stream_reuse_stage,"ax",@progbits
.global spy_stream_reuse_stage,spy_stream_clear_dirty_symbols
spy_stream_reuse_stage:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r14,r24
    /* Old published OAM is private history; new OAM comes from source RAM. */
    ldi r24,1
    ldi r22,0x40
    ldi r23,0xb4
    ldi r20,lo8(OAM)
    ldi r21,hi8(OAM)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    ldi r26,lo8(ADMISSION)
    ldi r27,hi8(ADMISSION)
    .rept 4
    st X+,r1
    .endr
    ldi r24,1
    ldi r22,0x22
    ldi r23,0xb0
    ldi r20,lo8(INC_FREE)
    ldi r21,hi8(INC_FREE)
    ldi r18,7
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(INC_DIRTY)
    ldi r27,hi8(INC_DIRTY)
    .rept 7
    st X+,r1
    .endr
.Linc_scan_oam:
    clr r16
.Linc_oam_block:
    ldi r24,1
    mov r22,r16
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r23,lo8(-2)
    ldi r20,lo8(COLORS)
    ldi r21,hi8(COLORS)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    clr r17
.Linc_oam_record:
    mov r26,r16
    lsl r26
    lsl r26
    lsl r26
    lsl r26
    lsl r26
    mov r18,r17
    lsl r18
    lsl r18
    add r26,r18
    ldi r27,hi8(OAM)
    mov r30,r18
    ldi r31,hi8(COLORS)
    ld r2,X
    ld r3,Z
    clr r24
    .rept 4
    ld r18,X+
    ld r19,Z+
    eor r18,r19
    or r24,r18
    .endr
    tst r24
    breq .Linc_same_record
    mov r24,r2
    rcall .Linc_mark_rows
    mov r24,r3
    rcall .Linc_mark_rows
.Linc_same_record:
    inc r17
    cpi r17,8
    brlo .Linc_oam_record
    inc r16
    cpi r16,8
    FAR_LO .Linc_oam_block
    clr r16
.Linc_mark_row:
    mov r24,r16
    ldi r22,lo8(ADMISSION)
    ldi r23,hi8(ADMISSION)
    rcall .Linc_bit_pointer
    ld r19,X
    and r19,r18
    breq .Linc_next_mark_row
    clr r17
.Linc_mark_column:
    mov r22,r17
    lsl r22
    lsl r22
    lsl r22
    mov r20,r16
    lsl r20
    lsl r20
    lsl r20
    call spy_stream_cell_get
    cpi r24,55
    brsh .Linc_mark_background
    rcall .Linc_free_set
.Linc_mark_background:
    mov r18,r17
    andi r18,3
    brne .Linc_have_attribute
    mov r22,r16
    lsr r22
    lsr r22
    lsl r22
    lsl r22
    lsl r22
    mov r18,r17
    lsr r18
    lsr r18
    add r22,r18
    ldi r23,0x23
    subi r22,lo8(-0xc0)
    /* Logical vertical mirroring selects one of the two physical NTs. */
    sbrc r14,0
    subi r23,lo8(-4)
    subi r22,lo8(0x2000-SPY_PPU_NAMETABLES)
    sbci r23,hi8(0x2000-SPY_PPU_NAMETABLES)
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    mov r6,r24
.Linc_have_attribute:
    mov r24,r6
    sbrs r16,1
    rjmp .Linc_attribute_lower
    swap r24
.Linc_attribute_lower:
    sbrs r17,1
    rjmp .Linc_attribute_ready
    lsr r24
    lsr r24
.Linc_attribute_ready:
    andi r24,3
    subi r24,lo8(-60)
    mov r22,r17
    lsl r22
    lsl r22
    lsl r22
    mov r20,r16
    lsl r20
    lsl r20
    lsl r20
    call spy_stream_cell_set
    inc r17
    cpi r17,32
    FAR_LO .Linc_mark_column
.Linc_next_mark_row:
    inc r16
    cpi r16,30
    FAR_LO .Linc_mark_row
    lds r22,ADMISSION
    lds r23,ADMISSION+1
    or r22,r23
    lds r23,ADMISSION+2
    or r22,r23
    lds r23,ADMISSION+3
    or r22,r23
    clr r24
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret

.Linc_mark_rows:
    cpi r24,239
    brsh .Linc_mark_rows_done
    mov r20,r24
    inc r20
    ldi r18,8
    cp r20,r18
    brsh .Linc_mark_first_ready
    mov r20,r18
.Linc_mark_first_ready:
    subi r24,lo8(-8)
    cpi r24,232
    brlo .Linc_mark_last_ready
    ldi r24,231
.Linc_mark_last_ready:
    cp r24,r20
    FAR_LO .Linc_mark_rows_done
    lsr r20
    lsr r20
    lsr r20
    lsr r24
    lsr r24
    lsr r24
    push r24
    mov r24,r20
    push r20
    ldi r22,lo8(ADMISSION)
    ldi r23,hi8(ADMISSION)
    rcall .Linc_set_bit
    pop r20
    pop r24
    cp r24,r20
    breq .Linc_mark_rows_done
    ldi r22,lo8(ADMISSION)
    ldi r23,hi8(ADMISSION)
    rjmp .Linc_set_bit
.Linc_mark_rows_done:
    ret

/* Bitmap helpers preserve source low registers; high regs/X are scratch. */
.Linc_bit_pointer:
    mov r19,r24
    lsr r19
    lsr r19
    lsr r19
    movw r26,r22
    add r26,r19
    adc r27,r1
    andi r24,7
    ldi r18,1
    tst r24
    breq .Linc_bit_ready
.Linc_bit_shift:
    lsl r18
    dec r24
    brne .Linc_bit_shift
.Linc_bit_ready:
    ret
.Linc_set_bit:
    rcall .Linc_bit_pointer
    ld r19,X
    or r19,r18
    st X,r19
    ret
.Linc_free_set:
    ldi r22,lo8(INC_FREE)
    ldi r23,hi8(INC_FREE)
    rjmp .Linc_set_bit
.Linc_free_clear:
    ldi r22,lo8(INC_FREE)
    ldi r23,hi8(INC_FREE)
    rcall .Linc_bit_pointer
    ld r19,X
    com r18
    and r19,r18
    st X,r19
    ret
.Linc_dirty_set:
    ldi r22,lo8(INC_DIRTY)
    ldi r23,hi8(INC_DIRTY)
    rjmp .Linc_set_bit
.Linc_dirty_test:
    ldi r22,lo8(INC_DIRTY)
    ldi r23,hi8(INC_DIRTY)
    rcall .Linc_bit_pointer
    ld r24,X
    and r24,r18
    ret
.Linc_take_free:
    ldi r26,lo8(INC_FREE)
    ldi r27,hi8(INC_FREE)
    clr r24
.Linc_free_byte:
    ld r19,X
    tst r19
    brne .Linc_free_found
    adiw r26,1
    subi r24,lo8(-8)
    cpi r24,56
    brlo .Linc_free_byte
    ldi r24,255
    ret
.Linc_free_found:
    ldi r18,1
    mov r20,r19
.Linc_free_find_bit:
    lsr r20
    brcs .Linc_free_bit_found
    inc r24
    lsl r18
    rjmp .Linc_free_find_bit
.Linc_free_bit_found:
    com r18
    and r19,r18
    st X,r19
    ret

spy_stream_clear_dirty_symbols:
    ldi r26,lo8(spy_stream_cells)
    ldi r27,hi8(spy_stream_cells)
    ldi r21,240
.Linc_clear_group:
    ld r18,X+
    ld r19,X+
    ld r20,X
    mov r22,r18
    andi r22,0x3c
    cpi r22,0x3c
    brne .Linc_clear_c1
    andi r18,0xfb
.Linc_clear_c1:
    mov r22,r19
    andi r22,0x0f
    cpi r22,0x0f
    brne .Linc_clear_c2
    andi r19,0xfe
.Linc_clear_c2:
    mov r22,r19
    andi r22,0xc0
    cpi r22,0xc0
    brne .Linc_clear_c3
    mov r22,r20
    andi r22,3
    cpi r22,3
    brne .Linc_clear_c3
    andi r19,0xbf
.Linc_clear_c3:
    mov r22,r20
    andi r22,0xf0
    cpi r22,0xf0
    brne .Linc_group_clean
    andi r20,0xef
.Linc_group_clean:
    st X,r20
    st -X,r19
    st -X,r18
    adiw r26,3
    dec r21
    brne .Linc_clear_group
    ret

.Linc_initialize_free:
    ldi r26,lo8(INC_FREE)
    ldi r27,hi8(INC_FREE)
    ldi r18,255
    .rept 6
    st X+,r18
    .endr
    ldi r18,127
    st X+,r18
    clr r16
.Linc_initialize_used:
    lds r18,spy_stream_cache_used
    cp r16,r18
    brsh .Linc_initialize_done
    mov r24,r16
    rcall .Linc_free_clear
    inc r16
    rjmp .Linc_initialize_used
.Linc_initialize_done:
    ret
