.global sprites, sprites_tile_banks, ram_tiles, tile_table_hi, ram_tiles_restore
/*
 *  Uzebox Kernel - Mode 13
 *  Copyright (C) 2015  Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

;***************************************************
; Video Mode 13: 28x28 (224x224 pixels) using 8x8 tiles
; with overlay & sprites X flipping.
;
; If the SCROLLING build parameter=0, the scrolling
; code is removed and the screen resolution
; increases up to 30*28 tiles.
;
; For compile time switch and information relating
; to this video mode see:
; http://uzebox.org/wiki/index.php?title=Video_Mode_13
;
;***************************************************

.global TIMER1_OVF_vect
.global vram
.global ram_tiles
.global ram_tiles_restore
.global sprites
.global overlay_vram
.global sprites_tile_banks
.global Screen
.global SetSpritesTileTable
.global CopyTileToRam
.global SetSpritesTileBank
.global SetTile
.global ClearVram
.global SetFontTilesIndex
.global SetTileTable
.global SetTile
.global BlitSprite
.global SetFont
.global GetTile
.global palette
.global SetPaletteColorAsm

;Screen Sections Struct offsets
#define scrollX              0
#define scrollY              1
#define sectionHeight        2
#define vramBaseAdressLo     3
#define vramBaseAdressHi     4
#define tileTableAdressLo    5
#define tileTableAdressHi    6
#define wrapLine             7
#define flags                8
#define scrollXcoarse        9
#define scrollXfine         10
#define vramRenderAdressLo  11
#define vramRenderAdressHi  12
#define vramWrapAdressLo    13
#define vramWrapAdressHi    14

;Sprites Struct offsets
#define sprPosX              0
#define sprPosY              1
#define sprTileIndex         2
#define sprFlags             3

#define VIDEO _SFR_IO_ADDR(DATA_PORT)



; Dig Dug owns this kernel and its linker script. Reserve aligned video RAM
; without a flash image; clear it before the normal C data initialization.
.section .init3,"ax",@progbits
.global __do_clear_video_ram
__do_clear_video_ram:
	ldi r26,lo8(__uze_ram_start)
	ldi r27,hi8(__uze_ram_start)
	ldi r24,lo8(__uze_ram_end)
	ldi r25,hi8(__uze_ram_end)
.L_clear_video_ram:
	st X+,r1
	cp r26,r24
	cpc r27,r25
	brne .L_clear_video_ram
; Fall through to the remaining CRT startup sections. r1 was cleared in .init2.

.section .uze_data_origin,"aw",@nobits

	.align 8


#ifdef DD_GAME_PACKED_RAM
palette: .space 256
vram: .space VRAM_SIZE
overlay_vram:
vram_guard: .space 1
    .balign 256
    .section .uze_tiles,"aw",@nobits
    .balign 32
ram_tiles: .space RAM_TILES_COUNT * 32
#else
	; Ramtiles must be located at 0x100 and RAM_TILES_COUNT must be a multiple of 8
	; vram must be aligne to 256 bytes
	; palette must be aligned to 256 bytes
	;
	; LDFLAGS += -Wl,--section-start,.noinit=0x800100 -Wl,--section-start,.data=0x80xxxx
	;
	#if RAM_TILES_COUNT & 0x07
		#error RAM_TILES_COUNT must be a multiple of 8
	#endif

	ram_tiles:             .space RAM_TILES_COUNT * (TILE_HEIGHT * TILE_WIDTH / 2) ; 1024
	palette:               .space 256       ; + 256
	vram:                  .space VRAM_SIZE
	overlay_vram:
#if OVERLAY_LINES > 0
	                        .space VRAM_TILES_H * OVERLAY_LINES
#endif
#if SCROLLING == 0
	; The scanline loop prefetches one tile past the visible row.  Scrolling
	; VRAM naturally has padding, but tightly packed non-scrolling VRAM does
	; not, so retain one harmless guard byte after all VRAM storage.
	vram_guard:            .space 1
#endif


#endif

.section .bss

#ifndef DD_GAME_LEAN_KERNEL
    .align 1
#endif

	sprites:               .space SPRITE_STRUCT_SIZE * MAX_SPRITES
	ram_tiles_restore:     .space SPRITE_RAM_TILES_COUNT * 3 ; vram addr | Tile

	sprites_tile_banks:
#ifndef DD_GAME_STATIC_BANKS
    .space 4
#endif
#ifndef DD_GAME_LEAN_KERNEL
    .space 4
#endif
	tile_table_lo:         .space 1
	tile_table_hi:         .space 1
	#ifndef DD_GAME_LEAN_KERNEL
font_tile_index:       .space 1

	; ScreenType struct members

	Screen:
	overlay_height:        .space 1
	overlay_tile_bank:     .space 1
#endif
#if SCROLLING == 1
	screen_scrollX:        .space 1
	screen_scrollY:        .space 1
	screen_scrollHeight:   .space 1
	screen_tile_bank:      .space 1
#endif



.section .text


#if SCROLLING == 1

;***************************************************
; Mode 13 with scrolling
;***************************************************

sub_video_mode13:

	; wait cycles to align with next hsync
	WAIT  r16,     61 - 47

	; Refresh ramtiles indexes in VRAM
	; This has to be done because the main
	; program may have altered the VRAM
	; after vsync and the rendering interrupt.

	ldi   ZL,      lo8(ram_tiles_restore)
	ldi   ZH,      hi8(ram_tiles_restore)

	ldi   YL,      lo8(vram)
	ldi   YH,      hi8(vram)

	lds   r18,     free_tile_index
	ldi   r19,     MAX_RAMTILES ; maximum possible ramtiles
	sub   r19,     r18

	cpi   r18,     0
	breq  no_ramtiles
	nop
	clr   16
upd_loop:
	ld    XL,      Z+      ; load vram offset of ramtile
	ld    XH,      Z+

	ld    r17,     X       ; get latest VRAM tile that may have been modified my
	st    Z+,      r17     ; the main program and store it in the restore buffer
	st    X,       r16     ; write the ramtile index back to vram

	inc   r16
	cp    r16,     r18
	brlo  upd_loop         ; loop is 14 cycles

no_ramtiles:
	; wait for remaining maximum possible ramtiles
1:	
	ldi   r17,     3
	dec   r17
	brne  .-4
	rjmp  .
	dec   r19
	brne  1b

	; clear any pending timer int (to avoid a crashing bug in uzem 1.20 and previous)
	ldi   ZL,      (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
	sts   _SFR_MEM_ADDR(TIFR1), ZL

	; set timer1 OVF interrupt
	; this trick allows to exist the main loops
	; when the 30 tiles are rendered
	ldi   r16,     (1 << TOIE1)
	sts   _SFR_MEM_ADDR(TIMSK1), r16
	
	ldi   r16,     (0 << WGM12) + (1 << CS10) ; switch to timer1 normal mode (mode 0)
	sts   _SFR_MEM_ADDR(TCCR1B), r16


	lds   r3,      render_lines_count ; total scanlines to draw


	; compute main section
	ldi   YL,      lo8(vram)
	ldi   YH,      hi8(vram)
	lds   r18,     screen_scrollX ; add X scroll (coarse) ScreenScrollX
	mov   r12,     r18     ; main section X scroll
	mov   r13,     r18
	andi  r18,     0xf8    ; (x>>3) * 8 interleave
	add   YL,      r18

	; Apply vertical coarse and fine scrolling to the interleaved 32-column
	; VRAM layout. A tile at (x,y) is stored at:
	;   vram[((y>>3)*256) + (x*8) + (y&7)]
	; r22 is the first scanline within the selected tile row. It must be a
	; high register because AVR ANDI/LDI/CPI only accept r16..r31.
	lds   r16,     screen_scrollY
	mov   r22,     r16
	andi  r22,     0x07    ; fine Y (0..7)
	lsr   r16
	lsr   r16
	lsr   r16              ; coarse tile row (0..31)
	mov   r17,     r16
	andi  r17,     0x07    ; row within the current 256-byte page
	add   YL,      r17
	lsr   r16
	lsr   r16
	lsr   r16              ; 256-byte page within the VRAM ring
	add   YH,      r16
	movw  r10,     YL      ; main section save for after overlay

	; compute overlay start
	lds   r16,     screen_scrollHeight
	ldi   r17,     VRAM_TILES_H
	mul   r16,     r17
	ldi   r16,     lo8(vram)
	ldi   r17,     hi8(vram)
	add   r16,     r0
	adc   r17,     r1
	lds   r1,      overlay_height
	clr   r0               ; set overlay scroll x=0

	ldi   r20,     SCREEN_TILES_V
	mov   r21,     r20
	sub   r21,     r1      ; V tiles in main section

#if OVERLAY_LINES > 0
	; Overlay rendering remains tile-aligned. The main section resumes at the
	; requested fine-Y position after the overlay.
	cpse  r1,      r0      ; if overlay height != 0
	movw  YL,      r16     ; load overlay vram addr
	cpse  r1,      r0
	mov   r13,     r0      ; load overlay xscroll
	cpse  r1,      r0
	mov   r20,     r1      ; load overlay height
	cpse  r1,      r0
	clr   r22              ; overlay always starts on a complete tile row
#endif


;****************************************
; Rendering main loop starts here
;****************************************
; r22     = Y scanline within tile
; r3      = total lines to draw
; r10:r11 = main section vram ptr save
; r12     = main section X scroll save
; r13     = current section X scroll
; r14
; r15
; r20     = current section height
; r21     = next/main section height
; r22
; r23
; r25
; Y       = vram or overlay_ram if overlay_height>0
;
next_tile_line:

	; ***draw line***
	call  render_tile_line

	WAIT  r16,     16


	dec   r3
	breq  frame_end

	inc   r22

	mov   r16,     r22
	cpi   r16,     TILE_HEIGHT ; last char line? 1
	breq  next_tile_row

	; wait to align with next_tile_row instructions (+1 cycle for the breq)
	WAIT  r16,     14
	
	rjmp  next_tile_line

next_tile_row:

#if OVERLAY_LINES > 0
	; Preserve the legacy overlay section switch. Fine vertical scrolling is
	; applied to the main section only.
	clr   r22
	dec   r20
	brne  same_section
	mov   r20,     r21
	movw  YL,      r10
	mov   r13,     r12
	lds   r22,     screen_scrollY
	andi  r22,     0x07
	rjmp .
	nop
	rjmp next_tile_line
#else
	; With no overlay the frame length, rather than a tile-row counter, ends
	; rendering. This allows a fine-scrolled frame to consume the partial
	; first and final tile rows without wrapping back to the top early.
	clr   r22
#endif

same_section:

	; Increment the interleaved VRAM pointer to the next tile row. Wrap the
	; vertical ring after VRAM_TILES_V rows. The non-boundary path is padded
	; so every eighth scanline remains cycle-balanced.
	mov   r16,     YL
	andi  r16,     0x07
	cpi   r16,     7
	breq  1f
	inc   YL
#if OVERLAY_LINES == 0
	WAIT  r16,     8
#else
	; Overlay storage follows the scrolling ring and must retain the legacy
	; linear row progression.
	WAIT  r16,     6
#endif
	rjmp  next_tile_line
1:
	andi  YL,      0xf8
	inc   YH
#if OVERLAY_LINES == 0
	mov   r16,     YH
	subi  r16,     hi8(vram)
	cpi   r16,     (VRAM_TILES_V / 8)
	brne  2f
	subi  YH,      (VRAM_TILES_V / 8)
2:
	nop                    ; common pad balances boundary and wrap paths
#else
2:
	nop
	nop
	nop
#endif
	rjmp  next_tile_line

frame_end:

	WAIT  r16,     40

	; restore timer1 to the value it should normally have at this point
	ldi   r16,     hi8(101 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1H), r16
	ldi   r16,     lo8(101 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1L), r16

	rcall hsync_pulse      ; 145

	clr   r1
	call  RestoreBackground

	; set vsync flag & flip field
	lds   ZL,      sync_flags
	ldi   r20,     SYNC_FLAG_FIELD
	ori   ZL,      SYNC_FLAG_VSYNC
	eor   ZL,      r20
	sts   sync_flags, ZL
	
	; clear any pending timer int
	ldi   ZL,      (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
	sts   _SFR_MEM_ADDR(TIFR1), ZL

	ldi   r16,     (1 << WGM12) + (1 << CS10) ; switch back to timer1 CTC mode (mode 4)
	sts   _SFR_MEM_ADDR(TCCR1B), r16

	ldi   r16,     (1 << OCIE1A) ; restore ints on compare match
	sts   _SFR_MEM_ADDR(TIMSK1), r16

	ret



;*************************************************
; RENDER TILE LINE
;
; Input registers:
; ----------------
; r22     = Y offset in tile
; r3      = total lines to draw
; r13     = X scroll (used for fine scroll)
; Y       = VRAM adress to draw from (must not be modified)
;
; Uses
; ----
; r0,r1:   temp/muls
; r4:      =32 (tile size in bytes)
; r5:      always zero
; r6,r7:   second tile save Z pointer for main loop
; r8:      save LUT table ptr for main loop
; r9:      rom or ram tile check
; r16,r17: temp & first pixel in loops
; r18:     screen_tile_bank
; r19:     screen_scrollX fine scroll
; r24:     byte offset in current tile accounting for y offset
; X,Y,Z:   pointers
;*************************************************
render_tile_line:

	; Prepare for line

	lds   r18,     screen_tile_bank ; exact high byte of the active ROM tile table
	mov   r25,     r18              ; default next-tile base is ROM

	mov   r24,     r22     ; compute byte offset in current tile accounting for y offset
	lsl   r24              ; Y offset in tile * tile width in bytes (4)
	lsl   r24              ;

	ldi   XH,      hi8(palette)
	ldi   r16,     (TILE_HEIGHT * TILE_WIDTH) / 2 ; (bytes per tile)
	mov   r4,      r16     ; tile size in bytes

	clr   r5               ; always 0 - black pixel for end of line

	; Save tile row offset

	push  YL
	push  YH

	; Preload first (partial) and second tile indices along with setting
	; tile row offset for the scanline loop

	ld    r9,      Y       ; load first tile index from VRAM
	subi  YL,      -8
	ld    r19,     Y       ; load second tile index from VRAM
	; Preload the third tile for the first complete tile after the partial
	; horizontal-scroll tile. Add 8 to YL only so column 31 wraps within the
	; same interleaved VRAM page.
	mov   r14,     YL
	subi  YL,      -8
	ld    r23,     Y
	mov   YL,      r14

	; Prepare timer value

	ldi   r16,     lo8(0xffff - (48 * SCREEN_TILES_H) - 57)
	ldi   r17,     hi8(0xffff - (48 * SCREEN_TILES_H) - 57)

	; HSync generation & Mixer (the hsync_pulse innards are used directly
	; here to get better centering)

	lds   ZL,      sync_pulse
	dec   ZL
	sts   sync_pulse, ZL

	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2
	ldi   ZL,      2
	rjmp  .
	call  update_sound

	WAIT  ZL,      232 - AUDIO_OUT_HSYNC_CYCLES - 5

	; If less than 30 tiles width is required, wait

	WAIT  ZL,      ((48 * (30 - SCREEN_TILES_H)) / 2)

	; Set timer so that it generates an overflow interrupt when
	; all tiles are rendered

	sts   _SFR_MEM_ADDR(TCNT1H), r17
	sts   _SFR_MEM_ADDR(TCNT1L), r16
	sei

	; Preload first fully visible tile's offset (r7:r6, T flag for
	; rom / ram select), first pixel (r16) and second pixel (r8) as there
	; is no time to fetch these in the scanline loop.
	; r19 contains the tile index

	bst   r19,     7       ; set T flag with msbit of tile index. 1=rom, 0=ram tile
	mov   r17,     r18     ; ROM table high byte by default
	sbrs  r19,     7
	ldi   r17,     hi8(ram_tiles) ; r17 is legal for LDI; timing stays balanced
	andi  r19,     0x7f
	mul   r19,     r4
	add   r0,      r24
	add   r1,      r17     ; row offset never carries: tile*32 + row*4 <= 0xff
	movw  ZL,      r0
	brts  .+4
	ld    XL,      Z+      ; load ram pixels 0,1
	rjmp  .+2
	lpm   XL,      Z+      ; load rom pixels 0,1
	movw  r6,      ZL      ; save tile offset for main loop
	ld    r16,     X+      ; save first LUT pixel for main loop
	ld    r8,      X       ; save second LUT pixel for main loop

	; Prepare for scanline entry by rendering first partial tile.
	; r9 contains the tile index.

	mov   r17,     r9
	mov   r16,     r18
	sbrs  r9,      7
	ldi   r16,     hi8(ram_tiles) ; high register required by AVR LDI
	andi  r17,     0x7f
	mul   r17,     r4
	add   r0,      r24
	add   r1,      r16
	movw  ZL,      r0

	mov   r19,     r13
	andi  r19,     7       ; keep fine scroll
	mov   r0,      r19
	lsr   r0               ; adress pixel (2 per byte)
	add   ZL,      r0
	adc   ZH,      r5

	sbrs  r9,      7
	rjmp  ram_scroll


rom_scroll:
	lpm   XL,      Z
	sbrc  r19,     0
	inc   XL               ; ajust palette pointer for odd pixels
	ldi   r17,     3       ; instructions between outs
	mul   r19,     r17
	ldi   r17,     lo8(pm(rom_jtbl))
	ldi   r19,     hi8(pm(rom_jtbl))
	add   r17,     r0
	adc   r19,     r1
	push  r17
	push  r19
	ret


ram_scroll:
	ld    XL,      Z
	sbrc  r19,     0
	inc   XL               ; ajust palette pointer for odd pixels
	ldi   r17,     4       ; instructions between outs
	mul   r19,     r17
	ldi   r17,     lo8(pm(ram_jtbl))
	ldi   r19,     hi8(pm(ram_jtbl))
	add   r17,     r0
	adc   r19,     r1
	push  r17
	push  r19
	ret


rom_jtbl:
	lpm   XL,      Z
	ld    r17,     X+
	out   VIDEO,   r17
	lpm   r0,      Z+
	ld    r17,     X
	out   VIDEO,   r17
	lpm   XL,      Z
	ld    r17,     X+
	out   VIDEO,   r17
	lpm   r0,      Z+
	ld    r17,     X
	out   VIDEO,   r17
	lpm   XL,      Z
	ld    r17,     X+
	out   VIDEO,   r17
	lpm   r0,      Z+
	ld    r17,     X
	out   VIDEO,   r17
	lpm   XL,      Z
	ld    r17,     X+
	out   VIDEO,   r17
	lpm   r0,      Z+
	ld    r17,     X
	out   VIDEO,   r17

	movw  ZL,      r6
	mov   r17,     r23     ; preloaded tile following the first full tile
	brts  rom_first
	rjmp  ram_first


ram_jtbl:
	ld    XL,      Z
	ld    r17,     X+
	nop
	out   VIDEO,   r17
	ld    r0,      Z+
	ld    r17,     X
	nop
	out   VIDEO,   r17
	ld    XL,      Z
	ld    r17,     X+
	nop
	out   VIDEO,   r17
	ld    r0,      Z+
	ld    r17,     X
	nop
	out   VIDEO,   r17
	ld    XL,      Z
	ld    r17,     X+
	nop
	out   VIDEO,   r17
	ld    r0,      Z+
	ld    r17,     X
	nop
	out   VIDEO,   r17
	ld    XL,      Z
	ld    r17,     X+
	nop
	out   VIDEO,   r17
	ld    r0,      Z+
	ld    r17,     X
	nop
	out   VIDEO,   r17
	movw  ZL,      r6
	mov   r17,     r23
	brts  rom_first
	rjmp  ram_first


; First complete ROM tile after the horizontally-scrolled partial tile.
; r17 already contains the following tile and r16/r8 contain pixels 0/1.
rom_first:
	subi  YL,      -8
	out   VIDEO,   r16
	ld    r8,      X
	lpm   XL,      Z+

	out   VIDEO,   r8
	bst   r17,     7
	sbrs  r17,     7
	ldi   r25,     hi8(ram_tiles)
	ld    r16,     X+

	out   VIDEO,   r16
	andi  r17,     0x7f
	ld    r8,      X
	mul   r17,     r4

	out   VIDEO,   r8
	lpm   XL,      Z+
	ld    r16,     X+

	out   VIDEO,   r16
	ld    r8,      X
	lpm   XL,      Z

	out   VIDEO,   r8
	ld    r16,     X+
	ld    r8,      X
	movw  ZL,      r0
	add   ZL,      r24
	add   ZH,      r25

	out   VIDEO,   r16
	brts  romloop
	rjmp  ramloop

; First complete RAM tile after the partial tile. Y still points at the
; current tile, so advance it in the pixel-0 to pixel-1 interval.
ram_first:
	out   VIDEO,   r16
	subi  YL,      -8
	ld    r8,      X
	ld    XL,      Z+

	out   VIDEO,   r8
	bst   r17,     7
	sbrs  r17,     7
	ldi   r25,     hi8(ram_tiles)
	ld    r16,     X+

	out   VIDEO,   r16
	andi  r17,     0x7f
	ld    r8,      X
	mul   r17,     r4

	out   VIDEO,   r8
	ld    XL,      Z+
	ld    r16,     X+
	add   r0,      r24

	out   VIDEO,   r16
	ld    r8,      X
	ld    XL,      Z+
	add   r1,      r25

	out   VIDEO,   r8
	ld    r16,     X+
	ld    r8,      X
	movw  ZL,      r0

	out   VIDEO,   r16
	brts  romloop
	rjmp  ramloop

romloop:
	lpm   XL,      Z+      ; packed ROM pixels 0,1

	out   VIDEO,   r8      ; pixel 7 from the preceding tile
	subi  YL,      -8
	ld    r17,     Y       ; following tile
	ld    r16,     X+      ; pixel 0
rom_in:
	out   VIDEO,   r16
	ld    r8,      X       ; pixel 1
	lpm   XL,      Z+      ; packed pixels 2,3

	out   VIDEO,   r8
	bst   r17,     7
	sbrs  r17,     7
	ldi   r25,     hi8(ram_tiles)
	ld    r16,     X+      ; pixel 2

	out   VIDEO,   r16
	andi  r17,     0x7f
	ld    r8,      X       ; pixel 3
	mul   r17,     r4

	out   VIDEO,   r8
	lpm   XL,      Z+      ; packed pixels 4,5
	ld    r16,     X+      ; pixel 4

	out   VIDEO,   r16
	ld    r8,      X       ; pixel 5
	lpm   XL,      Z       ; packed pixels 6,7

	out   VIDEO,   r8
	ld    r16,     X+      ; pixel 6
	ld    r8,      X       ; pixel 7
	movw  ZL,      r0
	add   ZL,      r24
	add   ZH,      r25

	out   VIDEO,   r16
	brts  romloop
	rjmp  ramloop

ramloop:
	ld    XL,      Z+      ; packed RAM pixels 0,1

	out   VIDEO,   r8
	subi  YL,      -8
	ld    r17,     Y
	ld    r16,     X+
ram_in:
	out   VIDEO,   r16
	ld    r8,      X
	ld    XL,      Z+
	mov   r25,     r18     ; restore ROM as default base

	out   VIDEO,   r8
	bst   r17,     7
	sbrs  r17,     7
	ldi   r25,     hi8(ram_tiles)
	ld    r16,     X+

	out   VIDEO,   r16
	andi  r17,     0x7f
	ld    r8,      X
	mul   r17,     r4

	out   VIDEO,   r8
	ld    XL,      Z+
	ld    r16,     X+
	add   r0,      r24

	out   VIDEO,   r16
	ld    r8,      X
	ld    XL,      Z+
	add   r1,      r25

	out   VIDEO,   r8
	ld    r16,     X+
	ld    r8,      X
	movw  ZL,      r0

	out   VIDEO,   r16
	brts  romloop
	rjmp  ramloop




; end of render line

TIMER1_OVF_vect:

	out   VIDEO,   r5

	pop   r0               ; pop & discard OVF interrupt return address
	pop   r0               ; pop & discard OVF interrupt return address

	pop   YH
	pop   YL

	; If less than 30 tiles width is required, wait

	WAIT  r16,     ((48 * (30 - SCREEN_TILES_H)) / 2)

	ret


#else

;***************************************************
; Mode 13 with NO scrolling
;***************************************************	
sub_video_mode13:

	;wait cycles to align with next hsync
	#ifdef DD_GAME_FIXED_HUD
    WAIT r16,38+15-13-17
#else
    WAIT r16,38+15-13
#endif


#ifdef DD_GAME_DIRECT_ACTORS
	; Direct compositor leaves RAM tile indices in VRAM until frame_end
	; RestoreBackground() runs; main() does not edit VRAM during active scenes.
	; Preserve exact HSync entry alignment (1269 - 11 cycles for split setup).
	WAIT r16,1258
#else
	;Refresh ramtiles indexes in VRAM 
	;This has to be done because the main
	;program may have altered the VRAM
	;after vsync and the rendering interrupt.
	ldi ZL,lo8(ram_tiles_restore);
	ldi ZH,hi8(ram_tiles_restore);

	ldi YL,lo8(vram)
	ldi YH,hi8(vram)

	lds r18,free_tile_index
	ldi r19,MAX_RAMTILES		;maximum possible ramtiles
	sub r19,r18

	cpi r18,0
	breq no_ramtiles
	
	clr 16
upd_loop:		
	ld XL,Z+	;load vram offset of ramtile
	ld XH,Z+

	ld r17,X	;get latest VRAM tile that may have been modified my 
	st Z+,r17	;the main program and store it in the restore buffer
	st X,r16	;write the ramtile index back to vram

	inc r16
	cp r16,r18
	brlo upd_loop ;loop is 14 cycles

no_ramtiles:
	;wait for remaining maximum possible ramtiles
1:	
	ldi r17,3
	dec r17
	brne .-4
	rjmp .
	dec r19
	brne 1b
#endif





	; Mid-screen tile-table split at world row 14 (r10 == 88 + arcade_camera_y):
	;   r13 = top ROM bank page, r12 = bottom ROM bank page, r11 = split r10 (0 = none).
	; Constant 21 cycles on all paths (+11 vs original 10, balanced in WAIT above).
	lds r16,tile_table_hi
	mov r13,r16
	mov r12,r16
	clr r11
	lds r17,arcade_intro
	andi r17,48
	breq .L_m13_nosplit
	lds r16,arcade_camera_y
	subi r16,lo8(-88)
	mov r11,r16
	ldi r16,hi8(arcade_title_tiles)
	mov r13,r16
	cpi r17,16
	brne .L_m13_tut
	ldi r16,hi8(arcade_entrance_bot_tiles)
	mov r12,r16
	rjmp .L_m13_split_done
.L_m13_tut:
	nop
	rjmp .L_m13_split_done
.L_m13_nosplit:
	WAIT r16,11
.L_m13_split_done:

	ldi r24,SCREEN_TILES_V
	ldi YL,lo8(vram)
	ldi YH,hi8(vram)
	movw r8,YL	
	clr r0
    ; DD_ARCADE_CAMERA: 13 cycles, balanced by the entry wait above.
    lds r16,arcade_camera_y
    mov r22,r16
    andi r22,7
    lsr r16
    lsr r16
    lsr r16
    ldi r17,VRAM_TILES_H
    mul r16,r17
    add YL,r0
    adc YH,r1
    clr r1



	ldi r16,SCREEN_TILES_V*TILE_HEIGHT; total scanlines to draw (28*8)
	mov r10,r16
	nop ; fine Y was loaded from arcade_camera_y

	;clear any pending timer int (to avoid a crashing bug in uzem 1.20 and previous)
	ldi ZL,(1<<OCF1B)+(1<<OCF1A)+(1<<TOV1)
	sts _SFR_MEM_ADDR(TIFR1),ZL

	;set timer1 OVF interrupt
	;this trick allows to exist the main loops 
	;when the 30 tiles are rendered 
	ldi r16,(1<<TOIE1)
	sts _SFR_MEM_ADDR(TIMSK1),r16
	
	ldi r16,(0<<WGM12)+(1<<CS10)	;switch to timer1 normal mode (mode 0)
	sts _SFR_MEM_ADDR(TCCR1B),r16

	nop
	nop
	nop
	nop

;****************************************
; Rendering main loop starts here
;****************************************
;r10    = total lines to draw
;r22	=Y tile row
;Y      = vram or overlay_ram if overlay_height>0
;

#ifdef DD_GAME_FIXED_HUD
    lds r16,arcade_render_scene
    sbrs r16,0
    rjmp dd_no_hud_scene
    lds r16,arcade_camera_y
    cpi r16,16
    brsh dd_no_hud_camera
dd_scrolling_hud:
    ; HUD occupies world Y8..15. Preserve only the visible suffix.
    ldi YL,lo8(vram+56)
    ldi YH,hi8(vram+56)
    movw r8,YL
    clr r6
    ldi r17,16
    sub r17,r16
    mov r14,r17
    rjmp dd_hud_scanline
dd_no_hud_scene:
    WAIT r19,10
    rjmp next_tile_line
dd_no_hud_camera:
    WAIT r19,6
    rjmp next_tile_line
dd_hud_scanline:
    rcall hsync_pulse
    WAIT r19,268 - AUDIO_OUT_HSYNC_CYCLES
    ldi YL,lo8(arcade_hud_pointers)
    ldi YH,hi8(arcade_hud_pointers)
    rcall render_hud_line
    WAIT r19,65
    dec r10
    inc r22
    dec r14
    breq dd_hud_done
    nop
    rjmp dd_hud_scanline
dd_hud_done:
    movw YL,r8
    mov r22,r6
#endif

next_tile_line:	
	rcall hsync_pulse ;64320 66140
	WAIT r19,242 + FILL_DELAY - AUDIO_OUT_HSYNC_CYCLES

	;***draw line***
	call render_tile_line

	WAIT r19,35 + FILL_DELAY

	dec r10
	breq frame_end

	inc r22
	lpm ;3 nop

	cpi r22,TILE_HEIGHT ;last char line? 1
	breq next_tile_row 

	;wait to align with next_tile_row instructions (+1 cycle for the breq)
	WAIT r19,11
	
	rjmp next_tile_line	

next_tile_row:
	clr  r22                         ; current scanline within tile
	adiw YL, VRAM_TILES_H            ; next tightly packed linear tile row

	; The ordinary-scanline path from the BREQ through its RJMP is 14
	; cycles.  Keep this row-transition path at the same 14 cycles so HSync
	; does not shift by one CPU cycle every eighth scanline.
	cp   r10, r11                    ; 1: mid-screen row-14 ROM bank split?
	brne .L_ntr_nosplit              ; 1 (fall) / 2 (taken)
	mov  r13, r12                    ; 1: switch to bottom ROM bank page
	rjmp .L_ntr_done                 ; 2 (total 5)
.L_ntr_nosplit:
	nop                              ; 1
	nop                              ; 1 (total 5)
.L_ntr_done:
	nop                              ; 1
	nop                              ; 1 (total 7)
	rjmp next_tile_line

frame_end:

	WAIT  r16,     12

	; restore timer1 to the value it should normally have at this point
	ldi   r16,     hi8(101 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1H), r16
	ldi   r16,     lo8(101 - TIMER1_DISPLACE)
	sts   _SFR_MEM_ADDR(TCNT1L), r16

	rcall hsync_pulse ;145

	clr r1
	call RestoreBackground

	;set vsync flag & flip field
	lds ZL,sync_flags
	ldi r20,SYNC_FLAG_FIELD
	ori ZL,SYNC_FLAG_VSYNC
	eor ZL,r20
	sts sync_flags,ZL
	
	;clear any pending timer int
	ldi ZL,(1<<OCF1B)+(1<<OCF1A)+(1<<TOV1)
	sts _SFR_MEM_ADDR(TIFR1),ZL

	ldi r16,(1<<WGM12)+(1<<CS10)	;switch back to timer1 CTC mode (mode 4)
	sts _SFR_MEM_ADDR(TCCR1B),r16

	ldi r16,(1<<OCIE1A)				;restore ints on compare match
	sts _SFR_MEM_ADDR(TIMSK1),r16

	ret



;*************************************************
; RENDER TILE LINE
;
; r22     = Y offset in tiles
; r23 	  = tile width in bytes
; Y       = VRAM adress to draw from (must not be modified)
;*************************************************
render_tile_line:

	; MODE13_DYNAMIC_ROM_RAM_PAGES
	; ROM tile tables may live on any 256-byte flash boundary. RAM tiles stay
	; at their linker-defined SRAM page, so do not reuse the ROM bank byte for
	; LD accesses. The four transition paths below remain 48 cycles per tile.
	push YL
	push YH

	; Set timer so that it generates an overflow interrupt when all tiles are
	; rendered.
	ldi r16,lo8(0xffff-(6*8*SCREEN_TILES_H)+9-30)
	ldi r17,hi8(0xffff-(6*8*SCREEN_TILES_H)+9-30)
	sts _SFR_MEM_ADDR(TCNT1H),r17
	sts _SFR_MEM_ADDR(TCNT1L),r16
	sei

	mov r18,r13                    ; active ROM tile-table page (1 cycle)
	nop                            ; preserve exact 2-cycle timing vs lds
	ldi r25,hi8(ram_tiles)         ; page-aligned RAM pool, verified at link

	mov r24,r22
	lsl r24
	lsl r24                       ; row offset: 4 packed bytes

	ldi XH,hi8(palette)
	ldi r16,(TILE_HEIGHT*TILE_WIDTH)/2
	mov r15,r16                   ; 32 bytes per tile
	clr r2                         ; black end-of-line pixel

	; Initial tile address. The low byte of every ROM table is verified as 0.
	ld r17,Y+
	bst r17,7
	andi r17,0x7f
	mul r17,r15
	add r0,r24
	movw ZL,r0
	brts m13_initial_rom

	; Initial RAM tile: preload both first-pair palette pixels. This path and
	; the ROM path below are both ten cycles from BRTS to pixel zero.
	adc ZH,r25
	ld XL,Z
	ld r16,X+
	ld r17,X
	rjmp m13_initial_ram_out

m13_initial_ram_out:
	out VIDEO,r16
	rjmp m13_ram_body

m13_initial_rom:
	adc ZH,r18
	rjmp m13_rom_load_pixel0

; Current tile is in SRAM. Pixel zero was already emitted and r17 contains
; pixel one. Z points to packed byte zero of the current RAM tile.
m13_ram_body:
	ldd XL,Z+1
	nop
	out VIDEO,r17                   ; pixel 1

	ld r17,Y+
	bst r17,7
	ld r16,X+
	out VIDEO,r16                   ; pixel 2

	andi r17,0x7f
	ld r16,X
	mul r17,r15
	out VIDEO,r16                   ; pixel 3

	ldd XL,Z+2
	ld r16,X+
	add r0,r24
	out VIDEO,r16                   ; pixel 4

	ld r16,X
	ldd XL,Z+3
	nop
	out VIDEO,r16                   ; pixel 5

	ld r16,X+
	ld r17,X
	movw ZL,r0
	out VIDEO,r16                   ; pixel 6

	; Select the next tile's address without changing the six-cycle pixel
	; cadence. Carry from ADD r0,r24 is still live here.
	brts m13_next_rom_from_ram
	adc ZH,r25
	ld XL,Z
	nop
	out VIDEO,r17                   ; pixel 7, RAM -> RAM

	ld r16,X+
	ld r17,X
	nop
	out VIDEO,r16                   ; next pixel 0
	rjmp m13_ram_body

; RAM -> ROM has one extra padding cycle because its BRTS occurs before the
; ROM loop's ADD ZL,r24. Both entry labels converge on the same ROM tail.
m13_next_rom_from_ram:
	nop
m13_next_rom_from_rom:
	adc ZH,r18
	nop
	out VIDEO,r17                   ; pixel 7

m13_rom_load_pixel0:
	lpm XL,Z+
	ld r16,X+
	out VIDEO,r16                   ; pixel 0

; Current tile is in flash.
m13_rom_body:
	ld r17,Y+
	bst r17,7
	ld r16,X
	out VIDEO,r16                   ; pixel 1

	lpm XL,Z+
	ld r16,X+
	out VIDEO,r16                   ; pixel 2

	andi r17,0x7f
	mul r17,r15
	ld r16,X
	out VIDEO,r16                   ; pixel 3

	lpm XL,Z+
	ld r16,X+
	out VIDEO,r16                   ; pixel 4

	ld r16,X
	lpm XL,Z
	out VIDEO,r16                   ; pixel 5

	ld r16,X+
	ld r17,X
	movw ZL,r0
	out VIDEO,r16                   ; pixel 6

	add ZL,r24
	brts m13_next_rom_from_rom
	adc ZH,r25
	ld XL,Z
	out VIDEO,r17                   ; pixel 7, ROM -> RAM

	ld r16,X+
	ld r17,X
	nop
	out VIDEO,r16                   ; next pixel 0
	rjmp m13_ram_body


TIMER1_OVF_vect:
   out VIDEO,r2


	pop r0	;pop OVF interrupt return address
	pop r0	;pop OVF interrupt return address
	
	pop YH
	pop YL

	nop
	rjmp  .
	rjmp  .

	;restore timer1 to the value it should normally have at this point
;	ldi r16,lo8(0x0029)
;	sts _SFR_MEM_ADDR(TCNT1H),r2
;	sts _SFR_MEM_ADDR(TCNT1L),r16

	ret	;TCNT1 must be equal to 0x0029

#endif




;***********************************
; Copy a flash tile to a ram tile
; C-callable
; r24=ROM tile index
; r22=RAM tile index
;************************************
CopyTileToRam:
	
	ldi r18,TILE_HEIGHT*TILE_WIDTH/2	;tile size in bytes

	;compute source adress
	clr ZL				;tile_table_lo
#if SCROLLING == 1
	lds ZH,screen_tile_bank	;exact active scrolling ROM tile bank
#else
	lds ZH,tile_table_hi	;exact configured non-scrolling ROM tile bank
#endif
	mul r24,r18
	add ZL,r0
	adc ZH,r1

	;compute destination adress
	mul r22,r18
	movw XL,r0
	subi XL,lo8(-(ram_tiles))
	sbci XH,hi8(-(ram_tiles))

	;copy data (fastest possible)
.rept TILE_HEIGHT*TILE_WIDTH/2
	lpm r0,Z+	
	st X+,r0
.endr

	clr r1
	ret




;***********************************
; SET TILE 8bit mode
; C-callable
; r24=SpriteNo
; r22=RAM tile index (bt)
; r21:r20=Y:X
; r19:r18=DY:DX
;************************************
.section .text.dd_legacy_blit
BlitSprite:
	push r16
	push r17
	push YL
	push YH

	;src=sprites_tiletable_lo+(sprites[i].tileIndex*TILE_HEIGHT*TILE_WIDTH)
	ldi r25,SPRITE_STRUCT_SIZE
	mul r24,r25

	ldi ZL,lo8(sprites)	
	ldi ZH,hi8(sprites)	
	add ZL,r0
	adc ZH,r1

	ldd r16,Z+sprFlags

	;8x16 multiply
	ldd r24,Z+sprTileIndex
	ldi r30,TILE_WIDTH*TILE_HEIGHT
	mul r24,r30
	movw r26,r0
	
	;get tile bank addr
	ldi r25,4*2
	mul r16,r25
	ldi YL,lo8(sprites_tile_banks)	
	ldi YH,hi8(sprites_tile_banks)	
	clr r0
	add YL,r1
	adc YH,r0		
	ldd ZL,Y+0
	ldd ZH,Y+1
	add ZL,r26	;tile data src
	adc ZH,r27
	
	;dest=ram_tiles+(bt*TILE_HEIGHT*TILE_WIDTH)
	ldi XL,lo8(ram_tiles)	
	ldi XH,hi8(ram_tiles)
	ldi r25,TILE_WIDTH*TILE_HEIGHT
	mul r22,r25
	add XL,r0
	adc XH,r1

	/*
	if((yx&1)==0){
		dest+=dx;	
		destXdiff=dx;
		srcXdiff=dx;
				
		if(flags&SPRITE_FLIP_X){
			src+=(TILE_WIDTH-1);
			srcXdiff=((TILE_WIDTH*2)-dx);
		}
	}else{
		destXdiff=(TILE_WIDTH-dx);

		if(flags&SPRITE_FLIP_X){
			srcXdiff=TILE_WIDTH+dx;
			src+=dx;
			src--;
		}else{
			srcXdiff=destXdiff;
			src+=destXdiff;
		}
	}
	*/
	clr r1
	clr YH		;hi8(srcXdiff)

	cpi r20,0	
	brne x_2nd_tile
	
	add XL,r18	;dest+=dx
	adc XH,r1
	mov r24,r18	;destXdiff=dx
	mov YL,r18	;srcXdiff=dx

	sbrs r16,SPRITE_FLIP_X_BIT
	rjmp x_check_end

	adiw ZL,(TILE_WIDTH-1)	;src+=7
	ldi YL,TILE_WIDTH*2		;srcXdiff=((TILE_WIDTH*2)-dx);
	sub YL,r18	
	rjmp x_check_end

x_2nd_tile:
	ldi r24,TILE_WIDTH
	sub r24,r18		;8-DX = xdiff for dest

	sbrc r16,SPRITE_FLIP_X_BIT
	rjmp x2_flip_x

	mov YL,r24		;srcXdiff=destXdiff;
	add ZL,r24		;src+=destXdiff;
	adc ZH,r1	
	rjmp x_check_end

x2_flip_x:
	ldi YL,TILE_WIDTH
	add YL,r18		;srcXdiff=TILE_WIDTH+dx;	
	add ZL,r18		;src+=dx;
	adc ZH,r1
	sbiw ZL,1		;src--;

x_check_end:



	/*
	if((yx&0x0100)==0){
		dest+=(dy*TILE_WIDTH);
		ydiff=dy;
		if(flags&SPRITE_FLIP_Y){
			src+=(TILE_WIDTH*(TILE_HEIGHT-1));
		}
	}else{			
		ydiff=(TILE_HEIGHT-dy);
		if(flags&SPRITE_FLIP_Y){
			src+=((dy-1)*TILE_WIDTH); 
		}else{
			src+=(ydiff*TILE_WIDTH);
		}
	}
	*/
	cpi r21,0
	brne y_2nd_tile

	ldi r25,TILE_WIDTH	;dest+=(dy*TILE_WIDTH)
	mul r25,r19			
	add XL,r0
	adc XH,r1

	mov r25,r19			;ydiff=dy

	sbrc r16,SPRITE_FLIP_Y_BIT
	adiw ZL,(TILE_WIDTH*(TILE_HEIGHT-1))	;src+=(TILE_WIDTH*(TILE_HEIGHT-1));		

	rjmp y_check_end

y_2nd_tile:
	ldi r25,TILE_HEIGHT	;ydiff=(TILE_HEIGHT-dy)
	sub r25,r19	
	
	mov r22,r19			;temp=dy-1
	dec r22
	sbrs r16,SPRITE_FLIP_Y_BIT
	mov r22,r25			;temp=ydiff

	ldi r21,TILE_WIDTH	;src+=(temp*TILE_WIDTH);
	mul r21,r22
	add ZL,r0
	adc ZH,r1	
y_check_end:	
	
	//if(flags&SPRITE_FLIP_X){
	//	step=-1;
	//}
	ser r22		;step=-1
	ser r23
	sbrs r16,SPRITE_FLIP_X_BIT
	ldi r22,1	;step=1
	sbrs r16,SPRITE_FLIP_X_BIT
	clr r23

	//if(flags&SPRITE_FLIP_Y){
	//	srcXdiff-=(TILE_WIDTH*2);
	//}
	sbrc r16,SPRITE_FLIP_Y_BIT
	sbiw YL,(TILE_WIDTH*2)

	/*
	for(y2=0;y2<(TILE_HEIGHT-ydiff);y2++){
		for(x2=0;x2<(TILE_WIDTH-destXdiff);x2++){
						
			px=pgm_read_byte(src);
			if(px!=TRANSLUCENT_COLOR){
				*dest=px;
			}
			dest++;
			src+=step;
		}		
		src+=srcXdiff;
		dest+=destXdiff;
	}
	*/
	;r19 	= translucent color
	;r20:r21= xspan:yspan
	;r22:r23= step
	;r24	= destXdiff
	;r25	= ydiff
	;X		= dest
	;Y		= srcXdiff
	;Z		= src
	clr r1
	ldi r19,TRANSLUCENT_COLOR

	ldi r21,TILE_HEIGHT
	sub r21,r25 	;yspan=(TILE_HEIGHT-ydiff)

y_loop:
	ldi r20,TILE_WIDTH
	sub r20,r24 	;xspan=(TILE_WIDTH-destXdiff)

x_loop:
	lpm r18,Z		;px=pgm_read_byte(src);
	cpse r18,r19	;if(px!=TRANSLUCENT_COLOR)
	st X,r18		;*dest=px;
	adiw XL,1
	add ZL,r22		;src+=step;
	adc ZH,r23
	dec r20
	brne x_loop

	add ZL,YL		;src+=srcXdiff
	adc ZH,YH
	add XL,r24		;dest+=destXdiff
	adc XH,r1
	dec r21
	brne y_loop


	pop YH
	pop YL
	pop r17
	pop r16
	ret





/*
;***********************************
; SET TILE 8bit mode
; C-callable
; r24=SpriteNo
; r22=RAM tile index (bt)
; r21:r20=Y:X
; r19:r18=DY:DX
;************************************
BlitSprite:
	push r16
	push r17

	;src=sprites_tiletable_lo+(sprites[i].tileIndex*TILE_HEIGHT*TILE_WIDTH)
	ldi r25,SPRITE_STRUCT_SIZE
	mul r24,r25

	ldi ZL,lo8(sprites)	
	ldi ZH,hi8(sprites)	
	add ZL,r0
	adc ZH,r1

	ldd r16,Z+sprFlags

	;8x16 multiply
	ldd r24,Z+sprTileIndex
	;clr r25
	ldi r30,TILE_WIDTH*TILE_HEIGHT
	mul r24,r30
	movw r26,r0
	;mul r25,r30
	;add r27,r0
	
	;get tile bank addr
	ldi r25,4*2
	mul r16,r25
	ldi ZL,lo8(sprites_tile_banks)	
	ldi ZH,hi8(sprites_tile_banks)	
	clr r0
	add ZL,r1
	adc ZH,r0		
	ldd r0,Z+0
	ldd r1,Z+1
	movw ZL,r0

	//lds ZL,sprites_tile_banks
	//lds ZH,sprites_tile_banks+1
	add ZL,r26	;tile data src
	adc ZH,r27
	
	;dest=ram_tiles+(bt*TILE_HEIGHT*TILE_WIDTH)
	ldi XL,lo8(ram_tiles)	
	ldi XH,hi8(ram_tiles)
	ldi r25,TILE_WIDTH*TILE_HEIGHT
	mul r22,r25
	add XL,r0
	adc XH,r1

	;if(x==0){
	;	dest+=dx;
	;	xdiff=dx;
	;}else{
	;	src+=(8-dx);
	;	xdiff=(8-dx);
	;}	
	clr r1

	cpi r20,0
	brne x_2nd_tile
	
	add XL,r18
	adc XH,r1
	mov r24,r18	;xdiff for dest
	mov r17,r18	;xdiff for src

	sbrs r16,SPRITE_FLIP_X_BIT
	rjmp x_check_end

	adiw ZL,(TILE_WIDTH-1);7
	ldi r17,16
	sub r17,r18	;xdiff for src
	rjmp x_check_end


x_2nd_tile:
	ldi r24,TILE_WIDTH
	sub r24,r18	;8-DX = xdiff for dest

	sbrc r16,SPRITE_FLIP_X_BIT
	rjmp x2_flip_x

	mov r17,r24	;xdiff for src
	add ZL,r24
	adc ZH,r1	
	rjmp x_check_end

x2_flip_x:
	ldi r17,TILE_WIDTH
	add r17,r18	;xdiff for src
	
	add ZL,r18
	adc ZH,r1
	sbiw ZL,1

x_check_end:





	;if(y==0){
	;	dest+=(dy*TILE_WIDTH);
	;	ydiff=dy;
	;}else{
	;	src+=((8-dy)*TILE_WIDTH);
	;	ydiff=(8-dy);
	;}
	cpi r21,0
	brne y_2nd_tile
	ldi r25,TILE_WIDTH
	mul r25,r19
	add XL,r0
	adc XH,r1
	mov r25,r19	;ydiff
	rjmp y_check_end
y_2nd_tile:
	ldi r25,TILE_HEIGHT
	sub r25,r19	;ydiff
	ldi r21,TILE_WIDTH
	mul r21,r25
	add ZL,r0
	adc ZH,r1	
y_check_end:	


//	for(y2=ydiff;y2<TILE_HEIGHT;y2++){
//		for(x2=xdiff;x2<TILE_WIDTH;x2++){
//							
//			px=pgm_read_byte(src++);
//			if(px!=TRANSLUCENT_COLOR){
//				*dest=px;
//			}
//			dest++;
//
//		}		
//		src+=xdiff;
//		dest+=xdiff;
//
//	}

	clr r1
	ldi r19,TRANSLUCENT_COLOR

	clt
	sbrc r16,SPRITE_FLIP_X_BIT
	set

	ldi r21,TILE_HEIGHT ;8
	sub r21,r25 ;y2

y2_loop:
	ldi r20,TILE_WIDTH ;8
	sub r20,r24 ;x2

	brts x2_loop_flip

	;normal X loop (11 cycles)
x2_loop:
	lpm r18,Z+
	cpse r18,r19
	st X,r18
	adiw XL,1
	dec r20
	brne x2_loop
	rjmp x2_loop_end

	;flipped X loop (13 cycles)
x2_loop_flip:
	lpm r18,Z
	sbiw ZL,1
	cpse r18,r19
	st X,r18
	adiw XL,1
	dec r20
	brne x2_loop_flip

x2_loop_end:
	add ZL,r17
	adc ZH,r1
	add XL,r24
	adc XH,r1
	dec r21
	brne y2_loop




	clr r1

	pop r17
	pop r16
	ret
*/




;*****************************
; Defines where the sprites tile are defined. (obsolete, use SetSpritesTileTableBank)
; C-callable
; r25:r24=pointer to sprites pixel data.
;*****************************
.section .text.SetSpritesTileTable
SetSpritesTileTable:
	sts sprites_tile_banks,r24
	sts sprites_tile_banks+1,r25
	ret



;*****************************
; Defines where the sprites tile are defined.
; Sprites can use one of four tile banks.
; C-callable
;     r24=bank No (0-3)
; r23:r22=pointer to sprites pixel data.
;*****************************
.section .text.SetSpritesTileBank
SetSpritesTileBank:
	andi r24,3
	lsl r24	
	ldi ZL,lo8(sprites_tile_banks)
	ldi ZH,hi8(sprites_tile_banks)
	add ZL,r24
	adc ZH,r1
	st Z,r22
	std Z+1,r23
	ret

;***********************************
; CLEAR VRAM 8bit
; Fill the screen with the specified tile
; C-callable
;************************************
.section .text.ClearVram
ClearVram:
	//init vram		
	ldi r30,lo8(VRAM_SIZE+(VRAM_TILES_H*OVERLAY_LINES))
	ldi r31,hi8(VRAM_SIZE+(VRAM_TILES_H*OVERLAY_LINES))

	ldi XL,lo8(vram)
	ldi XH,hi8(vram)

	ldi r22,RAM_TILES_COUNT

fill_vram_loop:
	st X+,r22
	sbiw r30,1
	brne fill_vram_loop

	clr r1

	ret

;***********************************
; SET FONT TILE
; C-callable
; r24=X pos (8 bit)
; r22=Y pos (8 bit)
; r20=Font tile No (8 bit)
;************************************
.section .text.SetFont
SetFont:
	lds r21,font_tile_index
	add r20,21
	rjmp SetTile	




;***********************************
; SET TILE 8bit mode
; C-callable
; r24=X pos (8 bit)
; r22=Y pos (8 bit)
; r20=Tile No (8 bit)
;************************************
.section .text.SetTile
SetTile:

#if SCROLLING == 1
	;index formula is vram[((y>>3)*256)+8x+(y&7)]
	
	andi r24,0x1f
	mov r23,r22
	lsr r22
	lsr r22
	lsr r22			;y>>3
	ldi r18,8		
	mul r24,r18		;x*8
	movw XL,r0
	subi XL,lo8(-(vram))
	sbci XH,hi8(-(vram))
	add XH,r22		;vram+((y>>3)*256)
	andi r23,7		;y&7	
	add XL,r23
						
	subi r20,~(127)	
	st X,r20

	clr r1

	ret

#else

	clr r25
	clr r23	

	ldi r18,VRAM_TILES_H

	mul r22,r18		;calculate Y line addr in vram
	add r0,r24		;add X offset
	adc r1,r25
	ldi XL,lo8(vram)
	ldi XH,hi8(vram)
	add XL,r0
	adc XH,r1
	
	subi r20,~(127)	
	st X,r20

	clr r1

	ret

#endif

;***********************************
; SET FONT Index
; C-callable
; r24=First font tile index in tile table (8 bit)
;************************************
.section .text.SetFontTilesIndex
	SetFontTilesIndex:
	sts font_tile_index,r24
	ret




;***********************************
; Define the tile data source
; C-callable
; r25:r24=pointer to tiles data
;************************************
.section .text.SetTileTable
SetTileTable:
	sts tile_table_lo,r24
	sts tile_table_hi,r25
#if SCROLLING == 1
	; Keep the scrolling renderer and CopyTileToRam on the exact same bank.
	; Unlike the original implementation, no odd-page OR adjustment is used.
	sts screen_tile_bank,r25
#endif
	ret



;***********************************
; Get the tile index at the specified position 
; C-callable
; r24=X pos (8 bit)
; r22=Y pos (8 bit)
; Returns: Tile No (8 bit)
;************************************
.section .text.GetTile
GetTile:
#if SCROLLING == 1
	;index formula is vram[((y>>3)*256)+8x+(y&7)]
	
	andi r24,0x1f
	mov r23,r22
	lsr r22
	lsr r22
	lsr r22			;y>>3
	ldi r18,8		
	mul r24,r18		;x*8
	movw XL,r0
	subi XL,lo8(-(vram))
	sbci XH,hi8(-(vram))
	add XH,r22		;vram+((y>>3)*256)
	andi r23,7		;y&7	
	add XL,r23

	ld r24,X						
	subi r24,128
	
	clr r25
	clr r1

	ret

#else

	clr r25
	clr r23	

	ldi r18,VRAM_TILES_H

	mul r22,r18		;calculate Y line addr in vram
	add r0,r24		;add X offset
	adc r1,r25
	ldi XL,lo8(vram)
	ldi XH,hi8(vram)
	add XL,r0
	adc XH,r1
	
	ld r24,X
	subi r24,128

	clr r25
	clr r1

	ret

#endif

;***********************************
; Set the color for a specified palette index
; C-callable
; r24=index
; r22=color
; Returns: void
;************************************
.section .text.SetPaletteColorAsm
SetPaletteColorAsm:

//lsb pixel
//for(i = 0; i < 256; i+=16)
//{
//	palette[i+(index<<1)] = color;
//}

//msb pixel
//for(i = 1; i < 32; i+=2)
//{
//	palette[(index*32)+i] = color;
//}

	;set low pixel
	ldi ZL,lo8(palette)
	ldi ZH,hi8(palette)
	mov r25,r24
	lsl r25
	add ZL,r25
	adc ZH,r1

	st Z,r22
	std Z+16,r22
	std Z+32,r22
	std Z+48,r22
	subi ZL,lo8(-(64))
	sbci ZH,hi8(-(64))
	st Z,r22
	std Z+16,r22
	std Z+32,r22
	std Z+48,r22
	subi ZL,lo8(-(64))
	sbci ZH,hi8(-(64))
	st Z,r22
	std Z+16,r22
	std Z+32,r22
	std Z+48,r22
	subi ZL,lo8(-(64))
	sbci ZH,hi8(-(64))
	st Z,r22
	std Z+16,r22
	std Z+32,r22
	std Z+48,r22

	;set hi pizel	
	ldi ZL,lo8(palette)
	ldi ZH,hi8(palette)
	ldi r25,32
	mul r24,r25
	add ZL,r0
	adc ZH,r1
	
	std Z+1,r22
	std Z+3,r22
	std Z+5,r22
	std Z+7,r22
	std Z+9,r22
	std Z+11,r22
	std Z+13,r22
	std Z+15,r22
	std Z+17,r22
	std Z+19,r22
	std Z+21,r22
	std Z+23,r22
	std Z+25,r22
	std Z+27,r22
	std Z+29,r22
	std Z+31,r22


	ret



#ifdef DD_GAME_FIXED_HUD
.section .text.render_hud_line,"ax",@progbits
; 32-column ROM-only HUD, 44 cycles per eight pixels (mixed5/6 cadence).
; Precomputed aligned glyph pointers avoid per-tile multiply/bank selection.
; The ordinary timer-overflow trampoline restores Y and returns to the caller.
render_hud_line:
    push YL
    push YH
    ldi r16,lo8(0xffff-44*32+20-30)
    ldi r17,hi8(0xffff-44*32+20-30)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ldi XH,hi8(palette)
    mov r24,r22
    lsl r24
    lsl r24
    ld ZL,Y+
    ld ZH,Y+
    or ZL,r24
    clr r2
    rjmp dd_hud_load_pixel0

dd_hud_pixel7:
    out VIDEO,r17
dd_hud_load_pixel0:
    lpm XL,Z+
    ld r16,X+
dd_hud_pixel0:
    out VIDEO,r16
    ld r20,Y+
    ld r16,X
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    out VIDEO,r16
    ld r21,Y+
    ld r16,X
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    out VIDEO,r16
    ld r16,X
    lpm XL,Z
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    out VIDEO,r16
    movw ZL,r20
    or ZL,r24
    rjmp dd_hud_pixel7

#endif
