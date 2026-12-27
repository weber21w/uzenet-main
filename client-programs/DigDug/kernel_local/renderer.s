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

	lds r18,tile_table_hi          ; active ROM tile-table page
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

