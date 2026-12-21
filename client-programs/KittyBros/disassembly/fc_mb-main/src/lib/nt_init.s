.include	"sys/ppu.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"charmap.i"

; ----------------------------------------------------------------------
; nt_init - initialize a background nametable
	.export	nt_init
nt_init:
	lda	PPU_SR

	lda	ppu_ctlr0_b
	and	#<~ppu_ctlr0::inc_bit
	sta	PPU_CTLR0
	sta	ppu_ctlr0_b

	lda	#>(PPU_VRAM_BG-PPU_VRAM_BG_SIZE)
	clc
	: ; for (nt_init_nt_id; nt_init_nt_id > 0; nt_init_nt_id--) {
		adc	#>(PPU_VRAM_BG_SIZE)
		dec	nt_init_nt_id
		bne	:-
	; }
	sta	nt_init_addr_hi
	sta	PPU_VRAM_AR
	lda	#<PPU_VRAM_BG
	sta	PPU_VRAM_AR

	ldx	#>PPU_VRAM_BG_SIZE
	ldy	#<PPU_VRAM_BG_SIZE
	lda	nt_init_clear_chr
	: ; for (byte of nametable) {
		sta	PPU_VRAM_IO
		dey
		bne	:-
		dex
		bne	:-
	; }

	lda	nt_init_addr_hi
	adc	#>(PPU_VRAM_BG_ATTR)
	sta	PPU_VRAM_AR
	lda	#<(PPU_VRAM_BG_ATTR)
	sta	PPU_VRAM_AR
	ldy	#PPU_VRAM_ATTR_SIZE
	lda	#PPU_BG_COLOR_LINE_0_ALL
	: ; for (byte of attributes) {
		sta	PPU_VRAM_IO
		dey
		bne	:-
	; }

.if	.defined(FDS)
	lda	#<L6000_c
	sta	oam_init_buffer
	lda	#>L6000_c
	sta	oam_init_buffer+1

	lda	#' '
	ldy	#0
	: ; for () {
		jsr	oam_fill

		inc	oam_init_buffer+1
		ldx	oam_init_buffer+1
		cpx	#>L6000_c_end
		bne	:-
	; }
.endif	; FDS

.if	.defined(CLS)
	lda	#>PPU_VRAM_BG4
	sta	PPU_VRAM_AR
	lda	#<PPU_VRAM_BG4
	sta	PPU_VRAM_AR

	ldx	#>PPU_VRAM_BG_SIZE
	ldy	#<PPU_VRAM_BG_SIZE
	lda	#' '
	: ; for () {
		sta	PPU_VRAM_IO
		dey
		bne	:-
		dex
		bne	:-
	; }
.endif

	rts
