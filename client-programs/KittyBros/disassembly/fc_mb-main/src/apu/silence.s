.include	"mem.i"

; ----------------------------------------------------------------------
; game_snd_silence - silence all sound requests
	.export	game_snd_silence
game_snd_silence:
	lda	#0
	ldx	#(apu_req_tbl_end-apu_req_tbl)-1
	: ; for (entry of apu_req_tbl) {
		sta	apu_req_tbl, x
		dex
		bpl	:-
	; }

	rts
