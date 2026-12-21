.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"title.i"

; ----------------------------------------------------------------------
; game_title_check - check if title must be reloaded
	.export	game_title_check
game_title_check:
	lda	timers_nmi+2
	bne	:+++ ; if (timers[2] == 0) {
		jsr	game_score_hi_store

		lda	#kt_modes::dload_slot
		sta	kt_mode

		lda	#fds_nmimode::game_vec_2
		sta	FDS_STACK_NMIMODE
		jsr	kt_proc_req
		lda	#fds_nmimode::game_vec_1
		sta	FDS_STACK_NMIMODE

		lda	#0
		ldy	kt_lives_count
		beq	:++ ; if (kt_lives_count > 0) {
			dey
			sty	player_lives_a
			sta	player_game_over_a
			sta	player_game_over_load_a
			ldx	title_mode_sel
			cpx	#kt_title_modes::nakatanien_single
			bcc	:+ ; if (title_mode_sel >= nakatanien_single) {
				sty	player_lives_b
				sta	player_game_over_b
				sta	player_game_over_load_b
			: ; }

			lda	game_load_prop_idx_b
			sta	game_load_prop_idx
			lda	game_phase_b
			sta	game_phase
			ldy	#game_states::course_load|game_palette_reqs::game
			sty	game_state
			sty	game_palette_req
			rts
		: ; } else {
			lda	#1
			sta	title_select_debounce
			lda	#game_states::course_setup
			sta	game_state
		; }
	:	rts
	; }
; ----------------
	.assert	(game_states::course_load=game_palette_reqs::game)\
	,error\
	,"game_states / game_palette_reqs equivalence assumed"
