.include	"sys/ppu.i"

.include	"mem.i"

.segment	"PR_SIDEA_CODE"

.if	.defined(OG_PAD)
	.res	396, $FF
.endif	; OG_PAD

; ----------------------------------------------------------------------
; lib_ppu_inc_col - set PPU to column increment
	.export	lib_ppu_inc_col
lib_ppu_inc_col:
	lda	ppu_ctlr0_b
	and	#<~ppu_ctlr0::inc_bit
	sta	ppu_ctlr0_b
	rts
