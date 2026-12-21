.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
lib_chr_swap_addr:	.addr	0
lib_chr_swap_old:	.res	PPU_CHR_SIZE, 0
lib_chr_swap_old_end:
lib_chr_swap_end:	.byte	0
; ----------------
; lib_chr_swap - swap a block of CHR
	.export	lib_chr_swap
lib_chr_swap:
	sta	lib_chr_swap_addr+1
	sty	lib_chr_swap_new+1
	stx	lib_chr_swap_end
	tya
	clc
	adc	lib_chr_swap_end
	sta	lib_chr_swap_end
	lda	#0
	sta	lib_chr_swap_new
	lda	#0
	sta	lib_chr_swap_addr

	lda	ppu_ctlr0_b
	and	#<~ppu_ctlr0::inc_bit
	sta	ppu_ctlr0_b
	sta	PPU_CTLR0

	lda	PPU_SR

	: ; for () {
		lda	lib_chr_swap_addr+1
		sta	PPU_VRAM_AR
		lda	lib_chr_swap_addr
		sta	PPU_VRAM_AR
		ldy	#0
		lda	PPU_VRAM_IO
		: ; for (entry of old) {
			lda	PPU_VRAM_IO
			sta	lib_chr_swap_old, y
			iny
			cpy	#<(lib_chr_swap_old_end-lib_chr_swap_old)
			bne	:-
		; }

		lda	lib_chr_swap_addr+1
		sta	PPU_VRAM_AR
		lda	lib_chr_swap_addr
		sta	PPU_VRAM_AR
		lda	lib_chr_swap_addr
		clc
		adc	#<PPU_CHR_SIZE
		sta	lib_chr_swap_addr
		lda	lib_chr_swap_addr+1
		adc	#>PPU_CHR_SIZE
		sta	lib_chr_swap_addr+1

		ldy	#0
		: ; for (entry of new) {
			lda	(lib_chr_swap_new), y
			sta	PPU_VRAM_IO
			iny
			cpy	#<(lib_chr_swap_old_end-lib_chr_swap_old)
			bne	:-
		; }

		ldy	#0
		: ; for (entry of old) {
			lda	lib_chr_swap_old, y
			sta	(lib_chr_swap_new), y
			iny
			cpy	#<(lib_chr_swap_old_end-lib_chr_swap_old)
			bne	:-
		; }

		lda	lib_chr_swap_new
		clc
		adc	#<PPU_CHR_SIZE
		sta	lib_chr_swap_new
		lda	lib_chr_swap_new+1
		adc	#>PPU_CHR_SIZE
		sta	lib_chr_swap_new+1
		cmp	lib_chr_swap_end
		bne	:----
	; }

	rts
