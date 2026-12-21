.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; oam_init - initialize OAM
	.export	oam_init
oam_init:
	ldy	#>oam_buffer
	sty	oam_init_buffer+1
	ldy	#<oam_buffer
	sty	oam_init_buffer
	lda	#OAM_INIT_SCANLINE
	: ; for (entry of OAM) {
	; oam_fill - fill OAM
		.export	oam_fill
	oam_fill:
		sta	(oam_init_buffer), y
		dey
		bne	:-
	; }

	rts
