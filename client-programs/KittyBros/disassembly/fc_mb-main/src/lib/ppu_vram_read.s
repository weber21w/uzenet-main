.include	"sys/ppu.i"

.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; lib_ppu_vram_read - read in data from VRAM
	.export	lib_ppu_vram_read
lib_ppu_vram_read:
	lda	course_proc_ran
	beq	:+++ ; if (course_proc_ran) {
		; if (timer_extra_a == even) {
			ldx	#<(ppu_read_buffer_a-ppu_read_buffer)
		lda	timer_extra_a
		lsr	a
		bcc	:+ ; } else {
			ldx	#<(ppu_read_buffer_b-ppu_read_buffer)
		: ; }
		
		ldy	#6
		lda	PPU_SR
		: ; for (y = 6; y > 0; y--) {
			.if	!.defined(FDS)
				lda	ppu_read_buffer, x
				sta	PPU_VRAM_AR
				inx
				lda	ppu_read_buffer, x
				sta	PPU_VRAM_AR

				lda	PPU_VRAM_IO
				lda	PPU_VRAM_IO
				sta	ppu_read_buffer, x
			.else
				lda	ppu_read_buffer, x
				ora	#>(v2_score_base_b&~(PPU_ADDR_MASK))
				sta	ppu_vram_read_src+1
				inx
				lda	ppu_read_buffer, x
				sta	ppu_vram_read_src

				sty	ppu_vram_read_idx
				ldy	#0
				lda	(ppu_vram_read_src), y
				sta	ppu_read_buffer, x
			.endif	; FDS

			inx

			.if	.defined(FDS)
				ldy	ppu_vram_read_idx
			.endif	; FDS

			dey
			bne	:-
		; }
	: ; }

	rts
