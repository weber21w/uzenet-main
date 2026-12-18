/*
 * Uzebox Video Mode 20 - Block Attack dual-field renderer
 *
 * 30x26, 8x8 tiles, no sprites; one-tile NTSC-safe gutters at x=0/29.
 * Normal/title screens render from vram[] exactly like a stripped Mode 5
 * TILE_WIDTH=8 path. Gameplay scanlines branch by a scanlines-until-field
 * counter, then use vram[] field regions plus two tiny 12x2 guard row buffers.
 *
 * This file is intended to live in the Uzebox kernel video mode directory.
 * The normal vram[] path is Mode-5-derived. The gameplay field path is a
 * fixed segmented renderer streams P1 field, center vram[], and P2 field.
 * Host regressions lock the static 6-cycle/pixel tile-stream cadence and the
 * setup/tail compensation; final sync still requires AVR-GCC/CUzeBox/hardware.
 */

.global vram
.global SetTile
.global ClearVram
.global SetFontTilesIndex
.global SetTileTable
.global SetFont
.global sub_video_mode20
.global sub_video_mode_blockattack
.global render_tile_line_30
.global render_gameplay_field_line

.global ba_vm_field_start
.global ba_vm_field_end
.global ba_vm_lines_until_field
.global ba_vm_field_lines_left
.global ba_vm_fine_y
.global ba_vm_p1_start_lo
.global ba_vm_p1_start_hi
.global ba_vm_p2_start_lo
.global ba_vm_p2_start_hi
.global ba_vm_p1_guard_lo
.global ba_vm_p1_guard_hi
.global ba_vm_p2_guard_lo
.global ba_vm_p2_guard_hi
.global ba_vm_p1_visible_rows_left
.global ba_vm_p2_visible_rows_left

#ifndef TILE_WIDTH
#define TILE_WIDTH 8
#endif

#ifndef TILE_HEIGHT
#define TILE_HEIGHT 8
#endif

#ifndef VRAM_TILES_H
#define VRAM_TILES_H 30
#endif

#ifndef VRAM_TILES_V
#define VRAM_TILES_V 26
#endif

#ifndef SCREEN_TILES_H
#define SCREEN_TILES_H 30
#endif

#ifndef VRAM_SIZE
#define VRAM_SIZE 780
#endif

#ifndef BA_FIELD_VISIBLE_SCANLINES
#define BA_FIELD_VISIBLE_SCANLINES 192
#endif

#ifndef BA_FIELD_COLS
#define BA_FIELD_COLS 12
#endif

#ifndef BA_VRAM_STRIDE
#define BA_VRAM_STRIDE 30
#endif

#ifndef BA_EXPERIMENTAL_SPLIT_SCROLL
#define BA_EXPERIMENTAL_SPLIT_SCROLL 0
#endif

.section .bss
vram:			.space VRAM_SIZE
tile_table_lo:		.space 1
tile_table_hi:		.space 1
font_tile_index:	.space 1

/*
 * Per-raster copies of the prepared visible-row counts.  The scanline
 * loop is allowed to consume these to zero; the C-prepared globals must
 * remain immutable so a late main loop can safely repeat the last frame.
 */
ba_vm_p1_visible_rows_work:	.space 1
ba_vm_p2_visible_rows_work:	.space 1

.section .text

/*
 * Register contract inside sub_video_mode20:
 *
 * r10 = phase scanlines left
 * r22 = normal vram tile-line offset, 0..7
 * Y   = normal vram row pointer
 *
 * r9  = top normal scanlines before gameplay field, 255 = normal-only;
 *       repurposed as center source-pointer high byte inside the line renderer
 * r8  = gameplay field scanlines; repurposed as center source-pointer low byte
 * r6  = P1 tile-line offset, scroll-adjusted, 0..7
 * r7  = P2 tile-line offset, scroll-adjusted, 0..7
 * r2:r3 = P1 current field source row pointer, vram[] or guard[]
 * r4:r5 = P2 current field source row pointer, vram[] or guard[]
 * r8:r9 = center vram[] source pointer during the line renderer
 * r12:r13 = center tile-table row base during the line renderer
 */
sub_video_mode20:
sub_video_mode_blockattack:

#if BA_EXPERIMENTAL_SPLIT_SCROLL == 0
	/*
	 * Stable bring-up path: this is deliberately the stock Mode 5 TILE_WIDTH=8
	 * frame loop, using our 30-tile renderer below.  No field dispatch, extra
	 * state loads, or mid-frame source changes are allowed here.  This gives us
	 * a known-good HSync/VSync baseline while gameplay and dirty rendering are
	 * verified on CUzeBox/hardware.
	 */
	WAIT ZL,1347

	ldi YL,lo8(vram)
	ldi YH,hi8(vram)

	lds r10,render_lines_count

	clr r22
	ldi r23,TILE_WIDTH

ba_safe_next_text_line:
	rcall hsync_pulse

	WAIT r19,261 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_tile_line_30

	WAIT r19,48 - CENTER_ADJUSTMENT

	dec r10
	breq ba_safe_text_frame_end

	lpm
	inc r22

	cpi r22,8
	breq ba_safe_next_text_row

	lpm
	lpm
	lpm
	nop

	rjmp ba_safe_next_text_line

ba_safe_next_text_row:
	clr r22

	clr r0
	ldi r19,VRAM_TILES_H
	add YL,r19
	adc YH,r0

	lpm
	nop

	rjmp ba_safe_next_text_line

ba_safe_text_frame_end:
	ldi r19,5
	dec r19
	brne .-4
	rjmp .

	rcall hsync_pulse

	lds ZL,sync_flags
	ldi r20,SYNC_FLAG_FIELD
	ori ZL,SYNC_FLAG_VSYNC
	eor ZL,r20
	sts sync_flags,ZL

	ldi ZL,(1<<OCF1A)
	sts _SFR_MEM_ADDR(TIFR1),ZL

	ret

#else

	; Wasted/alignment line. Use this window to load hot frame state.
	;
	; The custom mode loads considerably more frame state than stock Mode 5.
	; The 1315-cycle wait plus the eight-cycle raster-counter snapshot and
	; the remaining fixed setup/dispatch below reaches
	; the first HSync at the same phase as Mode 5's 1347-cycle wait + 6 cycles.
	; Local trampolines keep BRxx targets in range without disturbing that phase.
	WAIT ZL,1315

	ldi YL,lo8(vram)
	ldi YH,hi8(vram)

	clr r22
	ldi r23,TILE_WIDTH

	; Counter based line switch. ba_vm_lines_until_field == 255 means
	; normal/title/setup rendering for the whole frame.
	lds r9,ba_vm_lines_until_field
	lds r8,ba_vm_field_lines_left

	; Starting field tile-row offsets and pointers are prepared by C in
	; BA_VideoPrepareFrame(), then loaded here during the long alignment wait.
	lds r6,ba_vm_fine_y
	lds r7,ba_vm_fine_y+1
	lds r2,ba_vm_p1_start_lo
	lds r3,ba_vm_p1_start_hi
	lds r4,ba_vm_p2_start_lo
	lds r5,ba_vm_p2_start_hi

	; Snapshot the prepared row counts into raster-private work bytes.
	; These eight cycles replace eight cycles removed from the startup WAIT,
	; so first-HSync phase is unchanged from the hardware-verified build.
	lds r19,ba_vm_p1_visible_rows_left
	sts ba_vm_p1_visible_rows_work,r19
	lds r19,ba_vm_p2_visible_rows_left
	sts ba_vm_p2_visible_rows_work,r19

	; Title/setup path: one plain Mode-5-style normal loop. No field branch
	; is evaluated inside active scanlines.
	ldi r19,255
	cp r9,r19
	breq ba_normal_full_frame_trampoline
	tst r8
	breq ba_normal_full_frame_trampoline

	; Range-safe dispatch compensation. The original direct BRxx instructions
	; could not reach ba_normal_full_frame once this renderer grew beyond the
	; AVR 7-bit PC-relative branch range. Gameplay takes this 2-cycle RJMP; a
	; normal/title frame takes the 2-cycle trampoline RJMP below. WAIT above is
	; two cycles shorter, so both paths retain their previous first-line timing.
	rjmp ba_gameplay_dispatch_done

ba_normal_full_frame_trampoline:
	rjmp ba_normal_full_frame

ba_gameplay_dispatch_done:

	; Gameplay path: first draw the top normal/status lines. The final top
	; line still advances Y/r22 because the next scanline is the field area.
	mov r10,r9
	tst r10
	breq ba_start_field_loop

ba_top_normal_line:
	rcall hsync_pulse

	WAIT r19,261 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_tile_line_30

	WAIT r19,48 - CENTER_ADJUSTMENT

	; Match the stock Mode 5 20-cycle scanline tail exactly.
	lpm
	; Advance normal vram scanline state for the next line/phase.
	inc r22
	cpi r22,8
	breq ba_top_next_text_row

	dec r10
	breq ba_start_field_loop_pad10

	lpm
	lpm
	lpm
	nop
	rjmp ba_top_normal_line

ba_top_next_text_row:
	clr r22

	clr r0
	ldi r19,VRAM_TILES_H
	add YL,r19
	adc YH,r0

	dec r10
	breq ba_start_field_loop_pad4

	lpm
	nop
	rjmp ba_top_normal_line

ba_start_field_loop_pad10:
	; With the stock Mode 5 LPM restored above, 11 cycles remain here.
	lpm
	lpm
	rjmp .
	nop
	rjmp ba_start_field_loop

ba_start_field_loop_pad4:
	; New-tile-row transition needs five cycles to preserve the 20-cycle tail.
	rjmp .
	nop
	rjmp ba_start_field_loop

ba_start_field_loop:
	; Field scanlines use their own loop and pre-wait. The renderer computes
	; independent P1, fixed-center, and P2 tile-row bases.
	; Its setup is 22 cycles longer than render_tile_line_30, so the
	; pre-wait is 22 cycles shorter to preserve first-pixel alignment.
	mov r10,r8

ba_field_line:
	rcall hsync_pulse

	WAIT r19,239 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_gameplay_field_line

	; No post-render WAIT is required. After first-pixel alignment the field
	; renderer returns two cycles later than the normal renderer, and the fixed
	; 66-cycle tail below is exactly two cycles shorter than Mode 5's 68-cycle
	; post-render wait+tail.
	dec r10
	breq ba_field_frame_end_pad

	rcall ba_advance_field_scanline_fixed
	rjmp ba_field_line

ba_field_frame_end_pad:
	; Final field line must reach the frame-end hsync at the same point as a
	; normal Mode 5 line. 14 LPMs + RJMP = 44 cycles of padding; together with
	; DEC/BREQ, the jump below, and ba_text_frame_end's 17-cycle pre-hsync tail,
	; this gives the required 66 cycles after the field renderer returns.
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	lpm
	rjmp .
	rjmp ba_text_frame_end

ba_normal_full_frame:
	; Normal/title startup is two cycles shorter than gameplay dispatch.
	; Pad it so both paths reach their first hsync at the stock Mode 5 phase.
	rjmp .
	lds r10,render_lines_count

ba_normal_frame_line:
	rcall hsync_pulse

	WAIT r19,261 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_tile_line_30

	WAIT r19,48 - CENTER_ADJUSTMENT

	dec r10
	breq ba_text_frame_end

	; Advance normal vram scanline state exactly like Mode 5.
	lpm
	inc r22
	cpi r22,8
	breq ba_normal_next_text_row

	lpm
	lpm
	lpm
	nop
	rjmp ba_normal_frame_line

ba_normal_next_text_row:
	clr r22

	clr r0
	ldi r19,VRAM_TILES_H
	add YL,r19
	adc YH,r0

	lpm
	nop
	rjmp ba_normal_frame_line

ba_text_frame_end:
	ldi r19,5
	dec r19
	brne .-4
	rjmp .

	rcall hsync_pulse

	lds ZL,sync_flags
	ldi r20,SYNC_FLAG_FIELD
	ori ZL,SYNC_FLAG_VSYNC
	eor ZL,r20
	sts sync_flags,ZL

	ldi ZL,(1<<OCF1A)
	sts _SFR_MEM_ADDR(TIFR1),ZL

	ret

/*
 * Advance P1/P2 source row offsets after one gameplay scanline.
 *
 * This routine advances P1/P2 source row offsets after one gameplay scanline.
 * It also advances the ordinary vram[] row state used by the six center UI
 * columns, so center-panel content can change by tile row.
 *
 * P1/P2 and center advance paths have fixed-cycle host contracts; final
 * beam/sync validation still belongs on the target toolchain and hardware.
 */
ba_advance_field_scanline_fixed:
	; ---- center/status normal-vram row advance ----
	; Keep Y/r22 synchronized while inside the custom field loop. Without this,
	; render_gameplay_field_line repeatedly samples center columns from the first
	; gameplay tile row, making the center UI row-invariant.
	; ---- center/status advance: fixed 9 cycles ----
	inc r22
	cpi r22,8
	breq ba_center_row_wrap

	; no wrap: 3 cycles so far, pad 4 and jump 2 => 9
	lpm
	nop
	rjmp ba_center_row_done

ba_center_row_wrap:
	; wrap: 4 cycles through the taken branch + 5 updates => 9
	clr r22
	clr r0
	ldi r19,VRAM_TILES_H
	add YL,r19
	adc YH,r0
ba_center_row_done:

	; ---- P1, fixed 23 cycles ----
	inc r6				; 1
	ldi r19,8			; 1
	cp r6,r19			; 1
	breq ba_p1_wrap			; 2 taken, 1 not taken

	; no wrap: 4 cycles so far, pad 17, rjmp 2 => 23
	lpm				; 3
	lpm				; 3
	lpm				; 3
	lpm				; 3
	lpm				; 3
	rjmp .				; 2
	rjmp ba_p1_done			; 2

ba_p1_wrap:
	; 4 cycles so far including taken branch
	clr r6				; 1
	lds r19,ba_vm_p1_visible_rows_work ; 2
	tst r19			; 1
	breq ba_p1_guard_advance	; 2 taken, 1 not taken

	dec r19				; 1
	sts ba_vm_p1_visible_rows_work,r19 ; 2
	breq ba_p1_switch_to_guard	; 2 taken, 1 not taken

	; visible-vram advance: 18 cycles before LPM/RJMP => 23
	ldi r20,BA_VRAM_STRIDE		; 1
	clr r0				; 1
	add r2,r20			; 1
	adc r3,r0			; 1
	lpm				; 3
	rjmp ba_p1_done			; 2

ba_p1_switch_to_guard:
	; switch path: 19 cycles before two RJMPs => 23
	lds r2,ba_vm_p1_guard_lo	; 2
	lds r3,ba_vm_p1_guard_hi	; 2
	rjmp .
	rjmp ba_p1_done			; 2

ba_p1_guard_advance:
	; guard advance: 19 cycles before two RJMPs => 23
	ldi r20,BA_FIELD_COLS		; 1
	clr r0				; 1
	add r2,r20			; 1
	adc r3,r0			; 1
	rjmp .				; 2
	nop				; 1
	nop				; 1
	rjmp .
	rjmp ba_p1_done			; 2

ba_p1_done:

	; ---- P2, fixed 23 cycles ----
	inc r7				; 1
	ldi r19,8			; 1
	cp r7,r19			; 1
	breq ba_p2_wrap			; 2 taken, 1 not taken

	; no wrap: 4 cycles so far, pad 17, rjmp 2 => 23
	lpm				; 3
	lpm				; 3
	lpm				; 3
	lpm				; 3
	lpm				; 3
	rjmp .				; 2
	rjmp ba_p2_done			; 2

ba_p2_wrap:
	; 4 cycles so far including taken branch
	clr r7				; 1
	lds r19,ba_vm_p2_visible_rows_work ; 2
	tst r19			; 1
	breq ba_p2_guard_advance	; 2 taken, 1 not taken

	dec r19				; 1
	sts ba_vm_p2_visible_rows_work,r19 ; 2
	breq ba_p2_switch_to_guard	; 2 taken, 1 not taken

	; visible-vram advance: 18 cycles before LPM/RJMP => 23
	ldi r20,BA_VRAM_STRIDE		; 1
	clr r0				; 1
	add r4,r20			; 1
	adc r5,r0			; 1
	lpm				; 3
	rjmp ba_p2_done			; 2

ba_p2_switch_to_guard:
	; switch path: 19 cycles before two RJMPs => 23
	lds r4,ba_vm_p2_guard_lo	; 2
	lds r5,ba_vm_p2_guard_hi	; 2
	rjmp .
	rjmp ba_p2_done			; 2

ba_p2_guard_advance:
	; guard advance: 19 cycles before two RJMPs => 23
	ldi r20,BA_FIELD_COLS		; 1
	clr r0				; 1
	add r4,r20			; 1
	adc r5,r0			; 1
	rjmp .				; 2
	nop				; 1
	nop				; 1
	rjmp .
	rjmp ba_p2_done			; 2

ba_p2_done:
	ret				; 4

#endif

/*
 * Normal 30-tile 8x8 line renderer.
 *
 * r22 = tile row offset, 0..7
 * Y   = current normal vram row pointer
 *
 * Cycles follow Mode 5's TILE_WIDTH=8 line loop, with 30 horizontal tiles.
 */
render_tile_line_30:

	movw XL,YL
	ldi r17,TILE_HEIGHT*TILE_WIDTH

	lds r24,tile_table_lo
	lds r25,tile_table_hi
	mul r22,r23
	add r24,r0
	adc r25,r1

	ld r20,X+
	mul r20,r17
	add r0,r24
	adc r1,r25
	movw ZL,r0

	ldi r18,SCREEN_TILES_H

ba_normal_loop:
	lpm r16,Z+
	out VIDEO_PORT,r16

	ld r20,X+

	lpm r16,Z+
	out VIDEO_PORT,r16

	mul r20,r17

	lpm r16,Z+
	out VIDEO_PORT,r16

	movw r20,r24
	add r20,r0

	lpm r16,Z+
	out VIDEO_PORT,r16

	adc r21,r1
	nop

	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw ZL,r20
	dec r18

	out VIDEO_PORT,r16
	brne ba_normal_loop

	rjmp .
	nop
	clr r16
	out VIDEO_PORT,r16

	ret


/*
 * Tile-stream helper macros.
 *
 * Contract before BA_TILE_NEXT*:
 *   Z        = current tile row pixel pointer
 *   X        = source pointer for the next tile ID
 *   r24:r25  = tile-table base + row offset for the next tile
 *   r17      = TILE_HEIGHT * TILE_WIDTH, normally 64
 *
 * At the end of BA_TILE_NEXT*, Z is updated to the next tile pointer and a
 * 2-cycle spacer is emitted to match the taken branch in the Mode 5 loop.
 */
.macro BA_TILE_NEXT
	lpm r16,Z+
	out VIDEO_PORT,r16

	ld r20,X+

	lpm r16,Z+
	out VIDEO_PORT,r16

	mul r20,r17

	lpm r16,Z+
	out VIDEO_PORT,r16

	movw r20,r24
	add r20,r0

	lpm r16,Z+
	out VIDEO_PORT,r16

	adc r21,r1
	nop

	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw ZL,r20
	nop
	out VIDEO_PORT,r16
	rjmp .
.endm

/*
 * Same as BA_TILE_NEXT, but after the next-tile address has been computed it
 * switches X to the center/static source. The next tile rendered is still the
 * final P1 tile; that tile will prefetch the first center tile.
 */
.macro BA_TILE_NEXT_SWITCH_CENTER
	lpm r16,Z+
	out VIDEO_PORT,r16

	ld r20,X+

	lpm r16,Z+
	out VIDEO_PORT,r16

	mul r20,r17

	lpm r16,Z+
	out VIDEO_PORT,r16

	movw r20,r24
	add r20,r0

	lpm r16,Z+
	out VIDEO_PORT,r16

	adc r21,r1
	movw XL,r8

	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw ZL,r20
	movw r24,r12
	out VIDEO_PORT,r16
	rjmp .
.endm

/*
 * Same as BA_TILE_NEXT, but switches X and the row-base to P2 after computing
 * the next center tile address. The next tile rendered is still the final
 * center tile; that tile will prefetch the first P2 tile.
 */
.macro BA_TILE_NEXT_SWITCH_P2
	lpm r16,Z+
	out VIDEO_PORT,r16

	ld r20,X+

	lpm r16,Z+
	out VIDEO_PORT,r16

	mul r20,r17

	lpm r16,Z+
	out VIDEO_PORT,r16

	movw r20,r24
	add r20,r0

	lpm r16,Z+
	out VIDEO_PORT,r16

	adc r21,r1
	movw XL,r4

	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw r24,r14
	nop
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw ZL,r20
	nop
	out VIDEO_PORT,r16
	rjmp .
.endm

/* Render the final P2 tile while precomputing the cached normal-vram right
 * gutter tile in r11.  MOV+NOP deliberately matches LD's two-cycle cost, so
 * the 6-cycles-per-pixel cadence remains identical to BA_TILE_NEXT. */
.macro BA_TILE_NEXT_RIGHT_GUTTER
	lpm r16,Z+
	out VIDEO_PORT,r16

	mov r20,r11
	nop

	lpm r16,Z+
	out VIDEO_PORT,r16

	mul r20,r17

	lpm r16,Z+
	out VIDEO_PORT,r16

	movw r20,r12
	add r20,r0

	lpm r16,Z+
	out VIDEO_PORT,r16

	adc r21,r1
	nop

	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	movw ZL,r20
	nop
	out VIDEO_PORT,r16
	rjmp .
.endm

/*
 * Final tile in the 30-tile line. No next tile address is needed.
 */
.macro BA_TILE_LAST
	lpm r16,Z+
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	lpm r16,Z+
	rjmp .
	out VIDEO_PORT,r16

	nop
	rjmp .
	nop
	clr r16
	out VIDEO_PORT,r16
.endm

/*
 * Gameplay field line renderer.
 *
 * Beam-safe fixed layout for gameplay field scanlines:
 *   tile       0: normal-vram background gutter
 *   tiles  1..12: P1 field source row, line offset r6
 *   tiles 13..16: normal vram[] center gap, source Y+13, using the fixed
 *                 screen tile-line offset r22 (independent of both fields).
 *   tiles 17..28: P2 field source row, line offset r7
 *   tile      29: normal-vram background gutter
 *
 * C expands visible cells into vram[] and the incoming bottom row into guard[]
 * before this code runs. The active renderer only streams tile IDs.
 */
render_gameplay_field_line:
	ldi r17,TILE_HEIGHT*TILE_WIDTH

	; P1 row base in r24:r25 = tile_table + fine_y[0] * 8.
	lds r24,tile_table_lo
	lds r25,tile_table_hi
	mul r6,r23
	add r24,r0
	adc r25,r1

	; P2 row base in r14:r15 = tile_table + fine_y[1] * 8.
	lds r14,tile_table_lo
	lds r15,tile_table_hi
	mul r7,r23
	add r14,r0
	adc r15,r1

	; Center row base in r12:r13 uses the fixed screen tile-line r22, not
	; either field's fine-scroll phase. This keeps the HUD stationary while P1
	; and P2 scroll independently.
	lds r12,tile_table_lo
	lds r13,tile_table_hi
	mul r22,r23
	add r12,r0
	adc r13,r1

	; Center source pointer in r8:r9 = current normal-vram row + column 13.
	movw r8,YL
	ldi r19,13
	clr r0
	add r8,r19
	adc r9,r0

	; Cache the right gutter tile ID. r11 is otherwise unused by the raster.
	ldd r11,Y+29

	; Prime output tile 0 from the normal-vram background gutter.  Then point X
	; at the first P1 source tile so BA_TILE_NEXT can prefetch it.
	ld r20,Y
	mul r20,r17
	add r0,r12
	adc r1,r13
	movw ZL,r0
	movw XL,r2

	; Beam-safe NTSC layout:
	;   tile       0: background gutter
	;   tiles  1..12: P1 field
	;   tiles 13..16: center vram[] gap
	;   tiles 17..28: P2 field
	;   tile      29: background gutter

	; Left gutter, then P1 field tiles.
	BA_TILE_NEXT	; 0 -> prefetch P1 0
	BA_TILE_NEXT	; 1 -> prefetch P1 1
	BA_TILE_NEXT	; 2 -> prefetch P1 2
	BA_TILE_NEXT	; 3 -> prefetch P1 3
	BA_TILE_NEXT	; 4 -> prefetch P1 4
	BA_TILE_NEXT	; 5 -> prefetch P1 5
	BA_TILE_NEXT	; 6 -> prefetch P1 6
	BA_TILE_NEXT	; 7 -> prefetch P1 7
	BA_TILE_NEXT	; 8 -> prefetch P1 8
	BA_TILE_NEXT	; 9 -> prefetch P1 9
	BA_TILE_NEXT	; 10 -> prefetch P1 10
	BA_TILE_NEXT_SWITCH_CENTER ; 11 -> prefetch P1 11, then X=center x13
	BA_TILE_NEXT	; 12 -> prefetch center x13

	; Four-tile center gap. Tile 15 computes center x16 then switches to P2.
	BA_TILE_NEXT	; 13 -> prefetch center 14
	BA_TILE_NEXT	; 14 -> prefetch center 15
	BA_TILE_NEXT_SWITCH_P2 ; 15 -> prefetch center 16, then X/base=P2
	BA_TILE_NEXT	; 16 -> prefetch P2 0

	; P2 field tiles x=17..28.  Tile 28 prefetches the cached right gutter
	; using the normal-vram row phase rather than P2's fine-scroll phase.
	BA_TILE_NEXT	; 17 -> prefetch P2 1
	BA_TILE_NEXT	; 18 -> prefetch P2 2
	BA_TILE_NEXT	; 19 -> prefetch P2 3
	BA_TILE_NEXT	; 20 -> prefetch P2 4
	BA_TILE_NEXT	; 21 -> prefetch P2 5
	BA_TILE_NEXT	; 22 -> prefetch P2 6
	BA_TILE_NEXT	; 23 -> prefetch P2 7
	BA_TILE_NEXT	; 24 -> prefetch P2 8
	BA_TILE_NEXT	; 25 -> prefetch P2 9
	BA_TILE_NEXT	; 26 -> prefetch P2 10
	BA_TILE_NEXT	; 27 -> prefetch P2 11
	BA_TILE_NEXT_RIGHT_GUTTER ; 28 -> prefetch normal-vram gutter x29
	BA_TILE_LAST	; 29

	; Restore top-level field-rendered flag. r15 is low, so no LDI.
	clr r15
	inc r15
	ret

/* C-callable helpers copied/adapted from Mode 5. */
.section .text.ClearVram
ClearVram:
	ldi r30,lo8(VRAM_SIZE)
	ldi r31,hi8(VRAM_SIZE)

	ldi XL,lo8(vram)
	ldi XH,hi8(vram)

fill_vram_loop:
	st X+,r1
	sbiw r30,1
	brne fill_vram_loop

	clr r1
	ret

.section .text.SetTile
SetTile:
	clr r25
	clr r23

	ldi r18,VRAM_TILES_H

	mul r22,r18
	add r0,r24
	adc r1,r25
	ldi XL,lo8(vram)
	ldi XH,hi8(vram)
	add XL,r0
	adc XH,r1

	st X,r20

	clr r1
	ret

.section .text.SetFont
SetFont:
	clr r25

	ldi r18,VRAM_TILES_H

	mul r22,r18
	add r0,r24
	adc r1,r25

	ldi XL,lo8(vram)
	ldi XH,hi8(vram)
	add XL,r0
	adc XH,r1

	lds r21,font_tile_index
	add r20,r21

	st X,r20

	clr r1
	ret

.section .text.SetFontTilesIndex
SetFontTilesIndex:
	sts font_tile_index,r24
	ret

.section .text.SetTileTable
SetTileTable:
	sts tile_table_lo,r24
	sts tile_table_hi,r25
	ret
