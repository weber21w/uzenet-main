.include	"const.i"
.include	"mem.i"

.segment	"PR_SIDEA_CODE"

;-----------------------------------------------------------------------
; oam_init_fds - initialize FDS OAM
	.export	oam_init_fds
oam_init_fds:
	ldx	#0
	lda	#OAM_INIT_SCANLINE
	: ; for (entry of OAM) {
		sta	oam_buffer,x
		jsr	oam_entry_inc
		bne	:-
	; }

	rts
