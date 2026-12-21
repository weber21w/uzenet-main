.if	.defined(FDS)
.include	"sys/fds.i"
.endif	; FDS

.include	"const.i"
.include	"mem.i"

; ----------------------------------------------------------------------
; game_state_restore - buffered state restoration
	.export	game_state_restore
game_state_restore:
	lda	timers_nmi+2
	bne	:+ ; if (timers[2] == 0) {
		.if	.defined(KT)
			jsr	game_score_hi_store
		.endif

		lda	game_state_b
		sta	game_state
	: ; }

	rts
; ----------------------------------------------------------------------
.if	.defined(KT)
	.export	game_score_hi_store
game_score_hi_store:
	lda	kt_player_count
	beq	:+++ ; if (player_count > 1) {
		ldy	kt_high_score_a_passed
		dey
		bne	:+
		inc	kt_high_score_a_passed
		lda	kt_high_score_a_player_id
		bpl	:++
		: ldy	kt_high_score_b_passed
		dey
		bne	:++ ; if (kt_high_score_a_passed || kt_high_score_b_passed) {
			; if (!kt_high_score_a_passed && kt_high_score_b_passed) {
				inc	kt_high_score_b_passed
				ldy	#1
				lda	kt_high_score_b_player_id
			: ; }
			sty	kt_owari_load_req
			sta	kt_score_hi_player_id

			lda	#kt_oiwai_modes::owari_load
			sta	kt_oiwai_mode

			lda	#kt_modes::oiwai_proc
			sta	kt_mode

			lda	#fds_nmimode::game_vec_2
			sta	FDS_STACK_NMIMODE
			jsr	kt_proc_req
			lda	#fds_nmimode::game_vec_1
			sta	FDS_STACK_NMIMODE
		; }
	: ; }

	lda	#game_palette_reqs::game
	sta	game_palette_req
	rts
.endif
