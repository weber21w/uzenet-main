/*
 *  Uzebox Kernel - Mode 14
 *
 *  Experimental Game Boy-ish fixed-palette 2bpp tile mode.
 *
 *  Scrolling sprite-enabled draft:
 *  - optional linear 32x32-ish scrolling tilemap
 *  - coarse horizontal scrolling, fine vertical scrolling
 *  - no overlay scanout
 *  - Mode-3-style RAM tile sprite compositing
 *  - 20xSCREEN_TILES_V visible tile area
 *  - 16-byte 2bpp packed-chunky tiles
 *
 *  Tile row format:
 *      byte 0: pixels 0..3 as bits 7:6, 5:4, 3:2, 1:0
 *      byte 1: pixels 4..7 as bits 7:6, 5:4, 3:2, 1:0
 *
 *  The default 2bpp scanout uses a 1024-byte SRAM expansion LUT, leaving Z
 *  available for tile fetching. The fixed flash palette is a legacy option.
 *  The optional 4bpp RAM-only profile uses a 512-byte SRAM expansion LUT.
 *
 *  Palette entries are raw Uzebox DAC bytes. Override them from the Makefile:
 *
 *      KERNEL_OPTIONS += -DVM14_COLOR0=209
 *      KERNEL_OPTIONS += -DVM14_COLOR1=203
 *      KERNEL_OPTIONS += -DVM14_COLOR2=197
 *      KERNEL_OPTIONS += -DVM14_COLOR3=191
 */

#ifndef VM14_COLOR0
#define VM14_COLOR0 209
#endif
#ifndef VM14_COLOR1
#define VM14_COLOR1 203
#endif
#ifndef VM14_COLOR2
#define VM14_COLOR2 197
#endif
#ifndef VM14_COLOR3
#define VM14_COLOR3 191
#endif

.global TIMER1_OVF_vect
.global vram
.global ram_tiles
.global vm14_lut_flash
#if (RTLIST_ENABLE != 0)
.global ram_tiles_restore
#endif
.global free_tile_index
.global user_ram_tiles_c
.global user_ram_tiles_c_tmp
#if (SPRITES_AUTO_PROCESS != 0)
.global sprites
#endif
.global overlay_vram
.global sprites_tile_banks
.global Screen
.global SetSpritesTileTable
.global SetSpritesTileBank
.global SetTile
.global ClearVram
.global SetFontTilesIndex
.global SetTileTable
.global SetFont
.global GetTile
.global CopyFlashTile
.global CopyRamTile
.global RestoreBackground
#if (FG_AUTO_PROCESS != 0)
.global fg_table_lo
.global fg_table_hi
.global fg_overlap_start
.global fg_overlap_end
.global fg_occlude_start
.global fg_occlude_end
.global SetFgMaskTable
.global SetFgMaskOffsets
.global BlitRomMask
#endif
.global sub_video_mode14

#define VIDEO _SFR_IO_ADDR(DATA_PORT)

#ifndef VM14_ACTIVE_SHIFT_RIGHT
#define VM14_ACTIVE_SHIFT_RIGHT 0
#endif


/* Sprite struct offsets */
#define sprPosX              0
#define sprPosY              1
#define sprTileIndex         2
#define sprFlags             3

.section .bss
#if VM14_SPI_SCANOUT
/* Place this first in .data (SRAM 0x100), avoiding alignment padding after
 * ordinary initialized globals. Costs 128 flash bytes instead of SRAM waste. */
.section .data
.balign 128
.global live_palette
live_palette: .space 128
.section .bss
#endif
#if VM14_RUNTIME_PALETTE
.balign 256
.global vm14_lut_ram
vm14_lut_ram:
	.space VM14_LUT_BYTES
#endif
#if VM14_SCROLL240 != 2
.balign 32
#endif
vram:
	.space VRAM_SIZE

overlay_vram:
	.space 1

ram_tiles:
	.space RAM_TILES_COUNT * VM14_TILE_BYTES

#if (RTLIST_ENABLE != 0)
ram_tiles_restore:
	.space RAM_TILES_COUNT * 3
#endif

free_tile_index:
	.space 1
user_ram_tiles_c:
	.space 1
user_ram_tiles_c_tmp:
	.space 1

#if (SPRITES_AUTO_PROCESS != 0)
sprites:
	.space SPRITE_STRUCT_SIZE * MAX_SPRITES
#endif

sprites_tile_banks:
	.space 8

tile_table_lo:
	.space 1
tile_table_hi:
	.space 1
font_tile_index:
	.space 1

#if (FG_AUTO_PROCESS != 0)
fg_table_lo:
	.space 1
fg_table_hi:
	.space 1
fg_overlap_start:
	.space 1
fg_overlap_end:
	.space 1
fg_occlude_start:
	.space 1
fg_occlude_end:
	.space 1
#endif

Screen:
screen_overlayHeight:		.space 1
screen_overlayTileTable:	.space 2
#if (SCROLLING != 0)
screen_scrollX:			.space 1
screen_scrollY:			.space 1
screen_scrollHeight:		.space 1
#endif


#if !VM14_SCROLL240 && !VM14_SPI_SCANOUT
/* SPI diagnostics use a fixed monochrome decoder instead of these tables. */
.section .progmem.data.vm14_lut_flash, "a", @progbits
.balign 256
vm14_lut_flash:

/* Page 0: bits 7:6 */
.set __vm14_i, 0
.rept 256
	.if (((__vm14_i >> 6) & 3) == 0)
		.byte VM14_COLOR0
	.elseif (((__vm14_i >> 6) & 3) == 1)
		.byte VM14_COLOR1
	.elseif (((__vm14_i >> 6) & 3) == 2)
		.byte VM14_COLOR2
	.else
		.byte VM14_COLOR3
	.endif
	.set __vm14_i, __vm14_i + 1
.endr

/* Page 1: bits 5:4 */
.set __vm14_i, 0
.rept 256
	.if (((__vm14_i >> 4) & 3) == 0)
		.byte VM14_COLOR0
	.elseif (((__vm14_i >> 4) & 3) == 1)
		.byte VM14_COLOR1
	.elseif (((__vm14_i >> 4) & 3) == 2)
		.byte VM14_COLOR2
	.else
		.byte VM14_COLOR3
	.endif
	.set __vm14_i, __vm14_i + 1
.endr

/* Page 2: bits 3:2 */
.set __vm14_i, 0
.rept 256
	.if (((__vm14_i >> 2) & 3) == 0)
		.byte VM14_COLOR0
	.elseif (((__vm14_i >> 2) & 3) == 1)
		.byte VM14_COLOR1
	.elseif (((__vm14_i >> 2) & 3) == 2)
		.byte VM14_COLOR2
	.else
		.byte VM14_COLOR3
	.endif
	.set __vm14_i, __vm14_i + 1
.endr

/* Page 3: bits 1:0 */
.set __vm14_i, 0
.rept 256
	.if ((__vm14_i & 3) == 0)
		.byte VM14_COLOR0
	.elseif ((__vm14_i & 3) == 1)
		.byte VM14_COLOR1
	.elseif ((__vm14_i & 3) == 2)
		.byte VM14_COLOR2
	.else
		.byte VM14_COLOR3
	.endif
	.set __vm14_i, __vm14_i + 1
.endr

#endif /* !VM14_SCROLL240: legacy palette */

#if (FG_AUTO_PROCESS != 0)
.section .progmem.data.vm14_fg_expand_2bpp, "a", @progbits
.global vm14_fg_expand_2bpp
vm14_fg_expand_2bpp:
	.byte 0x00,0x03,0x0c,0x0f,0x30,0x33,0x3c,0x3f
	.byte 0xc0,0xc3,0xcc,0xcf,0xf0,0xf3,0xfc,0xff
#endif

.section .text

/* ------------------------------------------------------------------------- */
/* Small scanout macros                                                       */
/* ------------------------------------------------------------------------- */

.macro VM14_OUT_LUT page, src
#if VM14_SPI_SCANOUT
#if VM14_COLOR0 != 0 || VM14_COLOR1 != 255 || VM14_COLOR2 != 255 || VM14_COLOR3 != 255
#error SPI diagnostics require the fixed black/white palette
#endif
    /* Same six cycles as MOV/LDI/LPM/OUT, with no flash lookup table. */
    mov r16,\src
    andi r16,(0xc0 >> (\page / 0x100 * 2))
    neg r16
    sbc r16,r16
    nop
    out VIDEO,r16
#elif VM14_RUNTIME_PALETTE
	mov   XL,      \src
	ldi   XH,      hi8(vm14_lut_ram + \page)
	ld    r16,     X
	nop                       ; match flash lookup: six cycles including OUT
	out   VIDEO,   r16
#else
	mov   ZL,      \src
	ldi   ZH,      hi8(vm14_lut_flash + \page)
	lpm   r16,     Z
	out   VIDEO,   r16
#endif
.endm

/* Output black exactly one 9-cycle pixel slot after the previous pixel OUT.
 * This prevents the final visible pixel from stretching into the right border. */
.macro VM14_CLOSE_SCANLINE_BLACK
	clr   r16
	rjmp  .
	rjmp  .
	rjmp  .
	nop
	out   VIDEO,   r16
.endm

/* ------------------------------------------------------------------------- */
/* Mode 14 frame driver                                                       */
/* ------------------------------------------------------------------------- */

sub_video_mode14:
#if VM14_SCROLL240
    jmp s240_render
#else
#if VM14_SPI_SCANOUT
    lds r16,live_enabled
    tst r16
    brne 1f
    lds r16,live_error
    tst r16
    brne 2f
    jmp live_blank
2:
    jmp live_fallback
1:
    jmp live_render
.global live_fallback
live_fallback:
#endif
	; Wait cycles to align with next hsync.
	/* Keep the first HSYNC position independent of the sprite tile budget. */
	WAIT  r16,     1062 - ((RAM_TILES_COUNT - 32) * 14) - (12 * VM14_SPI_SCANOUT)

#if ((RTLIST_ENABLE != 0) && (SPRITES_VSYNC_PROCESS != 0))
	; Refresh RAM tile indexes in VRAM. This mirrors Mode 3's VSync sprite
	; model: game code sees restored ROM/user tiles, scanout temporarily maps
	; the dirty cells back to generated RAM tiles.

	lds   r16,     user_ram_tiles_c

	ldi   ZL,      lo8(ram_tiles_restore)
	ldi   ZH,      hi8(ram_tiles_restore)
	ldi   r18,     3
	mul   r16,     r18
	add   ZL,      r0
	adc   ZH,      r1

	lds   r18,     free_tile_index
	ldi   r19,     RAM_TILES_COUNT
	sub   r19,     r18
	add   r19,     r16

	cp    r18,     r16
	breq  no_ramtiles
	nop
	nop
upd_loop:
	ld    XL,      Z+
	ld    XH,      Z+

	ld    r17,     X
	st    Z+,      r17
	st    X,       r16

	inc   r16
	cp    r16,     r18
	brlo  upd_loop

no_ramtiles:
1:
	ldi   r17,     3
	dec   r17
	brne  .-4
	rjmp  .
	dec   r19
	brne  1b
#else
	WAIT  r17,     18 + (RAM_TILES_COUNT * 14) - 2
#endif

#if (SCROLLING != 0)
	; Start from scrollY / scrollX. X is coarse-only: bits 0..2 are ignored.
	lds   r16,     screen_scrollY
	mov   r22,     r16
	andi  r22,     0x07         ; fine Y line inside current tile row
	lsr   r16
	lsr   r16
	lsr   r16                  ; coarse Y tile row

	ldi   r18,     VRAM_TILES_H
	mul   r16,     r18
	ldi   r16,     lo8(vram)    ; r7:r6 = current row base
	ldi   r17,     hi8(vram)
	add   r16,     r0
	adc   r17,     r1
	movw  r6,      r16
	clr   r1

	lds   r9,      screen_scrollX
	lsr   r9
	lsr   r9
	lsr   r9                   ; coarse X tile column
	movw  YL,      r6
	add   YL,      r9
	adc   YH,      r1
#else
	ldi   YL,      lo8(vram)
	ldi   YH,      hi8(vram)
	clr   r22              ; logical line inside current tile row
#endif
#if (SCAN_LINE_DOUBLE != 0)
	clr   r25              ; duplicate phase: 0 first line, 1 duplicate line
#endif

	lds   r8,      render_lines_count

	; Clear any pending timer int. This mode does not use Timer1 overflow to
	; terminate active scanout, but clearing these keeps behavior close to other
	; Uzebox modes.
	ldi   r16,     (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
	sts   _SFR_MEM_ADDR(TIFR1), r16

next_tile_line:

	; Row offset within a 2bpp tile: y * 2 bytes.
	mov   r0,      r22
	lsl   r0
#if VM14_BPP == 4
	lsl   r0
#endif
	clr   r1

	; ROM row base = tile_table - RAM_TILES_COUNT * 16 + row_offset.
	lds   r16,     tile_table_lo
	lds   r17,     tile_table_hi
	subi  r16,     lo8(RAM_TILES_COUNT * VM14_TILE_BYTES)
	sbci  r17,     hi8(RAM_TILES_COUNT * VM14_TILE_BYTES)
	add   r16,     r0
	adc   r17,     r1
	movw  r2,      r16

	; RAM row base = ram_tiles + row_offset.
	ldi   r16,     lo8(ram_tiles)
	ldi   r17,     hi8(ram_tiles)
	add   r16,     r0
	adc   r17,     r1
	movw  r4,      r16

	push  YL
	push  YH

	call  hsync_pulse
	WAIT  r19,     VM14_LEFT_WAIT - AUDIO_OUT_HSYNC_CYCLES - 1 + VM14_ACTIVE_SHIFT_RIGHT

	call  render_tile_line_2bpp

#if VM14_BPP == 4
	WAIT  r19,     51-7-9 + 2 - VM14_ACTIVE_SHIFT_RIGHT
#else
	WAIT  r19,     51-7-9 - VM14_ACTIVE_SHIFT_RIGHT
#if VM14_SPI_SCANOUT && !VM14_PIPELINED_SCANOUT
    /* Flash-only diagnostics use the compact 2bpp path. Match the SPI
     * field's scanline duration; its tile fetches have a different budget. */
    WAIT r19,40
#endif
#endif

	pop   YH
	pop   YL

	dec   r8
	breq  text_frame_end

#if (SCAN_LINE_DOUBLE != 0)
	ldi   r16,     1
	eor   r25,     r16
	brne  next_tile_line      ; second physical line uses same logical row
#endif

	inc   r22
	cpi   r22,     TILE_HEIGHT
	breq  next_tile_row

	WAIT  r19,     23
	rjmp  next_tile_line

next_tile_row:
	clr   r22
#if (SCROLLING != 0)
	; Advance the row base and wrap at Screen.scrollHeight.
	ldi   r16,     VRAM_TILES_H
	add   r6,      r16
	clr   r16
	adc   r7,      r16

	lds   r16,     screen_scrollHeight
	ldi   r18,     VRAM_TILES_H
	mul   r16,     r18
	ldi   ZL,      lo8(vram)
	ldi   ZH,      hi8(vram)
	add   ZL,      r0
	adc   ZH,      r1
	clr   r1
	cp    r6,      ZL
	cpc   r7,      ZH
	brlo  1f
	ldi   r16,     lo8(vram)
	ldi   r17,     hi8(vram)
	movw  r6,      r16
1:
	movw  YL,      r6
	add   YL,      r9
	adc   YH,      r1
#else
	adiw  YL,      VRAM_TILES_H
#if VM14_SPI_SCANOUT && !VM14_PIPELINED_SCANOUT
    WAIT r19,19
#endif
#if VM14_BPP == 4
	/* Match the non-row-change path (including its untaken branch). */
	WAIT r19, 19
#endif
#endif
	rjmp  next_tile_line

#endif /* !VM14_SCROLL240: legacy frame body */

text_frame_end:

#if VM14_SCROLL240 == 2
    WAIT r18,8
#else
	WAIT r18, 42
#endif

	; Restore Timer1 to the value it should normally have at this point.
	ldi   r16,     hi8(100 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1H), r16
	ldi   r16,     lo8(100 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1L), r16

	call  hsync_pulse

#if ((RTLIST_ENABLE != 0) && (SPRITES_VSYNC_PROCESS != 0))
	clr   r1
	call  RestoreBackground
#endif

#if VM14_SCROLL240 == 2
.global s240_frame_ready
s240_frame_ready:
#endif
	; Set VSync flag & flip field.
	lds   ZL,      sync_flags
	ldi   r20,     SYNC_FLAG_FIELD
	ori   ZL,      SYNC_FLAG_VSYNC
	eor   ZL,      r20
	sts   sync_flags, ZL

	; Restore Timer1 CTC operation.
	ldi   r16,     (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
	sts   _SFR_MEM_ADDR(TIFR1), r16

	ldi   r16,     (1 << WGM12) + (1 << CS10)
	sts   _SFR_MEM_ADDR(TCCR1B), r16

	ldi   r16,     (1 << OCIE1A)
	sts   _SFR_MEM_ADDR(TIMSK1), r16

	ret

#if VM14_SPI_SCANOUT
#include "videoMode14_spi.s"
#endif
#if VM14_SCROLL240 == 2
#include "videoMode14_scroll240_sprites.s"
#elif VM14_SCROLL240
#include "videoMode14_scroll240.s"
#endif
/* ------------------------------------------------------------------------- */
/* Render one 160-pixel 2bpp scanline                                         */
/*                                                                           */
/* Inputs:                                                                    */
/*   Y       = VRAM row pointer                                                */
/*   r3:r2   = ROM tile row base, biased so VRAM ROM index works directly      */
/*   r5:r4   = RAM tile row base                                               */
/*   r7:r6   = VRAM row base when SCROLLING != 0                               */
/* Clobbers: r0,r1,r10-r21,X,Z                                                 */
/* ------------------------------------------------------------------------- */

#if !VM14_SCROLL240
#if VM14_BPP == 4
#include "videoMode14_4bpp.s"
#else
#if (VM14_PIPELINED_SCANOUT != 0)

/*
 * Fetch one tile row immediately into r18:r19 and set XL for pixel 0.
 * This is used before the first visible tile; timing before the first pixel is
 * still part of the left border setup, so it does not need 3-cycle slotting.
 */
.macro VM14_FETCH_TILE_IMMEDIATE
	ld    r21,     Y+          ; tile index: RAM 0..RAM_TILES_COUNT-1, ROM above
	mul   r21,     r17         ; tile index * 16

	cpi   r21,     RAM_TILES_COUNT
	brlo  .Lvm14_fetch_now_ram_\@

	movw  ZL,      r2          ; ROM row base
	add   ZL,      r0
	adc   ZH,      r1
	lpm   r18,     Z+
	lpm   r19,     Z
	rjmp  .Lvm14_fetch_now_done_\@

.Lvm14_fetch_now_ram_\@:
	movw  ZL,      r4          ; RAM row base
	add   ZL,      r0
	adc   ZH,      r1
	ld    r18,     Z+
	ld    r19,     Z

	; Balance RAM first-tile fetch against ROM first-tile fetch.
	; Without this, any scanline whose first tile is RAM starts 3 cycles early.
	rjmp  .
	nop

.Lvm14_fetch_now_done_\@:
	clr   r1
	movw  r14,     r18
.endm

/*
 * Draw current tile latched in r14:r15 at an even 9-cycle output cadence while
 * fetching the next tile row into r18:r19. r14:r15 is left loaded with the next
 * tile's packed source bytes, so the following tile can begin immediately.
 *
 * Pixel-to-pixel spacing:
 *   current OUT + 3 cycles useful work + next 6-cycle LUT OUT = 9 cycles.
 */
.macro VM14_DRAW_TILE_FETCH_NEXT
	; Pixel 0, then begin next tile fetch.
	VM14_OUT_LUT 0x000, r14
	ld    r21,     Y+
	nop

	; Pixel 1.
	VM14_OUT_LUT 0x100, r14
	mul   r21,     r17
	nop

	; Pixel 2. Branch decision is slot-balanced:
	; ROM path: cpi(1) + brsh-taken(2)
	; RAM path: cpi(1) + brsh-not-taken(1) + nop(1)
	VM14_OUT_LUT 0x200, r14
	cpi   r21,     RAM_TILES_COUNT
	brsh  .Lvm14_pipe_rom_\@
	nop

	; Pixel 3, then RAM next-tile address calculation.
	VM14_OUT_LUT 0x300, r14
	movw  ZL,      r4
	add   ZL,      r0
	adc   ZH,      r1

	; Pixel 4, then RAM next-tile first byte.
	VM14_OUT_LUT 0x000, r15
	ld    r18,     Z+
	nop

	; Pixel 5, then RAM next-tile second byte.
	VM14_OUT_LUT 0x100, r15
	ld    r19,     Z
	nop

	; Pixel 6, then restore r1.
	VM14_OUT_LUT 0x200, r15
	clr   r1
	nop
	nop

	; Pixel 7, then latch the next tile and merge without disturbing cadence.
	VM14_OUT_LUT 0x300, r15
	movw  r14,     r18
	rjmp  .Lvm14_pipe_cont_\@

.Lvm14_pipe_rom_\@:
	; Pixel 3, then ROM next-tile address calculation.
	VM14_OUT_LUT 0x300, r14
	movw  ZL,      r2
	add   ZL,      r0
	adc   ZH,      r1

	; Pixel 4, then ROM next-tile first byte.
	VM14_OUT_LUT 0x000, r15
	lpm   r18,     Z+

	; Pixel 5, then ROM next-tile second byte.
	VM14_OUT_LUT 0x100, r15
	lpm   r19,     Z

	; Pixel 6, then restore r1.
	VM14_OUT_LUT 0x200, r15
	clr   r1
	nop
	nop

	; Pixel 7, then latch the next tile.
	VM14_OUT_LUT 0x300, r15
	movw  r14,     r18
	nop
	nop

.Lvm14_pipe_cont_\@:
	; Next tile's pixel 0 starts here.
.endm

/* Draw the final visible tile; no next-tile fetch is needed. */
.macro VM14_DRAW_TILE_LAST
	VM14_OUT_LUT 0x000, r14
	nop
	nop
	nop

	VM14_OUT_LUT 0x100, r14
	nop
	nop
	nop

	VM14_OUT_LUT 0x200, r14
	nop
	nop
	nop

	VM14_OUT_LUT 0x300, r14
	nop
	nop
	nop

	VM14_OUT_LUT 0x000, r15
	nop
	nop
	nop

	VM14_OUT_LUT 0x100, r15
	nop
	nop
	nop

	VM14_OUT_LUT 0x200, r15
	nop
	nop
	nop

	VM14_OUT_LUT 0x300, r15
	VM14_CLOSE_SCANLINE_BLACK
.endm

render_tile_line_2bpp:
#if (SCROLLING != 0)
	/*
	 * The pipelined path intentionally has no per-tile horizontal wrap check,
	 * since that check cannot be fitted into the 3-cycle spare pixel slots.
	 * When the visible 20-tile span crosses the row end, use the older wrapped
	 * renderer for correctness. At normal scrollX=0 and all non-wrapping coarse
	 * positions, the pipelined renderer gives even pixel spacing.
	 */
	ldi   r16,     (VRAM_TILES_H - SCREEN_TILES_H + 1)
	cp    r9,      r16
	brlo  1f
	jmp   render_tile_line_2bpp_old
1:
#endif

	ldi   r17,     VM14_TILE_BYTES

	; Prime tile 0.
	VM14_FETCH_TILE_IMMEDIATE

	; Draw tiles 0..SCREEN_TILES_H-2 while prefetching the next tile.
.rept (SCREEN_TILES_H - 1)
	VM14_DRAW_TILE_FETCH_NEXT
.endr

	; Draw final tile.
	VM14_DRAW_TILE_LAST

	clr   r1
	ret

render_tile_line_2bpp_old:
#endif /* VM14_PIPELINED_SCANOUT */

/*
 * Older compact renderer. This keeps horizontal wrapping support and is also
 * used when VM14_PIPELINED_SCANOUT is disabled.
 */
#if (VM14_PIPELINED_SCANOUT == 0)
render_tile_line_2bpp:
#endif
	ldi   r20,     SCREEN_TILES_H
	ldi   r17,     VM14_TILE_BYTES
#if (SCROLLING != 0)
	; r7:r6 is the current row base. Wrap horizontal fetches at row end.
	movw  r10,     r6
	movw  r12,     r6
	ldi   r16,     VRAM_TILES_H
	add   r12,     r16
	clr   r16
	adc   r13,     r16
#endif

vm14_tile_loop:
	ld    r21,     Y+          ; tile index: RAM 0..RAM_TILES_COUNT-1, ROM above
#if (SCROLLING != 0)
	cp    YL,      r12
	cpc   YH,      r13
	brne  1f
	movw  YL,      r10
1:
#endif
	mul   r21,     r17         ; tile index * 16

	cpi   r21,     RAM_TILES_COUNT
	brlo  vm14_load_ram

	movw  ZL,      r2          ; ROM row base
	add   ZL,      r0
	adc   ZH,      r1
	lpm   r18,     Z+
	lpm   r19,     Z
	rjmp  vm14_draw_tile

vm14_load_ram:
	movw  ZL,      r4
	add   ZL,      r0
	adc   ZH,      r1
	ld    r18,     Z+
	ld    r19,     Z

	; Match ROM path timing.
	rjmp  .
	nop

vm14_draw_tile:
	clr   r1
	movw  r14,     r18

	; First packed byte: pixels 0..3.
	VM14_OUT_LUT 0x000, r14
	VM14_OUT_LUT 0x100, r14
	VM14_OUT_LUT 0x200, r14
	VM14_OUT_LUT 0x300, r14

	; Second packed byte: pixels 4..7.
	VM14_OUT_LUT 0x000, r15
	VM14_OUT_LUT 0x100, r15
	VM14_OUT_LUT 0x200, r15
	VM14_OUT_LUT 0x300, r15

	dec   r20
	breq  1f
	rjmp  vm14_tile_loop
1:

	VM14_CLOSE_SCANLINE_BLACK

	clr   r1
	ret

/* This mode does not use Timer1 overflow as a scanline escape. */
#endif /* VM14_BPP */
#endif /* !VM14_SCROLL240: legacy scanline renderer */
TIMER1_OVF_vect:
#if VM14_SCROLL240 == 2
    jmp s240_overflow
#else
	reti
#endif

/* ------------------------------------------------------------------------- */
/* Utility functions                                                          */
/* ------------------------------------------------------------------------- */

/* C-callable: r24=Source ROM tile index, r22=Dest RAM tile index. */
.section .text.CopyFlashTile
CopyFlashTile:
	ldi   r18,     VM14_TILE_BYTES

	lds   ZL,      tile_table_lo
	lds   ZH,      tile_table_hi
	mul   r24,     r18
	add   ZL,      r0
	adc   ZH,      r1

	ldi   XL,      lo8(ram_tiles)
	ldi   XH,      hi8(ram_tiles)
	mul   r22,     r18
	add   XL,      r0
	adc   XH,      r1

.rept VM14_TILE_BYTES
	lpm   r1,      Z+
	st    X+,      r1
.endr
	clr   r1
	ret

/* C-callable: r24=Source RAM tile index, r22=Dest RAM tile index. */
.section .text.CopyRamTile
CopyRamTile:
	ldi   r18,     VM14_TILE_BYTES

	ldi   ZL,      lo8(ram_tiles)
	ldi   ZH,      hi8(ram_tiles)
	mul   r24,     r18
	add   ZL,      r0
	adc   ZH,      r1

	ldi   XL,      lo8(ram_tiles)
	ldi   XH,      hi8(ram_tiles)
	mul   r22,     r18
	add   XL,      r0
	adc   XH,      r1

.rept VM14_TILE_BYTES
	ld    r1,      Z+
	st    X+,      r1
.endr
	clr   r1
	ret


#if (FG_AUTO_PROCESS != 0)
/* C-callable: r24=Source ROM tile index, r22=Dest RAM tile index,
 *             r20=Source FG mask tile index.
 *
 * Restores foreground-priority pixels from the original 2bpp ROM tile into
 * the generated RAM tile using an 8-byte 1bpp mask. This is tile-aligned and
 * operates on the two packed bytes in each row:
 *
 *     dst = (dst & ~expandedMask) | (src & expandedMask)
 */
.section .text.BlitRomMask
BlitRomMask:
	mov   r23,     r20             ; keep mask tile index

	; r24:r25 = source ROM tile pointer
	ldi   r18,     VM14_TILE_BYTES
	lds   ZL,      tile_table_lo
	lds   ZH,      tile_table_hi
	mul   r24,     r18
	add   ZL,      r0
	adc   ZH,      r1
	movw  r24,     ZL

	; X = destination RAM tile pointer
	ldi   XL,      lo8(ram_tiles)
	ldi   XH,      hi8(ram_tiles)
	mul   r22,     r18
	add   XL,      r0
	adc   XH,      r1

	; r20:r21 = mask pointer
	lds   ZL,      fg_table_lo
	lds   ZH,      fg_table_hi
	ldi   r18,     VM14_SPRITE_MASK_BYTES
	mul   r23,     r18
	add   ZL,      r0
	adc   ZH,      r1
	movw  r20,     ZL
	clr   r1

.rept TILE_HEIGHT
	; Load next 2bpp source row bytes into r19:r22.
	movw  ZL,      r24
	lpm   r19,     Z+
	lpm   r22,     Z+
	movw  r24,     ZL

	; Load next 1bpp foreground mask row into r18.
	movw  ZL,      r20
	lpm   r18,     Z+
	movw  r20,     ZL

	; High nibble -> destination byte 0 / source byte r19.
	mov   r23,     r18
	swap  r23
	andi  r23,     0x0f
	ldi   ZL,      lo8(pm(vm14_fg_expand_2bpp))
	ldi   ZH,      hi8(pm(vm14_fg_expand_2bpp))
	add   ZL,      r23
	adc   ZH,      r1
	lpm   r23,     Z
	ld    r0,      X
	mov   ZL,      r23
	com   ZL
	and   r0,      ZL
	and   r19,     r23
	or    r0,      r19
	st    X+,      r0

	; Low nibble -> destination byte 1 / source byte r22.
	mov   r23,     r18
	andi  r23,     0x0f
	ldi   ZL,      lo8(pm(vm14_fg_expand_2bpp))
	ldi   ZH,      hi8(pm(vm14_fg_expand_2bpp))
	add   ZL,      r23
	adc   ZH,      r1
	lpm   r23,     Z
	ld    r0,      X
	mov   ZL,      r23
	com   ZL
	and   r0,      ZL
	and   r22,     r23
	or    r0,      r22
	st    X+,      r0
.endr
	clr   r1
	ret

/* C-callable: r25:r24=pointer to foreground mask data. */
.section .text.SetFgMaskTable
SetFgMaskTable:
	sts   fg_table_lo, r24
	sts   fg_table_hi, r25
	ret

/* C-callable:
 * r24=overlap start, r22=overlap end, r20=occlude start, r18=occlude end.
 * Values are normal ROM tile indices, not RAM_TILES_COUNT-biased VRAM values.
 */
.section .text.SetFgMaskOffsets
SetFgMaskOffsets:
	sts   fg_overlap_start, r24
	sts   fg_overlap_end,   r22
	sts   fg_occlude_start, r20
	sts   fg_occlude_end,   r18
	ret
#endif

/* C-callable: restore VRAM cells touched by sprite RAM tiles. */
.section .text.RestoreBackground
RestoreBackground:
#if (RTLIST_ENABLE != 0)
	lds   ZL,      user_ram_tiles_c
	mov   r24,     ZL
	add   ZL,      ZL
	add   ZL,      r24
	clr   ZH
	subi  ZL,      lo8(-(ram_tiles_restore))
	sbci  ZH,      hi8(-(ram_tiles_restore))

	lds   r0,      free_tile_index
	sub   r24,     r0
	brcc  rbg_exit

rbg_loop:
	ld    XL,      Z+
	ld    XH,      Z+
	ld    r0,      Z+
	st    X,       r0
	inc   r24
	brne  rbg_loop

rbg_exit:
#endif

#if (SPRITES_AUTO_PROCESS == 0)
	lds   r0,      user_ram_tiles_c_tmp
	sts   user_ram_tiles_c, r0
	sts   free_tile_index, r0
#endif
	clr   r1
	ret

/* Obsolete alias: C-callable, r25:r24=pointer to sprite tile data. */
.section .text.SetSpritesTileTable
SetSpritesTileTable:
	sts   sprites_tile_banks, r24
	sts   sprites_tile_banks+1, r25
	ret

/* C-callable: r24=bank No (0-3), r23:r22=pointer to sprite tile data. */
.section .text.SetSpritesTileBank
SetSpritesTileBank:
	andi  r24,     3
	lsl   r24
	ldi   ZL,      lo8(sprites_tile_banks)
	ldi   ZH,      hi8(sprites_tile_banks)
	clr   r1
	add   ZL,      r24
	adc   ZH,      r1
	st    Z,       r22
	std   Z+1,     r23
	ret

/* C-callable: fill VRAM with ROM tile 0. */
.section .text.ClearVram
ClearVram:
	ldi   r30,     lo8(VRAM_SIZE)
	ldi   r31,     hi8(VRAM_SIZE)
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
#if VM14_BPP == 4
	ldi   r22,     0          ; 4bpp scanout uses RAM tile IDs exclusively
#else
	ldi   r22,     RAM_TILES_COUNT
#endif
fill_vram_loop:
	st    X+,      r22
	sbiw  r30,     1
	brne  fill_vram_loop
	clr   r1
	ret

/* C-callable: r24=X, r22=Y, r20=font tile No. */
.section .text.SetFont
SetFont:
	lds   r21,     font_tile_index
	add   r20,     r21
	rjmp  SetTile

/* C-callable: r24=X, r22=Y, r20=Tile No. */
.section .text.SetTile
SetTile:
	clr   r25
	clr   r23
	ldi   r18,     VRAM_TILES_H
	mul   r22,     r18
	add   r0,      r24
	adc   r1,      r25
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	add   XL,      r0
	adc   XH,      r1
	subi  r20,     lo8(-(RAM_TILES_COUNT))
	st    X,       r20
	clr   r1
	ret

/* C-callable: r24=First font tile index. */
.section .text.SetFontTilesIndex
SetFontTilesIndex:
	sts   font_tile_index, r24
	ret

/* C-callable: r25:r24=pointer to tile data. */
.section .text.SetTileTable
SetTileTable:
	sts   tile_table_lo, r24
	sts   tile_table_hi, r25
	ret

/* C-callable: r24=X, r22=Y. Returns tile No in r24. */
.section .text.GetTile
GetTile:
	clr   r25
	clr   r23
	ldi   r18,     VRAM_TILES_H
	mul   r22,     r18
	add   r0,      r24
	adc   r1,      r25
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	add   XL,      r0
	adc   XH,      r1
	ld    r24,     X
	subi  r24,     RAM_TILES_COUNT
	clr   r25
	clr   r1
	ret
