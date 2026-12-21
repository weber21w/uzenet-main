.include	"sys/ppu.i"

.include	"mem_low.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_chr_ram_write - write a bank of data to a PPU VRAM page
	.export	lib_chr_ram_write
lib_chr_ram_write:
	sta	lib_chr_ram_src+1
	lda	#0
	sta	lib_chr_ram_src

	lda	PPU_SR

	sty	PPU_VRAM_AR
	lda	#0
	sta	PPU_VRAM_AR
	ldx	#>PPU_VRAM_CHR_SIZE
	: ; for (entry of CHR) {
		ldy	#0
		: ; for (byte of page) {
			lda	(lib_chr_ram_src), y
			sta	PPU_VRAM_IO
	
			iny
			bne	:-
		; }
	
		dex
		beq	:+ ; if (--x > 0) {
			inc	lib_chr_ram_src+1
			jmp	:--
		; }
	: ; }

	rts
