/*
 * R.C. Pro-Am Pass 222: assembly RAM-tile compositor helpers.
 *
 * Modeled on the stock Mode 3 BlitSpritePart loop (LPM / key test / ST /
 * step), but for this mode's data:
 *   - flash cars are packed 3bpp, expanded to 4bpp scratch (128 bytes/frame)
 *   - index 0 is transparent; indices 1..15 are looked up in a 16-byte
 *     palette buffer, so one frame set serves every car colour
 *   - a whole 16x16 car is blitted per call, walking each source row across
 *     up to three RAM-tile columns (fine X), with X/Y flip
 *
 * rcproam_vm_ram_tiles (.rcp_aligned, 0x0100) and rcproam_car_palette
 * (.rcp_palette, 0x0A00) are placed on 256-byte boundaries by the Makefile's
 * --section-start flags:
 *   - palette at a page start, so palette[index] is just YL=index
 *   - RAM tiles at a page start, so an 8-pixel tile row never crosses a
 *     page and the destination step is a single INC XL
 *
 * Cost: ~11 clocks per opaque pixel, ~7 per transparent pixel, plus ~25 per
 * tile-column segment, versus ~50/pixel for the previous C compositor.
 */
#include <avr/io.h>

.global RcpBlitCar4
.global RcpCopyTile64
.global rcproam_vm_ram_tiles
.global rcproam_car_palette

#ifndef RCPROAM_VM_RAM_TILES
#define RCPROAM_VM_RAM_TILES 36
#endif
#if !defined(RCP_VM_ASM_BUILDERS) || RCP_VM_ASM_BUILDERS
#define RCP_TILE_COPY_GROUP 8
#else
/* Keep the complete diagnostic/reference ROM inside the same flash limit. */
#define RCP_TILE_COPY_GROUP 4
#endif

/* Page-aligned SRAM. ram tiles first (2304 bytes = 9 pages), palette on the
 * following page boundary. Nothing else goes in this section. */
.section .rcp_aligned,"aw",@nobits
rcproam_vm_ram_tiles:
    .space RCPROAM_VM_RAM_TILES*64

/* Placed at 0x0A00 by the Makefile (--section-start). */
.section .rcp_palette,"aw",@nobits
rcproam_car_palette:
    .space 16

.section .text.RcpCopyTile64,"ax",@progbits
.type RcpCopyTile64,@function
/* void RcpCopyTile64(uint8_t *dst, const uint8_t *src_flash)
 * 64 x (LPM + ST). Sixteen pixels per group reduce loop overhead by
 * 24 cycles per tile, using 16 more flash bytes than the four-pixel loop. */
RcpCopyTile64:
    movw XL,r24
    movw ZL,r22
.Lcopy_tile64:
    ldi  r18,(64/RCP_TILE_COPY_GROUP)
.Lcopy_tile_group:
    .rept RCP_TILE_COPY_GROUP
    lpm  r0,Z+
    st   X+,r0
    .endr
    dec  r18
    brne .Lcopy_tile_group
    ret
.size RcpCopyTile64,.-RcpCopyTile64

#if !defined(RCP_VM_ASM_BUILDERS) || RCP_VM_ASM_BUILDERS
.section .text.RcpCopyTilesFromIds,"ax",@progbits
.global RcpCopyTilesFromIds
.type RcpCopyTilesFromIds,@function
/* first=r24, count=r22, prefetched IDs=r21:r20. Copy consecutive RAM
 * tiles while carrying X between tiles, instead of returning to C for
 * each source/destination calculation. Only Y needs saving. Count may be
 * zero; first+count must fit the existing pool. No SPI or interrupt changes. */
RcpCopyTilesFromIds:
    push r28
    push r29
    movw YL,r20
    mov r19,r22
    tst r19
    breq .Lcopy_ids_done
    ldi r20,64
    mul r24,r20
    movw XL,r0
    clr r1
    ldi r24,hi8(rcproam_vm_ram_tiles)
    add XH,r24
.Lcopy_ids_next:
    ld r24,Y+
    mul r24,r20
    movw ZL,r0
    clr r1
    subi ZL,lo8(-(rcproam_track_tiles))
    sbci ZH,hi8(-(rcproam_track_tiles))
    /* Inline the copy so no per-tile call/return remains. In production the
     * unused single-tile entry is discarded, keeping flash use bounded. */
    ldi r18,(64/RCP_TILE_COPY_GROUP)
.Lcopy_ids_group:
    .rept RCP_TILE_COPY_GROUP
    lpm r0,Z+
    st X+,r0
    .endr
    dec r18
    brne .Lcopy_ids_group
    dec r19
    brne .Lcopy_ids_next
.Lcopy_ids_done:
    pop r29
    pop r28
    ret
.size RcpCopyTilesFromIds,.-RcpCopyTilesFromIds
#endif

.section .text.RcpBlitCar4,"ax",@progbits
/* void RcpBlitCar4(const uint8_t *frame,        r25:r24  (scratch RAM, 128 bytes)
 *                  const uint8_t *tile_index,   r23:r22  (rows*cols RAM tiles)
 *                  uint8_t cols,                r20      (2 or 3)
 *                  uint8_t xoff,                r18      (0..7)
 *                  uint8_t yoff,                r16      (0..7)
 *                  uint8_t flags)               r14      (bit0 flipX, bit1 flipY)
 *
 * Register use:
 *   r2:r3 / r4:r5 / r6:r7  destination row pointers for tile columns 0/1/2
 *   r8  xoff        r9  8-xoff        r10 flags      r11 rows left
 *   r12 py (0..7)   r13:r15 signed source step applied after each row
 *   r16:r17 &tile_index[tile_row*cols]  r20 cols
 *   r18 packed byte r19 segment pixel count
 *   Y palette (YH fixed, YL = index), X destination, Z source
 *
 * Source stepping: every row consumes exactly 8 packed bytes, so after a
 * row Z needs only a constant correction: forward 0 / flipY -16,
 * flipX(backward) +16 / flipX+flipY 0.
 */
RcpBlitCar4:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r15
    push r16
    push r17
    push r28
    push r29

    mov  r8,r18                  /* xoff */
    ldi  r19,8
    sub  r19,r18
    mov  r9,r19                  /* 8-xoff */
    mov  r10,r14                 /* flags */
    mov  r12,r16                 /* py = yoff */
    movw r16,r22                 /* tile_index row 0 */
    ldi  YH,hi8(rcproam_car_palette)
    ldi  r19,16
    mov  r11,r19

    /* Z = first source byte; r13:r15 = per-row correction */
    movw ZL,r24
    clr  r13
    clr  r15
    sbrs r10,1
    rjmp 1f
    adiw ZL,60                   /* flipY: start at row 15 (120 bytes) */
    adiw ZL,60
    ldi  r19,-16
    mov  r13,r19
    com  r15                     /* r15 = 0xff */
1:  sbrs r10,0
    rjmp 2f
    adiw ZL,7                    /* flipX: last byte of the row */
    ldi  r19,16
    add  r13,r19                 /* -16+16 = 0 (flipXY) or +16 (flipX) */
    brne 2f
    clr  r15                     /* flipXY: correction is exactly 0 */
2:
    rcall .Lband

.Lrow:
    clt                          /* each row starts on a fresh source byte */
    movw XL,r2
    mov  r19,r9
    rcall .Lseg
    movw XL,r4
    ldi  r19,8
    rcall .Lseg
    tst  r8
    breq 3f
    movw XL,r6
    mov  r19,r8
    rcall .Lseg
3:
    add  ZL,r13
    adc  ZH,r15

    dec  r11
    breq .Ldone

    /* next pixel row: +8 within the tile, or move to the next tile row */
    ldi  r19,8
    add  r2,r19
    add  r4,r19
    add  r6,r19
    inc  r12
    sbrs r12,3
    rjmp .Lrow
    clr  r12
    add  r16,r20
    adc  r17,r1
    rcall .Lband
    rjmp .Lrow

.Ldone:
    clr  r1
    pop  r29
    pop  r28
    pop  r17
    pop  r16
    pop  r15
    pop  r13
    pop  r12
    pop  r11
    pop  r10
    pop  r9
    pop  r8
    pop  r7
    pop  r6
    pop  r5
    pop  r4
    pop  r3
    pop  r2
    ret

/* Build the three destination row pointers for the current tile row:
 *   Pn = ram_tiles + tile_index[n]*64 + py*8  (+xoff for column 0)
 * RAM tiles are page aligned, so the low byte never carries. Column 2 is
 * computed even when unused (index read stays inside tile_index[9]). */
.Lband:
    mov  r18,r12
    lsl  r18
    lsl  r18
    lsl  r18                     /* py*8 */
    ldi  r19,64
    movw XL,r16
    ld   r24,X+
    mul  r24,r19
    movw r2,r0
    ld   r24,X+
    mul  r24,r19
    movw r4,r0
    ld   r24,X
    mul  r24,r19
    movw r6,r0
    clr  r1
    ldi  r24,hi8(rcproam_vm_ram_tiles)
    add  r3,r24
    add  r5,r24
    add  r7,r24
    add  r2,r18
    add  r4,r18
    add  r6,r18
    add  r2,r8                   /* column 0 starts at xoff */
    ret

/* One destination segment: X = start, r19 = pixels (>=1).
 * Keeps Z and the T flag (pending low/high nibble) across segments. */
.Lseg:
#if RCP_SPRITE_OPACITY
    /* An omitted destination cell contains no opaque source pixels. Walk
     * its packed stream without palette lookup, preserving nibble state. */
    cpi XH,hi8(rcproam_vm_ram_tiles+RCPROAM_VM_RAM_TILES*64)
    brsh .Lsparse_skip
#endif
    sbrc r10,0
    rjmp .Lbwd

    /* forward walk: high nibble (fresh byte) then low nibble */
    brts .Lf_lo
.Lf_hi:
    ld   r18,Z+
    mov  YL,r18
    swap YL
    andi YL,0x0f
    breq 1f
    ld   r0,Y
    st   X,r0
1:  inc  XL
    dec  r19
    breq .Lend_pending
.Lf_lo:
    mov  YL,r18
    andi YL,0x0f
    breq 2f
    ld   r0,Y
    st   X,r0
2:  inc  XL
    dec  r19
    brne .Lf_hi
    clt
    ret

    /* backward walk (flip X): low nibble (fresh byte) then high nibble */
.Lbwd:
    brts .Lb_hi
.Lb_lo:
    ld   r18,Z
    sbiw ZL,1
    mov  YL,r18
    andi YL,0x0f
    breq 3f
    ld   r0,Y
    st   X,r0
3:  inc  XL
    dec  r19
    breq .Lend_pending
.Lb_hi:
    mov  YL,r18
    swap YL
    andi YL,0x0f
    breq 4f
    ld   r0,Y
    st   X,r0
4:  inc  XL
    dec  r19
    brne .Lb_lo
    clt
    ret

.Lend_pending:
    set
    ret

#if RCP_SPRITE_OPACITY
.Lsparse_skip:
    brts .Lsparse_pending
    ld r18,Z+
    sbrc r10,0
    sbiw ZL,2
    set
    dec r19
    breq .Lsparse_done
.Lsparse_pending:
    clt
    dec r19
    brne .Lsparse_skip
.Lsparse_done:
    ret
#endif

#if !defined(RCP_VM_ASM_BUILDERS) || RCP_VM_ASM_BUILDERS
.section .text.RcpBlitParticle4,"ax",@progbits
.global RcpBlitParticle4
.type RcpBlitParticle4,@function
/* Flash 8x8 4bpp frame=r25:r24, tile list=r23:r22, cols=r20,
 * xoff=r18, yoff=r16. The caller loads the shared RAM palette, including
 * badge ink at index 7. Zero is transparent even if palette[0] is nonzero;
 * other indices (including opaque black) always store their palette value.
 * r2:r3/r4:r5 are destination rows, r16:r17 the tile-list row pointer.
 * r21=xoff, r22=8-xoff, r23=rows left, r24=pixel row within a tile. */
RcpBlitParticle4:
    .irp reg,2,3,4,5,16,17,28,29
    push r\reg
    .endr
    movw ZL,r24
    mov r24,r16
    movw r16,r22
    mov r21,r18
    ldi r22,8
    sub r22,r21
    ldi r23,8
    ldi YH,hi8(rcproam_car_palette)
    rcall .Lpart_band
.Lpart_row:
    clt
    movw XL,r2
    mov r19,r22
    rcall .Lpart_segment
    tst r21
    breq .Lpart_next_row
    movw XL,r4
    mov r19,r21
    rcall .Lpart_segment
.Lpart_next_row:
    dec r23
    breq .Lpart_done
    inc r24
    sbrc r24,3
    rjmp .Lpart_next_band
    ldi r19,8
    add r2,r19
    add r4,r19
    rjmp .Lpart_row
.Lpart_next_band:
    clr r24
    add r16,r20
    adc r17,r1
    rcall .Lpart_band
    rjmp .Lpart_row
.Lpart_done:
    .irp reg,29,28,17,16,5,4,3,2
    pop r\reg
    .endr
    ret
.Lpart_band:
    mov r18,r24
    lsl r18
    lsl r18
    lsl r18
    movw XL,r16
    ldi r19,64
    ld r25,X+
    mul r25,r19
    movw r2,r0
    tst r21
    breq .Lpart_one_column
    ld r25,X
    mul r25,r19
    movw r4,r0
.Lpart_one_column:
    clr r1
    ldi r25,hi8(rcproam_vm_ram_tiles)
    add r3,r25
    add r5,r25
    add r2,r18
    add r4,r18
    add r2,r21
    ret
/* A segment may end between nibbles. T carries the pending low nibble
 * into the second tile; each new source row begins with T cleared. */
.Lpart_segment:
    brts .Lpart_low
.Lpart_high:
    lpm r18,Z+
    mov YL,r18
    swap YL
    andi YL,0x0f
    breq .Lpart_high_clear
    ld r0,Y
    st X,r0
.Lpart_high_clear:
    inc XL
    dec r19
    breq .Lpart_pending
.Lpart_low:
    mov YL,r18
    andi YL,0x0f
    breq .Lpart_low_clear
    ld r0,Y
    st X,r0
.Lpart_low_clear:
    inc XL
    dec r19
    brne .Lpart_high
    clt
    ret
.Lpart_pending:
    set
    ret
.size RcpBlitParticle4,.-RcpBlitParticle4
#endif

/* Expand one flash LZ frame into the existing 128-byte blitter scratch.
 * Literals have bit7 clear; matches encode distance-1 then length. */
.section .text.RcpExpandCar3,"ax",@progbits
.global RcpExpandCar3
RcpExpandCar3:
    movw XL,r24
    movw ZL,r22
    ldi r24,128
.Lcar_lz:
    lpm r18,Z+
    sbrc r18,7
    rjmp .Lcar_match
    st X+,r18
    dec r24
    brne .Lcar_lz
    ret
.Lcar_match:
    andi r18,127
    inc r18
    lpm r19,Z+
    sub r24,r19                 /* account for the whole match once */
    movw r22,ZL
    movw ZL,XL
    sub ZL,r18
    sbc ZH,r1
.Lcar_copy:
#if !defined(RCP_VM_ASM_BUILDERS) || RCP_VM_ASM_BUILDERS
    /* Every generated backreference has length >=3. Copy that guaranteed
     * prefix without a per-byte counter/branch, retaining overlapping LZ
     * semantics by storing each byte before loading the next one. */
    subi r19,3
    .rept 3
    ld r18,Z+
    st X+,r18
    .endr
    breq .Lcar_copy_done
#endif
.Lcar_copy_tail:
    ld r18,Z+
    st X+,r18
    dec r19
    brne .Lcar_copy_tail
.Lcar_copy_done:
    movw ZL,r22
    tst r24
    brne .Lcar_lz
    ret
.size RcpExpandCar3,.-RcpExpandCar3
