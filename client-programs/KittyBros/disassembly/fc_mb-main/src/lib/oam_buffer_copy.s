.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; oam_buffer_copy - copy data into OAM in a loop
	.export	oam_buffer_copy
oam_buffer_copy:
	lda	#<oam_buffer
	sta	oam_buffer_copy_dest
	lda	#>oam_buffer
	sta	oam_buffer_copy_dest+1
	ldy	oam_buffer_copy_size
	dey
	ldx	oam_buffer_copy_size
	: ; for (entry of oam_buffer_copy_src) {
		lda	(oam_buffer_copy_src), y
		sta	(oam_buffer_copy_dest), y

		dey
		dex
		bne	:-
	; }

	rts
