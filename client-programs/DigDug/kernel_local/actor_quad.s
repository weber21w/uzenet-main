/* Actor(int16_t x, uint16_t worldY, uint8_t frame).
 * Fast fused 16x16 even-offset path handles moving bank-0 non-Y-flipped actors
 * strictly inside the viewport without 4x ArcadeBlitFragment / 16x BlitSpriteExtended
 * dispatch overhead, allocating only cells that contain non-transparent ink.
 * Odd-X, Y-flipped, edge-clipped, P2-recolored, or sparse frames use the 4-tile loop. */
#include <defines.h>
.section .text.Actor,"ax",@progbits
.global Actor
.type Actor,@function

Actor:
    /* Immediate 0-push exit if VBlank draw window already closed. */
    lds r18,arcade_draw_closed
    tst r18
    breq 1f
    ret
1:
    /* Eligibility for fused 16x16 even-offset (including aligned!) path:
     * 0 <= x <= 208, even (dx,dy), bank 0 no Y-flip (including P2 recolor!),
     * worldY in [max(camera_y,16) .. min(272, camera_y+184)], all 4 tiles != 255. */
    tst r25
    brne .L_actor_quad
    cpi r24,209
    brsh .L_actor_quad
    mov r18,r24
    or r18,r22
    sbrc r18,0
    rjmp .L_actor_quad
    ldi r30,lo8(sprite_frame_flags)
    ldi r31,hi8(sprite_frame_flags)
    add r30,r20
    adc r31,r1
    lpm r21,Z
    mov r18,r21
    andi r18,0xC2
    brne .L_actor_quad
    cpi r22,lo8(273)
    ldi r18,hi8(273)
    cpc r23,r18
    brsh .L_actor_quad
    lds r18,arcade_camera_y
    mov r19,r18
    cpi r19,16
    brsh 2f
    ldi r19,16
2:
    cp r22,r19
    cpc r23,r1
    brlo .L_actor_quad
    mov r26,r18
    clr r27
    subi r26,lo8(-200)
    sbci r27,hi8(-200)
    movw r30,r22
    adiw r30,16
    cp r26,r30
    cpc r27,r31
    brlo .L_actor_quad
    ldi r18,4
    mul r20,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(sprite_frames))
    sbci r31,hi8(-(sprite_frames))
    lpm r18,Z+                   /* t0 */
    cpi r18,255
    breq .L_actor_quad
    lpm r19,Z+                   /* t1 */
    cpi r19,255
    breq .L_actor_quad
    lpm r26,Z+                   /* t2 */
    cpi r26,255
    breq .L_actor_quad
    lpm r27,Z                    /* t3 */
    cpi r27,255
    breq .L_actor_quad
    rjmp .L_a16_enter

.L_actor_quad:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r16,r24
    movw r14,r22
    ldi r30,lo8(sprite_frame_flags)
    ldi r31,hi8(sprite_frame_flags)
    add r30,r20
    adc r31,r1
    lpm r13,Z
    ldi r25,4
    mul r20,r25
    movw r28,r0
    clr r1
    subi r28,lo8(-(sprite_frames))
    sbci r29,hi8(-(sprite_frames))
    clr r12
.L_aq_loop:
    lds r25,arcade_draw_closed
    tst r25
    brne .L_actor_done
    movw r30,r28
    lpm r20,Z+
    movw r28,r30
    cpi r20,255
    breq .L_aq_next
    movw r24,r16
    sbrc r12,0
    adiw r24,8
    tst r25
    brne .L_aq_next
    movw r22,r14
    sbrs r12,1
    rjmp 3f
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
3:
    mov r18,r13
    call ArcadeBlitTile
.L_aq_next:
    inc r12
    sbrs r12,2
    rjmp .L_aq_loop
.L_actor_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret

/* ========================================================================
 * Fused 16x16 even-offset path.
 * Permanent registers:
 *   r4 = dest_y0 * 4 (per band)       r5 = num_rows (per band)
 *   r6 = px = (x & 7) >> 1 (0..3)     r7 = dy = worldY & 7 (0,2,4,6)
 *   r8 = flip (0 or 1)                r9 = t2, r10 = t3
 *   r11 = saved dest_col_pair         r12:r13 = srcL, r14:r15 = srcR
 *   r16:r17 = vram_row ptr            r28:r29 = cell/source cursor
 * ======================================================================== */
.L_a16_enter:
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
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    lds r25,arcade_coop
    sbrc r25,3
    ori r21,2
    mov r8,r21                   /* bit 0 = flip, bit 1 = P2 color remap */
    mov r9,r26                   /* t2 */
    mov r10,r27                  /* t3 */
    mov r25,r24
    andi r25,7
    lsr r25
    mov r6,r25                   /* px = (x & 7) >> 1 */
    mov r25,r22
    andi r25,7
    mov r7,r25                   /* dy = worldY & 7 */
    /* Compute vram_row0 = vram + (worldY >> 3) * 28 + (x >> 3) into r16:r17. */
    lsr r22
    lsr r22
    lsr r22
    sbrc r23,0
    ori r22,32
    ldi r25,VRAM_TILES_H
    mul r22,r25
    lsr r24
    lsr r24
    lsr r24
    add r0,r24
    clr r25
    adc r1,r25
    movw r16,r0
    clr r1
    subi r16,lo8(-(vram))
    sbci r17,hi8(-(vram))
    /* srcL = sprite_tiles + t0*32, srcR = sprite_tiles + t1*32 */
    rcall .L_a16_load_pair
    /* Cell-row 0: dest_y0 = dy, num_rows = 8 - dy */
    rcall .L_a16_guard
    brcs .L_a16_done
    rcall .L_a16_band_dy
    /* Cell-row 1: vram_row0 + 28 */
    subi r16,lo8(-VRAM_TILES_H)
    sbci r17,hi8(-VRAM_TILES_H)
    rcall .L_a16_guard
    brcs .L_a16_done
    tst r7
    breq .L_a16_row1_bottom
    /* Top slice of Cell-row 1: dest_y0 = 0, num_rows = dy (srcL/srcR already at row 8-dy) */
    clr r4
    mov r5,r7
    rcall .L_a16_band
.L_a16_row1_bottom:
    mov r18,r9                   /* t2 */
    mov r19,r10                  /* t3 */
    rcall .L_a16_load_pair
    rcall .L_a16_band_dy
    /* Cell-row 2 (only if dy != 0): vram_row0 + 56 */
    tst r7
    breq .L_a16_done
    subi r16,lo8(-VRAM_TILES_H)
    sbci r17,hi8(-VRAM_TILES_H)
    rcall .L_a16_guard
    brcs .L_a16_done
    clr r4
    mov r5,r7
    rcall .L_a16_band
.L_a16_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    ret

.L_a16_band_dy:
    mov r4,r7
    lsl r4
    lsl r4                       /* dest_y0 * 4 */
    ldi r24,8
    sub r24,r7
    mov r5,r24                   /* num_rows = 8 - dy */
    rjmp .L_a16_band

/* Convert r18 (left tile), r19 (right tile) -> r12:r13 (srcL), r14:r15 (srcR). */
.L_a16_load_pair:
    ldi r25,32
    mul r18,r25
    movw r12,r0
    ldi r24,lo8(sprite_tiles)
    ldi r25,hi8(sprite_tiles)
    add r12,r24
    adc r13,r25
    ldi r25,32
    mul r19,r25
    movw r14,r0
    clr r1
    ldi r25,hi8(sprite_tiles)
    add r14,r24
    adc r15,r25
    ret

/* 3-line deadline check per cell-row (safe for 8-row flame strips). Returns C=1 if closed. */
.L_a16_guard:
    lds r25,sync_phase
    tst r25
    breq 1f
    lds r25,sync_pulse
    cpi r25,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+4
    brsh 1f
    ldi r25,1
    sts arcade_draw_closed,r25
    sec
    ret
1:
    clc
    ret

/* Render one horizontal band (r5 rows at dest_y_bytes=r4) across Cell 0, 1 [, 2].
 * Advances r12:r13 (srcL) and r14:r15 (srcR) by r5 * 4 bytes. */
.L_a16_band:
    /* Strip A: Cell 0 (vram_row+0), srcL left portion, w = 4-px, dest_col = px */
    movw r28,r16
    movw r30,r12
    rcall .L_a16_left_strip
    /* Strip B1 (only if px != 0): Cell 1 (vram_row+1), srcL right portion, w = px, dest_col = 0 */
    tst r6
    breq .L_a16_band_b2
    movw r28,r16
    adiw r28,1
    movw r30,r12
    rcall .L_a16_right_strip
.L_a16_band_b2:
    /* Strip B2: Cell 1 (vram_row+1), srcR left portion, w = 4-px, dest_col = px */
    movw r28,r16
    adiw r28,1
    movw r30,r14
    rcall .L_a16_left_strip
    /* Strip C (only if px != 0): Cell 2 (vram_row+2), srcR right portion, w = px, dest_col = 0 */
    tst r6
    breq .L_a16_band_adv
    movw r28,r16
    adiw r28,2
    movw r30,r14
    rcall .L_a16_right_strip
.L_a16_band_adv:
    mov r24,r5
    lsl r24
    lsl r24
    add r12,r24
    adc r13,r1
    add r14,r24
    adc r15,r1
    ret

.L_a16_left_strip:
    ldi r21,4
    sub r21,r6
    mov r22,r6
    sbrc r8,0
    adiw r30,3
    rjmp .L_a16_strip

.L_a16_right_strip:
    /* Y = vram_cell, Z = tile_src, px != 0. Set w=px, dest_col=0, src offset. */
    mov r21,r6
    clr r22
    sbrs r8,0
    rjmp 1f
    mov r24,r6
    dec r24                      /* flip: px - 1 */
    rjmp 2f
1:
    ldi r24,4
    sub r24,r6                   /* fwd: 4 - px */
2:
    add r30,r24
    adc r31,r1
    /* Fall through into .L_a16_strip */

/* Blit one strip: Y=vram_cell_ptr, Z=src_start, r21=w(1..4), r22=dest_col(0..3),
 * r4=dest_y*4, r5=num_rows, r8=flip. Allocates ROM cell lazily on first ink. */
.L_a16_strip:
    ld r24,Y
    sbrs r24,7
    rjmp .L_a16_have_ram
    /* ROM cell: check pool capacity, then scan strip for first non-0xFF pair. */
    lds r25,free_tile_index
    cpi r25,SPRITE_RAM_TILES_COUNT
    brlo 1f
    ret
1:
    mov r19,r5                   /* rows remaining */
    ldi r20,4
    sbrs r8,0
    rjmp 2f
    add r20,r21                  /* flip gap = 4 + w */
    rjmp 3f
2:
    sub r20,r21                  /* fwd gap = 4 - w */
3:
.L_a16_scan_row:
    movw r26,r30                 /* save start of this row */
    mov r18,r21
.L_a16_scan_col:
    lpm r23,Z+
    sbrc r8,0
    sbiw r30,2
    cpi r23,0xFF
    brne .L_a16_alloc_row
    dec r18
    brne .L_a16_scan_col
    add r30,r20
    adc r31,r1
    dec r19
    brne .L_a16_scan_row
    ret

.L_a16_alloc_row:
    /* Found ink in row (r5 - r19); X = start of that row, r19 = remaining rows. */
    mov r11,r22                  /* save dest_col */
    mov r23,r19                  /* save remaining rows (preserved by CopyGameTileToRam!) */
    mov r18,r25
    inc r18
    sts free_tile_index,r18
    ldi r18,3
    mul r25,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(ram_tiles_restore))
    sbci r31,hi8(-(ram_tiles_restore))
    st Z+,r28
    st Z+,r29
    st Z,r24
    st Y,r25
    movw r28,r26                 /* save row_start in Y across CopyGameTileToRam */
    subi r24,128
    mov r22,r25
    call CopyGameTileToRam
    mov r24,r22                  /* ram_idx */
    movw r30,r28                 /* row_start */
    mov r22,r11                  /* dest_col */
    mov r19,r23                  /* remaining rows */
    mov r20,r5
    sub r20,r19
    lsl r20
    lsl r20
    rjmp .L_a16_ram_ptr

.L_a16_have_ram:
    cpi r24,SPRITE_RAM_TILES_COUNT
    brlo 2f
    ret
2:
    clr r20
    mov r19,r5                   /* num_rows */
.L_a16_ram_ptr:
    /* X = ram_tiles + ram_idx*32 + dest_y*4 + r20 + dest_col */
    ldi r25,32
    mul r24,r25
    movw r26,r0
    clr r1
    add r20,r4
    add r20,r22
    add r26,r20
    adc r27,r1
    subi r26,lo8(-(ram_tiles))
    sbci r27,hi8(-(ram_tiles))
.L_a16_blit_go:
    ldi r20,4
    sub r20,r21                  /* dest row gap = 4 - w */
    sbrc r8,0
    rjmp .L_a16_blit_flip
.L_a16_fwd_row:
    mov r18,r21
.L_a16_fwd_col:
    lpm r24,Z+
    cpi r24,225
    brsh .L_a16_fwd_spec
    sbrc r8,1
    rcall .L_a16_p2_solid
    st X+,r24
    dec r18
    brne .L_a16_fwd_col
    rjmp .L_a16_fwd_next_row
.L_a16_fwd_spec:
    cpi r24,0xFF
    breq .L_a16_fwd_tr
    sbrc r8,1
    rcall .L_a16_p2_part
    movw r28,r30
    call BlitMergePartialCode
    movw r30,r28
    dec r18
    brne .L_a16_fwd_col
    rjmp .L_a16_fwd_next_row
.L_a16_fwd_tr:
    adiw r26,1
    dec r18
    brne .L_a16_fwd_col
.L_a16_fwd_next_row:
    add r30,r20
    adc r31,r1
    add r26,r20
    adc r27,r1
    dec r19
    brne .L_a16_fwd_row
    ret

.L_a16_blit_flip:
    movw r28,r30
    ldi r25,4
    add r25,r21                  /* src row gap = 4 + w */
.L_a16_flip_row:
    mov r18,r21
.L_a16_flip_reload:
    movw r30,r28
.L_a16_flip_col:
    lpm r24,Z
    sbiw r30,1
    cpi r24,225
    brsh .L_a16_flip_spec
    movw r28,r30
    mov r30,r24
    ldi r31,hi8(BlitCodeFlipTable)
    lpm r24,Z
    sbrc r8,1
    rcall .L_a16_p2_solid
    st X+,r24
    dec r18
    brne .L_a16_flip_reload
    rjmp .L_a16_flip_next_row
.L_a16_flip_spec:
    cpi r24,0xFF
    breq .L_a16_flip_tr
    movw r28,r30
    mov r30,r24
    ldi r31,hi8(BlitCodeFlipTable)
    lpm r24,Z
    sbrc r8,1
    rcall .L_a16_p2_part
    call BlitMergePartialCode
    dec r18
    brne .L_a16_flip_reload
    rjmp .L_a16_flip_next_row
.L_a16_flip_tr:
    adiw r26,1
    dec r18
    brne .L_a16_flip_col
    movw r28,r30
.L_a16_flip_next_row:
    add r28,r25
    adc r29,r1
    add r26,r20
    adc r27,r1
    dec r19
    brne .L_a16_flip_row
    ret

/* Compact P2 tunic recolor helpers (1->4, 2->5); preserve Z, Y, X, r18..r21, r25. */
.L_a16_p2_solid:
    movw r22,r30
    mov r0,r25
    mov r30,r24
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r24,Z
    mov r25,r24
    andi r25,0x0F
    dec r25
    cpi r25,2
    brsh 1f
    subi r24,lo8(-3)
1:
    mov r25,r24
    andi r25,0xF0
    subi r25,0x10
    cpi r25,0x20
    brsh 2f
    subi r24,lo8(-0x30)
2:
    mov r30,r24
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r24,Z
    mov r25,r0
    movw r30,r22
    ret
.L_a16_p2_part:
    mov r0,r25
    mov r25,r24
    subi r25,226
    cpi r25,2
    brlo 3f
    subi r25,15
    cpi r25,2
    brsh 4f
3:
    subi r24,lo8(-3)
4:
    mov r25,r0
    ret
.size Actor,.-Actor
