.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; ppu_displist_write - write a display list (Nintendo "stripe" format)
	.export	ppu_displist_write
	: ; while () {
		sta	PPU_VRAM_AR
		iny
		lda	(ppu_displist_write_addr), y
		sta	PPU_VRAM_AR
		iny
		lda	(ppu_displist_write_addr), y
		asl	a

		pha
		lda	ppu_ctlr0_b ; if ((len & NMI_INC_ROW)) {
			ora	#ppu_ctlr0::inc_32
		bcs	:+ ; } else {
			and	#<~ppu_ctlr0::inc_32
		: ; }
		sta	PPU_CTLR0
		sta	ppu_ctlr0_b
		pla

		asl	a
		bcc	:+ ; if ((len & NMI_REPEAT)) {
			ora	#1<<1
			iny
		: ; }
		lsr	a
		lsr	a
		tax
		: ; for () {
			bcs	:+ ; if () {
				iny
			: ; }
			lda	(ppu_displist_write_addr), y
			sta	PPU_VRAM_IO
			dex
			bne	:--
		; }
		sec
		tya
		adc	ppu_displist_write_addr
		sta	ppu_displist_write_addr
		lda	#0
		adc	ppu_displist_write_addr+1
		sta	ppu_displist_write_addr+1

	ppu_displist_write:
		ldx	PPU_SR

		ldy	#0
		lda	(ppu_displist_write_addr), y
		bne	:-----
	; }
; ----------------
; ppu_displist_write_scc_h_v - write scroll positions
	.export	ppu_displist_write_scc_h_v
ppu_displist_write_scc_h_v:
	pha
	lda	pos_x_game
	sta	PPU_SCC_H_V
	lda	pos_y_game
	sta	PPU_SCC_H_V
	pla
	rts
