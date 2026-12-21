.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"title.i"

; ----------------------------------------------------------------------
; course_setup - setup basic variables for course execution
	.export	course_setup
course_setup:
	lda	timers_nmi+2
	bne	course_setup_rts ; if (timers[2] == 0) {
		.if	!.defined(V2)
			lda	#<(game_phases::no_00|(course_offsets_normal-course_offsets))
		.endif	; !V2

		.if	.defined(CLS)
		sta	cutscene_enemy
		.endif	; CLS

		sta	game_load_prop_idx
		sta	game_phase

		.if	!.defined(KT)
			lda	#POW_HITS_MAX
			sta	pow_block_hits

			ldx	#PLAYER_LIVES_INIT
		.else
			ldx	#POW_HITS_MAX
			stx	pow_block_hits

			dex
		.endif	; KT

		ldy	#0
		stx	player_lives_a
		sty	player_game_over_a
		sty	player_one_up_a

		.if	.defined(KT)
			sty	kt_high_score_a_passed
			sty	kt_high_score_b_passed
		.endif	; KT

		.if	!.defined(FDS)
		lda	title_running
		beq	:+ ; if (title_running) {
			lda	#<(course_offsets_demo-course_offsets)
			sta	game_load_prop_idx
		jmp	:++
		: ; } else {
		.endif	; FDS
			.if	!.defined(FDS)
				lda	title_mode_sel
			.else
				lda	title_mode_sel_fds
				sta	title_mode_sel
			.endif	; FDS
			cmp	#title_game_modes::battle_a
			bcs	:+ ; if (title_mode_sel < battle_a) {
				sty	player_lives_b
				sty	game_score_update_req_b

				ldy	#<-1
				lda	#PLAYER_COUNT_MIN
			beq	:++
			; }
		: ; }

		; if (title_running || title_mode_sel >= battle_a) {
			stx	player_lives_b
			lda	#PLAYER_COUNT_MAX
		: ; }

		sty	player_game_over_b
		sty	player_one_up_b
		sta	player_count

		lda	#0
		sta	player_game_over_load_a
		sta	player_game_over_load_b
		ldx	#(score_counter_base_end-score_counter_base)-1
		: ; for (entry of score_counter_base) {
			sta	score_counter_base, x
			dex
			bpl	:-
		; }

		ldy	#0
		lda	title_mode_sel
		beq	:+
		cmp	#title_game_modes::battle_a
		beq	:+ ; if (title_mode_sel.not_in(single_a, battle_a)) {
			iny
		: ; }
		sty	game_type

		.if	!.defined(KT)
			lda	#game_palette_reqs::game
			sta	game_palette_req
		.else
			ldy	#game_palette_reqs::game
			sty	game_palette_req
			dey
			sty	kt_owari_load_req
		.endif	; KT

		inc	game_state
	; }

course_setup_rts:
	rts
; ----------------
	.assert	(game_phases::no_00=0)\
	,error\
	,"game_phases 0 assumed"
	.assert	(POW_HITS_MAX=(PLAYER_LIVES_INIT+1))\
	,error\
	,"POW_HITS_MAX / PLAYER_LIVES_INIT equivalence assumed"
