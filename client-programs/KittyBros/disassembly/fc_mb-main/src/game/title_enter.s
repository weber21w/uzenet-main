.include	"mem.i"
.include	"title.i"

; ----------------------------------------------------------------------
; game_title_enter - return to the title state
	.export	game_title_enter
game_title_enter:
	lda	timers_nmi+2
	bne	:+ ; if (timers[2] == 0) {
		lda	#1
		sta	title_running

		.if	!.defined(V2)
		sta	title_select_debounce
		.endif	; V2

		lda	#title_states::render
		sta	title_state

		.if	.defined(CLS)
		sta	cutscene_ready
		.endif
	: ; }

	rts
