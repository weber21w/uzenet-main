.include	"mem.i"
.include	"mem_low.i"

.if	.defined(V2)
	.include	"../lib/oam_init.s"
.endif	; V2
; ----------------------------------------------------------------------
; game_mem_fill - clear memory pages 3 and 4
	.export	game_mem_fill
game_mem_fill:
	.if	.defined(V2)
		ldy	#(game_mem_extra_end-game_mem_extra)-1
		lda	#0
		: ; for (entry of tbl_700) {
			sta	game_mem_extra, y
			dey
			bpl	:-
		; }
	.endif	; V2

	lda	#>actor_player_a
	sta	oam_init_buffer+1
	lda	#<actor_player_a
	sta	oam_init_buffer
	tay
	jsr	oam_fill

	.if	!.defined(V2)
		lda	#>actor_misc_f
		sta	oam_init_buffer+1
		lda	#<actor_misc_f
		sta	oam_init_buffer
		tay
		jmp	oam_fill
	.else
		inc	oam_init_buffer+1
		bne	oam_fill
	.endif	; V2
