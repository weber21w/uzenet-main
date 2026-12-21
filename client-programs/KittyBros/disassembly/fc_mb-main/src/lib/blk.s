.include	"sys/ppu.i"

.include	"mem.i"

; ----------------------------------------------------------------------
; lib_ppuctlr1_blk_on - enable screen blanking
	.export	lib_ppuctlr1_blk_on
lib_ppuctlr1_blk_on:
	jsr	nmi_wait
	lda	ppu_ctlr1_b
	and	#<~(ppu_ctlr1::objblk_off|ppu_ctlr1::bgblk_off)
	sta	PPU_CTLR1
	rts
; ----------------
; lib_ppuctlr1_blk_off - disable screen blanking
	.export	lib_ppuctlr1_blk_off
lib_ppuctlr1_blk_off:
	jsr	nmi_wait
	lda	ppu_ctlr1_b
	ora	#(ppu_ctlr1::objblk_off|ppu_ctlr1::bgblk_off)
	sta	PPU_CTLR1
	sta	ppu_ctlr1_b
	rts
