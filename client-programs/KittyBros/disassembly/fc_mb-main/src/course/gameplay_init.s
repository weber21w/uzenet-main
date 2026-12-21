.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"title.i"
.include	"actor_base.i"

; ----------------------------------------------------------------------
.if	!.defined(OG_FALL)
	rts
.endif	; OG_FALL

; course_gameplay_init - setup the environment for a course run
	.export	course_gameplay_init
course_gameplay_init:
	lda	timers_nmi+2
	bne	course_gameplay_init-1 ; if (timers[2] == 0) {
		.if	!.defined(V2)
			lda	#0
		.else
			jsr	game_snd_silence
		.endif	; V2

		sta	player_game_over_load_a
		sta	player_game_over_load_b
		sta	course_clear
		sta	game_last_enemy
		sta	actor_pipe_left
		sta	actor_pipe_right
		sta	game_actor_count
		sta	game_enemy_moving_count
		sta	game_actor_moving_count
		sta	game_last_enemy

		.if	.defined(CLS)
			sta	pos_y_game
			sta	pos_x_game
		.endif	; CLS

		.if	!.defined(V2)
			ldx	#(apu_req_tbl_end-apu_req_tbl)-1
			: ; for (entry of apu_req_tbl) {
				sta	apu_req_tbl, x

				dex
				bpl	:-
			; }
		.endif	; V2

		.if	!.defined(FDS)
		lda	title_running
		bne	:++ ; if (!title) {
		.endif	; FDS
			jsr	course_lives_init
			jsr	course_lives_init_a
			jsr	course_lives_init_b

			lda	game_phase
			cmp	#game_phases::no_01|music_base::start_game
			bne	:+ ; if (game_phase == no_01) {
			.if	.defined(CLS)
			lda	cutscene_ready
			beq	:+ ; if (game_phase == no_01 && cutscene_ready) {
			.endif	; CLS
				.if	.defined(KT)
					sta	apu_music_base_req
				.endif	; KT

				.if	!.defined(CLS)
					lda	#game_states::state_cooldown
					sta	game_state

					lda	#24
					sta	timers_nmi+2
				.else
					inc	game_state
				.endif

				.if	!.defined(V2)
					lda	#music_base::start_game
					sta	apu_music_base_req
				.endif	; V2
			lib_ppuctlr1_blk_off_b:
				jmp	lib_ppuctlr1_blk_off
			: ; } else {
				lda	#music_base::start_phase
				sta	apu_music_base_req

				lda	#12
				sta	timers_nmi+2
			; }
		: ; }

		; if (title_running || game_phase != no_01) {
			inc	game_state
		; }
		bne	lib_ppuctlr1_blk_off_b
	; }
; ----------------------------------------------------------------------
.if	!.defined(V2)
	.include	"./render.s"
.endif	; V2
