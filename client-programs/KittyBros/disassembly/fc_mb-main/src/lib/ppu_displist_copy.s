.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; ppu_displist_copy - copy a display list in memory
	.export	ppu_displist_copy
	: ; for () {
		ora	#>((v2_score_base_b&~(PPU_ADDR_MASK))|DLIST_SCORE_ADDR_MASK)
		sta	ppu_displist_copy_dest+1
		iny
		lda	(ppu_displist_copy_src), y
		sta	ppu_displist_copy_dest
		lda	#0
		sta	ppu_displist_copy_dest_idx
		iny
		lda	(ppu_displist_copy_src), y
		asl	a
		asl	a
		bcc	:+ ; if (NMI_REPEAT) {
			ora	#1<<(2-1)
			iny
		: ; }

		lsr	a
		lsr	a
		tax
		: ; for () {
			bcs	:+ ; if () {
				iny
			: ; }
			lda	(ppu_displist_copy_src), y
			sty	ppu_displist_copy_src_idx

			ldy	ppu_displist_copy_dest_idx
			sta	(ppu_displist_copy_dest), y
			inc	ppu_displist_copy_dest_idx
			ldy	ppu_displist_copy_src_idx
			dex
			bne	:--
		; }

		sec
		tya
		adc	ppu_displist_copy_src
		sta	ppu_displist_copy_src
		lda	#0
		adc	ppu_displist_copy_src+1
		sta	ppu_displist_copy_src+1

	ppu_displist_copy:
		ldy	#0
		lda	(ppu_displist_copy_src), y
		bne	:----
	; }

	rts
; ----------------
; ppu_displist_copy_xy - copy a display list in memory from xy
        .export ppu_displist_copy_xy
ppu_displist_copy_xy:
	stx	ppu_displist_copy_src
	sty	ppu_displist_copy_src+1
	jmp	ppu_displist_copy
