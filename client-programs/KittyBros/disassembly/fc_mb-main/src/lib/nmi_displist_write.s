.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; nmi_displist_write - write out the current display list
	.export	nmi_displist_write
nmi_displist_write:
	lda	nmi_displist_req
	beq	:++++ ; if (nmi_displist_req) {
		lda	#<ppu_dlist_data
		sta	ppu_displist_write_addr
		lda	#>ppu_dlist_data
		sta	ppu_displist_write_addr+1

		lda	ppu_ctlr0_b
		and	#<~ppu_ctlr0::inc_bit
		sta	PPU_CTLR0
		sta	ppu_ctlr0_b

		ldx	PPU_SR

		ldy	#0
		beq	:+++
		: ; for (block of list) {
			; if (!first) {
				sta	PPU_VRAM_AR
				iny
				lda	(ppu_displist_write_addr), y
				sta	PPU_VRAM_AR
				iny
				lda	(ppu_displist_write_addr), y
				and	#NMI_LEN_MASK
				tax
				: ; for (byte of payload) {
					iny
					lda	(ppu_displist_write_addr), y
					sta	PPU_VRAM_IO
					dex
					bne	:-
				; }

				iny
			: ; }
			
			lda	(ppu_displist_write_addr), y
			bne	:---
		; }

		lda	#0
		sta	ppu_dlist_offset
		sta	ppu_dlist_data+0
		sta	nmi_displist_req
	: ; }
	
	rts
