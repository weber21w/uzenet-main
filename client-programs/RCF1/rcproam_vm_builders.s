/* Foreground-only frame builders. The raster/audio instruction streams are
 * unchanged. Layout constants are checked by rcproam_spivram_mode.c. */
#include <avr/io.h>
#ifndef RCP_VM_ASM_BUILDERS
#define RCP_VM_ASM_BUILDERS 1
#endif
#if RCP_VM_ASM_BUILDERS

.section .text.RcProAmVmBuildRowAddresses,"ax",@progbits
.global RcProAmVmBuildRowAddresses
.type RcProAmVmBuildRowAddresses,@function
/* Low 16 address bits are sufficient: C publishes the bank separately.
 * Multiply only the first clamped row, then advance by width until the last
 * map row. Track advancement continues underneath the independent HUD band. */
RcProAmVmBuildRowAddresses:
    push r14
    push r15
    push r16
    push r17
    lds r24,rcproam_vm+8
    lds r25,rcproam_vm+9
    lds r22,rcproam_vm+10
    lds r23,rcproam_vm+11
    .rept 3
    lsr r25
    ror r24
    lsr r23
    ror r22
    .endr
    movw r14,r24              /* tile X */
    lds r18,rcproam_vm+6
    lds r19,rcproam_vm+7
    mov r0,r18
    or r0,r19
    brne .Lrows_nonzero_height
    ldi r18,255               /* preserve C's height==0 underflow case */
    ldi r19,255
    movw r22,r18
    rjmp .Lrows_remaining
.Lrows_nonzero_height:
    subi r18,1
    sbci r19,0                /* last legal map row */
    cp r18,r22
    cpc r19,r23
    brsh .Lrows_remaining
    movw r22,r18
.Lrows_remaining:
    sub r18,r22
    sbc r19,r23
    movw r26,r18              /* rows remaining before bottom clamp */
    lds r20,rcproam_vm+4
    lds r21,rcproam_vm+5
    mul r22,r20
    movw r18,r0
    mul r23,r20
    add r19,r0
    mul r22,r21
    add r19,r0
    clr r1
    add r18,r14
    adc r19,r15
    lds r24,rcproam_vm
    lds r25,rcproam_vm+1
    add r18,r24
    adc r19,r25               /* first track row address */
    movw r22,r26
    ldi r26,lo8(rcproam_vm_row_addr)
    ldi r27,hi8(rcproam_vm_row_addr)
    lds r24,rcproam_vm_band_addr
    lds r25,rcproam_vm_band_addr+1
    lds r17,rcproam_vm_band_rows
    lds r30,rcproam_vm_band_stride
    clr r16
.Lrows_loop:
    cp r16,r17
    brsh .Lrows_track
    st X+,r24
    st X+,r25
    rjmp .Lrows_next
.Lrows_track:
    st X+,r18
    st X+,r19
.Lrows_next:
    add r24,r30
    adc r25,r1
    mov r0,r22
    or r0,r23
    breq .Lrows_clamped
    subi r22,1
    sbci r23,0
    add r18,r20
    adc r19,r21
.Lrows_clamped:
    inc r16
    cpi r16,25
    brne .Lrows_loop
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size RcProAmVmBuildRowAddresses,.-RcProAmVmBuildRowAddresses

.section .text.RcProAmVmBuildEdgePixels,"ax",@progbits
.global RcProAmVmBuildEdgePixels
.type RcProAmVmBuildEdgePixels,@function
/* Gather the two edge columns independently. Fixed STD offsets eliminate
 * the C inner loop's index multiplication and repeated pointer rebuilding.
 * Select ROM/RAM once per column, rather than once per pixel. */
RcProAmVmBuildEdgePixels:
    lds r18,rcproam_vm_analysis
    tst r18
    breq .Ledges_race
    jmp RcProAmVmBuildAnalysisEdges
.Ledges_race:
    push r28
    push r29
    ldi r28,lo8(rcproam_vm_edge_pixels)
    ldi r29,hi8(rcproam_vm_edge_pixels)
    ldi r24,lo8(rcproam_vm_hot_rows)
    ldi r25,hi8(rcproam_vm_hot_rows)
    ldi r22,25
.Ledges_row:
    movw r30,r24
    ldd r26,Z+5
    ldd r27,Z+6
    ldd r20,Z+7
    ldd r21,Z+8
    ldd r23,Z+12
    sbiw r26,1
    subi r20,1
    sbci r21,0
    movw r30,r26
    sbrc r23,0
    rjmp .Ledges_ram0
    rcall .Ledges_rom_column
    rjmp .Ledges_second
.Ledges_ram0:
    rcall .Ledges_ram_column
.Ledges_second:
    adiw r28,1
    movw r30,r20
    sbrc r23,1
    rjmp .Ledges_ram1
    rcall .Ledges_rom_column
    rjmp .Ledges_next
.Ledges_ram1:
    rcall .Ledges_ram_column
.Ledges_next:
    adiw r28,15
    adiw r24,15
    dec r22
    brne .Ledges_row
    pop r29
    pop r28
    ret

.Ledges_rom_column:
    .irp offset,0,2,4,6,8,10,12
    lpm r0,Z
    std Y+\offset,r0
    adiw r30,8
    .endr
    lpm r0,Z
    std Y+14,r0
    ret
.Ledges_ram_column:
    .irp offset,0,2,4,6,8,10,12
    ld r0,Z
    std Y+\offset,r0
    adiw r30,8
    .endr
    ld r0,Z
    std Y+14,r0
    ret
.size RcProAmVmBuildEdgePixels,.-RcProAmVmBuildEdgePixels

.section .text.RcProAmVmBuildHotRows,"ax",@progbits
.global RcProAmVmBuildHotRows
.type RcProAmVmBuildHotRows,@function
/* Walk the four source arrays once. Resolve ROM/RAM edge pointers with MUL,
 * and write the fixed record directly instead of rebuilding indexed pointers.
 * r2:r3=ROM+1, r4:r5=heads, r6:r7=addresses, r8:r9=stream offsets;
 * r10/r11=overlay interval, r12=band rows, r13=bank, r14=fine X, r15=row.
 * The existing finalizer still chooses the unchanged raster entry points. */
RcProAmVmBuildHotRows:
    lds r18,rcproam_vm_analysis
    tst r18
    breq .Lhot_race
    jmp RcProAmVmBuildAnalysisRows
.Lhot_race:
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\reg
    .endr
    lds r24,rcproam_vm_flash_tiles_base
    lds r25,rcproam_vm_flash_tiles_base+1
    adiw r24,1
    movw r2,r24
    ldi r24,lo8(rcproam_vm_row_head)
    ldi r25,hi8(rcproam_vm_row_head)
    movw r4,r24
    ldi r24,lo8(rcproam_vm_row_addr)
    ldi r25,hi8(rcproam_vm_row_addr)
    movw r6,r24
    ldi r24,lo8(rcproam_vm_row_start)
    ldi r25,hi8(rcproam_vm_row_start)
    movw r8,r24
    lds r10,rcproam_vm_overlay_first_row
    lds r11,rcproam_vm_overlay_row_count
    add r11,r10              /* C's uint8_t interval end wraps */
    lds r12,rcproam_vm_band_rows
    lds r13,rcproam_vm_map_bank
    lds r14,rcproam_vm+12
    clr r15
    ldi r28,lo8(rcproam_vm_hot_rows)
    ldi r29,hi8(rcproam_vm_hot_rows)
.Lhot_row:
    mov r16,r14
    mov r18,r12
    cpi r18,1
    brne .Lhot_fine_ready
    tst r15
    brne .Lhot_fine_ready
    clr r16                 /* fixed one-row HUD */
.Lhot_fine_ready:
    movw r30,r4
    ld r20,Z+
    ld r22,Z+
    movw r4,r30
    movw r30,r8
    ld r24,Z+
    movw r8,r30
    clr r17                 /* ROM/RAM combination */
    cp r15,r10
    brlo .Lhot_plain
    cp r15,r11
    brsh .Lhot_plain
    ldi r26,lo8(rcproam_vm_row_stream)
    ldi r27,hi8(rcproam_vm_row_stream)
    add r26,r24
    adc r27,r1
    ld r18,X+
    ld r19,X+
    subi r24,-2
    tst r18
    brne .Lhot_tile0_ready
    ori r17,1
    mov r20,r19
.Lhot_tile0_ready:
    tst r16
    breq .Lhot_stream_ready
    sbrs r17,0
    rjmp .Lhot_gap_shift
    /* Rebuild from an 8-bit offset, preserving the C stream-index ABI. */
    ldi r26,lo8(rcproam_vm_row_stream)
    ldi r27,hi8(rcproam_vm_row_stream)
    add r26,r24
    adc r27,r1
    ld r18,X+
    ld r19,X+
    subi r24,-2
    rjmp .Lhot_tile1_test
.Lhot_gap_shift:
    dec r18
.Lhot_tile1_test:
    tst r18
    brne .Lhot_stream_ready
    ori r17,2
    mov r22,r19
.Lhot_stream_ready:
    ldi r26,lo8(rcproam_vm_row_stream)
    ldi r27,hi8(rcproam_vm_row_stream)
    add r26,r24
    adc r27,r1
    ldi r25,64
    mul r19,r25
    std Y+1,r0
    std Y+2,r1
    clr r1
    rjmp .Lhot_pointers
.Lhot_plain:
    subi r24,-2
    ldi r26,lo8(rcproam_vm_row_stream)
    ldi r27,hi8(rcproam_vm_row_stream)
    add r26,r24
    adc r27,r1
    ldi r18,255
    tst r16
    breq .Lhot_plain_gap
    dec r18
.Lhot_plain_gap:
    std Y+1,r1
    std Y+2,r1
.Lhot_pointers:
    st Y,r18
    std Y+3,r26
    std Y+4,r27
    ldi r19,64
    mul r20,r19
    movw r20,r0
    mul r22,r19
    movw r22,r0
    clr r1
    movw r24,r2
    sbrs r17,0
    rjmp .Lhot_base0
    ldi r24,lo8(rcproam_vm_ram_tiles+1)
    ldi r25,hi8(rcproam_vm_ram_tiles+1)
.Lhot_base0:
    add r20,r24
    adc r21,r25
    add r20,r16
    adc r21,r1
    movw r24,r2
    sbrs r17,1
    rjmp .Lhot_base1
    ldi r24,lo8(rcproam_vm_ram_tiles+1)
    ldi r25,hi8(rcproam_vm_ram_tiles+1)
.Lhot_base1:
    add r22,r24
    adc r23,r25
    std Y+5,r20
    std Y+6,r21
    std Y+7,r22
    std Y+8,r23
    movw r30,r6
    ld r24,Z+
    ld r25,Z+
    movw r6,r30
    mov r18,r13
    cp r15,r12
    brsh .Lhot_bank_ready
    clr r18
.Lhot_bank_ready:
    adiw r24,1
    brne .Lhot_addr_ready
    inc r18
.Lhot_addr_ready:
    std Y+9,r24
    std Y+10,r25
    std Y+11,r18
    std Y+12,r17
    std Y+13,r1
    std Y+14,r1
    adiw r28,15
    inc r15
    mov r18,r15
    cpi r18,25
    breq .Lhot_done
    rjmp .Lhot_row
.Lhot_done:
    .irp reg,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    jmp RcProAmVmFinalizeHotTargets
.size RcProAmVmBuildHotRows,.-RcProAmVmBuildHotRows

.section .text.RcProAmVmPublishFrame,"ax",@progbits
.global RcProAmVmPublishFrame
.type RcProAmVmPublishFrame,@function
/* The descriptors and these scalars belong to the same preparation window.
 * The visible ISR owns the CPU for the entire raster, and the sprite deadline
 * guard reserves time for this commit before that ISR starts. Masking HSync
 * here cannot make a late descriptor rebuild atomic; it only delays sync.
 * Keep every publication instruction interruptible, like the descriptor writes. */
RcProAmVmPublishFrame:
    lds r24,rcproam_vm_row_addr
    lds r25,rcproam_vm_row_addr+1
    adiw r24,1
    lds r20,rcproam_vm+12
    lds r21,rcproam_vm+13
    sts rcproam_vm_test_camera_base,r24
    sts rcproam_vm_test_camera_base+1,r25
    sts rcproam_vm_test_fine_x,r20
    sts rcproam_vm_test_fine_y,r21
    ret
.size RcProAmVmPublishFrame,.-RcProAmVmPublishFrame

.section .text.RcProAmVmBuildRamTileStreamSorted,"ax",@progbits
.global RcProAmVmBuildRamTileStreamSorted
.type RcProAmVmBuildRamTileStreamSorted,@function
/* Merge the row-major cell list into the compact [gap,index] stream.
 * X walks the output, Y publishes the 25 row offsets, Z walks the cell list.
 * previous_col=255 gives the first gap directly under uint8_t arithmetic.
 * Peek at the row byte without consuming a cell owned by a later row. */
RcProAmVmBuildRamTileStreamSorted:
    push r28
    push r29
    ldi r26,lo8(rcproam_vm_row_stream)
    ldi r27,hi8(rcproam_vm_row_stream)
    ldi r28,lo8(rcproam_vm_row_start)
    ldi r29,hi8(rcproam_vm_row_start)
    ldi r30,lo8(rcproam_vm_ram_tiles_list)
    ldi r31,hi8(rcproam_vm_ram_tiles_list)
    lds r18,rcproam_vm_ram_tile_used
    clr r19                     /* cell index */
    clr r20                     /* screen row */
    clr r24                     /* output offset */
.Lstream_row:
    st Y+,r24
    ldi r21,255                 /* first gap has no preceding cell */
.Lstream_cell:
    cp r19,r18
    brsh .Lstream_end_row
    ldd r23,Z+1
    cp r23,r20
    brlo .Lstream_skip
    brne .Lstream_end_row
    ld r22,Z+
    adiw r30,1
    mov r25,r22
    sub r25,r21
    dec r25
    st X+,r25
    st X+,r19
    subi r24,-2
    mov r21,r22
    inc r19
    rjmp .Lstream_cell
.Lstream_skip:
    adiw r30,2
    inc r19
    rjmp .Lstream_cell
.Lstream_end_row:
    ldi r25,255
    st X+,r25
    st X+,r1
    subi r24,-2
    inc r20
    cpi r20,25
    brne .Lstream_row
    pop r29
    pop r28
    ret
.size RcProAmVmBuildRamTileStreamSorted,.-RcProAmVmBuildRamTileStreamSorted

/* Process an occupied byte without shifting the other three mask bytes.
 * Row-major ordering and uint8_t column arithmetic match the original C. */
.macro RCP_MASK_BYTE bits, first_col
    tst \bits
    breq .Lmask_byte_done\@
    ldi r24,\first_col
.Lmask_bit\@:
    sbrs \bits,0
    rjmp .Lmask_bit_empty\@
    st X+,r24
    st X+,r19
    inc r18
.Lmask_bit_empty\@:
    inc r24
    lsr \bits
    brne .Lmask_bit\@
.Lmask_byte_done\@:
.endm

.section .text.RcProAmVmBuildMaskTileList,"ax",@progbits
.global RcProAmVmBuildMaskTileList
.type RcProAmVmBuildMaskTileList,@function
/* masks=r25:r24: 25 little-endian uint32_t rows in preparation scratch.
 * X appends cell words, Y writes row starts, Z consumes the masks. Claiming
 * already guaranteed capacity; this pass preserves its chosen sprite order.
 * Only Y is callee-saved. No scratch allocation or interrupt mask is needed. */
RcProAmVmBuildMaskTileList:
    push r28
    push r29
    movw r30,r24
    ldi r26,lo8(rcproam_vm_ram_tiles_list)
    ldi r27,hi8(rcproam_vm_ram_tiles_list)
    ldi r28,lo8(rcproam_vm_row_start)
    ldi r29,hi8(rcproam_vm_row_start)
    lds r18,rcproam_vm_ram_tile_used
    mov r25,r18
    lsl r25
    add r26,r25
    adc r27,r1
    clr r19
.Lmask_row:
    st Y+,r18
    ld r20,Z+
    ld r21,Z+
    ld r22,Z+
    ld r23,Z+
    mov r25,r20
    or r25,r21
    or r25,r22
    or r25,r23
    breq .Lmask_next_row
    RCP_MASK_BYTE r20,0
    RCP_MASK_BYTE r21,8
    RCP_MASK_BYTE r22,16
    RCP_MASK_BYTE r23,24
.Lmask_next_row:
    inc r19
    cpi r19,25
    brne .Lmask_row
    sts rcproam_vm_ram_tile_used,r18
    tst r18
    breq .Lmask_empty
    lds r20,rcproam_vm_ram_tiles_list+1
    mov r24,r18
    lsl r24
    subi r24,1
    ldi r30,lo8(rcproam_vm_ram_tiles_list)
    ldi r31,hi8(rcproam_vm_ram_tiles_list)
    add r30,r24
    adc r31,r1
    ld r24,Z
    sub r24,r20
    inc r24
    sts rcproam_vm_overlay_first_row,r20
    sts rcproam_vm_overlay_row_count,r24
    rjmp .Lmask_done
.Lmask_empty:
    sts rcproam_vm_overlay_first_row,r1
    sts rcproam_vm_overlay_row_count,r1
.Lmask_done:
    pop r29
    pop r28
    ret
.size RcProAmVmBuildMaskTileList,.-RcProAmVmBuildMaskTileList

.section .text.RcpClaimSpriteRect,"ax",@progbits
.global RcpClaimSpriteRect
.type RcpClaimSpriteRect,@function
/* masks=r25:r24, fc=r22, lc=r20, fr=r18, lr=r16, available=r14.
 * A sprite spans at most three columns, hence at most two mask bytes.
 * Count only newly claimed cells, then commit the entire rectangle if it
 * fits. No callee-saved registers, stack scratch, or interrupt masks used.
 * In particular, column 31 never reads/writes beyond the last row mask. */
RcpClaimSpriteRect:
    movw ZL,r24
    mov r23,r16
    sub r23,r18
    inc r23                     /* number of rows, preserved for commit */
    lsl r18
    lsl r18
    add ZL,r18
    adc ZH,r1
    mov r19,r22
    lsr r19
    lsr r19
    lsr r19
    add ZL,r19
    adc ZH,r1                   /* first mask byte */
    sub r20,r22                 /* width minus one (0..2) */
    ldi r24,2
    tst r20
    breq .Lclaim_width_done
.Lclaim_width:
    lsl r24
    dec r20
    brne .Lclaim_width
.Lclaim_width_done:
    dec r24
    mov r20,r24
    clr r21
    andi r22,7
    breq .Lclaim_span_done
.Lclaim_shift:
    lsl r20
    rol r21
    dec r22
    brne .Lclaim_shift
.Lclaim_span_done:
    movw XL,ZL
    mov r22,r23
    clr r24                     /* new cell count */
.Lclaim_count_row:
    ld r18,X
    com r18
    and r18,r20
    breq .Lclaim_high
.Lclaim_low_bits:
    inc r24
    mov r0,r18
    dec r18
    and r18,r0
    brne .Lclaim_low_bits
.Lclaim_high:
    tst r21
    breq .Lclaim_next
    adiw XL,1
    ld r18,X
    sbiw XL,1
    com r18
    and r18,r21
    breq .Lclaim_next
.Lclaim_high_bits:
    inc r24
    mov r0,r18
    dec r18
    and r18,r0
    brne .Lclaim_high_bits
.Lclaim_next:
    adiw XL,4
    dec r22
    brne .Lclaim_count_row
    cp r14,r24
    brlo .Lclaim_full
    movw XL,ZL
.Lclaim_commit:
    ld r18,X
    or r18,r20
    st X,r18
    tst r21
    breq .Lclaim_commit_next
    adiw XL,1
    ld r18,X
    or r18,r21
    st X,r18
    sbiw XL,1
.Lclaim_commit_next:
    adiw XL,4
    dec r23
    brne .Lclaim_commit
    ret
.Lclaim_full:
    ldi r24,255
    ret
.size RcpClaimSpriteRect,.-RcpClaimSpriteRect

.section .text.RcpBuildSpriteFootprints,"ax",@progbits
.global RcpBuildSpriteFootprints
.type RcpBuildSpriteFootprints,@function
/* Descriptors=r25:r24, fine_x=r22, fine_y=r20. Production layout is eight
 * {x,y,visible,orientation,palette} records; first four are 16x16, rest 8x8.
 * Preserve inactive fields except fr=255, including band-hidden sprites.
 * Initial positions wrap at 8 bits, but right/bottom sums use 9 bits like C.
 * No saved registers, new scratch, or interrupt masking. */
RcpBuildSpriteFootprints:
    movw XL,r24
    ldi ZL,lo8(rcproam_vm_edge_pixels)
    ldi ZH,hi8(rcproam_vm_edge_pixels)
    lds r25,rcproam_vm_band_rows
    lds r0,rcproam_vm_band_sprites
    clr r21
.Lfootprint_next:
    ld r18,X+
    add r18,r22
    ld r19,X+
    add r19,r20
    ld r23,X+
    adiw XL,2
    ldi r24,255
    std Z+8,r24
    tst r23
    breq .Lfootprint_skip
    mov r23,r19
    lsr r23
    lsr r23
    lsr r23
    tst r0
    brne .Lfootprint_visible
    cp r23,r25
    brlo .Lfootprint_skip
.Lfootprint_visible:
    std Z+8,r23
    mov r24,r18
    lsr r24
    lsr r24
    lsr r24
    st Z,r24
    ldi r24,7
    cpi r21,4
    brsh .Lfootprint_size
    ldi r24,15
.Lfootprint_size:
    clr r23
    add r18,r24
    adc r23,r1
    lsr r23
    ror r18
    lsr r18
    lsr r18
    std Z+16,r18
    clr r23
    add r19,r24
    adc r23,r1
    lsr r23
    ror r19
    lsr r19
    lsr r19
    std Z+24,r19
.Lfootprint_skip:
    adiw ZL,1
    inc r21
    cpi r21,8
    brne .Lfootprint_next
    ret
.size RcpBuildSpriteFootprints,.-RcpBuildSpriteFootprints
#endif
