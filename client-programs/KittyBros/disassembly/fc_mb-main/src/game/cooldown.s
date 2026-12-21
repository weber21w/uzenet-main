.include	"const.i"
.include	"mem.i"

; ----------------------------------------------------------------------
; game_state_cooldown - cycle score calculation until read to run course process
	.export	game_state_cooldown
game_state_cooldown:
	lda	timers_nmi+2
	bne	:+ ; if (timers[0]) {
		lda	#game_states::course_proc
                .if     !.defined(V2)
		        bne	game_state_load
                .else
                        sta     game_state
                        rts
                .endif  ; V2
	: ; } else {
		jmp	game_score_calc
	; }
